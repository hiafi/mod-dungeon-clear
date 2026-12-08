/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include <cstdint>
#include <list>
#include <map>
#include <mutex>

#include "Creature.h"
#include "Log.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Timer.h"

#include "Ai/Dungeon/DungeonClear/Action/DungeonClearActions.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DireMaulData.h"
#include "Ai/Dungeon/DungeonClear/DcRunState.h"
#include "Ai/Dungeon/DungeonClear/Trigger/DungeonClearTriggers.h"
#include "Ai/Dungeon/DungeonClear/Util/DcLeaderSignal.h"
#include "Ai/Dungeon/DungeonClear/Util/DcRun.h"

// Dire Maul North, Captain Kromcrush: the bot side of HANDOFF s10 R16. No health
// floor holds him at 12%; a bot group earns his favor by bringing the next
// waiting rank of his squad in early, so the squad dies before the hold line
// (the BM damage hold keeps the DPS off him below 12% while a member stands).
// F-1e's contract (boss_captain_kromcrush_rework.cpp PollRunInto): a player
// within 8yd of a waiting member pulls that member's whole rank, and
// RankPullSpot(g) is the center-line spot 5yd short of rank g that reaches only
// rank g. The decision is DcDireMaul::ShouldPullNextRank (DireMaulData.h).
//
// THE LEADER TANK PULLS: the run-into rank attacks whoever ran into it, so the
// tank takes the rank on its own body (no threat to win back) and drags him
// along. One member, the elected leader of a running, unpaused clear, so a group
// led by a human never sees it. BM's mechanic moves (ACTION_EMERGENCY + 6) still
// outrank the walk, so a telegraph on the way wins.
namespace
{
    namespace D = DcDireMaul;

    constexpr float SCAN_YD = 120.0f;   // the hall: him to the far rank and back

    struct RankPullView
    {
        bool pull = false;
        int rank = -1;
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    // When each instance's fight with him was first seen (the leader's tick), so
    // the tank gets its first seconds on him before it walks. Keyed by instance:
    // two Dire Maul instances tick on different map threads.
    std::mutex g_kromcrushMutex;
    std::map<uint32, uint32> g_fightSeenMs;
    std::map<uint32, int> g_lastLoggedRank;

    uint32 FightMs(Player* bot, bool fighting)
    {
        uint32 const now = getMSTime();
        std::lock_guard<std::mutex> lock(g_kromcrushMutex);
        if (!fighting)
        {
            g_fightSeenMs.erase(bot->GetInstanceId());
            g_lastLoggedRank.erase(bot->GetInstanceId());
            return 0;
        }
        auto const it = g_fightSeenMs.try_emplace(bot->GetInstanceId(), now).first;
        return getMSTimeDiff(it->second, now);
    }

    // Logs once per rank, so a walk that takes several ticks is one line.
    bool FirstLogFor(Player* bot, int rank)
    {
        std::lock_guard<std::mutex> lock(g_kromcrushMutex);
        auto const [it, fresh] = g_lastLoggedRank.try_emplace(bot->GetInstanceId(), rank);
        if (!fresh && it->second == rank)
            return false;
        it->second = rank;
        return true;
    }

    RankPullView Probe(Player* bot, PlayerbotAI* botAI)
    {
        RankPullView v;
        if (!bot || !botAI || bot->isDead() || bot->GetMapId() != D::MAP_ID)
            return v;
        DcRunState const& st = DcRun::Of(botAI);
        if (!st.enabled || st.paused || !DcLeaderSignal::IsDungeonClearLeader(bot))
            return v;

        Creature* boss = bot->FindNearestCreature(D::NPC_KROMCRUSH, SCAN_YD, /*alive*/ true);
        bool const fighting = boss && boss->IsInCombat() && bot->IsInCombat()
            && boss->GetInstanceId() == bot->GetInstanceId();
        uint32 const fightMs = FightMs(bot, fighting);
        if (!fighting)
            return v;

        uint32 squadFighting = 0;
        int next = -1;
        Creature const* nextMember = nullptr;
        for (uint32 entry = D::NPC_SQUAD_FIRST; entry <= D::NPC_SQUAD_LAST; ++entry)
        {
            std::list<Creature*> members;
            boss->GetCreatureListWithEntryInGrid(members, entry, SCAN_YD);
            for (Creature* c : members)
            {
                if (!c || !c->IsAlive())
                    continue;
                if (c->IsInCombat())
                {
                    ++squadFighting;
                    continue;
                }
                if (c->GetPositionY() < D::SQUAD_MIN_Y || c->GetPositionY() > D::SQUAD_MAX_Y)
                    continue;
                int const rank = D::RankOfX(c->GetPositionX());
                if (rank >= 0 && (next < 0 || rank < next))
                {
                    next = rank;
                    nextMember = c;
                }
            }
        }
        if (!D::ShouldPullNextRank(true, fightMs, squadFighting, next) || !nextMember)
            return v;

        v.pull = true;
        v.rank = next;
        v.x = D::RankPullX(uint32(next));
        v.y = D::RankPullY();
        v.z = nextMember->GetPositionZ();
        return v;
    }
}

bool DungeonClearKromcrushRankPullTrigger::IsActive()
{
    // Map first: registered on every bot, and everywhere outside Dire Maul it
    // must cost one integer compare.
    if (!bot || bot->isDead() || bot->GetMapId() != D::MAP_ID)
        return false;
    if (bot->HasUnitState(UNIT_STATE_STUNNED | UNIT_STATE_FLEEING | UNIT_STATE_CONFUSED | UNIT_STATE_ROOT))
        return false;
    RankPullView const v = Probe(bot, botAI);
    // On the spot the run-into does the rest: hand the tick back.
    return v.pull && bot->GetExactDist2d(v.x, v.y) > D::SQUAD_PULL_ARRIVE_YD;
}

bool DungeonClearKromcrushRankPullAction::Execute(Event /*event*/)
{
    if (!bot || !botAI)
        return false;
    RankPullView const v = Probe(bot, botAI);
    if (!v.pull || bot->GetExactDist2d(v.x, v.y) <= D::SQUAD_PULL_ARRIVE_YD)
        return false;  // raced clear between the trigger and here, or already there
    if (FirstLogFor(bot, v.rank))
        LOG_INFO("playerbots.dungeonclear",
                 "[DC:{}] Kromcrush: no squad member stands, pulling rank {} early from ({:.1f}, {:.1f})",
                 bot->GetName(), v.rank + 1, v.x, v.y);
    return DcMoveTo(bot->GetMapId(), v.x, v.y, v.z, /*idle*/ false, /*react*/ false, /*normal_only*/ false,
                    /*exact_waypoint*/ true, MovementPriority::MOVEMENT_COMBAT);
}
