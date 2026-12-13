/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#ifndef _PLAYERBOT_RAZORFENDOWNSDATA_H
#define _PLAYERBOT_RAZORFENDOWNSDATA_H

#include <cstdint>

// Razorfen Downs (map 129), the rework: the instance contract DC reads, mirrored
// from mod-dungeon-bosses src/RazorfenDowns/RazorfenDownsRework.h (namespace
// RazorfenDownsRework) and the boss reports' DC contracts. DC never includes that
// module, so every id below is a copy: change both together. Pure data, no engine
// types (t/TestRazorfenDowns.cpp pins it). The reasoning is in
// RazorfenDownsEvents.cpp; spawns and distances are measured from the live world
// (acore_world.creature, SELECT 2026-12-13) with the build's S0 rev applied by hand
// (the hidden neighbors, Belnistrasz at the channel point, Malcin at the mound's
// foot), and on the B0 navmesh (.agents/plans/razorfen-downs-build/navmesh/).
//
// One Finder entry (20, heroic 337, both ending on Amnennar) and one run, the route
// (HANDOFF s3.12): the Idol, the gong and Tuten'kash, Mordresh, Glutton, Ragglesnout
// when up, Amnennar.
namespace DcRazorfenDowns
{
    constexpr std::uint32_t MAP_ID = 129;

    // The test runner's levels (FF flag 18: the row stays 40 against the level 37
    // bosses; the clear-tune session may lower it; heroic at the classic cap, H).
    constexpr std::uint32_t RUN_LEVEL = 40;
    constexpr std::uint32_t HEROIC_LEVEL = 60;

    // The Finder entries (RazorfenDownsRework.h kLfgNormal / kLfgHeroic).
    constexpr std::uint32_t LFG_NORMAL = 20;
    constexpr std::uint32_t LFG_HEROIC = 337;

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

    // The zone-in (area trigger 442's target, the Finder start).
    constexpr Start ZONE_IN = { 2592.55f, 1107.5f, 51.29f, 4.74f };

    // The bosses (stock entries; the rework scripts them). Heroic keeps the normal
    // entries (difficulty_entry swaps the template, not GetEntry()).
    constexpr std::uint32_t NPC_TUTENKASH = 7355;    // the gong's summon (no DB spawn)
    constexpr std::uint32_t NPC_PLAGUEMAW = 7356;    // the Idol's last summon (no DB spawn); credits encounter 1179
    constexpr std::uint32_t NPC_MORDRESH = 7357;
    constexpr std::uint32_t NPC_GLUTTON = 8567;
    constexpr std::uint32_t NPC_RAGGLESNOUT = 7354;  // the 30% rare: no slot, no encounter row
    constexpr std::uint32_t NPC_AMNENNAR = 7358;
    // Belnistrasz (faction 35, friendly): the Idol's controller at the channel
    // point; his gossip starts the ritual. Never a target.
    constexpr std::uint32_t NPC_BELNISTRASZ = 8516;
    // Ambassador Malcin (faction 152; S0 re-spawns him with spawnMask 3): trash at the foot
    // of Mordresh's mound, cleared before Mordresh (HANDOFF s3.12, S0, D3).
    constexpr std::uint32_t NPC_MALCIN = 12865;
    // The gong's summon group (the S0 rev: four Fiends and two Reavers at the web,
    // zoned into combat at the ring).
    constexpr std::uint32_t NPC_TOMB_FIEND = 7349;
    constexpr std::uint32_t NPC_TOMB_REAVER = 7351;

    // The gong (GO 148917, guid 32045): its stock SmartAI row 0 (kept, one ring)
    // summons the group on use while GetData(148917) == 0.
    constexpr std::uint32_t GO_GONG = 148917;
    // The Coldbringer's Phylactery (D6H, heroic only): The Long Cold is a human's
    // choice. Its script refuses a bot and no step here is on it.
    constexpr std::uint32_t GO_COLDBRINGERS_PHYLACTERY = 301590;

    // Boss-state slots (InstanceScript::GetBossState), in DungeonEncounter bit order
    // (normal 434-437 and 1179; heroic 1180-1184 keep the bits). Ragglesnout has
    // none.
    constexpr std::uint32_t SLOT_TUTENKASH = 0;
    constexpr std::uint32_t SLOT_MORDRESH = 1;
    constexpr std::uint32_t SLOT_GLUTTON = 2;
    constexpr std::uint32_t SLOT_AMNENNAR = 3;
    constexpr std::uint32_t SLOT_IDOL = 4;
    constexpr std::uint32_t BOSS_COUNT = 5;

    // The run's DungeonEncounter bits: slots 0 to 4.
    constexpr std::uint32_t ENCOUNTER_MASK = 0x1Fu;

    // EncounterState values (InstanceScript.h).
    constexpr std::uint32_t STATE_NOT_STARTED = 0;
    constexpr std::uint32_t STATE_IN_PROGRESS = 1;
    constexpr std::uint32_t STATE_FAIL = 2;
    constexpr std::uint32_t STATE_DONE = 3;

