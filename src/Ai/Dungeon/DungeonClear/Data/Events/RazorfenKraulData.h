/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#ifndef _PLAYERBOT_RAZORFENKRAULDATA_H
#define _PLAYERBOT_RAZORFENKRAULDATA_H

#include <cstdint>

// Razorfen Kraul (map 47), the rework: the instance contract DC reads, mirrored
// from mod-dungeon-bosses src/RazorfenKraul/RazorfenKraulRework.h (namespace
// RazorfenKraulRework). DC never includes that module, so every id below is a
// copy: change both together. Pure data, no engine types (t/TestRazorfenKraul.cpp
// pins it). The reasoning is in RazorfenKraulEvents.cpp; spawns and distances are
// measured from the live world (acore_world.creature, 2026-12-10) and the build's
// revs (Roogug and Aggem moved onto the trunk, the room hides, the Tainted Blood's
// new spawn).
//
// One Finder entry (16, heroic 335, both ending on Charlga) and two run wings on
// one connected map: the main route, `rfk` (Roogug, Jargba, Aggem, Ramtusk,
// Halmgar when up, the ward door, Agathelos, the Blind Hunter when up, Charlga),
// and the lower caves, `rfk-lower` (the Tainted Blood only, a there-and-back
// branch off the trunk).
namespace DcRazorfenKraul
{
    constexpr std::uint32_t MAP_ID = 47;

    // The test runner's levels (HANDOFF s7 #18 A: the bosses' level 27, was 30;
    // heroic at the classic cap).
    constexpr std::uint32_t RUN_LEVEL = 27;
    constexpr std::uint32_t HEROIC_LEVEL = 60;

    // The Finder entries (RazorfenKraulRework.h kLfgNormal / kLfgHeroic): the main
    // route's. The lower caves have no Finder entry.
    constexpr std::uint32_t LFG_NORMAL = 16;
    constexpr std::uint32_t LFG_HEROIC = 335;

    struct Point
    {
        float x;
        float y;
        float z;
    };

    struct Start
    {
        float x;
        float y;
        float z;
        float o;
    };

    // Both rows land at the zone-in (area trigger 244's target, the Finder start).
    constexpr Start ZONE_IN = { 1943.00f, 1544.63f, 82.00f, 1.38f };

    // The bosses (stock entries; the rework scripts them). Heroic keeps the normal
    // entries (difficulty_entry swaps the template, not GetEntry()).
    constexpr std::uint32_t NPC_ROOGUG = 6168;
    constexpr std::uint32_t NPC_AGGEM = 4424;
    constexpr std::uint32_t NPC_JARGBA = 4428;
    constexpr std::uint32_t NPC_RAMTUSK = 4420;
    constexpr std::uint32_t NPC_CHARLGA = 4421;
    constexpr std::uint32_t NPC_AGATHELOS = 4422;
    constexpr std::uint32_t NPC_HALMGAR = 4842;          // the 30% rare: no encounter row
    constexpr std::uint32_t NPC_BLIND_HUNTER = 4425;     // the 30% rare: no encounter row
    constexpr std::uint32_t NPC_TAINTED_BLOOD = 301898;  // the mini boss in the lower caves: no encounter row
    // The ward door's keepers (stock trash): the door opens once none lives within
    // 50 yd of it, and only then does Agathelos walk.
    constexpr std::uint32_t NPC_WARD_KEEPER = 4625;
    // The rest of the hall in front of the door (stock trash), cleared with the
    // keepers before the wait.
    constexpr std::uint32_t NPC_WARD_GUARDIAN = 4427;
    constexpr std::uint32_t NPC_DEATHS_HEAD_SEER = 4519;
    constexpr std::uint32_t NPC_KRAUL_BAT = 4538;
    constexpr std::uint32_t NPC_GREATER_KRAUL_BAT = 4539;
    // Willix the Importer: his defense is a human's choice (quest NPC, faction 69);
    // no step here talks to him.
    constexpr std::uint32_t NPC_WILLIX = 4508;

