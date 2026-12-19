/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#ifndef _PLAYERBOT_SUNKENTEMPLEDATA_H
#define _PLAYERBOT_SUNKENTEMPLEDATA_H

#include <cstdint>

// Sunken Temple (the Temple of Atal'Hakkar, map 109), the rework: the instance contract DC reads, mirrored from
// mod-dungeon-bosses src/SunkenTemple/SunkenTempleRework.h (namespace SunkenTempleRework), DefendersLogic.h
// (kGuardSpawns) and the boss reports' DC contracts (sunken-temple-build STAGE-D1..D8, D6H, D7H, S0, H, CP-ST). DC
// never includes that module, so every id below is a copy: change both together. Pure data, no engine types
// (t/TestSunkenTemple.cpp pins it). The reasoning is in SunkenTempleEvents.cpp; spawns and distances are measured
// from the live world (acore_world.creature, SELECT 2026-12-19) with the build's pending revs applied by hand (the
// ring bosses and re-homes moved, the cut trash hidden).
//
// Two Finder sections and an optional wing on one connected map, each its own run wing, plus the whole dungeon
// (HANDOFF s3.12, s7 #6, #7, #33): the ring (Dreamscythe, Morphaz and Hazzas, Weaver), the main level (Jammal'an and
// Ogom, the Avatar of Hakkar, the Shade of Eranikus) and the wing (Atal'alarion in the pit, by the ramp).
namespace DcSunkenTemple
{
    constexpr std::uint32_t MAP_ID = 109;

    // The test runner's levels: each row at its section's top boss level (the ring's four and the main level's
    // three are 50, Ogom and the Avatar 49 to 50, Atal'alarion 49), heroic at the classic cap (WP-H: access 141 is
    // level 60, MapDifficulty 1019). The whole run at 50.
    constexpr std::uint32_t RUN_LEVEL_WHOLE = 50;
    constexpr std::uint32_t RUN_LEVEL_RING = 50;
    constexpr std::uint32_t RUN_LEVEL_MAIN = 50;
    constexpr std::uint32_t RUN_LEVEL_WING = 49;
    constexpr std::uint32_t HEROIC_LEVEL = 60;

    // The Finder entries (SunkenTempleRework.h kSectionLfgNormal / kSectionLfgHeroic). The wing has none: it is
    // optional and in no Finder section (s7 #33 A).
    constexpr std::uint32_t LFG_RING = 341;
    constexpr std::uint32_t LFG_MAIN = 28;
    constexpr std::uint32_t LFG_RING_HEROIC = 343;
    constexpr std::uint32_t LFG_MAIN_HEROIC = 342;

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

    // The zone-in (kZoneIn): area trigger 1144's landing and both Finder starts. Every row starts here.
    constexpr Start ZONE_IN = { -319.24f, 99.9f, -131.85f, 3.19f };

    // The bosses (stock entries; the rework scripts them). Heroic keeps the normal entries (difficulty_entry swaps
    // the template, not GetEntry()).
    constexpr std::uint32_t NPC_ATALALARION = 8580;
    constexpr std::uint32_t NPC_DREAMSCYTHE = 5721;
    constexpr std::uint32_t NPC_WEAVER = 5720;
    constexpr std::uint32_t NPC_JAMMALAN = 5710;
    constexpr std::uint32_t NPC_OGOM = 5711;               // the second body of slot 3: pulled with Jammal'an
    constexpr std::uint32_t NPC_MORPHAZ = 5719;            // passive in phase 2: bots never see him (D3)
    constexpr std::uint32_t NPC_HAZZAS = 5722;             // the pair's pull and its roster anchor (D3)
    constexpr std::uint32_t NPC_AVATAR_OF_HAKKAR = 8443;   // summoned by the start object, never spawned
    constexpr std::uint32_t NPC_SHADE_OF_ERANIKUS = 5709;  // not selectable until slot 3 is DONE

