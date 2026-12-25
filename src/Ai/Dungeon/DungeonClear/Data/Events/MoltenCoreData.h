/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#ifndef _PLAYERBOT_MOLTENCOREDATA_H
#define _PLAYERBOT_MOLTENCOREDATA_H

#include <array>
#include <cstdint>

// Molten Core (map 409), the rework: the instance contract DC reads, mirrored from
// mod-dungeon-bosses src/MoltenCore/MoltenCoreRework.h. DC never includes that module,
// so every id below is a copy: change both together. Pure data, no engine types
// (t/TestMoltenCore.cpp and t/TestRoomAggro.cpp pin it).
//
// The kill order is the slot order. Shazzrah comes before Geddon: Geddon walks from
// the shelf to Shazzrah's cleared room once Shazzrah is dead, and is fought there.
namespace DcMoltenCore
{
    constexpr std::uint32_t MAP_ID = 409;

    // Boss-state slots (InstanceScript::GetBossState), also the DungeonEncounter bits.
    constexpr std::uint32_t SLOT_LUCIFRON  = 0;
    constexpr std::uint32_t SLOT_MAGMADAR  = 1;
    constexpr std::uint32_t SLOT_GEHENNAS  = 2;
    constexpr std::uint32_t SLOT_GARR      = 3;
    constexpr std::uint32_t SLOT_SHAZZRAH  = 4;
    constexpr std::uint32_t SLOT_GEDDON    = 5;
    constexpr std::uint32_t SLOT_SULFURON  = 6;
    constexpr std::uint32_t SLOT_GOLEMAGG  = 7;
    constexpr std::uint32_t SLOT_MAJORDOMO = 8;
    constexpr std::uint32_t SLOT_RAGNAROS  = 9;

    // Creatures.
    constexpr std::uint32_t NPC_LUCIFRON  = 12118;
    constexpr std::uint32_t NPC_MAGMADAR  = 11982;
    constexpr std::uint32_t NPC_GEHENNAS  = 12259;
    constexpr std::uint32_t NPC_GARR      = 12057;
    constexpr std::uint32_t NPC_SHAZZRAH  = 12264;
    constexpr std::uint32_t NPC_GEDDON    = 12056;
    constexpr std::uint32_t NPC_SULFURON  = 12098;
    constexpr std::uint32_t NPC_GOLEMAGG  = 11988;
    constexpr std::uint32_t NPC_MAJORDOMO = 12018;  // summoned (no DB spawn), never killed
    constexpr std::uint32_t NPC_RAGNAROS  = 11502;  // summoned (no DB spawn)
    constexpr std::uint32_t NPC_FLAMEWAKER_HEALER = 11663;  // Majordomo's guards: two of each of four kinds
    constexpr std::uint32_t NPC_FLAMEWAKER_ELITE  = 11664;

    // The trash the room pre-clears take. A whitelist: the bosses' own adds (Protectors, Flamewakers, Firesworn,
    // Priests, Core Ragers) come with their pull and are never dragged out as trash.
    constexpr std::array<std::uint32_t, 12> TRASH{ 11658, 11659, 11665, 11666, 11667, 11668, 11669, 11671, 11673,
                                                   12076, 12100, 12101 };

    // Instance data (MoltenCoreRework.h enum Data).
    constexpr std::uint32_t DATA_HELD_BRANDS   = 100;  // Get: the runes still burning after their boss died
    constexpr std::uint32_t DATA_GEDDON_WALKED = 107;  // Get: 1 once Geddon stands settled in Shazzrah's room
    constexpr std::uint32_t DATA_DOUSE_RUNE    = 108;  // Set: a boss slot 1 to 7, douses its rune
    constexpr std::uint32_t DATA_LAST_DOUSE    = 109;  // Get: the verdict of the last one (0 = doused)
    constexpr std::uint32_t DATA_GM_SLOT       = 190;  // Set: (slot << 8) | state (a scenario row's setup)
    // The test health knob, the ids Zul'Gurub's instance uses: 94 here, 95 beside it. The Molten Core instance forwards
    // both to its bosses' next pull.
    constexpr std::uint32_t DATA_TEST_HEALTH   = 94;

