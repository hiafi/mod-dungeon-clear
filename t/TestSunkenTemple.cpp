/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "gtest/gtest.h"

#include <cmath>
#include <cstdint>
#include <iterator>

#include "Ai/Dungeon/DungeonClear/Data/Events/SunkenTempleData.h"

// Sunken Temple (map 109): the pure half of the clear's data (SunkenTempleData.h), no
// engine types, so it runs on the host as well as in the module suite. The registries
// that read these numbers are pinned in t/TestBossRoster.cpp (the roster),
// t/TestRunWing.cpp (the sections), t/TestRoomAggro.cpp (the rows),
// t/TestEventRegistry.cpp (the two events) and t/TestTestDungeonRegistry.cpp (the
// test rows).
namespace
{
    namespace D = DcSunkenTemple;

    float Dist2(D::Point const& a, D::Point const& b)
    {
        return std::hypot(a.x - b.x, a.y - b.y);
    }

    float Dist3(D::Point const& a, float x, float y, float z)
    {
        return std::sqrt((a.x - x) * (a.x - x) + (a.y - y) * (a.y - y) + (a.z - z) * (a.z - z));
    }
}

// The instance contract (SunkenTempleRework.h): slots 0 to 8 are the DBC bits (485-488,
// 490-493; bit 4 has no row), the Defenders 9-14 and the hard mode kills 15-16 are
// slots no run reads.
TEST(DcSunkenTempleTest, SlotsMirrorTheRework)
{
    EXPECT_EQ(D::SLOT_ATALALARION, 0u);
    EXPECT_EQ(D::SLOT_DREAMSCYTHE, 1u);
    EXPECT_EQ(D::SLOT_WEAVER, 2u);
    EXPECT_EQ(D::SLOT_JAMMALAN, 3u);
    EXPECT_EQ(D::SLOT_UNUSED, 4u);
    EXPECT_EQ(D::SLOT_MORPHAZ, 5u);
    EXPECT_EQ(D::SLOT_HAZZAS, 6u);
    EXPECT_EQ(D::SLOT_AVATAR, 7u);
    EXPECT_EQ(D::SLOT_SHADE, 8u);
    EXPECT_EQ(D::SLOT_DEFENDER_FIRST, 9u);
    EXPECT_EQ(D::SLOT_DEFENDER_LAST, 14u);
    EXPECT_EQ(D::SLOT_DEFENDER_LAST - D::SLOT_DEFENDER_FIRST + 1, std::size(D::NPC_DEFENDERS));
    EXPECT_EQ(D::SLOT_HM_SHADE, 15u);
    EXPECT_EQ(D::SLOT_HM_ATALALARION, 16u);
    EXPECT_EQ(D::STATE_NOT_STARTED, 0u);
    EXPECT_EQ(D::STATE_IN_PROGRESS, 1u);
    EXPECT_EQ(D::STATE_FAIL, 2u);
    EXPECT_EQ(D::STATE_DONE, 3u);
}

// The sections' bits (the harness's kill count): the ring 1, 2, 5, 6; the main level
// 3, 7, 8; the wing 0. Disjoint, and together every bit a run reads (bit 4 has none).
TEST(DcSunkenTempleTest, SectionMasksSplitTheEightBits)
{
    EXPECT_EQ(D::ENCOUNTER_MASK_RING, 0x066u);
    EXPECT_EQ(D::ENCOUNTER_MASK_MAIN, 0x188u);
    EXPECT_EQ(D::ENCOUNTER_MASK_WING, 0x001u);
    EXPECT_EQ(D::ENCOUNTER_MASK_RING & D::ENCOUNTER_MASK_MAIN, 0u);
    EXPECT_EQ(D::ENCOUNTER_MASK_RING & D::ENCOUNTER_MASK_WING, 0u);
    EXPECT_EQ(D::ENCOUNTER_MASK_MAIN & D::ENCOUNTER_MASK_WING, 0u);
    EXPECT_EQ(D::ENCOUNTER_MASK_RING | D::ENCOUNTER_MASK_MAIN | D::ENCOUNTER_MASK_WING, 0x1EFu);
}

