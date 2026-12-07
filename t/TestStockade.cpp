/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "gtest/gtest.h"

#include <cmath>
#include <cstdint>

#include "Ai/Dungeon/DungeonClear/Data/Events/StockadeData.h"

// The Stockade (map 34): the pure half of the clear's data (StockadeData.h), no
// engine types, so it runs on the host as well as in the module suite. The
// registries that read these numbers are pinned in t/TestBossRoster.cpp,
// t/TestRoomAggro.cpp and t/TestDungeonEvent.cpp.
namespace
{
    namespace S = DcStockade;

    float Dist2(S::Point const& a, float x, float y)
    {
        return std::hypot(a.x - x, a.y - y);
    }

    float Dist2(S::Point const& a, S::Point const& b)
    {
        return Dist2(a, b.x, b.y);
    }

    // A level 24 bot against a level 24 Defias (or 60 against 60 on heroic): the
    // engine's aggro radius is the 20yd detection, plus or minus the level gap.
    constexpr float kTrashAggro = 20.0f;
}

// The kill order is the spec's: Targorr, Bruegal (when up), Dextren, Kam, Hamhock,
// Bazil, one key each, a contiguous 1..6.
TEST(DcStockadeTest, KillOrderIsTheSpecs)
{
    std::int32_t const order[] = { S::ORDER_TARGORR, S::ORDER_BRUEGAL, S::ORDER_DEXTREN, S::ORDER_KAM,
                                   S::ORDER_HAMHOCK, S::ORDER_BAZIL };
    for (std::size_t i = 0; i < 6; ++i)
        EXPECT_EQ(order[i], static_cast<std::int32_t>(i + 1));
}

// The instance contract (StockadeRework.h): the slots are the DBC bits for the five
// encounter bosses, Bruegal's slot has no bit, Bazil's bit is his slot.
TEST(DcStockadeTest, SlotsAreTheEncounterBits)
{
    std::uint32_t const bits[] = { S::SLOT_TARGORR, S::SLOT_KAM, S::SLOT_HAMHOCK, S::SLOT_BAZIL, S::SLOT_DEXTREN };
    for (std::uint32_t i = 0; i < 5; ++i)
        EXPECT_EQ(bits[i], i);
    EXPECT_EQ(S::SLOT_BRUEGAL, 5u);
    EXPECT_EQ(S::SLOT_STORM_THE_ROOM, 6u);
    EXPECT_EQ(S::BIT_BAZIL, S::SLOT_BAZIL);
    EXPECT_EQ(S::DATA_BRUEGAL_ROLL, 30u);
    EXPECT_EQ(S::BRUEGAL_PRESENT, 1u);
    EXPECT_EQ(S::BRUEGAL_ABSENT, 2u);
    EXPECT_EQ(S::EVENT_ROOM_AGGRO, 1u);
    EXPECT_EQ(S::EVENT_BAZIL_ARRIVAL, 2u);
}

// Bazil's arrival spot is the hall's center: out of his detection, out of his
// companions' reach (they are dragged out next, not pulled by the wait), and inside
// the hall he fights in.
TEST(DcStockadeTest, BazilArrivalWaitsOutOfEveryonesReach)
{
    EXPECT_GT(Dist2(S::HALL_CENTER, S::BAZIL_SPAWN), S::BOSS_DETECTION + 20.0f);   // 34.3yd
    EXPECT_GT(Dist2(S::HALL_CENTER, S::INSURGENT_SPOT), kTrashAggro + 3.0f);       // 23.9yd
    EXPECT_GT(Dist2(S::HALL_CENTER, S::CONVICT_SPOT), kTrashAggro + 3.0f);         // 24.6yd
    EXPECT_LT(S::BAZIL_ARRIVAL_RADIUS, S::HALL_RADIUS);
    // His door is the hall's edge: the arena he runs out to.
    EXPECT_NEAR(Dist2(S::HALL_CENTER, S::BAZIL_DOOR), S::HALL_RADIUS, 1.0f);
    EXPECT_GE(S::BAZIL_SPAWN_TIMEOUT_MS, 30000u);
}

