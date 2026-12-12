/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonEventTables.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonRosterBuilders.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/BlackfathomDeepsData.h"

#include <cmath>
#include <optional>
#include <string>
#include <vector>

#include "AiObjectContext.h"
#include "GameObject.h"
#include "InstanceScript.h"
#include "Log.h"
#include "Map.h"
#include "MotionMaster.h"
#include "MoveSplineInitArgs.h"
#include "PathGenerator.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Timer.h"
#include "Ai/Dungeon/DungeonClear/DcRunState.h"
#include "Ai/Dungeon/DungeonClear/DcValueKeys.h"
#include "Ai/Dungeon/DungeonClear/Overrides/ObjectiveHookRegistry.h"
#include "Ai/Dungeon/DungeonClear/Util/DcMovement.h"
#include "Ai/Dungeon/DungeonClear/Util/DcPoolExitDecision.h"
#include "Ai/Dungeon/DungeonClear/Util/DcRawPathDrive.h"
#include "Ai/Dungeon/DungeonClear/Util/DcRun.h"
#include "Ai/Dungeon/DungeonClear/Util/DcTargeting.h"
#include "Ai/Dungeon/DungeonClear/Util/DungeonEventExecutor.h"
#include "Ai/Dungeon/DungeonClear/Util/DungeonPathFollower.h"
#include "Ai/Dungeon/DungeonClear/Util/LongRangePathfinder.h"

// --- Blackfathom Deeps (map 48), the rework -----------------------------------
//
// Eight encounters (mod-dungeon-bosses src/BlackfathomDeeps; BlackfathomDeepsRework.h
// holds the instance contract this file reads, mirrored in BlackfathomDeepsData.h).
// One Finder entry (10, heroic 336, both ending on Aku'mai) and one run, the route
// order (HANDOFF s3.12; the DBC bits would take Ghamoo-ra first, Baron fifth and
// Serra'kis before Kelris, so every anchor is ordered by an explicit key, ORDER_*):
//
//   1. Baron Aquanis      hovers over the first pool (S0's spawn): the party swims
//                         to him (the swim route, 417 yd against 536 for the jump
//                         puzzle, HANDOFF s7 #16 A) and fights from the water and
//                         the three rocks his Spat Back throws it onto. The jump
//                         chain (old event 6) is retired: it ran out of combat 7-9
//                         yd from his spot. Hops between the rocks in the fight are
//                         BM-B1's (solves pick a spot on another rock); DC has no
//                         hop step.
//      Off the rocks      event 9: after the kill every bot on a rock jumps to
//                         the first pool's south-west corner (the old chain's
//                         last landing, on the trunk); a bot already off the
//                         rocks walks there (no jump through rock). The rocks are
//                         mesh islands with no link, so nothing else leaves them.
//   2. Ghamoo-ra          his island, plain boss-nav.
//   3. Lady Sarevess      the passage in (event 1), her moved spot on the island.
//   4. Gelihast           the passage back (event 2) first.
//   5. Lorgus Jett        one spawn (guid 26173); his neighbors are hidden by S0.
//   6. Twilight Lord Kelris  on his dais in the hall over the Forgotten Pool.
//   7. Old Serra'kis      event 10: from the walkway over the Fathom Stone into
//                         the water, along the user's floor probe and on to a
//                         point of his patrol loop inside his arena (HANDOFF s7
//                         #15 A, R-1 Q9 A); the bots fight him on the floor
//                         (BM-B2: floor dwellers). The way out is event 8, or his
//                         death current (D7, beside the dive's foot and off the
//                         dive line) for a bot that swims through it in its 60 s.
//   8. Aku'mai            the Fires of Aku'mai (event 5) first: clear the hall,
//                         light each fire once, kill its wave, wait for the portal.
//
// The fights' own jobs (Spat Back, the jet, the rods, the nets and the March, the
// counted shield, the Dream, the lanes, the pools) are the boss mechanics
// registry's (BM descriptors): no step here touches one.
//
// What the clear must NOT do here:
//   * use the Twilight Reliquary (D8H's hard mode, a human's choice): its script
//     refuses a bot, and no step here is on it;
//   * click the Portal of Aku'Mai (21117, lock 85): script-only in
//     DcEventDoorRegistry; the instance opens it on the fires and the waves;
//   * re-click a lit fire (a second wave on the stock; the rework's condition
//     refuses it now, the guard below stays).
//
// The navmesh (190 components) carries the party everywhere on the route except
// the places each event below names. Coordinates: anchors and boss spots from the
// live world and the build's revs; the first pool's corner and the Forgotten Pool
// floor are the user's .gps captures; the Sarevess passage polyline is an
// OFFLINE estimate from the map-48 mmtiles and the VMAP survey (capture live).

