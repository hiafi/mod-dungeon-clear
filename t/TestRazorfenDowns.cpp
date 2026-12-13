/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "gtest/gtest.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>

#include "Ai/Dungeon/DungeonClear/Data/Events/RazorfenDownsData.h"

// Razorfen Downs (map 129): the pure half of the clear's data (RazorfenDownsData.h),
// no engine types, so it runs on the host as well as in the module suite. The
// registries that read these numbers are pinned in t/TestEventRegistry.cpp (the
// events and the roster), t/TestRoomAggro.cpp (the rows) and
// t/TestTestDungeonRegistry.cpp (the test row).
namespace
{
    namespace D = DcRazorfenDowns;

    float Dist2(D::Point const& a, D::Point const& b)
    {
        return std::hypot(a.x - b.x, a.y - b.y);
    }

    float Dist3(D::Point const& a, D::Point const& b)
    {
        return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
    }

    bool InIdolRoom(D::Point const& p)
    {
        return p.x >= D::IDOL_ROOM_MIN_X && p.x <= D::IDOL_ROOM_MAX_X && p.y >= D::IDOL_ROOM_MIN_Y &&
               p.y <= D::IDOL_ROOM_MAX_Y && p.z >= D::IDOL_ROOM_MIN_Z && p.z <= D::IDOL_ROOM_MAX_Z;
    }

    // Tuten'kash's notice (D2: detection 12 at his level against a level 37 party).
    constexpr float kTutenkashNotice = 12.0f;
}

// The instance contract (RazorfenDownsRework.h): slots 0 to 4 are the DBC bits
// (434-437 and 1179); Ragglesnout has no slot, only his roll and his kill flag.
TEST(DcRazorfenDownsTest, SlotsAndDataMirrorTheRework)
{
    std::uint32_t const slots[] = { D::SLOT_TUTENKASH, D::SLOT_MORDRESH, D::SLOT_GLUTTON, D::SLOT_AMNENNAR,
                                    D::SLOT_IDOL };
    for (std::uint32_t i = 0; i < std::size(slots); ++i)
        EXPECT_EQ(slots[i], i);
    EXPECT_EQ(D::BOSS_COUNT, 5u);
    EXPECT_EQ(D::ENCOUNTER_MASK, 0x1Fu);
    EXPECT_EQ(D::STATE_NOT_STARTED, 0u);
    EXPECT_EQ(D::STATE_FAIL, 2u);
    EXPECT_EQ(D::STATE_DONE, 3u);
    EXPECT_EQ(D::DATA_GONG, D::GO_GONG);   // the stock phase id is the gong's entry
    EXPECT_EQ(D::GONG_NOT_RUNG, 0u);
    EXPECT_EQ(D::GONG_RUNG, 1u);
    EXPECT_EQ(D::GONG_DONE, 3u);
    EXPECT_EQ(D::DATA_LONG_COLD_ARMED, 100u);
    EXPECT_EQ(D::DATA_RAGGLESNOUT_ROLL, 101u);
    EXPECT_EQ(D::RARE_PRESENT, 1u);
    EXPECT_EQ(D::RARE_ABSENT, 2u);
    EXPECT_EQ(D::DATA_IDOL_STATE, 102u);
    EXPECT_EQ(D::DATA_RAGGLESNOUT_KILLED, 106u);
    EXPECT_EQ(D::GOSSIP_MENU_RITUAL, 5300066u);
    EXPECT_EQ(D::GOSSIP_ACTION_BEGIN, 1001u);   // GOSSIP_ACTION_INFO_DEF + 1
}

TEST(DcRazorfenDownsTest, EntriesMirrorTheRework)
{
    EXPECT_EQ(D::NPC_TUTENKASH, 7355u);
    EXPECT_EQ(D::NPC_PLAGUEMAW, 7356u);
    EXPECT_EQ(D::NPC_MORDRESH, 7357u);
    EXPECT_EQ(D::NPC_GLUTTON, 8567u);
    EXPECT_EQ(D::NPC_RAGGLESNOUT, 7354u);
    EXPECT_EQ(D::NPC_AMNENNAR, 7358u);
    EXPECT_EQ(D::NPC_BELNISTRASZ, 8516u);
    EXPECT_EQ(D::NPC_MALCIN, 12865u);
    EXPECT_EQ(D::GO_GONG, 148917u);
    // The Long Cold is a human's: the Phylactery is named only so nothing here is on it.
    EXPECT_EQ(D::GO_COLDBRINGERS_PHYLACTERY, 301590u);
}

