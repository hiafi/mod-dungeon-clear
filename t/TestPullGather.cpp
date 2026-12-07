/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include <cmath>
#include <cstdint>

#include "gtest/gtest.h"

#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonEventTables.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/StockadeData.h"
#include "Ai/Dungeon/DungeonClear/Util/DcPullGather.h"
#include "Ai/Dungeon/DungeonClear/Util/DungeonClearMath.h"
#include "Ai/Dungeon/DungeonClear/Util/DungeonClearTuning.h"

using DcPullGather::MemberSample;
using DcPullGather::ReadParty;

namespace
{
    MemberSample At(float dist, bool inCombat = false, bool healerWithoutLos = false)
    {
        MemberSample m;
        m.distToTank = dist;
        m.inCombat = inCombat;
        m.healerWithoutLos = healerWithoutLos;
        return m;
    }
}

TEST(DcPullGatherTest, TheAlertSystemCarriesItsRow)
{
    DcPullGather::Row const* row = DcPullGather::Find(DcGnomeregan::MAP_ID, DcGnomeregan::NPC_ALERT_SYSTEM);
    ASSERT_NE(row, nullptr);
    EXPECT_FLOAT_EQ(row->radius, 5.0f);
    EXPECT_EQ(row->timeoutMs, 15000u);
    EXPECT_FLOAT_EQ(row->standoffBuffer, 3.0f);
    // Bounded like the regroup it extends, never longer.
    EXPECT_LE(row->timeoutMs, DC_BOSS_REGROUP_TIMEOUT_MS);
    // Tighter than the generic regroup, or it would gather nobody new.
    EXPECT_LT(row->radius, DC_BOSS_REGROUP_RANGE);
    // Scoped: the other Gnomeregan bosses and the stock Alert trash keep the
    // generic regroup.
    EXPECT_EQ(DcPullGather::Find(DcGnomeregan::MAP_ID, DcGnomeregan::NPC_THERMAPLUGG), nullptr);
    EXPECT_EQ(DcPullGather::Find(DcGnomeregan::MAP_ID, DcGnomeregan::NPC_STOCK_ALERT), nullptr);
    EXPECT_EQ(DcPullGather::Find(0, DcGnomeregan::NPC_ALERT_SYSTEM), nullptr);
    // Gnomeregan's Alert System and the Stockade's two hall bosses (below).
    EXPECT_EQ(DcPullGather::All().size(), 3u);
}

TEST(DcPullGatherTest, StandoffIsTheAggroSpherePlusTheBuffer)
{
    // Run 1: the sphere was 21.9yd and the boss engaged the tank at 21.6yd.
    EXPECT_TRUE(DcPullGather::InStandoff(26.9f, 21.9f, 5.0f));
    EXPECT_TRUE(DcPullGather::InStandoff(21.6f, 21.9f, 5.0f));
    EXPECT_FALSE(DcPullGather::InStandoff(27.0f, 21.9f, 5.0f));
    EXPECT_FALSE(DcPullGather::InStandoff(49.1f, 21.9f, 5.0f));
}

TEST(DcPullGatherTest, AlertGatherReleasesInsideTheCameraLine)
{
    // STAGE-HEROIC-6 GN2 DIAG, fix C: with buffer 5 and radius 8 the tank armed at
    // 26.0yd and the party zoned in at 30.0-33.5yd, past his 30yd cameras.
    DcPullGather::Row const* row = DcPullGather::Find(DcGnomeregan::MAP_ID, DcGnomeregan::NPC_ALERT_SYSTEM);
    ASSERT_NE(row, nullptr);
    float const sphere = 21.9f;      // AggroReach + PullEnRouteMargin, live
    float const cameraLine = 30.0f;  // the cameras watch past this
    // Worst case at the release: tank on the standoff edge, a member `radius` beyond it.
    EXPECT_LE(sphere + row->standoffBuffer + row->radius, cameraLine);
    EXPECT_TRUE(DcPullGather::InStandoff(24.9f, sphere, row->standoffBuffer));
    EXPECT_FALSE(DcPullGather::InStandoff(25.0f, sphere, row->standoffBuffer));
    // The old park spot no longer arms: Advance glides on.
    EXPECT_FALSE(DcPullGather::InStandoff(26.0f, sphere, row->standoffBuffer));
    // Advance still crosses the standoff: its glide is truncated on the sphere edge
    // plus the edge backoff, which is inside the standoff, so the gather arms.
    EXPECT_TRUE(DcPullGather::InStandoff(sphere + DC_AVOID_EDGE_BACKOFF, sphere, row->standoffBuffer));
    EXPECT_LT(DC_AVOID_EDGE_BACKOFF, row->standoffBuffer);
    // Follow-tank trails at the shipped FollowDistance 1.5 (<= 6yd), so the radius is
    // reachable; a release at the radius is gathered, just past it is not.
    EXPECT_TRUE(ReadParty({At(1.5f), At(5.0f)}, row->radius).gathered);
    EXPECT_FALSE(ReadParty({At(1.5f), At(5.1f)}, row->radius).gathered);
}