namespace
{
    namespace B = DcBlackfathomDeeps;

    G3D::Vector3 V(B::Point const& p)
    {
        return G3D::Vector3(p.x, p.y, p.z);
    }

    G3D::Vector3 Lifted(B::Point const& floor)
    {
        return G3D::Vector3(floor.x, floor.y, floor.z + B::DIVE_FLOOR_LIFT);
    }

    // `pts` with straight-line points added so no two neighbors are more than
    // `maxStep` apart; every input point is kept, in order.
    std::vector<G3D::Vector3> Subdivided(std::vector<G3D::Vector3> const& pts, float maxStep)
    {
        std::vector<G3D::Vector3> out;
        for (size_t i = 0; i < pts.size(); ++i)
        {
            if (i > 0)
            {
                G3D::Vector3 const a = pts[i - 1];
                G3D::Vector3 const leg = pts[i] - a;
                uint32 const parts = static_cast<uint32>(std::ceil(leg.length() / maxStep));
                for (uint32 k = 1; k < parts; ++k)
                    out.push_back(a + leg * (static_cast<float>(k) / static_cast<float>(parts)));
            }
            out.push_back(pts[i]);
        }
        return out;
    }

    // --- the Forgotten Pool exit (event 8) ------------------------------------
    // The box is the pool floor island's (#1) bbox; Aku'mai's lake (y < -250)
    // is outside it. The surface is the #7 sheet (-31..-30); the user's probe
    // reads the liquid at -31.77, and the gate keeps the sheet's -30.9 (its 2 yd
    // of slack is tuned to a tank bobbing at -29.5, tr-20261022-131010-690). The
    // walkway's north end is ankle-deep water AT the surface (-31.3), which the
    // 3yd depth gate keeps out; elsewhere the walkway is above the surface.
    constexpr float BFD_FPOOL_MIN_X = -872.0f, BFD_FPOOL_MAX_X = -679.0f;
    constexpr float BFD_FPOOL_MIN_Y = -194.0f, BFD_FPOOL_MAX_Y = 5.0f;
    constexpr float BFD_FPOOL_SURFACE_Z = -30.9f;
    constexpr float BFD_FPOOL_MIN_DEPTH = 3.0f;
    // Where Detour's floor corridor ends at the foot of the ramp (#1, offline
    // pathq from three fall spots), and the top of the ramp (#0, user .gps).
    G3D::Vector3 const BFD_FPOOL_RAMP_FOOT(-746.7f, -10.9f, -35.2f);
    G3D::Vector3 const BFD_FPOOL_RAMP_TOP(-740.39f, -2.38f, -31.28f);
    // Wedges before the climb gives up and stalls the run.
    constexpr uint32 BFD_FPOOL_MAX_WEDGES = 3;

    // The floor under a bot: the first collision BELOW it (VMAP ignores liquid).
    float FloorUnder(Player* bot)
    {
        return bot->GetMapHeight(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ() + 1.0f);
    }

