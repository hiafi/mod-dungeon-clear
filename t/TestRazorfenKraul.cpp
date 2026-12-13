/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "gtest/gtest.h"

#include <cmath>
#include <cstdint>
#include <iterator>

#include "Ai/Dungeon/DungeonClear/Data/Events/RazorfenKraulData.h"

// Razorfen Kraul (map 47): the pure half of the clear's data (RazorfenKraulData.h),
// no engine types, so it runs on the host as well as in the module suite. The
// registries that read these numbers are pinned in t/TestRunWing.cpp (the roster,
// the order and the wings), t/TestDungeonEvent.cpp (the ward door wait),
// t/TestRoomAggro.cpp (the rows) and t/TestTestDungeonRegistry.cpp (the test rows).
namespace
{
    namespace K = DcRazorfenKraul;

    float Dist2(K::Point const& a, K::Point const& b)
    {
        return std::hypot(a.x - b.x, a.y - b.y);
    }

    float Dist3(K::Point const& a, K::Point const& b)
    {
        return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
    }

    // Agathelos's notice at level 27 against a level 27 party (detection 20).
    constexpr float kBossNotice = 20.0f;
}

// The instance contract (RazorfenKraulRework.h): slots 0 to 5 are the DBC bits,
// the rares 6 and 7, the mini boss 8 and the hard mode 9 have none.
TEST(DcRazorfenKraulTest, SlotsAndMaskMirrorTheRework)
{
    std::uint32_t const slots[] = { K::SLOT_ROOGUG, K::SLOT_AGGEM, K::SLOT_JARGBA, K::SLOT_RAMTUSK, K::SLOT_CHARLGA,
                                    K::SLOT_AGATHELOS, K::SLOT_HALMGAR, K::SLOT_BLIND_HUNTER, K::SLOT_TAINTED_BLOOD,
                                    K::SLOT_OUR_NEW_ALLIES };
    for (std::uint32_t i = 0; i < std::size(slots); ++i)
        EXPECT_EQ(slots[i], i);
    EXPECT_EQ(K::MAIN_ENCOUNTER_MASK, 0x3Fu);
    // The rares, the mini boss and the hard mode carry no bit.
    EXPECT_EQ(K::MAIN_ENCOUNTER_MASK >> K::SLOT_HALMGAR, 0u);
    EXPECT_EQ(K::DATA_HALMGAR_ROLL, 110u);
    EXPECT_EQ(K::DATA_HUNTER_ROLL, 111u);
    EXPECT_EQ(K::RARE_ABSENT, 2u);
    EXPECT_EQ(K::DATA_AGATHELOS_WALK, 120u);
    EXPECT_EQ(K::WALK_PENNED, 0u);
    EXPECT_EQ(K::WALK_WALKING, 1u);
    EXPECT_EQ(K::WALK_AT_STOP, 2u);
    EXPECT_EQ(K::DATA_HARD_MODE, 100u);
    EXPECT_EQ(K::DATA_WILLIX_DEFENSE, 130u);
}

// D8H's contract: the hard mode is a human's (the vial refuses bots); its units are
// fought through the boss module's descriptor, never driven by a step here.
TEST(DcRazorfenKraulTest, HardModeUnitsMirrorTheRework)
{
    EXPECT_EQ(K::ITEM_TRIGGER_VIAL, 70920u);
    EXPECT_EQ(K::NPC_RISEN_DEATHS_HEAD, 301894u);
    EXPECT_EQ(K::NPC_PLAGUED_ABOMINATION, 301895u);
    EXPECT_EQ(K::NPC_PLAGUE_PATCH_STALKER, 301897u);
    EXPECT_EQ(K::SLOT_OUR_NEW_ALLIES, 9u);
    std::uint32_t const bosses[] = { K::NPC_ROOGUG, K::NPC_AGGEM, K::NPC_JARGBA, K::NPC_RAMTUSK, K::NPC_CHARLGA,
                                     K::NPC_AGATHELOS, K::NPC_HALMGAR, K::NPC_BLIND_HUNTER, K::NPC_TAINTED_BLOOD };
    for (std::uint32_t boss : bosses)
    {
        EXPECT_NE(boss, K::NPC_RISEN_DEATHS_HEAD);
        EXPECT_NE(boss, K::NPC_PLAGUED_ABOMINATION);
        EXPECT_NE(boss, K::NPC_PLAGUE_PATCH_STALKER);
    }
}

