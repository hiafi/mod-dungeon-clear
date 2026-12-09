/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "gtest/gtest.h"

#include <cmath>
#include <cstdint>
#include <iterator>

#include "Ai/Dungeon/DungeonClear/Data/Events/WailingCavernsData.h"

// Wailing Caverns (map 43): the pure half of the clear's data (WailingCavernsData.h),
// no engine types, so it runs on the host as well as in the module suite. The
// registries that read these numbers are pinned in t/TestBossRoster.cpp,
// t/TestDungeonEvent.cpp, t/TestRoomAggro.cpp, t/TestNeverTarget.cpp,
// t/TestRunWing.cpp and t/TestTestDungeonRegistry.cpp.
namespace
{
    namespace W = DcWailingCaverns;

    float Dist2(W::Point const& a, W::Point const& b)
    {
        return std::hypot(a.x - b.x, a.y - b.y);
    }

    float Dist3(W::Point const& a, W::Point const& b)
    {
        return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
    }
}

// The instance contract (WailingCavernsRework.h): slots 0 to 7 are the DBC bits,
// the rare 8 and the hard mode 9 have none.
TEST(DcWailingCavernsTest, SlotsAndMasksMirrorTheRework)
{
    std::uint32_t const slots[] = { W::SLOT_ANACONDRA, W::SLOT_COBRAHN, W::SLOT_KRESH, W::SLOT_PYTHAS, W::SLOT_SKUM,
                                    W::SLOT_SERPENTIS, W::SLOT_VERDAN, W::SLOT_MUTANUS, W::SLOT_FAERIE_DRAGON,
                                    W::SLOT_WAKE_ALL };
    for (std::uint32_t i = 0; i < std::size(slots); ++i)
        EXPECT_EQ(slots[i], i);
    EXPECT_EQ(W::BIT_MUTANUS, 7u);
    EXPECT_EQ(W::SECTION_1_ENCOUNTER_MASK, 0x07u);
    EXPECT_EQ(W::SECTION_2_ENCOUNTER_MASK, 0x78u);
    EXPECT_EQ(W::FULL_CLEAR_ENCOUNTER_MASK, 0xFFu);
    EXPECT_EQ(W::SECTION_1_ENCOUNTER_MASK & W::SECTION_2_ENCOUNTER_MASK, 0u);
    EXPECT_EQ(W::SECTION_1_ENCOUNTER_MASK | W::SECTION_2_ENCOUNTER_MASK | (1u << W::BIT_MUTANUS),
              W::FULL_CLEAR_ENCOUNTER_MASK);
    // The rare and the hard mode carry no bit in any mask.
    EXPECT_EQ(W::FULL_CLEAR_ENCOUNTER_MASK >> W::SLOT_FAERIE_DRAGON, 0u);
}

TEST(DcWailingCavernsTest, FinderSectionsAndLevels)
{
    EXPECT_EQ(W::SectionOfLfgDungeon(W::LFG_SECTION_1), 1u);
    EXPECT_EQ(W::SectionOfLfgDungeon(W::LFG_SECTION_1_HEROIC), 1u);
    EXPECT_EQ(W::SectionOfLfgDungeon(W::LFG_SECTION_2), 2u);
    EXPECT_EQ(W::SectionOfLfgDungeon(W::LFG_SECTION_2_HEROIC), 2u);
    EXPECT_EQ(W::SectionOfLfgDungeon(0), 0u);
    EXPECT_EQ(W::LFG_SECTION_1, 1u);
    EXPECT_EQ(W::LFG_SECTION_1_HEROIC, 333u);
    EXPECT_EQ(W::LFG_SECTION_2, 332u);
    EXPECT_EQ(W::LFG_SECTION_2_HEROIC, 334u);
    EXPECT_EQ(W::RUN_LEVEL, 20u);
    EXPECT_EQ(W::HEROIC_LEVEL, 60u);
}

// The route's keys: one strictly increasing scale, section 1 before section 2,
// the drop between Skum and Serpentis, the shaft between Verdan and Mutanus.
TEST(DcWailingCavernsTest, OrderKeysFollowTheRoute)
{
    std::int32_t const keys[] = { W::ORDER_ANACONDRA, W::ORDER_KRESH, W::ORDER_COBRAHN, W::ORDER_FAERIE_DRAGON,
                                  W::ORDER_PYTHAS, W::ORDER_SKUM, W::ORDER_DROP, W::ORDER_SERPENTIS,
                                  W::ORDER_VERDAN, W::ORDER_SHAFT, W::ORDER_MUTANUS };
    for (std::size_t i = 1; i < std::size(keys); ++i)
        EXPECT_LT(keys[i - 1], keys[i]) << i;
    EXPECT_GE(keys[0], 0);
}

// Event and objective ids: 2 is the retired escort's and nothing reuses it.
TEST(DcWailingCavernsTest, TheEscortIdsStayRetired)
{
    for (std::uint32_t id : { W::EVENT_DROP, W::EVENT_SHAFT, W::EVENT_ROOM_AGGRO, W::EVENT_WAKE, W::EVENT_RITUAL })
        EXPECT_NE(id, W::EVENT_ESCORT_RETIRED);
    EXPECT_EQ(W::EVENT_ESCORT_RETIRED, 2u);
    EXPECT_NE(W::OBJ_DROP, W::OBJ_ESCORT_RETIRED);
    EXPECT_NE(W::OBJ_SHAFT, W::OBJ_ESCORT_RETIRED);
    EXPECT_EQ(W::EVENT_DROP, 1u);    // kept
    EXPECT_EQ(W::EVENT_SHAFT, 3u);   // kept
}

