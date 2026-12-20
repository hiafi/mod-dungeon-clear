/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#ifndef _PLAYERBOT_MARAUDONDATA_H
#define _PLAYERBOT_MARAUDONDATA_H

#include <cstdint>

// Maraudon (map 349), the rework: the instance contract DC reads, mirrored from
// mod-dungeon-bosses src/Maraudon/MaraudonRework.h (namespace MaraudonRework) and the
// boss reports' DC contracts (maraudon-build STAGE-D1..D9, D9H, S0, H). DC never
// includes that module, so every id below is a copy: change both together. Pure
// data, no engine types (t/TestMaraudon.cpp pins it). The reasoning is in
// MaraudonEvents.cpp; spawns and distances are measured from the live world
// (acore_world.creature, SELECT 2026-12-17) with the build's S0 rev applied by hand
// (Meshlok, Rotgrip and Gizlock moved; the four Diemetradons at Gizlock's ledge
// hidden).
//
// Three Finder sections on one connected map, each its own run wing, plus the whole
// dungeon (HANDOFF s3.12): Orange (Noxxion, Razorlash), Purple (Lord Vyletongue,
// Meshlok the rare, Celebras the Cursed), Pristine Waters (Rotgrip, Landslide,
// Tinkerer Gizlock, Princess Theradras).
namespace DcMaraudon
{
    constexpr std::uint32_t MAP_ID = 349;

    // The test runner's levels: each row at its section's boss level (the bosses are
    // 44 to 48: Orange 46, Purple 44 to 46, Pristine 48), heroic at the classic cap
    // (WP-H: access 140 is level 60).
    constexpr std::uint32_t RUN_LEVEL_WHOLE = 48;
    constexpr std::uint32_t RUN_LEVEL_ORANGE = 46;
    constexpr std::uint32_t RUN_LEVEL_PURPLE = 46;
    constexpr std::uint32_t RUN_LEVEL_PRISTINE = 48;
    constexpr std::uint32_t HEROIC_LEVEL = 60;

    // The Finder entries (MaraudonRework.h kSectionLfgNormal / kSectionLfgHeroic).
    constexpr std::uint32_t LFG_ORANGE = 26;
    constexpr std::uint32_t LFG_PURPLE = 272;
    constexpr std::uint32_t LFG_PRISTINE = 273;
    constexpr std::uint32_t LFG_ORANGE_HEROIC = 338;
    constexpr std::uint32_t LFG_PURPLE_HEROIC = 339;
    constexpr std::uint32_t LFG_PRISTINE_HEROIC = 340;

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

    // The Finder starts (MaraudonRework.h kStartOrange / kStartPurple / kStartPristine;
    // area triggers 3133 and 3134, lfg_dungeon_template 273). The Pristine start is a
    // water poly (NM 6); the whole dungeon enters at the Orange portal.
    constexpr Start START_ORANGE = { 1019.69f, -458.31f, -43.43f, 0.31f };
    constexpr Start START_PURPLE = { 752.91f, -616.53f, -33.11f, 1.37f };
    constexpr Start START_PRISTINE = { 495.702f, 17.3372f, -96.3128f, 3.11854f };

    // The bosses (stock entries; the rework scripts them). Heroic keeps the normal
    // entries (difficulty_entry swaps the template, not GetEntry()).
    constexpr std::uint32_t NPC_NOXXION = 13282;
    constexpr std::uint32_t NPC_RAZORLASH = 12258;
    constexpr std::uint32_t NPC_VYLETONGUE = 12236;
    constexpr std::uint32_t NPC_MESHLOK = 12237;     // the 15% rare: no slot, no encounter row
    constexpr std::uint32_t NPC_CELEBRAS = 12225;
    constexpr std::uint32_t NPC_ROTGRIP = 13596;
    constexpr std::uint32_t NPC_LANDSLIDE = 12203;
    constexpr std::uint32_t NPC_GIZLOCK = 13601;
    constexpr std::uint32_t NPC_THERADRAS = 12201;