TEST(DcRazorfenKraulTest, FinderAndLevels)
{
    EXPECT_EQ(K::MAP_ID, 47u);
    EXPECT_EQ(K::LFG_NORMAL, 16u);
    EXPECT_EQ(K::LFG_HEROIC, 335u);
    EXPECT_EQ(K::RUN_LEVEL, 27u);      // s7 #18 A: the bosses' level (the row was 30)
    EXPECT_EQ(K::HEROIC_LEVEL, 60u);
    EXPECT_NEAR(K::ZONE_IN.x, 1943.00f, 0.01f);
    EXPECT_NEAR(K::ZONE_IN.y, 1544.63f, 0.01f);
    EXPECT_NEAR(K::ZONE_IN.z, 82.00f, 0.01f);
    EXPECT_NEAR(K::ZONE_IN.o, 1.38f, 0.001f);
}

// s3.12: Roogug, Jargba, Aggem, Ramtusk, Halmgar, Agathelos, the Blind Hunter,
// Charlga; the lower caves after all of them on the one scale.
TEST(DcRazorfenKraulTest, OrderIsTheRoute)
{
    std::int32_t const keys[] = { K::ORDER_ROOGUG, K::ORDER_JARGBA, K::ORDER_AGGEM, K::ORDER_RAMTUSK,
                                  K::ORDER_HALMGAR, K::ORDER_AGATHELOS, K::ORDER_BLIND_HUNTER, K::ORDER_CHARLGA,
                                  K::ORDER_TAINTED_BLOOD };
    for (std::size_t i = 0; i < std::size(keys); ++i)
        EXPECT_EQ(keys[i], static_cast<std::int32_t>(i + 1));
    EXPECT_EQ(K::EVENT_ROOM_AGGRO, 1u);
    EXPECT_EQ(K::EVENT_WARD_DOOR, 2u);
    EXPECT_EQ(K::OBJ_WARD_DOOR, 1u);
}

// The moved bosses' anchors are their new spots on the trunk, far from the stock
// ones (D1, D3); Agathelos's is his stop in the hall, not his pen; Charlga's is
// her ramp foot, below and in front of her platform.
TEST(DcRazorfenKraulTest, AnchorsAreTheFightSpots)
{
    EXPECT_GT(Dist2(K::ROOGUG_SPOT, K::ROOGUG_STOCK_SPAWN), 100.0f);
    EXPECT_GT(Dist2(K::AGGEM_SPOT, K::AGGEM_STOCK_SPAWN), 100.0f);
    EXPECT_NEAR(K::AGATHELOS_STOP.x, 2081.0f, 0.01f);   // s7 #24 A, the hall's center
    EXPECT_NEAR(K::AGATHELOS_STOP.y, 1995.0f, 0.01f);
    EXPECT_GT(Dist2(K::AGATHELOS_STOP, K::AGATHELOS_PEN), 80.0f);
    // The ramp foot: 37.2 yd from the platform's center, 7.8 yd below it.
    EXPECT_NEAR(Dist2(K::CHARLGA_RAMP_FOOT, K::CHARLGA_SPOT), 37.2f, 0.2f);
    EXPECT_LT(K::CHARLGA_RAMP_FOOT.z, K::CHARLGA_SPOT.z - 7.0f);
    // The Tainted Blood is far off the main route (the lower caves).
    EXPECT_GT(Dist2(K::TAINTED_BLOOD_SPOT, K::HALMGAR_SPOT), 60.0f);
}

