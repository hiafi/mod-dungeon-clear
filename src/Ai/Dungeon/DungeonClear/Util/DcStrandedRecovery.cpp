/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "DcStrandedRecovery.h"

#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonEventTables.h"
#include "Ai/Dungeon/DungeonClear/Data/DungeonBossInfo.h"
#include "Ai/Dungeon/DungeonClear/DcPullContext.h"
#include "Ai/Dungeon/DungeonClear/DcValueKeys.h"
#include "Ai/Dungeon/DungeonClear/Settings/DcSettings.h"
#include "Ai/Dungeon/DungeonClear/Util/DcBossStandDown.h"
#include "Ai/Dungeon/DungeonClear/Util/DcCombatFlag.h"
#include "Ai/Dungeon/DungeonClear/Util/DcLeaderSignal.h"
#include "Ai/Dungeon/DungeonClear/Util/DcPartyState.h"
#include "Ai/Dungeon/DungeonClear/Util/DcPullPlanner.h"
#include "Ai/Dungeon/DungeonClear/Util/DcReleaseRecovery.h"
#include "Ai/Dungeon/DungeonClear/Util/DcRun.h"
#include "Ai/Dungeon/DungeonClear/Util/DcRezRecovery.h"
#include "Ai/Dungeon/DungeonClear/Util/DcRezStandoff.h"
#include "Ai/Dungeon/DungeonClear/Util/DcRunProgress.h"
#include "Ai/Dungeon/DungeonClear/Util/DcStatusPublisher.h"
#include "Ai/Dungeon/DungeonClear/Util/DcStrandedDecision.h"
#include "Ai/Dungeon/DungeonClear/Util/DcTargeting.h"
#include "Ai/Dungeon/DungeonClear/Util/DungeonClearMath.h"
#include "Ai/Dungeon/DungeonClear/Util/DungeonClearTuning.h"
#include "Ai/Dungeon/DungeonClear/Util/NavmeshSnap.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

#include "AiObjectContext.h"
#include "Group.h"
#include "InstanceScript.h"
#include "Log.h"
#include "Map.h"
#include "MotionMaster.h"
#include "PathGenerator.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Timer.h"

namespace
{
    // Walk the leader's same-map group into kernel rows and report whether the
    // party is FIGHTING. Recover re-walks the live group itself, so a plain value
    // snapshot is all the kernel needs here.
    //
    // Engagement, NOT the combat flag. This failsafe exists for exactly one
    // situation — a member stuck out of range forever while the tank waits on it —
    // and the raw flag disabled it in the one case that produced that situation
    // most reliably: a hostile area aura flags the whole party in with nothing
    // aggroed, so `partyEngaged` read true every tick, which both re-armed the
    // progress clock and made Decide() early-out. The failsafe could never fire
    // (Arcatraz heroic, tr-20260801-194932-20: followers parked 30yd back for 15
    // minutes, run killed by the no-progress watchdog). A real fight still blocks
    // the teleport and still counts as progress — that is what engagement means.
    void BuildSnapshot(Player* anchor, Position const* camp,
                       std::vector<DcStrandedDecision::Member>& out, bool& partyEngaged)
    {
        partyEngaged = DcCombatFlag::AnyPartyEngagement(anchor);

        Group* group = anchor->GetGroup();
        if (!group)
            return;

        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || !member->IsInWorld())
                continue;
            // A rider is never rescued (see Recover), so it is never a stray
            // either — otherwise Decide would ask for a rescue Recover refuses,
            // and ask again every tick.
            if (member != anchor && member->GetVehicle())
                continue;

