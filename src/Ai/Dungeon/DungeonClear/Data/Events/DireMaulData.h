/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#ifndef _PLAYERBOT_DIREMAULDATA_H
#define _PLAYERBOT_DIREMAULDATA_H

#include <cstdint>

// Dire Maul (map 429), the rework: the instance contract DC reads, mirrored from
// mod-dungeon-bosses src/DireMaul/DireMaulRework.h (namespace DireMaulRework) and
// KromcrushLogic.h. DC never includes that module, so every id below is a copy:
// change both together. Pure data, no engine types (t/TestDireMaul.cpp pins it).
// The reasoning is in DireMaulEvents.cpp; spawns and distances are measured from
// the live world (acore_world.creature / gameobject, 2026-12-07) after the build's
// revs (the Kromcrush rev hides 17 hall spawns, Pimgib moves to the Web).
//
// Three Finder sections on one map, each its own run and never connected inside:
// East 34 (heroic 329), West 36 (heroic 330), North 38 (heroic 331). Nothing here
// reads another section's state.
namespace DcDireMaul
{
    constexpr std::uint32_t MAP_ID = 429;

    constexpr std::uint32_t LFG_EAST = 34;
    constexpr std::uint32_t LFG_EAST_HEROIC = 329;
    constexpr std::uint32_t LFG_WEST = 36;
    constexpr std::uint32_t LFG_WEST_HEROIC = 330;
    constexpr std::uint32_t LFG_NORTH = 38;
    constexpr std::uint32_t LFG_NORTH_HEROIC = 331;

    // The Finder starts (lfg_dungeon_template, the rework's kSections).
    struct Start
    {
        float x;
        float y;
        float z;
        float o;
    };
    constexpr Start EAST_START = { 44.4499f, -154.822f, -2.71201f, 0.0f };
    constexpr Start WEST_START = { -62.9658f, 159.867f, -3.46206f, 3.148f };
    constexpr Start NORTH_START = { 255.249f, -16.0561f, -2.58737f, 4.7f };

    // The test runner's levels: every section runs at 60, normal and heroic (the
    // build's level band is 55 to 60; East's stock 58 is raised so the three
    // sections share one gear rung).
    constexpr std::uint32_t RUN_LEVEL = 60;
    constexpr std::uint32_t HEROIC_LEVEL = 60;

    // Boss-state slots (InstanceScript::GetBossState, DireMaulBosses).
    constexpr std::uint32_t SLOT_ZEVRIM     = 0;
    constexpr std::uint32_t SLOT_HYDROSPAWN = 1;
    constexpr std::uint32_t SLOT_LETHTENDRIS = 2;
    constexpr std::uint32_t SLOT_ALZZIN     = 3;
    constexpr std::uint32_t SLOT_TENDRIS    = 4;
    constexpr std::uint32_t SLOT_ILLYANNA   = 5;
    constexpr std::uint32_t SLOT_KALENDRIS  = 6;
    constexpr std::uint32_t SLOT_PRINCE     = 7;
    constexpr std::uint32_t SLOT_IMMOLTHAR  = 8;
    constexpr std::uint32_t SLOT_MOLDAR     = 9;
    constexpr std::uint32_t SLOT_KREEG      = 10;
    constexpr std::uint32_t SLOT_FENGUS     = 11;
    constexpr std::uint32_t SLOT_SLIPKIK    = 12;
    constexpr std::uint32_t SLOT_KROMCRUSH  = 13;
    constexpr std::uint32_t SLOT_GORDOK     = 14;
    // The hard mode kills (heroic, armed only by a human's gossip; DC never arms).
    constexpr std::uint32_t SLOT_NIGHTMARE_GROVE = 15;
    constexpr std::uint32_t SLOT_CHAIN_HIM  = 16;
    constexpr std::uint32_t SLOT_DA_COURT   = 17;

