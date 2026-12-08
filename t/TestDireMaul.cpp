/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "gtest/gtest.h"

#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <iterator>

#include "Ai/Dungeon/DungeonClear/Data/Events/DireMaulData.h"

// Dire Maul (map 429): the pure half of the clear's data (DireMaulData.h), no
// engine types, so it runs on the host as well as in the module suite. The
// registries that read these numbers are pinned in t/TestBossRoster.cpp,
// t/TestDungeonEvent.cpp, t/TestRoomAggro.cpp, t/TestNeverTarget.cpp,
// t/TestRunWing.cpp and t/TestTestDungeonRegistry.cpp.
namespace
{
    namespace D = DcDireMaul;

    float Dist2(D::Point const& a, D::Point const& b)
    {
        return std::hypot(a.x - b.x, a.y - b.y);
    }

    float Dist3(D::Point const& a, D::Point const& b)
    {
        return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
    }

    float Dist2(D::Start const& a, D::Point const& b)
    {
        return std::hypot(a.x - b.x, a.y - b.y);
    }
}

// The instance contract (DireMaulRework.h): the fifteen encounter slots and their
// DBC bits. The West slots and bits differ (kSlotDbcBit 7, 4, 5, 8, 6).
TEST(DcDireMaulTest, SlotsAndBitsMirrorTheRework)
{
    std::uint32_t const slots[] = { D::SLOT_ZEVRIM, D::SLOT_HYDROSPAWN, D::SLOT_LETHTENDRIS, D::SLOT_ALZZIN,
                                    D::SLOT_TENDRIS, D::SLOT_ILLYANNA, D::SLOT_KALENDRIS, D::SLOT_PRINCE,
                                    D::SLOT_IMMOLTHAR, D::SLOT_MOLDAR, D::SLOT_KREEG, D::SLOT_FENGUS,
                                    D::SLOT_SLIPKIK, D::SLOT_KROMCRUSH, D::SLOT_GORDOK };
    std::uint32_t const bits[] = { D::BIT_ZEVRIM, D::BIT_HYDROSPAWN, D::BIT_LETHTENDRIS, D::BIT_ALZZIN,
                                   D::BIT_TENDRIS, D::BIT_ILLYANNA, D::BIT_KALENDRIS, D::BIT_PRINCE,
                                   D::BIT_IMMOLTHAR, D::BIT_MOLDAR, D::BIT_KREEG, D::BIT_FENGUS,
                                   D::BIT_SLIPKIK, D::BIT_KROMCRUSH, D::BIT_GORDOK };
    // kSlotDbcBit, slot by slot.
    std::uint32_t const kSlotDbcBit[] = { 0, 1, 2, 3, 7, 4, 5, 8, 6, 9, 10, 11, 12, 13, 15 };
    for (std::uint32_t i = 0; i < 15; ++i)
    {
        EXPECT_EQ(slots[i], i);
        EXPECT_EQ(bits[i], kSlotDbcBit[i]) << "slot " << i;
    }
    EXPECT_EQ(D::BIT_CHORUSH, 14u);
    EXPECT_EQ(D::SLOT_NIGHTMARE_GROVE, 15u);
    EXPECT_EQ(D::SLOT_CHAIN_HIM, 16u);
    EXPECT_EQ(D::SLOT_DA_COURT, 17u);
}

// Each section owns its bits: East 0-3, West 4-8, North 9-15 (Cho'Rush's 14 with the
// King), no overlap, all sixteen covered. Nothing reads another section's state.
TEST(DcDireMaulTest, SectionMasksSplitTheSixteenBits)
{
    auto mask = [](std::initializer_list<std::uint32_t> bits)
    {
        std::uint32_t m = 0;
        for (std::uint32_t b : bits)
            m |= 1u << b;
        return m;
    };
    EXPECT_EQ(D::EAST_ENCOUNTER_MASK, mask({ D::BIT_ZEVRIM, D::BIT_HYDROSPAWN, D::BIT_LETHTENDRIS, D::BIT_ALZZIN }));
    EXPECT_EQ(D::WEST_ENCOUNTER_MASK, mask({ D::BIT_TENDRIS, D::BIT_ILLYANNA, D::BIT_KALENDRIS, D::BIT_PRINCE,
                                             D::BIT_IMMOLTHAR }));
    EXPECT_EQ(D::NORTH_ENCOUNTER_MASK, mask({ D::BIT_MOLDAR, D::BIT_KREEG, D::BIT_FENGUS, D::BIT_SLIPKIK,
                                              D::BIT_KROMCRUSH, D::BIT_CHORUSH, D::BIT_GORDOK }));
    EXPECT_EQ(D::EAST_ENCOUNTER_MASK & D::WEST_ENCOUNTER_MASK, 0u);
    EXPECT_EQ(D::EAST_ENCOUNTER_MASK & D::NORTH_ENCOUNTER_MASK, 0u);
    EXPECT_EQ(D::WEST_ENCOUNTER_MASK & D::NORTH_ENCOUNTER_MASK, 0u);
    EXPECT_EQ(D::EAST_ENCOUNTER_MASK | D::WEST_ENCOUNTER_MASK | D::NORTH_ENCOUNTER_MASK, 0xFFFFu);

    EXPECT_EQ(D::LFG_EAST, 34u);
    EXPECT_EQ(D::LFG_EAST_HEROIC, 329u);
    EXPECT_EQ(D::LFG_WEST, 36u);
    EXPECT_EQ(D::LFG_WEST_HEROIC, 330u);
    EXPECT_EQ(D::LFG_NORTH, 38u);
    EXPECT_EQ(D::LFG_NORTH_HEROIC, 331u);
}