            DcStrandedDecision::Member m;
            m.isBot = GET_PLAYERBOT_AI(member) != nullptr;
            m.isAlive = member->IsAlive();
            m.onMap = member->GetMapId() == anchor->GetMapId();
            m.isTank = member == anchor;
            m.distToTank = anchor->GetDistance(member);
            m.distToGate = camp ? member->GetDistance(*camp) : -1.0f;
            out.push_back(m);
        }
    }

    // Who runs this failsafe's tick, whose run state it reads, and the point the
    // strays are gathered on. One resolver so Evaluate and Recover can never
    // disagree about any of the three.
    //
    // HEALTHY RUN: the elected leader tank, gathering on itself. Byte-for-byte the
    // old behaviour.
    //
    // TANK DEAD: FindLeaderTank elects only among ALIVE tank bots, so in a 5-man it
    // returns nullptr the instant the tank dies — and this failsafe, gated on
    // IsDungeonClearLeader, switched itself off in the one state it exists for.
    // Gundrak tp-20260830-231921-1: five runs wiped on Slad'ran, the survivors sat
    // 122yd from the corpse for ten minutes each, and every one died to the 600s
    // no-progress watchdog with the rescue never once evaluated. FindTerminalDriver
    // is the module's existing answer to the same shape (see its header) and is
    // reused verbatim here, so every member computes the same driver and exactly
    // one fires.
    //
    // The anchor is then the run OWNER'S CORPSE, not the driver. That is the whole
    // point: the survivors' only way out is a rez, a rez is cast at the body, and a
    // rescue that gathers them anywhere else leaves the run exactly as stuck. It
    // also means the driver may be a stray itself — the sole survivor 122yd out is
    // both — so Recover moves the anchor's group, never "everyone but me".
    // The rescue's out-of-range threshold, matched to the gate the tank's
    // advance is ACTUALLY enforcing rather than to the raw setting. See
    // DcStrandedDecision::RescueSpread for the dead band this closes and why the
    // tank-anchored test is load-bearing. Resolved once per tick by Evaluate and
    // again by Recover; both go through this one body so they can never disagree
    // about who is stranded.
    //
    // A CAMP-anchored gate adds its own origin and radius alongside: the member
    // the gate is waiting on is the one past its spread of the camp, wherever the
    // tank stands (DcStrandedDecision::IsStranded).
    struct RescueBounds
    {
        float maxSpread = 0.0f;             // past this from the tank: stranded
        Position const* camp = nullptr;     // a camp-anchored gate's origin; nullptr = tank-anchored
        float campSpread = 0.0f;            // ...and its radius
    };

    RescueBounds ResolveRescueBounds(Player* bot)
    {
        DcPartyState::SpreadGate const gate = DcPartyState::LeaderGate(bot);
        RescueBounds b;
        b.maxSpread = DcStrandedDecision::RescueSpread(
            DcSettings::GetFloat(bot, "PartyMaxSpread"), gate.maxSpread,
            /*gateIsTankAnchored*/ gate.anchor == nullptr);
        if (gate.anchor)
        {
            b.camp = gate.anchor;
            b.campSpread = gate.maxSpread;
        }
        return b;
    }

    struct Driver
    {
        Player* clockOwner = nullptr;  // whose tick runs this
        Player* runOwner   = nullptr;  // whose DcRunState IS this run
        Player* anchor     = nullptr;  // where the strays are gathered
    };

    Driver ResolveDriver(Player* bot)
    {
        Driver d;
        if (!bot)
            return d;

        d.runOwner = DcLeaderSignal::FindRunOwner(bot);
        if (!d.runOwner)
            return d;

        if (Player* leader = DcLeaderSignal::FindLeaderTank(bot))
        {
            d.clockOwner = leader;
            d.anchor = leader;
            return d;
        }

        d.clockOwner = DcLeaderSignal::FindTerminalDriver(bot);
        d.anchor = d.runOwner;
        return d;
    }
}

