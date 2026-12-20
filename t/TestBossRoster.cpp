/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "gtest/gtest.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <optional>
#include <vector>

#include "Ai/Dungeon/DungeonClear/Data/DungeonBossInfo.h"
#include "Ai/Dungeon/DungeonClear/Data/DungeonEventRegistry.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DireMaulData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonEventTables.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/MaraudonData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/RazorfenDownsData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/RazorfenKraulData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/StockadeData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/SunkenTempleData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/WailingCavernsData.h"
#include "Ai/Dungeon/DungeonClear/Overrides/BossRosterRegistry.h"
#include "Ai/Dungeon/DungeonClear/Util/DcBossStandDown.h"
#include "Ai/Dungeon/DungeonClear/Util/DcBossOrdering.h"

namespace
{
    DungeonBossInfo Boss(uint32 entry, uint32 idx, char const* name, uint32 mapId = 0)
    {
        DungeonBossInfo b;
        b.entry = entry;
        b.encounterIndex = idx;
        b.name = name;
        b.mapId = mapId;
        return b;
    }

    DungeonBossInfo const* Find(std::vector<DungeonBossInfo> const& v, uint32 entry)
    {
        for (DungeonBossInfo const& b : v)
            if (b.entry == entry)
                return &b;
        return nullptr;
    }
}

// --- HasPatch -------------------------------------------------------------

TEST(BossRosterRegistryTest, HasPatchOnlyForPatchedMaps)
{
    EXPECT_TRUE(BossRosterRegistry::HasPatch(389));   // Ragefire Chasm — Taragaman last
    EXPECT_TRUE(BossRosterRegistry::HasPatch(189));   // Scarlet Monastery
    EXPECT_TRUE(BossRosterRegistry::HasPatch(109));   // Sunken Temple
    EXPECT_TRUE(BossRosterRegistry::HasPatch(209));   // ZulFarrak
    EXPECT_TRUE(BossRosterRegistry::HasPatch(90));    // Gnomeregan
    EXPECT_TRUE(BossRosterRegistry::HasPatch(230));   // Blackrock Depths
    EXPECT_TRUE(BossRosterRegistry::HasPatch(36));    // Deadmines
    EXPECT_TRUE(BossRosterRegistry::HasPatch(329));   // Stratholme
    EXPECT_TRUE(BossRosterRegistry::HasPatch(289));   // Scholomance
    EXPECT_TRUE(BossRosterRegistry::HasPatch(429));   // Dire Maul East
    EXPECT_TRUE(BossRosterRegistry::HasPatch(70));    // Uldaman — altar objectives
    EXPECT_TRUE(BossRosterRegistry::HasPatch(547));   // Slave Pens — drop objective
    EXPECT_TRUE(BossRosterRegistry::HasPatch(546));   // Underbog — drop objective
    EXPECT_TRUE(BossRosterRegistry::HasPatch(576));   // The Nexus — sphere objectives
    EXPECT_TRUE(BossRosterRegistry::HasPatch(600));   // Drak'Tharon Keep — the cast-spell-credit boss
    EXPECT_TRUE(BossRosterRegistry::HasPatch(595));   // Culling of Stratholme — objectives-only
                                                      // (the derived list is EMPTY: all four
                                                      // encounters are script TempSummons)
    EXPECT_TRUE(BossRosterRegistry::HasPatch(650));   // Trial of the Champion — objectives-only
                                                      // (every boss a summon, every credit a
                                                      // cast-spell, two bosses never die)
    EXPECT_TRUE(BossRosterRegistry::HasPatch(578));   // The Oculus — Eregos 54yd above mesh,
                                                      // Varos/Urom re-anchored, flight objectives
    EXPECT_TRUE(BossRosterRegistry::HasPatch(34));    // The Stockade: kill order, Bruegal, Bazil
    EXPECT_FALSE(BossRosterRegistry::HasPatch(0));
    EXPECT_FALSE(BossRosterRegistry::HasPatch(1));
}

// Uldaman, the rework (HANDOFF section 3.12): Revelosh, the Lost Dwarves (the
// gossip objective on Baelog's key, sorted first), Ironaya, the Sentinel (the
// full route runs Ironaya -> Sentinel -> Ancient Stone Keeper), the Ancient Stone
// Keeper, Galgann, Grimlok, the Keepers' altar, the Archaedas altar, Archaedas.
// What BossSpawnIndex yields on the reworked server: the eight kill-credit
// encounters (1114 adds the Sentinel at bit 3); the Keepers' bit 8 is a spell
// credit, so they are never listed. The kill-bits stay the real ones.
TEST(BossRosterRegistryTest, UldamanClearOrderAndObjectives)
{
    namespace U = DcUldaman;
    std::vector<DungeonBossInfo> base = {
        Boss(U::NPC_REVELOSH, 0, "Revelosh", 70),
        Boss(U::NPC_BAELOG, 1, "Baelog", 70),
        Boss(U::NPC_IRONAYA, 2, "Ironaya", 70),
        Boss(U::NPC_SENTINEL, 3, "Obsidian Sentinel", 70),
        Boss(U::NPC_STONE_KEEPER, 4, "Ancient Stone Keeper", 70),
        Boss(U::NPC_GALGANN, 5, "Galgann Firehammer", 70),
        Boss(U::NPC_GRIMLOK, 6, "Grimlok", 70),
        Boss(U::NPC_ARCHAEDAS, 7, "Archaedas", 70),
    };
    for (DcDiffKey key :
         { DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_HEROIC) })
    {
        std::vector<DungeonBossInfo> out = BossRosterRegistry::Apply(70, key, base);
        ASSERT_EQ(out.size(), 11u);
        std::vector<uint32> got;
        for (DungeonBossInfo const& b : out)
            got.push_back(b.entry);
        std::vector<uint32> const want = {
            U::NPC_REVELOSH, BossRosterRegistry::ObjectiveEntry(U::OBJ_LOST_DWARVES), U::NPC_BAELOG, U::NPC_IRONAYA,
            U::NPC_SENTINEL, U::NPC_STONE_KEEPER, U::NPC_GALGANN, U::NPC_GRIMLOK,
            BossRosterRegistry::ObjectiveEntry(U::OBJ_KEEPERS_ALTAR),
            BossRosterRegistry::ObjectiveEntry(U::OBJ_ARCH_ALTAR), U::NPC_ARCHAEDAS };
        EXPECT_EQ(got, want);
        for (std::size_t i = 0; i + 1 < out.size(); ++i)
            EXPECT_LE(BossOrderKey(out[i]), BossOrderKey(out[i + 1])) << i;
        // The ruled keys 1-10 (HANDOFF section 3.12).
        EXPECT_EQ(BossOrderKey(*Find(out, U::NPC_REVELOSH)), 1u);
        EXPECT_EQ(BossOrderKey(*Find(out, U::NPC_BAELOG)), 2u);
        EXPECT_EQ(BossOrderKey(*Find(out, U::NPC_IRONAYA)), 3u);
        EXPECT_EQ(BossOrderKey(*Find(out, U::NPC_SENTINEL)), 4u);
        EXPECT_EQ(BossOrderKey(*Find(out, U::NPC_STONE_KEEPER)), 5u);
        EXPECT_EQ(BossOrderKey(*Find(out, U::NPC_GALGANN)), 6u);
        EXPECT_EQ(BossOrderKey(*Find(out, U::NPC_GRIMLOK)), 7u);
        EXPECT_EQ(BossOrderKey(*Find(out, BossRosterRegistry::ObjectiveEntry(U::OBJ_KEEPERS_ALTAR))), 8u);
        EXPECT_EQ(BossOrderKey(*Find(out, BossRosterRegistry::ObjectiveEntry(U::OBJ_ARCH_ALTAR))), 9u);
        EXPECT_EQ(BossOrderKey(*Find(out, U::NPC_ARCHAEDAS)), 10u);
        // The kill-bits are the real ones (slot = bit): only the order moved.
        EXPECT_EQ(Find(out, U::NPC_SENTINEL)->encounterIndex, U::SLOT_SENTINEL);
        EXPECT_EQ(Find(out, U::NPC_ARCHAEDAS)->encounterIndex, U::SLOT_ARCHAEDAS);
        EXPECT_EQ(Find(out, U::NPC_BAELOG)->encounterIndex, U::SLOT_LOST_DWARVES);
        EXPECT_EQ(Find(out, U::NPC_BAELOG)->kind, DungeonAnchorKind::Boss);   // both factions fight them
        EXPECT_TRUE(BossRosterRegistry::OptionalEntries(70).empty());         // every anchor is part of the bar
    }
}

// Each objective names the slot that finishes it, read live: a re-entered
// instance never replays a won fight, and the slot reading IN_PROGRESS stands the
// stuck-combat breaker down while the fight runs inside the event.
TEST(BossRosterRegistryTest, UldamanObjectivesFinishOnTheirSlots)
{
    namespace U = DcUldaman;
    std::vector<DungeonBossInfo> base = { Boss(U::NPC_BAELOG, 1, "Baelog", 70) };
    std::vector<DungeonBossInfo> out =
        BossRosterRegistry::Apply(70, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);
    struct Want
    {
        uint32 obj, event, slot;
        float x, y, z;
    };
    Want const wants[] = {
        { U::OBJ_LOST_DWARVES, U::EVENT_LOST_DWARVES, U::SLOT_LOST_DWARVES, U::DWARVES_X, U::DWARVES_Y, U::DWARVES_Z },
        { U::OBJ_KEEPERS_ALTAR, U::EVENT_KEEPERS_ALTAR, U::SLOT_KEEPERS, U::KEEPERS_ALTAR_X, U::KEEPERS_ALTAR_Y,
          U::KEEPERS_ALTAR_Z },
        { U::OBJ_ARCH_ALTAR, U::EVENT_ARCH_ALTAR, U::SLOT_ARCHAEDAS, U::ARCH_ALTAR_X, U::ARCH_ALTAR_Y,
          U::ARCH_ALTAR_Z },
    };
    for (Want const& w : wants)
    {
        DungeonBossInfo const* o = Find(out, BossRosterRegistry::ObjectiveEntry(w.obj));
        ASSERT_NE(o, nullptr) << w.obj;
        EXPECT_EQ(o->kind, DungeonAnchorKind::Objective) << w.obj;
        EXPECT_EQ(o->eventId, w.event) << w.obj;
        EXPECT_EQ(o->doneBossStateIndex, static_cast<int32>(w.slot)) << w.obj;
        EXPECT_EQ(o->doneInstanceDataId, -1) << w.obj;
        EXPECT_FALSE(o->optionalByDesign) << w.obj;
        EXPECT_FALSE(o->skipByDesign) << w.obj;
        EXPECT_NEAR(o->x, w.x, 0.01f) << w.obj;
        EXPECT_NEAR(o->y, w.y, 0.01f) << w.obj;
        EXPECT_NEAR(o->z, w.z, 0.01f) << w.obj;
        EXPECT_EQ(AnchorDoneByInstanceValues(*o, U::STATE_DONE, 0), DcAnchorDoneVia::BossState) << w.obj;
        EXPECT_EQ(AnchorDoneByInstanceValues(*o, U::STATE_IN_PROGRESS, 0), DcAnchorDoneVia::None) << w.obj;
        EXPECT_EQ(AnchorDoneByInstanceValues(*o, U::STATE_NOT_STARTED, 0), DcAnchorDoneVia::None) << w.obj;
        EXPECT_TRUE(DcBossStandDown::ObjectiveEncounterLive(true, o->doneBossStateIndex, U::STATE_IN_PROGRESS))
            << w.obj;
        DungeonEvent const* ev = DungeonEventRegistry::Find(70, w.event);
        ASSERT_NE(ev, nullptr) << w.obj;
        EXPECT_EQ(static_cast<int32>(ev->orderIndex), static_cast<int32>(BossOrderKey(*o))) << w.obj;
    }
}

// Zul'Farrak, the rework: the ruled order is Theka -> Antu'sul -> Zum'rah -> the
// plaza -> the Pyramid -> the Altar -> the crew -> Ukorz, then the pool. The DBC
// bits (Velratha 0, Antu'sul 2, Theka 3, Zum'rah 4, Ukorz 7) do not match the
// path; the reorder stamps the ruled keys on four real bosses (kill-bits
// untouched), Velratha is folded into the pool objective (her pull is its
// event's first step) and the five objectives slot in between.
TEST(BossRosterRegistryTest, ZfFullClearOrder)
{
    namespace Z = DcZulFarrak;
    // Auto-derived list as BossSpawnIndex emits it (DBC encounterIndex order).
    std::vector<DungeonBossInfo> base = {
        Boss(7795, 0, "Hydromancer Velratha", 209),
        Boss(8127, 2, "Antu'sul", 209),
        Boss(7272, 3, "Theka the Martyr", 209),
        Boss(7271, 4, "Witch Doctor Zum'rah", 209),
        Boss(7267, 7, "Chief Ukorz Sandscalp", 209),
    };
    std::vector<DungeonBossInfo> out = BossRosterRegistry::Apply(209, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);
    ASSERT_EQ(out.size(), 9u);
    EXPECT_EQ(Find(out, 7795), nullptr);  // Velratha: the pool objective is her anchor

    auto pos = [&](uint32 entry)
    {
        for (int i = 0; i < (int)out.size(); ++i)
            if (out[i].entry == entry)
                return i;
        return -1;
    };
    auto objPos = [&](uint32 eventId)
    {
        for (int i = 0; i < (int)out.size(); ++i)
            if (out[i].kind == DungeonAnchorKind::Objective && out[i].eventId == eventId)
                return i;
        return -1;
    };
    int const plaza = objPos(Z::EVENT_PLAZA);
    int const pyramid = objPos(Z::EVENT_PYRAMID);
    int const altar = objPos(Z::EVENT_ALTAR);
    int const crew = objPos(Z::EVENT_CREW);
    int const pool = objPos(Z::EVENT_POOL);
    ASSERT_GE(plaza, 0);
    ASSERT_GE(pyramid, 0);
    ASSERT_GE(altar, 0);
    ASSERT_GE(crew, 0);
    ASSERT_GE(pool, 0);

    std::vector<int> const order = { pos(7272), pos(8127), pos(7271), plaza, pyramid, altar,
                                     crew,      pos(7267), pool };
    for (std::size_t i = 0; i + 1 < order.size(); ++i)
        EXPECT_LT(order[i], order[i + 1]) << "step " << i;

    // Reordering must NOT disturb the real DBC kill-bits.
    EXPECT_EQ(Find(out, 7267)->encounterIndex, 7u);  // Ukorz
    EXPECT_EQ(BossOrderKey(*Find(out, 7267)), 8u);
    EXPECT_EQ(BossOrderKey(out[pool]), 9u);
}

// HANDOFF section 3.12, "then the pool not required": a run is complete at Ukorz
// with no `dc skip`. The pool objective is the map's only optional-by-design
// anchor (seeded into the skipped set at `dc on` and at a new instance); every
// other anchor is part of the bar. A map without one seeds nothing.
TEST(BossRosterRegistryTest, ZfPoolIsOptionalByDesign)
{
    namespace Z = DcZulFarrak;
    std::vector<DungeonBossInfo> base = {
        Boss(7795, 0, "Hydromancer Velratha", 209),
        Boss(7267, 7, "Chief Ukorz Sandscalp", 209),
    };
    std::vector<DungeonBossInfo> out =
        BossRosterRegistry::Apply(209, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);
    int optional = 0;
    for (DungeonBossInfo const& b : out)
    {
        bool const isPool = b.kind == DungeonAnchorKind::Objective && b.eventId == Z::EVENT_POOL;
        EXPECT_EQ(b.optionalByDesign, isPool) << b.name;
        EXPECT_FALSE(b.skipByDesign) << b.name;  // runnable: `dc boss pool` or the zf-pool scenario
        optional += b.optionalByDesign ? 1 : 0;
    }
    EXPECT_EQ(optional, 1);
    std::vector<uint32> const seeded = BossRosterRegistry::OptionalEntries(209);
    ASSERT_EQ(seeded.size(), 1u);
    EXPECT_EQ(seeded[0], BossRosterRegistry::ObjectiveEntry(Z::OBJ_POOL));
    EXPECT_TRUE(BossRosterRegistry::OptionalEntries(36).empty());   // Deadmines
    EXPECT_TRUE(BossRosterRegistry::OptionalEntries(389).empty());  // Ragefire Chasm
}

// Each objective names what finishes it in the instance, so a reloaded or
// re-entered instance never replays a won stage: the plaza, the top and the Altar
// on the Pyramid slot (5), the crew on the End Door reading blown (its data id 2,
// value 3, saved; the crew is done by then), the pool on Gahz'rilla's slot (1).
TEST(BossRosterRegistryTest, ZfObjectivesFinishOnTheInstanceState)
{
    namespace Z = DcZulFarrak;
    std::vector<DungeonBossInfo> base = { Boss(7267, 7, "Chief Ukorz Sandscalp", 209) };
    std::vector<DungeonBossInfo> out =
        BossRosterRegistry::Apply(209, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);
    int seen = 0;
    for (DungeonBossInfo const& o : out)
    {
        if (o.kind != DungeonAnchorKind::Objective)
            continue;
        ++seen;
        if (o.eventId == Z::EVENT_PLAZA || o.eventId == Z::EVENT_PYRAMID || o.eventId == Z::EVENT_ALTAR)
        {
            EXPECT_EQ(o.doneBossStateIndex, 5) << o.name;
            EXPECT_EQ(o.doneInstanceDataId, -1) << o.name;
        }
        else if (o.eventId == Z::EVENT_CREW)
        {
            EXPECT_EQ(o.doneBossStateIndex, -1);
            EXPECT_EQ(o.doneInstanceDataId, 2);
            EXPECT_EQ(o.doneInstanceDataValue, 3u);
        }
        else if (o.eventId == Z::EVENT_POOL)
        {
            EXPECT_EQ(o.doneBossStateIndex, 1);
            // Velratha's spawn, where step 0 pulls her, not the gong's bank (the
            // post-gong hold): an anchor 70yd from her deadlocked arrive against
            // Advance (CLEAR-2 DIAG 3.1).
            EXPECT_NEAR(o.x, 1698.2f, 0.01f);
            EXPECT_NEAR(o.y, 1210.7f, 0.01f);
            EXPECT_LT(std::hypot(o.x - 1698.24f, o.y - 1210.74f), o.arriveRadius);
            EXPECT_TRUE(o.optionalByDesign);
        }
        else
        {
            EXPECT_TRUE(false) << "unexpected objective " << o.name;
        }
    }
    EXPECT_EQ(seen, 5);
}
// Gnomeregan, the rework (HANDOFF section 3.12): Techbot, Fallout, Electrocutioner,
// then the Workshop Door from the inside (the full clear's detour objective, on
// the Alert System's key and sorted first), the Alert System, Pummeler,
// Thermaplugg. The DBC bits (Alert 0, Fallout 1, Techbot 2, Electrocutioner 3,
// Pummeler 4, Thermaplugg 5) would start in the hall behind the sealed door; the
// kill-bits stay the real ones. Pummeler's anchor moves out of the glass onto the
// pocket floor, inside the box his pull is accepted from, with his own bit.
TEST(BossRosterRegistryTest, GnomereganClearOrderAndPummelersFloorAnchor)
{
    namespace G = DcGnomeregan;
    std::vector<DungeonBossInfo> base = {
        Boss(G::NPC_ALERT_SYSTEM, 0, "The Mobile Alert System", 90),
        Boss(G::NPC_FALLOUT, 1, "Viscous Fallout", 90),
        Boss(G::NPC_TECHBOT, 2, "Techbot", 90),
        Boss(G::NPC_ELECTRO, 3, "Electrocutioner 6000", 90),
        Boss(G::NPC_PUMMELER, 4, "Crowd Pummeler 9-60", 90),
        Boss(G::NPC_THERMAPLUGG, 5, "Mekgineer Thermaplugg", 90),
    };
    base[4].x = G::PUMMELER_X;
    base[4].y = G::PUMMELER_Y;
    base[4].z = G::PUMMELER_Z;
    std::vector<DungeonBossInfo> out =
        BossRosterRegistry::Apply(90, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);
    ASSERT_EQ(out.size(), 7u);

    std::vector<uint32> got;
    for (DungeonBossInfo const& b : out)
        got.push_back(b.entry);
    std::vector<uint32> const want = { G::NPC_TECHBOT, G::NPC_FALLOUT, G::NPC_ELECTRO,
                                       BossRosterRegistry::ObjectiveEntry(G::OBJ_WORKSHOP_DOOR),
                                       G::NPC_ALERT_SYSTEM, G::NPC_PUMMELER, G::NPC_THERMAPLUGG };
    EXPECT_EQ(got, want);
    for (std::size_t i = 0; i + 1 < out.size(); ++i)
        EXPECT_LE(BossOrderKey(out[i]), BossOrderKey(out[i + 1])) << i;

    // The kill-bits are the real ones (slot = bit).
    EXPECT_EQ(Find(out, G::NPC_ALERT_SYSTEM)->encounterIndex, 0u);
    EXPECT_EQ(Find(out, G::NPC_FALLOUT)->encounterIndex, 1u);
    EXPECT_EQ(Find(out, G::NPC_TECHBOT)->encounterIndex, 2u);
    EXPECT_EQ(Find(out, G::NPC_ELECTRO)->encounterIndex, 3u);
    EXPECT_EQ(Find(out, G::NPC_THERMAPLUGG)->encounterIndex, 5u);

    DungeonBossInfo const* pummeler = Find(out, G::NPC_PUMMELER);
    ASSERT_NE(pummeler, nullptr);
    EXPECT_EQ(pummeler->kind, DungeonAnchorKind::Boss);
    EXPECT_EQ(pummeler->encounterIndex, 4u);
    EXPECT_EQ(pummeler->doneBossStateIndex, -1);
    EXPECT_EQ(BossOrderKey(*pummeler), 5u);
    EXPECT_TRUE(G::InPocketBox(pummeler->x, pummeler->y, pummeler->z));
    EXPECT_FALSE(G::InPocketBox(G::PUMMELER_X, G::PUMMELER_Y, G::PUMMELER_Z));   // his origin is in the glass
    // In his melee reach from the floor: sqrt(h^2 + 4.8^2) < 10 + 1.5 + 4/3 (D5's
    // reach 10); 4.0yd out on the pocket's center line.
    float const h = std::hypot(pummeler->x - G::PUMMELER_X, pummeler->y - G::PUMMELER_Y);
    float const dz = pummeler->z - G::PUMMELER_Z;
    EXPECT_LT(std::sqrt(h * h + dz * dz), 10.0f + 1.5f + 4.0f / 3.0f);
    EXPECT_GT(h, 3.0f);   // in front of the glass face (x -884.4 at y 364), not in it
}