// The clear's order per section. East: Zevrim directly before Ironbark (his DONE
// brings Ironbark) and Alzzin last. West: the sweep first, the Prince before
// Immol'thar (D8). North: the henchmen, then the King.
TEST(DcDireMaulTest, KillOrderPerSection)
{
    std::int32_t const east[] = { D::ORDER_LETHTENDRIS, D::ORDER_HYDROSPAWN, D::ORDER_ZEVRIM, D::ORDER_IRONBARK,
                                  D::ORDER_ALZZIN };
    std::int32_t const west[] = { D::ORDER_SWEEP_ENTRANCE, D::ORDER_SWEEP_HALL, D::ORDER_SWEEP_APPROACH,
                                  D::ORDER_TENDRIS, D::ORDER_ILLYANNA, D::ORDER_KALENDRIS, D::ORDER_PRINCE,
                                  D::ORDER_IMMOLTHAR };
    std::int32_t const north[] = { D::ORDER_MOLDAR, D::ORDER_KREEG, D::ORDER_FENGUS, D::ORDER_SLIPKIK,
                                   D::ORDER_KROMCRUSH, D::ORDER_GORDOK };
    for (std::size_t i = 1; i < std::size(east); ++i)
        EXPECT_LT(east[i - 1], east[i]) << "east " << i;
    for (std::size_t i = 1; i < std::size(west); ++i)
        EXPECT_LT(west[i - 1], west[i]) << "west " << i;
    for (std::size_t i = 1; i < std::size(north); ++i)
        EXPECT_LT(north[i - 1], north[i]) << "north " << i;
    EXPECT_EQ(D::ORDER_ZEVRIM + 10, D::ORDER_IRONBARK) << "nothing between Zevrim and Ironbark";
}

// The East order is no longer a walk: from the East start, Lethtendris, Hydrospawn,
// Zevrim, Ironbark, Alzzin is no longer in 2D than the DBC order Zevrim, Hydrospawn,
// Lethtendris, Ironbark, Alzzin (889 vs 901yd; on the navmesh, with the floors
// between the three chambers, about 3,000 vs 3,600). Designer question Q1 in the
// stage report keeps the DBC order as the alternative.
TEST(DcDireMaulTest, EastOrderIsNoLongerThanTheDbcOrder)
{
    D::Point const start = { D::EAST_START.x, D::EAST_START.y, D::EAST_START.z };
    D::Point const built[] = { start, D::LETHTENDRIS_SPAWN, D::HYDROSPAWN_SPAWN, D::ZEVRIM_SPAWN,
                               D::IRONBARK_SPAWN, D::ALZZIN_SPAWN };
    D::Point const dbc[] = { start, D::ZEVRIM_SPAWN, D::HYDROSPAWN_SPAWN, D::LETHTENDRIS_SPAWN,
                             D::IRONBARK_SPAWN, D::ALZZIN_SPAWN };
    float a = 0.0f;
    float b = 0.0f;
    for (std::size_t i = 1; i < std::size(built); ++i)
    {
        a += Dist2(built[i - 1], built[i]);
        b += Dist2(dbc[i - 1], dbc[i]);
    }
    EXPECT_LE(a, b);
}