    // Never a step: the hard mode's trigger and its ghosts, and the instance's death
    // summons. The Bound Spirit refuses bots (D9H), the ghosts refuse bot gossip and
    // bot Manifest casts; no event step here names any of them, and no step uses the
    // Amulet of Spirits or Union or the Scepter portal.
    constexpr std::uint32_t NPC_ZAETAR_BOUND_SPIRIT = 302107;
    constexpr std::uint32_t NPC_SPIRIT_OF_GELK = 302108;
    constexpr std::uint32_t NPC_SPIRIT_OF_KOLK = 302109;
    constexpr std::uint32_t NPC_SPIRIT_OF_MAGRA = 302110;
    constexpr std::uint32_t NPC_SPIRIT_OF_MARAUDOS = 12242;
    constexpr std::uint32_t NPC_SPIRIT_OF_VENG = 12243;
    constexpr std::uint32_t NPC_CELEBRAS_REDEEMED = 13716;   // the instance's summon at Celebras's DONE
    constexpr std::uint32_t NPC_ZAETARS_SPIRIT = 12238;      // the instance's summon at Theradras's DONE

    // The room-trash entries the pre-clears name (stock trash).
    constexpr std::uint32_t NPC_VILE_LARVA = 12218;              // Noxxion's pond rim (D1)
    constexpr std::uint32_t NPC_CONSTRICTOR_VINE = 12220;        // Razorlash's east arm (D2)
    constexpr std::uint32_t NPC_PUTRIDUS_SHADOWSTALKER = 11792;  // Vyletongue's four (D3)
    constexpr std::uint32_t NPC_DEEPROT_STOMPER = 13141;         // Vyletongue's cave edges (CLEAR5)
    constexpr std::uint32_t NPC_DEEPROT_TANGLER = 13142;         // the same
    constexpr std::uint32_t NPC_CAVERN_LURKER = 12223;           // Meshlok's cavern (D4)
    constexpr std::uint32_t NPC_CAVERN_SHAMBLER = 12224;         // Meshlok's cavern (D4, patrol 1605070)
    constexpr std::uint32_t NPC_POISON_SPRITE = 12216;           // the pack on Meshlok's floor (R-1-BOT Minor 2)
    constexpr std::uint32_t NPC_CORRUPTOR = 12217;               // the same pack
    constexpr std::uint32_t NPC_PUTRIDUS_TRICKSTER = 11791;      // the same pack (elites)
    constexpr std::uint32_t NPC_PRIMORDIAL_BEHEMOTH = 12206;     // Landslide's cave mouth (D7)
    constexpr std::uint32_t NPC_THERADRIM_GUARDIAN = 11784;      // Gizlock's 565010 (D8), Landslide's ramp 554710 (D7)
    constexpr std::uint32_t NPC_DEEP_BORER = 11789;              // the Borer pack on Gizlock's approach (D8)

    // Boss-state slots (InstanceScript::GetBossState), in DungeonEncounter bit order
    // (normal 422-429; the heroic copies 1185-1192 keep the bits, WP-H). Meshlok has
    // none.
    constexpr std::uint32_t SLOT_NOXXION = 0;
    constexpr std::uint32_t SLOT_RAZORLASH = 1;
    constexpr std::uint32_t SLOT_VYLETONGUE = 2;
    constexpr std::uint32_t SLOT_CELEBRAS = 3;
    constexpr std::uint32_t SLOT_LANDSLIDE = 4;
    constexpr std::uint32_t SLOT_GIZLOCK = 5;
    constexpr std::uint32_t SLOT_ROTGRIP = 6;
    constexpr std::uint32_t SLOT_THERADRAS = 7;
    constexpr std::uint32_t BOSS_COUNT = 8;

    // Each section's DungeonEncounter bits (the harness's kill count and stale-instance
    // guard). Pristine holds bits 4 to 7, Rotgrip's 6 included.
    constexpr std::uint32_t ENCOUNTER_MASK_ORANGE = (1u << SLOT_NOXXION) | (1u << SLOT_RAZORLASH);
    constexpr std::uint32_t ENCOUNTER_MASK_PURPLE = (1u << SLOT_VYLETONGUE) | (1u << SLOT_CELEBRAS);
    constexpr std::uint32_t ENCOUNTER_MASK_PRISTINE =
        (1u << SLOT_LANDSLIDE) | (1u << SLOT_GIZLOCK) | (1u << SLOT_ROTGRIP) | (1u << SLOT_THERADRAS);

    // EncounterState values (InstanceScript.h).
    constexpr std::uint32_t STATE_NOT_STARTED = 0;
    constexpr std::uint32_t STATE_IN_PROGRESS = 1;
    constexpr std::uint32_t STATE_FAIL = 2;
    constexpr std::uint32_t STATE_DONE = 3;