    // Never a step and never a clear target (rule 160): the six statue Defenders (D8, statue 1 to 6: Gasher,
    // Zul'Lor, Zolo, Loro, Hukku, Mijan). They are DcNeverTargetRegistry rows; a bot a Defender attacks still
    // fights back.
    constexpr std::uint32_t NPC_DEFENDERS[6] = { 5713, 5716, 5712, 5714, 5715, 5717 };
    // The Wardens Return's pit Defenders (D7H, 302195-302200) exist only in the armed hard mode, which only a human
    // arms; a mixed group's bots fight them as the descriptor says. Never named by a DC step.
    constexpr std::uint32_t NPC_PIT_DEFENDER_FIRST = 302195;
    constexpr std::uint32_t NPC_PIT_DEFENDER_LAST = 302200;
    // The rare patrol on the statue level (pool 1004; guid 33621 path 336210, guid 34520 path 345200). Ordinary
    // trash to the clear; on the watch list (it crosses over the ramp route about 25 yd above it).
    constexpr std::uint32_t NPC_SPAWN_OF_HAKKAR = 5708;

    // The room-trash entries the pre-clears name (stock trash).
    constexpr std::uint32_t NPC_MUMMIFIED_ATALAI = 5263;   // the lair (D4)
    constexpr std::uint32_t NPC_ATALAI_PRIEST = 5269;      // the lair (D4)
    constexpr std::uint32_t NPC_ATALAI_DEATHWALKER = 5271; // the lair (D4)
    // The map-109 copies of 5263 and 5269 (core F-1a, R-1 ruling #3 C): four lair spawns use them (39828, 39833,
    // 39840, 39745), so the lair row names both.
    constexpr std::uint32_t NPC_MUMMIFIED_ATALAI_SUNK = 302225;
    constexpr std::uint32_t NPC_ATALAI_PRIEST_SUNK = 302226;
    constexpr std::uint32_t NPC_NIGHTMARE_SCALEBANE = 5277; // R1 on Dreamscythe's runway (D1)
    constexpr std::uint32_t NPC_NIGHTMARE_WYRMKIN = 5280;  // R1 on Dreamscythe's runway (D1)
    constexpr std::uint32_t NPC_HAKKARI_FROSTWING = 5291;  // P076 / P077 outside the Avatar's south door (s7 #10 A)

    // The objects. The start object is the clear's one use step; everything else is never used by a bot.
    constexpr std::uint32_t GO_AVATAR_FOCUS = 301620;       // go_sunk_avatar_focus: any member, out of combat
    constexpr std::uint32_t GO_ESSENCE_FONT = 148512;       // Wake the Dreamer's trigger (D6H): never
    constexpr std::uint32_t GO_FONT_TWIN = 301629;          // its fallback twin (D6H): never
    constexpr std::uint32_t GO_STATUE_FIRST = 148830;       // statue 1 .. 6 = 148830 .. 148835: never
    constexpr std::uint32_t GO_STATUE_LAST = 148835;
    constexpr std::uint32_t GO_ALTAR_OF_HAKKAR = 148836;    // the puzzle's order lights: never
    constexpr std::uint32_t GO_IDOL_OF_HAKKAR = 148838;     // out at Atal'alarion's death: never
    constexpr std::uint32_t GO_ETERNAL_FLAME_FIRST = 148418; // the Avatar's four flames (148418-148421): not
    constexpr std::uint32_t GO_ETERNAL_FLAME_LAST = 148421;  // selectable; a Bloodkeeper feeds them
    // The map's three door-type objects (DcEventDoorRegistry, one cluster): the stock forcefield (hidden by S0,
    // spawnMask 0) and the Avatar's doors, which his script shuts at the use and opens at his death or a wipe.
    constexpr std::uint32_t GO_FORCEFIELD = 149431;
    constexpr std::uint32_t GO_AVATAR_DOOR_SOUTH = 149432;  // guid 268933 at x -518.23
    constexpr std::uint32_t GO_AVATAR_DOOR_NORTH = 149433;  // guid 268934 at x -416.01

