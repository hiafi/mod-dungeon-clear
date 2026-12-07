/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "DcPullGather.h"

#include <string>

#include "DcRun.h"
#include "Ai/Dungeon/DungeonClear/Data/DungeonBossInfo.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonEventTables.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/StockadeData.h"
#include "Ai/Dungeon/DungeonClear/Settings/DcSettings.h"
#include "Ai/Dungeon/DungeonClear/Util/DcEngageGeometry.h"
#include "Ai/Dungeon/DungeonClear/Util/DcTargeting.h"
#include "Ai/Dungeon/DungeonClear/Util/DungeonClearMath.h"
#include "Ai/Dungeon/DungeonClear/Util/DungeonClearTuning.h"
#include "Creature.h"
#include "Group.h"
#include "Log.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Timer.h"

namespace DcPullGather
{
    std::vector<Row> const& All()
    {
        static std::vector<Row> const rows = {
            // Gnomeregan, the Mobile Alert System: his engage zones in the hall
            // (250yd) and his cameras watch anyone on his threat list past 30yd
            // (gnomeregan-build STAGE-HEROIC-1 DIAG, fix B; since HEROIC-1 they warn
            // first, Spot only after a 2s hold and never in the pull's first 5s, and
            // a camera Spot no longer costs the heroic Self-destruct clock).
            // The gather arms on the first tick inside the standoff (sphere 21.9 +
            // buffer 3 = 24.9yd; the Advance glide stops at sphere + 1yd edge
            // backoff = 22.9yd, so it always crosses it) and releases with every
            // bot within 5yd of the tank: 21.9 + 3 + 5 = 29.9yd, so the party stands
            // inside his 30yd camera line when he is tagged. With buffer 5 and
            // radius 8 the tank parked at 26yd and members zoned in at 30-34yd; the
            // heroic lights then kept them out past the 5s grace (STAGE-HEROIC-6
            // GN2 DIAG, fix C). Keep standoffBuffer + sphere + radius <= 30.
            { DcGnomeregan::MAP_ID, DcGnomeregan::NPC_ALERT_SYSTEM, /*radius*/ 5.0f, /*timeoutMs*/ 15000,
              /*standoffBuffer*/ 3.0f },
            // The Stockade, Hamhock and Bazil: both fight in Hamhock's round hall, and a
            // party left in the corridor while the tank walks in is a tank fighting alone
            // (tr-20261207-105915-2). See DcStockade::GATHER_* for the geometry.
            { DcStockade::MAP_ID, DcStockade::NPC_HAMHOCK, DcStockade::GATHER_RADIUS, DcStockade::GATHER_TIMEOUT_MS,
              DcStockade::GATHER_STANDOFF_BUFFER },
            { DcStockade::MAP_ID, DcStockade::NPC_BAZIL, DcStockade::GATHER_RADIUS, DcStockade::GATHER_TIMEOUT_MS,
              DcStockade::GATHER_STANDOFF_BUFFER },
        };
        return rows;
    }

    Row const* Find(std::uint32_t mapId, std::uint32_t bossEntry)
    {
        for (Row const& row : All())
            if (row.mapId == mapId && row.bossEntry == bossEntry)
                return &row;
        return nullptr;
    }

