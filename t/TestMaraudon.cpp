/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "gtest/gtest.h"

#include <cmath>
#include <cstdint>
#include <iterator>

#include "Ai/Dungeon/DungeonClear/Data/Events/MaraudonData.h"

// Maraudon (map 349): the pure half of the clear's data (MaraudonData.h), no engine
// types, so it runs on the host as well as in the module suite. The registries that
// read these numbers are pinned in t/TestBossRoster.cpp (the roster),
// t/TestRunWing.cpp (the sections), t/TestRoomAggro.cpp (the rows),
// t/TestEventRegistry.cpp (the one event) and t/TestTestDungeonRegistry.cpp (the
// test rows).
namespace
{
    namespace D = DcMaraudon;

    float Dist2(D::Point const& a, D::Point const& b)
    {
        return std::hypot(a.x - b.x, a.y - b.y);
    }
}

// The instance contract (MaraudonRework.h): slots 0 to 7 are the DBC bits (422-429;
// the heroic copies 1185-1192 keep them); Meshlok has no slot, only his roll and his
// kill flag.
TEST(DcMaraudonTest, SlotsAndDataMirrorTheRework)
{
    std::uint32_t const slots[] = { D::SLOT_NOXXION, D::SLOT_RAZORLASH, D::SLOT_VYLETONGUE, D::SLOT_CELEBRAS,
                                    D::SLOT_LANDSLIDE, D::SLOT_GIZLOCK, D::SLOT_ROTGRIP, D::SLOT_THERADRAS };
    for (std::uint32_t i = 0; i < std::size(slots); ++i)
        EXPECT_EQ(slots[i], i);
    EXPECT_EQ(D::BOSS_COUNT, 8u);
    EXPECT_EQ(D::STATE_NOT_STARTED, 0u);
    EXPECT_EQ(D::STATE_IN_PROGRESS, 1u);
    EXPECT_EQ(D::STATE_FAIL, 2u);
    EXPECT_EQ(D::STATE_DONE, 3u);

    EXPECT_EQ(D::DATA_MESHLOK_ROLL, 100u);
    EXPECT_EQ(D::DATA_MESHLOK_KILLED, 101u);
    EXPECT_EQ(D::DATA_HARD_MODE_ARMED, 102u);
    EXPECT_EQ(D::DATA_SPEWER_OPEN, 105u);
    EXPECT_EQ(D::DATA_GM_HARD_MODE, 191u);
    EXPECT_EQ(D::RARE_PRESENT, 1u);
    EXPECT_EQ(D::RARE_ABSENT, 2u);
}

// The sections' bits (the harness's kill count): Orange 0-1, Purple 2-3, Pristine
// 4-7 (Rotgrip's bit 6 is Pristine's though he is fought first).
TEST(DcMaraudonTest, SectionMasksSplitTheEightBits)
{
    EXPECT_EQ(D::ENCOUNTER_MASK_ORANGE, 0x03u);
    EXPECT_EQ(D::ENCOUNTER_MASK_PURPLE, 0x0Cu);
    EXPECT_EQ(D::ENCOUNTER_MASK_PRISTINE, 0xF0u);
    EXPECT_NE(D::ENCOUNTER_MASK_PRISTINE & (1u << D::SLOT_ROTGRIP), 0u);
}

// The Finder entries (WP-H): normal 26, 272, 273; heroic 338-340; heroic at 60.
TEST(DcMaraudonTest, FinderEntriesAndLevels)
{
    EXPECT_EQ(D::LFG_ORANGE, 26u);
    EXPECT_EQ(D::LFG_PURPLE, 272u);
    EXPECT_EQ(D::LFG_PRISTINE, 273u);
    EXPECT_EQ(D::LFG_ORANGE_HEROIC, 338u);
    EXPECT_EQ(D::LFG_PURPLE_HEROIC, 339u);
    EXPECT_EQ(D::LFG_PRISTINE_HEROIC, 340u);
    EXPECT_EQ(D::HEROIC_LEVEL, 60u);
    // Each section at its top boss's level (the bosses are 44 to 48).
    EXPECT_EQ(D::RUN_LEVEL_ORANGE, 46u);
    EXPECT_EQ(D::RUN_LEVEL_PURPLE, 46u);
    EXPECT_EQ(D::RUN_LEVEL_PRISTINE, 48u);
    EXPECT_EQ(D::RUN_LEVEL_WHOLE, 48u);
}