    // Instance data (RazorfenDownsRework.h RazorfenDownsData).
    // The gong phase (stock id, one ring): 0 not rung, 1 rung (Tuten'kash is up),
    // 3 DONE (he is dead). A reload while not DONE reads 0 (his summon is gone).
    constexpr std::uint32_t DATA_GONG = 148917;
    constexpr std::uint32_t GONG_NOT_RUNG = 0;
    constexpr std::uint32_t GONG_RUNG = 1;
    constexpr std::uint32_t GONG_DONE = 3;
    constexpr std::uint32_t DATA_LONG_COLD_ARMED = 100;   // armed only by a human's Phylactery; never read to act
    constexpr std::uint32_t DATA_RAGGLESNOUT_ROLL = 101;  // saved: 0 unrolled, 1 present, 2 absent
    constexpr std::uint32_t RARE_PRESENT = 1;             // DungeonKit::Roll::Present
    constexpr std::uint32_t RARE_ABSENT = 2;              // DungeonKit::Roll::Absent
    constexpr std::uint32_t DATA_IDOL_STATE = 102;        // slot 4's state (read only)
    constexpr std::uint32_t DATA_RAGGLESNOUT_KILLED = 106;   // 1 once he died this lockout (saved)

    // The Idol's start (D1): Belnistrasz's gossip menu and the "Begin the ritual."
    // option, selected by its action (GOSSIP_ACTION_INFO_DEF + 1).
    constexpr std::uint32_t GOSSIP_MENU_RITUAL = 5300066;
    constexpr std::uint32_t GOSSIP_ACTION_BEGIN = 1001;

    // Spawns and spots ([DB] exact unless marked).
    constexpr Point CHANNEL_POINT = { 2575.6f, 950.1f, 52.8f };      // Belnistrasz, the S0 rev (guid 87171)
    constexpr Point GONG = { 2552.44f, 856.98f, 51.49f };            // guid 32045
    constexpr Point WEB_FIGHT_SPOT = { 2543.0f, 909.0f, 46.3f };     // Tuten'kash's summon spot (S0 rev) [navmesh]
    constexpr Point MORDRESH_SPAWN = { 2466.62f, 671.44f, 63.47f };  // guid 87187, on his mound
    constexpr Point MORDRESH_FOOT = { 2472.7f, 686.6f, 55.3f };      // the fight spot at the foot [navmesh]
    constexpr Point MALCIN_SPOT = { 2451.8f, 700.2f, 55.4f };        // guid 13987, the S0 rev
    constexpr Point GLUTTON_SPAWN = { 2468.71f, 1006.83f, 23.76f };  // guid 87242 (he stands; S0 cut his path)
    constexpr Point RAGGLESNOUT_SPAWN = { 2364.75f, 904.52f, 28.77f };  // guid 247108
    constexpr Point AMNENNAR_SPAWN = { 2403.37f, 960.93f, 55.14f };  // guid 87209
    constexpr Point PHYLACTERY = { 2349.2146f, 962.0936f, 42.3216f };   // guid 3015900, heroic only

    // The Idol room (RazorfenDownsRework.h IdolArena(): D1's room-clear check counts
    // every living hostile non-critter creature in this box, 45 yd round
    // Belnistrasz).
    constexpr float IDOL_ROOM_MIN_X = 2553.8f;
    constexpr float IDOL_ROOM_MAX_X = 2603.2f;
    constexpr float IDOL_ROOM_MIN_Y = 930.8f;
    constexpr float IDOL_ROOM_MAX_Y = 977.8f;
    constexpr float IDOL_ROOM_MIN_Z = 49.7f;
    constexpr float IDOL_ROOM_MAX_Z = 63.2f;

    // The ritual (event 3). The party settles on the channel point (flat floor:
    // the mesh reads z 52.6 to 53.9 within 6 yd and has floor all round it, so the
    // arrive ring is reachable from every side, NAVMESH 5.1 clearance 9.9), clears
    // the room, talks to Belnistrasz there and holds within the ring until the
    // Idol's slot reads DONE. The hold sits inside the arrive ring (RB-138); the
    // settle ring a yard outside it (RB-83).
    constexpr float IDOL_ARRIVE_RADIUS = 5.0f;
    constexpr float IDOL_SETTLE_RADIUS = IDOL_ARRIVE_RADIUS + 1.0f;
    constexpr float IDOL_HOLD_RADIUS = 5.0f;
    // The room clear: 30 yd round the channel point, z 52.8 +- 6. The room's twelve
    // hostile stock units stand 4.3 to 22.8 yd out (wander 1 at most) at z 50.8 to
    // 54.4; the nearest hostile outside the room, the Quilguard 31962 and the
    // Reaver 31963 in the next cave, 41.7 yd. Every point of the room box is
    // within 39.1 yd (its far corner), and no unit stands in the box past 22.8 yd.
    constexpr float IDOL_CLEAR_RADIUS = 30.0f;
    constexpr float IDOL_CLEAR_ZBAND = 6.0f;
    // After the gossip: the start is refused while the room holds a hostile (D1
    // says group 17 and logs "start-refused"); a short wait before the hold reads
    // the slot keeps a refusal from re-running the clear and the gossip every tick.
    constexpr std::uint32_t IDOL_START_SETTLE_MS = 3000;
    // Four waves 20 s apart, Plaguemaw at 80 s, about 80 s of him (D1's rule 20):
    // the hold outlasts a slow ritual with room to spare.
    constexpr std::uint32_t IDOL_RITUAL_TIMEOUT_MS = 600000;

