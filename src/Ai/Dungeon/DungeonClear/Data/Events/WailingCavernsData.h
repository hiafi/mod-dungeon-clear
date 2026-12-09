/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#ifndef _PLAYERBOT_WAILINGCAVERNSDATA_H
#define _PLAYERBOT_WAILINGCAVERNSDATA_H

#include <cstdint>

// Wailing Caverns (map 43), the rework: the instance contract DC reads, mirrored
// from mod-dungeon-bosses src/WailingCaverns/WailingCavernsRework.h (namespace
// WailingCavernsRework). DC never includes that module, so every id below is a
// copy: change both together. Pure data, no engine types (t/TestWailingCaverns.cpp
// pins it). The reasoning is in WailingCavernsEvents.cpp; spawns and distances are
// measured from the live world (acore_world.creature, 2026-12-09; the build's revs
// move none of the units named here).
//
// Two Finder sections on one connected map and the full clear, each its own run
// wing: section 1, The Pit of Fangs (LFG 1, heroic 333: Anacondra, Kresh,
// Cobrahn), section 2, The Winding Chasm (LFG 332, heroic 334: the rare,
// Pythas, Skum, the drop, Serpentis, Verdan), and the full clear (both, the
// shaft, then Mutanus through the reworked Naralex awakening).
namespace DcWailingCaverns
{
    constexpr std::uint32_t MAP_ID = 43;

    // The test runner's levels (HANDOFF s7 #35: the bar is level 20 against the
    // level 20 bosses; heroic at the classic cap).
    constexpr std::uint32_t RUN_LEVEL = 20;
    constexpr std::uint32_t HEROIC_LEVEL = 60;

    // The Finder sections (WailingCavernsRework.h kFinderSections).
    constexpr std::uint32_t LFG_SECTION_1 = 1;
    constexpr std::uint32_t LFG_SECTION_1_HEROIC = 333;
    constexpr std::uint32_t LFG_SECTION_2 = 332;
    constexpr std::uint32_t LFG_SECTION_2_HEROIC = 334;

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

    // Section 1 and the full clear land at the stock entrance (area trigger 228's
    // target); section 2 at ruling 24's spot.
    constexpr Start ENTRANCE = { -163.49f, 132.9f, -73.66f, 5.83f };
    constexpr Start S2_START = { -118.1f, -73.1f, -68.1f, 4.94f };

    // The bosses (stock entries; the rework scripts them).
    constexpr std::uint32_t NPC_ANACONDRA = 3671;
    constexpr std::uint32_t NPC_COBRAHN = 3669;
    constexpr std::uint32_t NPC_KRESH = 3653;           // faction 7 (neutral, s10 #14 B): the group starts his fight
    constexpr std::uint32_t NPC_PYTHAS = 3670;
    constexpr std::uint32_t NPC_SKUM = 3674;
    constexpr std::uint32_t NPC_SERPENTIS = 3673;
    constexpr std::uint32_t NPC_VERDAN = 5775;
    constexpr std::uint32_t NPC_MUTANUS = 3654;         // summoned by D9's ritual (no DB spawn)
    constexpr std::uint32_t NPC_FAERIE_DRAGON = 5912;   // the 15% rare: no encounter row
    // The awakening's NPCs (friendly, faction 35): the Disciple's gossip is the
    // clear's one Gossip step; Naralex is never touched.
    constexpr std::uint32_t NPC_DISCIPLE = 3678;
    constexpr std::uint32_t NPC_NARALEX = 3679;
    // The hard mode's Fragment of Nightmare (heroic, phase 2): bots never touch it
    // (s7 #12 A), so it is a never-target.
    constexpr std::uint32_t NPC_FRAGMENT = 301754;