    // DungeonEncounter bits (normal 343-368, heroic 1140-1155 keep them). The West
    // slots and bits differ: the DBC lists Illyanna, Kalendris, Immol'thar, Tendris,
    // the Prince. Cho'Rush's bit 14 is credited by the instance at the King's DONE.
    constexpr std::uint32_t BIT_ZEVRIM     = 0;
    constexpr std::uint32_t BIT_HYDROSPAWN = 1;
    constexpr std::uint32_t BIT_LETHTENDRIS = 2;
    constexpr std::uint32_t BIT_ALZZIN     = 3;
    constexpr std::uint32_t BIT_ILLYANNA   = 4;
    constexpr std::uint32_t BIT_KALENDRIS  = 5;
    constexpr std::uint32_t BIT_IMMOLTHAR  = 6;
    constexpr std::uint32_t BIT_TENDRIS    = 7;
    constexpr std::uint32_t BIT_PRINCE     = 8;
    constexpr std::uint32_t BIT_MOLDAR     = 9;
    constexpr std::uint32_t BIT_KREEG      = 10;
    constexpr std::uint32_t BIT_FENGUS     = 11;
    constexpr std::uint32_t BIT_SLIPKIK    = 12;
    constexpr std::uint32_t BIT_KROMCRUSH  = 13;
    constexpr std::uint32_t BIT_CHORUSH    = 14;
    constexpr std::uint32_t BIT_GORDOK     = 15;

    // The run's encounter masks per section (the wing rows' encounterMask).
    constexpr std::uint32_t EAST_ENCOUNTER_MASK = 0x000Fu;   // bits 0-3
    constexpr std::uint32_t WEST_ENCOUNTER_MASK = 0x01F0u;   // bits 4-8
    constexpr std::uint32_t NORTH_ENCOUNTER_MASK = 0xFE00u;  // bits 9-15 (Cho'Rush's 14 included)

    // Creatures.
    constexpr std::uint32_t NPC_ZEVRIM      = 11490;
    constexpr std::uint32_t NPC_HYDROSPAWN  = 13280;
    constexpr std::uint32_t NPC_LETHTENDRIS = 14327;
    constexpr std::uint32_t NPC_PIMGIB      = 14349;   // her half: waits in the Web until her fight
    constexpr std::uint32_t NPC_ALZZIN      = 11492;
    constexpr std::uint32_t NPC_IRONBARK_REDEEMED = 14241;  // opens the Conservatory Door (gossip)
    constexpr std::uint32_t NPC_PUSILLIN    = 14354;
    constexpr std::uint32_t NPC_TENDRIS     = 11489;
    constexpr std::uint32_t NPC_ILLYANNA    = 11488;
    constexpr std::uint32_t NPC_FERRA       = 14308;   // her half: stands 3yd from her, comes with her
    constexpr std::uint32_t NPC_KALENDRIS   = 11487;
    constexpr std::uint32_t NPC_PRINCE      = 11486;
    constexpr std::uint32_t NPC_IMMOLTHAR   = 11496;
    constexpr std::uint32_t NPC_HIGHBORNE_SUMMONER = 11466;  // friendly, not selectable in the rework
    constexpr std::uint32_t NPC_MOLDAR      = 14326;
    constexpr std::uint32_t NPC_KREEG       = 14322;
    constexpr std::uint32_t NPC_FENGUS      = 14321;
    constexpr std::uint32_t NPC_SLIPKIK     = 14323;
    constexpr std::uint32_t NPC_KROMCRUSH   = 14325;
    constexpr std::uint32_t NPC_GORDOK      = 11501;
    constexpr std::uint32_t NPC_CHORUSH     = 14324;   // the King's judge: joins him, never killed
    // Kromcrush's squad (KromcrushLogic.h): four ranks wait behind him and march in
    // during his fight; the Court Reaver is Da Court's (hard mode only).
    constexpr std::uint32_t NPC_SQUAD_FIRST = 301710;
    constexpr std::uint32_t NPC_SQUAD_LAST  = 301713;
    constexpr std::uint32_t NPC_COURT_REAVER = 301714;

    // Game objects.
    constexpr std::uint32_t GO_CONSERVATORY_DOOR = 176907;   // Ironbark opens it (state 2)
    constexpr std::uint32_t GO_CRESCENT_DOOR_WEST = 177221;  // opens freely in the rework
    constexpr std::uint32_t GO_CRESCENT_DOOR_WEST_2 = 179550;
    constexpr std::uint32_t GO_CRESCENT_DOOR_NORTH = 179549;  // sealed in the rework
    constexpr std::uint32_t GO_GORDOK_COURTYARD = 177219;
    constexpr std::uint32_t GO_GORDOK_INNER = 177217;
    constexpr std::uint32_t GO_FORCE_FIELD = 179503;          // opens at the Prince's DONE
    // The hard mode triggers: a human's choice, never a DC target.
    constexpr std::uint32_t GO_FEL_RIPE_POD = 301501;         // East
    constexpr std::uint32_t GO_ARCANE_LIMITER = 301509;       // West
    constexpr std::uint32_t KROMCRUSH_GOSSIP_MENU = 5300033;  // North (Kromcrush's own gossip)

