/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#ifndef _PLAYERBOT_BLACKFATHOMDEEPSDATA_H
#define _PLAYERBOT_BLACKFATHOMDEEPSDATA_H

#include <cstdint>

// Blackfathom Deeps (map 48), the rework: the instance contract DC reads, mirrored
// from mod-dungeon-bosses src/BlackfathomDeeps/BlackfathomDeepsRework.h (namespace
// BlackfathomDeepsRework). DC never includes that module, so every id below is a
// copy: change both together. Pure data, no engine types (t/TestBlackfathomDeeps.cpp
// pins it). The reasoning is in BlackfathomDeepsEvents.cpp. [DB] is the live world
// (acore_world, 2026-12-11), [GPS] the user's .gps captures (2026-10-21 for the
// first pool's corner, 2026-12-11 for the Forgotten Pool floor), [navmesh] the
// build's NAVMESH-REPORT estimates.
//
// The event ids, hook id and the Lorgus Jett entry the pool exit names live in
// DungeonEventTables.h (namespace DcBlackfathomDeeps, reopened here).
namespace DcBlackfathomDeeps
{
    constexpr std::uint32_t MAP_ID = 48;

    // The test runner's levels: the bosses are 23 and 24; heroic at the classic cap
    // (HANDOFF s3.12, the H stage's MapDifficulty 1016).
    constexpr std::uint32_t RUN_LEVEL = 24;
    constexpr std::uint32_t HEROIC_LEVEL = 60;

    // The Finder entries (kLfgNormal / kLfgHeroic): both end on Aku'mai.
    constexpr std::uint32_t LFG_NORMAL = 10;
    constexpr std::uint32_t LFG_HEROIC = 336;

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

    // The zone-in (area trigger 257's target, the Finder start).
    constexpr Start ZONE_IN = { -151.89f, 106.96f, -39.87f, 4.53f };

    // The bosses (stock entries; the rework scripts them). Heroic keeps the normal
    // entries (difficulty_entry swaps the template, not GetEntry()).
    constexpr std::uint32_t NPC_GHAMOORA = 4887;
    constexpr std::uint32_t NPC_SAREVESS = 4831;
    constexpr std::uint32_t NPC_GELIHAST = 6243;
    constexpr std::uint32_t NPC_LORGUS = 12902;
    constexpr std::uint32_t NPC_BARON = 12876;
    constexpr std::uint32_t NPC_SERRAKIS = 4830;
    constexpr std::uint32_t NPC_KELRIS = 4832;
    constexpr std::uint32_t NPC_AKUMAI = 4829;

    // Boss-state slots (InstanceScript::GetBossState), which are also the
    // DungeonEncounter bits (normal 219-222, 1170, 224-226; heroic 1171-1178 keep
    // them). Baron Aquanis takes the free bit 4.
    constexpr std::uint32_t SLOT_GHAMOORA = 0;
    constexpr std::uint32_t SLOT_SAREVESS = 1;
    constexpr std::uint32_t SLOT_GELIHAST = 2;
    constexpr std::uint32_t SLOT_LORGUS = 3;
    constexpr std::uint32_t SLOT_BARON = 4;
    constexpr std::uint32_t SLOT_SERRAKIS = 5;
    constexpr std::uint32_t SLOT_KELRIS = 6;
    constexpr std::uint32_t SLOT_AKUMAI = 7;
    constexpr std::uint32_t BOSS_COUNT = 8;

    // Instance data (the stock namespace the rework keeps). GetData(1..4) reads each
    // fire (DONE = 3 once lit; the rework's condition lets each fire light once);
    // GetData(5) reads DONE once the portal is open (all four fires lit and every
    // wave unit dead).
    constexpr std::uint32_t DATA_FIRE_1 = 1;
    constexpr std::uint32_t DATA_FIRE_2 = 2;
    constexpr std::uint32_t DATA_FIRE_3 = 3;
    constexpr std::uint32_t DATA_FIRE_4 = 4;
    constexpr std::uint32_t DATA_AKUMAI_EVENT = 5;
    constexpr std::uint32_t STATE_DONE = 3;   // EncounterState::DONE