    // Boss-state slots (InstanceScript::GetBossState). Slots 0 to 7 are also the
    // DungeonEncounter bits (normal 585-592, heroic 1156-1163 keep them); the
    // rare's slot 8 has no bit; slot 9 is the hard mode's kill (bots never).
    constexpr std::uint32_t SLOT_ANACONDRA = 0;
    constexpr std::uint32_t SLOT_COBRAHN = 1;
    constexpr std::uint32_t SLOT_KRESH = 2;
    constexpr std::uint32_t SLOT_PYTHAS = 3;
    constexpr std::uint32_t SLOT_SKUM = 4;
    constexpr std::uint32_t SLOT_SERPENTIS = 5;
    constexpr std::uint32_t SLOT_VERDAN = 6;
    constexpr std::uint32_t SLOT_MUTANUS = 7;
    constexpr std::uint32_t SLOT_FAERIE_DRAGON = 8;
    constexpr std::uint32_t SLOT_WAKE_ALL = 9;
    constexpr std::uint32_t BIT_MUTANUS = SLOT_MUTANUS;

    // The sections' DungeonEncounter bits (the run wing masks, HANDOFF s3.12).
    constexpr std::uint32_t SECTION_1_ENCOUNTER_MASK =
        (1u << SLOT_ANACONDRA) | (1u << SLOT_COBRAHN) | (1u << SLOT_KRESH);                              // 0x07
    constexpr std::uint32_t SECTION_2_ENCOUNTER_MASK =
        (1u << SLOT_PYTHAS) | (1u << SLOT_SKUM) | (1u << SLOT_SERPENTIS) | (1u << SLOT_VERDAN);         // 0x78
    constexpr std::uint32_t FULL_CLEAR_ENCOUNTER_MASK = 0xFFu;                                            // 0 to 7

    // The section an LFG dungeon id runs (0 for none of Wailing Caverns').
    constexpr std::uint32_t SectionOfLfgDungeon(std::uint32_t lfg)
    {
        if (lfg == LFG_SECTION_1 || lfg == LFG_SECTION_1_HEROIC)
            return 1;
        if (lfg == LFG_SECTION_2 || lfg == LFG_SECTION_2_HEROIC)
            return 2;
        return 0;
    }

    // Instance data (WailingCavernsRework.h WailingCavernsData).
    constexpr std::uint32_t DATA_AWAKENING = 100;   // the awakening's state, below
    constexpr std::uint32_t DATA_HARD_MODE = 120;   // the armed flag: set only by a human's gossip
    constexpr std::uint32_t DATA_RARE_ROLL = 130;   // the rare's saved roll: 0 unrolled, 1 present, 2 absent
    constexpr std::uint32_t RARE_ABSENT = 2;

    // The awakening's states (AwakeningState). S0 flies the Disciple to the ritual
    // spot at the fourth fang lord's DONE (Flying, at most 20 s); the Waiting menu
    // offers "Wake him."; its select starts D9's 10 s ritual; Mutanus is summoned
    // at its end and engages everyone inside Naralex's chamber. With nobody inside
    // the state goes back to Waiting (and after a wipe too): the clear gossips again.
    constexpr std::uint32_t AWAKE_IDLE = 0;
    constexpr std::uint32_t AWAKE_FLYING = 1;
    constexpr std::uint32_t AWAKE_WAITING = 2;
    constexpr std::uint32_t AWAKE_RITUAL = 3;
    constexpr std::uint32_t AWAKE_FIGHT = 4;
    constexpr std::uint32_t AWAKE_DONE = 5;

    // The Disciple's Waiting menu (D9's npc_naralex_awakening_rework.cpp, its
    // actions pinned by D9H's test): "Wake him." is action GOSSIP_ACTION_INFO_DEF
    // (1000) + 1; the hard mode's "Wake him all at once." is + 2 and the U8
    // stand-down + 3. The menu's options come and go by state (the plain wake is
    // absent while the hard mode is armed), so the clear selects "Wake him." by
    // its ACTION, never by position, and never either hard mode action.
    constexpr std::uint32_t GOSSIP_MENU_WAITING = 5300061;
    constexpr std::int32_t GOSSIP_OPTION_WAKE = 0;                  // its position when it is offered
    constexpr std::uint32_t GOSSIP_ACTION_WAKE = 1000 + 1;
    constexpr std::uint32_t GOSSIP_ACTION_WAKE_ALL = 1000 + 2;      // the hard mode: never
    constexpr std::uint32_t GOSSIP_ACTION_STAND_DOWN = 1000 + 3;    // U8: never