    bool InForgottenPool(Player* bot)
    {
        DcPoolExit::Pool const& pool = DcBlackfathomDeeps::ForgottenPool();
        // The box first: this runs on every tick of every BFD leader.
        if (!DcPoolExit::InBox(pool, bot->GetPositionX(), bot->GetPositionY()))
            return false;
        float const floorZ = FloorUnder(bot);
        if (floorZ <= INVALID_HEIGHT)
            return false;
        return DcPoolExit::InPool(pool, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), floorZ);
    }

    // Old Serra'kis's slot reads DONE (a GM-reset or stock instance reads not done).
    bool SerrakisDone(Player* bot)
    {
        InstanceScript* inst = DcTargeting::GetInstanceScript(bot);
        return inst && inst->GetBossState(B::SLOT_SERRAKIS) == DONE;
    }

    // Due while the tank is in the pool, unless the run is diving to Old Serra'kis
    // (the dive event past its jump in) or waiting for him on the floor
    // (B::PoolExitHeld): then the water is where the run wants it. A fall on the
    // walk to the take-off, before the jump, climbs out (R-1-FW MJ-2).
    bool ForgottenPoolExitDue(Player* bot, AiObjectContext* context)
    {
        if (!bot || bot->GetMapId() != B::MAP_ID || !bot->IsAlive() || !InForgottenPool(bot))
            return false;
        if (!context)
            return true;
        std::optional<DungeonBossInfo> const next =
            context->GetValue<std::optional<DungeonBossInfo>>(DcKey::NextDungeonBoss)->Get();
        uint32 const nextEntry = next.has_value() ? next->entry : 0u;
        DungeonEventProgress const& prog = context->GetValue<DungeonEventProgress&>(DcKey::EventProgress)->Get();
        bool const diveBegun = B::DiveBegun(prog.eventId, prog.stepIndex, prog.instanceId, bot->GetInstanceId());
        return !B::PoolExitHeld(nextEntry, DcRoster::OBJ(B::OBJ_DIVE), SerrakisDone(bot), diveBegun);
    }

    // Detour's corridor from the floor under the bot to the ramp foot. The start
    // is the FLOOR, not the bot: a swimmer's own z snaps to the #7 surface
    // sheet, whose corridor stops at (-783.7,-133.6), short of the ramp.
    std::vector<G3D::Vector3> FloorCorridor(Player* bot, float floorZ)
    {
        Map* map = bot->GetMap();
        dtNavMesh const* mesh = map ? map->GetMapCollisionData().GetMMapData().GetNavMesh() : nullptr;
        if (!mesh)
            return {};
        LongRangePathfinder::RawResult const raw = LongRangePathfinder::BuildCoreFromMesh(
            mesh, B::MAP_ID, bot->GetPositionX(), bot->GetPositionY(), floorZ,
            BFD_FPOOL_RAMP_FOOT.x, BFD_FPOOL_RAMP_FOOT.y, BFD_FPOOL_RAMP_FOOT.z);
        if (!raw.reachable)
            return {};
        return raw.rawPts;
    }
}

DcPoolExit::Pool const& DcBlackfathomDeeps::ForgottenPool()
{
    static DcPoolExit::Pool const pool{BFD_FPOOL_MIN_X, BFD_FPOOL_MAX_X, BFD_FPOOL_MIN_Y, BFD_FPOOL_MAX_Y,
                                       BFD_FPOOL_SURFACE_Z, BFD_FPOOL_MIN_DEPTH,
                                       BFD_FPOOL_RAMP_FOOT, BFD_FPOOL_RAMP_TOP,
                                       /*doneRadius*/ 3.0f, /*floorLift*/ 1.5f};
    return pool;
}

