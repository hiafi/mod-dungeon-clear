/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#ifndef _PLAYERBOT_STOCKADEDATA_H
#define _PLAYERBOT_STOCKADEDATA_H

#include <cstdint>

// The Stockade (map 34), the rework: the instance contract DC reads, mirrored from
// mod-dungeon-bosses src/Stockade/StockadeRework.h (namespace StockadeRework). DC
// never includes that module, so every id below is a copy: change both together.
// Pure data, no engine types (t/TestStockade.cpp pins it). The reasoning is in
// StockadeEvents.cpp; distances are measured from the live spawns (acore_world
// .creature, 2026-12-06) after the build's revs (Bazil's three rows and Hamhock's
// two Insurgents deleted, Bruegal moved into his cell's main room).
namespace DcStockade
{
    constexpr std::uint32_t MAP_ID = 34;

    // The Finder start (areatrigger 101's target; no lfg_dungeon_template row) and
    // the Finder entries: normal 12, heroic 328 (both end on Bazil, 539 / 1139).
    constexpr float FINDER_X = 54.23f;
    constexpr float FINDER_Y = 0.28f;
    constexpr float FINDER_Z = -18.34f;
    constexpr float FINDER_O = 6.260f;
    constexpr std::uint32_t LFG_NORMAL = 12;
    constexpr std::uint32_t LFG_HEROIC = 328;

    // The bosses.
    constexpr std::uint32_t NPC_TARGORR = 1696;
    constexpr std::uint32_t NPC_KAM     = 1666;
    constexpr std::uint32_t NPC_HAMHOCK = 1717;
    constexpr std::uint32_t NPC_BAZIL   = 1716;   // summoned by the instance at Hamhock's death (no DB spawn)
    constexpr std::uint32_t NPC_DEXTREN = 1663;
    constexpr std::uint32_t NPC_BRUEGAL = 1720;   // the 30% rare: no encounter row
    // Bazil's companions, summoned with him at their stock spots (stock trash entries).
    constexpr std::uint32_t NPC_DEFIAS_INSURGENT = 1715;
    constexpr std::uint32_t NPC_DEFIAS_CONVICT   = 1711;

    // The build's friendly units: never a target (faction 35 or 495, not hostile to
    // either team, so DcTargeting's IsHostileTo gate drops them), never a gossip.
    constexpr std::uint32_t NPC_CAPTURED_GUARD = 301520;   // the bound hostages (faction 35, not selectable)
    constexpr std::uint32_t NPC_RESCUED_GUARD  = 301527;   // the door roster (faction 35, immune)
    constexpr std::uint32_t NPC_DIALOGUE_GUARD = 301528;   // the hard mode's opt-in gossip (heroic): a human's choice

    // Boss-state slots (InstanceScript::GetBossState). Slots 0 to 4 are also the
    // DungeonEncounter bits (normal 536-540, heroic 1135-1139 keep them); Bruegal's
    // slot 5 has no bit; slot 6 is the hard mode's kill.
    constexpr std::uint32_t SLOT_TARGORR = 0;
    constexpr std::uint32_t SLOT_KAM     = 1;
    constexpr std::uint32_t SLOT_HAMHOCK = 2;
    constexpr std::uint32_t SLOT_BAZIL   = 3;
    constexpr std::uint32_t SLOT_DEXTREN = 4;
    constexpr std::uint32_t SLOT_BRUEGAL = 5;
    constexpr std::uint32_t SLOT_STORM_THE_ROOM = 6;
    constexpr std::uint32_t BIT_BAZIL = SLOT_BAZIL;

    // Instance data (InstanceScript::GetData). Bruegal's saved roll: 0 unrolled,
    // 1 present, 2 absent; rolled once at the instance's first update.
    constexpr std::uint32_t DATA_BRUEGAL_ROLL = 30;
    constexpr std::uint32_t BRUEGAL_PRESENT   = 1;
    constexpr std::uint32_t BRUEGAL_ABSENT    = 2;
    // The hard mode's armed flag (Set only by the dialogue guard's gossip; DC never does).
    constexpr std::uint32_t DATA_HARD_MODE = 40;