    // The ritual: the Disciple's 10 s channel, then Mutanus. The hold waits this
    // long for him before the event stalls for a human.
    constexpr std::uint32_t RITUAL_MS = 10000;
    constexpr std::uint32_t RITUAL_SPAWN_TIMEOUT_MS = 30000;

    // Spawns and spots (WailingCavernsRework.h, [DB] exact).
    constexpr Point ANACONDRA_SPAWN = { 15.3449f, 297.176f, -87.7016f };
    constexpr Point KRESH_SPAWN = { -64.4082f, 319.084f, -106.699f };     // patrols path 273680
    constexpr Point COBRAHN_SPAWN = { -151.139f, 414.367f, -72.6294f };
    constexpr Point PYTHAS_SPAWN = { 36.8074f, -241.064f, -79.4989f };
    constexpr Point SKUM_SPAWN = { -285.579f, -312.968f, -69.1933f };
    constexpr Point FAERIE_DRAGON_SPAWN = { 0.00823113f, -55.9339f, -67.0312f };
    constexpr Point SERPENTIS_SPAWN = { -120.163f, -24.624f, -28.5832f };
    constexpr Point VERDAN_SPAWN = { -81.8554f, 32.2565f, -30.9939f };
    constexpr Point NARALEX_BED = { 115.408f, 240.017f, -94.021f };
    constexpr Point RITUAL_SPOT = { 114.8f, 237.2f, -96.0f };     // the Disciple waits here (kRitualSpot)
    constexpr Point MUTANUS_STOP = { 115.8f, 236.5f, -96.0f };    // D9 summons him here (kMutanusStop)

    // The drop to the island (event 1, ruling 70): the lip the tank leaps from and
    // the pad it lands on (kLedgeLip / kLedgeLanding).
    constexpr Point DROP_LIP = { -290.65567f, -3.8297224f, -58.30473f };
    constexpr Point DROP_LANDING = { -285.45773f, 4.021016f, -63.919395f };
    // The shaft down (event 3): the lip, the open mouth over the pool (kShaftLip,
    // kShaftMouth) and the deep floor under it. The instance gives anyone at the
    // lip or the mouth its Slow Fall copy (219404), so the 76.8 yd fall is safe.
    constexpr Point SHAFT_LIP = { -55.89f, 44.32f, -29.01f };
    constexpr Point SHAFT_MOUTH = { -49.5f, 47.6f, -29.0f };
    constexpr Point SHAFT_LANDING = { -49.5f, 47.6f, -105.83f };

    // The clear's order (keys on one scale; the wing filter runs after the sort).
    // Section 1 by the measured route (entrance, Anacondra 366 yd, Kresh 284,
    // Cobrahn 625); section 2 by its own (the start, the rare 125, Pythas 214,
    // Skum 367, the drop 333, then the island: Serpentis 256, Verdan 70); the full
    // clear runs both, then the shaft and Mutanus.
    constexpr std::int32_t ORDER_ANACONDRA = 1;
    constexpr std::int32_t ORDER_KRESH = 2;
    constexpr std::int32_t ORDER_COBRAHN = 3;
    constexpr std::int32_t ORDER_FAERIE_DRAGON = 4;
    constexpr std::int32_t ORDER_PYTHAS = 5;
    constexpr std::int32_t ORDER_SKUM = 6;
    constexpr std::int32_t ORDER_DROP = 7;
    constexpr std::int32_t ORDER_SERPENTIS = 8;
    constexpr std::int32_t ORDER_VERDAN = 9;
    constexpr std::int32_t ORDER_SHAFT = 10;
    constexpr std::int32_t ORDER_MUTANUS = 11;