    // The ward door (GO 21099, spawn 35698): lock 85, its stock SmartAI opens it
    // and sends Agathelos SetData(1, 0) once no Ward Keeper lives within 50 yd.
    // The only door-type object on the map.
    constexpr std::uint32_t GO_WARD_DOOR = 21099;

    // Boss-state slots (InstanceScript::GetBossState). Slots 0 to 5 are also the
    // DungeonEncounter bits (normal 438-441, 443, 883; heroic 1164-1169 keep them);
    // the rares' 6 and 7 and the mini boss's 8 have none; 9 is the hard mode's kill
    // (bots never).
    constexpr std::uint32_t SLOT_ROOGUG = 0;
    constexpr std::uint32_t SLOT_AGGEM = 1;
    constexpr std::uint32_t SLOT_JARGBA = 2;
    constexpr std::uint32_t SLOT_RAMTUSK = 3;
    constexpr std::uint32_t SLOT_CHARLGA = 4;
    constexpr std::uint32_t SLOT_AGATHELOS = 5;
    constexpr std::uint32_t SLOT_HALMGAR = 6;
    constexpr std::uint32_t SLOT_BLIND_HUNTER = 7;
    constexpr std::uint32_t SLOT_TAINTED_BLOOD = 8;
    constexpr std::uint32_t SLOT_OUR_NEW_ALLIES = 9;

    // The main route's DungeonEncounter bits (the run wing mask): slots 0 to 5.
    constexpr std::uint32_t MAIN_ENCOUNTER_MASK = 0x3Fu;

    // Instance data (RazorfenKraulRework.h RazorfenKraulData).
    constexpr std::uint32_t DATA_HARD_MODE = 100;        // armed only by a human's vial; never read to act
    constexpr std::uint32_t DATA_HALMGAR_ROLL = 110;     // the rare's saved roll: 0 unrolled, 1 present, 2 absent
    constexpr std::uint32_t DATA_HUNTER_ROLL = 111;
    constexpr std::uint32_t RARE_ABSENT = 2;             // DungeonKit::Roll::Absent
    constexpr std::uint32_t DATA_AGATHELOS_WALK = 120;   // 0 penned, 1 walking, 2 at his stop (forward only, saved)
    constexpr std::uint32_t WALK_PENNED = 0;
    constexpr std::uint32_t WALK_WALKING = 1;
    constexpr std::uint32_t WALK_AT_STOP = 2;
    constexpr std::uint32_t DATA_WILLIX_DEFENSE = 130;   // Q's defense state: DC never starts it

    // Our New Allies (D8H, Charlga's heroic hard mode, slot 9; D8H's DC contract).
    // Bots never arm it: the trigger vial refuses a bot user and DC has no item step
    // on this map (a bot that loots the vial keeps it unused). Without a human's
    // vial Charlga runs her plain heroic. On a pull a human armed, the bots fight
    // the Risen Death's Heads (kill order through the boss module's ForUnit ranks
    // 4/3/2) and the Plagued Abominations (the tank picks them up) through
    // mod-boss-mechanics' descriptor, and never drink a tainted pool (D8's
    // human-only Soak, tag 833). No step here drives them; the ids are named for
    // the logs and the pin. The plague patch stalker is never a target.
    constexpr std::uint32_t ITEM_TRIGGER_VIAL = 70920;      // never used by DC
    constexpr std::uint32_t NPC_RISEN_DEATHS_HEAD = 301894;
    constexpr std::uint32_t NPC_PLAGUED_ABOMINATION = 301895;
    constexpr std::uint32_t NPC_PLAGUE_PATCH_STALKER = 301897;