namespace
{
    // Where a stray lands when the spot beside the anchor lies in an idle hostile's
    // reach (DcRezStandoff::LandingCandidates): the nearest candidate that snaps onto
    // the navmesh, stays outside every reach after the snap, is in sight of the anchor
    // and is reached from it by a full path. nullopt when none is: the caller skips the
    // teleport rather than land the member in a reach.
    std::optional<DcRezStandoff::Point> SafeLanding(Player* anchor, std::vector<DcRezStandoff::Hostile> const& hostiles,
                                                    float maxSpread, std::size_t& checked)
    {
        using DcRezStandoff::Point;
        Map* const map = anchor->GetMap();
        Point const at{ anchor->GetPositionX(), anchor->GetPositionY(), anchor->GetPositionZ() };
        float const ring = std::min(DC_STRANDED_LANDING_MAX_RING, maxSpread - DcRezStandoff::kRangeSlack);
        checked = 0;
        for (Point const& p : DcRezStandoff::LandingCandidates(at, ring, hostiles, DC_STRANDED_LANDING_MAX_CHECKED))
        {
            ++checked;
            NavmeshSnap::Result const snap = NavmeshSnap::Snap(map, p.x, p.y, p.z, 2.0f, 4.0f);
            if (!snap.ok)
                continue;
            Point const spot{ snap.x, snap.y, snap.z };
            if (!DcRezStandoff::SpotSafe(spot, hostiles))
                continue;
            if (!map->isInLineOfSight(at.x, at.y, at.z + 2.0f, spot.x, spot.y, spot.z + 2.0f, anchor->GetPhaseMask(),
                                      LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::Nothing))
                continue;
            PathGenerator gen(anchor);
            gen.CalculatePath(spot.x, spot.y, spot.z, /*forceDest*/ false);
            if (gen.GetPathType() & (PATHFIND_NOPATH | PATHFIND_INCOMPLETE | PATHFIND_FARFROMPOLY))
                continue;
            return spot;
        }
        return std::nullopt;
    }
}

namespace DcStrandedRecovery
{
    bool Enabled(Player* bot)
    {
        return DcSettings::GetBool(bot, "StrandedRecovery");
    }

    bool Evaluate(Player* bot)
    {
        if (!bot || bot->isDead())
            return false;

        // Single clock owner, alive tank or dead one (see ResolveDriver). A no-op
        // on every other bot.
        Driver const driver = ResolveDriver(bot);
        if (!driver.runOwner || !driver.anchor || driver.clockOwner != bot)
            return false;

        PlayerbotAI* leaderAI = GET_PLAYERBOT_AI(driver.runOwner);
        if (!leaderAI)
            return false;

        DcRunState& run = DcRun::Of(leaderAI);
        if (!run.enabled || !Enabled(bot))
            return false;

        uint32 const now = getMSTime();

        // A pause is an intentional hold, not a stall: keep the clock fresh so a
        // long Wait-at-Boss / door pause never makes the run look frozen on resume.
        if (run.paused)
        {
            DcRunProgress::Stamp(run.progress, now);
            return false;
        }

        // Raid boss stand-down: a live encounter is the playerbots strategy's
        // fight — a rescue teleport mid-encounter would yank fighters out of
        // position (and engagement alone can't be trusted through submerge /
        // phase-flip signal gaps). Same clock treatment as a pause, so the
        // failsafe re-arms clean when the fight ends.
        if (DcBossStandDown::IsActive(bot))
        {
            DcRunProgress::Stamp(run.progress, now);
            return false;
        }

        // The FIVE-MAN boss fight, same treatment. IsActive above stays false in a
        // dungeon (DC drives those fights), and engagement below reads the players'
        // own victims and attackers only: a passive party whose boss is on a pet, or
        // on a member the engagement radius misses, read "not fighting", and the
        // rescue teleported a hunter out of Hamhock's hall mid-fight (Stockade CLEAR2,
        // tr-20261207-130817-1). A boss holding any member, the driver included, or
        // any member's pet is the fight; the rescue waits for it to end. Deliberately
        // NOT FiveManBossFightLive: its objective clause reads true for a whole stage
        // (ZF pyramid, Uldaman, the SM Last Stand) and would switch the rescue off for
        // all of it (RF-CF2 m2).
        if (DcBossStandDown::BossFightingParty(bot, /*askerCounts*/ true))
        {
            DcRunProgress::Stamp(run.progress, now);
            return false;
        }

        // Karazhan's chess game: ten minutes with no kill, no anchor and the raid
        // parked on a sideline far from the tank is the game, not a strand — and a
        // rescue teleport would pull controllers off their pieces. Stamped, so the
        // failsafe re-arms clean when the game ends.
        if (DcKarazhan::ChessIsOn(bot))
        {
            DcRunProgress::Stamp(run.progress, now);
            return false;
        }

        // A released bot walking back is out of range because it has a walk to do, with
        // its own limit; a rescue would teleport it there instead.
        if (DcReleaseRecovery::HasWalkers(run))
        {
            DcRunProgress::Stamp(run.progress, now);
            return false;
        }

        RescueBounds const bounds = ResolveRescueBounds(bot);
        std::vector<DcStrandedDecision::Member> members;
        bool partyEngaged = false;
        BuildSnapshot(driver.anchor, bounds.camp, members, partyEngaged);

        // A FIGHT re-arms the clock wholesale — a fight is progress, so neither a
        // long boss fight nor a between-pulls skirmish ever burns the budget. A
        // bare combat FLAG with nothing fighting is not progress and must not
        // re-arm it; see BuildSnapshot. Otherwise fall to the closing-distance /
        // encounter detector.
        bool const progressed =
            partyEngaged || DcRunProgress::Detect(driver.runOwner, leaderAI, run.progress);
        if (progressed || run.progress.stampMs == 0)
            DcRunProgress::Stamp(run.progress, now);

        DcStrandedDecision::Inputs in;
        in.enabled = true;
        in.nowMs = now;
        in.lastProgressMs = run.progress.stampMs;
        in.noProgressTimeoutMs = DcSettings::GetUInt(bot, "StrandedRecoveryNoProgressSecs") * 1000;
        in.partyEngaged = partyEngaged;
        in.maxSpread = bounds.maxSpread;
        in.gateSpread = bounds.campSpread;

        return DcStrandedDecision::Decide(in, members).recover;
    }