    // The Fires of Aku'mai (GOs 21118-21121, in data order) and their waves. The
    // rework summons copies of the Snapjaw and the Barbed Crustacean (S0, HANDOFF
    // s7 #17 A), so a wave never shares an entry with the static stock spawns (the
    // seven Snapjaws 4825 past the portal, the three Crustaceans 4823 in the pools).
    constexpr std::uint32_t GO_FIRE_1 = 21118;   // -> 4x Aku'mai Snapjaw copy 301920
    constexpr std::uint32_t GO_FIRE_2 = 21119;   // -> 4x Murkshallow Softshell 4977
    constexpr std::uint32_t GO_FIRE_3 = 21120;   // -> 4x Barbed Crustacean copy 301921
    constexpr std::uint32_t GO_FIRE_4 = 21121;   // -> 2x Aku'mai Servant 4978
    constexpr std::uint32_t GO_PORTAL = 21117;   // the Portal of Aku'Mai (script-only)
    constexpr std::uint32_t NPC_WAVE_SNAPJAW = 301920;
    constexpr std::uint32_t NPC_WAVE_SOFTSHELL = 4977;
    constexpr std::uint32_t NPC_WAVE_CRUSTACEAN = 301921;
    constexpr std::uint32_t NPC_WAVE_SERVANT = 4978;

    // The hard mode The Void (D8H): armed only by a human at the Twilight Reliquary
    // (GO 301580; its script refuses a bot user). DC has no step on it; named for
    // the logs and the pin.
    constexpr std::uint32_t GO_TWILIGHT_RELIQUARY = 301580;

    // --- Spots ---------------------------------------------------------------
    // Baron Aquanis hovers over the first pool (S0's spawn 3019580) [DB].
    constexpr Point BARON_SPOT = { -328.73f, 43.61f, -56.11f };
    // Lady Sarevess, moved by the S0 rev onto her island's north shore [DB rev].
    constexpr Point SAREVESS_SPOT = { -294.27f, 345.15f, -52.75f };
    // Old Serra'kis's DB spawn (guid 27402, the first point of his patrol 274020);
    // never an anchor (he fights on the floor at the dive's end, see below).
    constexpr Point SERRAKIS_SPAWN = { -746.744f, -169.427f, -50.6239f };
    // His arena (D7, HANDOFF s7 #21): the floor within 25 yd of the patrol's centroid.
    constexpr Point SERRAKIS_CENTROID = { -768.9f, -171.3f, -47.0f };
    constexpr float SERRAKIS_ARENA_RADIUS = 25.0f;

    // --- 1. Off Baron's rocks (event 9; HANDOFF s7 #16 A) ---------------------
    // The jump chain is retired: the party swims to Baron's pool and fights him
    // from the water and the three rocks Spat Back throws it onto. The rocks are
    // navmesh islands with no link (BM-B1's hop links work only inside his fight),
    // so after the kill each bot ON A ROCK jumps to the first pool's south-west
    // corner on the trunk, the old chain's last landing [GPS 2026-10-21]; a bot
    // already off the rocks (on the trunk, or in the water) walks there instead
    // (R-1-FW MN-4, user ruling R-1 Q8 A: no jumps through rock), and the route
    // swims on to Ghamoo-ra.
    constexpr Point ROCKS_LANDING = { -314.77f, 68.71f, -53.57f };
    constexpr float ROCKS_LANDING_RADIUS = 2.5f;
    // The objective's arrive ring round the landing (3D): the far end of the ridge,
    // the farthest place a fight can leave the tank, is 52 yd off.
    constexpr float ROCKS_ARRIVE_RADIUS = 55.0f;
    // The three rocks, where a bot jumps from (the event's launch boxes): BM's
    // hop-link islands (mod-boss-mechanics src/MechanicLinks.h
    // BlackfathomDeepsRocks, navmesh components 44, 45, 51), mirrored by value:
    // each rock's x/y box and the z band of its top (-53.13), above the water
    // (-58.1) and under the hall. Change both together.
    struct RockBox
    {
        float minX, maxX, minY, maxY, minZ, maxZ;
    };
    constexpr float ROCK_TOP_MIN_Z = -56.0f;
    constexpr float ROCK_TOP_MAX_Z = -50.0f;
    constexpr RockBox ROCK_RIDGE = { -355.3f, -331.3f, 31.7f, 44.3f, ROCK_TOP_MIN_Z, ROCK_TOP_MAX_Z };
    constexpr RockBox ROCK_SMALL = { -345.3f, -328.7f, 47.3f, 61.7f, ROCK_TOP_MIN_Z, ROCK_TOP_MAX_Z };
    constexpr RockBox ROCK_BIG = { -324.2f, -298.3f, 33.3f, 63.3f, ROCK_TOP_MIN_Z, ROCK_TOP_MAX_Z };