// The Stockade (CLEAR1, tr-20261207-105915-2): the party stood in the wing corridor
// 18 to 34yd from Hamhock's hall while the tank fought him alone. Hamhock and Bazil
// gather; the Stockade's other bosses keep the generic regroup.
TEST(DcPullGatherTest, StockadeHallBossesGatherTheParty)
{
    namespace S = DcStockade;
    for (std::uint32_t const entry : { S::NPC_HAMHOCK, S::NPC_BAZIL })
    {
        DcPullGather::Row const* row = DcPullGather::Find(S::MAP_ID, entry);
        ASSERT_NE(row, nullptr) << entry;
        EXPECT_LE(row->timeoutMs, DC_BOSS_REGROUP_TIMEOUT_MS);
        EXPECT_LT(row->radius, DC_BOSS_REGROUP_RANGE);
        EXPECT_GT(row->standoffBuffer, DC_AVOID_EDGE_BACKOFF);   // the glide's stop arms it
    }
    for (std::uint32_t const entry : { S::NPC_TARGORR, S::NPC_BRUEGAL, S::NPC_DEXTREN, S::NPC_KAM })
        EXPECT_EQ(DcPullGather::Find(S::MAP_ID, entry), nullptr) << entry;

    // The release never wakes him: the tank parks on the aggro sphere's edge (notice
    // 13yd at 24 vs 25, both reaches about 1.5yd, AggroRangeMargin 2, PullEnRouteMargin
    // 4) and the nearest member stands `radius` closer.
    DcPullGather::Row const* row = DcPullGather::Find(S::MAP_ID, S::NPC_HAMHOCK);
    float const notice = S::BOSS_DETECTION + 1.0f;
    float const sphere = notice + 1.5f + 1.5f + 2.0f + 4.0f;
    EXPECT_TRUE(DcPullGather::InStandoff(sphere + DC_AVOID_EDGE_BACKOFF, sphere, row->standoffBuffer));
    EXPECT_GT(sphere + DC_AVOID_EDGE_BACKOFF - row->radius, notice + 2.0f);

    // Bazil's park spot is on the line from his spawn to the hall's center, in the
    // hall: the party gathered there stands on his fight's floor before the tag.
    float const dx = S::HALL_CENTER.x - S::BAZIL_SPAWN.x;
    float const dy = S::HALL_CENTER.y - S::BAZIL_SPAWN.y;
    float const len = std::sqrt(dx * dx + dy * dy);
    float const park = sphere + DC_AVOID_EDGE_BACKOFF;
    float const px = S::BAZIL_SPAWN.x + dx / len * park;
    float const py = S::BAZIL_SPAWN.y + dy / len * park;
    float const fromCenter = std::sqrt((px - S::HALL_CENTER.x) * (px - S::HALL_CENTER.x) +
                                       (py - S::HALL_CENTER.y) * (py - S::HALL_CENTER.y));
    EXPECT_LE(fromCenter + row->radius, S::HALL_RADIUS + 0.5f);
}

TEST(DcPullGatherTest, StragglerPastTheRadiusHoldsTheGather)
{
    // Run 1 at the pull: the other four were 22-30yd behind the tank.
    std::vector<MemberSample> const strung = {At(26.0f), At(28.1f), At(24.0f), At(22.7f)};
    DcPullGather::PartyRead r = ReadParty(strung, 8.0f);
    EXPECT_FALSE(r.gathered);
    EXPECT_EQ(r.straggler, 0);

    std::vector<MemberSample> const close = {At(2.0f), At(6.5f), At(8.0f), At(1.5f)};
    r = ReadParty(close, 8.0f);
    EXPECT_TRUE(r.gathered);
    EXPECT_EQ(r.straggler, -1);
}

TEST(DcPullGatherTest, HealerWithoutSightHoldsTheGather)
{
    std::vector<MemberSample> const members = {At(3.0f), At(5.0f, false, /*healerWithoutLos*/ true)};
    DcPullGather::PartyRead const r = ReadParty(members, 8.0f);
    EXPECT_FALSE(r.gathered);
    EXPECT_EQ(r.straggler, 1);
}