    // Brand bits (enum Brand): bit = the rune boss's slot - 1.
    constexpr std::uint32_t BRAND_KRESS = 0;   // Magmadar
    constexpr std::uint32_t BRAND_MOHN  = 1;   // Gehennas
    constexpr std::uint32_t BRAND_BLAZ  = 2;   // Garr
    constexpr std::uint32_t BRAND_MAZJ  = 3;   // Shazzrah
    constexpr std::uint32_t BRAND_ZETH  = 4;   // Baron Geddon
    constexpr std::uint32_t BRAND_KORO  = 5;   // Sulfuron
    constexpr std::uint32_t BRAND_THERI = 6;   // Golemagg
    constexpr std::uint32_t BRAND_COUNT = 7;
    constexpr std::uint32_t BRAND_MASK_ALL = 0x7F;  // all seven held at Ragnaros's pull: the hard mode
    constexpr std::uint32_t BRAND_FIRST_SLOT = SLOT_MAGMADAR;
    // `brands=keep` (HANDOFF section 7 #31, the second round): these five stay, Mohn and Blaz are doused.
    constexpr std::uint32_t BRAND_MASK_KEEP = (1u << BRAND_KRESS) | (1u << BRAND_MAZJ) | (1u << BRAND_ZETH) |
                                              (1u << BRAND_KORO) | (1u << BRAND_THERI);
    static_assert(BRAND_MASK_KEEP != BRAND_MASK_ALL, "brands=keep never starts the hard mode");

    // Event ids (DungeonEventRegistry, map 409).
    constexpr std::uint32_t EVENT_SUMMON_RAGNAROS  = 1;
    constexpr std::uint32_t EVENT_ROOM_AGGRO       = 2;  // the room pre-clears (RoomAggroRegistry rows)
    constexpr std::uint32_t EVENT_GEDDON_WALK      = 3;  // hold in Shazzrah's room until Geddon has settled
    constexpr std::uint32_t EVENT_MAJORDOMO_MUSTER = 4;  // rest and rebuff on his gather spot
    constexpr std::uint32_t EVENT_MAJORDOMO_PULL   = 5;  // pull through a guard

    // Objective sequence numbers (BossRosterRegistry::ObjectiveEntry).
    constexpr std::uint32_t OBJ_SUMMON_RAGNAROS  = 1;
    constexpr std::uint32_t OBJ_MAJORDOMO_MUSTER = 2;

    struct Spot
    {
        float x, y, z, o;
    };

    constexpr Spot ENTRANCE{ 1091.89f, -466.985f, -105.084f, 3.142f };  // areatrigger 2886

    // The bosses' homes (acore_world.creature; Majordomo's and Ragnaros's from their scripts).
    constexpr Spot LUCIFRON{ 918.69f, -922.555f, -189.669f, 0.f };
    constexpr Spot MAGMADAR{ 1144.63f, -1020.48f, -185.663f, 0.f };
    constexpr Spot GEHENNAS{ 898.074f, -545.87f, -203.405f, 0.f };
    constexpr Spot GARR{ 691.018f, -498.387f, -214.266f, 0.f };
    constexpr Spot SHAZZRAH{ 587.303f, -801.975f, -205.158f, 0.f };
    constexpr Spot GEDDON_SHELF{ 747.5f, -981.7f, -178.4f, 0.f };      // his spawn; never fought here by bots
    constexpr Spot GEDDON_SETTLED{ 594.f, -806.f, -205.3f, 0.f };      // the end of his walk (D6)
    constexpr Spot SULFURON{ 601.087f, -1179.11f, -195.882f, 0.f };
    constexpr Spot GOLEMAGG{ 793.248f, -998.265f, -206.762f, 0.f };
    constexpr Spot MAJORDOMO{ 759.542f, -1173.43f, -118.974f, 0.f };
    // Where he stands after his fight, with the gossip that calls Ragnaros. It is also Ragnaros's anchor: Ragnaros
    // stands in lava (838.3, -831.5, -232.2) and this is the walkable spot 21.6 yd (3D) from his center, inside the
    // 23 yd melee reaches him from (D10).
    constexpr Spot MAJORDOMO_POOL{ 848.933f, -812.875f, -229.601f, 0.f };

