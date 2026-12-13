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

    // The executor certifies a ClearRadius only from within 12 yd of its centre
    // (DungeonEventExecutor.cpp DC_EVENT_CLEAR_JUDGE_RADIUS).
    constexpr float kClearJudgeRadius = 12.0f;

    // Tuten'kash's arena (RazorfenDownsRework.h TutenkashArena(), F-1c, HANDOFF s10
    // #14 A): the room west of the gong, a 10-point polygon, z 44.1 to 54.3.
    D::Point const kTutenkashArena[] = { { 2506.6f, 881.5f, 0.0f }, { 2490.2f, 863.6f, 0.0f },
                                         { 2491.8f, 842.3f, 0.0f }, { 2500.3f, 833.7f, 0.0f },
                                         { 2520.0f, 834.3f, 0.0f }, { 2540.4f, 842.4f, 0.0f },
                                         { 2544.2f, 847.4f, 0.0f }, { 2545.3f, 873.1f, 0.0f },
                                         { 2536.8f, 883.7f, 0.0f }, { 2516.6f, 887.3f, 0.0f } };

    bool InTutenkashArena(D::Point const& p)
    {
        bool in = false;
        std::size_t const n = std::size(kTutenkashArena);
        for (std::size_t i = 0, j = n - 1; i < n; j = i++)
        {
            D::Point const& a = kTutenkashArena[i];
            D::Point const& b = kTutenkashArena[j];
            if ((a.y > p.y) != (b.y > p.y) && p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x)
                in = !in;
        }
        return in && p.z >= 44.1f && p.z <= 54.3f;
    }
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
    // nearest outside it (the Quilguard 31962, the Reaver 31963, wander 0), 41.7 yd.
    EXPECT_GT(D::IDOL_CLEAR_RADIUS, 22.8f + 1.0f);   // wander 1 at most
    EXPECT_LT(D::IDOL_CLEAR_RADIUS, 41.7f);
    // The two wave doorways count as inside for D1 (HANDOFF s10): the clear reaches
    // both, on its floor band (risk R2: no refused start over a unit it cannot reach).
    for (D::Point const& exit : { D::IDOL_EXIT_NW, D::IDOL_EXIT_SW })
    {
        EXPECT_LT(Dist2(exit, D::CHANNEL_POINT) + 1.0f, D::IDOL_CLEAR_RADIUS);
        EXPECT_LT(std::fabs(exit.z - D::IDOL_CLEAR_Z), D::IDOL_CLEAR_ZBAND);
    }
    // The band (#78 B): the room's whole floor on the mesh, the level above out,
    // the channel point, every stock unit (z 50.8 to 54.4) and both doorways in.
    EXPECT_LE(D::IDOL_CLEAR_Z - D::IDOL_CLEAR_ZBAND, D::IDOL_FLOOR_MIN_Z);
    EXPECT_GE(D::IDOL_CLEAR_Z + D::IDOL_CLEAR_ZBAND, D::IDOL_FLOOR_MAX_Z);
    EXPECT_LT(D::IDOL_CLEAR_Z + D::IDOL_CLEAR_ZBAND + 2.0f, D::IDOL_LEVEL_ABOVE_Z);
    EXPECT_LT(D::IDOL_CLEAR_ZBAND, 6.0f);   // narrower than DC-RFD's +- 6
    for (float z : { D::CHANNEL_POINT.z, 50.8f, 54.4f })
        EXPECT_LE(std::fabs(z - D::IDOL_CLEAR_Z), D::IDOL_CLEAR_ZBAND);
    // The executor certifies the clear from within 12 yd of its centre: the
    // shifted centre z keeps the channel point inside that.
    EXPECT_LT(Dist3(D::CHANNEL_POINT, { D::CHANNEL_POINT.x, D::CHANNEL_POINT.y, D::IDOL_CLEAR_Z }),
              kClearJudgeRadius);
    // The room box's far corner: no unit in the box stands past the circle.
    D::Point const corners[] = { { D::IDOL_ROOM_MIN_X, D::IDOL_ROOM_MIN_Y, 0.0f },
                                 { D::IDOL_ROOM_MIN_X, D::IDOL_ROOM_MAX_Y, 0.0f },
                                 { D::IDOL_ROOM_MAX_X, D::IDOL_ROOM_MIN_Y, 0.0f },
                                 { D::IDOL_ROOM_MAX_X, D::IDOL_ROOM_MAX_Y, 0.0f } };
    float farthest = 0.0f;
    for (D::Point const& c : corners)
        farthest = std::max(farthest, Dist2(c, D::CHANNEL_POINT));
    EXPECT_NEAR(farthest, 39.1f, 0.2f);
    EXPECT_GT(D::IDOL_CLEAR_RADIUS, farthest);   // the whole box is inside the circle
    // Four waves and Plaguemaw run about 160 s: the hold outlasts a slow ritual.
    EXPECT_GE(D::IDOL_RITUAL_TIMEOUT_MS, 300000u);
}

