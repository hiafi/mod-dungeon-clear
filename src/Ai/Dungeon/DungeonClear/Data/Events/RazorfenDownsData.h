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
    // Ambassador Malcin (faction 152; S0 re-spawns him with spawnMask 1, normal only): trash
    // at the foot of Mordresh's mound, cleared before Mordresh (HANDOFF s3.12, S0, D3). On
    // heroic he is absent and the Mordresh row's whitelist simply finds nothing.
    constexpr std::uint32_t NPC_MALCIN = 12865;
    // The gong's summon group (the S0 rev: four Fiends and two Reavers round his spot,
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
    // Tuten'kash's summon and fight spot (the name kept from the web cavern; HANDOFF s10 #14 A moved it to the user's
    // GPS in the room west of the gong; RazorfenDownsRework.h kWebFightSpot, F-1c). Mesh floor z 47.71.
    constexpr Point WEB_FIGHT_SPOT = { 2517.68f, 859.25f, 47.68f };
    constexpr Point MORDRESH_SPAWN = { 2466.62f, 671.44f, 63.47f };  // guid 87187, on his mound
    constexpr Point MORDRESH_FOOT = { 2472.7f, 686.6f, 55.3f };      // the fight spot at the foot [navmesh]
    // guid 13987, the S0 rev; F-Q (the user, R-Q m2) moved him about 10 yd farther from the mound's foot (35.5 yd)
    // and 26.6 from the nearest flock cluster (RazorfenDownsRework.h kMalcinSpot).
    constexpr Point MALCIN_SPOT = { 2449.3f, 713.3f, 55.9f };
    constexpr Point GLUTTON_SPAWN = { 2468.71f, 1006.83f, 23.76f };  // guid 87242 (he stands; S0 cut his path)
    constexpr Point RAGGLESNOUT_SPAWN = { 2364.75f, 904.52f, 28.77f };  // guid 247108
    constexpr Point AMNENNAR_SPAWN = { 2403.37f, 960.93f, 55.14f };  // guid 87209
    constexpr Point PHYLACTERY = { 2349.2146f, 962.0936f, 42.3216f };   // guid 3015900, heroic only

    // The Idol room (RazorfenDownsRework.h IdolArena(): D1's room-clear check counts
    // every living hostile non-critter creature in this box, 45 yd round
    // Belnistrasz). The waves enter by the north-west and south-west exits only;
    // the north-east is Plaguemaw's summon exit alone, the east is dropped (HANDOFF
    // s10 (d)).
    constexpr Point IDOL_EXIT_NW = { 2598.0f, 981.2f, 54.6f };   // kIdolExits[0] [navmesh estimate]
    constexpr Point IDOL_EXIT_SW = { 2549.8f, 975.4f, 51.1f };   // kIdolExits[1]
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
    // The room clear (HANDOFF s10 #78 B): 40 yd round the channel point on a band
    // centred on the room's floor, not on the channel point. The mesh within 40 yd
    // reads the room's floor z 50.0 to 60.3 (the raised south-east shelf toward the
    // mouth reaches 60.3) and the next level up from z 63.7 (to 77.3); nothing lies
    // below. The band z 55.1 +- 5.5 (49.6 to 60.6) takes the whole floor and stops
    // 3 yd under the level above. The room's twelve
    // hostile stock units stand 4.3 to 22.8 yd out (wander 1 at most) at z 50.8 to
    // 54.4; the nearest hostile outside the room, the Quilguard 31962 and the
    // Reaver 31963 in the next cave (both wander 0), 41.7 yd. The circle takes every
    // point of the room box (its far corner 39.1 yd) and the two wave doorways (the
    // north-west exit 38.3 yd, the south-west 36.1, z 54.6 and 51.1), so anything
    // that walks into the room or stands in a doorway the start may count (HANDOFF
    // s10: a doorway counts as inside) is reached and killed before the gossip
    // (DC-RFD Q2 B, risk R2). Nothing else stands inside 40 yd today.
    constexpr float IDOL_CLEAR_RADIUS = 40.0f;
    constexpr float IDOL_CLEAR_Z = 55.1f;
    constexpr float IDOL_CLEAR_ZBAND = 5.5f;
    constexpr float IDOL_FLOOR_MIN_Z = 50.0f;    // the mesh, within 40 yd
    constexpr float IDOL_FLOOR_MAX_Z = 60.3f;
    constexpr float IDOL_LEVEL_ABOVE_Z = 63.7f;  // the next level's lowest floor within 40 yd
    // No wait after the gossip (#78 B): the gossip is handled in the same tick, so
    // the hold reads slot 4 IN_PROGRESS at once, and a refused start (D1 says group
    // 17 and logs "start-refused") rewinds straight to the clear and the gossip.
    // Four waves 20 s apart, Plaguemaw at 80 s, about 80 s of him (D1's rule 20):
    // the hold outlasts a slow ritual with room to spare.
    constexpr std::uint32_t IDOL_RITUAL_TIMEOUT_MS = 600000;

    // The gong (event 1): a travel objective on its platform (flat to 4 yd: the mesh
    // reads z 51.6 to 52.6), then a clear of every live pack in or at Tuten'kash's
    // arena (F-1c: the gong pack and the north mouth pack stay live; the room's
    // 5-pack round his spot is hidden), then one ring. The gong pack: the
    // Quilguard 42701 2.3 yd from the gong, the Necromancer 42702 5.7, the Reaver
    // 42718 6.6 and the Quilguard 42717 14.9 (inside the arena's north-east lobe),
    // z 50.0 to 51.6. The north mouth pack, where the walk from the Idol enters the
    // room: the Quilguard 42674 23.9, the Reaver 42673 26.4 and the Necromancer
    // 42675 28.9 (wander 1), z 47.7 to 47.9, 3.6 to 3.8 yd below the gong. The
    // nearest unit past the circle is the hidden Quilguard 42699 at 32.3; the
    // hidden patrol 31980 (29.5) would be taken too should its hide be missing.
    constexpr float GONG_ARRIVE_RADIUS = 4.0f;
    constexpr float GONG_SETTLE_RADIUS = GONG_ARRIVE_RADIUS + 1.0f;
    constexpr float GONG_CLEAR_RADIUS = 31.0f;
    constexpr float GONG_CLEAR_ZBAND = 4.5f;
    // The ring's search reaches past the clear's judging ring (the executor certifies a
    // clear from up to 12 yd off its centre), so the tank never stalls on a gong just
    // out of reach after the clear. The gong is the map's only 148917.
    constexpr float GONG_USE_SEARCH = 15.0f;

    // Tuten'kash (event 2): he waits at his fight spot (34.8 yd from the gong, a 37 yd
    // walk) with detection 12 (D2). Once the ring has summoned him the party walks
    // onto his spot so he notices them. The mesh is flat floor all round the spot to
    // 8 yd (z 47.7 to 48.8), so the arrive ring is reachable from every side.
    constexpr float WEB_APPROACH_RADIUS = 6.0f;
    // The summon is a TempSummon (no spawn id), seen only by a grid search: from
    // the gong (34.8 yd) and across his room; the Idol's channel point is 107.7 yd
    // off, past it.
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
    //   Mordresh (S0, D3): Ambassador Malcin alone (whitelisted), 45.9 yd from him
    //     on the mound in 3D (35.5 from the foot; F-Q moved him out from 33.3, so
    //     the radius went 36 -> 50). His flock is his own summons (never
    //     room trash); his 22 stock skeletons are hidden.
    constexpr float MORDRESH_ROOM_RADIUS = 50.0f;
    constexpr float MORDRESH_ROOM_PULLOUT = 20.0f;
    //   Glutton (D4): the hall's stock trash, whitelisted by entry so the ledge
    //     above the hall (Boneflayer Ghouls, Centurions and a Skeleton patrol at z
    //     35.7 to 38.1, 26.8 yd and out) is never chased: the Thorn Eater 42687
    //     (13.9), the Warriors 31977 (17.4) and 42684 (20.4), the Frozen Soul
    //     31976 (21.2), the Frostweaver 87220 (29.5) and the Thorn Eaters 87223
    //     (33.3) and 87222 (35.9), all at z 23.4 to 25.6. The hall patrols that
    //     cross the corpses, the Warrior 87224 and the Warrior 87221 (2.8 yd from
    //     corpse cell 2, HANDOFF s10 #38 B, F-1a's skeleton rev) are hidden.
    constexpr float GLUTTON_ROOM_RADIUS = 37.0f;
    constexpr float GLUTTON_ROOM_PULLOUT = 10.0f;
    constexpr std::uint32_t NPC_SKELETAL_FROSTWEAVER = 7341;
    constexpr std::uint32_t NPC_SPLINTERBONE_WARRIOR = 7344;
    constexpr std::uint32_t NPC_THORN_EATER_GHOUL = 7348;
    constexpr std::uint32_t NPC_FROZEN_SOUL = 7352;
}

#endif  // _PLAYERBOT_RAZORFENDOWNSDATA_H