    // Where the raid gathers (HANDOFF 3.8) or a scenario row drops it. A drop keeps clear of living packs and bosses
    // (nearest trash spawn or patrol point in yards behind each one).
    constexpr Spot GATHER_LUCIFRON{ 992.f, -951.f, -177.4f, 5.6f };     // patrol 9: 48
    constexpr Spot DROP_MAGMADAR{ 1083.f, -963.f, -179.5f, 5.4f };      // the Lucifron checkpoint; pull 12: 32
    constexpr Spot GATHER_GEHENNAS{ 983.f, -644.f, -200.8f, 2.3f };     // pull 13: 21
    constexpr Spot DROP_GARR{ 841.f, -545.f, -201.06f, 2.8f };          // the Gehennas checkpoint; pull 17: 33
    constexpr Spot GATHER_SHAZZRAH{ 635.f, -773.f, -208.5f, 3.7f };     // pull 22: 22; also the wait for Geddon
    constexpr Spot GATHER_SULFURON{ 676.f, -1083.f, -186.4f, 4.0f };    // patrol 28: 43
    constexpr Spot DROP_GOLEMAGG{ 709.f, -1021.f, -182.82f, 0.4f };     // the Geddon checkpoint; pull 27: 30
    constexpr Spot GATHER_MAJORDOMO{ 762.f, -1124.f, -146.2f, 4.7f };   // patrol 30: 10
    constexpr Spot DROP_RAGNAROS{ 835.f, -775.f, -225.53f, 4.77f };     // his reached checkpoint; patrol 33: 31