// Retired ids (the stock pylons and the barrier skirt) never overlap a live id.
TEST(DcDireMaulTest, RetiredIdsStayRetired)
{
    std::uint32_t const live[] = { D::EVENT_IRONBARK, D::EVENT_COURTYARD_DOOR, D::EVENT_INNER_DOOR,
                                   D::EVENT_CRESCENT_LOWER, D::EVENT_CRESCENT_UPPER, D::EVENT_SWEEP_FIRST,
                                   D::EVENT_SWEEP_LAST, D::EVENT_ROOM_AGGRO };
    for (std::uint32_t id : live)
        EXPECT_TRUE(id < D::RETIRED_EVENT_FIRST || id > D::RETIRED_EVENT_LAST) << id;
    EXPECT_EQ(D::EVENT_SWEEP_LAST - D::EVENT_SWEEP_FIRST, D::OBJ_SWEEP_LAST - D::OBJ_SWEEP_FIRST);
    EXPECT_TRUE(D::OBJ_IRONBARK < D::RETIRED_OBJ_FIRST);
    EXPECT_TRUE(D::OBJ_SWEEP_FIRST > D::RETIRED_OBJ_LAST);
}

// Each section's start is nearest to its own bosses (proximity picks the section),
// so a run started at a Finder spot is never claimed by another section.
TEST(DcDireMaulTest, EachStartIsNearestToItsOwnSection)
{
    float const eastToEast = Dist2(D::EAST_START, D::LETHTENDRIS_SPAWN);
    float const westToWest = Dist2(D::WEST_START, D::TENDRIS_SPAWN);
    float const northToNorth = Dist2(D::NORTH_START, D::MOLDAR_SPAWN);
    EXPECT_LT(eastToEast, Dist2(D::EAST_START, D::TENDRIS_SPAWN));
    EXPECT_LT(eastToEast, Dist2(D::EAST_START, D::MOLDAR_SPAWN));
    EXPECT_LT(westToWest, Dist2(D::WEST_START, D::IRONBARK_SPAWN));
    EXPECT_LT(westToWest, Dist2(D::WEST_START, D::MOLDAR_SPAWN));
    EXPECT_LT(northToNorth, Dist2(D::NORTH_START, D::ALZZIN_SPAWN));
    EXPECT_LT(northToNorth, Dist2(D::NORTH_START, D::IRONBARK_SPAWN));
    EXPECT_LT(northToNorth, Dist2(D::NORTH_START, D::TENDRIS_SPAWN));
}

// The room rows' numbers against the live spawns they were cut from.
TEST(DcDireMaulTest, RoomNumbersFitTheSpawns)
{
    // Zevrim's sphere stops short of Hydrospawn (46.3yd, the cavern below).
    EXPECT_LT(D::ZEVRIM_ROOM_RADIUS, Dist3(D::ZEVRIM_SPAWN, D::HYDROSPAWN_SPAWN));
    // Hydrospawn's band filters trash only: it sits south of him, where his imp pack
    // stands, and leaves Zevrim's floor imps (y -435 to -444) out.
    EXPECT_LT(D::HYDROSPAWN_ROOM_MIN_Y, D::HYDROSPAWN_ROOM_MAX_Y);
    EXPECT_LT(D::HYDROSPAWN_ROOM_MAX_Y, D::HYDROSPAWN_SPAWN.y);
    // Every pull-out is under the closest pack member: Hydrospawn's imps 20.0,
    // Illyanna's undead 22.9, Kalendris's Apparition 8.6 (wander 8), Mol'dar's
    // Mastiff 13.7 (wander 5, he wanders 3).
    EXPECT_LT(D::HYDROSPAWN_ROOM_PULLOUT, 20.0f - 2.0f);
    EXPECT_LT(D::ILLYANNA_ROOM_PULLOUT, 22.9f);
    EXPECT_GT(D::ILLYANNA_ROOM_PULLOUT, 3.0f) << "Ferra (3yd) comes with her";
    EXPECT_LT(D::KALENDRIS_ROOM_PULLOUT, 8.6f - 8.0f);
    EXPECT_LT(D::MOLDAR_ROOM_PULLOUT, 13.7f - 5.0f - 3.0f);
    EXPECT_GT(D::KALENDRIS_ROOM_PULLOUT, 0.0f);
    // The patrol rooms are centered on the patrol, not the spawn, and the King's
    // room takes his three door Mastiffs (50.1yd the farthest).
    EXPECT_LT(Dist2(D::FENGUS_ROOM_CENTER, D::FENGUS_SPAWN), D::FENGUS_ROOM_RADIUS);
    EXPECT_LT(Dist2(D::SLIPKIK_ROOM_CENTER, D::SLIPKIK_SPAWN), D::SLIPKIK_ROOM_RADIUS);
    EXPECT_GT(D::GORDOK_ROOM_RADIUS, 50.1f);
    // Cho'Rush stands with the King (10.6yd): his fight, never a separate pull.
    EXPECT_LT(Dist3(D::GORDOK_SPAWN, D::CHORUSH_SPAWN), 12.0f);
}