// The route keys (s7 #10 A, #11 A, #13 A): one key per anchor, 1 to 9; Meshlok
// between Vyletongue and Celebras; Rotgrip first of Pristine, before Landslide.
TEST(DcMaraudonTest, RouteKeysFollowTheRulings)
{
    std::int32_t const route[] = { D::ORDER_NOXXION, D::ORDER_RAZORLASH, D::ORDER_VYLETONGUE, D::ORDER_MESHLOK,
                                   D::ORDER_CELEBRAS, D::ORDER_ROTGRIP, D::ORDER_LANDSLIDE, D::ORDER_GIZLOCK,
                                   D::ORDER_THERADRAS };
    for (std::size_t i = 0; i < std::size(route); ++i)
        EXPECT_EQ(route[i], static_cast<std::int32_t>(i + 1)) << i;
    EXPECT_LT(D::ORDER_ROTGRIP, D::ORDER_LANDSLIDE);
    EXPECT_LT(D::ORDER_VYLETONGUE, D::ORDER_MESHLOK);
    EXPECT_LT(D::ORDER_MESHLOK, D::ORDER_CELEBRAS);
}

// S0's moved spots and the Pristine tree: Rotgrip's 40 yd arena stops well short of
// the trunk split (D6: about 96 yd), so the leash never reaches the shared trunk the
// run walks back along.
TEST(DcMaraudonTest, MovedSpotsAndThePristineTree)
{
    EXPECT_FLOAT_EQ(D::ROTGRIP_SPOT.x, 348.378f);
    EXPECT_FLOAT_EQ(D::ROTGRIP_SPOT.y, -2.967f);
    EXPECT_FLOAT_EQ(D::GIZLOCK_SPOT.x, 137.28f);
    EXPECT_FLOAT_EQ(D::GIZLOCK_SPOT.y, -366.16f);
    EXPECT_FLOAT_EQ(D::MESHLOK_SPOT.x, 763.11f);
    EXPECT_FLOAT_EQ(D::MESHLOK_SPOT.y, -96.49f);
    EXPECT_GT(Dist2(D::ROTGRIP_SPOT, D::TRUNK_SPLIT), 85.0f);
    EXPECT_LT(Dist2(D::ROTGRIP_SPOT, D::TRUNK_SPLIT), 105.0f);
    // The Pristine start is the Finder's (lfg_dungeon_template 273), a water poly.
    EXPECT_FLOAT_EQ(D::START_PRISTINE.x, 495.702f);
    EXPECT_FLOAT_EQ(D::START_PRISTINE.y, 17.3372f);
}

// Each room row's pull-out sits under the radius and at least a yard under the
// closest named unit's reach (wander or patrol included; a patrol's closest pass,
// not its nearest vertex), so every one is dragged out.
TEST(DcMaraudonTest, RoomPullOutsSitUnderTheClosestUnit)
{
    struct Room
    {
        float radius;
        float pullOut;
        float closest;   // the closest the room's named units come to the boss (yd)
        float farthest;  // the farthest named unit (yd)
    };
    Room const rooms[] = {
        { D::NOXXION_ROOM_RADIUS, D::NOXXION_ROOM_PULLOUT, 29.8f - 2.0f, 39.7f },
        { D::RAZORLASH_ROOM_RADIUS, D::RAZORLASH_ROOM_PULLOUT, 44.4f - 1.0f, 58.2f },
        { D::VYLETONGUE_ROOM_RADIUS, D::VYLETONGUE_ROOM_PULLOUT, 28.3f, 103.8f + 5.0f },   // his formation pair left
        { D::MESHLOK_ROOM_RADIUS, D::MESHLOK_ROOM_PULLOUT, 16.2f - 3.0f, 38.2f },
        { D::LANDSLIDE_ROOM_RADIUS, D::LANDSLIDE_ROOM_PULLOUT, 54.5f, 68.9f },
        { D::GIZLOCK_ROOM_RADIUS, D::GIZLOCK_ROOM_PULLOUT, 15.1f, 85.1f },   // the Guardian's leg 2-3
    };
    for (Room const& r : rooms)
    {
        EXPECT_GT(r.pullOut, 0.0f);
        EXPECT_LE(r.pullOut + 1.0f, r.closest);
        EXPECT_GE(r.radius, r.farthest);
    }
}