namespace
{
    // The climb out, one tick at a time: build the leg on the first tick, then
    // drive it with the shared raw-path cursor (the authored RawPath's rules).
    // Done the moment the bot is out of the pool — the ramp top, a teleport, a
    // rez — and Blocked (a stall naming the problem) after repeated wedges.
    ObjectiveArriveResult DriveForgottenPoolExit(Player* bot, AiObjectContext* context,
                                                 DungeonBossInfo const& /*info*/)
    {
        using namespace DcRawPathDrive;
        PlayerbotAI* botAI = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
        if (!botAI || !context || bot->GetMapId() != B::MAP_ID)
            return ObjectiveArriveResult::Done;

        DcRunState& run = DcRun::Of(context);
        DcPoolExit::Pool const& pool = DcBlackfathomDeeps::ForgottenPool();
        G3D::Vector3 const pos(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());

        if (!InForgottenPool(bot))
        {
            if (!run.poolExitLeg.empty())
            {
                LOG_INFO("playerbots.dungeonclear",
                         "[DC:{}] forgotten pool: out of the water at ({:.1f},{:.1f},{:.1f}) -> back to the clear",
                         bot->GetName(), pos.x, pos.y, pos.z);
                DcMovement::ResolveEscortConflict(bot);
            }
            run.ClearPoolExit();
            return ObjectiveArriveResult::Done;
        }

        uint32 const now = getMSTime();
        if (run.poolExitLeg.empty())
        {
            std::vector<G3D::Vector3> const corridor = FloorCorridor(bot, FloorUnder(bot));
            run.poolExitLeg = DcPoolExit::BuildLeg(pool, corridor);
            run.poolExitCursor = 0;
            run.poolExitWatch.Reset();
            ++run.poolExits;
            run.SetTestExtra("poolExits", std::to_string(run.poolExits), /*numeric*/ true);
            DcMovement::ResolveEscortConflict(bot);
            LOG_INFO("playerbots.dungeonclear",
                     "[DC:{}] forgotten pool: fell in at ({:.1f},{:.1f},{:.1f}) -> swimming {} pts "
                     "({}) to the ramp (exit {} this run)",
                     bot->GetName(), pos.x, pos.y, pos.z, run.poolExitLeg.size(),
                     corridor.empty() ? "no floor corridor, straight" : "floor corridor", run.poolExits);
        }

        MotionMaster* mm = bot->GetMotionMaster();
        bool const splineRunning =
            mm && mm->GetCurrentMovementGeneratorType() == ESCORT_MOTION_TYPE && bot->isMoving();
        Decision const d = Step(run.poolExitLeg, run.poolExitCursor, pos, pool.doneRadius, splineRunning, now,
                                run.poolExitWatch);
        run.poolExitCursor = d.cursor;
        switch (d.verdict)
        {
            case Verdict::Arrived:
                LOG_INFO("playerbots.dungeonclear", "[DC:{}] forgotten pool: up the ramp -> back to the clear",
                         bot->GetName());
                DcMovement::ResolveEscortConflict(bot);
                run.ClearPoolExit();
                return ObjectiveArriveResult::Done;
            case Verdict::InFlight:
                return ObjectiveArriveResult::Running;
            case Verdict::OffLeg:
                // Knocked or dragged off the leg (a fight in the water): rebuild
                // from where the bot is now.
                LOG_INFO("playerbots.dungeonclear",
                         "[DC:{}] forgotten pool: {:.0f}yd off the leg -> rebuilding it",
                         bot->GetName(), (pos - run.poolExitLeg[run.poolExitCursor]).length());
                run.poolExitLeg.clear();
                return ObjectiveArriveResult::Running;
            case Verdict::Wedged:
                ++run.poolExitWedges;
                run.poolExitWatch.Reset();
                LOG_INFO("playerbots.dungeonclear",
                         "[DC:{}] forgotten pool: no progress toward point {} (wedge {} of {})",
                         bot->GetName(), run.poolExitCursor, run.poolExitWedges, BFD_FPOOL_MAX_WEDGES);
                if (run.poolExitWedges >= BFD_FPOOL_MAX_WEDGES)
                {
                    run.ClearPoolExit();
                    return ObjectiveArriveResult::Blocked;
                }
                DcMovement::ResolveEscortConflict(bot);
                [[fallthrough]];
            case Verdict::Issue:
                break;
        }

        // Spline window from the cursor, Z verbatim (submerged; no navmesh snap).
        Movement::PointsArray pts;
        pts.push_back(pos);
        for (size_t i = run.poolExitCursor;
             i < run.poolExitLeg.size() && pts.size() < DungeonPathFollower::MAX_SPLINE_WINDOW_POINTS; ++i)
            pts.push_back(run.poolExitLeg[i]);
        DcMovement::SplinePath(botAI, pts);
        return ObjectiveArriveResult::Running;
    }
}