TEST(DcRazorfenDownsTest, FinderAndLevels)
{
    EXPECT_EQ(D::MAP_ID, 129u);
    EXPECT_EQ(D::LFG_NORMAL, 20u);
    EXPECT_EQ(D::LFG_HEROIC, 337u);
    EXPECT_EQ(D::RUN_LEVEL, 40u);      // FF flag 18: kept against the level 37 bosses
    EXPECT_EQ(D::HEROIC_LEVEL, 60u);
    EXPECT_NEAR(D::ZONE_IN.x, 2592.55f, 0.01f);
    EXPECT_NEAR(D::ZONE_IN.y, 1107.50f, 0.01f);
    EXPECT_NEAR(D::ZONE_IN.z, 51.29f, 0.01f);
    EXPECT_NEAR(D::ZONE_IN.o, 4.74f, 0.001f);
}

// HANDOFF s3.12: the Idol, the gong and Tuten'kash, Mordresh, Glutton, Ragglesnout,
// Amnennar, on one 1..N scale.
TEST(DcRazorfenDownsTest, OrderIsTheRoute)
{
    std::int32_t const keys[] = { D::ORDER_IDOL, D::ORDER_TUTENKASH, D::ORDER_MORDRESH, D::ORDER_GLUTTON,
                                  D::ORDER_RAGGLESNOUT, D::ORDER_AMNENNAR };
    for (std::size_t i = 0; i < std::size(keys); ++i)
        EXPECT_EQ(keys[i], static_cast<std::int32_t>(i + 1));
    EXPECT_EQ(D::EVENT_GONG, 1u);
    EXPECT_EQ(D::EVENT_APPROACH_TUTENKASH, 2u);
    EXPECT_EQ(D::EVENT_RITUAL, 3u);
    EXPECT_EQ(D::EVENT_ROOM_AGGRO, 4u);
    EXPECT_NE(D::OBJ_IDOL, D::OBJ_GONG);
}

// The ritual (D1): the channel point is inside the room D1 counts, the hold sits
// inside the arrive ring and the settle a yard outside it (RB-83, RB-138), and the
// clear's circle takes in the room's twelve stock hostiles but not the next cave.
TEST(DcRazorfenDownsTest, RitualGeometry)
{
    EXPECT_TRUE(InIdolRoom(D::CHANNEL_POINT));
    EXPECT_LE(D::IDOL_HOLD_RADIUS, D::IDOL_ARRIVE_RADIUS);
    EXPECT_GE(D::IDOL_SETTLE_RADIUS, D::IDOL_ARRIVE_RADIUS + 1.0f);
    // The room's stock hostiles stand 4.3 to 22.8 yd out at z 50.8 to 54.4; the
    // nearest outside it (the Quilguard 31962, the Reaver 31963), 41.7 yd.
    EXPECT_GT(D::IDOL_CLEAR_RADIUS, 22.8f + 1.0f);   // wander 1 at most
    EXPECT_LT(D::IDOL_CLEAR_RADIUS, 41.7f);
    EXPECT_GT(D::IDOL_CLEAR_ZBAND, 54.4f - D::CHANNEL_POINT.z);
    EXPECT_GT(D::IDOL_CLEAR_ZBAND, D::CHANNEL_POINT.z - 50.8f);
    // The room box's far corner: no unit in the box stands past the circle.
    D::Point const corners[] = { { D::IDOL_ROOM_MIN_X, D::IDOL_ROOM_MIN_Y, 0.0f },
                                 { D::IDOL_ROOM_MIN_X, D::IDOL_ROOM_MAX_Y, 0.0f },
                                 { D::IDOL_ROOM_MAX_X, D::IDOL_ROOM_MIN_Y, 0.0f },
                                 { D::IDOL_ROOM_MAX_X, D::IDOL_ROOM_MAX_Y, 0.0f } };
    float farthest = 0.0f;
    for (D::Point const& c : corners)
        farthest = std::max(farthest, Dist2(c, D::CHANNEL_POINT));
    EXPECT_NEAR(farthest, 39.1f, 0.2f);
    // Four waves and Plaguemaw run about 160 s: the hold outlasts a slow ritual.
    EXPECT_GE(D::IDOL_RITUAL_TIMEOUT_MS, 300000u);
    EXPECT_GE(D::IDOL_START_SETTLE_MS, 1000u);
    EXPECT_LE(D::IDOL_START_SETTLE_MS, 5000u);
}

