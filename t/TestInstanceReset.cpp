/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "gtest/gtest.h"

#include "TestRun/DcInstanceReset.h"

using namespace DcInstanceReset;

namespace
{
    // 2026-12-03 04:00:00 UTC, the reset that ended tr-20261203-034248-7.
    constexpr std::int64_t kReset = 1796270400;
}

TEST(DcInstanceResetTest, BudgetCrossesTheResetOnlyWhenItEndsAfterIt)
{
    // gnomer-s1 heroic started 03:42:48 with the 5400 s budget: crosses.
    EXPECT_TRUE(BudgetCrossesReset(kReset - 1032, 5400, kReset));
    // Started 40 s after the reset (run 1): the next one is a day away.
    EXPECT_FALSE(BudgetCrossesReset(kReset + 40, 5400, kReset + 86400));
    // The budget ends exactly at the reset second: the run is over first.
    EXPECT_FALSE(BudgetCrossesReset(kReset - 5400, 5400, kReset));
    EXPECT_TRUE(BudgetCrossesReset(kReset - 5399, 5400, kReset));
}

TEST(DcInstanceResetTest, NoResetTimeNeverWarns)
{
    // A normal 5-man has no reset (GetResetTimeFor returns 0).
    EXPECT_FALSE(BudgetCrossesReset(kReset, 5400, 0));
    EXPECT_EQ(StartWarning(kReset, 5400, 0), "");
    // A reset already behind "now" is stale, not upcoming.
    EXPECT_FALSE(BudgetCrossesReset(kReset + 1, 5400, kReset));
    EXPECT_FALSE(BudgetCrossesReset(kReset - 10, 0, kReset));
}

TEST(DcInstanceResetTest, StartWarningNamesTheCountdownAndBudget)
{
    std::string const w = StartWarning(kReset - 1032, 5400, kReset);
    EXPECT_NE(w.find("17m"), std::string::npos) << w;
    EXPECT_NE(w.find("1h 30m"), std::string::npos) << w;
    EXPECT_NE(w.find("instance reset"), std::string::npos) << w;
    EXPECT_EQ(StartWarning(kReset - 6000, 5400, kReset), "");
}

TEST(DcInstanceResetTest, FormatSpan)
{
    EXPECT_EQ(FormatSpan(-5), "0s");
    EXPECT_EQ(FormatSpan(45), "45s");
    EXPECT_EQ(FormatSpan(60), "1m");
    EXPECT_EQ(FormatSpan(725), "12m");
    EXPECT_EQ(FormatSpan(3900), "1h 05m");
    EXPECT_EQ(FormatSpan(7200), "2h 00m");
}

TEST(DcInstanceResetTest, ResetExitWindowIsTheMinuteAfterTheReset)
{
    // Run 2 ended at 04:00:01.
    EXPECT_TRUE(IsResetExit(kReset + 1, kReset));
    EXPECT_TRUE(IsResetExit(kReset, kReset));
    EXPECT_TRUE(IsResetExit(kReset + 60, kReset));
    EXPECT_FALSE(IsResetExit(kReset + 61, kReset));
    EXPECT_FALSE(IsResetExit(kReset - 1, kReset));
    EXPECT_FALSE(IsResetExit(kReset + 1, 0));
}

TEST(DcInstanceResetTest, LeftDungeonReasonMatchesTheStrategyGateText)
{
    EXPECT_TRUE(IsLeftDungeonReason("Left the dungeon \xe2\x80\x94 dungeon clear disabled."));
    EXPECT_FALSE(IsLeftDungeonReason("Party member Klitko is dead"));
}