TEST(DcPullGatherTest, MemberInCombatIsNotWaitedOn)
{
    std::vector<MemberSample> const members = {At(3.0f), At(40.0f, /*inCombat*/ true)};
    DcPullGather::PartyRead const r = ReadParty(members, 8.0f);
    EXPECT_TRUE(r.gathered);
    // An empty party (solo tank, everyone dead) is gathered.
    EXPECT_TRUE(ReadParty({}, 8.0f).gathered);
}

TEST(DcPullGatherTest, SharedLatchTimesOutAndStaysReleased)
{
    // The gather runs on the regroup's latch: bounded by the row's 15s, then
    // released for the rest of the attempt, so the at-boss regroup for the same
    // boss passes straight through.
    DungeonClearMath::BossRegroupLatch latch;
    std::uint32_t const entry = DcGnomeregan::NPC_ALERT_SYSTEM;
    // Asked every 500ms (the latch stays fresh): holds for the whole 15s.
    std::uint32_t now = 1000;
    for (; now < 16000; now += 500)
        EXPECT_TRUE(DungeonClearMath::ShouldHoldBossRegroup(false, false, entry, now, 15000, 2000, latch)) << now;
    EXPECT_FALSE(DungeonClearMath::ShouldHoldBossRegroup(false, false, entry, now, 15000, 2000, latch));
    EXPECT_TRUE(latch.released);
    // Released for the rest of the attempt, even with the party still out.
    EXPECT_FALSE(DungeonClearMath::ShouldHoldBossRegroup(false, false, entry, now + 500, 15000, 2000, latch));
    EXPECT_TRUE(DungeonClearMath::IsBossRegroupActive(latch, now + 500, 2000));
}

TEST(DcPullGatherTest, BossAlreadyFightingReleasesAtOnce)
{
    DungeonClearMath::BossRegroupLatch latch;
    std::uint32_t const entry = DcGnomeregan::NPC_ALERT_SYSTEM;
    EXPECT_TRUE(DungeonClearMath::ShouldHoldBossRegroup(false, false, entry, 1000, 15000, 2000, latch));
    EXPECT_FALSE(DungeonClearMath::ShouldHoldBossRegroup(true, false, entry, 1500, 15000, 2000, latch));
    EXPECT_TRUE(latch.released);
}

TEST(DcPullGatherTest, TrashPathRefusesOnlyTheUnreleasedGatherBoss)
{
    using DcPullGather::TrashPathMayOpen;
    // No gather row: every boss keeps the old trash path.
    EXPECT_TRUE(TrashPathMayOpen(/*hasGatherRow*/ false, /*isNextBoss*/ true, /*released*/ false));
    // A gather boss, but the target is someone else (his trash).
    EXPECT_TRUE(TrashPathMayOpen(true, false, false));
    // The gather boss himself, gather not released: refused.
    EXPECT_FALSE(TrashPathMayOpen(true, true, false));
    // The gather boss himself, released: the path may open him.
    EXPECT_TRUE(TrashPathMayOpen(true, true, true));
}

TEST(DcPullGatherTest, RefusalOutsideTheStandoffDoesNotDependOnDistance)
{
    // tr-20261203-124831-2: the tank shot the Alert System from 29.3yd (Shoot/Throw
    // reach 30) while the standoff was sphere 21.9 + buffer 5 = 26.9yd (24.9yd since
    // fix C). The old guard asked InStandoff, which is false there, so the path
    // opened him. The live row's buffer keeps 29.3yd outside.
    float const tank = 29.3f;
    float const sphere = 21.9f;
    DcPullGather::Row const* row = DcPullGather::Find(DcGnomeregan::MAP_ID, DcGnomeregan::NPC_ALERT_SYSTEM);
    ASSERT_NE(row, nullptr);
    float const buffer = row->standoffBuffer;
    EXPECT_FALSE(DcPullGather::InStandoff(tank, sphere, buffer));
    // The new guard does not look at the distance: unarmed, not fighting, 1s into
    // the wait, the latch is not released, so the path stays shut.
    bool const released =
        DcPullGather::TrashPathReleased(/*latchReleased*/ false, /*bossInCombat*/ false, /*gatherHolding*/ false,
                                        /*unarmedWaitMs*/ 1000, /*capMs*/ 15000);
    EXPECT_FALSE(released);
    EXPECT_FALSE(DcPullGather::TrashPathMayOpen(true, true, released));
}