// The door objective finishes on the instance reading the door open (data 10,
// value 2: the full clear's click, a human's, or the Alert System's death), read
// live, so a re-entered instance with the door open goes straight to the hall.
TEST(BossRosterRegistryTest, GnomereganDoorObjectiveFinishesOnTheDoorReadingOpen)
{
    namespace G = DcGnomeregan;
    std::vector<DungeonBossInfo> base = { Boss(G::NPC_ALERT_SYSTEM, 0, "The Mobile Alert System", 90) };
    std::vector<DungeonBossInfo> out =
        BossRosterRegistry::Apply(90, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);
    int seen = 0;
    for (DungeonBossInfo const& o : out)
    {
        if (o.kind != DungeonAnchorKind::Objective)
            continue;
        ++seen;
        EXPECT_EQ(o.entry, BossRosterRegistry::ObjectiveEntry(G::OBJ_WORKSHOP_DOOR));
        EXPECT_EQ(o.eventId, G::EVENT_WORKSHOP_DOOR);
        EXPECT_EQ(BossOrderKey(o), static_cast<uint32>(G::ORDER_ALERT));
        EXPECT_EQ(o.doneBossStateIndex, -1);
        EXPECT_EQ(o.doneInstanceDataId, 10);
        EXPECT_EQ(o.doneInstanceDataValue, 2u);
        EXPECT_FALSE(o.optionalByDesign);
        EXPECT_FALSE(o.skipByDesign);
        EXPECT_EQ(AnchorDoneByInstanceValues(o, 0, G::WORKSHOP_DOOR_OPEN), DcAnchorDoneVia::InstanceData);
        EXPECT_EQ(AnchorDoneByInstanceValues(o, 0, G::WORKSHOP_DOOR_UNLOCKED), DcAnchorDoneVia::None);
        EXPECT_EQ(AnchorDoneByInstanceValues(o, 0, G::WORKSHOP_DOOR_SEALED), DcAnchorDoneVia::None);
        EXPECT_NEAR(o.x, G::DOOR_INSIDE_X, 0.01f);
        EXPECT_NEAR(o.y, G::DOOR_INSIDE_Y, 0.01f);
    }
    EXPECT_EQ(seen, 1);
    EXPECT_TRUE(BossRosterRegistry::OptionalEntries(90).empty());   // every anchor is part of the bar
}

// Hellfire Ramparts (543): the auto-derived list ends at Omor because the final
// boss's credit creature, Vazruden (17537), is a TempSummon with no DB spawn so
// BossSpawnIndex never emits it. The patch adds it explicitly at the lower
// platform with DBC kill-bit 2 (set directly — there is no base entry to inherit
// from), so the run does not stop one boss short.
// The Mechanar Gatewatchers (Gyro-Kill 19218, Iron-Hand 19710) are NOT DBC
// encounters (no instance_encounters KILL_CREATURE row), so BossSpawnIndex never
// derives them and the auto-derived base holds only the three real bosses. The
// patch must ADD them as bosses (Gyro-Kill order 1, Iron-Hand order 3, with
// Capacitus reordered to 2 between them) with instance-boss-state completion
// (doneBossStateIndex 0/1) and a no-DBC-bit encounterIndex, or the picker skips
// straight to Capacitus and the party never opens the Mo'arg doors.
TEST(BossRosterRegistryTest, MechanarAddsGatewatchersAheadOfCapacitus)
{
    // Base as BossSpawnIndex emits it — only the three DBC bosses.
    std::vector<DungeonBossInfo> base = {
        Boss(19219, 0, "Mechano-Lord Capacitus", 554),
        Boss(19221, 1, "Nethermancer Sepethrea", 554),
        Boss(19220, 2, "Pathaleon the Calculator", 554),
    };
    std::vector<DungeonBossInfo> out = BossRosterRegistry::Apply(554, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);

    DungeonBossInfo const* gyro = Find(out, 19218);
    DungeonBossInfo const* iron = Find(out, 19710);
    ASSERT_NE(gyro, nullptr) << "Gyro-Kill must be injected as a boss";
    ASSERT_NE(iron, nullptr) << "Iron-Hand must be injected as a boss";

    EXPECT_EQ(gyro->kind, DungeonAnchorKind::Boss);
    EXPECT_EQ(iron->kind, DungeonAnchorKind::Boss);
    // Completion is the instance boss-state slot, not a DBC bit.
    EXPECT_EQ(gyro->doneBossStateIndex, 0);
    EXPECT_EQ(iron->doneBossStateIndex, 1);
    // encounterIndex parked past bit 31 so the completedMask check never matches
    // a real boss's bit (default 0 would collide with DBC bit 0 = Capacitus).
    EXPECT_GE(gyro->encounterIndex, 32u);
    EXPECT_GE(iron->encounterIndex, 32u);

    // Ordered first: Gyro-Kill(1) -> Capacitus(2) -> Iron-Hand(3) -> ...
    // Capacitus sits between the Gatewatchers so the tank approaches his pit from
    // Gyro-Kill (NW) and the SE Driller pack falls on the walk down to Iron-Hand
    // (which is why the room-aggro pre-clear for 19219 was dropped).
    ASSERT_GE(out.size(), 3u);
    EXPECT_EQ(out[0].entry, 19218u);
    EXPECT_EQ(out[1].entry, 19219u);
    EXPECT_EQ(out[2].entry, 19710u);
}

TEST(BossRosterRegistryTest, HellfireRampartsAddsFinalBoss)
{
    // Auto-derived list as BossSpawnIndex emits it (only the two spawned bosses).
    std::vector<DungeonBossInfo> base = {
        Boss(17306, 0, "Watchkeeper Gargolmar", 543),
        Boss(17308, 1, "Omor the Unscarred", 543),
    };
    std::vector<DungeonBossInfo> out = BossRosterRegistry::Apply(543, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);

    DungeonBossInfo const* vaz = Find(out, 17537);
    ASSERT_NE(vaz, nullptr) << "Vazruden must be injected";
    EXPECT_EQ(vaz->kind, DungeonAnchorKind::Boss);
    EXPECT_EQ(vaz->encounterIndex, 2u);  // DBC bit 2, the final encounter
    EXPECT_EQ(vaz->inheritCompletionFrom, 0u);  // set directly, not inherited
    EXPECT_FLOAT_EQ(vaz->x, -1378.0f);
    EXPECT_FLOAT_EQ(vaz->y, 1718.0f);

    // Sorted last, after Gargolmar (0) and Omor (1).
    ASSERT_EQ(out.size(), 3u);
    EXPECT_EQ(out[0].entry, 17306u);
    EXPECT_EQ(out[1].entry, 17308u);
    EXPECT_EQ(out[2].entry, 17537u);
}

// Stratholme full clear-path order (issue #5). The DBC order is
//   Unforgiven 0, Hearthsinger 1, Timmy 2, Cannon 3, Malor 4, Galford 5,
//   Baroness 7, Nerub'enkan 8, Maleki 9, Barthilas 10, Baron 12
// (Balnazzar bit 6 is NOT auto-derived: its credit creature 10813 has no
// creature.sql spawn, so BossSpawnIndex drops it and the patch fills the gap
// with a Dathrohan objective). Two structural problems: the DBC runs the
// ziggurats before Barthilas though the path runs Barthilas first, and it lists
// The Unforgiven / Hearthsinger Forresten first, forcing a full circle before
// the live side. The patch stamps a contiguous 1..13 order key so the clear runs
//   Timmy(1) -> Malor(2) -> Cannon(3) -> Galford(4) -> Dathrohan/Balnazzar(5) ->
//   Unforgiven(6) -> Hearthsinger(7) -> Barthilas(8) -> Baroness(9) ->
//   Nerub'enkan(10) -> Maleki(11) -> Slaughterhouse(12) -> Baron(13)
// while every boss keeps its real DBC kill-bit (encounterIndex) untouched.
TEST(BossRosterRegistryTest, StratholmeFullClearPathOrder)
{
    std::vector<DungeonBossInfo> base = {
        Boss(10516, 0, "The Unforgiven", 329),
        Boss(10558, 1, "Hearthsinger Forresten", 329),
        Boss(10808, 2, "Timmy the Cruel", 329),
        Boss(10997, 3, "Cannon Master Willey", 329),
        Boss(11032, 4, "Malor the Zealous", 329),
        Boss(10811, 5, "Archivist Galford", 329),
        Boss(10436, 7, "Baroness Anastari", 329),
        Boss(10437, 8, "Nerub'enkan", 329),
        Boss(10438, 9, "Maleki the Pallid", 329),
        Boss(10435, 10, "Magistrate Barthilas", 329),
        Boss(10440, 12, "Baron Rivendare", 329),
    };
    std::vector<DungeonBossInfo> out = BossRosterRegistry::Apply(329, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);

    int timmyIdx = -1, malorIdx = -1, cannonIdx = -1, unforgivenIdx = -1,
        hearthIdx = -1, galfordIdx = -1, dathrohanIdx = -1, barthIdx = -1,
        baronessIdx = -1, malekiIdx = -1, slaughterIdx = -1, baronIdx = -1;
    for (int i = 0; i < (int)out.size(); ++i)
    {
        if (out[i].entry == 10808) timmyIdx = i;
        if (out[i].entry == 11032) malorIdx = i;
        if (out[i].entry == 10997) cannonIdx = i;
        if (out[i].entry == 10516) unforgivenIdx = i;
        if (out[i].entry == 10558) hearthIdx = i;
        if (out[i].entry == 10811) galfordIdx = i;
        if (out[i].kind == DungeonAnchorKind::Objective && out[i].eventId == 5u) dathrohanIdx = i;
        if (out[i].entry == 10435) barthIdx = i;
        if (out[i].entry == 10436) baronessIdx = i;
        if (out[i].entry == 10438) malekiIdx = i;
        if (out[i].kind == DungeonAnchorKind::Objective && out[i].eventId == 4u) slaughterIdx = i;
        if (out[i].entry == 10440) baronIdx = i;
    }
    ASSERT_GE(timmyIdx, 0);
    ASSERT_GE(malorIdx, 0);
    ASSERT_GE(cannonIdx, 0);
    ASSERT_GE(unforgivenIdx, 0);
    ASSERT_GE(hearthIdx, 0);
    ASSERT_GE(galfordIdx, 0);
    ASSERT_GE(dathrohanIdx, 0) << "Dathrohan (Balnazzar) objective missing";
    ASSERT_GE(barthIdx, 0);
    ASSERT_GE(baronessIdx, 0);
    ASSERT_GE(slaughterIdx, 0) << "slaughterhouse objective missing";
    ASSERT_GE(baronIdx, 0);

    // Timmy leads: he comes before The Unforgiven and Hearthsinger (issue #5).
    EXPECT_LT(timmyIdx, unforgivenIdx) << "Timmy must precede The Unforgiven";
    EXPECT_LT(timmyIdx, hearthIdx) << "Timmy must precede Hearthsinger";

    // Malor the Zealous clears before Cannon Master Willey (issue #5 follow-up).
    EXPECT_LT(timmyIdx, malorIdx) << "Timmy still leads the live side";
    EXPECT_LT(malorIdx, cannonIdx) << "Malor must precede the Cannon Master";
    EXPECT_LT(cannonIdx, galfordIdx) << "Cannon Master before Galford";

    // Live side (Timmy -> ... -> Galford -> Dathrohan/Balnazzar) before the two
    // relocated bosses, which in turn precede the dead side.
    EXPECT_LT(galfordIdx, dathrohanIdx) << "Dathrohan follows Galford on the live side";
    EXPECT_LT(dathrohanIdx, unforgivenIdx) << "live side before The Unforgiven";
    EXPECT_LT(unforgivenIdx, hearthIdx) << "Unforgiven before Hearthsinger";
    EXPECT_LT(hearthIdx, barthIdx) << "relocated bosses before the dead side";
    EXPECT_LT(barthIdx, baronessIdx) << "Barthilas must precede the ziggurats";
    EXPECT_LT(malekiIdx, slaughterIdx) << "ziggurats before the slaughterhouse";
    EXPECT_LT(slaughterIdx, baronIdx) << "slaughterhouse before Baron";

    // The contiguous 1..13 order keys.
    EXPECT_EQ(BossOrderKey(out[timmyIdx]), 1u);
    EXPECT_EQ(BossOrderKey(out[malorIdx]), 2u);
    EXPECT_EQ(BossOrderKey(out[cannonIdx]), 3u);
    EXPECT_EQ(BossOrderKey(out[galfordIdx]), 4u);
    EXPECT_EQ(out[dathrohanIdx].kind, DungeonAnchorKind::Objective);
    EXPECT_EQ(BossOrderKey(out[dathrohanIdx]), 5u);
    EXPECT_EQ(BossOrderKey(out[unforgivenIdx]), 6u);
    EXPECT_EQ(BossOrderKey(out[hearthIdx]), 7u);
    EXPECT_EQ(BossOrderKey(out[slaughterIdx]), 12u);
    EXPECT_EQ(BossOrderKey(out[baronIdx]), 13u);

    // Reordering must NOT disturb real kill-bits: completion still keys on the DBC
    // encounterIndex, only the order key moves.
    EXPECT_EQ(out[barthIdx].encounterIndex, 10u);
    EXPECT_EQ(out[barthIdx].orderOverride, 8);
    EXPECT_EQ(BossOrderKey(out[barthIdx]), 8u);
    EXPECT_EQ(out[unforgivenIdx].encounterIndex, 0u) << "Unforgiven keeps kill-bit 0";
    EXPECT_EQ(out[hearthIdx].encounterIndex, 1u) << "Hearthsinger keeps kill-bit 1";
    EXPECT_EQ(out[baronIdx].encounterIndex, 12u) << "Baron keeps kill-bit 12";
}

// Blackrock Depths: the Ring of Law objective (its own DungeonEncounter bit 3,
// credited to the spawn-less Grimstone) is injected between Houndmaster Grebmar
// (bit 2) and Pyromancer Loregrain (bit 4), carrying the arena event.
TEST(BossRosterRegistryTest, RingOfLawObjectiveSortsBetweenGrebmarAndLoregrain)
{
    std::vector<DungeonBossInfo> base = {
        Boss(9319, 2, "Houndmaster Grebmar", 230),
        Boss(9024, 4, "Pyromancer Loregrain", 230),
    };
    std::vector<DungeonBossInfo> out = BossRosterRegistry::Apply(230, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);

    int grebmarIdx = -1, ringIdx = -1, loregrainIdx = -1;
    for (int i = 0; i < (int)out.size(); ++i)
    {
        if (out[i].entry == 9319)
            grebmarIdx = i;
        // Key on the event id, not on "is an objective": map 230 carries a
        // second objective (the Shadowforge Lock, event 2) further down the list.
        if (out[i].kind == DungeonAnchorKind::Objective && out[i].eventId == 1u)
            ringIdx = i;
        if (out[i].entry == 9024)
            loregrainIdx = i;
    }
    ASSERT_GE(ringIdx, 0) << "Ring of Law objective missing";
    ASSERT_GE(grebmarIdx, 0);
    ASSERT_GE(loregrainIdx, 0);
    EXPECT_LT(grebmarIdx, ringIdx) << "Ring of Law must follow Grebmar";
    EXPECT_LT(ringIdx, loregrainIdx) << "Ring of Law must precede Loregrain";
    EXPECT_EQ(out[ringIdx].encounterIndex, 3u);
    EXPECT_EQ(out[ringIdx].eventId, 1u);
}

// Blackrock Depths: the Shadowforge Lock objective SHARES General Angerforge's
// bit (9) — it has no encounter of its own — so the objective-before-boss
// tie-break is what puts the lever after Bael'Gar (bit 8) and before Angerforge.
// Sharing a live boss's bit is only safe because NextDungeonBossValue consults
// the completion mask for Boss anchors alone; assert the ordering here so a
// change to that tie-break can't silently strand the lever behind Angerforge.
TEST(BossRosterRegistryTest, ShadowforgeLockSortsBetweenBaelGarAndAngerforge)
{
    std::vector<DungeonBossInfo> base = {
        Boss(9016, 8, "Bael'Gar", 230),
        Boss(9033, 9, "General Angerforge", 230),
    };
    std::vector<DungeonBossInfo> out = BossRosterRegistry::Apply(230, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);

    int baelIdx = -1, lockIdx = -1, angerIdx = -1;
    for (int i = 0; i < (int)out.size(); ++i)
    {
        if (out[i].entry == 9016)
            baelIdx = i;
        if (out[i].kind == DungeonAnchorKind::Objective && out[i].eventId == 2u)
            lockIdx = i;
        if (out[i].entry == 9033)
            angerIdx = i;
    }
    ASSERT_GE(lockIdx, 0) << "Shadowforge Lock objective missing";
    ASSERT_GE(baelIdx, 0);
    ASSERT_GE(angerIdx, 0);
    EXPECT_LT(baelIdx, lockIdx) << "the lever must be pulled after Bael'Gar";
    EXPECT_LT(lockIdx, angerIdx) << "the lever must be pulled before Angerforge";
    EXPECT_EQ(out[lockIdx].encounterIndex, 9u);
    EXPECT_EQ(out[lockIdx].kind, DungeonAnchorKind::Objective);
    EXPECT_EQ(out[angerIdx].encounterIndex, 9u) << "Angerforge keeps kill-bit 9";
}

// Deadmines: the Defias Cannon objective shares Mr. Smite's bit (3); the
// objective-before-boss tie-break must order it after Gilnid (bit 2) and before
// Mr. Smite, so the tank opens the Iron Clad Door before heading to the ship.
TEST(BossRosterRegistryTest, IronCladDoorSortsBetweenGilnidAndMrSmite)
{
    std::vector<DungeonBossInfo> base = {
        Boss(1763, 2, "Gilnid", 36),
        Boss(646, 3, "Mr. Smite", 36),
    };
    std::vector<DungeonBossInfo> out = BossRosterRegistry::Apply(36, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);

    int gilnidIdx = -1, doorIdx = -1, smiteIdx = -1;
    for (int i = 0; i < (int)out.size(); ++i)
    {
        if (out[i].entry == 1763)
            gilnidIdx = i;
        if (out[i].kind == DungeonAnchorKind::Objective)
            doorIdx = i;
        if (out[i].entry == 646)
            smiteIdx = i;
    }
    ASSERT_GE(doorIdx, 0) << "Iron Clad Door objective missing";
    ASSERT_GE(gilnidIdx, 0);
    ASSERT_GE(smiteIdx, 0);
    EXPECT_LT(gilnidIdx, doorIdx) << "cannon must follow Gilnid";
    EXPECT_LT(doorIdx, smiteIdx) << "cannon must precede Mr. Smite";
    EXPECT_EQ(out[doorIdx].encounterIndex, 3u);
    EXPECT_EQ(out[doorIdx].eventId, 1u);
}