// The Finder entries (kSectionLfgNormal / kSectionLfgHeroic) and the run levels: every
// row at its section's top boss level, heroic at the classic cap.
TEST(DcSunkenTempleTest, FinderEntriesAndLevels)
{
    EXPECT_EQ(D::MAP_ID, 109u);
    EXPECT_EQ(D::LFG_RING, 341u);
    EXPECT_EQ(D::LFG_MAIN, 28u);
    EXPECT_EQ(D::LFG_RING_HEROIC, 343u);
    EXPECT_EQ(D::LFG_MAIN_HEROIC, 342u);
    EXPECT_EQ(D::RUN_LEVEL_WHOLE, 50u);
    EXPECT_EQ(D::RUN_LEVEL_RING, 50u);
    EXPECT_EQ(D::RUN_LEVEL_MAIN, 50u);
    EXPECT_EQ(D::RUN_LEVEL_WING, 49u);
    EXPECT_EQ(D::HEROIC_LEVEL, 60u);
}

// The route (s7 #6): the ring (Dreamscythe, the pair, Weaver), the main level
// (Jammal'an, the Avatar, the Shade), then the wing. One key per anchor, strictly
// rising; the Avatar's objective and boss row share his.
TEST(DcSunkenTempleTest, OrderKeysRunTheRingThenTheMainLevelThenTheWing)
{
    std::int32_t const keys[] = { D::ORDER_DREAMSCYTHE, D::ORDER_PAIR, D::ORDER_WEAVER, D::ORDER_JAMMALAN,
                                  D::ORDER_AVATAR, D::ORDER_SHADE, D::ORDER_ATALALARION };
    for (std::size_t i = 0; i < std::size(keys); ++i)
        EXPECT_EQ(keys[i], static_cast<std::int32_t>(i + 1)) << i;
    EXPECT_EQ(D::EVENT_ROOM_AGGRO, 1u);
    EXPECT_EQ(D::EVENT_AVATAR, 2u);
    EXPECT_EQ(D::OBJ_AVATAR, 1u);
}

// The Avatar's event: the stack, the hold and the use search fit inside his room
// round the focus; the clear reaches the Frostwings at 59.2 and 59.3 yd outside the
// south door; the wait outlasts the object's 5 s countdown; the start gate outlasts
// the wait.
TEST(DcSunkenTempleTest, AvatarNumbersFitHisRoom)
{
    D::Point const f = D::AVATAR_FOCUS;
    EXPECT_GT(f.x, D::AVATAR_ARENA_MIN_X);
    EXPECT_LT(f.x, D::AVATAR_ARENA_MAX_X);
    EXPECT_GT(f.y, D::AVATAR_ARENA_MIN_Y);
    EXPECT_LT(f.y, D::AVATAR_ARENA_MAX_Y);
    float const edge = std::fmin(std::fmin(f.x - D::AVATAR_ARENA_MIN_X, D::AVATAR_ARENA_MAX_X - f.x),
                                 std::fmin(f.y - D::AVATAR_ARENA_MIN_Y, D::AVATAR_ARENA_MAX_Y - f.y));
    EXPECT_NEAR(edge, 38.9f, 0.1f);
    EXPECT_LT(D::AVATAR_STACK_RADIUS, edge);
    EXPECT_LT(D::AVATAR_HOLD_RADIUS, edge);
    EXPECT_LT(D::AVATAR_STAND_RADIUS, D::AVATAR_USE_SEARCH);
    EXPECT_LE(D::AVATAR_STAND_RADIUS, D::AVATAR_ARRIVE_RADIUS);
    EXPECT_GT(D::AVATAR_CLEAR_RADIUS, 59.3f);
    EXPECT_GT(D::AVATAR_LAND_WAIT_MS, 5000u);
    EXPECT_GT(D::AVATAR_START_TIMEOUT_MS, D::AVATAR_LAND_WAIT_MS);
    EXPECT_GT(D::AVATAR_FIGHT_TIMEOUT_MS, D::AVATAR_START_TIMEOUT_MS);
}