    // The gong (event 1): a travel objective on its platform (flat to 4 yd: the mesh
    // reads z 51.6 to 52.6), the platform's pack cleared (the Quilguard 42701 2.3
    // yd from the gong, the Necromancer 42702 5.7, the Reaver 42718 6.6 and the
    // Quilguard 42717 14.9, z 50.0 to 51.6; the next hostiles stand 23.9 yd out,
    // 3.6 yd down), then one ring.
    constexpr float GONG_ARRIVE_RADIUS = 4.0f;
    constexpr float GONG_SETTLE_RADIUS = GONG_ARRIVE_RADIUS + 1.0f;
    constexpr float GONG_CLEAR_RADIUS = 16.0f;
    constexpr float GONG_CLEAR_ZBAND = 3.0f;
    constexpr float GONG_USE_SEARCH = 10.0f;

    // Tuten'kash (event 2): he waits at the web fight spot (52.8 yd from the gong)
    // with detection 12 (D2). Once the ring has summoned him the party walks onto
    // his spot so he notices them. The mesh has floor all round it out to 4 yd.
    constexpr float WEB_APPROACH_RADIUS = 6.0f;
    // The summon is a TempSummon (no spawn id), seen only by a grid search: from
    // the gong (52.8 yd) and anywhere on the way down.
    constexpr float TUTENKASH_SCAN = 100.0f;

    // The clear's order (keys on one scale), the route (NAVMESH s2: 175, 180, 59,
    // 304, 433 (by Belnistrasz's empty hall), 193, 490 yd).
    constexpr std::int32_t ORDER_IDOL = 1;
    constexpr std::int32_t ORDER_TUTENKASH = 2;   // the gong objective shares it (sorts first)
    constexpr std::int32_t ORDER_MORDRESH = 3;
    constexpr std::int32_t ORDER_GLUTTON = 4;
    constexpr std::int32_t ORDER_RAGGLESNOUT = 5;
    constexpr std::int32_t ORDER_AMNENNAR = 6;

    // Events and objectives.
    constexpr std::uint32_t EVENT_GONG = 1;
    constexpr std::uint32_t EVENT_APPROACH_TUTENKASH = 2;
    constexpr std::uint32_t EVENT_RITUAL = 3;
    constexpr std::uint32_t EVENT_ROOM_AGGRO = 4;
    constexpr std::uint32_t OBJ_IDOL = 1;
    constexpr std::uint32_t OBJ_GONG = 2;

    // Room pre-clears (RoomAggroRegistry; radius from the live boss). No boss here
    // calls or answers assistance (NoAssist every tick), so the rows are the units
    // the boss reports name for a clear before the pull, measured from the live
    // spawns with the S0 rev's hides. A pull-out sits under the nearest kept unit,
    // so each is dragged out first (the advanced pull a pull-out forces).
    //   Mordresh (S0, D3): Ambassador Malcin alone (whitelisted), 32.4 yd from him
    //     on the mound (24.9 from the foot). His flock is his own summons (never
    //     room trash); his 22 stock skeletons are hidden.
    constexpr float MORDRESH_ROOM_RADIUS = 36.0f;
    constexpr float MORDRESH_ROOM_PULLOUT = 20.0f;
    //   Glutton (D4): the hall's stock trash, whitelisted by entry so the ledge
    //     above the hall (Boneflayer Ghouls, Centurions and a Skeleton patrol at z
    //     35.7 to 38.1, 26.8 yd and out) is never chased: the Thorn Eater 42687
    //     (13.9), the Warriors 31977 (17.4), 42684 (20.4) and 87221 (27.4), the
    //     Frozen Soul 31976 (21.2), the Frostweaver 87220 (29.5) and the Thorn
    //     Eaters 87223 (33.3) and 87222 (35.9), all at z 23.4 to 25.6. The hall
    //     patrols that cross the corpses and the Warrior 87224 are hidden.
    constexpr float GLUTTON_ROOM_RADIUS = 37.0f;
    constexpr float GLUTTON_ROOM_PULLOUT = 10.0f;
    constexpr std::uint32_t NPC_SKELETAL_FROSTWEAVER = 7341;
    constexpr std::uint32_t NPC_SPLINTERBONE_WARRIOR = 7344;
    constexpr std::uint32_t NPC_THORN_EATER_GHOUL = 7348;
    constexpr std::uint32_t NPC_FROZEN_SOUL = 7352;
}

#endif  // _PLAYERBOT_RAZORFENDOWNSDATA_H