    // Boss-state slots (InstanceScript::GetBossState) = the DungeonEncounter bits (normal 485-488, 490-493; the
    // heroic copies 1193-1200 keep the bits, WP-H). Bit 4 has no encounter row. Defenders 9-14 and the hard mode
    // kills 15-16 are instance slots with no bit a run reads.
    constexpr std::uint32_t SLOT_ATALALARION = 0;
    constexpr std::uint32_t SLOT_DREAMSCYTHE = 1;
    constexpr std::uint32_t SLOT_WEAVER = 2;
    constexpr std::uint32_t SLOT_JAMMALAN = 3;      // DONE at the second of Jammal'an and Ogom (spell 224500)
    constexpr std::uint32_t SLOT_UNUSED = 4;
    constexpr std::uint32_t SLOT_MORPHAZ = 5;
    constexpr std::uint32_t SLOT_HAZZAS = 6;
    constexpr std::uint32_t SLOT_AVATAR = 7;
    constexpr std::uint32_t SLOT_SHADE = 8;
    constexpr std::uint32_t SLOT_DEFENDER_FIRST = 9;
    constexpr std::uint32_t SLOT_DEFENDER_LAST = 14;
    constexpr std::uint32_t SLOT_HM_SHADE = 15;
    constexpr std::uint32_t SLOT_HM_ATALALARION = 16;

    // Each section's DungeonEncounter bits (the harness's kill count and stale-instance guard): the ring 1, 2, 5, 6;
    // the main level 3, 7, 8; the wing 0.
    constexpr std::uint32_t ENCOUNTER_MASK_RING =
        (1u << SLOT_DREAMSCYTHE) | (1u << SLOT_WEAVER) | (1u << SLOT_MORPHAZ) | (1u << SLOT_HAZZAS);
    constexpr std::uint32_t ENCOUNTER_MASK_MAIN = (1u << SLOT_JAMMALAN) | (1u << SLOT_AVATAR) | (1u << SLOT_SHADE);
    constexpr std::uint32_t ENCOUNTER_MASK_WING = 1u << SLOT_ATALALARION;

    // EncounterState values (InstanceScript.h).
    constexpr std::uint32_t STATE_NOT_STARTED = 0;
    constexpr std::uint32_t STATE_IN_PROGRESS = 1;
    constexpr std::uint32_t STATE_FAIL = 2;
    constexpr std::uint32_t STATE_DONE = 3;

    // Instance data (SunkenTempleRework.h SunkenTempleData). DC reads none of the hard mode flags and sends none of
    // the GM ids: both hard modes are a human's (the Essence Font, the six statues) or a GM's.
    constexpr std::uint32_t DATA_SHADE_HM_ARMED = 102;     // never read
    constexpr std::uint32_t DATA_ATAL_HM_ARMED = 104;      // never read
    constexpr std::uint32_t DATA_SHADE_SELECTABLE = 106;   // 1 once slot 3 is DONE (the route already has it)
    constexpr std::uint32_t DATA_SHADE_HM_TOGGLE = 110;    // the font's gossip: never
    constexpr std::uint32_t DATA_STATUE_USE_BASE = 120;    // + statue: the statue clicks: never
    constexpr std::uint32_t DATA_GM_SHADE_HM = 191;        // `.dbtest sunk shade hardmode arm`: never sent
    constexpr std::uint32_t DATA_GM_ATAL_HM = 192;         // `.dbtest sunk atal hardmode arm`: never sent

    // The clear order, one key per anchor (BossRosterPatch reorder / orderOverride). The DBC bits would put
    // Atal'alarion first and the pair after Jammal'an; the route is the HANDOFF's (s7 #6: the ring Dreamscythe, the
    // pair, Weaver; kRouteMain Jammal'an, the Avatar, the Shade; then the wing). The Avatar's objective and his boss
    // row share a key: an objective sorts before a boss at the same key.
    constexpr std::int32_t ORDER_DREAMSCYTHE = 1;
    constexpr std::int32_t ORDER_PAIR = 2;
    constexpr std::int32_t ORDER_WEAVER = 3;
    constexpr std::int32_t ORDER_JAMMALAN = 4;
    constexpr std::int32_t ORDER_AVATAR = 5;
    constexpr std::int32_t ORDER_SHADE = 6;
    constexpr std::int32_t ORDER_ATALALARION = 7;

    // The map's events and objectives.
    constexpr std::uint32_t EVENT_ROOM_AGGRO = 1;   // the room-aggro pre-clear gate (Conditional)
    constexpr std::uint32_t EVENT_AVATAR = 2;       // the start object and his fight (Anchored, Persistent)
    constexpr std::uint32_t OBJ_AVATAR = 1;         // DcRoster::OBJ(OBJ_AVATAR): the event's anchor