    // The clear's order: the spec's kill order. The DBC bits (Targorr 0, Kam 1,
    // Hamhock 2, Bazil 3, Dextren 4) would take Kam before Dextren; the bits stay.
    // Bazil's arrival objective shares his key (an objective sorts before a boss at
    // the same key).
    constexpr std::int32_t ORDER_TARGORR = 1;
    constexpr std::int32_t ORDER_BRUEGAL = 2;
    constexpr std::int32_t ORDER_DEXTREN = 3;
    constexpr std::int32_t ORDER_KAM     = 4;
    constexpr std::int32_t ORDER_HAMHOCK = 5;
    constexpr std::int32_t ORDER_BAZIL   = 6;

    constexpr std::uint32_t EVENT_ROOM_AGGRO    = 1;
    constexpr std::uint32_t EVENT_BAZIL_ARRIVAL = 2;
    constexpr std::uint32_t OBJ_BAZIL_ARRIVAL   = 1;
    // The instance summons Bazil within one update of Hamhock's DONE (2 s after a
    // reload); a minute without him is a fault worth stopping on.
    constexpr std::uint32_t BAZIL_SPAWN_TIMEOUT_MS = 60000;

    struct Point
    {
        float x;
        float y;
        float z;
    };

    // Spawns [DB] (Bruegal's after D2's move; Bazil's the instance's summon spot,
    // his stock row 79124 deleted).
    constexpr Point TARGORR_SPAWN = { 159.582f, 1.253f, -25.606f };
    constexpr Point BRUEGAL_SPAWN = { 153.25f, 47.25f, -34.773f };
    constexpr Point DEXTREN_SPAWN = { 166.789f, 134.787f, -33.940f };
    constexpr Point KAM_SPAWN     = { 142.644f, -71.854f, -34.856f };
    constexpr Point HAMHOCK_SPAWN = { 105.523f, -105.795f, -35.106f };
    constexpr Point BAZIL_SPAWN   = { 89.552f, -136.922f, -33.940f };
    constexpr Point INSURGENT_SPOT = { 91.795f, -126.047f, -33.940f };   // Bazil's companions (stock spots)
    constexpr Point CONVICT_SPOT   = { 95.368f, -128.729f, -33.940f };

    // Hamhock's hall (round, r 14.5 to 16.5, no pillars): Hamhock's arena and, from
    // the pull, Bazil's (user ruling #20: he runs out of his chamber through the door
    // at (97.5, -121.2) and fights at the hall's center).
    constexpr Point HALL_CENTER = { 105.1f, -106.1f, -35.19f };
    constexpr float HALL_RADIUS = 16.5f;
    constexpr Point BAZIL_DOOR  = { 97.5f, -121.2f, -33.94f };

    // Bazil's arrival: the party waits for his summon at the hall's center, 34.3yd
    // from him (his detection is 12yd) and 23.9 / 24.6yd from his companions.
    constexpr float BAZIL_ARRIVAL_RADIUS = 6.0f;

    // Every boss here notices at 12yd and neither calls nor answers assistance
    // (flags_extra 0x06000000 and the scripts' NoAssist every tick).
    constexpr float BOSS_DETECTION = 12.0f;