// The gong (s7 #15 A): one ring from the platform. The clear takes every live pack
// in or at Tuten'kash's arena (F-1c): the platform's pack (2.3 to 14.9 yd, z 50.0
// to 51.6) and the north mouth pack (23.9 to 28.9 yd, wander 1, z 47.7 to 47.9),
// and stops short of the hidden Quilguard 42699 (32.3 yd). Tuten'kash is summoned
// at his spot, beyond the gong's ring and the use search.
TEST(DcRazorfenDownsTest, GongGeometry)
{
    EXPECT_GE(D::GONG_SETTLE_RADIUS, D::GONG_ARRIVE_RADIUS + 1.0f);
    EXPECT_GT(D::GONG_CLEAR_RADIUS, 28.9f + 1.0f);
    EXPECT_LT(D::GONG_CLEAR_RADIUS, 32.3f);
    EXPECT_GT(D::GONG_CLEAR_ZBAND, D::GONG.z - 47.7f);
    EXPECT_GT(D::GONG_CLEAR_ZBAND, 51.6f - D::GONG.z);
    // The ring reaches the gong from the settle ring and from anywhere the clear
    // may be certified (the gong search outruns the judging ring).
    EXPECT_GE(D::GONG_USE_SEARCH, D::GONG_SETTLE_RADIUS);
    EXPECT_GT(D::GONG_USE_SEARCH, kClearJudgeRadius);
    EXPECT_NEAR(Dist2(D::GONG, D::WEB_FIGHT_SPOT), 34.8f, 0.2f);
    EXPECT_GT(D::TUTENKASH_SCAN, Dist3(D::GONG, D::WEB_FIGHT_SPOT));
    // The gong stands outside his arena; the arena's packs are inside the clear.
    EXPECT_FALSE(InTutenkashArena(D::GONG));
    D::Point const kept[] = { { 2539.9f, 849.1f, 50.0f },     // Quilguard 42717, the arena's north-east lobe
                              { 2541.6f, 878.3f, 47.9f },     // Quilguard 42674, the north mouth
                              { 2536.9f, 878.4f, 47.7f },     // Reaver 42673
                              { 2541.4f, 883.6f, 47.9f } };   // Necromancer 42675
    for (D::Point const& u : kept)
    {
        EXPECT_LT(Dist2(D::GONG, u) + 1.0f, D::GONG_CLEAR_RADIUS);
        EXPECT_LT(std::fabs(u.z - D::GONG.z), D::GONG_CLEAR_ZBAND);
    }
}

// Tuten'kash's approach (HANDOFF s10 #14 A): his spot is the user's GPS in the room
// west of the gong, inside F-1c's arena; the party stands on it, well inside his
// notice. The Idol's channel point is past the scan, so the approach is never due
// from the ritual.
TEST(DcRazorfenDownsTest, TutenkashApproachIsInsideHisNotice)
{
    EXPECT_LT(D::WEB_APPROACH_RADIUS, kTutenkashNotice);
    EXPECT_NEAR(D::WEB_FIGHT_SPOT.x, 2517.68f, 0.01f);   // RazorfenDownsRework.h kWebFightSpot (F-1c)
    EXPECT_NEAR(D::WEB_FIGHT_SPOT.y, 859.25f, 0.01f);
    EXPECT_NEAR(D::WEB_FIGHT_SPOT.z, 47.68f, 0.01f);
    EXPECT_TRUE(InTutenkashArena(D::WEB_FIGHT_SPOT));
    EXPECT_GT(Dist3(D::CHANNEL_POINT, D::WEB_FIGHT_SPOT), D::TUTENKASH_SCAN);
}

// Mordresh (D3): the anchor is the mound's foot, below his spawn; Malcin stands
// near it, cleared first by the room row.
TEST(DcRazorfenDownsTest, MordreshAnchorIsTheFoot)
{
    EXPECT_LT(D::MORDRESH_FOOT.z, D::MORDRESH_SPAWN.z - 5.0f);
    // F-Q (the user, R-Q m2): about 10 yd farther out than S0's spot (32.4 / 24.9).
    EXPECT_NEAR(Dist2(D::MALCIN_SPOT, D::MORDRESH_SPAWN), 45.3f, 0.3f);
    EXPECT_NEAR(Dist2(D::MALCIN_SPOT, D::MORDRESH_FOOT), 35.5f, 0.3f);
    EXPECT_NEAR(Dist3(D::MALCIN_SPOT, D::MORDRESH_SPAWN), 45.9f, 0.3f);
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
        { D::MORDRESH_ROOM_RADIUS, D::MORDRESH_ROOM_PULLOUT, 45.9f, 45.9f, "Mordresh (Malcin)" },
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