    // Spawns and spots (RazorfenKraulRework.h; [DB] exact unless marked).
    constexpr Point ROOGUG_SPOT = { 2018.5f, 1508.9f, 78.62f };         // D1's move onto the trunk (D1's rev z)
    constexpr Point AGGEM_SPOT = { 2170.9f, 1543.5f, 71.3f };           // D3's move onto the trunk [navmesh]
    constexpr Point JARGBA_SPOT = { 2146.43f, 1411.24f, 73.9538f };     // guid 87400
    constexpr Point RAMTUSK_SPOT = { 2203.13f, 1640.05f, 85.9022f };    // guid 87386
    constexpr Point HALMGAR_SPOT = { 2118.58f, 1695.32f, 80.3316f };    // guid 1975863
    constexpr Point AGATHELOS_PEN = { 1994.4f, 1976.44f, 63.292f };     // guid 87486, behind the ward door
    constexpr Point AGATHELOS_STOP = { 2081.0f, 1995.0f, 64.0f };       // his walk's end, the hall's center
    constexpr Point BLIND_HUNTER_SPOT = { 2200.76f, 1978.19f, 56.7228f };  // guid 87485
    constexpr Point CHARLGA_SPOT = { 2190.4f, 1864.29f, 79.1389f };     // guid 87487, the platform
    constexpr Point CHARLGA_RAMP_FOOT = { 2188.5f, 1901.5f, 71.3f };    // [navmesh]
    constexpr Point TAINTED_BLOOD_SPOT = { 2038.2f, 1740.6f, 60.4f };   // D9's spawn 3018980 [navmesh]
    constexpr Point WARD_DOOR = { 2060.41f, 2015.70f, 62.38f };
    // The stock spots of the two moved bosses (never an anchor).
    constexpr Point ROOGUG_STOCK_SPAWN = { 2142.99f, 1581.57f, 80.3842f };
    constexpr Point AGGEM_STOCK_SPAWN = { 2082.31f, 1463.54f, 73.1789f };

    // The ward door wait (HANDOFF s3.12, F3, D6's contract). The party holds south
    // of the hall's mouth on the walk in from Halmgar, 30.4 yd straight short of the
    // stop and outside Agathelos's 20 yd notice, until he reports AtStop. Before the
    // hold the hall in front of the door is cleared: the Seer, the two Ward
    // Guardians and the bats 13 to 26 yd from the stop, then the two keepers 22.0 /
    // 23.5 yd from it (7.9 / 9.0 yd from the door); their deaths open the door.
    // CLEAR1 (2026-12-12): moved off the old spot (2080.5, 1968.5), the south foot of
    // a mound (x 2077-2085, y 1968-1972, meshed top z 66.2-67.0, ringed by holes)
    // the walk back from the hall crossed; the tank wedged on its north face 5-6 yd
    // short and the event never started (tr-20261212-211606-1). The new spot is
    // flat open floor east of the mound and south of the pillar lane (x 2086-2090,
    // y 1972-1982) [navmesh, B0 dump at 0.5 yd: poly z 65.49, z 64.96-65.91 within
    // 3 yd, every cell within 4 yd meshed, nearest hole or wall 5.9 yd; the straight
    // lines to the stop and from the trunk are on the mesh, the stop's passes 1.5 yd
    // east of the mound and its north face].
    constexpr Point WARD_HOLD = { 2090.0f, 1966.0f, 65.5f };
    constexpr float WARD_HOLD_RADIUS = 4.0f;
    constexpr float WARD_ARRIVE_RADIUS = 5.0f;
    constexpr float WARD_SETTLE_RADIUS = WARD_ARRIVE_RADIUS + 1.0f;   // the leading MoveTo: a yard outside (RB-83)
    constexpr float WARD_CLEAR_RADIUS = 26.0f;   // 2D round the stop
    constexpr float WARD_CLEAR_ZBAND = 5.0f;     // the hall floor, z 62.5 to 67
    // F-1b (R-1-FW m-3): the hold itself is cleared first. The circle round the
    // stop misses the bats at the mouth: the Kraul Bats 87459 (12.4 yd from the
    // hold, wander 3) and 87464 (2.2, wander 3) and the Greater Kraul Bat 87462
    // (22.5, wander 3), 30 to 50 yd from the stop; level 26, so each notices a
    // level 27 party at 19 yd. 27 yd takes in 87462 at the far end of its wander;
    // the Kraul Bat 87461 (27.7, wander 3) is past a held party's reach (distances
    // from the CLEAR1 hold).
    constexpr float WARD_HOLD_CLEAR_RADIUS = 27.0f;   // 2D round the hold, the same z band
    // The keeper backstop's search, from the bot (FindNearestCreature). CLEAR1
    // (2026-12-12): 40 -> 60. From the hold the keepers 87482 / 87481 stand
    // 50.2 / 53.5 yd off, so at 40 the gate found none and passed over two live
    // keepers whenever the step ran from the hold (a rewind or a re-entry). Only
    // the two Ward Keepers spawn on map 47, so the wider scan cannot pick a wrong one.
    constexpr float WARD_KEEPER_SEARCH = 60.0f;
    // The walk: the door's SmartAI ticks every 5 s; the pen to the stop is 94 yd
    // at his run speed (about 15 s). F-1b (R-1-FW m-2): a walk that never arrives
    // is the instance's to end (F-1a: it places him at the stop and reports AtStop
    // once the walk has run too long), so this wait outlasts the tick, the walk
    // and that fallback with room to spare; only a fallback that never fires stalls.
    constexpr std::uint32_t WARD_WAIT_TIMEOUT_MS = 150000;