// Deadmines: Sneed (643, bit 1) has no creature row — Sneed's Shredder (642)
// ejects him on death — so BossSpawnIndex never derives him. The patch anchors
// the Shredder with Sneed's bit, between Rhahk'zor (0) and Gilnid (2).
TEST(BossRosterRegistryTest, DeadminesAnchorsSneedOnTheShredder)
{
    std::vector<DungeonBossInfo> base = {
        Boss(644, 0, "Rhahk'zor", 36),
        Boss(1763, 2, "Gilnid", 36),
        Boss(646, 3, "Mr. Smite", 36),
    };
    std::vector<DungeonBossInfo> out = BossRosterRegistry::Apply(36, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);

    int rhahkIdx = -1, shredderIdx = -1, gilnidIdx = -1;
    for (int i = 0; i < (int)out.size(); ++i)
    {
        if (out[i].entry == 644)
            rhahkIdx = i;
        if (out[i].entry == 642)
            shredderIdx = i;
        if (out[i].entry == 1763)
            gilnidIdx = i;
    }
    ASSERT_GE(shredderIdx, 0) << "Sneed's Shredder anchor missing";
    ASSERT_GE(rhahkIdx, 0);
    ASSERT_GE(gilnidIdx, 0);
    EXPECT_EQ(out[shredderIdx].kind, DungeonAnchorKind::Boss);
    EXPECT_EQ(out[shredderIdx].encounterIndex, 1u) << "carries Sneed's DBC bit";
    EXPECT_LT(rhahkIdx, shredderIdx);
    EXPECT_LT(shredderIdx, gilnidIdx);
}

// A roster that already derives the Shredder (a fork whose encounter row credits
// 642 for bit 1) must still list it exactly once.
TEST(BossRosterRegistryTest, DeadminesShredderIsNeverListedTwice)
{
    std::vector<DungeonBossInfo> base = {
        Boss(644, 0, "Rhahk'zor", 36),
        Boss(642, 1, "Sneed's Shredder", 36),
        Boss(1763, 2, "Gilnid", 36),
    };
    std::vector<DungeonBossInfo> out = BossRosterRegistry::Apply(36, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_HEROIC), base);

    int shredders = 0;
    for (DungeonBossInfo const& b : out)
        if (b.entry == 642)
            ++shredders;
    EXPECT_EQ(shredders, 1);
    DungeonBossInfo const* shredder = Find(out, 642);
    ASSERT_NE(shredder, nullptr);
    EXPECT_EQ(shredder->encounterIndex, 1u);
}

// The Slave Pens (547): the post-Mennu drop-down objective shares Rokmar's bit
// (1); the objective-before-boss tie-break must order it after Mennu (bit 0) and
// before Rokmar, so the party is teleported across the navmesh break before
// boss-nav routes to Rokmar. (No boss surgery — all three bosses auto-derive.)
TEST(BossRosterRegistryTest, SlavePensDropSortsBetweenMennuAndRokmar)
{
    std::vector<DungeonBossInfo> base = {
        Boss(17941, 0, "Mennu the Betrayer", 547),
        Boss(17991, 1, "Rokmar the Crackler", 547),
        Boss(17942, 2, "Quagmirran", 547),
    };
    std::vector<DungeonBossInfo> out = BossRosterRegistry::Apply(547, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);

    int mennuIdx = -1, dropIdx = -1, rokmarIdx = -1;
    for (int i = 0; i < (int)out.size(); ++i)
    {
        if (out[i].entry == 17941)
            mennuIdx = i;
        if (out[i].kind == DungeonAnchorKind::Objective)
            dropIdx = i;
        if (out[i].entry == 17991)
            rokmarIdx = i;
    }
    ASSERT_GE(dropIdx, 0) << "drop-down objective missing";
    ASSERT_GE(mennuIdx, 0);
    ASSERT_GE(rokmarIdx, 0);
    EXPECT_LT(mennuIdx, dropIdx) << "drop must follow Mennu";
    EXPECT_LT(dropIdx, rokmarIdx) << "drop must precede Rokmar";
    EXPECT_EQ(out[dropIdx].encounterIndex, 1u);
    EXPECT_EQ(out[dropIdx].eventId, 1u);
    // The three real bosses survive untouched (no remove/re-add).
    EXPECT_NE(Find(out, 17942), nullptr) << "Quagmirran must remain";
}

// The Underbog (546): the post-Ghaz'an two-hop drop objective shares Swamplord's
// bit (2); the objective-before-boss tie-break must order it after Ghaz'an (bit 1)
// and before Swamplord, so the party is teleported down the navmesh break before
// boss-nav routes to Swamplord. (No boss surgery — all four bosses auto-derive.)
TEST(BossRosterRegistryTest, UnderbogDropSortsBetweenGhazanAndSwamplord)
{
    std::vector<DungeonBossInfo> base = {
        Boss(17770, 0, "Hungarfen", 546),
        Boss(18105, 1, "Ghaz'an", 546),
        Boss(17826, 2, "Swamplord Musel'ek", 546),
        Boss(17882, 3, "The Black Stalker", 546),
    };
    std::vector<DungeonBossInfo> out = BossRosterRegistry::Apply(546, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);

    int ghazanIdx = -1, dropIdx = -1, swamplordIdx = -1;
    for (int i = 0; i < (int)out.size(); ++i)
    {
        if (out[i].entry == 18105)
            ghazanIdx = i;
        if (out[i].kind == DungeonAnchorKind::Objective)
            dropIdx = i;
        if (out[i].entry == 17826)
            swamplordIdx = i;
    }
    ASSERT_GE(dropIdx, 0) << "drop-down objective missing";
    ASSERT_GE(ghazanIdx, 0);
    ASSERT_GE(swamplordIdx, 0);
    EXPECT_LT(ghazanIdx, dropIdx) << "drop must follow Ghaz'an";
    EXPECT_LT(dropIdx, swamplordIdx) << "drop must precede Swamplord";
    EXPECT_EQ(out[dropIdx].encounterIndex, 2u);
    EXPECT_EQ(out[dropIdx].eventId, 1u);
    // The four real bosses survive untouched (no remove/re-add).
    EXPECT_NE(Find(out, 17882), nullptr) << "The Black Stalker must remain";
}

// Dire Maul (429), the rework. The derived roster as BossSpawnIndex emits it: the
// real DBC bits (DcDireMaul::BIT_*), all three sections in one list. ONE map-429
// patch serves every section; the wing filter (after Apply) scopes a run.
namespace
{
    std::vector<DungeonBossInfo> DireMaulBase()
    {
        namespace D = DcDireMaul;
        return {
            Boss(D::NPC_ZEVRIM, D::BIT_ZEVRIM, "Zevrim Thornhoof", 429),
            Boss(D::NPC_HYDROSPAWN, D::BIT_HYDROSPAWN, "Hydrospawn", 429),
            Boss(D::NPC_LETHTENDRIS, D::BIT_LETHTENDRIS, "Lethtendris", 429),
            Boss(D::NPC_ALZZIN, D::BIT_ALZZIN, "Alzzin the Wildshaper", 429),
            Boss(D::NPC_ILLYANNA, D::BIT_ILLYANNA, "Illyanna Ravenoak", 429),
            Boss(D::NPC_KALENDRIS, D::BIT_KALENDRIS, "Magister Kalendris", 429),
            Boss(D::NPC_IMMOLTHAR, D::BIT_IMMOLTHAR, "Immol'thar", 429),
            Boss(D::NPC_TENDRIS, D::BIT_TENDRIS, "Tendris Warpwood", 429),
            Boss(D::NPC_PRINCE, D::BIT_PRINCE, "Prince Tortheldrin", 429),
            Boss(D::NPC_MOLDAR, D::BIT_MOLDAR, "Guard Mol'dar", 429),
            Boss(D::NPC_KREEG, D::BIT_KREEG, "Stomper Kreeg", 429),
            Boss(D::NPC_FENGUS, D::BIT_FENGUS, "Guard Fengus", 429),
            Boss(D::NPC_SLIPKIK, D::BIT_SLIPKIK, "Guard Slip'kik", 429),
            Boss(D::NPC_KROMCRUSH, D::BIT_KROMCRUSH, "Captain Kromcrush", 429),
            Boss(D::NPC_CHORUSH, D::BIT_CHORUSH, "Cho'Rush the Observer", 429),
            Boss(D::NPC_GORDOK, D::BIT_GORDOK, "King Gordok", 429),
        };
    }

    // The anchors of `out` that belong to one section, in clear order.
    std::vector<uint32> DireMaulSectionOrder(std::vector<DungeonBossInfo> const& out,
                                             std::vector<uint32> const& section)
    {
        std::vector<uint32> order;
        for (DungeonBossInfo const& b : out)
            if (std::find(section.begin(), section.end(), b.entry) != section.end())
                order.push_back(b.entry);
        return order;
    }
}

// East: Lethtendris, Hydrospawn, Zevrim, Ironbark (OBJ(1), event 1), Alzzin. Zevrim
// sits right before Ironbark (his DONE brings Ironbark the Redeemed). The reorder
// leaves the DBC kill bits untouched.
TEST(BossRosterRegistryTest, DireMaulEastOrderEndsOnIronbarkThenAlzzin)
{
    namespace D = DcDireMaul;
    std::vector<DungeonBossInfo> const out =
        BossRosterRegistry::Apply(429, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), DireMaulBase());

    uint32 const ironbark = BossRosterRegistry::ObjectiveEntry(D::OBJ_IRONBARK);
    std::vector<uint32> const expected = { D::NPC_LETHTENDRIS, D::NPC_HYDROSPAWN, D::NPC_ZEVRIM, ironbark,
                                           D::NPC_ALZZIN };
    EXPECT_EQ(DireMaulSectionOrder(out, expected), expected);

    DungeonBossInfo const* obj = Find(out, ironbark);
    ASSERT_NE(obj, nullptr);
    EXPECT_EQ(obj->kind, DungeonAnchorKind::Objective);
    EXPECT_EQ(obj->eventId, D::EVENT_IRONBARK);
    EXPECT_GE(obj->encounterIndex, 32u) << "a synthetic high, never a real kill bit";
    EXPECT_EQ(BossOrderKey(*obj), static_cast<uint32>(D::ORDER_IRONBARK));

    EXPECT_EQ(Find(out, D::NPC_ZEVRIM)->encounterIndex, D::BIT_ZEVRIM);
    EXPECT_EQ(Find(out, D::NPC_HYDROSPAWN)->encounterIndex, D::BIT_HYDROSPAWN);
    EXPECT_EQ(Find(out, D::NPC_LETHTENDRIS)->encounterIndex, D::BIT_LETHTENDRIS);
    EXPECT_EQ(Find(out, D::NPC_ALZZIN)->encounterIndex, D::BIT_ALZZIN);
}

// West: the Warpwood sweep (OBJ(8)..OBJ(14)), then Tendris, Illyanna, Kalendris,
// the Prince and Immol'thar. The Prince's DONE opens Immol'thar's field (D8), so
// he dies first. The stock pylon objectives (OBJ(2)..OBJ(7)) are gone.
TEST(BossRosterRegistryTest, DireMaulWestSweepThenPrinceBeforeImmolthar)
{
    namespace D = DcDireMaul;
    std::vector<DungeonBossInfo> const out =
        BossRosterRegistry::Apply(429, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), DireMaulBase());

    std::vector<uint32> expected;
    for (uint32 seq : { 8u, 9u, 10u, 11u, 12u, 13u, 14u })
        expected.push_back(BossRosterRegistry::ObjectiveEntry(seq));
    for (uint32 e : { D::NPC_TENDRIS, D::NPC_ILLYANNA, D::NPC_KALENDRIS, D::NPC_PRINCE, D::NPC_IMMOLTHAR })
        expected.push_back(e);
    EXPECT_EQ(DireMaulSectionOrder(out, expected), expected);

    for (uint32 seq = D::RETIRED_OBJ_FIRST; seq <= D::RETIRED_OBJ_LAST; ++seq)
        EXPECT_EQ(Find(out, BossRosterRegistry::ObjectiveEntry(seq)), nullptr)
            << "retired pylon / skirt objective OBJ(" << seq << ") is back";

    // The West DBC bits differ from the slots; the reorder must not touch them.
    EXPECT_EQ(Find(out, D::NPC_TENDRIS)->encounterIndex, D::BIT_TENDRIS);
    EXPECT_EQ(Find(out, D::NPC_ILLYANNA)->encounterIndex, D::BIT_ILLYANNA);
    EXPECT_EQ(Find(out, D::NPC_KALENDRIS)->encounterIndex, D::BIT_KALENDRIS);
    EXPECT_EQ(Find(out, D::NPC_PRINCE)->encounterIndex, D::BIT_PRINCE);
    EXPECT_EQ(Find(out, D::NPC_IMMOLTHAR)->encounterIndex, D::BIT_IMMOLTHAR);

    // REGRESSION GUARD (the stock-era live deadlocks): every sweep objective has a
    // MODERATE arriveRadius against its ClearRadius. Too small (< 25) and the tank
    // never "arrives"; too large (> ClearRadius + 20) and the clear no-ops in 0ms.
    for (uint32 seq = D::OBJ_SWEEP_FIRST; seq <= D::OBJ_SWEEP_LAST; ++seq)
    {
        DungeonBossInfo const* o = Find(out, BossRosterRegistry::ObjectiveEntry(seq));
        ASSERT_NE(o, nullptr);
        EXPECT_GE(o->eventId, D::EVENT_SWEEP_FIRST);
        EXPECT_LE(o->eventId, D::EVENT_SWEEP_LAST);
        DungeonEvent const* e = DungeonEventRegistry::Find(429, o->eventId);
        ASSERT_NE(e, nullptr);
        for (auto const& step : e->steps)
            if (step.kind == EventStepKind::ClearRadius)
            {
                EXPECT_GE(o->arriveRadius, 25.0f) << "OBJ" << seq;
                EXPECT_LE(o->arriveRadius, step.radius + 20.0f) << "OBJ" << seq;
            }
    }
}

// North: the henchmen in walk order, then the King. Each henchman may YIELD (alive,
// friendly, no corpse): the instance sets his slot DONE and credits his encounter,
// so his anchor carries both the DBC bit and the slot, and either ends it. Cho'Rush
// is never an anchor (credited at the King's DONE). The King keeps his bit.
TEST(BossRosterRegistryTest, DireMaulNorthHenchmenEndOnBitOrSlot)
{
    namespace D = DcDireMaul;
    std::vector<DungeonBossInfo> const out =
        BossRosterRegistry::Apply(429, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), DireMaulBase());

    EXPECT_EQ(Find(out, D::NPC_CHORUSH), nullptr) << "Cho'Rush is never killed: no anchor";

    std::vector<uint32> const expected = { D::NPC_MOLDAR, D::NPC_KREEG, D::NPC_FENGUS, D::NPC_SLIPKIK,
                                           D::NPC_KROMCRUSH, D::NPC_GORDOK };
    EXPECT_EQ(DireMaulSectionOrder(out, expected), expected);

    struct Henchman { uint32 entry; uint32 bit; uint32 slot; };
    Henchman const henchmen[] = {
        { D::NPC_MOLDAR, D::BIT_MOLDAR, D::SLOT_MOLDAR },
        { D::NPC_KREEG, D::BIT_KREEG, D::SLOT_KREEG },
        { D::NPC_FENGUS, D::BIT_FENGUS, D::SLOT_FENGUS },
        { D::NPC_SLIPKIK, D::BIT_SLIPKIK, D::SLOT_SLIPKIK },
        { D::NPC_KROMCRUSH, D::BIT_KROMCRUSH, D::SLOT_KROMCRUSH },
    };
    for (Henchman const& h : henchmen)
    {
        DungeonBossInfo const* b = Find(out, h.entry);
        ASSERT_NE(b, nullptr) << h.entry;
        EXPECT_EQ(b->kind, DungeonAnchorKind::Boss);
        EXPECT_EQ(b->encounterIndex, h.bit) << h.entry << ": the mask bit a yield credits";
        EXPECT_EQ(b->doneBossStateIndex, static_cast<int32>(h.slot)) << h.entry << ": the slot a yield sets DONE";
        EXPECT_EQ(b->mapId, 429u);
        EXPECT_NE(b->x, 0.0f);

        // The picker's rule: a henchman whose slot reads DONE is finished, and one
        // still in progress is not (a yield is never waited on as a kill).
        EXPECT_EQ(AnchorDoneByInstanceValues(*b, /*DONE*/ 3, 0), DcAnchorDoneVia::BossState);
        EXPECT_EQ(AnchorDoneByInstanceValues(*b, /*IN_PROGRESS*/ 1, 0), DcAnchorDoneVia::None);
    }

    DungeonBossInfo const* gordok = Find(out, D::NPC_GORDOK);
    ASSERT_NE(gordok, nullptr);
    EXPECT_EQ(gordok->encounterIndex, D::BIT_GORDOK);
    EXPECT_EQ(gordok->doneBossStateIndex, -1) << "the King is a kill";
}

// The heroic difficulty uses the same patch (no difficulty gate): the same order
// and the same completion signals.
TEST(BossRosterRegistryTest, DireMaulHeroicMatchesNormal)
{
    std::vector<DungeonBossInfo> const normal =
        BossRosterRegistry::Apply(429, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), DireMaulBase());
    std::vector<DungeonBossInfo> const heroic =
        BossRosterRegistry::Apply(429, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_HEROIC), DireMaulBase());
    ASSERT_EQ(normal.size(), heroic.size());
    for (std::size_t i = 0; i < normal.size(); ++i)
    {
        EXPECT_EQ(normal[i].entry, heroic[i].entry) << i;
        EXPECT_EQ(normal[i].encounterIndex, heroic[i].encounterIndex) << i;
        EXPECT_EQ(normal[i].doneBossStateIndex, heroic[i].doneBossStateIndex) << i;
    }
}

// --- Apply: Sunken Temple, the rework (SunkenTempleEvents) ----------------

// The derived roster as BossSpawnIndex emits it: the kill-credit encounters with a
// static spawn on their DBC bits (Atal'alarion 0, Dreamscythe 1, Weaver 2, Morphaz
// 5, Hazzas 6, the Shade 8). Jammal'an (bit 3) is in it only before the deploy:
// encounter 488 / 1197 completes on spell 224500 after it. The Avatar (bit 7) is
// summoned, never derived. Both shapes give the same route: the ring (Dreamscythe,
// the pair on Hazzas, Weaver), the main level (Jammal'an, the start object, the
// Avatar, the Shade), then the wing (Atal'alarion).
namespace
{
    std::vector<DungeonBossInfo> SunkRoster(bool jammalanDerived, Difficulty difficulty = DUNGEON_DIFFICULTY_NORMAL)
    {
        std::vector<DungeonBossInfo> base = {
            Boss(8580, 0, "Atal'alarion", 109),
            Boss(5721, 1, "Dreamscythe", 109),
            Boss(5720, 2, "Weaver", 109),
            Boss(5719, 5, "Morphaz", 109),
            Boss(5722, 6, "Hazzas", 109),
            Boss(5709, 8, "Shade of Eranikus", 109),
        };
        if (jammalanDerived)
            base.push_back(Boss(5710, 3, "Jammal'an the Prophet", 109));
        return BossRosterRegistry::Apply(109, DcDiffKey::Dungeon(difficulty), base);
    }
}