    // Instance data (InstanceScript::GetData).
    constexpr std::uint32_t DATA_EAST_WING = 0;     // Zevrim's DONE writes 1 (Ironbark's gate), Ironbark 2
    constexpr std::uint32_t EAST_ZEVRIM_DEAD = 1;
    constexpr std::uint32_t EAST_IRONBARK = 2;
    constexpr std::uint32_t DATA_NORTH_WING = 3;    // the Gordok doors write 1 and 2
    constexpr std::uint32_t DATA_SECTION = 100;
    constexpr std::uint32_t DATA_YIELDED_MASK = 102;
    constexpr std::uint32_t DATA_HARD_MODE_EAST = 110;
    constexpr std::uint32_t DATA_HARD_MODE_WEST = 111;
    constexpr std::uint32_t DATA_HARD_MODE_NORTH = 112;
    constexpr std::uint32_t DATA_WEST_GATE = 130;

    // The clear's order, per section (keys may repeat across sections: the wing
    // filter runs after the sort).
    //   East: Lethtendris, Hydrospawn, Zevrim, Ironbark, Alzzin. The shortest walk
    //   from the East start (about 3,000yd against 3,600 for the DBC order) and
    //   Zevrim last before Ironbark, whose gossip his DONE gates.
    constexpr std::int32_t ORDER_LETHTENDRIS = 10;
    constexpr std::int32_t ORDER_HYDROSPAWN  = 20;
    constexpr std::int32_t ORDER_ZEVRIM      = 30;
    constexpr std::int32_t ORDER_IRONBARK    = 40;
    constexpr std::int32_t ORDER_ALZZIN      = 50;
    //   West: the Warpwood sweep (2 to 4), then Tendris, Illyanna, Kalendris, the
    //   Prince (his DONE opens Immol'thar's field, D8: the clear kills him) and
    //   Immol'thar, West's end.
    constexpr std::int32_t ORDER_SWEEP_ENTRANCE = 2;
    constexpr std::int32_t ORDER_SWEEP_HALL     = 3;
    constexpr std::int32_t ORDER_SWEEP_APPROACH = 4;
    constexpr std::int32_t ORDER_TENDRIS   = 10;
    constexpr std::int32_t ORDER_ILLYANNA  = 20;
    constexpr std::int32_t ORDER_KALENDRIS = 30;
    constexpr std::int32_t ORDER_PRINCE    = 40;
    constexpr std::int32_t ORDER_IMMOLTHAR = 50;
    //   North: the henchmen in walk order, then the King.
    constexpr std::int32_t ORDER_MOLDAR    = 10;
    constexpr std::int32_t ORDER_KREEG     = 20;
    constexpr std::int32_t ORDER_FENGUS    = 30;
    constexpr std::int32_t ORDER_SLIPKIK   = 40;
    constexpr std::int32_t ORDER_KROMCRUSH = 50;
    constexpr std::int32_t ORDER_GORDOK    = 60;

    // Events (DireMaulEvents.cpp). 4 to 8 (the stock pylons) are retired: the
    // rework has no Crystal Generators.
    constexpr std::uint32_t EVENT_IRONBARK = 1;
    constexpr std::uint32_t EVENT_COURTYARD_DOOR = 2;
    constexpr std::uint32_t EVENT_INNER_DOOR = 3;
    constexpr std::uint32_t EVENT_CRESCENT_LOWER = 9;
    constexpr std::uint32_t EVENT_CRESCENT_UPPER = 10;
    constexpr std::uint32_t EVENT_SWEEP_FIRST = 11;
    constexpr std::uint32_t EVENT_SWEEP_LAST = 17;
    constexpr std::uint32_t EVENT_ROOM_AGGRO = 18;
    constexpr std::uint32_t RETIRED_EVENT_FIRST = 4;
    constexpr std::uint32_t RETIRED_EVENT_LAST = 8;

    // Objectives (BossRosterRegistry::ObjectiveEntry seq). 2 to 7 retired with the
    // pylons and the barrier skirt.
    constexpr std::uint32_t OBJ_IRONBARK = 1;
    constexpr std::uint32_t OBJ_SWEEP_FIRST = 8;
    constexpr std::uint32_t OBJ_SWEEP_LAST = 14;
    constexpr std::uint32_t RETIRED_OBJ_FIRST = 2;
    constexpr std::uint32_t RETIRED_OBJ_LAST = 7;

    struct Point
    {
        float x;
        float y;
        float z;
    };