// The ward door wait: the hold is outside Agathelos's notice once he stands at his
// stop, far from the door his walk comes out of, and the clear's circle round the
// stop takes in both keepers (22.0 / 23.5 yd) and the hall's trash (13 to 26 yd)
// but not the pen (the boss himself is also kept out by the entry filter).
TEST(DcRazorfenKraulTest, WardDoorWaitGeometry)
{
    EXPECT_GT(Dist2(K::WARD_HOLD, K::AGATHELOS_STOP), kBossNotice + K::WARD_HOLD_RADIUS);
    EXPECT_GT(Dist2(K::WARD_HOLD, K::WARD_DOOR), 45.0f);
    EXPECT_LE(K::WARD_HOLD_RADIUS, K::WARD_ARRIVE_RADIUS);
    EXPECT_GE(K::WARD_SETTLE_RADIUS, K::WARD_ARRIVE_RADIUS + 1.0f);
    K::Point const keeperA = { 2063.81f, 2008.77f, 64.2132f };   // guid 87482
    K::Point const keeperB = { 2069.23f, 2015.30f, 64.0441f };   // guid 87481
    for (K::Point const& k : { keeperA, keeperB })
    {
        EXPECT_LT(Dist2(k, K::AGATHELOS_STOP), K::WARD_CLEAR_RADIUS);
        EXPECT_LT(std::fabs(k.z - K::AGATHELOS_STOP.z), K::WARD_CLEAR_ZBAND);
        EXPECT_LT(Dist3(k, K::WARD_DOOR), 50.0f);   // the door's 50 yd keeper check
    }
    EXPECT_GT(Dist2(K::AGATHELOS_PEN, K::AGATHELOS_STOP), K::WARD_CLEAR_RADIUS + 50.0f);
    // The door's SmartAI ticks every 5 s and the walk is 94 yd; a walk that never
    // arrives is ended by the instance's fallback (F-1a), which this hold outlasts
    // (F-1b, R-1-FW m-2): over two minutes.
    EXPECT_GE(K::WARD_WAIT_TIMEOUT_MS, 120000u);
}

// F-1b (R-1-FW m-3): the hold is a cleared spot. The bats at the mouth (live
// 2026-12-10, level 26: a level 27 party is noticed at 19 yd) that the circle
// round the stop misses are inside the circle round the hold at any point of
// their wander, on its floor band.
TEST(DcRazorfenKraulTest, WardHoldIsAClearedSpot)
{
    struct Bat
    {
        K::Point at;
        float wander;
        char const* name;
    };
    Bat const bats[] = {
        { { 2078.21f, 1962.31f, 63.0147f }, 3.0f, "Kraul Bat 87459" },
        { { 2092.03f, 1966.71f, 64.9646f }, 3.0f, "Kraul Bat 87464" },
        { { 2081.03f, 1945.39f, 63.9449f }, 3.0f, "Greater Kraul Bat 87462" },
    };
    constexpr float kBatNotice = 19.0f;
    for (Bat const& b : bats)
    {
        // Missed by the stop's circle (the R-1-FW finding)...
        EXPECT_GT(Dist2(b.at, K::AGATHELOS_STOP), K::WARD_CLEAR_RADIUS) << b.name;
        // ...could reach the held party...
        EXPECT_LT(Dist2(b.at, K::WARD_HOLD) - b.wander - K::WARD_HOLD_RADIUS, kBatNotice) << b.name;
        // ...and is inside the hold's circle wherever it wanders, on the band.
        EXPECT_LT(Dist2(b.at, K::WARD_HOLD) + b.wander, K::WARD_HOLD_CLEAR_RADIUS) << b.name;
        EXPECT_LT(std::fabs(b.at.z - K::WARD_HOLD.z), K::WARD_CLEAR_ZBAND) << b.name;
    }
    // The next bat south (87461, 27.7 yd, wander 3) cannot reach a held party.
    K::Point const far = { 2081.88f, 1939.52f, 65.5034f };
    EXPECT_GT(Dist2(far, K::WARD_HOLD) - 3.0f - K::WARD_HOLD_RADIUS, kBatNotice);
}

// CLEAR1 (2026-12-12): the hold sits on open floor clear of the mound at the
// mouth (x 2077-2085, y 1968-1972, meshed top z 66.2-67.0, ringed by holes)
// whose north face wedged the tank 5-6 yd short of the old spot (2080.5, 1968.5).
// The mesh itself is a navmesh-tool check (B0 dump at 0.5 yd: poly z 65.49,
// z 64.96-65.91 within 3 yd, nearest hole or wall 5.9 yd); this pins the spot the
// probe measured and its distance from the mound.
TEST(DcRazorfenKraulTest, WardHoldIsClearOfTheMound)
{
    EXPECT_NEAR(K::WARD_HOLD.x, 2090.0f, 0.01f);
    EXPECT_NEAR(K::WARD_HOLD.y, 1966.0f, 0.01f);
    EXPECT_NEAR(K::WARD_HOLD.z, 65.5f, 0.1f);
    // The mound's east edge, plus the hold radius, stays short of the hold.
    constexpr float kMoundMaxX = 2085.5f;
    constexpr float kMoundMinY = 1968.0f;
    constexpr float kMoundMaxY = 1975.5f;   // its north face, where the tank wedged
    float const dx = K::WARD_HOLD.x - kMoundMaxX;
    EXPECT_GT(dx, K::WARD_HOLD_RADIUS);
    // The walk back from the stop passes east of the mound: the stop -> hold line
    // is past the mound's east edge where it crosses the mound's rows.
    for (float y : { kMoundMinY, 1972.0f, kMoundMaxY })
    {
        float const t = (K::AGATHELOS_STOP.y - y) / (K::AGATHELOS_STOP.y - K::WARD_HOLD.y);
        float const x = K::AGATHELOS_STOP.x + (K::WARD_HOLD.x - K::AGATHELOS_STOP.x) * t;
        EXPECT_GT(x, kMoundMaxX + 0.5f) << "y " << y;
    }
}