void RegisterBlackfathomDeepsEvents(std::vector<DungeonEvent>& out)
{
    namespace B = DcBlackfathomDeeps;

    // --- 1. Off Baron's rocks (OBJ(0), key 2, before Ghamoo-ra) ---------------
    // After his death the party stands on the ridge, the small island, the big
    // island or in the water between them (Spat Back throws anyone in the water
    // onto the nearest dry rock), or already on the trunk. The rocks are navmesh
    // islands with no link, so boss-nav cannot leave one. PARTY-WIDE: every bot
    // on a rock (the launch boxes: BM's hop-link islands) jumps to the south-west
    // corner on the trunk, its pets with it; every other bot walks there (R-1 Q8
    // A: the ring takes in the trunk, and a jump from there would fly through
    // rock); a bot already there is done at once. A jump that falls short in the
    // water walks on; the straggler net lifts a bot still short. The objective
    // arrives anywhere within 55 yd of the corner, which takes in every rock.
    // PERSISTENT: one way (a combat gap must not rewind it).
    auto launch = [](B::RockBox const& b) { return DcJumpLaunchBox{b.minX, b.maxX, b.minY, b.maxY, b.minZ, b.maxZ}; };
    out.push_back(
        EventBuilder(B::MAP_ID, B::EVENT_ROCKS, "Leave Baron Aquanis's rocks")
            .Anchored(B::ORDER_GHAMOORA)
            .Persistent()
            .PartyWide()
            .Jump(B::ROCKS_LANDING.x, B::ROCKS_LANDING.y, B::ROCKS_LANDING.z, B::ROCKS_LANDING_RADIUS)
            .JumpFrom(launch(B::ROCK_RIDGE))
            .JumpFrom(launch(B::ROCK_SMALL))
            .JumpFrom(launch(B::ROCK_BIG))
            .Build());

    // --- 2. The Sarevess passage, both ways (OBJ(1) key 3, OBJ(2) key 4) ------
    // The Wailing Caverns Serpentis pattern with a swim in place of the jump:
    // boss-nav delivers the tank to S0 like any boss, the event swims S0->S4,
    // stock boss-nav takes it the rest of the way on her island (trash +
    // Sarevess at her moved spot). After the kill the second objective brings
    // the party back. PERSISTENT for the one-way reason; the RawPath is
    // idempotent (Done within `arrive` of the last point), the second guard.
    out.push_back(
        EventBuilder(B::MAP_ID, B::EVENT_SAREVESS_IN, "Swim the passage to Lady Sarevess")
            .Anchored(B::ORDER_SAREVESS)
            .Persistent()
            .PartyWide()
            .MoveTo(B::SAREVESS_S0.x, B::SAREVESS_S0.y, B::SAREVESS_S0.z, /*radius*/ 3.0f)
            .RawPath({V(B::SAREVESS_S1), V(B::SAREVESS_S2), V(B::SAREVESS_S3), V(B::SAREVESS_S4)},
                     /*arriveRadius*/ 4.0f).Swim()
            .Build());

    out.push_back(
        EventBuilder(B::MAP_ID, B::EVENT_SAREVESS_OUT, "Swim back to the Pool of Ask'ar")
            .Anchored(B::ORDER_GELIHAST)
            .Persistent()
            .PartyWide()
            .MoveTo(B::SAREVESS_S4.x, B::SAREVESS_S4.y, B::SAREVESS_S4.z, /*radius*/ 3.0f)
            .RawPath({V(B::SAREVESS_S3), V(B::SAREVESS_S2), V(B::SAREVESS_S1), V(B::SAREVESS_S0)},
                     /*arriveRadius*/ 4.0f).Swim()
            .Build());

    // --- 3. The dive to Old Serra'kis (OBJ(4), key 7, after Kelris) -----------
    // Boss-nav walks the tank along the walkway to the spot over the Fathom Stone
    // (the anchor). Water breathing first (the leader's gate: a shaman's or a
    // warlock's spell, else an elixir; D7 also breathes everyone in the pool
    // while he lives), then PARTY-WIDE: each bot settles on the take-off, jumps
    // into the water beside the walkway (released one bot after another from
    // the jump) and swims the user's floor probe, 1.5 yd over the floor, then on
    // to point 4 of his patrol loop inside his arena (BM-B2's ArrivalSpot there;
    // R-1 Q9 A). Between two points the swim is a straight line (split every
    // 12 yd for the spline). Once there the fight is the boss rung's and BM's: he
    // patrols 2.9 to 6.8 yd over the floor through the arrival, so his 12 yd
    // detection pulls on his next lap. The pool exit (event 8) stands down from
    // the jump in until his slot is DONE (B::PoolExitHeld). PERSISTENT: one way.
    out.push_back(
        EventBuilder(B::MAP_ID, B::EVENT_DIVE, "Dive to Old Serra'kis")
            .Anchored(B::ORDER_SERRAKIS)
            .Persistent()
            .PartyWide()
            .EnsureWaterBreathing()
            .MoveTo(B::DIVE_TAKEOFF.x, B::DIVE_TAKEOFF.y, B::DIVE_TAKEOFF.z, B::DIVE_TAKEOFF_RADIUS)
            .Jump(B::DIVE_ENTRY.x, B::DIVE_ENTRY.y, B::DIVE_ENTRY.z, B::DIVE_ENTRY_RADIUS)
            .RawPath(Subdivided({Lifted(B::DIVE_FLOOR_1), Lifted(B::DIVE_FLOOR_2), Lifted(B::DIVE_FLOOR_3),
                                 Lifted(B::DIVE_FLOOR_4), V(B::SERRAKIS_ARRIVAL)}, B::DIVE_POINT_SPACING),
                     B::DIVE_ARRIVE_RADIUS).Swim()
            .Build());

    // --- 4. Light the Fires of Aku'mai (OBJ(3), key 8, before Aku'mai) --------
    // Settle on the anchor (a leading MoveTo marks the event started, RB-83), clear
    // the hall (HANDOFF s3.12, risk 10: the wave spots stand 12 to 16 yd from
    // Shadowmages), then light one fire, kill its wave, repeat; the
    // instance opens the portal once the four fires are lit and no wave unit
    // lives. KillCreatureEngage rather than the passive gate: the adds zone-aggro
    // and run in, but one wedged at its spawn point 43 yd away would otherwise
    // hang the gate; 90 yd from the fires covers both spawn ends. The Snapjaw and
    // Crustacean waves are the rework's copies (301920, 301921), so the kill
    // steps never chase the static stock Snapjaws past the portal. NEVER re-click
    // a lit fire: the click is skipped once GetData(n) reads DONE (the rework's
    // instance answers it), and the event is Persistent so a combat gap cannot
    // rewind to it. The fire clicks search 100 yd and each fire is its own entry,
    // so the wide search cannot pick a wrong one. The objective is also finished
    // by the portal's data 5 reading DONE (a re-entered instance never relights).
    out.push_back(
        EventBuilder(B::MAP_ID, B::EVENT_FIRES, "Light the Fires of Aku'mai")
            .Anchored(B::ORDER_AKUMAI)
            .Persistent()
            .MoveTo(B::FIRES_CENTER.x, B::FIRES_CENTER.y, B::FIRES_CENTER.z, B::FIRES_SETTLE_RADIUS)
            .ClearRadius(B::FIRES_CENTER.x, B::FIRES_CENTER.y, B::FIRES_CENTER.z, B::FIRES_CLEAR_RADIUS,
                         B::FIRES_CLEAR_ZBAND)
            .UseGO(B::GO_FIRE_1, B::FIRES_SEARCH).SkipIfInstanceData(B::DATA_FIRE_1, B::STATE_DONE)
            .KillCreatureEngage(B::NPC_WAVE_SNAPJAW, 1, B::FIRES_WAVE_SEARCH)
            .UseGO(B::GO_FIRE_2, B::FIRES_SEARCH).SkipIfInstanceData(B::DATA_FIRE_2, B::STATE_DONE)
            .KillCreatureEngage(B::NPC_WAVE_SOFTSHELL, 1, B::FIRES_WAVE_SEARCH)
            .UseGO(B::GO_FIRE_3, B::FIRES_SEARCH).SkipIfInstanceData(B::DATA_FIRE_3, B::STATE_DONE)
            .KillCreatureEngage(B::NPC_WAVE_CRUSTACEAN, 1, B::FIRES_WAVE_SEARCH)
            .UseGO(B::GO_FIRE_4, B::FIRES_SEARCH).SkipIfInstanceData(B::DATA_FIRE_4, B::STATE_DONE)
            .KillCreatureEngage(B::NPC_WAVE_SERVANT, 1, B::FIRES_WAVE_SEARCH)
            .WaitForGOState(B::GO_PORTAL, GO_STATE_ACTIVE, /*timeout*/ 60000, B::FIRES_PORTAL_SEARCH)
            .Build());

    // --- 5. Climb out of the Forgotten Pool (conditional, event 8) -----------
    // Fires whenever the tank is in the pool and the run is not diving to or
    // waiting for Old Serra'kis (ForgottenPoolExitDue): a fall off the walkway on
    // the way to Kelris, and the way out after his death (his current, beside
    // the dive's foot and clear of the landing, throws a bot that swims through
    // it onto the walkway for 60 s; this is the ramp for everyone else). The
    // condition going false (up the ramp, or thrown out) is the only "done", so
    // a second fall re-arms it. Steps own movement
    // (the hook issues its own spline). PanelAfterBoss, never PanelBeforeBoss: a
    // Repeatable event never latches, so a BeforeBoss gate would hold the pull at
    // Kelris forever ([[dc-panelbeforeboss-repeatable-permanent-hold]]).
    out.push_back(
        EventBuilder(B::MAP_ID, DcBlackfathomDeeps::EVENT_POOL_EXIT, "Climb out of the Forgotten Pool")
            .Conditional(&ForgottenPoolExitDue)
            .Repeatable()
            .StepsOwnMovement()
            .PanelAfterBoss(DcBlackfathomDeeps::NPC_LORGUS_JETT)
            .Custom(DcBlackfathomDeeps::HOOK_POOL_EXIT)
                .Timeout(DcBlackfathomDeeps::POOL_EXIT_TIMEOUT_MS)
            .Build());
}