    // The fight spots ([GPS] or [DB] exact, SunkenTempleRework.h).
    constexpr Point STAIR_B_TOP = { -408.91f, 19.33f, -53.95f };          // the ring's way up (B-first)
    constexpr Point DREAMSCYTHE_SPOT = { -505.46f, 5.99f, -53.95f };      // guid 239020 (S0)
    constexpr Point PAIR_SPOT = { -559.37f, 119.40f, -53.95f };           // kPairSpot
    constexpr Point HAZZAS_SPAWN = { -558.69f, 122.32f, -53.95f };        // guid 33658 (S0), 3 yd off the spot
    constexpr Point MORPHAZ_SPAWN = { -560.05f, 116.48f, -53.95f };       // guid 33657 (S0)
    constexpr Point WEAVER_SPOT = { -464.85f, 193.80f, -53.95f };         // guid 239021 (S0)
    constexpr Point JAMMALAN_SPAWN = { -425.894f, -86.0747f, -88.224f };  // guid 39737
    constexpr Point OGOM_SPAWN = { -425.694f, -93.5241f, -88.224f };      // guid 39827
    constexpr Point AVATAR_FOCUS = { -467.09f, 276.58f, -90.47f };        // the start object, guid 3016200
    constexpr Point SHADE_SPAWN = { -658.379f, -35.7623f, -90.8352f };    // guid 39842
    constexpr Point ESSENCE_FONT = { -634.352f, -51.915f, -90.8352f };    // GO spawn 14724 (never used)
    constexpr Point ATALALARION_SPAWN = { -480.4f, 96.5663f, -189.73f };  // guid 34521, the pit floor
    constexpr Point ALTAR = { -420.848f, 94.7487f, -174.196f };           // the ramp's head (GO spawn 11922)

    // The Avatar's room (SunkenTempleRework.h AvatarArena: x -508 to -426, y 237.5 to 315.5, z -95 to -85). The
    // start object's script refuses a dead or fighting user, a live Avatar, the countdown and slot 7 DONE.
    constexpr float AVATAR_ARENA_MIN_X = -508.0f;
    constexpr float AVATAR_ARENA_MAX_X = -426.0f;
    constexpr float AVATAR_ARENA_MIN_Y = 237.5f;
    constexpr float AVATAR_ARENA_MAX_Y = 315.5f;
    // The event's numbers. The leash stacks the party round the leader before the use (the doors shut at the use
    // and keep anyone outside out, D5); 15 yd round the focus stays inside the arena on every side (the nearest
    // edge is 38.9 yd off). The clear takes the room's only hostiles: the two Frostwing pairs just outside the south
    // door at 59.2 and 59.3 yd (same floor, |dz| 0.3); nothing else stands within 75 yd on that floor. The hold
    // radius (30) also stays inside the arena (30 yd round the focus: x -497.1 to -437.1, y 246.6 to 306.6).
    constexpr float AVATAR_STACK_RADIUS = 15.0f;
    constexpr float AVATAR_STAND_RADIUS = 4.0f;
    constexpr float AVATAR_CLEAR_RADIUS = 62.0f;
    constexpr float AVATAR_CLEAR_ZBAND = 6.0f;
    constexpr float AVATAR_USE_SEARCH = 10.0f;
    constexpr float AVATAR_HOLD_RADIUS = 30.0f;
    constexpr float AVATAR_ARRIVE_RADIUS = 10.0f;
    constexpr std::uint32_t AVATAR_CLEAR_TIMEOUT_MS = 120000;
    // The countdown (Tune::kAvatarDelayMs 5 s) plus a second: slot 7 stays NOT_STARTED until he lands, so the
    // event waits it out before its gate reads the slot (a NOT_STARTED read rewinds the event).
    constexpr std::uint32_t AVATAR_LAND_WAIT_MS = 6000;
    // The use took: slot 7 reads IN_PROGRESS when he lands 5 s after it. 20 s is the countdown with margin.
    constexpr std::uint32_t AVATAR_START_TIMEOUT_MS = 20000;
    constexpr std::uint32_t AVATAR_FIGHT_TIMEOUT_MS = 900000;