    // Instance data (MaraudonRework.h MaraudonData).
    constexpr std::uint32_t DATA_MESHLOK_ROLL = 100;     // saved: 0 unrolled, 1 present, 2 absent
    constexpr std::uint32_t RARE_PRESENT = 1;            // DungeonKit::Roll::Present
    constexpr std::uint32_t RARE_ABSENT = 2;             // DungeonKit::Roll::Absent
    constexpr std::uint32_t DATA_MESHLOK_KILLED = 101;   // 1 once he died this lockout (saved)
    constexpr std::uint32_t DATA_HARD_MODE_ARMED = 102;  // armed only by a human (the Bound Spirit) or a GM; never read
    constexpr std::uint32_t DATA_SPEWER_OPEN = 105;      // 1 once the Corruption Spewer is open (Noxxion DONE)
    constexpr std::uint32_t DATA_GM_HARD_MODE = 191;     // the GM's arm command; DC never sends it

    // The clear order, one key per anchor (BossRosterPatch reorder / orderOverride).
    // The DBC bits would put Landslide and Gizlock ahead of Rotgrip; the route is the
    // HANDOFF's (s7 #10 A: Rotgrip, Landslide, Gizlock, Theradras; #11 A: Purple ends
    // on Celebras; Meshlok rides between Vyletongue and Celebras).
    constexpr std::int32_t ORDER_NOXXION = 1;
    constexpr std::int32_t ORDER_RAZORLASH = 2;
    constexpr std::int32_t ORDER_VYLETONGUE = 3;
    constexpr std::int32_t ORDER_MESHLOK = 4;
    constexpr std::int32_t ORDER_CELEBRAS = 5;
    constexpr std::int32_t ORDER_ROTGRIP = 6;
    constexpr std::int32_t ORDER_LANDSLIDE = 7;
    constexpr std::int32_t ORDER_GIZLOCK = 8;
    constexpr std::int32_t ORDER_THERADRAS = 9;

    // The map's one event: the room-aggro pre-clear gate.
    constexpr std::uint32_t EVENT_ROOM_AGGRO = 1;

    // The fight spots ([DB] exact; the three moved by S0 are the user's .gps points).
    constexpr Point NOXXION_SPAWN = { 1130.4f, -191.342f, -80.0014f };       // guid 54445
    constexpr Point RAZORLASH_SPAWN = { 978.887f, -10.152f, -62.5035f };     // guid 54474
    constexpr Point VYLETONGUE_SPAWN = { 748.874f, -219.647f, -47.6926f };   // guid 54579
    constexpr Point MESHLOK_SPOT = { 763.11f, -96.49f, -56.33f };            // guid 203506, S0 (ruling 5)
    constexpr Point CELEBRAS_SPAWN = { 726.106f, 77.9764f, -86.5913f };      // guid 55104, on the island
    constexpr Point ROTGRIP_SPOT = { 348.378f, -2.967f, -130.978f };         // guid 89002, S0 (ruling 3)
    constexpr Point LANDSLIDE_SPAWN = { 356.681f, -185.455f, -59.8156f };    // guid 89018
    constexpr Point GIZLOCK_SPOT = { 137.28f, -366.16f, -175.49f };          // guid 56538, S0 (ruling 6)
    constexpr Point THERADRAS_SPAWN = { 27.8981f, 83.1932f, -124.483f };     // guid 55342 (kept, s7 #24 B)

    // The Pristine tree (NM 8.2): Rotgrip is a 94 yd spur off the shared trunk, split
    // at TRUNK_SPLIT; the run walks back along the trunk after his kill. Boss-nav
    // pathfinds every leg, so this is a test and report fact, not a waypoint.
    constexpr Point TRUNK_SPLIT = { 314.0f, 84.0f, -130.0f };