void RegisterBlackfathomDeepsHooks(ObjectiveHookRegistry::HookTable& out)
{
    ObjectiveHookRegistry::AddHook(out, DcBlackfathomDeeps::HOOK_POOL_EXIT, &DriveForgottenPoolExit);
}

// --- roster patch ----------------------------------------------------------
// Every anchor on the route's key (B::ORDER_*), never by DBC bit (rule 105). The
// moved, the new and the re-anchored bosses are re-added with their own bits at
// their spots, whatever the database the spawn index read: Baron (no stock spawn
// or encounter row; S0 adds 1170, bit 4), Lady Sarevess (moved by the S0 rev)
// and Old Serra'kis (anchored at the dive's end on the floor under his patrol's
// point 4, not at its first point). The other five keep their derived spawns and
// take their keys in place. Five travel objectives share the key of the boss
// each precedes (an objective sorts first); each is also finished by that
// boss's slot (the fires by the portal's data), so a re-entered instance never
// reruns one. Heroic keeps the entries and bits (1171-1178), so the gate is Any.
// Final order:
//   1 Baron | 2 off the rocks -> Ghamoo-ra | 3 passage in -> Sarevess |
//   4 passage back -> Gelihast | 5 Lorgus | 6 Kelris | 7 dive -> Serra'kis |
//   8 fires -> Aku'mai.
void RegisterBlackfathomDeepsRoster(std::vector<BossRosterPatch>& t)
{
    using namespace DcRoster;
    namespace B = DcBlackfathomDeeps;

    DungeonBossInfo baron = MakeBossWithBit(B::NPC_BARON, B::MAP_ID, "Baron Aquanis", B::BARON_SPOT.x,
                                            B::BARON_SPOT.y, B::BARON_SPOT.z, B::SLOT_BARON, B::ORDER_BARON);
    DungeonBossInfo sarevess = MakeBossWithBit(B::NPC_SAREVESS, B::MAP_ID, "Lady Sarevess", B::SAREVESS_SPOT.x,
                                               B::SAREVESS_SPOT.y, B::SAREVESS_SPOT.z, B::SLOT_SAREVESS,
                                               B::ORDER_SAREVESS);
    DungeonBossInfo serrakis = MakeBossWithBit(B::NPC_SERRAKIS, B::MAP_ID, "Old Serra'kis", B::SERRAKIS_ARRIVAL.x,
                                               B::SERRAKIS_ARRIVAL.y, B::SERRAKIS_ARRIVAL.z, B::SLOT_SERRAKIS,
                                               B::ORDER_SERRAKIS);

    DungeonBossInfo rocks = MakeObjective(OBJ(B::OBJ_ROCKS), B::SLOT_GHAMOORA, B::MAP_ID,
                                          "Leave Baron Aquanis's rocks", B::ROCKS_LANDING.x, B::ROCKS_LANDING.y,
                                          B::ROCKS_LANDING.z, B::ROCKS_ARRIVE_RADIUS, /*gateEntry*/ 0, /*hook*/ 0,
                                          B::EVENT_ROCKS, B::ORDER_GHAMOORA);
    rocks.doneBossStateIndex = static_cast<int32>(B::SLOT_GHAMOORA);

    DungeonBossInfo passageIn = MakeObjective(OBJ(B::OBJ_SAREVESS_IN), B::SLOT_SAREVESS, B::MAP_ID,
                                              "Dive into the passage to Lady Sarevess", B::SAREVESS_S0.x,
                                              B::SAREVESS_S0.y, B::SAREVESS_S0.z, /*arriveRadius*/ 6.0f,
                                              /*gateEntry*/ 0, /*hook*/ 0, B::EVENT_SAREVESS_IN, B::ORDER_SAREVESS);
    passageIn.doneBossStateIndex = static_cast<int32>(B::SLOT_SAREVESS);

    DungeonBossInfo passageOut = MakeObjective(OBJ(B::OBJ_SAREVESS_OUT), B::SLOT_GELIHAST, B::MAP_ID,
                                               "Swim back to the Pool of Ask'ar", B::SAREVESS_S4.x,
                                               B::SAREVESS_S4.y, B::SAREVESS_S4.z, /*arriveRadius*/ 6.0f,
                                               /*gateEntry*/ 0, /*hook*/ 0, B::EVENT_SAREVESS_OUT,
                                               B::ORDER_GELIHAST);
    passageOut.doneBossStateIndex = static_cast<int32>(B::SLOT_GELIHAST);

    DungeonBossInfo dive = MakeObjective(OBJ(B::OBJ_DIVE), B::SLOT_SERRAKIS, B::MAP_ID, "Dive to Old Serra'kis",
                                         B::DIVE_TAKEOFF.x, B::DIVE_TAKEOFF.y, B::DIVE_TAKEOFF.z,
                                         B::DIVE_OBJECTIVE_RADIUS, /*gateEntry*/ 0, /*hook*/ 0, B::EVENT_DIVE,
                                         B::ORDER_SERRAKIS);
    dive.doneBossStateIndex = static_cast<int32>(B::SLOT_SERRAKIS);

    DungeonBossInfo fires = MakeObjective(OBJ(B::OBJ_FIRES), B::SLOT_AKUMAI, B::MAP_ID, "Light the Fires of Aku'mai",
                                          B::FIRES_CENTER.x, B::FIRES_CENTER.y, B::FIRES_CENTER.z,
                                          B::FIRES_ARRIVE_RADIUS, /*gateEntry*/ 0, /*hook*/ 0, B::EVENT_FIRES,
                                          B::ORDER_AKUMAI);
    fires.doneBossStateIndex = static_cast<int32>(B::SLOT_AKUMAI);
    fires.doneInstanceDataId = static_cast<int32>(B::DATA_AKUMAI_EVENT);
    fires.doneInstanceDataValue = B::STATE_DONE;

    BossRosterPatch p;
    p.mapId = B::MAP_ID;
    p.reorder = {
        { B::NPC_GHAMOORA, B::ORDER_GHAMOORA },
        { B::NPC_GELIHAST, B::ORDER_GELIHAST },
        { B::NPC_LORGUS, B::ORDER_LORGUS },
        { B::NPC_KELRIS, B::ORDER_KELRIS },
        { B::NPC_AKUMAI, B::ORDER_AKUMAI },
    };
    p.remove = { B::NPC_BARON, B::NPC_SAREVESS, B::NPC_SERRAKIS };
    p.add = { baron, rocks, passageIn, sarevess, passageOut, dive, serrakis, fires };
    t.push_back(std::move(p));
}