    // ---- The room pre-clears (RoomAggroRegistry; HANDOFF 3.8, T0's spawns) -----------------------------------------
    // The radius is 3D round the live boss (Geddon's round his settled spot: he walks while he is next). The bosses'
    // floors are open and patrols cross most rooms, so the radius is 110 yd wherever one does. A pull-out sits under
    // the nearest spawn or patrol point, so a pack is dragged away from the boss and a patrol never drops out of the
    // set by walking close to him (which would read as a cleared room). 0 = the computed aggro sphere (about 28 yd).
    //   Lucifron: he stands in a pocket (moved 2026-12-24), so his room is measured round the way in, not round him:
    //     pull 8 (21.6 to 41) and the Surger patrol 9 (44.9, its path to 60.0). Pull 7 (71 and more) stays out, and so
    //     do the packs behind the rock, which a sphere round him would take: the ring patrol of pull 33 (87.9 from the
    //     center, 46 from him) and Golemagg's (128, 72 from him).
    constexpr Spot LUCIFRON_ROOM_CENTER{ 985.f, -905.f, -172.f, 0.f };
    constexpr float LUCIFRON_ROOM_RADIUS = 64.0f;
    constexpr float LUCIFRON_ROOM_PULLOUT = 0.0f;
    //   Magmadar: pulls 12 (27.5) and 11 (45.9 to 70.3), the hounds a social pull of his would add.
    constexpr float MAGMADAR_ROOM_RADIUS = 75.0f;
    constexpr float MAGMADAR_ROOM_PULLOUT = 20.0f;
    //   Gehennas: pulls 16 (21.6), 17 (48.8), 15 (85.3) and patrol 14, which comes to 18.5.
    constexpr float GEHENNAS_ROOM_RADIUS = 110.0f;
    constexpr float GEHENNAS_ROOM_PULLOUT = 14.0f;
    //   Garr: pull 19, which stands in his room and patrols it (18.2 to 40), and pull 18 (69.5). He wanders 10 yd
    //     while idle, so the pull-out leaves room for that.
    constexpr float GARR_ROOM_RADIUS = 110.0f;
    constexpr float GARR_ROOM_PULLOUT = 8.0f;
    //   Shazzrah: pulls 23 (28.6), 22 (76.6), 24 (78.3), 21 (92.7), 25 (102.5, its patrol 78.6).
    constexpr float SHAZZRAH_ROOM_RADIUS = 110.0f;
    constexpr float SHAZZRAH_ROOM_PULLOUT = 20.0f;
    //   Geddon: the same room, cleared for Shazzrah; the row catches patrol 25 (71.5) and a pack a wipe left.
    constexpr float GEDDON_ROOM_RADIUS = 110.0f;
    constexpr float GEDDON_ROOM_PULLOUT = 20.0f;
    //   Sulfuron: pulls 28 (51.6, its patrol 25.2) and 29 (62.6), patrol 30 (105.6).
    constexpr float SULFURON_ROOM_RADIUS = 110.0f;
    constexpr float SULFURON_ROOM_PULLOUT = 16.0f;
    //   Golemagg: pulls 32 (50.3), 31 (51.3), 27 (69.1), 30 (75.5, its patrol crosses at 18.0), 26 (91.3) and the
    //     patrols 25 (86.1) and 33 (83.1). 26 and 27 stand on the shelf above him, on the way to Majordomo.
    constexpr float GOLEMAGG_ROOM_RADIUS = 110.0f;
    constexpr float GOLEMAGG_ROOM_PULLOUT = 14.0f;

    // ---- Geddon's walk ---------------------------------------------------------------------------------------------
    // Passive, unattackable and walking for 32 s (40 at most) after Shazzrah dies; DATA_GEDDON_WALKED turns 1 when he
    // has settled. He does not start the fight then: the raid pulls him.
    constexpr float GEDDON_HOLD_RADIUS = 10.0f;
    constexpr float GEDDON_HOLD_ACTIVATE = 90.0f;   // the tank this close (2D) to the hold arms it
    constexpr std::uint32_t GEDDON_WALK_MAX_MS = 40000;
    constexpr std::uint32_t GEDDON_WALK_TIMEOUT_MS = 120000;

    // ---- Majordomo -------------------------------------------------------------------------------------------------
    // He is passive and not attackable: a guard is pulled and links all eight and him. Closer than this (3D) to his
    // spot the pull event owns the tank; the muster happens before it, on the gather spot 56 yd out.
    constexpr float MAJORDOMO_PULL_ACTIVATE = 48.0f;
    constexpr float MAJORDOMO_GUARD_SEARCH = 60.0f;
    constexpr float MUSTER_ARRIVE_RADIUS = 10.0f;
    constexpr std::uint32_t MUSTER_TIMEOUT_MS = 240000;

    // ---- Ragnaros --------------------------------------------------------------------------------------------------
    constexpr std::int32_t RAGNAROS_GOSSIP_OPTION = 0;  // menu 4108
    constexpr float RAGNAROS_GOSSIP_SEARCH = 40.0f;
    constexpr std::uint32_t RAGNAROS_SPAWN_TIMEOUT_MS = 120000;

    // True while the raid waits for Geddon: Shazzrah dead, his own fight neither won nor running, not settled yet.
    constexpr bool GeddonWalkHolds(bool shazzrahDone, bool geddonIdle, std::uint32_t walked)
    {
        return shazzrahDone && geddonIdle && walked == 0;
    }
}

#endif  // _PLAYERBOT_MOLTENCOREDATA_H