TEST(DcPullGatherTest, TrashPathRefusalNeverDeadlocks)
{
    using DcPullGather::TrashPathReleased;
    // Latch released (party in, the row's 15s timeout, or a fight): open.
    EXPECT_TRUE(TrashPathReleased(true, false, false, 0, 15000));
    // The boss is already fighting the party: open at once.
    EXPECT_TRUE(TrashPathReleased(false, true, false, 0, 15000));
    EXPECT_TRUE(TrashPathReleased(false, true, true, 0, 15000));
    // The gather holds: its own timeout bounds it, the unarmed cap does not cut it short.
    EXPECT_FALSE(TrashPathReleased(false, false, true, 40000, 15000));
    // Never armed (an unreachable standoff): refused until the cap, then open.
    EXPECT_FALSE(TrashPathReleased(false, false, false, 14999, 15000));
    EXPECT_TRUE(TrashPathReleased(false, false, false, 15000, 15000));
    // The Alert System's row caps it at its gather timeout.
    DcPullGather::Row const* row = DcPullGather::Find(DcGnomeregan::MAP_ID, DcGnomeregan::NPC_ALERT_SYSTEM);
    ASSERT_NE(row, nullptr);
    EXPECT_TRUE(TrashPathReleased(false, false, false, row->timeoutMs, row->timeoutMs));
}

TEST(DcPullGatherTest, TrashPathClockAccumulatesAndRestarts)
{
    using DcPullGather::StepTrashPathClock;
    using DcPullGather::TrashPathClock;
    using DcPullGather::TrashPathClockStaleMs;
    std::uint32_t const boss = DcGnomeregan::NPC_ALERT_SYSTEM;
    std::uint32_t const cap = 15000;

    // Continuous asks (every 500ms) accumulate from the first one and reach the cap:
    // the "never armed" escape is reachable.
    {
        TrashPathClock clock;
        EXPECT_TRUE(StepTrashPathClock(clock, boss, 100000, TrashPathClockStaleMs).fresh);
        std::uint32_t waited = 0;
        for (std::uint32_t now = 100500; now <= 100000 + cap; now += 500)
        {
            auto const step = StepTrashPathClock(clock, boss, now, TrashPathClockStaleMs);
            EXPECT_FALSE(step.fresh);
            waited = step.waitedMs;
        }
        EXPECT_EQ(waited, cap);
        EXPECT_TRUE(DcPullGather::TrashPathReleased(false, false, false, waited, cap));
    }

    // A gap of exactly the stale window keeps the wait; one over it restarts it.
    {
        TrashPathClock clock;
        StepTrashPathClock(clock, boss, 100000, TrashPathClockStaleMs);
        auto const kept = StepTrashPathClock(clock, boss, 100000 + TrashPathClockStaleMs, TrashPathClockStaleMs);
        EXPECT_FALSE(kept.fresh);
        EXPECT_EQ(kept.waitedMs, TrashPathClockStaleMs);
        std::uint32_t const later = 100000 + 2 * TrashPathClockStaleMs + 1;
        auto const restarted = StepTrashPathClock(clock, boss, later, TrashPathClockStaleMs);
        EXPECT_TRUE(restarted.fresh);
        EXPECT_EQ(restarted.waitedMs, 0u);
    }

    // A new boss entry restarts it.
    {
        TrashPathClock clock;
        StepTrashPathClock(clock, boss, 100000, TrashPathClockStaleMs);
        StepTrashPathClock(clock, boss, 104000, TrashPathClockStaleMs);
        auto const other = StepTrashPathClock(clock, boss + 1, 104400, TrashPathClockStaleMs);
        EXPECT_TRUE(other.fresh);
        EXPECT_EQ(other.waitedMs, 0u);
        EXPECT_EQ(clock.entry, boss + 1);
    }

    // A getMSTime wrap (now before the last ask) restarts it, and a stamp of 0 is
    // stored as 1 so the clock is not read as unset on the next ask.
    {
        TrashPathClock clock;
        StepTrashPathClock(clock, boss, 0xFFFFF000u, TrashPathClockStaleMs);
        auto const wrapped = StepTrashPathClock(clock, boss, 0u, TrashPathClockStaleMs);
        EXPECT_TRUE(wrapped.fresh);
        EXPECT_EQ(wrapped.waitedMs, 0u);
        EXPECT_EQ(clock.lastMs, 1u);
        auto const next = StepTrashPathClock(clock, boss, 400u, TrashPathClockStaleMs);
        EXPECT_FALSE(next.fresh);
        EXPECT_EQ(next.waitedMs, 399u);
    }
}