TEST(BossRosterRegistryTest, SunkenTempleRosterRunsTheRingThenTheMainLevelThenTheWing)
{
    namespace S = DcSunkenTemple;
    EXPECT_TRUE(BossRosterRegistry::HasPatch(S::MAP_ID));
    uint32 const avatarStart = BossRosterRegistry::ObjectiveEntry(S::OBJ_AVATAR);
    std::vector<uint32> const route = { S::NPC_DREAMSCYTHE, S::NPC_HAZZAS, S::NPC_WEAVER, S::NPC_JAMMALAN,
                                        avatarStart, S::NPC_AVATAR_OF_HAKKAR, S::NPC_SHADE_OF_ERANIKUS,
                                        S::NPC_ATALALARION };
    std::vector<uint32> const keys = { 1, 2, 3, 4, 5, 5, 6, 7 };
    for (bool const derived : { true, false })
        for (Difficulty const difficulty : { DUNGEON_DIFFICULTY_NORMAL, DUNGEON_DIFFICULTY_HEROIC })
        {
            std::vector<DungeonBossInfo> const out = SunkRoster(derived, difficulty);
            std::vector<uint32> got;
            for (DungeonBossInfo const& b : out)
                got.push_back(b.entry);
            EXPECT_EQ(got, route) << "jammalanDerived " << derived << " difficulty " << difficulty;
            for (std::size_t i = 0; i < out.size() && i < keys.size(); ++i)
            {
                EXPECT_EQ(BossOrderKey(out[i]), keys[i]) << out[i].name;
                EXPECT_FALSE(out[i].skipByDesign) << out[i].name;
                EXPECT_FALSE(out[i].optionalByDesign) << out[i].name;
            }
            // Morphaz is never an anchor (passive in phase 2, D3): the pair is Hazzas.
            EXPECT_EQ(Find(out, S::NPC_MORPHAZ), nullptr);
            EXPECT_TRUE(BossRosterRegistry::OptionalEntries(S::MAP_ID).empty());
        }

    // Every boss row finishes on its own DBC bit (slot = bit; heroic 1193-1200 copy
    // the bits). The pair's row is Hazzas's bit 6 (bit 5 lands in the same tick).
    std::vector<DungeonBossInfo> const out = SunkRoster(false);
    std::pair<uint32, uint32> const bits[] = { { S::NPC_DREAMSCYTHE, S::SLOT_DREAMSCYTHE },
                                               { S::NPC_HAZZAS, S::SLOT_HAZZAS },
                                               { S::NPC_WEAVER, S::SLOT_WEAVER },
                                               { S::NPC_JAMMALAN, S::SLOT_JAMMALAN },
                                               { S::NPC_AVATAR_OF_HAKKAR, S::SLOT_AVATAR },
                                               { S::NPC_SHADE_OF_ERANIKUS, S::SLOT_SHADE },
                                               { S::NPC_ATALALARION, S::SLOT_ATALALARION } };
    for (auto const& [entry, bit] : bits)
    {
        DungeonBossInfo const* b = Find(out, entry);
        ASSERT_NE(b, nullptr) << entry;
        EXPECT_EQ(b->kind, DungeonAnchorKind::Boss) << entry;
        EXPECT_EQ(b->encounterIndex, bit) << entry;
        EXPECT_EQ(b->doneBossStateIndex, -1) << entry;
    }

    // The re-anchored rows stand at S0's spots, whatever the spawn rows read.
    struct Spot
    {
        uint32 entry;
        DcSunkenTemple::Point at;
    };
    for (Spot const& sp : { Spot{ S::NPC_DREAMSCYTHE, S::DREAMSCYTHE_SPOT }, Spot{ S::NPC_HAZZAS, S::HAZZAS_SPAWN },
                            Spot{ S::NPC_WEAVER, S::WEAVER_SPOT }, Spot{ S::NPC_JAMMALAN, S::JAMMALAN_SPAWN },
                            Spot{ S::NPC_AVATAR_OF_HAKKAR, S::AVATAR_FOCUS } })
    {
        DungeonBossInfo const* b = Find(out, sp.entry);
        ASSERT_NE(b, nullptr) << sp.entry;
        EXPECT_NEAR(b->x, sp.at.x, 0.01f) << sp.entry;
        EXPECT_NEAR(b->y, sp.at.y, 0.01f) << sp.entry;
        EXPECT_NEAR(b->z, sp.at.z, 0.01f) << sp.entry;
    }
}

// The Avatar's start object: an objective at the focus driving event 2, finished
// on slot 7 reading DONE (read live), sorted before his boss row at the same key.
TEST(BossRosterRegistryTest, SunkenTempleAvatarStartIsAnObjectiveOnSlotSeven)
{
    namespace S = DcSunkenTemple;
    std::vector<DungeonBossInfo> const out = SunkRoster(false);
    DungeonBossInfo const* start = Find(out, BossRosterRegistry::ObjectiveEntry(S::OBJ_AVATAR));
    ASSERT_NE(start, nullptr);
    EXPECT_EQ(start->kind, DungeonAnchorKind::Objective);
    EXPECT_EQ(start->eventId, S::EVENT_AVATAR);
    EXPECT_EQ(start->encounterIndex, S::SLOT_AVATAR);
    EXPECT_EQ(start->doneBossStateIndex, static_cast<int32>(S::SLOT_AVATAR));
    EXPECT_NEAR(start->x, S::AVATAR_FOCUS.x, 0.01f);
    EXPECT_NEAR(start->y, S::AVATAR_FOCUS.y, 0.01f);
    EXPECT_NEAR(start->z, S::AVATAR_FOCUS.z, 0.01f);
    EXPECT_EQ(BossOrderKey(*start), BossOrderKey(*Find(out, S::NPC_AVATAR_OF_HAKKAR)));
    EXPECT_LT(start - out.data(), Find(out, S::NPC_AVATAR_OF_HAKKAR) - out.data());
}

// --- Apply: pass-through for unpatched maps -------------------------------

TEST(BossRosterRegistryTest, UnpatchedMapReturnsBaseUnchanged)
{
    std::vector<DungeonBossInfo> base = {
        Boss(1001, 0, "A"),
        Boss(1002, 1, "B"),
    };
    std::vector<DungeonBossInfo> out =
        BossRosterRegistry::Apply(1, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);
    ASSERT_EQ(out.size(), 2u);
    EXPECT_EQ(out[0].entry, 1001u);
    EXPECT_EQ(out[1].entry, 1002u);
}

// --- Apply: SM Cathedral patch (the rework's Last Stand) -----------------

TEST(BossRosterRegistryTest, SmCathedralAnchorsTheLastStandAndWhitemanesVigil)
{
    // The auto-derived Cathedral list as BossSpawnIndex emits it on a database
    // that still credits encounter 449 to Fairbanks: Fairbanks (idx 5) and
    // Whitemane (idx 6) in her chamber, plus the Armory's Herod to prove the patch
    // only touches the entries it names.
    std::vector<DungeonBossInfo> base = {
        Boss(3975, 4, "Herod", 189),               // Armory — untouched
        Boss(4542, 5, "High Inquisitor Fairbanks", 189),
        Boss(3977, 6, "High Inquisitor Whitemane", 189),
    };

    std::vector<DungeonBossInfo> out = BossRosterRegistry::Apply(189, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);

    // Fairbanks gone, Mograine never injected (D13: never pull him).
    EXPECT_EQ(Find(out, 4542), nullptr);
    EXPECT_EQ(Find(out, 3976), nullptr);

    // Whitemane re-anchored at her vigil on the crossing, on her own bit 6.
    DungeonBossInfo const* whitemane = Find(out, 3977);
    ASSERT_NE(whitemane, nullptr);
    EXPECT_EQ(whitemane->kind, DungeonAnchorKind::Boss);
    EXPECT_EQ(whitemane->encounterIndex, 6u);
    EXPECT_NEAR(whitemane->x, 1146.0f, 0.01f);
    EXPECT_NEAR(whitemane->y, 1398.0f, 0.01f);

    // The Last Stand: an objective carrying event 2, done on slot 5 DONE, ahead of
    // Whitemane in the clear order.
    DungeonBossInfo const* stand = Find(out, BossRosterRegistry::ObjectiveEntry(1));
    ASSERT_NE(stand, nullptr);
    EXPECT_EQ(stand->kind, DungeonAnchorKind::Objective);
    EXPECT_EQ(stand->eventId, 2u);
    EXPECT_EQ(stand->doneBossStateIndex, 5);
    EXPECT_LT(BossOrderKey(*stand), BossOrderKey(*whitemane));
    ASSERT_NE(DungeonEventRegistry::Find(189, stand->eventId), nullptr);

    // Herod survives (reordered behind the Armory's new bosses, same bit).
    DungeonBossInfo const* herod = Find(out, 3975);
    ASSERT_NE(herod, nullptr);
    EXPECT_EQ(herod->encounterIndex, 4u);
}

// --- Apply: Scholomance merges Marduk & Vectus into one boss --------------

TEST(BossRosterRegistryTest, ScholomanceMergesMardukAndVectus)
{
    // The auto-derived list carries Vectus (10432) and Marduk (10433) as two
    // separate encounters. Plus an untouched Scholomance boss to prove the patch
    // only touches the entries it names.
    std::vector<DungeonBossInfo> base = {
        Boss(10506, 0, "Kirtonos the Herald", 289),  // untouched
        Boss(10432, 3, "Vectus", 289),
        Boss(10433, 4, "Marduk Blackpool", 289),
    };

    std::vector<DungeonBossInfo> out = BossRosterRegistry::Apply(289, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);

    // Both originals collapse: Marduk is gone entirely and Vectus's entry is
    // re-added as the single merged anchor.
    EXPECT_EQ(Find(out, 10433), nullptr);

    DungeonBossInfo const* merged = Find(out, 10432);
    ASSERT_NE(merged, nullptr);
    EXPECT_EQ(merged->kind, DungeonAnchorKind::Boss);
    EXPECT_EQ(merged->name, "Marduk & Vectus");
    // Anchored on Vectus's spawn (the boss nearest the close room trash).
    EXPECT_GT(merged->x, 140.0f);
    EXPECT_LT(merged->x, 150.0f);
    // Inherits Vectus's own kill-bit; the authoring field is consumed.
    EXPECT_EQ(merged->encounterIndex, 3u);
    EXPECT_EQ(merged->inheritCompletionFrom, 0u);

    // Exactly one anchor remains for the pair (no duplicate 10432).
    int merged10432 = 0;
    for (DungeonBossInfo const& b : out)
        if (b.entry == 10432)
            ++merged10432;
    EXPECT_EQ(merged10432, 1);

    EXPECT_NE(Find(out, 10506), nullptr);
}

// The REAL derived Scholomance roster (DungeonEncounter.dbc bits for map 289, the
// twelve encounters BossSpawnIndex finds a spawn for): Kirtonos (bit 0, 10506) is
// summoned by the instance script when a player clicks the Brazier of the Herald,
// so he has no `creature` row and is never in the derived list. The patch leaves
// him out by design, merges the linked pair into one anchor on Vectus's bit (4),
// and keeps Gandling (bit 12) last, behind the six instructors (bits 6-11): the
// reworked instance reveals him on the sixth instructor state, so in clear order he
// is never the target while still hidden.
TEST(BossRosterRegistryTest, ScholomanceRealRosterEndsOnGandlingAndSkipsKirtonos)
{
    std::vector<DungeonBossInfo> base = {
        Boss(10503, 1, "Jandice Barov", 289),
        Boss(11622, 2, "Rattlegore", 289),
        Boss(10433, 3, "Marduk Blackpool", 289),
        Boss(10432, 4, "Vectus", 289),
        Boss(10508, 5, "Ras Frostwhisper", 289),
        Boss(10505, 6, "Instructor Malicia", 289),
        Boss(11261, 7, "Doctor Theolen Krastinov", 289),
        Boss(10901, 8, "Lorekeeper Polkelt", 289),
        Boss(10507, 9, "The Ravenian", 289),
        Boss(10504, 10, "Lord Alexei Barov", 289),
        Boss(10502, 11, "Lady Illucia Barov", 289),
        Boss(1853, 12, "Darkmaster Gandling", 289),
    };

    for (Difficulty d : { DUNGEON_DIFFICULTY_NORMAL, DUNGEON_DIFFICULTY_HEROIC })
    {
        std::vector<DungeonBossInfo> out =
            BossRosterRegistry::Apply(289, DcDiffKey::Dungeon(d), base);

        // Twelve derived encounters, the pair merged: eleven anchors.
        EXPECT_EQ(out.size(), 11u);
        EXPECT_EQ(Find(out, 10506), nullptr);   // Kirtonos: not in the run
        EXPECT_EQ(Find(out, 10433), nullptr);   // Marduk: folded into the pair

        DungeonBossInfo const* pair = Find(out, 10432);
        ASSERT_NE(pair, nullptr);
        EXPECT_EQ(pair->encounterIndex, 4u);    // Vectus's real kill-bit

        // Gandling is last, and the six instructors sit directly before him.
        ASSERT_FALSE(out.empty());
        EXPECT_EQ(out.back().entry, 1853u);
        EXPECT_EQ(out[out.size() - 2].entry, 10502u);   // Illucia, the last instructor
        for (DungeonBossInfo const& b : out)
            if (b.entry != 1853u)
                EXPECT_LT(BossOrderKey(b), BossOrderKey(out.back())) << b.entry;
    }
}

TEST(BossRosterRegistryTest, ResultStaysClearOrdered)
{
    std::vector<DungeonBossInfo> base = {
        Boss(3975, 4, "Herod", 189),
        Boss(3977, 6, "High Inquisitor Whitemane", 189),
        Boss(300940, 11, "Forgemaster Gideon Crell", 189),
        Boss(300946, 13, "Brother Aldous Thorne", 189),
    };

    std::vector<DungeonBossInfo> out = BossRosterRegistry::Apply(189, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);

    // The result is sorted by clear ORDER key (orderOverride when set, else
    // encounterIndex), NOT by raw encounterIndex — Crell's and Thorne's keys 1
    // deliberately place them (kill-bits 11 / 13) ahead of Herod and Whitemane.
    ASSERT_FALSE(out.empty());
    for (size_t i = 1; i < out.size(); ++i)
        EXPECT_LE(BossOrderKey(out[i - 1]), BossOrderKey(out[i]))
            << "roster not clear-ordered at index " << i;
}

// inheritCompletionFrom must resolve against the PRE-removal base, so removing
// the source entry and inheriting from it in the same patch both work.
TEST(BossRosterRegistryTest, InheritResolvesBeforeRemoval)
{
    // Azjol-Nerub's Hadronox is removed and re-added on her platform inheriting
    // from her own entry — the inherited index must still be the one 28921
    // carried in `base`.
    std::vector<DungeonBossInfo> base = {
        Boss(28921, 9, "Hadronox", 601),  // non-default idx
    };
    std::vector<DungeonBossInfo> out =
        BossRosterRegistry::Apply(601, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);

    DungeonBossInfo const* hadronox = Find(out, 28921);
    ASSERT_NE(hadronox, nullptr);
    EXPECT_EQ(hadronox->encounterIndex, 9u);
    EXPECT_EQ(hadronox->inheritCompletionFrom, 0u);
    EXPECT_EQ(std::count_if(out.begin(), out.end(), [](DungeonBossInfo const& b) { return b.entry == 28921; }),
              1);
}

// Wailing Caverns, the rework (WailingCavernsEvents). The derived roster as
// BossSpawnIndex emits it: the seven spawned bosses on their DBC bits 0-6. The
// patch reorders them by the route (Kresh between Anacondra and Cobrahn), adds the
// rare (no encounter row: slot 8 or the absent roll ends him), the drop and shaft
// objectives (events 1 and 3), and Mutanus (summoned, bit 7, at his stop beside
// the bed). The stock escort objective (event 2) is gone.
namespace
{
    std::vector<DungeonBossInfo> WcRoster()
    {
        std::vector<DungeonBossInfo> base = {
            Boss(3671, 0, "Lady Anacondra", 43),
            Boss(3669, 1, "Lord Cobrahn", 43),
            Boss(3653, 2, "Kresh", 43),
            Boss(3670, 3, "Lord Pythas", 43),
            Boss(3674, 4, "Skum", 43),
            Boss(3673, 5, "Lord Serpentis", 43),
            Boss(5775, 6, "Verdan the Everliving", 43),
        };
        return BossRosterRegistry::Apply(43, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);
    }
}

TEST(BossRosterRegistryTest, WailingCavernsClearOrderRunsBothSectionsThenTheShaftAndMutanus)
{
    namespace W = DcWailingCaverns;
    std::vector<DungeonBossInfo> const out = WcRoster();
    uint32 const objDrop = BossRosterRegistry::ObjectiveEntry(W::OBJ_DROP);
    uint32 const objShaft = BossRosterRegistry::ObjectiveEntry(W::OBJ_SHAFT);
    std::vector<uint32> const want = { W::NPC_ANACONDRA, W::NPC_KRESH, W::NPC_COBRAHN, W::NPC_FAERIE_DRAGON,
                                       W::NPC_PYTHAS, W::NPC_SKUM, objDrop, W::NPC_SERPENTIS,
                                       W::NPC_VERDAN, objShaft, W::NPC_MUTANUS };
    std::vector<uint32> got;
    for (DungeonBossInfo const& b : out)
        got.push_back(b.entry);
    EXPECT_EQ(got, want);

    // The derived bosses keep their DBC bits (the kill mask still completes them).
    std::pair<uint32, uint32> const bits[] = { { W::NPC_ANACONDRA, 0 }, { W::NPC_COBRAHN, 1 }, { W::NPC_KRESH, 2 },
                                               { W::NPC_PYTHAS, 3 }, { W::NPC_SKUM, 4 }, { W::NPC_SERPENTIS, 5 },
                                               { W::NPC_VERDAN, 6 } };
    for (auto const& [entry, bit] : bits)
    {
        DungeonBossInfo const* b = Find(out, entry);
        ASSERT_NE(b, nullptr) << entry;
        EXPECT_EQ(b->encounterIndex, bit) << entry;
        EXPECT_EQ(b->kind, DungeonAnchorKind::Boss) << entry;
        EXPECT_FALSE(b->skipByDesign) << entry;
    }
    // No retired escort objective, no EscortCreature event behind any objective.
    EXPECT_EQ(Find(out, BossRosterRegistry::ObjectiveEntry(W::OBJ_ESCORT_RETIRED)), nullptr);
    for (DungeonBossInfo const& b : out)
        if (b.kind == DungeonAnchorKind::Objective)
            EXPECT_NE(b.eventId, W::EVENT_ESCORT_RETIRED) << b.name;
}

// Kresh is faction 7 (neutral, s10 #14 B): a plain derived BOSS anchor, never
// skipped. The boss rung finds him by entry wherever his patrol has him and
// EngageDirect force-engages a non-hostile boss: that is the explicit attack.
TEST(BossRosterRegistryTest, WailingCavernsKreshIsARequiredBossFoundByEntry)
{
    namespace W = DcWailingCaverns;
    std::vector<DungeonBossInfo> const out = WcRoster();
    DungeonBossInfo const* kresh = Find(out, W::NPC_KRESH);
    ASSERT_NE(kresh, nullptr);
    EXPECT_EQ(kresh->kind, DungeonAnchorKind::Boss);
    EXPECT_EQ(kresh->encounterIndex, W::SLOT_KRESH);
    EXPECT_EQ(kresh->orderOverride, W::ORDER_KRESH);
    EXPECT_FALSE(kresh->skipByDesign);
    EXPECT_FALSE(kresh->optionalByDesign);
    EXPECT_EQ(kresh->doneBossStateIndex, -1);
}

// The rare: done on his slot 8 DONE or the saved roll reading absent (2), never a
// stall; no DBC bit (parked past 31). Mutanus: bit 7 and slot 7, at his stop.
TEST(BossRosterRegistryTest, WailingCavernsRareAndMutanusFinishOnTheInstance)
{
    namespace W = DcWailingCaverns;
    std::vector<DungeonBossInfo> const out = WcRoster();

    DungeonBossInfo const* rare = Find(out, W::NPC_FAERIE_DRAGON);
    ASSERT_NE(rare, nullptr);
    EXPECT_EQ(rare->kind, DungeonAnchorKind::Boss);
    EXPECT_EQ(rare->doneBossStateIndex, static_cast<int32>(W::SLOT_FAERIE_DRAGON));
    EXPECT_EQ(rare->doneInstanceDataId, static_cast<int32>(W::DATA_RARE_ROLL));
    EXPECT_EQ(rare->doneInstanceDataValue, W::RARE_ABSENT);
    EXPECT_GE(rare->encounterIndex, 32u);
    EXPECT_FALSE(rare->optionalByDesign);
    EXPECT_NEAR(rare->x, W::FAERIE_DRAGON_SPAWN.x, 0.01f);
    EXPECT_NEAR(rare->y, W::FAERIE_DRAGON_SPAWN.y, 0.01f);
    // Slot 8 DONE or the roll absent ends him; up and alive (roll 1) does not.
    EXPECT_EQ(AnchorDoneByInstanceValues(*rare, /*DONE*/ 3, /*present*/ 1), DcAnchorDoneVia::BossState);
    EXPECT_EQ(AnchorDoneByInstanceValues(*rare, /*NOT_STARTED*/ 0, W::RARE_ABSENT), DcAnchorDoneVia::InstanceData);
    EXPECT_EQ(AnchorDoneByInstanceValues(*rare, /*IN_PROGRESS*/ 1, /*present*/ 1), DcAnchorDoneVia::None);
    EXPECT_EQ(AnchorDoneByInstanceValues(*rare, /*NOT_STARTED*/ 0, /*unrolled*/ 0), DcAnchorDoneVia::None);

    DungeonBossInfo const* mutanus = Find(out, W::NPC_MUTANUS);
    ASSERT_NE(mutanus, nullptr);
    EXPECT_EQ(mutanus->kind, DungeonAnchorKind::Boss);
    EXPECT_EQ(mutanus->encounterIndex, W::BIT_MUTANUS);
    EXPECT_EQ(mutanus->doneBossStateIndex, static_cast<int32>(W::SLOT_MUTANUS));
    EXPECT_EQ(mutanus->inheritCompletionFrom, 0u);
    EXPECT_NEAR(mutanus->x, 115.8f, 0.01f);
    EXPECT_NEAR(mutanus->y, 236.5f, 0.01f);
    EXPECT_NEAR(mutanus->z, -96.0f, 0.01f);
    EXPECT_EQ(std::count_if(out.begin(), out.end(), [](DungeonBossInfo const& b) { return b.entry == 3654; }), 1);

    // The two one-way drops: their events, on the lips.
    DungeonBossInfo const* drop = Find(out, BossRosterRegistry::ObjectiveEntry(W::OBJ_DROP));
    DungeonBossInfo const* shaft = Find(out, BossRosterRegistry::ObjectiveEntry(W::OBJ_SHAFT));
    ASSERT_NE(drop, nullptr);
    ASSERT_NE(shaft, nullptr);
    EXPECT_EQ(drop->eventId, W::EVENT_DROP);
    EXPECT_EQ(shaft->eventId, W::EVENT_SHAFT);
    EXPECT_NEAR(drop->x, -290.65567f, 0.01f);
    EXPECT_NEAR(shaft->x, -55.89f, 0.01f);
    EXPECT_FLOAT_EQ(drop->arriveRadius, 6.0f);
    EXPECT_FLOAT_EQ(shaft->arriveRadius, 6.0f);
}