// The awakening: the Mutanus anchor (his stop) brings the tank inside the wake
// range of the ritual spot, and the hold covers the chamber round the bed.
TEST(DcWailingCavernsTest, TheMutanusAnchorStandsAtTheRitual)
{
    EXPECT_LT(Dist3(W::MUTANUS_STOP, W::RITUAL_SPOT), 1.5f);
    EXPECT_LT(Dist3(W::MUTANUS_STOP, W::RITUAL_SPOT), W::WAKE_RANGE);
    EXPECT_LE(W::WAKE_RANGE, W::WAKE_GOSSIP_SEARCH);
    EXPECT_LT(Dist3(W::NARALEX_BED, W::RITUAL_SPOT), 5.0f);
    EXPECT_GE(W::RITUAL_HOLD_RADIUS, W::WAKE_RANGE);
    EXPECT_GE(W::MUTANUS_SCAN, W::RITUAL_HOLD_RADIUS);
    EXPECT_GT(W::RITUAL_SPAWN_TIMEOUT_MS, W::RITUAL_MS);
    // The awakening states and the menu (D9's actions, pinned by D9H's test).
    EXPECT_EQ(W::AWAKE_WAITING, 2u);
    EXPECT_EQ(W::AWAKE_RITUAL, 3u);
    EXPECT_EQ(W::GOSSIP_MENU_WAITING, 5300061u);
    EXPECT_EQ(W::GOSSIP_ACTION_WAKE, 1001u);
    EXPECT_NE(W::GOSSIP_ACTION_WAKE, W::GOSSIP_ACTION_WAKE_ALL);
    EXPECT_NE(W::GOSSIP_ACTION_WAKE, W::GOSSIP_ACTION_STAND_DOWN);
}

// The two one-way drops: the drop lands about 9.4 yd across and 5.6 down; the shaft
// falls pure vertical (no horizontal travel) about 76.8 yd, from a mouth a few yards
// off the lip.
TEST(DcWailingCavernsTest, TheDropAndTheShaftAreOneWayLegs)
{
    EXPECT_NEAR(Dist2(W::DROP_LIP, W::DROP_LANDING), 9.4f, 0.2f);
    EXPECT_NEAR(W::DROP_LIP.z - W::DROP_LANDING.z, 5.6f, 0.1f);
    EXPECT_FLOAT_EQ(W::SHAFT_MOUTH.x, W::SHAFT_LANDING.x);
    EXPECT_FLOAT_EQ(W::SHAFT_MOUTH.y, W::SHAFT_LANDING.y);
    EXPECT_NEAR(W::SHAFT_MOUTH.z - W::SHAFT_LANDING.z, 76.8f, 0.1f);
    EXPECT_LT(Dist2(W::SHAFT_LIP, W::SHAFT_MOUTH), 8.0f);
    EXPECT_GT(W::DROP_ARRIVE_RADIUS, 3.0f);   // wider than the event's settle radius
    EXPECT_GT(W::SHAFT_ARRIVE_RADIUS, 4.0f);
}

// Room rows: each pull-out is above zero (it forces the advanced pull) and under its
// radius; all but Skum's sit under the bosses' 12 yd detection.
TEST(DcWailingCavernsTest, RoomRowsAreSane)
{
    struct Row
    {
        float radius;
        float pullOut;
    };
    Row const rows[] = { { W::ANACONDRA_ROOM_RADIUS, W::ANACONDRA_ROOM_PULLOUT },
                         { W::COBRAHN_ROOM_RADIUS, W::COBRAHN_ROOM_PULLOUT },
                         { W::PYTHAS_ROOM_RADIUS, W::PYTHAS_ROOM_PULLOUT },
                         { W::SKUM_ROOM_RADIUS, W::SKUM_ROOM_PULLOUT },
                         { W::FAERIE_DRAGON_ROOM_RADIUS, W::FAERIE_DRAGON_ROOM_PULLOUT },
                         { W::SERPENTIS_ROOM_RADIUS, W::SERPENTIS_ROOM_PULLOUT } };
    for (Row const& r : rows)
    {
        EXPECT_GT(r.pullOut, 0.0f);
        EXPECT_LT(r.pullOut, r.radius);
    }
    for (float pullOut : { W::ANACONDRA_ROOM_PULLOUT, W::COBRAHN_ROOM_PULLOUT, W::PYTHAS_ROOM_PULLOUT,
                           W::FAERIE_DRAGON_ROOM_PULLOUT, W::SERPENTIS_ROOM_PULLOUT })
        EXPECT_LT(pullOut, 12.0f);
    // Skum's Druids (22.2 / 23.8 yd, static) are outside his pull-out and inside his room.
    EXPECT_LT(W::SKUM_ROOM_PULLOUT, 22.2f);
    EXPECT_GT(W::SKUM_ROOM_RADIUS, 23.8f);
}