    // --- 2. The Sarevess passage (events 1 and 2; S0..S4, capture live) -------
    constexpr Point SAREVESS_S0 = { -378.0f, 292.0f, -56.0f };   // lake surface
    constexpr Point SAREVESS_S1 = { -370.0f, 296.0f, -62.0f };   // under the lip
    constexpr Point SAREVESS_S2 = { -362.0f, 300.0f, -66.0f };   // the floor
    constexpr Point SAREVESS_S3 = { -352.0f, 310.0f, -63.0f };   // floor, chamber side
    constexpr Point SAREVESS_S4 = { -348.0f, 320.0f, -55.5f };   // chamber surface

    // --- 3. The dive to Old Serra'kis (event 10; HANDOFF s7 #15 A, BM-B2, D7) --
    // From the walkway over the Fathom Stone [navmesh: z -29.6, 5 yd wide] into
    // the water beside it, then along the user's floor probe [GPS 2026-12-11]: the
    // dive landing, two floor points and the far end inside his arena, then on to
    // his patrol loop (SERRAKIS_ARRIVAL). Each swim point is BM-B2's
    // Depth::ArrivalSpot: the floor + 1.5 yd. The floor is swim-only (the user swam
    // at every point), the surface -31.77 [GPS].
    constexpr Point DIVE_TAKEOFF = { -782.0f, -63.6f, -29.6f };
    constexpr Point DIVE_ENTRY = { -783.96f, -70.52f, -33.0f };      // just under the surface
    constexpr float DIVE_FLOOR_LIFT = 1.5f;                          // Depth::kArrivalLiftYd
    constexpr Point DIVE_FLOOR_1 = { -783.96f, -70.52f, -44.51f };   // the dive landing, 12.7 yd deep
    constexpr Point DIVE_FLOOR_2 = { -803.39f, -110.30f, -37.83f };  // 6.1 yd deep
    constexpr Point DIVE_FLOOR_3 = { -799.00f, -140.62f, -38.64f };  // 6.9 yd deep
    constexpr Point DIVE_FLOOR_4 = { -780.88f, -159.45f, -46.82f };  // 15.1 yd deep, 16.9 yd off the centroid
    // The leg's end and his anchor: ON his patrol loop (user ruling R-1 Q9 A;
    // R-1-FW MN-3), at its point 4 (waypoint path 274020 point 4, -762.794,
    // -157.082, -46.535 [DB]) over the floor there (-49.4 [navmesh], the point
    // 2.9 yd above it) + the lift. Every reworked boss detects at 12 yd
    // (_common.py BOSS_DETECTION_RANGE), not 20: the probe's far end, 18.2 yd off
    // the loop, would never see him pass; on the loop he swims through the party
    // (1.4 yd over it) on every lap. He patrols only out of combat (D7, F-1e).
    // The leg reaches it by one straight swim from floor 4, 18.2 yd east.
    constexpr Point SERRAKIS_PATROL_4 = { -762.794f, -157.082f, -46.5348f };
    constexpr float SERRAKIS_PATROL_4_FLOOR_Z = -49.4f;
    constexpr float SERRAKIS_DETECTION = 12.0f;
    constexpr Point SERRAKIS_ARRIVAL = { SERRAKIS_PATROL_4.x, SERRAKIS_PATROL_4.y,
                                         SERRAKIS_PATROL_4_FLOOR_Z + DIVE_FLOOR_LIFT };
    // The swim between two probe points is a straight line, split so no two spline
    // points are more than 12 yd apart (the chain lint's bound is 15).
    constexpr float DIVE_POINT_SPACING = 12.0f;
    constexpr float DIVE_TAKEOFF_RADIUS = 2.0f;
    constexpr float DIVE_ENTRY_RADIUS = 2.5f;
    constexpr float DIVE_ARRIVE_RADIUS = 3.0f;
    constexpr float DIVE_OBJECTIVE_RADIUS = 4.0f;