    // --- The room pre-clears (RoomAggroRegistry rows) ----------------------------------
    // No Maraudon boss calls or answers assistance (NoAssist every tick, S0). Each row
    // lists the stock trash its boss report names, by entry; the radius reaches the
    // farthest named unit (wander and patrol included) and stops short of the next
    // pack of the same entry; each pull-out sits under the closest the room's units
    // come to the boss (wander or patrol included), so every one is dragged out to a
    // camp, never fought in place beside him.
    //   Noxxion (D1): the Vile Larvae on the pond rim, 29.8 to 39.7 yd (wander 2 to 5);
    //     the next three stand 42.8 to 47.6 yd.
    constexpr float NOXXION_ROOM_RADIUS = 40.0f;
    constexpr float NOXXION_ROOM_PULLOUT = 25.0f;
    //   Razorlash (D2): the five Constrictor Vines in the east arm (guids 54468-54472),
    //     44.4 to 58.2 yd (wander 1); the sixth (54462) stands at 65.2 yd.
    constexpr float RAZORLASH_ROOM_RADIUS = 60.0f;
    constexpr float RAZORLASH_ROOM_PULLOUT = 40.0f;
    //   Vyletongue (D3): the four Putridus Shadowstalkers, 16.7 to 28.6 yd (standing).
    //     The Noxious Slimes within 40 yd are 10 to 17 yd below on another level.
    //     CLEAR5 (tr-20261219-223625-2): a hunter's pet chasing an image at the cave's
    //     north edge pulled the Deeprot Tangler 54635 (81.3 yd) and Stomper 54660
    //     (103.8 yd) mid fight and killed the tank. The Deeprots out to 105 yd come
    //     too: those two, the Tangler 54589 (72.9, south edge) and the pair below
    //     (54672 at 92.2, 54671 at 103.4); 110 takes their wander 5. The next one
    //     stands at 117.1 (112.1 at its wander's nearest).
    constexpr float VYLETONGUE_ROOM_RADIUS = 110.0f;
    //     The pull-out leaves out the pair at 16.7 and 16.9 yd (54676, 54675): a stock
    //     formation (creature_formations, groupAI 515) has him assist them, so tagging
    //     either pulled him from the low-floor camp 66 yd off (CLEAR6 tr-20261220-022024-2).
    //     They come with him; the far pair (28.3, 28.6) is still dragged out.
    constexpr float VYLETONGUE_ROOM_PULLOUT = 18.0f;
    //   Meshlok (D4): the Cavern Lurker 54641 (16.2 yd, wander 3) and the Shambler
    //     160507 (patrol 1605070, 15.6 to 38.2 yd from his spot); the radius takes
    //     the Shambler's whole patrol and the Lurker 54645 (27.0). The Lurker 54652
    //     patrols (546520): it is inside 40 yd only round its first point (37.5 yd),
    //     about 4% of its 173 yd loop, and walks out to 115 yd, so the gate can read
    //     the room clear while it is away and it can walk back mid fight (R-1-BOT
    //     Minor 1; on the clears watch list beside Landslide's 55098). The pack on
    //     his floor comes too (R-1-BOT Minor 2): Poison Sprites 54643 (29.2) and
    //     54644 (32.2), Putridus Tricksters 54640 (34.6) and 54636 (37.4, elites) and
    //     the Corruptor 54642 (35.5). The Shambler 160511 at 45.0, the Corruptors
    //     54650 (43.3) and 54648 (48.9) and the Creeping Sludges (42.7 and up) stay.
    constexpr float MESHLOK_ROOM_RADIUS = 40.0f;
    constexpr float MESHLOK_ROOM_PULLOUT = 12.0f;
    //   Landslide (D7, ORCH-NOTES): the Primordial Behemoths at the cave's south-west
    //     mouth: 54658 on the lane frame's south edge (54.5 yd), 55098 at its patrol's
    //     head (61.3 yd; patrol 550980 walks out down the ramp, inside 70 yd for about
    //     9% of its 424 yd loop: it can walk back mid fight, on the clears watch list)
    //     and 54664 (68.9 yd) beside them. The Theradrim Guardian 55471 (patrol 554710,
    //     RF-1 mi2) climbs the same ramp to point 5 (58.4 yd, the lane frame's west
    //     edge) and is inside 70 yd for about 15.6% of its 411 yd loop: it counts only
    //     while inside, so it too can walk back mid fight (on the clears watch list).
    constexpr float LANDSLIDE_ROOM_RADIUS = 70.0f;
    constexpr float LANDSLIDE_ROOM_PULLOUT = 40.0f;
    //   Gizlock (D8): the Theradrim Guardian 56501 (patrol 565010, 15.1 to 77.1 yd from
    //     his spot: the 15.1 is its leg from point 2 to 3, the nearest vertex is 19.5)
    //     and the Deep Borer pack on the approach, 74.6 to 85.1 yd (wander 1 to 2).
    //     The four Diemetradons at his ledge are hidden (S0); the snake 56537 (faction
    //     190) stays. The pull-out is 12, a 3 yd margin under the Guardian's closest
    //     pass (R-1-BOT Nit 1: at 15 it had 0.1 yd).
    constexpr float GIZLOCK_ROOM_RADIUS = 88.0f;
    constexpr float GIZLOCK_ROOM_PULLOUT = 12.0f;
}

#endif
