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

    // TRASH PATH vs the gather. The corridor scan nominates the next boss himself as
    // blocking trash out to DC_CORRIDOR_LOOKAHEAD (35yd), and engage-trash opens him
    // with the tank's ranged opener (Shoot/Throw, 8-30yd) from wherever it stands.
    // Gating that on Holds left 26.9-30yd open, because Holds is false outside the
    // standoff (then sphere 21.9 + buffer 5): heroic Gnomeregan tr-20261203-124831-2 tagged
    // the Alert System from 29.3yd with the party 23.6yd behind, and the gather never
    // armed. So for a boss with a row the trash path waits on the gather itself, not
    // on the standoff distance: Advance carries the tank in (its glide is truncated
    // at the sphere, so it crosses the standoff and arms the gather), and the at-boss
    // engage or this path opens him once the latch is released.
    //
    // Pure: may the engage-trash path open `target`? Only the next boss with a
    // gather row, before his gather is released, is refused.
    inline bool TrashPathMayOpen(bool hasGatherRow, bool isNextBoss, bool released)
    {
        return !hasGatherRow || !isNextBoss || released;
    }

    // Pure: is the gather done with the trash path for this boss? Never a deadlock:
    // a released latch (party in, the row's timeout, or a fight) and a boss already
    // fighting both release; while the gather holds, its own timeout bounds the wait;
    // short of the standoff (the gather never arms: an unreachable spot, a glide that
    // keeps re-planning) the wait is bounded by `capMs` from the first refusal.
    inline bool TrashPathReleased(bool latchReleased, bool bossInCombat, bool gatherHolding,
                                  std::uint32_t unarmedWaitMs, std::uint32_t capMs)
    {
        if (latchReleased || bossInCombat)
            return true;
        if (gatherHolding)
            return false;
        return unarmedWaitMs >= capMs;
    }

    // The refusal clock behind `unarmedWaitMs`: first and last tick the trash path
    // was refused for `entry`. Goes stale (a fresh wait) when nobody asks for a while.
    struct TrashPathClock
    {
        std::uint32_t entry = 0;
        std::uint32_t sinceMs = 0;
        std::uint32_t lastMs = 0;
        bool escapeLogged = false;
    };

    // Wider stale window than the regroup latch: the blocking-trash trigger only asks
    // while the between-pulls gate is green, and a loot or rest blip must not hand the
    // cap a fresh start every time.
    inline constexpr std::uint32_t TrashPathClockStaleMs = 5000;

    struct TrashPathClockStep
    {
        std::uint32_t waitedMs = 0;   // since the first refusal of this wait
        bool fresh = false;           // this ask started a new wait
    };

    // Pure: advance the refusal clock for an ask about `entry` at `nowMs`. Continuous
    // asks accumulate; a new boss entry, a gap over `staleMs` since the last ask, or a
    // getMSTime wrap (`nowMs` before the last ask) restart it. 0 is the unset sentinel,
    // so a stamp of 0 is stored as 1. The "never deadlocks" bound rests on this.
    inline TrashPathClockStep StepTrashPathClock(TrashPathClock& clock, std::uint32_t entry,
                                                 std::uint32_t nowMs, std::uint32_t staleMs)
    {
        std::uint32_t const stamp = nowMs != 0 ? nowMs : 1u;
        TrashPathClockStep step;
        step.fresh = clock.entry != entry || clock.lastMs == 0 || nowMs < clock.lastMs ||
                     nowMs - clock.lastMs > staleMs;
        if (step.fresh)
            clock = TrashPathClock{entry, stamp, 0u, false};
        clock.lastMs = stamp;
        step.waitedMs = nowMs >= clock.sinceMs ? nowMs - clock.sinceMs : 0u;
        return step;
    }

    // Must the engage-trash path (trigger and action) stand down for `target`? Advances
    // the gather latch the way Holds does and the refusal clock, logs the refusal and
    // a cap escape once each. False for every boss without a row and every other target.
    bool TrashPathRefused(Player* tank, AiObjectContext* context, DungeonBossInfo const& next,
                          std::uint32_t targetEntry);
}

#endif  // _PLAYERBOT_DCPULLGATHER_H