    // --- The room pre-clears (RoomAggroRegistry rows) ------------------------------------------------------------
    // No Sunken Temple boss calls or answers assistance; each row lists the stock trash its boss report names, by
    // entry. The room distance is 3D.
    //   Jammal'an (D4): the lair packs P038, P037, P032, P030, P028 (14 units, all standing): the Priest 39745
    //     23.2 yd; Deathwalkers 39746 24.3, 39832 25.0, 39831 26.8, 39835 31.5, 39836 33.5, 39742 36.6, 39743 39.1,
    //     39834 53.2, 39829 69.0, 39830 70.5; Mummified 39840 39.9, 39833 52.6, 39828 73.9. The radius takes the
    //     farthest (P037); nothing else of those entries stands within 92 yd on any floor (Elder Starsong, a
    //     friendly event NPC, at 92). The pull-out sits under the closest (23.2), so every pack is dragged out, never
    //     fought beside him (the arena polygon keeps the bosses out of the P030 / P032 / P038 pocket, D4). Ogom
    //     (7.5 yd) is the boss's second body, not on the whitelist.
    constexpr float JAMMALAN_ROOM_RADIUS = 75.0f;
    constexpr float JAMMALAN_ROOM_PULLOUT = 20.0f;
    //   Dreamscythe (D1): the R1 re-home pack (Scalebane 33653 and Wyrmkin 33654 at (-457.1, 6.3) and (-457.1,
    //     1.3), 48.4 and 48.6 yd from him) on his runway, 8 yd past the mist line. Measured from a room center at
    //     the re-home point (kRingRehomes R1), radius 8: a radius round him would also take the Scalebanes and
    //     Wyrmkin on the main level 37 yd below (33712 at 44.4 yd 3D, 33713 at 43.0, 39802 at 49.1). R2's Wanderers
    //     (5283, 65 yd, behind him) are the route's, after him (B-first). The pull-out (40) keeps the pack as room
    //     trash and forces the drag to a camp toward stair B.
    constexpr Point DREAMSCYTHE_ROOM_CENTER = { -457.1f, 3.8f, -53.73f };
    constexpr float DREAMSCYTHE_ROOM_RADIUS = 8.0f;
    constexpr float DREAMSCYTHE_ROOM_PULLOUT = 40.0f;
    // No row for the pair, Weaver (the ring's trash is the route's: R2, R3, R4), the Avatar (summoned: the event
    // clears his room), the Shade (nothing else in his chamber within 95 yd) or Atal'alarion (D7: no pre-clear; the
    // pit holds only him).

    // --- Never pulled (D8, rule 160) -------------------------------------------------------------------------------
    // The statue guard packs (DefendersLogic.h kGuardSpawns, statue 1 to 6): a pulled guard pulls its Defender.
    // They stand on the statue level (z -148.7). No anchor, objective or event step of the clear sits on that level,
    // and no route the roster asks for crosses it: the wing walks the ramp from the zone-in to the Altar, then down
    // to the pit. P088 (statue 2, Zul'Lor's) is the nearest to that route: it and Zul'Lor's ledge stand about
    // 25.5 yd above the Altar (26.2 to 27.4 yd 3D from the ramp's head). Spawn ids, not entries: the same Slime
    // Maggots, Deep Lurkers and Murk Worms stand on the ramp route (P105, P107, P109), which the clear does fight.
    constexpr std::uint32_t GUARD_SPAWNS[6][3] = {
        { 33607, 33608, 33609 },   // statue 1, Gasher: P089
        { 34473, 34474, 34476 },   // statue 2, Zul'Lor: P088 (nearest the wing route)
        { 33598, 33602, 34172 },   // statue 3, Zolo: P094
        { 33617, 33618, 33620 },   // statue 4, Loro: P085
        { 34469, 34470, 34471 },   // statue 5, Hukku: P095
        { 33628, 0, 0 },           // statue 6, Mijan: P086 (a lone Saturated Ooze)
    };
    constexpr float STATUE_LEVEL_Z = -148.7f;
}

#endif
