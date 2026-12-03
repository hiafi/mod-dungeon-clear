/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#ifndef _PLAYERBOT_DCPULLGATHER_H
#define _PLAYERBOT_DCPULLGATHER_H

#include <cstddef>
#include <cstdint>
#include <vector>

class AiObjectContext;
class Player;
struct DungeonBossInfo;

// PULL GATHER: the pre-boss regroup, moved out to the boss's aggro edge and
// tightened, for a boss whose ENGAGEMENT itself pulls the whole party.
//
// The generic pre-boss regroup (BossRegroupHolds in DungeonClearTriggers.cpp)
// asks every bot to be within DC_BOSS_REGROUP_RANGE (20yd) of the tank, and only
// once the tank is at the boss engage range. Two things make that wrong for a boss
// that zones the party in and punishes distance at the pull:
//
//   * the tank can cross the boss's aggro edge before any at-boss gate is asked:
//     the corridor scan nominates the next boss itself as blocking trash and the
//     engage-trash walk-in carries the tank straight in (heroic Gnomeregan,
//     tr-20261203-040040-8: the Mobile Alert System engaged the tank at 21.6yd
//     with the other four 44-50yd back; his DoZoneInCombat put them all on his
//     threat list and his 30yd cameras spotted all four 0.5s later);
//   * 20yd behind a tank standing at a 22yd aggro edge is still 40yd out.
//
// So for a boss with a row here, the regroup arms as soon as the tank is within the
// boss's aggro sphere (the same AggroReach + PullEnRouteMargin sphere the Advance
// glide is truncated at) plus `standoffBuffer`. The tank holds there, out of
// combat, until every living bot is within `radius` of it and every bot healer
// sees it, then walks in. Same latch as the generic regroup (DcRunState::
// bossRegroup), so the followers' scout-lag and camp hold stand down for it with
// no new follower code, and the at-boss regroup for the same boss reads the same
// released latch.
//
// Never a deadlock: bounded by `timeoutMs`; released at once when the boss is
// already fighting; a dead member, a member in combat, a member on another map and
// a real player are never waited on (an unreachable one is what the timeout is
// for). The tank's own combat needs no rule: the driving ladder that asks this
// stands down in a real fight (DcCombatFlag::MayDrive).
//
// SCOPED, not generic. A tight gather at every boss would add up to `timeoutMs`
// per boss to every built dungeon, and the generic 20yd regroup already covers an
// ordinary pull. Only bosses whose engagement pulls the whole party AND punishes a
// late arrival carry a row.
namespace DcPullGather
{
    struct Row
    {
        std::uint32_t mapId = 0;
        std::uint32_t bossEntry = 0;
        float radius = 0.0f;          // every living bot within this of the tank
        std::uint32_t timeoutMs = 0;  // the whole gather, from the tank's arrival
        float standoffBuffer = 0.0f;  // yards outside the aggro sphere the tank holds
    };

    // The row for this boss, or nullptr (no gather: the generic regroup applies).
    Row const* Find(std::uint32_t mapId, std::uint32_t bossEntry);

    // Every row, for the tests.
    std::vector<Row> const& All();

    // Pure: is the tank close enough to the boss for the gather to apply? The
    // sphere is the Advance glide's bystander sphere for the boss.
    inline bool InStandoff(float tankToBoss, float aggroSphere, float standoffBuffer)
    {
        return tankToBoss <= aggroSphere + standoffBuffer;
    }

    // One living, same-map bot member as the gather sees it.
    struct MemberSample
    {
        float distToTank = 0.0f;
        bool inCombat = false;
        bool healerWithoutLos = false;  // a bot healer that cannot see the tank
    };

    struct PartyRead
    {
        bool gathered = false;  // nobody out of `radius`, every healer sees the tank
        int straggler = -1;     // the first member keeping the gather open (-1 = none)
    };

    // Pure: the party half of the gather. A member in combat is not waited on (it
    // is fighting something, and the leader-assist rung owns that); a straggler is
    // a member out of `radius`, or a bot healer without sight of the tank.
    inline PartyRead ReadParty(std::vector<MemberSample> const& members, float radius)
    {
        PartyRead r;
        for (std::size_t i = 0; i < members.size(); ++i)
        {
            MemberSample const& m = members[i];
            if (m.inCombat)
                continue;
            if (m.distToTank > radius || m.healerWithoutLos)
            {
                r.straggler = static_cast<int>(i);
                break;
            }
        }
        r.gathered = r.straggler < 0;
        return r;
    }

    // Does the gather hold the tank this tick? Advances the shared regroup latch
    // (DcRunState::bossRegroup) and logs its edges; safe to call more than once
    // per tick. False (and the latch untouched) for a boss with no row, a boss not
    // spawned or dead, or a tank not yet at the standoff.
    bool Holds(Player* tank, AiObjectContext* context, DungeonBossInfo const& next);
}

#endif  // _PLAYERBOT_DCPULLGATHER_H