    // The clear's order (keys on one scale; the wing filter runs after the sort).
    // The route in fight order (NAVMESH s8: 181, 178, 144, 118, 142, 352, 147,
    // 139 yd); the lower caves last on the scale, alone in their own wing.
    constexpr std::int32_t ORDER_ROOGUG = 1;
    constexpr std::int32_t ORDER_JARGBA = 2;
    constexpr std::int32_t ORDER_AGGEM = 3;
    constexpr std::int32_t ORDER_RAMTUSK = 4;
    constexpr std::int32_t ORDER_HALMGAR = 5;
    constexpr std::int32_t ORDER_AGATHELOS = 6;   // the ward door objective shares it (sorts first)
    constexpr std::int32_t ORDER_BLIND_HUNTER = 7;
    constexpr std::int32_t ORDER_CHARLGA = 8;
    constexpr std::int32_t ORDER_TAINTED_BLOOD = 9;

    // Events and objectives.
    constexpr std::uint32_t EVENT_ROOM_AGGRO = 1;
    constexpr std::uint32_t EVENT_WARD_DOOR = 2;
    constexpr std::uint32_t OBJ_WARD_DOOR = 1;

    // Room pre-clears (RoomAggroRegistry). No boss here calls or answers
    // assistance (NoAssist every tick; detection 20 yd at level 27), so the rows
    // are the units each boss report names for a clear before its pull, measured
    // from the live spawns. A pull-out sits under the closest a row's units come to
    // the boss (spawn distance less wander), so they are dragged out first (the
    // advanced pull a pull-out forces); what stands inside it comes with the boss.
    //   Roogug (D1, s7 #16 A): the trunk pack the hides leave, the Warrior 87291
    //     (25.8 yd) and Quilguard 87284 (26.3) with their pack-mates the Handler
    //     87288 (28.6, wander 3) and Quilguard 87285 (32.0); the Defender 87359
    //     (39.3, 10.8 yd down) and the Warrior 87290 (41.9) are out.
    constexpr float ROOGUG_ROOM_RADIUS = 33.0f;
    constexpr float ROOGUG_ROOM_PULLOUT = 20.0f;
    //   Jargba (D2): the Acolyte 87401 (6.5), the Groundshakers 87405 (9.0), 87403
    //     (20.4) and 87402 (39.5), the Totemic 87399 (20.0), the Defenders 87397,
    //     87398 and 87396 (33.8 to 42.1, 10 yd down) and the Rotting Agam'ar 84369
    //     (36.1, a patrol); the Dustweaver 87404 (51.9) is out.
    constexpr float JARGBA_ROOM_RADIUS = 44.0f;
    constexpr float JARGBA_ROOM_PULLOUT = 5.0f;
    //   Aggem (D3): the pack before him, the Defender 87355 (26.2, wander 2) and the
    //     Champions 87411 and 87412 (28.0 / 28.7); the Defenders 87368 and 87367
    //     (37.4 / 38.2, 4 yd down) are out. The four within 21 yd are hidden.
    constexpr float AGGEM_ROOM_RADIUS = 30.0f;
    constexpr float AGGEM_ROOM_PULLOUT = 23.0f;
    //   Ramtusk (D4): the room's Totemic 87382 (26.1), Earthbreakers 87385 and
    //     87384 (27.1 / 34.8), Sages 87381 and 87389 (28.9 / 39.0, wander 2) and
    //     Champions 87356 and 87383 (43.9 / 44.2), all 4 to 6 yd below his dais;
    //     the Spearhides (5 yd) are his band and come with him; the Totemic 87378
    //     (48.4) is out.
    constexpr float RAMTUSK_ROOM_RADIUS = 45.0f;
    constexpr float RAMTUSK_ROOM_PULLOUT = 20.0f;
    //   Halmgar (the rare): his arena's Earthbreaker 87331 (13.3), Stalker 87421
    //     (15.6) and Sage 87414 (16.6, wander 1); the Earthbreaker 87327 at 2.2 yd
    //     comes with him. Nothing else within 36 yd on his floor.
    constexpr float HALMGAR_ROOM_RADIUS = 20.0f;
    constexpr float HALMGAR_ROOM_PULLOUT = 10.0f;
    //   The Blind Hunter (the rare): the Kraul Bat 87470 (12.4, wander 3); the next
    //     bats are 42 yd off.
    constexpr float BLIND_HUNTER_ROOM_RADIUS = 20.0f;
    constexpr float BLIND_HUNTER_ROOM_PULLOUT = 8.0f;
    //   Charlga (D8): measured from the ramp foot, where she is fought. Her hall
    //     holds nothing; the two Stalkers 87489 and 87488 on its approach (32.9 /
    //     40.0 yd from the foot, 64 / 73 yd from her) are cleared; the lower cave's
    //     priests and wardens under the platform (41 yd and out, 13 to 22 yd down,
    //     1,500 yd on foot) are not. No pull-out: they stand far past her sphere.
    //     The Y band keeps the lower cave out: the priest 87457 (y 1862.4, wander
    //     2) reaches 39.3 yd of the foot through the floor; everything under the
    //     platform stands at y 1864.4 or less, the approach at y 1918 and more.
    constexpr float CHARLGA_ROOM_RADIUS = 40.5f;
    constexpr float CHARLGA_ROOM_MIN_Y = 1880.0f;
    constexpr float CHARLGA_ROOM_MAX_Y = 1960.0f;
    //   The Tainted Blood (D9): the approach's Raging Agam'ar 87427 (21.5, wander
    //     3) and 87320 (31.3, wander 3) and the Agam'ar 87423 (26.1, wander 3); the
    //     upper tier 16 yd up (32.2 yd and out) is not his room. The Raging Agam'ar
    //     87319 and the Blood of Agamaggan 87429 are hidden.
    constexpr float TAINTED_BLOOD_ROOM_RADIUS = 31.8f;
    constexpr float TAINTED_BLOOD_ROOM_PULLOUT = 18.0f;
}

#endif  // _PLAYERBOT_RAZORFENKRAULDATA_H