// Sethekk Halls (556): the forced-Anzu objective and its room pre-clear.
//
// REGRESSION GUARD for a live heroic failure: the tank walked to the Anzu summon
// statue, poked the summon into a completely untouched room, and the freshly
// summoned Anzu (SetInCombatWithZone) then chased the party the length of the
// hall and on into Ikiss's chamber, so they fought Anzu, Ikiss and the uncleared
// NE/NW packs together.
//
// The cause was the anchor's arriveRadius, not the sweep volume. DcRel::
// AtObjective (30) outranks DcRel::BlockingTrash (25), so crossing the arrive
// radius hands the tick to the objective action for good. At 55yd that happened
// a whole room-length from the statue: the ordinary corridor trash-clear was
// suppressed for the entire approach, and the ClearRadius gate was then judged
// (and the summon poked) from ~80yd out, where the volume's STRICT per-candidate
// reachability probe cannot confirm a route to anything and the gate answers
// "clear" over a room full of live trash.
//
// Both halves are pinned here:
//   * arriveRadius must stay SMALL — the walk in belongs to the corridor clear
//     and the pull pipeline, and the event may only take over once the tank is
//     actually at the statue. It must still exceed step 0's MoveTo radius so that
//     step completes on arrival and IsPersistentAnchoredEventActive latches the
//     trigger on, which is what frees the sweep to range the full clear radius.
//   * the ClearRadius volume must cover the WHOLE room — see the companion test
//     SethekkAnzuSweepSpansTheWholeAnteChamber, which pins it against the actual
//     map-556 spawn coordinates rather than against a radius number.
TEST(BossRosterRegistryTest, SethekkAnzuObjectiveHandsOverOnlyAtTheStatue)
{
    std::vector<DungeonBossInfo> base = {
        Boss(18472, 0, "Darkweaver Syth", 556),
        Boss(18473, 2, "Talon King Ikiss", 556),
    };
    std::vector<DungeonBossInfo> out =
        BossRosterRegistry::Apply(556, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_HEROIC), base);

    DungeonBossInfo const* anzu = Find(out, BossRosterRegistry::ObjectiveEntry(1));
    ASSERT_NE(anzu, nullptr) << "heroic Sethekk must carry the Anzu objective anchor";
    EXPECT_EQ(anzu->kind, DungeonAnchorKind::Objective);
    EXPECT_EQ(anzu->eventId, 1u);

    DungeonEvent const* ev = DungeonEventRegistry::Find(556, anzu->eventId);
    ASSERT_NE(ev, nullptr);

    float moveRadius = -1.0f;
    float clearRadius = -1.0f;
    for (EventStep const& s : ev->steps)
    {
        if (s.kind == EventStepKind::MoveTo && moveRadius < 0.0f)
            moveRadius = s.radius;
        if (s.kind == EventStepKind::ClearRadius)
            clearRadius = s.radius;
    }
    ASSERT_GT(moveRadius, 0.0f) << "step 0 must park the tank on the anchor";
    ASSERT_GT(clearRadius, 0.0f) << "the event must carry a ClearRadius sweep";

    EXPECT_LE(anzu->arriveRadius, 15.0f)
        << "arriveRadius too large -> the objective seizes the tick a room-length "
           "out, suppressing the corridor trash-clear and letting the pre-clear be "
           "judged (and the summon poked) from outside the room";
    EXPECT_GT(anzu->arriveRadius, moveRadius)
        << "arriveRadius must exceed the MoveTo radius so step 0 completes on "
           "arrival and the persistent at-objective latch engages";

    EXPECT_GT(clearRadius, 0.0f) << "the event must carry a ClearRadius sweep";
}

// Sethekk Halls (556): the Anzu pre-clear must sweep the WHOLE ante-chamber.
//
// REGRESSION GUARD for heroic run tr-20260726-112544-3 (tank Zeeron). By then the
// vantage-point half of the earlier fix was working — the gate certified from
// botDistToCentre=0.0, and everything inside the old 60yd volume really was dead
// — but the summon still fired into a room with five elites standing in it. The
// old geometry note called them "the Ikiss-corridor packs at 73-87yd" and
// excluded them on purpose. They are not in Ikiss's corridor: Ikiss stands at
// (44.7,287), a further 45-60yd on with nothing in between. They are the last
// pack of THIS room, on the same flat floor, in a hall with no doors in it — and
// the pull pipeline never reaches them either, because the tank stops at the
// statue. So nothing cleared them before the poke; the party met them after Anzu
// died (run ...-4 shows the same as a post-Anzu pull of entry 21904, 5 observed).
//
// The fix re-centres the sweep on the ROOM instead of the statue, which sits 53yd
// from the room's south end and 87yd from its north end. This test pins the
// INTENT against the real map-556 spawn coordinates rather than a radius number:
// both ends of the room are inside the volume, and the two things that are NOT
// this room's problem — the Syth-approach pack behind the party and Ikiss ahead
// of it — stay outside.
TEST(BossRosterRegistryTest, SethekkAnzuSweepSpansTheWholeAnteChamber)
{
    DungeonEvent const* ev = DungeonEventRegistry::Find(556, 1);
    ASSERT_NE(ev, nullptr);

    EventStep const* clear = nullptr;
    for (EventStep const& s : ev->steps)
        if (s.kind == EventStepKind::ClearRadius)
            clear = &s;
    ASSERT_NE(clear, nullptr) << "the Anzu event must carry a ClearRadius sweep";

    auto covers = [&](float x, float y)
    {
        float const dx = x - clear->x;
        float const dy = y - clear->y;
        return std::sqrt(dx * dx + dy * dy) <= clear->radius;
    };

    // Both ends of the ante-chamber. South: the doorway trio (Sethekk Ravenguard
    // 18322 guid 138666). North: the landing pack at the mouth of Ikiss's chamber
    // (Sethekk Prophet 18325 guid 138688 is its far member, and the Avian Warhawk
    // 21904 guid 138757 at its near end PATROLS).
    EXPECT_TRUE(covers(-141.7f, 283.0f))
        << "sweep must reach the south-doorway trio (Ravenguards + Cobalt Serpent)";
    EXPECT_TRUE(covers(-1.2f, 289.9f))
        << "sweep must reach the north-landing pack — this is the pack that was "
           "left standing when the summon fired; it is part of the room, not of "
           "the walk on to Ikiss";
    EXPECT_TRUE(covers(-14.9f, 293.1f))
        << "sweep must reach the north landing's patrolling Avian Warhawk";

    // ...and no further. The Time-Lost Scryer (18319 guid 138648) is on the Syth
    // approach BEHIND the party, dead on the way in; Talon King Ikiss is the next
    // encounter and belongs to boss-nav, not to a trash sweep.
    EXPECT_FALSE(covers(-171.1f, 282.3f))
        << "sweep must not reach back down the Syth approach";
    EXPECT_FALSE(covers(44.7f, 287.0f))
        << "sweep must stop well short of Talon King Ikiss";

    // Margin for the two patrollers at the volume's edges: the room's far corners
    // sit ~70yd out, so a radius that only just reaches them would drop a mob that
    // happened to be mid-patrol at judging time.
    EXPECT_GE(clear->radius, 78.0f) << "no patrol margin on the room's far ends";

    // A sweep that must walk the hall and fight what it finds cannot live on the
    // 30s EventStepTimeout default: a timed-out step is Failed, and this event is
    // Optional, so Failed skips the rest of the event — dropping the summon on
    // exactly the runs where the pre-clear was needed.
    EXPECT_GE(clear->timeoutMs, 120000u)
        << "ClearRadius needs an explicit long timeout, or an uncleared room "
           "silently skips the Anzu summon";

    // The sweep leaves the tank at the room's centre; Anzu lands at the statue.
    // A MoveTo must gather the party back before the summon step pokes.
    size_t clearIdx = ev->steps.size();
    size_t settleIdx = ev->steps.size();
    size_t customIdx = ev->steps.size();
    for (size_t i = 0; i < ev->steps.size(); ++i)
    {
        if (ev->steps[i].kind == EventStepKind::ClearRadius)
            clearIdx = i;
        else if (ev->steps[i].kind == EventStepKind::MoveTo && clearIdx < i &&
                 settleIdx == ev->steps.size())
            settleIdx = i;
        else if (ev->steps[i].kind == EventStepKind::Custom &&
                 customIdx == ev->steps.size())
            customIdx = i;
    }
    ASSERT_LT(settleIdx, ev->steps.size())
        << "no MoveTo after the sweep — the party would sit through the ~40s "
           "theatrics spread down the hall wherever the last straggler died";
    EXPECT_LT(settleIdx, customIdx) << "the re-settle must precede the summon poke";
    EXPECT_NEAR(ev->steps[settleIdx].x, -88.0f, 1.0f);
    EXPECT_NEAR(ev->steps[settleIdx].y, 288.0f, 1.0f);
}

// --- Apply: Maraudon, the rework (MaraudonEvents) -------------------------

// The derived roster as BossSpawnIndex emits it: the eight encounter bosses on
// their DBC bits 0-7 (Meshlok has no encounter row). The patch re-adds Rotgrip
// (s7 #12 A: back in the clear, at the shallows S0 moved him to) and Gizlock at
// their S0 spots, adds Meshlok the rare, and orders the whole run on the route's
// key: Rotgrip first of Pristine (s7 #10 A), Meshlok between Vyletongue and
// Celebras, Celebras last of Purple (#11 A).
namespace
{
    std::vector<DungeonBossInfo> MaraRoster(Difficulty difficulty = DUNGEON_DIFFICULTY_NORMAL)
    {
        std::vector<DungeonBossInfo> base = {
            Boss(13282, 0, "Noxxion", 349),
            Boss(12258, 1, "Razorlash", 349),
            Boss(12236, 2, "Lord Vyletongue", 349),
            Boss(12225, 3, "Celebras the Cursed", 349),
            Boss(12203, 4, "Landslide", 349),
            Boss(13601, 5, "Tinkerer Gizlock", 349),
            Boss(13596, 6, "Rotgrip", 349),
            Boss(12201, 7, "Princess Theradras", 349),
        };
        return BossRosterRegistry::Apply(349, DcDiffKey::Dungeon(difficulty), base);
    }
}

TEST(BossRosterRegistryTest, MaraudonRosterRunsTheRouteWithRotgripBackIn)
{
    namespace M = DcMaraudon;
    EXPECT_TRUE(BossRosterRegistry::HasPatch(M::MAP_ID));
    for (Difficulty const difficulty : { DUNGEON_DIFFICULTY_NORMAL, DUNGEON_DIFFICULTY_HEROIC })
    {
        std::vector<DungeonBossInfo> const out = MaraRoster(difficulty);
        ASSERT_EQ(out.size(), 9u) << difficulty;
        uint32 const route[] = { M::NPC_NOXXION, M::NPC_RAZORLASH, M::NPC_VYLETONGUE, M::NPC_MESHLOK,
                                 M::NPC_CELEBRAS, M::NPC_ROTGRIP, M::NPC_LANDSLIDE, M::NPC_GIZLOCK,
                                 M::NPC_THERADRAS };
        for (size_t i = 0; i < std::size(route); ++i)
            EXPECT_EQ(out[i].entry, route[i]) << "position " << i << " difficulty " << difficulty;
        for (size_t i = 0; i < out.size(); ++i)
        {
            EXPECT_EQ(out[i].orderOverride, static_cast<int32>(i + 1)) << out[i].name;
            EXPECT_EQ(out[i].kind, DungeonAnchorKind::Boss) << out[i].name;
            EXPECT_FALSE(out[i].skipByDesign) << out[i].name;
            EXPECT_FALSE(out[i].optionalByDesign) << out[i].name;
        }
    }

    // Every encounter boss keeps its own DBC bit: the completion mask and the
    // section masks read them (heroic 1185-1192 copy the bits).
    std::vector<DungeonBossInfo> const out = MaraRoster();
    std::pair<uint32, uint32> const bits[] = { { M::NPC_NOXXION, M::SLOT_NOXXION },
                                               { M::NPC_RAZORLASH, M::SLOT_RAZORLASH },
                                               { M::NPC_VYLETONGUE, M::SLOT_VYLETONGUE },
                                               { M::NPC_CELEBRAS, M::SLOT_CELEBRAS },
                                               { M::NPC_LANDSLIDE, M::SLOT_LANDSLIDE },
                                               { M::NPC_GIZLOCK, M::SLOT_GIZLOCK },
                                               { M::NPC_ROTGRIP, M::SLOT_ROTGRIP },
                                               { M::NPC_THERADRAS, M::SLOT_THERADRAS } };
    for (auto const& [entry, bit] : bits)
    {
        DungeonBossInfo const* b = Find(out, entry);
        ASSERT_NE(b, nullptr) << entry;
        EXPECT_EQ(b->encounterIndex, bit) << entry;
        EXPECT_EQ(b->doneBossStateIndex, -1) << entry;
    }

    // Rotgrip and Gizlock stand at S0's spots, whatever the spawn rows read.
    DungeonBossInfo const* rotgrip = Find(out, M::NPC_ROTGRIP);
    EXPECT_NEAR(rotgrip->x, M::ROTGRIP_SPOT.x, 0.01f);
    EXPECT_NEAR(rotgrip->y, M::ROTGRIP_SPOT.y, 0.01f);
    EXPECT_NEAR(rotgrip->z, M::ROTGRIP_SPOT.z, 0.01f);
    DungeonBossInfo const* gizlock = Find(out, M::NPC_GIZLOCK);
    EXPECT_NEAR(gizlock->x, M::GIZLOCK_SPOT.x, 0.01f);
    EXPECT_NEAR(gizlock->y, M::GIZLOCK_SPOT.y, 0.01f);
    EXPECT_NEAR(gizlock->z, M::GIZLOCK_SPOT.z, 0.01f);
}

// Meshlok: no slot and no bit (s7 #13 A). Finished by the saved roll reading absent
// (the record's "instanceData": the rare untested) or by his kill flag (data 101,
// "instanceDataAlt"), so an absent rare is never a stall and a despawned corpse
// never makes him a target again; not optional (an optional anchor starts skipped
// and the run would pass him when he is up).
TEST(BossRosterRegistryTest, MaraudonRareFinishesOnTheRollOrTheKillFlag)
{
    namespace M = DcMaraudon;
    std::vector<DungeonBossInfo> const out = MaraRoster();
    DungeonBossInfo const* rare = Find(out, M::NPC_MESHLOK);
    ASSERT_NE(rare, nullptr);
    EXPECT_EQ(rare->kind, DungeonAnchorKind::Boss);
    EXPECT_GE(rare->encounterIndex, 32u);   // never Noxxion's bit 0
    EXPECT_FALSE(rare->optionalByDesign);
    EXPECT_EQ(rare->orderOverride, M::ORDER_MESHLOK);
    EXPECT_EQ(rare->doneBossStateIndex, -1);
    EXPECT_EQ(rare->doneInstanceDataId, static_cast<int32>(M::DATA_MESHLOK_ROLL));
    EXPECT_EQ(rare->doneInstanceDataValue, M::RARE_ABSENT);
    EXPECT_EQ(rare->doneInstanceDataAltId, static_cast<int32>(M::DATA_MESHLOK_KILLED));
    EXPECT_EQ(rare->doneInstanceDataAltValue, 1u);
    EXPECT_NEAR(rare->x, M::MESHLOK_SPOT.x, 0.01f);
    EXPECT_NEAR(rare->y, M::MESHLOK_SPOT.y, 0.01f);
    EXPECT_NEAR(rare->z, M::MESHLOK_SPOT.z, 0.01f);
    // roll, kill flag
    EXPECT_EQ(AnchorDoneByInstanceValues(*rare, 0, M::RARE_ABSENT, 0), DcAnchorDoneVia::InstanceData);
    EXPECT_EQ(AnchorDoneByInstanceValues(*rare, 0, M::RARE_PRESENT, 1), DcAnchorDoneVia::InstanceDataAlt);
    EXPECT_EQ(AnchorDoneByInstanceValues(*rare, 0, M::RARE_PRESENT, 0), DcAnchorDoneVia::None);
    EXPECT_EQ(AnchorDoneByInstanceValues(*rare, 0, /*unrolled*/ 0, 0), DcAnchorDoneVia::None);
    // A boss state of DONE means nothing to him (no slot).
    EXPECT_EQ(AnchorDoneByInstanceValues(*rare, M::STATE_DONE, M::RARE_PRESENT, 0), DcAnchorDoneVia::None);
}

// Utgarde Keep (574): the three forge objectives must sort AHEAD of all three
// bosses, in west->east->north order, and the bosses must keep their real DBC
// kill-bits. The reorder is the whole risk here — encounterIndex is what the
// completion mask is read against, so a patch that moved the bits instead of the
// order keys would silently un-complete the dungeon.
TEST(BossRosterRegistryTest, UtgardeKeepForgesSortAheadOfEveryBoss)
{
    std::vector<DungeonBossInfo> base = {
        Boss(23953, 0, "Prince Keleseth", 574),
        Boss(24201, 1, "Skarvold & Dalronn", 574),
        Boss(23954, 2, "Ingvar the Plunderer", 574),
    };
    std::vector<DungeonBossInfo> out = BossRosterRegistry::Apply(574, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);

    ASSERT_EQ(out.size(), 6u) << "3 bosses + 3 forge objectives";

    // Positions in clear order.
    int forge[3] = { -1, -1, -1 };
    int keleseth = -1, dalronn = -1, ingvar = -1;
    int objectivesSeen = 0;
    for (int i = 0; i < (int)out.size(); ++i)
    {
        if (out[i].kind == DungeonAnchorKind::Objective)
        {
            ASSERT_LT(objectivesSeen, 3);
            forge[objectivesSeen++] = i;
        }
        if (out[i].entry == 23953)
            keleseth = i;
        if (out[i].entry == 24201)
            dalronn = i;
        if (out[i].entry == 23954)
            ingvar = i;
    }
    ASSERT_EQ(objectivesSeen, 3) << "three forge objectives expected";
    ASSERT_GE(keleseth, 0);
    ASSERT_GE(dalronn, 0);
    ASSERT_GE(ingvar, 0);

    // Every forge before every boss, and the bosses in unchanged relative order.
    EXPECT_LT(forge[2], keleseth) << "all three forges are done before Keleseth";
    EXPECT_LT(keleseth, dalronn);
    EXPECT_LT(dalronn, ingvar);

    // The forges themselves are in script order: forge 1 (349.6,-39.3) then
    // forge 2 (385.8,-16.2) then forge 3 (347.6,4.6). Engaging one out of order
    // makes it evade, so this sequence IS the feature.
    EXPECT_EQ(out[forge[0]].eventId, 1u);
    EXPECT_EQ(out[forge[1]].eventId, 2u);
    EXPECT_EQ(out[forge[2]].eventId, 3u);
    EXPECT_NEAR(out[forge[0]].x, 349.6f, 0.5f);
    EXPECT_NEAR(out[forge[1]].x, 385.8f, 0.5f);
    EXPECT_NEAR(out[forge[2]].x, 347.6f, 0.5f);

    // The real kill-bits survive the reorder untouched — the clear orders by
    // orderOverride, completion still keys on encounterIndex.
    EXPECT_EQ(Find(out, 23953)->encounterIndex, 0u);
    EXPECT_EQ(Find(out, 24201)->encounterIndex, 1u);
    EXPECT_EQ(Find(out, 23954)->encounterIndex, 2u);
    EXPECT_EQ(Find(out, 23953)->orderOverride, 4);
    EXPECT_EQ(Find(out, 24201)->orderOverride, 5);
    EXPECT_EQ(Find(out, 23954)->orderOverride, 6);

    // No boss was removed or re-added: they keep the auto-derived spawn coords.
    for (DungeonBossInfo const& b : out)
        if (b.kind == DungeonAnchorKind::Boss)
            EXPECT_EQ(b.inheritCompletionFrom, 0u)
                << "Utgarde Keep needs no boss surgery — the derived list is correct";
}