// CLEAR1 (2026-12-12), bug 3: the keeper backstop searches from the bot, and the
// step can run with the tank at the hold (a rewind or a re-entry). Both Ward
// Keeper spawns (live DB, entry 4625, the only two on map 47) sit inside the
// search from the hold, with room for the tank's 4 yd hold ring.
TEST(DcRazorfenKraulTest, WardKeeperSearchReachesBothKeepersFromTheHold)
{
    K::Point const keepers[] = {
        { 2063.81f, 2008.77f, 64.2132f },   // guid 87482
        { 2069.23f, 2015.30f, 64.0441f },   // guid 87481
    };
    for (K::Point const& k : keepers)
    {
        EXPECT_LT(Dist2(k, K::WARD_HOLD), K::WARD_KEEPER_SEARCH);
        EXPECT_LT(Dist3(k, K::WARD_HOLD) + K::WARD_HOLD_RADIUS, K::WARD_KEEPER_SEARCH);
    }
}

// Every row's pull-out sits under its radius, and the rows' radii hold what the
// boss reports name (spawn distances, live 2026-12-10).
TEST(DcRazorfenKraulTest, RoomRowsFitTheirUnits)
{
    struct RowCase
    {
        float radius, pullOut, nearestKept, farthestKept, nearestOut;
        char const* name;
    };
    RowCase const rows[] = {
        { K::ROOGUG_ROOM_RADIUS, K::ROOGUG_ROOM_PULLOUT, 25.8f, 32.0f, 39.3f, "Roogug" },
        { K::JARGBA_ROOM_RADIUS, K::JARGBA_ROOM_PULLOUT, 6.5f, 42.1f, 51.9f, "Jargba" },
        { K::AGGEM_ROOM_RADIUS, K::AGGEM_ROOM_PULLOUT, 26.2f - 2.0f, 28.7f, 37.4f, "Aggem" },
        { K::RAMTUSK_ROOM_RADIUS, K::RAMTUSK_ROOM_PULLOUT, 26.1f, 44.2f, 48.4f - 2.0f, "Ramtusk" },
        { K::HALMGAR_ROOM_RADIUS, K::HALMGAR_ROOM_PULLOUT, 13.3f, 16.6f + 1.0f, 36.2f, "Halmgar" },
        { K::BLIND_HUNTER_ROOM_RADIUS, K::BLIND_HUNTER_ROOM_PULLOUT, 12.4f - 3.0f, 12.4f + 3.0f, 42.5f - 3.0f,
          "Blind Hunter" },
        { K::TAINTED_BLOOD_ROOM_RADIUS, K::TAINTED_BLOOD_ROOM_PULLOUT, 21.5f - 3.0f, 31.3f, 32.2f,
          "The Tainted Blood" },
    };
    for (RowCase const& r : rows)
    {
        EXPECT_GT(r.pullOut, 0.0f) << r.name;
        EXPECT_LT(r.pullOut, r.nearestKept) << r.name;
        EXPECT_GE(r.radius, r.farthestKept) << r.name;
        EXPECT_LT(r.radius, r.nearestOut) << r.name;
    }
    // Charlga's row is measured from her ramp foot: both Stalkers (32.9 / 40.0) in,
    // the lower cave's nearest priest (41.2) out.
    EXPECT_GT(K::CHARLGA_ROOM_RADIUS, 40.0f);
    EXPECT_LT(K::CHARLGA_ROOM_RADIUS, 41.2f);
}