    // --- 4. The fires (event 5) -----------------------------------------------
    // The four fires' center and the hall clear before the first click: every hall
    // unit within 40 yd of it on the hall floor (the Shadowmages 31.8 to 37.9 yd
    // and the Elementalists 35.7 to 39.1 yd at spawn; the two patrolling
    // Shadowmages 27426 and 27428 walk 30 to 35 yd off) [DB]. The 6 yd band keeps
    // the Forgotten Pool under the hall out (a Threshfin 17 yd down).
    constexpr Point FIRES_CENTER = { -818.7f, -164.5f, -24.5f };
    constexpr float FIRES_CLEAR_RADIUS = 40.0f;
    constexpr float FIRES_CLEAR_ZBAND = 6.0f;
    constexpr float FIRES_SEARCH = 100.0f;
    constexpr float FIRES_WAVE_SEARCH = 90.0f;
    constexpr float FIRES_ARRIVE_RADIUS = 8.0f;
    // The portal wait's GO search, from wherever the last wave died: the west
    // wave spots stand about 63 yd from the portal (data 5 DONE also finishes
    // the objective, so this is for the log's clarity, R-1-FW N-4).
    constexpr float FIRES_PORTAL_SEARCH = 70.0f;
    // The leading MoveTo's ring, a yard outside the arrive ring (RB-83): it marks
    // the event started, so the hall clear may walk the tank 40 yd off the anchor
    // without the at-objective trigger dropping it.
    constexpr float FIRES_SETTLE_RADIUS = FIRES_ARRIVE_RADIUS + 1.0f;

    // --- The clear's order (keys on one scale; HANDOFF s3.12, rule 105) ---------
    // The route: Baron, Ghamoo-ra, Sarevess, Gelihast, Lorgus, Kelris, Serra'kis,
    // Aku'mai. Each travel objective shares the key of the boss it precedes (an
    // objective sorts before a boss at the same key).
    constexpr std::int32_t ORDER_BARON = 1;
    constexpr std::int32_t ORDER_GHAMOORA = 2;     // the rocks objective shares it
    constexpr std::int32_t ORDER_SAREVESS = 3;     // the passage in
    constexpr std::int32_t ORDER_GELIHAST = 4;     // the passage back
    constexpr std::int32_t ORDER_LORGUS = 5;
    constexpr std::int32_t ORDER_KELRIS = 6;
    constexpr std::int32_t ORDER_SERRAKIS = 7;     // the dive
    constexpr std::int32_t ORDER_AKUMAI = 8;       // the fires

    // Events (5 and 8 kept; 3, 4 and 7 were the 2026-10 Serra'kis legs, 6 the
    // retired jump chain) and their objectives (OBJ(n)).
    constexpr std::uint32_t EVENT_SAREVESS_IN = 1;
    constexpr std::uint32_t EVENT_SAREVESS_OUT = 2;
    constexpr std::uint32_t EVENT_FIRES = 5;
    constexpr std::uint32_t EVENT_ROCKS = 9;
    constexpr std::uint32_t EVENT_DIVE = 10;
    constexpr std::uint32_t OBJ_ROCKS = 0;
    constexpr std::uint32_t OBJ_SAREVESS_IN = 1;
    constexpr std::uint32_t OBJ_SAREVESS_OUT = 2;
    constexpr std::uint32_t OBJ_FIRES = 3;
    constexpr std::uint32_t OBJ_DIVE = 4;

    // The dive's steps (event 10): 0 breathing, 1 the walk to the take-off, 2 the
    // jump in, 3 the floor swim. The dive has BEGUN once the leader's event
    // progress is on event 10, in this instance, at the jump or later.
    constexpr std::uint32_t DIVE_JUMP_STEP = 2;
    constexpr bool DiveBegun(std::uint32_t progressEventId, std::uint32_t progressStepIndex,
                             std::uint32_t progressInstanceId, std::uint32_t instanceId)
    {
        return progressEventId == EVENT_DIVE && progressInstanceId == instanceId &&
               progressStepIndex >= DIVE_JUMP_STEP;
    }

    // The pool exit (event 8) stands down while the run is diving to Old Serra'kis
    // or waiting for him on the floor: his slot is not DONE, and the run's next
    // anchor is him, or the dive objective with the dive begun (DiveBegun).
    // Otherwise a tank in the pool climbs out: a fall off the walkway on the way
    // to Kelris or on the walk to the take-off (before the jump: boss-nav cannot
    // reach the walkway from the water, R-1-FW MJ-2), a run re-enabled with the
    // party in the water before the dive, or the way out after his death when
    // his current missed.
    constexpr bool PoolExitHeld(std::uint32_t nextEntry, std::uint32_t diveObjectiveEntry, bool serrakisDone,
                                bool diveBegun)
    {
        if (serrakisDone)
            return false;
        if (nextEntry == NPC_SERRAKIS)
            return true;
        return nextEntry == diveObjectiveEntry && diveBegun;
    }
}

#endif  // _PLAYERBOT_BLACKFATHOMDEEPSDATA_H