    void Recover(Player* bot)
    {
        if (!bot || bot->isDead())
            return;

        Driver const driver = ResolveDriver(bot);
        if (!driver.runOwner || !driver.anchor || driver.clockOwner != bot)
            return;

        Player* const leader = driver.anchor;
        PlayerbotAI* leaderAI = GET_PLAYERBOT_AI(driver.runOwner);
        if (!leaderAI)
            return;
        Group* group = leader->GetGroup();
        if (!group)
            return;

        RescueBounds const bounds = ResolveRescueBounds(bot);
        float const lx = leader->GetPositionX();
        float const ly = leader->GetPositionY();
        float const lz = leader->GetPositionZ();

        uint32 moved = 0;
        uint32 refused = 0;
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            // Never the anchor itself. When the tank is alive that is the old
            // `member == leader` skip; when it is a corpse the anchor is already
            // where everyone is being sent, and the DRIVER is not excluded — it is
            // routinely one of the strays.
            if (!member || member == leader)
                continue;
            if (!member->IsInWorld() || !member->IsAlive())
                continue;                       // dead members are the rez recovery's job
            if (member->GetMapId() != leader->GetMapId())
                continue;
            if (!GET_PLAYERBOT_AI(member))       // bots only, never a human
                continue;
            // Never a rider. NearTeleportTo ejects a passenger and leaves the
            // vehicle where it stood — on Trial of the Champion that is a horse at
            // the arena wall and a lance-armed bot on foot in the middle of a
            // joust, which is a strand this recovery would be CAUSING.
            if (member->GetVehicle())
                continue;
            float const strandedDist = leader->GetDistance(member);
            float const campDist = bounds.camp ? member->GetDistance(*bounds.camp) : -1.0f;
            if (!DcStrandedDecision::IsStranded(strandedDist, campDist, bounds.maxSpread,
                                                bounds.campSpread))
                continue;                       // in range — not stranded

            // Fan the strays out a little around the tank so they don't stack on
            // one point, and drop any stale follow spline that would otherwise drag
            // them straight back toward wherever they were stuck.
            float const angle = leader->GetOrientation() + static_cast<float>(moved) * 0.7f;
            float const off = 1.5f + 0.5f * static_cast<float>(moved);
            float tx = lx + std::cos(angle) * off;
            float ty = ly + std::sin(angle) * off;
            float tz = lz;

            // NEVER INTO AN IDLE HOSTILE'S REACH. The spot beside the anchor is where
            // a wipe's corpse lies, often in the reach of the boss that just reset
            // (pull 2 of Stockade CLEAR2: the last bot landed 7.6yd from Hamhock and
            // pulled him alone). Such a landing moves out to the nearest checked spot
            // outside every reach (DcRezStandoff::LandingCandidates); with none, a
            // corpse landing is skipped and a live tank's lands beside him as before.
            std::vector<DcRezStandoff::Hostile> const hostiles =
                DcRezRecovery::IdleHostilesAround(leader, member, DC_REZ_STANDOFF_SCAN_RADIUS);
            bool standoff = false;
            if (DcRezStandoff::NeedsStandoff({ tx, ty, lz }, hostiles))
            {
                std::size_t checked = 0;
                std::optional<DcRezStandoff::Point> const land =
                    SafeLanding(leader, hostiles, bounds.maxSpread, checked);
                // Refused only over a CORPSE (the wipe case). Beside a live tank the
                // member lands as before: the tank stands there unnoticed and is about
                // to move on, and a skipped rescue would strand the member for another
                // timeout (RF-CF2 m3).
                if (!land && !leader->isDead())
                {
                    LOG_INFO("playerbots.dungeonclear",
                             "[DC:{}] stranded-recovery: the spot beside the tank lies in an idle hostile's "
                             "reach and no clear spot was found ({} hostile(s), {} checked) -> landing {} "
                             "beside the tank as before",
                             leader->GetName(), hostiles.size(), checked, member->GetName());
                }
                else if (!land)
                {
                    ++refused;
                    LOG_INFO("playerbots.dungeonclear",
                             "[DC:{}] stranded-recovery: {} is out of range, but the spot beside the tank's corpse lies in "
                             "an idle hostile's reach and no spot within {:.0f}yd of it is clear, on the mesh, "
                             "in sight and reachable ({} hostile(s), {} checked) -> not teleported",
                             leader->GetName(), member->GetName(),
                             std::min(DC_STRANDED_LANDING_MAX_RING,
                                      bounds.maxSpread - DcRezStandoff::kRangeSlack),
                             hostiles.size(), checked);
                    continue;
                }
                else
                {
                    tx = land->x;
                    ty = land->y;
                    tz = land->z;
                    standoff = true;
                }
            }

            member->GetMotionMaster()->Clear();
            member->NearTeleportTo(tx, ty, tz, member->GetOrientation(),
                                   /*casting*/ false, /*vehicle*/ false, /*withPet*/ true);
            ++moved;

            // A teleport is not a recall walking away. Members caught mid-recall
            // (closest 6.5yd) read the 34-42yd jump as a runaway, latched RAN AWAY
            // and held at the tank; the latch only clears when the camp moves, and
            // every later re-anchor wrote the same point, so three members stayed
            // latched for all 8 later rescues (tr-20261203-121406-1). Start a fresh
            // recall from where they landed.
            if (PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member))
            {
                DcPullContext& memberPull = memberAI->GetAiObjectContext()
                    ->GetValue<DcPullContext&>(DcKey::PullContext)->Get();
                memberPull.campHoldRunaway = false;
                memberPull.campHoldClosest = 0.0f;
                memberPull.campHoldBest = 0.0f;
            }