// Dreamscythe's room center sits on the R1 re-home pack (both units within its 8 yd)
// and the main-level drakes 37 yd below stay out of it; the pull-out sits under the
// pack's distance from him, so it is dragged.
TEST(DcSunkenTempleTest, DreamscytheRoomCenterTakesOnlyTheRunwayPack)
{
    D::Point const c = D::DREAMSCYTHE_ROOM_CENTER;
    EXPECT_LT(Dist3(c, -457.1f, 6.3f, -53.73f), D::DREAMSCYTHE_ROOM_RADIUS);   // Scalebane 33653
    EXPECT_LT(Dist3(c, -457.1f, 1.3f, -53.3f), D::DREAMSCYTHE_ROOM_RADIUS);    // Wyrmkin 33654
    EXPECT_GT(Dist3(c, -529.762f, 10.1713f, -90.8782f), D::DREAMSCYTHE_ROOM_RADIUS);   // 33712 below
    EXPECT_GT(Dist3(c, -524.726f, 16.4706f, -90.8805f), D::DREAMSCYTHE_ROOM_RADIUS);   // 33713 below
    EXPECT_GT(Dist3(c, -498.945f, 37.5312f, -90.9851f), D::DREAMSCYTHE_ROOM_RADIUS);   // 39802 below
    EXPECT_NEAR(Dist2(c, D::DREAMSCYTHE_SPOT), 48.5f, 0.5f);
    EXPECT_LT(D::DREAMSCYTHE_ROOM_PULLOUT, 48.4f);
    EXPECT_LT(D::JAMMALAN_ROOM_PULLOUT, 23.2f);
    EXPECT_GT(D::JAMMALAN_ROOM_RADIUS, 74.0f);
}

// The never-pulled statue guards (D8): six packs, one per statue, by spawn id (the
// entries also stand on the ramp route); every id distinct; only Mijan's has one unit.
TEST(DcSunkenTempleTest, StatueGuardSpawnsAreSixDistinctPacks)
{
    std::uint32_t seen[18] = {};
    std::size_t n = 0;
    for (std::size_t s = 0; s < 6; ++s)
        for (std::size_t u = 0; u < 3; ++u)
        {
            std::uint32_t const g = D::GUARD_SPAWNS[s][u];
            if (!g)
                continue;
            for (std::size_t i = 0; i < n; ++i)
                EXPECT_NE(seen[i], g) << g;
            seen[n++] = g;
        }
    EXPECT_EQ(n, 16u);
    EXPECT_EQ(D::GUARD_SPAWNS[5][1], 0u);
    EXPECT_EQ(D::GUARD_SPAWNS[5][2], 0u);
    EXPECT_EQ(D::GUARD_SPAWNS[1][0], 34473u);  // P088, nearest the wing route
    EXPECT_LT(D::STATUE_LEVEL_Z, D::ZONE_IN.z);
    EXPECT_GT(D::STATUE_LEVEL_Z, D::ALTAR.z);
    EXPECT_GT(D::ALTAR.z, D::ATALALARION_SPAWN.z);
}

// Never arm (rules 127 and 160): the hard mode pieces are a closed set of ids, and the
// only object the clear uses (the Avatar's start) is none of them.
TEST(DcSunkenTempleTest, TheStartObjectIsNoHardModePiece)
{
    std::uint32_t const never[] = { D::GO_ESSENCE_FONT, D::GO_FONT_TWIN, D::GO_ALTAR_OF_HAKKAR, D::GO_IDOL_OF_HAKKAR };
    for (std::uint32_t go : never)
        EXPECT_NE(go, D::GO_AVATAR_FOCUS);
    EXPECT_TRUE(D::GO_AVATAR_FOCUS < D::GO_STATUE_FIRST || D::GO_AVATAR_FOCUS > D::GO_STATUE_LAST);
    EXPECT_TRUE(D::GO_AVATAR_FOCUS < D::GO_ETERNAL_FLAME_FIRST || D::GO_AVATAR_FOCUS > D::GO_ETERNAL_FLAME_LAST);
    EXPECT_EQ(D::GO_STATUE_LAST - D::GO_STATUE_FIRST + 1, 6u);
    EXPECT_EQ(D::GO_ETERNAL_FLAME_LAST - D::GO_ETERNAL_FLAME_FIRST + 1, 4u);
    EXPECT_EQ(D::NPC_PIT_DEFENDER_LAST - D::NPC_PIT_DEFENDER_FIRST + 1, 6u);
}