// Bazil's companions are inside his detection (so they must go before him) and
// outside his pull-out (so they are room trash, dragged out, never left to come
// with him).
TEST(DcStockadeTest, BazilCompanionsGoFirst)
{
    for (S::Point const& p : { S::INSURGENT_SPOT, S::CONVICT_SPOT })
    {
        float const d = Dist2(S::BAZIL_SPAWN, p);
        EXPECT_LT(d, S::BOSS_DETECTION) << p.x;
        EXPECT_GT(d, S::BAZIL_ROOM_PULLOUT + 0.5f) << p.x;
        EXPECT_LE(Dist2(S::HALL_CENTER, p), S::HALL_ROOM_RADIUS) << p.x;
    }
}

// Every pull-out sits under the closest its room's units ever come to the boss
// (spawn distance less wander, live spawns 2026-12-06), and under his detection.
TEST(DcStockadeTest, PullOutsSitUnderTheClosestApproach)
{
    struct Near
    {
        S::Point boss;
        float pullOut;
        float x, y, wander;
    };
    Near const rows[] = {
        { S::TARGORR_SPAWN, S::TARGORR_ROOM_PULLOUT, 165.9f, 1.1f, 5.0f },     // Prisoner 79086 (1.3)
        { S::TARGORR_SPAWN, S::TARGORR_ROOM_PULLOUT, 153.7f, 3.7f, 5.0f },     // Captive 79081 (1.4)
        { S::BRUEGAL_SPAWN, S::BRUEGAL_ROOM_PULLOUT, 151.0f, 39.1f, 5.0f },    // Prisoner 79083 (3.5)
        { S::BRUEGAL_SPAWN, S::BRUEGAL_ROOM_PULLOUT, 145.5f, 43.4f, 0.0f },    // Inmate 79082 (8.7)
        { S::DEXTREN_SPAWN, S::DEXTREN_ROOM_PULLOUT, 167.4f, 127.9f, 0.0f },   // Prisoner 79115 (6.9)
        { S::KAM_SPAWN, S::KAM_ROOM_PULLOUT, 140.2f, -64.5f, 5.0f },           // Insurgent 79085 (2.7)
        { S::HAMHOCK_SPAWN, S::HAMHOCK_ROOM_PULLOUT, 114.6f, -86.4f, 5.0f },   // Inmate 79084 (16.4)
    };
    for (Near const& n : rows)
    {
        EXPECT_GT(Dist2(n.boss, n.x, n.y) - n.wander, n.pullOut) << n.x << ", " << n.y;
        EXPECT_GT(n.pullOut, 0.0f);
        EXPECT_LT(n.pullOut, S::BOSS_DETECTION);
    }
}

// The rooms' bands keep the neighboring cells out and their own units in.
TEST(DcStockadeTest, RoomBandsHoldTheirRooms)
{
    // Bruegal's cell, y 35.8 to 51.2 on the mesh (1yd inside the walls).
    EXPECT_LT(S::BRUEGAL_ROOM_MIN_Y, 35.8f);
    EXPECT_GT(S::BRUEGAL_ROOM_MAX_Y, 51.2f);
    EXPECT_LT(S::BRUEGAL_ROOM_MAX_Y, 53.0f);   // the next cell's mesh (Inmate 79094 at y 54)
    EXPECT_LT(S::BRUEGAL_ROOM_MIN_Y, S::BRUEGAL_SPAWN.y);
    EXPECT_GT(S::BRUEGAL_ROOM_MAX_Y, S::BRUEGAL_SPAWN.y);
    // Kam's room, y -83.8 to -59.8, and his door's corridor (Convict 79075 at y -70.9).
    EXPECT_LT(S::KAM_ROOM_MIN_Y, -83.8f);
    EXPECT_GT(S::KAM_ROOM_MAX_Y, -59.8f);
    EXPECT_LT(S::KAM_ROOM_MAX_Y, -57.0f);      // the cells north of it (Convict 79089 wanders to y -57)
    // The hall's rows reach the arms' near units but not Kam's wing.
    EXPECT_GT(Dist2(S::HALL_CENTER, S::KAM_SPAWN), S::HALL_ROOM_RADIUS + S::BOSS_DETECTION);
    EXPECT_GT(Dist2(S::HALL_CENTER, 124.7f, -70.9f), S::HALL_ROOM_RADIUS + 5.0f);   // Convict 79075, Kam's door
}