TEST(BossRosterRegistryTest, NexusSpheresSortBetweenOrmorokAndKeristrasza)
{
    // Derived roster, normal difficulty (DungeonEncounter.dbc bits 0-3).
    std::vector<DungeonBossInfo> base = {
        Boss(26731, 0, "Grand Magus Telestra", 576),
        Boss(26763, 1, "Anomalus", 576),
        Boss(26794, 2, "Ormorok the Tree-Shaper", 576),
        Boss(26723, 3, "Keristrasza", 576),
    };
    std::vector<DungeonBossInfo> out = BossRosterRegistry::Apply(576, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);

    ASSERT_EQ(out.size(), 7u) << "4 bosses + 3 sphere objectives";

    int sphere[3] = { -1, -1, -1 };
    int telestra = -1, anomalus = -1, ormorok = -1, keristrasza = -1;
    int objectivesSeen = 0;
    for (int i = 0; i < (int)out.size(); ++i)
    {
        if (out[i].kind == DungeonAnchorKind::Objective)
        {
            ASSERT_LT(objectivesSeen, 3);
            sphere[objectivesSeen++] = i;
        }
        if (out[i].entry == 26731)
            telestra = i;
        if (out[i].entry == 26763)
            anomalus = i;
        if (out[i].entry == 26794)
            ormorok = i;
        if (out[i].entry == 26723)
            keristrasza = i;
    }
    ASSERT_EQ(objectivesSeen, 3) << "three sphere objectives expected";
    ASSERT_GE(telestra, 0);
    ASSERT_GE(anomalus, 0);
    ASSERT_GE(ormorok, 0);
    ASSERT_GE(keristrasza, 0);

    // A sphere is only clickable once its own boss is dead (instance_nexus clears
    // GO_FLAG_NOT_SELECTABLE in SetBossState), and all three must be clicked
    // before Keristrasza can be attacked at all.
    EXPECT_LT(telestra, anomalus);
    EXPECT_LT(anomalus, ormorok);
    EXPECT_LT(ormorok, sphere[0]) << "every orb boss dies before the first click";
    EXPECT_LT(sphere[2], keristrasza) << "all three clicks land before Keristrasza";

    // Walk order across the hub: Telestra's sphere (south), Ormorok's (north-west),
    // Anomalus' (north-east) — 81yd rather than the 98yd of any other order.
    EXPECT_EQ(out[sphere[0]].eventId, 1u);
    EXPECT_EQ(out[sphere[1]].eventId, 2u);
    EXPECT_EQ(out[sphere[2]].eventId, 3u);
    EXPECT_NEAR(out[sphere[0]].x, 281.9f, 0.5f);
    EXPECT_NEAR(out[sphere[0]].y, -25.5f, 0.5f);
    EXPECT_NEAR(out[sphere[1]].x, 281.8f, 0.5f);
    EXPECT_NEAR(out[sphere[1]].y, 15.2f, 0.5f);
    EXPECT_NEAR(out[sphere[2]].x, 322.2f, 0.5f);
    EXPECT_NEAR(out[sphere[2]].y, 14.7f, 0.5f);

    // The real kill-bits survive the reorder untouched.
    EXPECT_EQ(Find(out, 26731)->encounterIndex, 0u);
    EXPECT_EQ(Find(out, 26763)->encounterIndex, 1u);
    EXPECT_EQ(Find(out, 26794)->encounterIndex, 2u);
    EXPECT_EQ(Find(out, 26723)->encounterIndex, 3u);

    // No boss surgery — the derived list is already in travel order.
    for (DungeonBossInfo const& b : out)
        if (b.kind == DungeonAnchorKind::Boss)
            EXPECT_EQ(b.inheritCompletionFrom, 0u);
}

TEST(BossRosterRegistryTest, NexusHeroicCommanderStaysFirst)
{
    // Heroic shifts every DBC bit up by one to make room for the Frozen Commander
    // at bit 0. The HeroicOnly patch re-adds him on order key 1, which must still
    // sort ahead of the 2..8 scale the rest of the map is reordered onto.
    std::vector<DungeonBossInfo> base = {
        Boss(26796, 0, "Frozen Commander", 576),
        Boss(26731, 1, "Grand Magus Telestra", 576),
        Boss(26763, 2, "Anomalus", 576),
        Boss(26794, 3, "Ormorok the Tree-Shaper", 576),
        Boss(26723, 4, "Keristrasza", 576),
    };
    std::vector<DungeonBossInfo> out = BossRosterRegistry::Apply(576, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_HEROIC), base);

    ASSERT_EQ(out.size(), 8u) << "5 bosses + 3 sphere objectives";
    EXPECT_EQ(out.front().entry, 26796u) << "the Frozen Commander still leads the clear";
    EXPECT_EQ(out.back().entry, 26723u) << "Keristrasza is still last";
    EXPECT_EQ(Find(out, 26796)->orderOverride, 1)
        << "the Commander sits on key 1, between bit 0 and the 2..8 scale";

    // The three spheres are still the last thing before Keristrasza.
    ASSERT_GE(out.size(), 4u);
    for (size_t i = out.size() - 4; i + 1 < out.size(); ++i)
        EXPECT_EQ(out[i].kind, DungeonAnchorKind::Objective)
            << "index " << i << " should be a sphere objective";
}

// The Frozen Commander's DBC kill-bit is UNUSABLE: instance_encounters has
// PRIMARY KEY (`entry`), so encounter 519 can only credit one creature (26796),
// and an Alliance party kills the UpdateEntry'd 26798 — bit 0 never flips. The
// heroic patch must therefore re-add him reading the instance script's own
// DATA_COMMANDER_EVENT slot, with encounterIndex parked out of mask range so the
// dead bit is never consulted on EITHER faction.
TEST(BossRosterRegistryTest, NexusHeroicCommanderCompletesViaBossState)
{
    std::vector<DungeonBossInfo> base = {
        Boss(26796, 0, "Frozen Commander", 576),
        Boss(26731, 1, "Grand Magus Telestra", 576),
        Boss(26763, 2, "Anomalus", 576),
        Boss(26794, 3, "Ormorok the Tree-Shaper", 576),
        Boss(26723, 4, "Keristrasza", 576),
    };
    std::vector<DungeonBossInfo> out = BossRosterRegistry::Apply(576, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_HEROIC), base);

    DungeonBossInfo const* cmd = Find(out, 26796);
    ASSERT_NE(cmd, nullptr);
    EXPECT_EQ(cmd->kind, DungeonAnchorKind::Boss);
    EXPECT_EQ(cmd->doneBossStateIndex, 4) << "DATA_COMMANDER_EVENT from nexus.h";
    EXPECT_GE(cmd->encounterIndex, 32u)
        << "parked out of the completed-encounter mask's range so bit 0 is never read";

    // The re-add restates the spawn coords; losing them would send the tank to
    // (0,0,0). The floor here is the lower ring (-34.9), not the hub's -16.
    EXPECT_NEAR(cmd->x, 424.5f, 0.5f);
    EXPECT_NEAR(cmd->y, 186.0f, 0.5f);
    EXPECT_NEAR(cmd->z, -34.9f, 0.5f);

    // No other Nexus anchor borrows a boss-state slot — Keristrasza in particular
    // owns heroic bit 4, the same NUMBER as DATA_COMMANDER_EVENT in the instance
    // script's unrelated index space.
    for (DungeonBossInfo const& b : out)
        if (b.entry != 26796u)
            EXPECT_EQ(b.doneBossStateIndex, -1) << "entry " << b.entry;
}

// The commander is heroic-only (spawnMask 2, DBC difficulty 1), so BossSpawnIndex
// never puts him in the normal bucket. The HeroicOnly gate must keep the patch off
// a normal run entirely — a stray re-add there would invent an anchor at a spawn
// that does not exist on that difficulty.
TEST(BossRosterRegistryTest, NexusNormalHasNoFrozenCommander)
{
    std::vector<DungeonBossInfo> base = {
        Boss(26731, 0, "Grand Magus Telestra", 576),
        Boss(26763, 1, "Anomalus", 576),
        Boss(26794, 2, "Ormorok the Tree-Shaper", 576),
        Boss(26723, 3, "Keristrasza", 576),
    };
    std::vector<DungeonBossInfo> out = BossRosterRegistry::Apply(576, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);

    ASSERT_EQ(out.size(), 7u) << "4 bosses + 3 sphere objectives";
    EXPECT_EQ(Find(out, 26796), nullptr) << "no Frozen Commander on normal";
    EXPECT_EQ(Find(out, 26798), nullptr) << "nor his Alliance-side entry";
    for (DungeonBossInfo const& b : out)
        EXPECT_EQ(b.doneBossStateIndex, -1) << "entry " << b.entry;
}

// Azjol-Nerub (601): Hadronox is re-anchored from her spawn ledge onto the
// platform her own script climbs to, and the two objectives must bracket her —
// the crusher/web hold BEFORE her, the drop AFTER. She is the only boss on the
// clear that is remove+re-added purely to move where the fight happens, so the
// risk is the usual one: a patch that moved her kill-bit instead of her order
// key would silently un-complete the dungeon.
TEST(BossRosterRegistryTest, AzjolNerubBracketsHadronoxWithTheWebHoldAndTheDrop)
{
    std::vector<DungeonBossInfo> base = {
        Boss(28684, 0, "Krik'thir the Gatewatcher", 601),
        Boss(28921, 1, "Hadronox", 601),
        Boss(29120, 2, "Anub'arak", 601),
    };
    std::vector<DungeonBossInfo> out =
        BossRosterRegistry::Apply(601, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);

    ASSERT_EQ(out.size(), 5u) << "3 bosses + the web hold + the drop";

    int krikthir = -1, hadronox = -1, anubarak = -1, webHold = -1, drop = -1;
    for (int i = 0; i < (int)out.size(); ++i)
    {
        if (out[i].entry == 28684) krikthir = i;
        if (out[i].entry == 28921) hadronox = i;
        if (out[i].entry == 29120) anubarak = i;
        if (out[i].kind == DungeonAnchorKind::Objective && out[i].eventId == 1) webHold = i;
        if (out[i].kind == DungeonAnchorKind::Objective && out[i].eventId == 2) drop = i;
    }
    ASSERT_GE(krikthir, 0);
    ASSERT_GE(hadronox, 0);
    ASSERT_GE(anubarak, 0);
    ASSERT_GE(webHold, 0) << "the 'web the doors' objective (eventId 1) is missing";
    ASSERT_GE(drop, 0) << "the drop objective (eventId 2) is missing";

    // Krik'thir -> web hold -> Hadronox -> drop -> Anub'arak.
    EXPECT_LT(krikthir, webHold);
    EXPECT_LT(webHold, hadronox)
        << "the swarm's off-switch has to be thrown BEFORE she is handed to boss nav";
    EXPECT_LT(hadronox, drop);
    EXPECT_LT(drop, anubarak)
        << "the lower kingdom is across a hard navmesh break — the drop must come first";

    // Hadronox now stands on the platform (her own MOVE3 destination), NOT on her
    // spawn ledge at (522.5, 544.9, 674.7) 60yd below it.
    EXPECT_NEAR(out[hadronox].x, 530.4f, 1.0f);
    EXPECT_NEAR(out[hadronox].y, 560.0f, 1.0f);
    EXPECT_GT(out[hadronox].z, 700.0f)
        << "anchoring her on the z~675 spawn ledge walks the party into the add funnel";

    // The web hold shares the platform with her; the drop sits on the pit floor.
    EXPECT_NEAR(out[webHold].x, 530.4f, 1.0f);
    EXPECT_NEAR(out[webHold].z, 733.8f, 1.0f);
    EXPECT_NEAR(out[drop].x, 522.0f, 1.0f);
    EXPECT_NEAR(out[drop].z, 648.9f, 1.0f);

    // Kill-bits untouched: the clear orders by orderOverride, completion still
    // keys on encounterIndex, and Hadronox keeps HER OWN bit across remove+re-add.
    EXPECT_EQ(Find(out, 28684)->encounterIndex, 0u);
    EXPECT_EQ(Find(out, 28921)->encounterIndex, 1u);
    EXPECT_EQ(Find(out, 29120)->encounterIndex, 2u);
}


// --- Drak'Tharon Keep (map 600) -------------------------------------------

// THE headline fix. instance_encounters rows 375/376 give The Prophet Tharon'ja
// creditType 1 (ENCOUNTER_CREDIT_CAST_SPELL, spell 61863), and
// BossSpawnIndex::Build skips every encounter that is not
// ENCOUNTER_CREDIT_KILL_CREATURE — so he is absent from the derived list, the
// candidate picker empties after King Dred, AllClearedTrigger fires, and every
// run on this map ends 3/4. The base list below is exactly what the derived
// roster produces today.
TEST(BossRosterRegistryTest, DrakTharonAddsTheCastSpellCreditBoss)
{
    std::vector<DungeonBossInfo> base = {
        Boss(26630, 0, "Trollgore", 600),
        Boss(26631, 1, "Novos the Summoner", 600),
        Boss(27483, 2, "King Dred", 600),
        // 26632 The Prophet Tharon'ja is MISSING here on purpose — that is the bug.
    };
    std::vector<DungeonBossInfo> out =
        BossRosterRegistry::Apply(600, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);

    ASSERT_EQ(out.size(), 4u) << "the fourth boss must be added on normal difficulty";

    // Clear order is the travel order, which is also the DBC order — 422 + 206 +
    // 354 + 643 = 1625yd by Dijkstra over the map-600 mmtiles.
    EXPECT_EQ(out[0].entry, 26630u) << "Trollgore";
    EXPECT_EQ(out[1].entry, 26631u) << "Novos the Summoner";
    EXPECT_EQ(out[2].entry, 27483u) << "King Dred";
    EXPECT_EQ(out[3].entry, 26632u) << "The Prophet Tharon'ja";

    DungeonBossInfo const* tharon = Find(out, 26632);
    ASSERT_NE(tharon, nullptr);
    EXPECT_EQ(tharon->kind, DungeonAnchorKind::Boss);

    // Completion rides the DBC mask, exactly like the other three: JustDied casts
    // 61863, ObjectMgr stamps SPELL_ATTR0_CU_ENCOUNTER_REWARD on it, Spell::finish
    // calls Map::UpdateEncounterState and bit 3 is set.
    EXPECT_EQ(tharon->encounterIndex, 3u)
        << "his real DungeonEncounter bit — the same mask the other three use";
    EXPECT_EQ(tharon->doneBossStateIndex, -1)
        << "NOT the instance boss-state path: that index space is SHIFTED on this "
           "map (DATA_NOVOS_CRYSTALS is a door pseudo-encounter at slot 2, so Dred's "
           "DBC bit 2 is his SetBossState slot 3) and mixing sources hides a "
           "divergence";
    EXPECT_EQ(tharon->inheritCompletionFrom, 0u)
        << "nothing to inherit from — he is missing from the base list, which is "
           "the whole reason this patch exists";

    // Hand-authored coordinates: his DB spawn, which is what BossSpawnIndex would
    // have produced had the credit type let it. Column-probed at (-236.8, -675.4):
    // one walkable surface at z 131.72, a 0.23yd delta NavmeshSnap absorbs.
    EXPECT_NEAR(tharon->x, -236.83f, 0.5f);
    EXPECT_NEAR(tharon->y, -675.41f, 0.5f);
    EXPECT_NEAR(tharon->z, 131.95f, 0.5f);

    // The other three are untouched on normal — no reorder is needed, because the
    // DBC order already matches the path.
    EXPECT_EQ(Find(out, 26630)->encounterIndex, 0u);
    EXPECT_EQ(Find(out, 26631)->encounterIndex, 1u);
    EXPECT_EQ(Find(out, 27483)->encounterIndex, 2u);
    for (uint32 entry : { 26630u, 26631u, 27483u })
        EXPECT_EQ(Find(out, entry)->orderOverride, -1)
            << entry << " should not have been reordered on normal difficulty";
}

// Heroic adds one objective and nothing else: the raptor pen, swept before Dred
// so Raptor Call (59416, heroic only) has nothing left to summon.
TEST(BossRosterRegistryTest, DrakTharonHeroicSweepsTheRaptorPenBeforeDred)
{
    std::vector<DungeonBossInfo> base = {
        Boss(26630, 0, "Trollgore", 600),
        Boss(26631, 1, "Novos the Summoner", 600),
        Boss(27483, 2, "King Dred", 600),
    };
    std::vector<DungeonBossInfo> out =
        BossRosterRegistry::Apply(600, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_HEROIC), base);

    ASSERT_EQ(out.size(), 5u) << "4 bosses + the raptor pen objective";

    int trollgore = -1, novos = -1, pen = -1, dred = -1, tharon = -1;
    for (int i = 0; i < (int)out.size(); ++i)
    {
        if (out[i].entry == 26630) trollgore = i;
        if (out[i].entry == 26631) novos = i;
        if (out[i].entry == 27483) dred = i;
        if (out[i].entry == 26632) tharon = i;
        if (out[i].kind == DungeonAnchorKind::Objective && out[i].eventId == 2) pen = i;
    }
    ASSERT_GE(pen, 0) << "the raptor-pen objective (eventId 2) is missing on heroic";

    EXPECT_LT(trollgore, novos);
    EXPECT_LT(novos, pen);
    EXPECT_LT(pen, dred)
        << "the pool has to be emptied BEFORE the pull, or Raptor Call feeds the "
           "fight one extra level-74 elite every ~30s";
    EXPECT_LT(dred, tharon);

    // The anchor sits inside the pen but off Dred's spawn (-544.87, -696.97).
    // Column-probed at (-533, -692): ONE surface, z 30.63, nothing else in the
    // column — the pen is a single floor.
    EXPECT_NEAR(out[pen].x, -533.0f, 1.0f);
    EXPECT_NEAR(out[pen].y, -692.0f, 1.0f);
    EXPECT_NEAR(out[pen].z, 30.63f, 1.0f);

    // Kill-bits survive the reorder untouched — orderOverride moves the clear
    // sequence and nothing else.
    EXPECT_EQ(Find(out, 26630)->encounterIndex, 0u);
    EXPECT_EQ(Find(out, 26631)->encounterIndex, 1u);
    EXPECT_EQ(Find(out, 27483)->encounterIndex, 2u);
    EXPECT_EQ(Find(out, 26632)->encounterIndex, 3u);
}

// The pen sweep is heroic-only, and the normal roster must not carry a stray
// objective anchor for it (boss-nav would walk the party into an empty pen).
TEST(BossRosterRegistryTest, DrakTharonNormalHasNoRaptorPenObjective)
{
    std::vector<DungeonBossInfo> base = {
        Boss(26630, 0, "Trollgore", 600),
        Boss(26631, 1, "Novos the Summoner", 600),
        Boss(27483, 2, "King Dred", 600),
    };
    std::vector<DungeonBossInfo> out =
        BossRosterRegistry::Apply(600, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);

    for (DungeonBossInfo const& b : out)
        EXPECT_NE(b.kind, DungeonAnchorKind::Objective)
            << "map 600 has no normal-difficulty objectives — Raptor Call is "
               "scheduled inside if (IsHeroic())";
}

// --- instance-script completion: doneBossStateIndex / doneInstanceData --------
// The rule both the target picker and the diag snapshot read an anchor's
// instance-side completion through (AnchorDoneByInstanceValues). EncounterState
// DONE is 3.

TEST(BossRosterDoneTest, AnchorWithNeitherSignalIsNeverDoneByInstance)
{
    DungeonBossInfo b;
    EXPECT_EQ(AnchorDoneByInstanceValues(b, 3, 3), DcAnchorDoneVia::None)
        << "an anchor that configures no slot and no data value must fall through to the mask";
}

TEST(BossRosterDoneTest, BossStateSlotReadsDoneOnlyOnDone)
{
    DungeonBossInfo b;
    b.doneBossStateIndex = 4;
    EXPECT_EQ(AnchorDoneByInstanceValues(b, 3, 0), DcAnchorDoneVia::BossState);
    for (uint32 state : { 0u, 1u, 2u, 4u, 5u })
        EXPECT_EQ(AnchorDoneByInstanceValues(b, state, 0), DcAnchorDoneVia::None) << state;
}

// Karazhan's chess: no boss state, no kill bit — GetData(DATA_CHESS_EVENT = 8)
// reads DONE (3) once Medivh's King falls, and SPECIAL (4) during the PvP game
// that follows, which must NOT read as the PvE win.
TEST(BossRosterDoneTest, InstanceDataValueIsExact)
{
    DungeonBossInfo b;
    b.doneInstanceDataId = 8;
    b.doneInstanceDataValue = 3;
    EXPECT_EQ(AnchorDoneByInstanceValues(b, 0, 3), DcAnchorDoneVia::InstanceData);
    for (uint32 v : { 0u, 1u, 2u, 4u })
        EXPECT_EQ(AnchorDoneByInstanceValues(b, 0, v), DcAnchorDoneVia::None) << v;
    // Unconfigured, a data value of 0 must not match the default value 0.
    DungeonBossInfo none;
    none.doneInstanceDataValue = 0;
    EXPECT_EQ(AnchorDoneByInstanceValues(none, 0, 0), DcAnchorDoneVia::None);
}

