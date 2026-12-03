/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "gtest/gtest.h"

#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonEventTables.h"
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

TEST(DcPullGatherTest, TheAlertSystemCarriesTheOnlyRow)
{
    DcPullGather::Row const* row = DcPullGather::Find(DcGnomeregan::MAP_ID, DcGnomeregan::NPC_ALERT_SYSTEM);
    ASSERT_NE(row, nullptr);
    EXPECT_FLOAT_EQ(row->radius, 8.0f);
    EXPECT_EQ(row->timeoutMs, 15000u);
    EXPECT_GT(row->standoffBuffer, 0.0f);
    // Bounded like the regroup it extends, never longer.
    EXPECT_LE(row->timeoutMs, DC_BOSS_REGROUP_TIMEOUT_MS);
    // Tighter than the generic regroup, or it would gather nobody new.
    EXPECT_LT(row->radius, DC_BOSS_REGROUP_RANGE);
    // Scoped: the other Gnomeregan bosses and the stock Alert trash keep the
    // generic regroup.
    EXPECT_EQ(DcPullGather::Find(DcGnomeregan::MAP_ID, DcGnomeregan::NPC_THERMAPLUGG), nullptr);
    EXPECT_EQ(DcPullGather::Find(DcGnomeregan::MAP_ID, DcGnomeregan::NPC_STOCK_ALERT), nullptr);
    EXPECT_EQ(DcPullGather::Find(0, DcGnomeregan::NPC_ALERT_SYSTEM), nullptr);
    EXPECT_EQ(DcPullGather::All().size(), 1u);
}

TEST(DcPullGatherTest, StandoffIsTheAggroSpherePlusTheBuffer)
{
    // Run 1: the sphere was 21.9yd and the boss engaged the tank at 21.6yd.
    EXPECT_TRUE(DcPullGather::InStandoff(26.9f, 21.9f, 5.0f));
    EXPECT_TRUE(DcPullGather::InStandoff(21.6f, 21.9f, 5.0f));
    EXPECT_FALSE(DcPullGather::InStandoff(27.0f, 21.9f, 5.0f));
    EXPECT_FALSE(DcPullGather::InStandoff(49.1f, 21.9f, 5.0f));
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