    bool Holds(Player* tank, AiObjectContext* context, DungeonBossInfo const& next)
    {
        if (!tank || !context || next.kind != DungeonAnchorKind::Boss)
            return false;
        Row const* row = Find(tank->GetMapId(), next.entry);
        if (!row)
            return false;
        Creature* const boss = DcTargeting::GetLiveBoss(tank, context, next.entry);
        if (!boss || !boss->IsAlive())
            return false;

        // The Advance glide's bystander sphere for this boss: the gather arms just
        // outside it, so the tank is parked out of combat while the party closes.
        float const sphere =
            DcEngageGeometry::AggroReach(tank, boss, DcSettings::GetFloat(tank, "PullEnRouteMargin"));
        float const tankToBoss = tank->GetExactDist(boss);
        if (!InStandoff(tankToBoss, sphere, row->standoffBuffer))
            return false;

        std::vector<MemberSample> members;
        std::vector<Player*> players;
        if (Group* group = tank->GetGroup())
        {
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            {
                Player* member = ref->GetSource();
                if (!member || member == tank || member->isDead() || member->GetMapId() != tank->GetMapId() ||
                    !GET_PLAYERBOT_AI(member))
                    continue;   // a corpse, another map or a real player is never waited on
                MemberSample s;
                s.distToTank = tank->GetExactDist(member);
                s.inCombat = member->IsInCombat();
                s.healerWithoutLos = PlayerbotAI::IsHeal(member) && !member->IsWithinLOSInMap(tank);
                members.push_back(s);
                players.push_back(member);
            }
        }
        PartyRead const read = ReadParty(members, row->radius);
        bool const bossInCombat = boss->IsInCombat();
        Player* const straggler = read.straggler >= 0 ? players[static_cast<std::size_t>(read.straggler)] : nullptr;

        DungeonClearMath::BossRegroupLatch& latch = DcRun::Of(context).bossRegroup;
        bool const wasHolding = latch.sinceMs != 0 && !latch.released && latch.entry == next.entry;
        uint32 const now = getMSTime();
        bool const hold = DungeonClearMath::ShouldHoldBossRegroup(bossInCombat, read.gathered, next.entry, now,
                                                                  row->timeoutMs, DC_BOSS_REGROUP_STALE_MS, latch);

        // Edges only: arm, release, timeout.
        if (hold && latch.sinceMs == (now != 0 ? now : 1u))
            LOG_INFO("playerbots.dungeonclear",
                     "[DC:{}] pull gather: holding at {:.1f}yd from {} (aggro sphere {:.1f}yd) until the party "
                     "is within {:.0f}yd — {} is {:.1f}yd away{}",
                     tank->GetName(), tankToBoss, next.name, sphere, row->radius,
                     straggler ? straggler->GetName() : "?", straggler ? tank->GetExactDist(straggler) : 0.0f,
                     straggler && PlayerbotAI::IsHeal(straggler) && !straggler->IsWithinLOSInMap(tank)
                         ? " with no line of sight"
                         : "");
        else if (!hold && wasHolding && latch.released)
            LOG_INFO("playerbots.dungeonclear", "[DC:{}] pull gather: {} after {} ms at {:.1f}yd from {}{}",
                     tank->GetName(),
                     bossInCombat ? "boss already fighting" : (straggler ? "timed out" : "party gathered"),
                     now - latch.sinceMs, tankToBoss, next.name,
                     !bossInCombat && straggler ? (" — pulling anyway, " + straggler->GetName() + " not in")
                                                : std::string());
        return hold;
    }

    bool TrashPathRefused(Player* tank, AiObjectContext* context, DungeonBossInfo const& next,
                          std::uint32_t targetEntry)
    {
        if (!tank || !context || next.kind != DungeonAnchorKind::Boss)
            return false;
        Row const* row = Find(tank->GetMapId(), next.entry);
        if (TrashPathMayOpen(row != nullptr, targetEntry == next.entry, /*released*/ false))
            return false;   // not a gather boss, or not him: the trash path is untouched

        // Advance the latch exactly as Advance's hook does (it arms inside the
        // standoff), so this read is never a tick behind it.
        bool const holding = Holds(tank, context, next);

        DcRunState& run = DcRun::Of(context);
        DungeonClearMath::BossRegroupLatch const& latch = run.bossRegroup;
        uint32 const now = getMSTime();
        bool const latchReleased = latch.entry == next.entry && latch.released &&
                                   DungeonClearMath::IsBossRegroupActive(latch, now, DC_BOSS_REGROUP_STALE_MS);
        Creature* const boss = DcTargeting::GetLiveBoss(tank, context, next.entry);
        bool const bossInCombat = boss && boss->IsInCombat();

        // The refusal clock (see StepTrashPathClock for its stale window).
        TrashPathClock& clock = run.pullGatherTrashClock;
        TrashPathClockStep const step = StepTrashPathClock(clock, next.entry, now, TrashPathClockStaleMs);
        bool const fresh = step.fresh;
        uint32 const waited = step.waitedMs;

        bool const released = TrashPathReleased(latchReleased, bossInCombat, holding, waited, row->timeoutMs);
        if (!released && fresh)
            LOG_INFO("playerbots.dungeonclear",
                     "[DC:{}] pull gather: trash path stands down for {} at {:.1f}yd until the gather releases "
                     "(Advance carries the tank to the standoff)",
                     tank->GetName(), next.name, boss ? tank->GetExactDist(boss) : 0.0f);
        else if (released && !latchReleased && !bossInCombat && !clock.escapeLogged)
        {
            clock.escapeLogged = true;
            LOG_INFO("playerbots.dungeonclear",
                     "[DC:{}] pull gather: never armed for {} after {} ms ({:.1f}yd) -> letting the trash path "
                     "open him",
                     tank->GetName(), next.name, waited, boss ? tank->GetExactDist(boss) : 0.0f);
        }
        return !TrashPathMayOpen(true, true, released);
    }
}