TEST(BossRosterDoneTest, InstanceDataIsReadLiveNotLatched)
{
    // The rule is a pure function of the values handed in: an unsaved encounter
    // that reads NOT_STARTED again after a reload is simply not done again.
    DungeonBossInfo b;
    b.doneInstanceDataId = 8;
    b.doneInstanceDataValue = 3;
    EXPECT_EQ(AnchorDoneByInstanceValues(b, 0, 3), DcAnchorDoneVia::InstanceData);
    EXPECT_EQ(AnchorDoneByInstanceValues(b, 0, 0), DcAnchorDoneVia::None);
}

TEST(BossRosterDoneTest, EitherConfiguredSignalIsEnough)
{
    DungeonBossInfo b;
    b.doneBossStateIndex = 2;
    b.doneInstanceDataId = 8;
    b.doneInstanceDataValue = 3;
    EXPECT_EQ(AnchorDoneByInstanceValues(b, 3, 0), DcAnchorDoneVia::BossState);
    EXPECT_EQ(AnchorDoneByInstanceValues(b, 1, 3), DcAnchorDoneVia::InstanceData);
    EXPECT_EQ(AnchorDoneByInstanceValues(b, 1, 1), DcAnchorDoneVia::None);
}

TEST(BossRosterDoneTest, RosterPatchCarriesInstanceDataThroughApply)
{
    // Apply must copy the field with the row, not rebuild rows field by field.
    BossRosterPatch patch;
    patch.mapId = 532;
    DungeonBossInfo obj;
    obj.entry = BossRosterRegistry::ObjectiveEntry(3);
    obj.kind = DungeonAnchorKind::Objective;
    obj.mapId = 532;
    obj.doneInstanceDataId = 8;
    obj.doneInstanceDataValue = 3;
    patch.add.push_back(obj);

    std::vector<DungeonBossInfo> const out = BossRosterRegistry::ApplyPatch(patch, {});
    DungeonBossInfo const* o = Find(out, obj.entry);
    ASSERT_NE(o, nullptr);
    EXPECT_EQ(o->doneInstanceDataId, 8);
    EXPECT_EQ(o->doneInstanceDataValue, 3u);
    EXPECT_EQ(o->doneBossStateIndex, -1);
}

// --- Ragefire Chasm (389), the rework ---------------------------------------
namespace
{
    // BossSpawnIndex's derived list: the four kill credits by DBC bit, so
    // Taragaman is second.
    std::vector<DungeonBossInfo> RagefireDerived()
    {
        namespace R = DcRagefireChasm;
        return {
            Boss(R::NPC_OGGLEFLINT, R::BIT_OGGLEFLINT, "Oggleflint", R::MAP_ID),
            Boss(R::NPC_TARAGAMAN, R::BIT_TARAGAMAN, "Taragaman the Hungerer", R::MAP_ID),
            Boss(R::NPC_JERGOSH, R::BIT_JERGOSH, "Jergosh the Invoker", R::MAP_ID),
            Boss(R::NPC_BAZZALAN, R::BIT_BAZZALAN, "Bazzalan", R::MAP_ID),
        };
    }
}

// Taragaman is dormant until the other three are dead, so every run takes him
// last; the DBC bits, which the kill mask reads, stay. Normal and heroic alike
// (the heroic bodies keep the normal entries and bits).
TEST(BossRosterRegistryTest, RagefireTaragamanIsLastOnBothDifficulties)
{
    namespace R = DcRagefireChasm;
    uint32 const ramp = BossRosterRegistry::ObjectiveEntry(R::OBJ_HALL_RAMP);
    uint32 const bank = BossRosterRegistry::ObjectiveEntry(R::OBJ_WEST_BANK);
    for (Difficulty d : { DUNGEON_DIFFICULTY_NORMAL, DUNGEON_DIFFICULTY_HEROIC })
    {
        std::vector<DungeonBossInfo> const out =
            BossRosterRegistry::Apply(R::MAP_ID, DcDiffKey::Dungeon(d), RagefireDerived());
        std::vector<uint32> order;
        for (DungeonBossInfo const& b : out)
            order.push_back(b.entry);
        EXPECT_EQ(order, (std::vector<uint32>{ R::NPC_OGGLEFLINT, R::NPC_JERGOSH, ramp, R::NPC_BAZZALAN, bank,
                                               R::NPC_TARAGAMAN }));
        for (DungeonBossInfo const& b : RagefireDerived())
        {
            DungeonBossInfo const* kept = Find(out, b.entry);
            ASSERT_NE(kept, nullptr) << b.entry;
            EXPECT_EQ(kept->encounterIndex, b.encounterIndex) << b.entry;
            EXPECT_EQ(kept->kind, DungeonAnchorKind::Boss) << b.entry;
        }
    }
}

// The picker's walk through that list: each target is finished before the next,
// the hall ramp comes before Bazzalan and the west bank between him and Taragaman,
// and the list is a prefix rule, not a distance rule (Taragaman is the nearest boss
// to Bazzalan's exit).
TEST(BossRosterRegistryTest, RagefirePickerWalksTheKillOrder)
{
    namespace R = DcRagefireChasm;
    uint32 const ramp = BossRosterRegistry::ObjectiveEntry(R::OBJ_HALL_RAMP);
    uint32 const bank = BossRosterRegistry::ObjectiveEntry(R::OBJ_WEST_BANK);
    std::vector<DungeonBossInfo> cands = BossRosterRegistry::Apply(
        R::MAP_ID, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), RagefireDerived());

    std::vector<uint32> walk;
    uint32 sticky = 0, stickyKey = 0;
    while (!cands.empty())
    {
        std::optional<DungeonBossInfo> const pick = DcBossOrdering::PickTarget(cands, sticky, stickyKey, sticky != 0);
        ASSERT_TRUE(pick.has_value());
        // Commit and hold: the same pick while it stands.
        EXPECT_EQ(DcBossOrdering::PickTarget(cands, pick->entry, BossOrderKey(*pick), true)->entry, pick->entry);
        walk.push_back(pick->entry);
        sticky = pick->entry;
        stickyKey = BossOrderKey(*pick);
        cands.erase(std::find_if(cands.begin(), cands.end(),
                                 [&](DungeonBossInfo const& b) { return b.entry == sticky; }));
    }
    EXPECT_EQ(walk, (std::vector<uint32>{ R::NPC_OGGLEFLINT, R::NPC_JERGOSH, ramp, R::NPC_BAZZALAN, bank,
                                          R::NPC_TARAGAMAN }));
}

// The west bank: a plain travel objective (no event, no hook, no gate creature),
// done on arrival or when Taragaman's own slot reads DONE.
TEST(BossRosterRegistryTest, RagefireWestBankIsAPlainTravelObjective)
{
    namespace R = DcRagefireChasm;
    std::vector<DungeonBossInfo> const out = BossRosterRegistry::Apply(
        R::MAP_ID, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), RagefireDerived());
    DungeonBossInfo const* bank = Find(out, BossRosterRegistry::ObjectiveEntry(R::OBJ_WEST_BANK));
    ASSERT_NE(bank, nullptr);
    EXPECT_EQ(bank->kind, DungeonAnchorKind::Objective);
    EXPECT_EQ(bank->eventId, 0u);
    EXPECT_EQ(bank->onArriveHook, 0u);
    EXPECT_EQ(bank->gateEntry, 0u);
    EXPECT_EQ(bank->doneBossStateIndex, R::SLOT_TARAGAMAN);
    EXPECT_FLOAT_EQ(bank->x, R::WEST_BANK_X);
    EXPECT_FLOAT_EQ(bank->y, R::WEST_BANK_Y);
    // Out of his aggro and of the plateau pre-clear's radius round his spawn.
    EXPECT_GT(std::hypot(bank->x + 244.74f, bank->y - 150.09f), R::PLATEAU_ROOM_RADIUS);
}

// The hall ramp: the same kind, done on arrival or when Bazzalan's slot reads DONE.
TEST(BossRosterRegistryTest, RagefireHallRampIsAPlainTravelObjective)
{
    namespace R = DcRagefireChasm;
    for (Difficulty d : { DUNGEON_DIFFICULTY_NORMAL, DUNGEON_DIFFICULTY_HEROIC })
    {
        std::vector<DungeonBossInfo> const out =
            BossRosterRegistry::Apply(R::MAP_ID, DcDiffKey::Dungeon(d), RagefireDerived());
        DungeonBossInfo const* ramp = Find(out, BossRosterRegistry::ObjectiveEntry(R::OBJ_HALL_RAMP));
        ASSERT_NE(ramp, nullptr);
        EXPECT_EQ(ramp->kind, DungeonAnchorKind::Objective);
        EXPECT_EQ(ramp->eventId, 0u);
        EXPECT_EQ(ramp->onArriveHook, 0u);
        EXPECT_EQ(ramp->gateEntry, 0u);
        EXPECT_EQ(ramp->doneBossStateIndex, R::SLOT_BAZZALAN);
        EXPECT_FLOAT_EQ(ramp->x, R::HALL_RAMP_X);
        EXPECT_FLOAT_EQ(ramp->y, R::HALL_RAMP_Y);
        EXPECT_FLOAT_EQ(ramp->arriveRadius, R::HALL_RAMP_ARRIVE_RADIUS);
    }
}

// Bazzalan's heroic chain (2s bar + 7.5s) and Taragaman's casts leave them passive with
// no victim while the fight goes on, and a boss with no victim does not hold the
// stuck-combat breaker. Their objectives' slots do, exactly while one reads IN_PROGRESS.
TEST(BossRosterRegistryTest, RagefireVictimlessHoldsAreNotTheFightsEnd)
{
    namespace R = DcRagefireChasm;
    EXPECT_FALSE(DcBossStandDown::HoldsFiveManBossFight(true, true, true, false, /*victimIsOtherMember*/ false));

    std::vector<DungeonBossInfo> const out = BossRosterRegistry::Apply(
        R::MAP_ID, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_HEROIC), RagefireDerived());
    auto const live = [&out](int32 slotInProgress)
    {
        return std::any_of(out.begin(), out.end(), [slotInProgress](DungeonBossInfo const& b)
        {
            uint32 const state = b.doneBossStateIndex == slotInProgress ? DcBossStandDown::kEncounterInProgress : 0u;
            return DcBossStandDown::ObjectiveEncounterLive(b.kind == DungeonAnchorKind::Objective,
                                                           b.doneBossStateIndex, state);
        });
    };
    EXPECT_TRUE(live(R::SLOT_BAZZALAN));
    EXPECT_TRUE(live(R::SLOT_TARAGAMAN));
    EXPECT_FALSE(live(/*nothing in progress*/ 99));
}

// --- The Stockade (34), the rework -------------------------------------------
namespace
{
    // BossSpawnIndex's derived list once the build's revs are live: the four kill
    // credits with a DB spawn, by DBC bit. Bazil (bit 3) has no spawn (the instance
    // summons him) and Bruegal no encounter row, so neither is derived.
    std::vector<DungeonBossInfo> StockadeDerived()
    {
        namespace S = DcStockade;
        return {
            Boss(S::NPC_TARGORR, S::SLOT_TARGORR, "Targorr the Dread", S::MAP_ID),
            Boss(S::NPC_KAM, S::SLOT_KAM, "Kam Deepfury", S::MAP_ID),
            Boss(S::NPC_HAMHOCK, S::SLOT_HAMHOCK, "Hamhock", S::MAP_ID),
            Boss(S::NPC_DEXTREN, S::SLOT_DEXTREN, "Dextren Ward", S::MAP_ID),
        };
    }

    std::vector<uint32> StockadeOrder(std::vector<DungeonBossInfo> const& v)
    {
        std::vector<uint32> order;
        for (DungeonBossInfo const& b : v)
            order.push_back(b.entry);
        return order;
    }
}

// The spec's kill order on both difficulties (the heroic encounters 1135-1139 keep
// the normal entries and bits): Targorr, Bruegal, Dextren, Kam, Hamhock, then
// Bazil's arrival in the hall and Bazil. The derived bosses keep their DBC bits.
TEST(BossRosterRegistryTest, StockadeRunsTheSpecKillOrderOnBothDifficulties)
{
    namespace S = DcStockade;
    uint32 const arrival = BossRosterRegistry::ObjectiveEntry(S::OBJ_BAZIL_ARRIVAL);
    for (Difficulty d : { DUNGEON_DIFFICULTY_NORMAL, DUNGEON_DIFFICULTY_HEROIC })
    {
        std::vector<DungeonBossInfo> const out =
            BossRosterRegistry::Apply(S::MAP_ID, DcDiffKey::Dungeon(d), StockadeDerived());
        EXPECT_EQ(StockadeOrder(out), (std::vector<uint32>{ S::NPC_TARGORR, S::NPC_BRUEGAL, S::NPC_DEXTREN, S::NPC_KAM,
                                                            S::NPC_HAMHOCK, arrival, S::NPC_BAZIL }));
        for (DungeonBossInfo const& b : StockadeDerived())
        {
            DungeonBossInfo const* kept = Find(out, b.entry);
            ASSERT_NE(kept, nullptr) << b.entry;
            EXPECT_EQ(kept->encounterIndex, b.encounterIndex) << b.entry;
            EXPECT_EQ(kept->kind, DungeonAnchorKind::Boss) << b.entry;
            EXPECT_FALSE(kept->optionalByDesign) << b.entry;
            EXPECT_FALSE(kept->skipByDesign) << b.entry;
        }
    }
}

// A database that still spawns Bazil (before the build's rev) derives him at bit 3:
// the patch keeps one anchor, the added one at the summon spot.
TEST(BossRosterRegistryTest, StockadeKeepsOneBazilAnchor)
{
    namespace S = DcStockade;
    std::vector<DungeonBossInfo> base = StockadeDerived();
    base.push_back(Boss(S::NPC_BAZIL, S::BIT_BAZIL, "Bazil Thredd", S::MAP_ID));
    std::vector<DungeonBossInfo> const out =
        BossRosterRegistry::Apply(S::MAP_ID, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);
    EXPECT_EQ(std::count_if(out.begin(), out.end(), [](DungeonBossInfo const& b) { return b.entry == S::NPC_BAZIL; }),
              1);
    DungeonBossInfo const* bazil = Find(out, S::NPC_BAZIL);
    ASSERT_NE(bazil, nullptr);
    EXPECT_EQ(bazil->kind, DungeonAnchorKind::Boss);
    EXPECT_EQ(bazil->encounterIndex, S::BIT_BAZIL);   // the kill mask completes him (539 / 1139)
    EXPECT_EQ(bazil->orderOverride, S::ORDER_BAZIL);
    EXPECT_EQ(bazil->doneBossStateIndex, -1);
    EXPECT_FLOAT_EQ(bazil->x, S::BAZIL_SPAWN.x);
    EXPECT_FLOAT_EQ(bazil->y, S::BAZIL_SPAWN.y);
}

// Bruegal, the 30% rare: no DBC bit, so his slot (5) finishes him, and the saved
// roll reading absent finishes him too, so a run never stalls on an empty cell.
// Not optional by design: a present Bruegal is part of the run (an optional anchor
// starts skipped and would be passed even when he is up).
TEST(BossRosterRegistryTest, StockadeBruegalRunsWhenUpAndIsDoneWhenAbsent)
{
    namespace S = DcStockade;
    std::vector<DungeonBossInfo> const out = BossRosterRegistry::Apply(
        S::MAP_ID, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_HEROIC), StockadeDerived());
    DungeonBossInfo const* b = Find(out, S::NPC_BRUEGAL);
    ASSERT_NE(b, nullptr);
    EXPECT_EQ(b->kind, DungeonAnchorKind::Boss);
    EXPECT_GE(b->encounterIndex, 32u);   // no kill bit: the mask never names him
    EXPECT_EQ(b->doneBossStateIndex, static_cast<int32>(S::SLOT_BRUEGAL));
    EXPECT_EQ(b->doneInstanceDataId, static_cast<int32>(S::DATA_BRUEGAL_ROLL));
    EXPECT_EQ(b->doneInstanceDataValue, S::BRUEGAL_ABSENT);
    EXPECT_FALSE(b->optionalByDesign);
    EXPECT_FALSE(b->skipByDesign);
    EXPECT_TRUE(BossRosterRegistry::OptionalEntries(S::MAP_ID).empty());
    EXPECT_FLOAT_EQ(b->x, S::BRUEGAL_SPAWN.x);
    EXPECT_FLOAT_EQ(b->y, S::BRUEGAL_SPAWN.y);

    constexpr uint32 DONE = 3, NOT_STARTED = 0, IN_PROGRESS = 1;
    // Rolled present, alive: a candidate.
    EXPECT_EQ(AnchorDoneByInstanceValues(*b, NOT_STARTED, S::BRUEGAL_PRESENT), DcAnchorDoneVia::None);
    EXPECT_EQ(AnchorDoneByInstanceValues(*b, IN_PROGRESS, S::BRUEGAL_PRESENT), DcAnchorDoneVia::None);
    // Unrolled (the instance rolls at its first update): still a candidate, never done early.
    EXPECT_EQ(AnchorDoneByInstanceValues(*b, NOT_STARTED, 0u), DcAnchorDoneVia::None);
    // Killed.
    EXPECT_EQ(AnchorDoneByInstanceValues(*b, DONE, S::BRUEGAL_PRESENT), DcAnchorDoneVia::BossState);
    // Rolled absent: done without a fight.
    EXPECT_EQ(AnchorDoneByInstanceValues(*b, NOT_STARTED, S::BRUEGAL_ABSENT), DcAnchorDoneVia::InstanceData);
}

// Bazil's arrival: a travel objective at the hall's center, his fight's floor, whose
// event waits for the summon; finished by his own slot too, so a re-entered
// instance with him dead never waits for a Bazil who will not come.
TEST(BossRosterRegistryTest, StockadeBazilArrivalWaitsInTheHall)
{
    namespace S = DcStockade;
    std::vector<DungeonBossInfo> const out = BossRosterRegistry::Apply(
        S::MAP_ID, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), StockadeDerived());
    DungeonBossInfo const* o = Find(out, BossRosterRegistry::ObjectiveEntry(S::OBJ_BAZIL_ARRIVAL));
    ASSERT_NE(o, nullptr);
    EXPECT_EQ(o->kind, DungeonAnchorKind::Objective);
    EXPECT_EQ(o->eventId, S::EVENT_BAZIL_ARRIVAL);
    EXPECT_EQ(o->onArriveHook, 0u);
    EXPECT_EQ(o->gateEntry, 0u);
    EXPECT_EQ(o->orderOverride, S::ORDER_BAZIL);
    EXPECT_EQ(o->doneBossStateIndex, static_cast<int32>(S::SLOT_BAZIL));
    EXPECT_FALSE(o->optionalByDesign);
    EXPECT_FLOAT_EQ(o->x, S::HALL_CENTER.x);
    EXPECT_FLOAT_EQ(o->y, S::HALL_CENTER.y);
    EXPECT_FLOAT_EQ(o->arriveRadius, S::BAZIL_ARRIVAL_RADIUS);

    DungeonEvent const* ev = DungeonEventRegistry::Find(S::MAP_ID, S::EVENT_BAZIL_ARRIVAL);
    ASSERT_NE(ev, nullptr);
    ASSERT_EQ(ev->steps.size(), 1u);
    EXPECT_EQ(ev->steps[0].kind, EventStepKind::WaitForSpawn);
    EXPECT_EQ(ev->steps[0].creatureEntry, S::NPC_BAZIL);
    EXPECT_TRUE(ev->steps[0].wantAlive);
    EXPECT_EQ(ev->steps[0].timeoutMs, S::BAZIL_SPAWN_TIMEOUT_MS);

    // While his fight is on, the objective's slot holds the stuck-combat breaker
    // down (his waves leave gaps with no victim).
    EXPECT_TRUE(DcBossStandDown::ObjectiveEncounterLive(true, o->doneBossStateIndex,
                                                        DcBossStandDown::kEncounterInProgress));
}

// The picker's walk: each target finished before the next, Bruegal between
// Targorr and Dextren, the arrival before Bazil (same key, objective first).
TEST(BossRosterRegistryTest, StockadePickerWalksTheKillOrder)
{
    namespace S = DcStockade;
    uint32 const arrival = BossRosterRegistry::ObjectiveEntry(S::OBJ_BAZIL_ARRIVAL);
    std::vector<DungeonBossInfo> cands = BossRosterRegistry::Apply(
        S::MAP_ID, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), StockadeDerived());

    std::vector<uint32> walk;
    uint32 sticky = 0, stickyKey = 0;
    while (!cands.empty())
    {
        std::optional<DungeonBossInfo> const pick = DcBossOrdering::PickTarget(cands, sticky, stickyKey, sticky != 0);
        ASSERT_TRUE(pick.has_value());
        walk.push_back(pick->entry);
        sticky = pick->entry;
        stickyKey = BossOrderKey(*pick);
        cands.erase(std::find_if(cands.begin(), cands.end(),
                                 [&](DungeonBossInfo const& b) { return b.entry == sticky; }));
    }
    EXPECT_EQ(walk, (std::vector<uint32>{ S::NPC_TARGORR, S::NPC_BRUEGAL, S::NPC_DEXTREN, S::NPC_KAM, S::NPC_HAMHOCK,
                                          arrival, S::NPC_BAZIL }));
}