    // Spawns [DB].
    constexpr Point ZEVRIM_SPAWN      = { -34.983f, -448.0f, -37.8785f };
    constexpr Point HYDROSPAWN_SPAWN  = { 4.57887f, -438.407f, -59.954f };
    constexpr Point LETHTENDRIS_SPAWN = { -5.45062f, -441.126f, 16.4179f };
    constexpr Point ALZZIN_SPAWN      = { 274.844f, -427.251f, -119.962f };
    constexpr Point IRONBARK_SPAWN    = { -56.59f, -269.12f, -57.87f };
    constexpr Point TENDRIS_SPAWN     = { 14.3925f, 475.848f, -23.3028f };
    constexpr Point ILLYANNA_SPAWN    = { -84.3469f, 543.958f, 28.6151f };
    constexpr Point KALENDRIS_SPAWN   = { 33.14f, 575.552f, -4.31052f };
    constexpr Point PRINCE_SPAWN      = { 132.626f, 625.913f, -48.3836f };
    constexpr Point IMMOLTHAR_SPAWN   = { -38.0807f, 812.44f, -29.4525f };
    constexpr Point MOLDAR_SPAWN      = { 410.711f, -3.15041f, -24.558f };
    constexpr Point KREEG_SPAWN       = { 491.231f, 97.3879f, -2.5004f };
    constexpr Point FENGUS_SPAWN      = { 356.795f, 258.306f, 11.6538f };
    constexpr Point SLIPKIK_SPAWN     = { 550.38f, 533.725f, -25.3185f };
    constexpr Point KROMCRUSH_SPAWN   = { 627.59f, 481.721f, 29.4627f };
    constexpr Point GORDOK_SPAWN      = { 828.074f, 480.751f, 37.318f };
    constexpr Point CHORUSH_SPAWN     = { 833.995f, 489.543f, 37.318f };
    constexpr Point PIMGIB_WEB        = { -47.0f, -450.0f, 16.41f };

    // Kromcrush's squad waits in four ranks 30 to 60yd behind him on +x, 3yd
    // apart (KromcrushLogic kHome, kRankBehindYd): x 657.6 to 687.6, y 474.2 to
    // 489.2. The never-target box takes them with a margin; Kromcrush himself
    // (x 627.6) and the King's hall (x > 780) are outside it.
    constexpr float SQUAD_MIN_X = 650.0f;
    constexpr float SQUAD_MAX_X = 695.0f;
    constexpr float SQUAD_MIN_Y = 468.0f;
    constexpr float SQUAD_MAX_Y = 495.0f;
    constexpr float SQUAD_HOME_X = 627.59f;
    constexpr float SQUAD_HOME_Y = 481.72f;
    constexpr float SQUAD_RANK_NEAR_YD = 30.0f;
    constexpr float SQUAD_RANK_FAR_YD = 60.0f;

    // Kromcrush's early pull (HANDOFF s10 R16, the bot side of F-1e's contract):
    // no health floor holds him at 12%, so a bot group earns his favor by bringing
    // the next waiting rank in early, as soon as no called squad member is left
    // standing, and the squad dies before the hold line. The script pulls a
    // rank when a player stands within its run-into reach (8yd) of a waiting
    // member; RankPullSpot (KromcrushLogic.h) is the spot on the hall's center
    // line 5yd short of rank g, inside that reach of its middle members and
    // farther than it from every rank behind (ranks are 10yd apart; rank g-1,
    // 5yd off, is already called, and the run-into skips called members).
    constexpr std::uint32_t SQUAD_RANKS = 4;
    constexpr float SQUAD_RANK_STEP_YD = 10.0f;
    constexpr float SQUAD_RUN_INTO_YD = 8.0f;          // KromcrushLogic Tune::kRunIntoYd
    constexpr float SQUAD_PULL_STAND_YD = 5.0f;        // Tune::kRankPullStandYd
    constexpr float SQUAD_RANK_SNAP_YD = 1.5f;         // a waiting member stands on its rank's line
    constexpr std::uint32_t SQUAD_PULL_AFTER_MS = 5000; // the tank's first seconds on him first
    constexpr float SQUAD_PULL_ARRIVE_YD = 1.5f;

    // The x of rank g's line (g 0..3: 30, 40, 50, 60yd behind him).
    constexpr float RankX(std::uint32_t g)
    {
        return SQUAD_HOME_X + SQUAD_RANK_NEAR_YD + SQUAD_RANK_STEP_YD * float(g < SQUAD_RANKS ? g : SQUAD_RANKS - 1);
    }