// The gong (s7 #15 A): one ring from the platform; the clear takes the platform's
// pack (2.3 to 14.9 yd) and not the units 23.9 yd out and 3.6 yd down. Tuten'kash
// is summoned at the web spot, beyond the gong's ring and the use search.
TEST(DcRazorfenDownsTest, GongGeometry)
{
    EXPECT_GE(D::GONG_SETTLE_RADIUS, D::GONG_ARRIVE_RADIUS + 1.0f);
    EXPECT_GT(D::GONG_CLEAR_RADIUS, 14.9f);
    EXPECT_LT(D::GONG_CLEAR_RADIUS, 23.9f);
    EXPECT_LT(D::GONG_CLEAR_ZBAND, 3.6f);
    EXPECT_GE(D::GONG_USE_SEARCH, D::GONG_SETTLE_RADIUS);   // the ring reaches the gong from the settle ring
    EXPECT_NEAR(Dist2(D::GONG, D::WEB_FIGHT_SPOT), 52.8f, 0.5f);
    EXPECT_GT(D::TUTENKASH_SCAN, Dist3(D::GONG, D::WEB_FIGHT_SPOT));
}

// Tuten'kash's approach: the party stands on his spot, well inside his notice.
TEST(DcRazorfenDownsTest, TutenkashApproachIsInsideHisNotice)
{
    EXPECT_LT(D::WEB_APPROACH_RADIUS, kTutenkashNotice);
    EXPECT_NEAR(D::WEB_FIGHT_SPOT.x, 2543.0f, 0.01f);   // the S0 rev's summon spot
    EXPECT_NEAR(D::WEB_FIGHT_SPOT.y, 909.0f, 0.01f);
    EXPECT_NEAR(D::WEB_FIGHT_SPOT.z, 46.3f, 0.01f);
}

// Mordresh (D3): the anchor is the mound's foot, below his spawn; Malcin stands
// near it, cleared first by the room row.
TEST(DcRazorfenDownsTest, MordreshAnchorIsTheFoot)
{
    EXPECT_LT(D::MORDRESH_FOOT.z, D::MORDRESH_SPAWN.z - 5.0f);
    EXPECT_NEAR(Dist2(D::MALCIN_SPOT, D::MORDRESH_SPAWN), 32.4f, 0.3f);
    EXPECT_NEAR(Dist2(D::MALCIN_SPOT, D::MORDRESH_FOOT), 24.9f, 0.3f);
}

// Every row's pull-out sits under its nearest kept unit, and the radius holds the
// farthest (spawn distances from the live boss, the S0 rev's hides applied).
TEST(DcRazorfenDownsTest, RoomRowsFitTheirUnits)
{
    struct RowCase
    {
        float radius, pullOut, nearestKept, farthestKept;
        char const* name;
    };
    RowCase const rows[] = {
        { D::MORDRESH_ROOM_RADIUS, D::MORDRESH_ROOM_PULLOUT, 32.4f, 32.4f, "Mordresh (Malcin)" },
        { D::GLUTTON_ROOM_RADIUS, D::GLUTTON_ROOM_PULLOUT, 13.9f, 35.9f, "Glutton (the hall)" },
    };
    for (RowCase const& r : rows)
    {
        EXPECT_GT(r.pullOut, 0.0f) << r.name;
        EXPECT_LT(r.pullOut, r.nearestKept) << r.name;
        EXPECT_GE(r.radius, r.farthestKept) << r.name;
    }
    // The ledge above Glutton's hall (z 35.7 to 38.1) is out by entry: none of the
    // whitelisted entries is a ledge unit (Boneflayer Ghoul 7347, Centurion 7346,
    // Skeleton patrol 7343).
    for (std::uint32_t kept : { D::NPC_SKELETAL_FROSTWEAVER, D::NPC_SPLINTERBONE_WARRIOR, D::NPC_THORN_EATER_GHOUL,
                                D::NPC_FROZEN_SOUL })
        for (std::uint32_t ledge : { 7347u, 7346u, 7343u })
            EXPECT_NE(kept, ledge);
}