// CF-DC: Bruegal rolled absent (the build's fix makes that roll really leave him out of
// the instance). The picker drops an anchor its instance reads done before it needs a
// live creature (NextDungeonBossValue: DcAnchorDoneByInstanceScript), so the walk goes
// Targorr -> Dextren and the run still ends all-cleared on Bazil.
TEST(BossRosterRegistryTest, StockadePickerPassesAnAbsentBruegal)
{
    namespace S = DcStockade;
    uint32 const arrival = BossRosterRegistry::ObjectiveEntry(S::OBJ_BAZIL_ARRIVAL);
    for (Difficulty const diff : { DUNGEON_DIFFICULTY_NORMAL, DUNGEON_DIFFICULTY_HEROIC })
    {
        std::vector<DungeonBossInfo> cands;
        for (DungeonBossInfo const& b :
             BossRosterRegistry::Apply(S::MAP_ID, DcDiffKey::Dungeon(diff), StockadeDerived()))
        {
            uint32 const data = b.doneInstanceDataId == static_cast<int32>(S::DATA_BRUEGAL_ROLL) ? S::BRUEGAL_ABSENT
                                                                                                  : 0u;
            if (AnchorDoneByInstanceValues(b, /*NOT_STARTED*/ 0u, data) == DcAnchorDoneVia::None)
                cands.push_back(b);
        }
        std::vector<uint32> walk;
        uint32 sticky = 0, stickyKey = 0;
        while (!cands.empty())
        {
            std::optional<DungeonBossInfo> const pick =
                DcBossOrdering::PickTarget(cands, sticky, stickyKey, sticky != 0);
            ASSERT_TRUE(pick.has_value());
            walk.push_back(pick->entry);
            sticky = pick->entry;
            stickyKey = BossOrderKey(*pick);
            cands.erase(std::find_if(cands.begin(), cands.end(),
                                     [&](DungeonBossInfo const& b) { return b.entry == sticky; }));
        }
        EXPECT_EQ(walk, (std::vector<uint32>{ S::NPC_TARGORR, S::NPC_DEXTREN, S::NPC_KAM, S::NPC_HAMHOCK, arrival,
                                              S::NPC_BAZIL }));
    }
}

// Razorfen Kraul, the rework (RazorfenKraulEvents). The derived roster as
// BossSpawnIndex emits it: the six encounter bosses on their DBC bits 0-5 at the
// spawns the index read. The patch re-anchors Roogug and Aggem on the trunk,
// Agathelos at his stop and Charlga at her ramp foot, adds the two rares, the
// ward door objective and the Tainted Blood, and reorders Jargba and Ramtusk.
namespace
{
    std::vector<DungeonBossInfo> RfkRoster()
    {
        std::vector<DungeonBossInfo> base = {
            Boss(6168, 0, "Roogug", 47),
            Boss(4424, 1, "Aggem Thorncurse", 47),
            Boss(4428, 2, "Death Speaker Jargba", 47),
            Boss(4420, 3, "Overlord Ramtusk", 47),
            Boss(4421, 4, "Charlga Razorflank", 47),
            Boss(4422, 5, "Agathelos the Raging", 47),
        };
        return BossRosterRegistry::Apply(47, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);
    }
}

TEST(BossRosterRegistryTest, RazorfenKraulRosterKeepsTheBitsAndMovesTheAnchors)
{
    namespace K = DcRazorfenKraul;
    std::vector<DungeonBossInfo> const out = RfkRoster();
    ASSERT_EQ(out.size(), 10u);   // six bosses, two rares, the door, the mini boss
    for (uint32 entry : { K::NPC_ROOGUG, K::NPC_AGGEM, K::NPC_JARGBA, K::NPC_RAMTUSK, K::NPC_CHARLGA,
                          K::NPC_AGATHELOS, K::NPC_HALMGAR, K::NPC_BLIND_HUNTER, K::NPC_TAINTED_BLOOD })
        EXPECT_EQ(std::count_if(out.begin(), out.end(), [entry](DungeonBossInfo const& b) { return b.entry == entry; }),
                  1) << entry;

    std::pair<uint32, uint32> const bits[] = { { K::NPC_ROOGUG, 0 }, { K::NPC_AGGEM, 1 }, { K::NPC_JARGBA, 2 },
                                               { K::NPC_RAMTUSK, 3 }, { K::NPC_CHARLGA, 4 },
                                               { K::NPC_AGATHELOS, 5 } };
    for (auto const& [entry, bit] : bits)
    {
        DungeonBossInfo const* b = Find(out, entry);
        ASSERT_NE(b, nullptr) << entry;
        EXPECT_EQ(b->encounterIndex, bit) << entry;
        EXPECT_EQ(b->kind, DungeonAnchorKind::Boss) << entry;
        EXPECT_FALSE(b->skipByDesign) << entry;
        EXPECT_FALSE(b->optionalByDesign) << entry;
    }

    // The anchors: the fight spots, not the spawns the index read.
    struct Anchor
    {
        uint32 entry;
        DcRazorfenKraul::Point at;
    };
    Anchor const anchors[] = { { K::NPC_ROOGUG, K::ROOGUG_SPOT }, { K::NPC_AGGEM, K::AGGEM_SPOT },
                               { K::NPC_AGATHELOS, K::AGATHELOS_STOP }, { K::NPC_CHARLGA, K::CHARLGA_RAMP_FOOT },
                               { K::NPC_HALMGAR, K::HALMGAR_SPOT }, { K::NPC_BLIND_HUNTER, K::BLIND_HUNTER_SPOT },
                               { K::NPC_TAINTED_BLOOD, K::TAINTED_BLOOD_SPOT } };
    for (Anchor const& a : anchors)
    {
        DungeonBossInfo const* b = Find(out, a.entry);
        ASSERT_NE(b, nullptr) << a.entry;
        EXPECT_NEAR(b->x, a.at.x, 0.01f) << a.entry;
        EXPECT_NEAR(b->y, a.at.y, 0.01f) << a.entry;
        EXPECT_NEAR(b->z, a.at.z, 0.01f) << a.entry;
    }
}

// The rares: done on their slot's DONE or the saved roll reading absent (2), never
// a stall; no DBC bit. The Tainted Blood: his slot 8, no bit.
TEST(BossRosterRegistryTest, RazorfenKraulRaresAndTheMiniBossFinishOnTheInstance)
{
    namespace K = DcRazorfenKraul;
    std::vector<DungeonBossInfo> const out = RfkRoster();
    std::pair<uint32, std::pair<uint32, uint32>> const rares[] = {
        { K::NPC_HALMGAR, { K::SLOT_HALMGAR, K::DATA_HALMGAR_ROLL } },
        { K::NPC_BLIND_HUNTER, { K::SLOT_BLIND_HUNTER, K::DATA_HUNTER_ROLL } },
    };
    for (auto const& [entry, slotData] : rares)
    {
        DungeonBossInfo const* rare = Find(out, entry);
        ASSERT_NE(rare, nullptr) << entry;
        EXPECT_EQ(rare->kind, DungeonAnchorKind::Boss) << entry;
        EXPECT_GE(rare->encounterIndex, 32u) << entry;
        EXPECT_FALSE(rare->optionalByDesign) << entry;
        EXPECT_EQ(rare->doneBossStateIndex, static_cast<int32>(slotData.first)) << entry;
        EXPECT_EQ(rare->doneInstanceDataId, static_cast<int32>(slotData.second)) << entry;
        EXPECT_EQ(rare->doneInstanceDataValue, K::RARE_ABSENT) << entry;
        EXPECT_EQ(AnchorDoneByInstanceValues(*rare, /*DONE*/ 3, /*present*/ 1), DcAnchorDoneVia::BossState);
        EXPECT_EQ(AnchorDoneByInstanceValues(*rare, /*NOT_STARTED*/ 0, K::RARE_ABSENT),
                  DcAnchorDoneVia::InstanceData);
        EXPECT_EQ(AnchorDoneByInstanceValues(*rare, /*IN_PROGRESS*/ 1, /*present*/ 1), DcAnchorDoneVia::None);
        EXPECT_EQ(AnchorDoneByInstanceValues(*rare, /*NOT_STARTED*/ 0, /*unrolled*/ 0), DcAnchorDoneVia::None);
    }

    DungeonBossInfo const* tainted = Find(out, K::NPC_TAINTED_BLOOD);
    ASSERT_NE(tainted, nullptr);
    EXPECT_GE(tainted->encounterIndex, 32u);
    EXPECT_EQ(tainted->doneBossStateIndex, static_cast<int32>(K::SLOT_TAINTED_BLOOD));
    EXPECT_EQ(tainted->doneInstanceDataId, -1);
    EXPECT_EQ(tainted->orderOverride, K::ORDER_TAINTED_BLOOD);
}

// The ward door: an objective at the hall's mouth on Agathelos's key, run by
// event 2, finished early by his slot's DONE. No objective on 47 runs an escort,
// a gossip or an item (Willix, the vial, the pools are never the bots').
TEST(BossRosterRegistryTest, RazorfenKraulWardDoorIsAnObjectiveOnAgathelossKey)
{
    namespace K = DcRazorfenKraul;
    std::vector<DungeonBossInfo> const out = RfkRoster();
    DungeonBossInfo const* door = Find(out, BossRosterRegistry::ObjectiveEntry(K::OBJ_WARD_DOOR));
    ASSERT_NE(door, nullptr);
    EXPECT_EQ(door->kind, DungeonAnchorKind::Objective);
    EXPECT_EQ(door->eventId, K::EVENT_WARD_DOOR);
    EXPECT_EQ(door->orderOverride, K::ORDER_AGATHELOS);
    EXPECT_EQ(door->doneBossStateIndex, static_cast<int32>(K::SLOT_AGATHELOS));
    EXPECT_FLOAT_EQ(door->arriveRadius, K::WARD_ARRIVE_RADIUS);
    EXPECT_NEAR(door->x, K::WARD_HOLD.x, 0.01f);
    EXPECT_NEAR(door->y, K::WARD_HOLD.y, 0.01f);
    EXPECT_EQ(AnchorDoneByInstanceValues(*door, /*DONE*/ 3, 0), DcAnchorDoneVia::BossState);
    std::size_t objectives = 0;
    for (DungeonBossInfo const& b : out)
        if (b.kind == DungeonAnchorKind::Objective)
            ++objectives;
    EXPECT_EQ(objectives, 1u);
}

// Razorfen Downs, the rework (RazorfenDownsEvents). The derived roster as
// BossSpawnIndex emits it: Mordresh, Glutton and Amnennar on their DBC bits 1-3
// at their spawns (Tuten'kash and Plaguemaw have no spawn; Ragglesnout has no
// encounter row). The patch adds the Idol and the gong objectives, Tuten'kash at
// the web fight spot, Mordresh at his mound's foot and the rare, and orders the
// whole run on the route's key.
namespace
{
    std::vector<DungeonBossInfo> RfdRoster()
    {
        std::vector<DungeonBossInfo> base = {
            Boss(7357, 1, "Mordresh Fire Eye", 129),
            Boss(8567, 2, "Glutton", 129),
            Boss(7358, 3, "Amnennar the Coldbringer", 129),
        };
        return BossRosterRegistry::Apply(129, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);
    }
}

TEST(BossRosterRegistryTest, RazorfenDownsRosterRunsTheRoute)
{
    namespace D = DcRazorfenDowns;
    std::vector<DungeonBossInfo> const out = RfdRoster();
    ASSERT_EQ(out.size(), 7u);   // the Idol, the gong, five bosses
    // The route: the Idol, the gong, Tuten'kash, Mordresh, Glutton, Ragglesnout, Amnennar.
    uint32 const route[] = { BossRosterRegistry::ObjectiveEntry(D::OBJ_IDOL),
                             BossRosterRegistry::ObjectiveEntry(D::OBJ_GONG), D::NPC_TUTENKASH, D::NPC_MORDRESH,
                             D::NPC_GLUTTON, D::NPC_RAGGLESNOUT, D::NPC_AMNENNAR };
    for (size_t i = 0; i < std::size(route); ++i)
        EXPECT_EQ(out[i].entry, route[i]) << "position " << i;
    // Plaguemaw is never an anchor: he is the ritual's last summon.
    EXPECT_EQ(Find(out, D::NPC_PLAGUEMAW), nullptr);

    std::pair<uint32, uint32> const bits[] = { { D::NPC_TUTENKASH, D::SLOT_TUTENKASH },
                                               { D::NPC_MORDRESH, D::SLOT_MORDRESH },
                                               { D::NPC_GLUTTON, D::SLOT_GLUTTON },
                                               { D::NPC_AMNENNAR, D::SLOT_AMNENNAR } };
    for (auto const& [entry, bit] : bits)
    {
        DungeonBossInfo const* b = Find(out, entry);
        ASSERT_NE(b, nullptr) << entry;
        EXPECT_EQ(b->encounterIndex, bit) << entry;
        EXPECT_EQ(b->kind, DungeonAnchorKind::Boss) << entry;
        EXPECT_FALSE(b->skipByDesign) << entry;
        EXPECT_FALSE(b->optionalByDesign) << entry;
    }

    DungeonBossInfo const* tutenkash = Find(out, D::NPC_TUTENKASH);
    EXPECT_NEAR(tutenkash->x, D::WEB_FIGHT_SPOT.x, 0.01f);
    EXPECT_NEAR(tutenkash->y, D::WEB_FIGHT_SPOT.y, 0.01f);
    DungeonBossInfo const* mordresh = Find(out, D::NPC_MORDRESH);
    EXPECT_NEAR(mordresh->x, D::MORDRESH_FOOT.x, 0.01f);
    EXPECT_NEAR(mordresh->y, D::MORDRESH_FOOT.y, 0.01f);
    EXPECT_NEAR(mordresh->z, D::MORDRESH_FOOT.z, 0.01f);
}

// The Idol: an objective at the channel point run by the ritual, finished only by
// slot 4 DONE. The gong: an objective on its platform on Tuten'kash's key, finished
// by the phase reading rung or by his slot DONE (never rung twice).
TEST(BossRosterRegistryTest, RazorfenDownsIdolAndGongAreObjectives)
{
    namespace D = DcRazorfenDowns;
    std::vector<DungeonBossInfo> const out = RfdRoster();

    DungeonBossInfo const* idol = Find(out, BossRosterRegistry::ObjectiveEntry(D::OBJ_IDOL));
    ASSERT_NE(idol, nullptr);
    EXPECT_EQ(idol->kind, DungeonAnchorKind::Objective);
    EXPECT_EQ(idol->eventId, D::EVENT_RITUAL);
    EXPECT_EQ(idol->orderOverride, D::ORDER_IDOL);
    EXPECT_EQ(idol->doneBossStateIndex, static_cast<int32>(D::SLOT_IDOL));
    EXPECT_EQ(idol->doneInstanceDataId, -1);
    EXPECT_FLOAT_EQ(idol->arriveRadius, D::IDOL_ARRIVE_RADIUS);
    EXPECT_NEAR(idol->x, D::CHANNEL_POINT.x, 0.01f);
    EXPECT_NEAR(idol->y, D::CHANNEL_POINT.y, 0.01f);
    EXPECT_EQ(AnchorDoneByInstanceValues(*idol, D::STATE_DONE, 0), DcAnchorDoneVia::BossState);
    EXPECT_EQ(AnchorDoneByInstanceValues(*idol, D::STATE_IN_PROGRESS, 0), DcAnchorDoneVia::None);
    EXPECT_EQ(AnchorDoneByInstanceValues(*idol, D::STATE_FAIL, 0), DcAnchorDoneVia::None);

    DungeonBossInfo const* gong = Find(out, BossRosterRegistry::ObjectiveEntry(D::OBJ_GONG));
    ASSERT_NE(gong, nullptr);
    EXPECT_EQ(gong->kind, DungeonAnchorKind::Objective);
    EXPECT_EQ(gong->eventId, D::EVENT_GONG);
    EXPECT_EQ(gong->orderOverride, D::ORDER_TUTENKASH);
    EXPECT_EQ(gong->doneBossStateIndex, static_cast<int32>(D::SLOT_TUTENKASH));
    EXPECT_EQ(gong->doneInstanceDataId, static_cast<int32>(D::DATA_GONG));
    EXPECT_EQ(gong->doneInstanceDataValue, D::GONG_RUNG);
    EXPECT_FLOAT_EQ(gong->arriveRadius, D::GONG_ARRIVE_RADIUS);
    EXPECT_EQ(AnchorDoneByInstanceValues(*gong, D::STATE_NOT_STARTED, D::GONG_NOT_RUNG), DcAnchorDoneVia::None);
    EXPECT_EQ(AnchorDoneByInstanceValues(*gong, D::STATE_NOT_STARTED, D::GONG_RUNG),
              DcAnchorDoneVia::InstanceData);
    EXPECT_EQ(AnchorDoneByInstanceValues(*gong, D::STATE_DONE, D::GONG_DONE), DcAnchorDoneVia::BossState);
}

// Ragglesnout: no slot and no bit (s7 #10 A). Finished by the saved roll reading
// absent or by his kill flag (data 106), so an absent rare is never a stall and a
// despawned corpse never makes him a target again; not optional (an optional
// anchor starts skipped and the run would pass him when he is up).
TEST(BossRosterRegistryTest, RazorfenDownsRareFinishesOnTheRollOrTheKillFlag)
{
    namespace D = DcRazorfenDowns;
    std::vector<DungeonBossInfo> const out = RfdRoster();
    DungeonBossInfo const* rare = Find(out, D::NPC_RAGGLESNOUT);
    ASSERT_NE(rare, nullptr);
    EXPECT_EQ(rare->kind, DungeonAnchorKind::Boss);
    EXPECT_GE(rare->encounterIndex, 32u);   // never Tuten'kash's bit 0
    EXPECT_FALSE(rare->optionalByDesign);
    EXPECT_EQ(rare->doneBossStateIndex, -1);
    EXPECT_EQ(rare->doneInstanceDataId, static_cast<int32>(D::DATA_RAGGLESNOUT_ROLL));
    EXPECT_EQ(rare->doneInstanceDataValue, D::RARE_ABSENT);
    EXPECT_EQ(rare->doneInstanceDataAltId, static_cast<int32>(D::DATA_RAGGLESNOUT_KILLED));
    EXPECT_EQ(rare->doneInstanceDataAltValue, 1u);
    EXPECT_NEAR(rare->x, D::RAGGLESNOUT_SPAWN.x, 0.01f);
    EXPECT_NEAR(rare->y, D::RAGGLESNOUT_SPAWN.y, 0.01f);
    // roll, kill flag
    EXPECT_EQ(AnchorDoneByInstanceValues(*rare, 0, D::RARE_ABSENT, 0), DcAnchorDoneVia::InstanceData);
    EXPECT_EQ(AnchorDoneByInstanceValues(*rare, 0, D::RARE_PRESENT, 1), DcAnchorDoneVia::InstanceDataAlt);
    EXPECT_EQ(AnchorDoneByInstanceValues(*rare, 0, D::RARE_PRESENT, 0), DcAnchorDoneVia::None);
    EXPECT_EQ(AnchorDoneByInstanceValues(*rare, 0, /*unrolled*/ 0, 0), DcAnchorDoneVia::None);
    // A boss state of DONE means nothing to him (no slot).
    EXPECT_EQ(AnchorDoneByInstanceValues(*rare, D::STATE_DONE, D::RARE_PRESENT, 0), DcAnchorDoneVia::None);
}

// The alt GetData pair is off by default: every anchor that sets only the main
// pair reads exactly as before, whatever the third value.
TEST(BossRosterRegistryTest, AltInstanceDataIsOffByDefault)
{
    DungeonBossInfo b;
    EXPECT_EQ(b.doneInstanceDataAltId, -1);
    b.doneInstanceDataId = 7;
    b.doneInstanceDataValue = 3;
    EXPECT_EQ(AnchorDoneByInstanceValues(b, 0, 3), DcAnchorDoneVia::InstanceData);
    EXPECT_EQ(AnchorDoneByInstanceValues(b, 0, 2, 0), DcAnchorDoneVia::None);
    EXPECT_EQ(AnchorDoneByInstanceValues(b, 0, 2, 1), DcAnchorDoneVia::None);
    b.doneInstanceDataAltId = 9;
    b.doneInstanceDataAltValue = 1;
    EXPECT_EQ(AnchorDoneByInstanceValues(b, 0, 2, 1), DcAnchorDoneVia::InstanceDataAlt);
}