    // Room pre-clears (RoomAggroRegistry). Each pull-out sits under the closest the
    // room's units ever come to their boss (spawn distance less wander), so all of
    // them are dragged out before him (the advanced pull a pull-out forces).
    //   Targorr: the Prisoner 79086 (6.3yd, wander 5: 1.3 at the closest), the
    //     Captive 79081 (6.4, wander 5) and the Captive 79062 by the door (19.4,
    //     wander 5). The corridor's Prisoner 79056 (28.6) is the walk in.
    constexpr float TARGORR_ROOM_RADIUS  = 25.0f;
    constexpr float TARGORR_ROOM_PULLOUT = 1.0f;
    //   Bruegal (from F-1c's spawn): the cell's Inmate 79082 (8.7), Prisoner 79083
    //     (8.5, wander 5: 3.5), Inmate 79091 in the old pocket (9.8) and Captive 79060
    //     outside the cell door (23.0). The radius stays under Inmate 79058 (24.7).
    //     The Y band keeps the cells north of the wall (Inmate 79094, y 54, wander 5)
    //     out: they are other rooms.
    constexpr float BRUEGAL_ROOM_RADIUS  = 23.8f;
    constexpr float BRUEGAL_ROOM_PULLOUT = 1.0f;
    constexpr float BRUEGAL_ROOM_MIN_Y   = 34.8f;
    constexpr float BRUEGAL_ROOM_MAX_Y   = 51.7f;
    //   Dextren: his chamber's four Inmates and Prisoner (6.9 to 13.3yd from him) and
    //     the west hall in front of it (Inmate 79108 on the bodies' spot, the Captives
    //     79107 and 79102 and the Inmate 79104, wander 5), measured from the chamber
    //     door: the fight's arena is the chamber and the hall (D3). Out: the cells off
    //     the hall's other doors (Inmates 79106 30.8yd, 79103 31.0).
    constexpr Point DEXTREN_ROOM_CENTER  = { 160.8f, 122.5f, -33.94f };
    constexpr float DEXTREN_ROOM_RADIUS  = 29.5f;
    constexpr float DEXTREN_ROOM_PULLOUT = 6.0f;
    //   Kam: the Insurgent 79085 (7.7, wander 5: 2.7), the Inmates 79100 and 79097
    //     (9.1 / 10.4, wander 5) and the Convict 79075 outside his door (18.0,
    //     wander 5). The Y band keeps the cells north of his room out (Convicts
    //     79089 and 79078, y -52 / -48).
    constexpr float KAM_ROOM_RADIUS  = 24.0f;
    constexpr float KAM_ROOM_PULLOUT = 2.0f;
    constexpr float KAM_ROOM_MIN_Y   = -85.0f;
    constexpr float KAM_ROOM_MAX_Y   = -58.0f;
    //   Hamhock's hall (Hamhock, then Bazil, fight there): the units at its doors and
    //     in its two dead-end arms, measured from the hall's center: the Inmate 79084
    //     at the wing door (21.9, wander 5), the north-east arm's Convict 79120 (23.8)
    //     and Insurgent 79121 (32.4), the south-west arm's Inmate 79076 (25.2, wander
    //     5) and Insurgent 79037 (32.3, wander 5). A level 24 player at the arena's
    //     edge stands inside their reach (19 to 20yd). Out: the arms' far ends
    //     (79122 39.0, 79039 41.0, 79071 41.3, 79123 41.5) and Kam's wing.
    constexpr float HALL_ROOM_RADIUS = 33.0f;
    //   Nothing stands within 12yd of Hamhock (his two Insurgents are deleted).
    constexpr float HAMHOCK_ROOM_PULLOUT = 10.0f;
    //   Bazil: the same hall, and his companions in the chamber (10.0 / 11.1yd from
    //     him, static; 24.6 / 23.9 from the hall's center) dragged out before him.
    constexpr float BAZIL_ROOM_PULLOUT = 9.0f;

    // Pull gathers (DcPullGather) for the two hall fights. CLEAR1 (tr-20261207-105915-2):
    // the generic 20yd regroup read "met" with the party in the wing corridor 18 to 34yd
    // from the hall's center, and the tank fought Hamhock alone. The gather parks the tank
    // just outside the boss's aggro sphere (13yd notice at 24 vs 25, plus both reaches and
    // the margins: about 22yd, the glide stops at about 23yd) and holds until every bot is
    // within GATHER_RADIUS of it, so the party walks in on the tank's heels. Hamhock: the
    // tank stands at the wing door's corridor mouth (the hallway spot is 22.5yd from him),
    // the party 18 to 28yd out, all outside his 13yd. Bazil: the tank stands in the hall
    // on the line to his door (the hall's center is 34.3yd from him), so the party is in
    // his fight's hall before he is tagged. Nothing else stands within 5yd of either spot
    // once the hall's room pre-clear is done.
    constexpr float GATHER_RADIUS = 5.0f;
    constexpr std::uint32_t GATHER_TIMEOUT_MS = 15000;
    constexpr float GATHER_STANDOFF_BUFFER = 3.0f;
}

#endif  // _PLAYERBOT_STOCKADEDATA_H