    // Events. 2 is RETIRED (the stock Disciple escort: the rework's Disciple flies
    // to the ritual spot on his own) and is never reused.
    constexpr std::uint32_t EVENT_DROP = 1;
    constexpr std::uint32_t EVENT_ESCORT_RETIRED = 2;
    constexpr std::uint32_t EVENT_SHAFT = 3;
    constexpr std::uint32_t EVENT_ROOM_AGGRO = 4;
    constexpr std::uint32_t EVENT_WAKE = 5;
    constexpr std::uint32_t EVENT_RITUAL = 6;
    // Objectives (BossRosterRegistry::ObjectiveEntry sequence numbers). 2 is the
    // retired escort's and is never reused.
    constexpr std::uint32_t OBJ_DROP = 1;
    constexpr std::uint32_t OBJ_ESCORT_RETIRED = 2;
    constexpr std::uint32_t OBJ_SHAFT = 3;
    constexpr float DROP_ARRIVE_RADIUS = 6.0f;
    constexpr float SHAFT_ARRIVE_RADIUS = 6.0f;

    // The wake: due only with the tank this close to the ritual spot (the Mutanus
    // anchor 1.2 yd from it brings the tank there); the Gossip step walks the last
    // yards. The pull stand-down round the anchor is the chamber's size (NAVMESH:
    // 3,746 sq yd, about 35 yd across from the bed), not the default 80 yd.
    constexpr float WAKE_RANGE = 25.0f;
    constexpr float WAKE_GOSSIP_SEARCH = 30.0f;
    constexpr float RITUAL_HOLD_RADIUS = 35.0f;
    constexpr float MUTANUS_SCAN = 100.0f;

    // Room pre-clears (RoomAggroRegistry). No boss here calls or answers
    // assistance (the reworked lords hold NoAssist; detection 12 yd), so the rows
    // are the units the boss reports name for a clear before the pull, measured
    // from the live spawns. Each pull-out sits under the closest its room's units
    // ever come to the boss (spawn distance less wander), so all of them are
    // dragged out first (the advanced pull a pull-out forces).
    //   Anacondra (D1): her cavern's five Deviate Guardians, 8.0 and 16.9 yd
    //     (wander 3), 19.6 and 27.6 (wander 5) and 31.6 (wander 2); nothing else
    //     hostile within 40 yd.
    constexpr float ANACONDRA_ROOM_RADIUS = 34.0f;
    constexpr float ANACONDRA_ROOM_PULLOUT = 4.0f;
    //   Cobrahn (D3): his two Deviate Pythons 2.4 / 2.6 yd (wander 2) and the
    //     Druid of the Fang 24.0 yd (static); the Adder at 27.5 is out.
    constexpr float COBRAHN_ROOM_RADIUS = 25.0f;
    constexpr float COBRAHN_ROOM_PULLOUT = 0.3f;
    //   Pythas (D4): the Druid 6.1 (static) and the Shambler 14.3 (wander 5), then
    //     his room's Lashers and Druids 37 to 57 yd (two of them 10 yd up on the
    //     ledge); the Lasher at 70.7 is the walk in.
    constexpr float PYTHAS_ROOM_RADIUS = 58.0f;
    constexpr float PYTHAS_ROOM_PULLOUT = 5.0f;
    //   Skum (D5): the two Druids of the Fang 22.2 / 23.8 yd (static, neutral to
    //     him, never joining: cleared so they never stand in his lanes).
    constexpr float SKUM_ROOM_RADIUS = 25.0f;
    constexpr float SKUM_ROOM_PULLOUT = 20.0f;
    //   The rare (D6): two Druids of the Fang 2.2 / 8.6 yd (static) and a Deviate
    //     Shambler 7.8 yd (wander 5); the next units are 29.7 (a critter) and a
    //     Druid at 34.3 (wander 5).
    constexpr float FAERIE_DRAGON_ROOM_RADIUS = 14.0f;
    constexpr float FAERIE_DRAGON_ROOM_PULLOUT = 2.0f;
    //   Serpentis (D7): the Deviate Venomwing 12.5 (wander 5) and the Druid of the
    //     Fang 24.0 (static); the Dreadfang at 37.2 is out.
    constexpr float SERPENTIS_ROOM_RADIUS = 26.0f;
    constexpr float SERPENTIS_ROOM_PULLOUT = 7.0f;
    // Kresh, Verdan and Mutanus have no row: nothing hostile within 25 yd of
    // Verdan, the chamber is empty, and Kresh's one neighbor (a Crocolisk 15.5 yd
    // from his spawn) is off his patrol for most of it.
}

#endif  // _PLAYERBOT_WAILINGCAVERNSDATA_H