// Kromcrush's squad box: every rank (30 to 60yd behind him on +x, 3yd apart) is
// inside, Kromcrush and the King's hall are outside.
TEST(DcDireMaulTest, SquadBoxHoldsTheRanksOnly)
{
    for (float behind : { 30.0f, 40.0f, 50.0f, 60.0f })
    {
        float const x = D::SQUAD_HOME_X + behind;
        EXPECT_GT(x, D::SQUAD_MIN_X);
        EXPECT_LT(x, D::SQUAD_MAX_X);
    }
    EXPECT_LT(D::SQUAD_MIN_Y, D::SQUAD_HOME_Y - 7.5f);
    EXPECT_GT(D::SQUAD_MAX_Y, D::SQUAD_HOME_Y + 7.5f);
    EXPECT_LT(D::KROMCRUSH_SPAWN.x, D::SQUAD_MIN_X);
    EXPECT_GT(D::GORDOK_SPAWN.x, D::SQUAD_MAX_X);
    EXPECT_FLOAT_EQ(D::SQUAD_HOME_X, 627.59f);
    EXPECT_FLOAT_EQ(D::SQUAD_HOME_Y, 481.72f);
    EXPECT_EQ(D::NPC_SQUAD_LAST - D::NPC_SQUAD_FIRST, 3u);
}

// R16: the early pull's spots and decision (KromcrushLogic RankPullSpot, the
// run-into reach). The spot reaches its own rank's middle member and no rank behind it.
TEST(DcDireMaulTest, KromcrushRankPullSpots)
{
    for (std::uint32_t g = 0; g < D::SQUAD_RANKS; ++g)
    {
        float const behind = D::SQUAD_RANK_NEAR_YD + D::SQUAD_RANK_STEP_YD * float(g);
        EXPECT_FLOAT_EQ(D::RankX(g), D::SQUAD_HOME_X + behind);
        EXPECT_EQ(D::RankOfX(D::RankX(g)), int(g));
        EXPECT_EQ(D::RankOfX(D::RankX(g) + 1.0f), int(g));
        D::Point const spot{ D::RankPullX(g), D::RankPullY(), 0.0f };
        D::Point const middle{ D::RankX(g), D::SQUAD_HOME_Y, 0.0f };
        EXPECT_LT(Dist2(spot, middle), D::SQUAD_RUN_INTO_YD);
        // Only the ranks behind it can still be waiting (the next rank is the
        // nearest waiting one), and the spot reaches none of them. Rank g-1 is
        // 5yd away, but it is already called or dead, and the script's run-into
        // skips called members.
        for (std::uint32_t o = g + 1; o < D::SQUAD_RANKS; ++o)
            EXPECT_GT(std::fabs(spot.x - D::RankX(o)), D::SQUAD_RUN_INTO_YD) << g << " reaches " << o;
        EXPECT_GT(spot.x, D::KROMCRUSH_SPAWN.x);
    }
    EXPECT_FLOAT_EQ(D::RankX(D::SQUAD_RANKS - 1), D::SQUAD_HOME_X + D::SQUAD_RANK_FAR_YD);
    // Between two lines (a member walking back) is no rank.
    EXPECT_EQ(D::RankOfX(D::RankX(0) + 5.0f), -1);
    EXPECT_EQ(D::RankOfX(D::SQUAD_HOME_X), -1);
}

TEST(DcDireMaulTest, KromcrushPullsTheNextRankOnlyWhenTheGroupIsFree)
{
    EXPECT_TRUE(D::ShouldPullNextRank(true, D::SQUAD_PULL_AFTER_MS, 0, 0));
    EXPECT_TRUE(D::ShouldPullNextRank(true, 120000, 0, 3));
    EXPECT_FALSE(D::ShouldPullNextRank(false, 120000, 0, 1));            // not fighting him
    EXPECT_FALSE(D::ShouldPullNextRank(true, D::SQUAD_PULL_AFTER_MS - 1, 0, 0));
    EXPECT_FALSE(D::ShouldPullNextRank(true, 120000, 1, 1));             // a called member still stands
    EXPECT_FALSE(D::ShouldPullNextRank(true, 120000, 0, -1));            // every rank is in
}

// The runner's levels: every section at 60, normal and heroic.
TEST(DcDireMaulTest, RunsAtSixty)
{
    EXPECT_EQ(D::RUN_LEVEL, 60u);
    EXPECT_EQ(D::HEROIC_LEVEL, 60u);
}