    // The rank a waiting member at x stands in, or -1 when it stands on no
    // rank's line (a member walking back after an evade: the script returns it).
    constexpr int RankOfX(float x)
    {
        for (std::uint32_t g = 0; g < SQUAD_RANKS; ++g)
        {
            float const d = x - RankX(g);
            if (d <= SQUAD_RANK_SNAP_YD && -d <= SQUAD_RANK_SNAP_YD)
                return int(g);
        }
        return -1;
    }

    // KromcrushLogic RankPullSpot(g), x and y (z: the rank's floor).
    constexpr float RankPullX(std::uint32_t g)
    {
        return RankX(g) - SQUAD_PULL_STAND_YD;
    }
    constexpr float RankPullY()
    {
        return SQUAD_HOME_Y;
    }

    // Pull the next rank now? He is up and fighting for SQUAD_PULL_AFTER_MS, no
    // called member stands (the group is free), and a rank still waits.
    constexpr bool ShouldPullNextRank(bool bossFighting, std::uint32_t fightMs, std::uint32_t squadFighting,
                                      int nextWaitingRank)
    {
        return bossFighting && fightMs >= SQUAD_PULL_AFTER_MS && squadFighting == 0 && nextWaitingRank >= 0;
    }

    // Room pre-clears (RoomAggroRegistry). No boss here calls for help by script;
    // these are the packs a pull at the boss would wake, measured from the live
    // spawns (3D, wander included). A pull-out keeps a pack that stands inside the
    // computed boss sphere (~28yd) as trash and forces the advanced pull.
    //   Hydrospawn: the imp pack at 20 to 29yd (wander 2) on his floor. The Y band
    //     keeps the cavern's west arm (Zevrim's floor above, the spores) out.
    constexpr float HYDROSPAWN_ROOM_RADIUS = 32.0f;
    constexpr float HYDROSPAWN_ROOM_MIN_Y = -466.0f;
    constexpr float HYDROSPAWN_ROOM_MAX_Y = -449.0f;
    constexpr float HYDROSPAWN_ROOM_PULLOUT = 15.0f;
    //   Zevrim: the floor's imps at 36 to 43yd. Units on the cavern below and the
    //     hall above sit inside the sphere in 3D; the level filter drops them.
    constexpr float ZEVRIM_ROOM_RADIUS = 46.0f;
    //   Alzzin: the Spores at 32.7yd and the lasher pack at 45.5 to 57.7yd.
    constexpr float ALZZIN_ROOM_RADIUS = 60.0f;
    //   Illyanna: the undead at 22.9 to 38.3yd (Ferra, 3yd, comes with her).
    constexpr float ILLYANNA_ROOM_RADIUS = 40.0f;
    constexpr float ILLYANNA_ROOM_PULLOUT = 20.0f;
    //   Kalendris: the Apparition at 8.6yd (wander 8), the Spirit 17.8, a Phantasm
    //     26.4 and the rest 34 to 39yd. Everything is dragged out before him.
    constexpr float KALENDRIS_ROOM_RADIUS = 40.0f;
    constexpr float KALENDRIS_ROOM_PULLOUT = 0.5f;
    //   Mol'dar: his Mastiffs at 13.7 (wander 5, he wanders 3) to 37yd.
    constexpr float MOLDAR_ROOM_RADIUS = 40.0f;
    constexpr float MOLDAR_ROOM_PULLOUT = 5.0f;
    //   Kreeg: the Brute at 37.8 and the Mage-Lord at 40yd.
    constexpr float KREEG_ROOM_RADIUS = 45.0f;
    //   Fengus patrols the courtyard: the room is fixed on it, about 25 hostiles.
    constexpr Point FENGUS_ROOM_CENTER = { 386.0f, 256.0f, 11.7f };
    constexpr float FENGUS_ROOM_RADIUS = 82.0f;
    constexpr float FENGUS_ROOM_PULLOUT = 10.0f;
    //   Slip'kik patrols his hall: the Eye, Swarmers, Warlocks and Reavers. The
    //     ledges 20 and 53yd above are off level (dropped by the level filter).
    constexpr Point SLIPKIK_ROOM_CENTER = { 524.2f, 567.3f, -25.3f };
    constexpr float SLIPKIK_ROOM_RADIUS = 80.0f;
    constexpr float SLIPKIK_ROOM_PULLOUT = 10.0f;
    //   The King: the Mastiffs at 38.3, 47.3 and 50.1yd.
    constexpr float GORDOK_ROOM_RADIUS = 55.0f;
}

#endif  // _PLAYERBOT_DIREMAULDATA_H