            LOG_INFO("playerbots.dungeonclear",
                     "[DC:{}] stranded-recovery: no progress past the timeout with {} out of "
                     "range ({:.0f}yd from the tank / {:.0f}; {:.0f}yd from the camp / {:.0f}) "
                     "-> teleported to the {}{}",
                     leader->GetName(), member->GetName(), strandedDist, bounds.maxSpread,
                     campDist, bounds.campSpread,
                     leader->isDead() ? "tank's corpse (driver " + bot->GetName() + ")"
                                      : "tank",
                     standoff ? Acore::StringFormat(", landed at ({:.1f},{:.1f},{:.1f}) {:.1f}yd off it, outside "
                                                    "every idle hostile's reach",
                                                    tx, ty, tz, leader->GetExactDist(tx, ty, tz))
                              : std::string());
        }

        if (moved == 0)
        {
            // Every stray's landing was refused: re-arm the clock so the rescue is
            // re-asked after a full timeout, not on every tick (each ask walks the
            // landing checks again).
            if (refused > 0)
            {
                DcRunState& run = DcRun::Of(leaderAI);
                DcRunProgress::Stamp(run.progress, getMSTime());
            }
            return;
        }

        // Make the rescue STICK. In pull mode the followers are pinned by
        // hold-at-camp, so the moment they land next to the tank they walk right
        // back to the camp — and if that camp is what stranded them (stale behind a
        // driver that isn't advance, or on ground they can't path back onto) the
        // teleport is undone within seconds and the same freeze repeats every
        // timeout, forever. Observed live in heroic Old Hillsbrad: five rescues, all
        // reversed. Re-anchor the camp onto walked ground behind the tank, unless a
        // pull maneuver is in flight (there the camp is the drag destination and
        // must not move under the tank's feet).
        //
        // "In flight" means a HOLDING phase (Forming/Advancing/Returning) — the legs
        // where the party is pinned passive and the tank is hauling a pack home. It
        // does NOT mean Engage: by then the drag is over and the party has been
        // released, so the camp is free to move. The first cut of this guard tested
        // `phase == Idle`, which skipped the re-anchor for the whole Engage phase —
        // and a phase orphaned at Engage is exactly the state that strands a party
        // (heroic Old Hillsbrad tr-20260801-174432-3: nine rescues, every one of
        // them reversed because this block never ran). A failsafe must not stand
        // down in the state it exists for.
        AiObjectContext* ctx = leaderAI->GetAiObjectContext();
        DcPullContext& pull = ctx->GetValue<DcPullContext&>(DcKey::PullContext)->Get();
        if (!DcLeaderSignal::IsPullPhaseHolding(static_cast<uint32>(pull.phase)) &&
            pull.HasCamp())
        {
            // Inside the camp-anchored gate, so the members just teleported to the
            // tank already stand within its radius (heroic 35 -> 20 against 25yd;
            // tr-20261203-121406-1 re-anchored 37.7yd out). See
            // DungeonClearMath::RescueReanchorSetback.
            float const setback = DungeonClearMath::RescueReanchorSetback(
                DcSettings::GetFloat(bot, "PullSetback"), bounds.campSpread,
                /*campAnchored*/ bounds.camp != nullptr);
            float const maxDrag = DcSettings::GetFloat(bot, "PullMaxDrag");
            std::optional<Position> const trail =
                DcPullPlanner::ComputeTrailCamp(leaderAI, setback, maxDrag);
            pull.camp = trail ? *trail : leader->GetPosition();
            // A room-clear lane republishes its own camp every tick it is walked
            // (DcPullActions, "PublishCamp(pull.laneCamp"), so the re-anchor lasted
            // one tick and the party was recalled to the stranding camp again:
            // seven rescues in a row on the Emperor's balcony lane
            // (tr-20261019-183728-12). The lane is spent; keep laneTarget so the
            // cache resolves this pack to "close on it the old way" instead of
            // measuring the same lane again.
            pull.laneOk = false;
            LOG_INFO("playerbots.dungeonclear",
                     "[DC:{}] stranded-recovery: camp re-anchored to ({:.1f},{:.1f},{:.1f}) so "
                     "the rescued members aren't sent back to the old one",
                     leader->GetName(), pull.camp.GetPositionX(), pull.camp.GetPositionY(),
                     pull.camp.GetPositionZ());
        }

        // Re-arm the clock: the strays are back at the tank but nothing else has
        // changed, so without this the very next tick would read as stale again and
        // re-fire. Give the run a fresh window for follow-tank + advance to resume
        // real progress. Re-seed the closing-distance mark from the tank's current
        // spot too, so a re-measure isn't fooled by the old best.
        DcRunState& run = DcRun::Of(leaderAI);
        DcRunProgress::Stamp(run.progress, getMSTime());
        run.progress.bestDist = -1.0f;

        DcStatusPublisher::SendAddonMessage(
            leaderAI,
            "CHAT\tRescued " + std::to_string(moved) +
                (moved == 1 ? " stuck party member." : " stuck party members."));
    }
}
