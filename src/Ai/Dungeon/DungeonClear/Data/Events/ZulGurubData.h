/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#ifndef _PLAYERBOT_ZULGURUBDATA_H
#define _PLAYERBOT_ZULGURUBDATA_H

#include <array>
#include <cstdint>
#include <string_view>

// Zul'Gurub (map 309), the rework: the instance contract DC reads, mirrored from
// mod-dungeon-bosses src/ZulGurub/ZulGurubRework.h (namespace ZulGurubRework). DC
// never includes that module, so every id below is a copy: change both together.
// Pure data, no engine types (t/TestRaidTestProfile.cpp and t/TestClassicRaids.cpp
// pin it).
//
// The ten encounters keep the stock slot numbers (zulgurub.h); the rework adds the
// summon path (Df-16, Df-36) and the test knobs `.dbtest zg health` / `count`
// (KT-R's RaidTest, next pull only, 10 min lapse).
namespace DcZulGurub
{
    constexpr std::uint32_t MAP_ID = 309;

    // Boss-state slots (InstanceScript::GetBossState).
    constexpr std::uint32_t SLOT_JEKLIK   = 0;
    constexpr std::uint32_t SLOT_VENOXIS  = 1;
    constexpr std::uint32_t SLOT_MARLI    = 2;
    constexpr std::uint32_t SLOT_ARLOKK   = 3;
    constexpr std::uint32_t SLOT_THEKAL   = 4;
    constexpr std::uint32_t SLOT_HAKKAR   = 5;
    constexpr std::uint32_t SLOT_MANDOKIR = 6;
    constexpr std::uint32_t SLOT_JINDO    = 7;
    constexpr std::uint32_t SLOT_GAHZRANKA = 8;
    constexpr std::uint32_t SLOT_EDGE     = 9;
    constexpr std::uint32_t ENCOUNTER_SLOTS = 10;

    // EncounterState values (InstanceScript.h).
    constexpr std::uint32_t STATE_NOT_STARTED = 0;
    constexpr std::uint32_t STATE_IN_PROGRESS = 1;
    constexpr std::uint32_t STATE_FAIL        = 2;
    constexpr std::uint32_t STATE_DONE        = 3;
    constexpr std::uint32_t STATE_SPECIAL     = 4;

    // Creatures.
    constexpr std::uint32_t NPC_JEKLIK    = 14517;
    constexpr std::uint32_t NPC_VENOXIS   = 14507;
    constexpr std::uint32_t NPC_MARLI     = 14510;
    constexpr std::uint32_t NPC_THEKAL    = 14509;
    constexpr std::uint32_t NPC_ARLOKK    = 14515;  // summoned by the gong (no DB spawn)
    constexpr std::uint32_t NPC_MANDOKIR  = 11382;
    constexpr std::uint32_t NPC_GAHZRANKA = 15114;  // summoned (no DB spawn)
    constexpr std::uint32_t NPC_GRILEK    = 15082;  // the Edge of Madness: four bodies, summoned
    constexpr std::uint32_t NPC_HAZZARAH  = 15083;
    constexpr std::uint32_t NPC_RENATAKI  = 15084;
    constexpr std::uint32_t NPC_WUSHOOLAY = 15085;
    constexpr std::uint32_t NPC_JINDO     = 11380;
    constexpr std::uint32_t NPC_HAKKAR    = 14834;
    constexpr std::uint32_t NPC_VILEBRANCH_SPEAKER = 11391;  // Mandokir's gate: his death starts the ride down

    constexpr std::uint32_t GO_GONG_OF_BETHEKK = 180526;
    // The map's two door-type objects (DcEventDoorRegistry, one cluster): Arlokk's forcefield (the instance's
    // DoorData, DOOR_TYPE_ROOM on slot 3: shut while she fights) and the Gates of Zul'Gurub 9 yd behind the entrance
    // (never opened by anything, on no route).
    constexpr std::uint32_t GO_FORCEFIELD = 180497;
    constexpr std::uint32_t GO_GATES_OF_ZULGURUB = 180323;

    // DungeonEncounter bits (DT-RH's pairing: normal 784-793 and heroic 1125-1134 carry the same bit). DC's roster
    // keeps the auto-derived bosses on these; Arlokk, Gahz'ranka and the Edge complete on their slots instead.
    constexpr std::uint32_t BIT_VENOXIS   = 0;
    constexpr std::uint32_t BIT_JEKLIK    = 1;
    constexpr std::uint32_t BIT_MARLI     = 2;
    constexpr std::uint32_t BIT_MANDOKIR  = 3;
    constexpr std::uint32_t BIT_EDGE      = 4;
    constexpr std::uint32_t BIT_THEKAL    = 5;
    constexpr std::uint32_t BIT_GAHZRANKA = 6;
    constexpr std::uint32_t BIT_ARLOKK    = 7;
    constexpr std::uint32_t BIT_JINDO     = 8;
    constexpr std::uint32_t BIT_HAKKAR    = 9;

    // Instance data (ZulGurubRework.h section "Data ids"). DATA_SUMMON: Set(kind | SUMMON_BY_GM) is
    // `.dbtest zg summon` (Df-36: lootable, credited, logged as a test); Get = the last SummonVerdict.
    constexpr std::uint32_t DATA_EDGE_SUMMONED = 50;
    constexpr std::uint32_t DATA_GAHZ_SUMMONED = 51;
    constexpr std::uint32_t DATA_SUMMON        = 52;
    constexpr std::uint32_t SUMMON_EDGE        = 1;
    constexpr std::uint32_t SUMMON_GAHZRANKA   = 2;
    constexpr std::uint32_t SUMMON_BY_GM       = 0x100;

    // The test health and count knobs through instance data (STAGE-DC-ZG shared-file request 1: the instance
    // forwards Set to DungeonKit::RaidTest::ArmHealth / ArmCount on its own map, Get answers what is armed now,
    // 0 when nothing is). Until the instance answers, Get reads 0 and the harness logs the knob as not taken.
    constexpr std::uint32_t DATA_TEST_HEALTH   = 94;
    constexpr std::uint32_t DATA_TEST_COUNT    = 95;

    // Event ids (DungeonEventRegistry, map 309).
    constexpr std::uint32_t EVENT_RING_GONG     = 1;  // stock: kept (the gong still summons Arlokk)
    constexpr std::uint32_t EVENT_SPEAKER       = 2;  // kill the Vilebranch Speaker: Mandokir rides down
    constexpr std::uint32_t EVENT_GAHZRANKA     = 3;  // the summoned Gahz'ranka (an optional anchor)
    constexpr std::uint32_t EVENT_EDGE          = 4;  // the summoned Edge of Madness (an optional anchor)
    constexpr std::uint32_t EVENT_ROOM_AGGRO    = 5;  // the room pre-clears (RoomAggroRegistry rows)
    constexpr std::uint32_t EVENT_JEKLIK_BOWL   = 6;  // the bowl under her ledge, cleared before her pull (D1)
    constexpr std::uint32_t EVENT_ARLOKK_WALK   = 7;  // hold on the gong while she walks home from the summon

    // Objective sequence numbers (BossRosterRegistry::ObjectiveEntry).
    constexpr std::uint32_t OBJ_GAHZRANKA = 1;
    constexpr std::uint32_t OBJ_EDGE      = 2;

    struct Spot
    {
        float x, y, z, o;
    };

    // Places (ZulGurubRework.h kPlaces, `.dbtest zg go <place>`): the entrance and each boss's staging spot.
    constexpr Spot ENTRANCE{ -11916.1f, -1230.53f, 92.5334f, 4.71867f };     // areatrigger 3928
    constexpr Spot JEKLIK_GROUND{ -12209.2f, -1462.2f, 130.8f, 0.f };          // section 7 #24 A (her landing)
    constexpr Spot JEKLIK_LEDGE{ -12291.9f, -1380.08f, 144.902f, 2.29f };      // her spawn
    constexpr Spot STAGE_VENOXIS{ -12003.0f, -1724.0f, 39.8f, 2.6f };
    constexpr Spot STAGE_MARLI{ -12304.8f, -1662.8f, 131.3f, 1.3f };
    constexpr Spot STAGE_ARLOKK{ -11540.f, -1627.9f, 41.5f, 3.14f };
    // Thekal: DC lands at D4's corridor mouth, the raid's west half (STAGE-D4 section 5), not S0's `go thekal` spot
    // (-11720, -1990, 63.9), which stands 17.6 yd from his formation tiger 49312 (STAGE-DC-12 shared-file request).
    // z is the floor by the altar of Shirvallah 6 yd away (59.2) plus a margin [navmesh estimate].
    constexpr Spot STAGE_THEKAL{ -11722.f, -1955.f, 60.0f, 0.f };
    constexpr Spot STAGE_HAKKAR{ -11787.2f, -1666.8f, 53.2f, 1.57f };
    constexpr Spot MANDOKIR_FIGHT{ -12197.86f, -1949.392f, 130.2745f, 0.f };  // the Speaker stands here
    constexpr Spot STAGE_JINDO{ -11530.f, -1275.5f, 79.1f, 0.f };
    constexpr Spot PAGLES_POINTE{ -11688.5f, -1737.74f, 8.40984f, 0.f };     // the stock lure's spell target (lake)
    // Gahz'ranka's staging since D7: the north bank of the Hakkar bowl, inside his arena (x -11788 to -11706, y -1734
    // to -1645, floor z 16.9 to 21.2); he lands at his bank home (-11712, -1707, 20.3). z is the floor here: the
    // navmesh's one walkable surface at this spot is 18.5 (the next is 40.9), the VMAP ground 18.1. It was 22, and
    // the bank's clear judged the tank from 3.5 yd up while the roster anchor (snapped to the floor) said it had
    // arrived: the tank stopped on the arrival ring, short of the judge's, and never got the 1 yd closer
    // (tr-20261207-081100-1, STAGE-BR-GZ3).
    constexpr Spot GAHZ_BANK{ -11740.f, -1690.f, 18.5f, 3.14159f };
    constexpr Spot EDGE_BRAZIER{ -11887.1f, -1889.8f, 63.5037f, 0.855211f };  // the Edge's staging
    constexpr Spot GONG{ -11569.2f, -1627.87f, 41.2767f, 0.008726f };        // GO guid 28667
    // Arlokk's home (ZulGurubRework.h kArlokkHome, the stock home): the gong summons her 55 yd east at (-11507.2,
    // -1628.1) and she walks here with MoveTargetedHome. The walk is not under evade (STAGE-R-PRI-B m3): she is
    // aggressive on the way, so the raid holds on the gong (EVENT_ARLOKK_WALK) and the pull is hers on arrival.
    constexpr Spot ARLOKK_HOME{ -11561.9f, -1627.868f, 41.299f, 0.f };
    // Closer than this (2D) to her home she has arrived.
    constexpr float ARLOKK_HOME_ARRIVE = 3.0f;

    // True while she is on her way home: the home motion (the summon walk, or the evade walk after a wipe), or any
    // other move that still ends short of home. Standing still anywhere reads as arrived, so a walk that stops short
    // never holds the raid.
    constexpr bool ArlokkWalkingHome(bool homeMotion, bool moving, float distToHome)
    {
        return homeMotion || (moving && distToHome > ARLOKK_HOME_ARRIVE);
    }

    // ---- The pre-clears (DC-1 / DC-2: the boss WPs' DC contracts) -------------------------------------------------
    // Live spawns: acore_world.creature, SELECT 2026-12-04, less the pending boss revs' removals (D2 the cobras,
    // D7 the 17 bank rows, D9 the pit trolls) and S0's moved Axe Thrower 51582. Two shapes:
    //   * a RoomAggroRegistry row (radius round the LIVE boss, a pull-out that drags the room out) for a boss that
    //     stands on the mesh before the pull: Venoxis, Mar'li, Thekal, Jin'do, Hakkar;
    //   * a point ClearRadius inside the boss's start event for one that does not: Jeklik (on her ledge), Arlokk
    //     (the gong summons her), Mandokir (on his ledge, the Speaker starts him), Gahz'ranka and the Edge (summoned).
    //     Nothing of the boss stands on that floor, so the packs are fought where they stand.
    struct PointClear
    {
        Spot center;
        float radius;  // 2D
        float zBand;   // half-band round center.z
    };

    // Room rows (RoomAggroRegistry). Each pull-out sits under the room's nearest unit that must be cleared, so the
    // advanced pull drags everything out; what stands inside it comes with the boss.
    //   Venoxis (-12029.8, -1707.9, 39.4) on his shelf: the north-foot pack (Serpents 49099 35.3, 49100 37.6, 49112
    //     38.8, Adders 49107 43.6, 49106 46.8, Serpent 49113 49.1), the Hakkari Priest 49737 43.0, the Axe Thrower
    //     49736 48.9, the Sandfury Speaker 49738 49.3, the west shelf serpents 49745 / 49743 (40.0 / 42.7) and the
    //     south rise 49092 / 49095 (48.1 / 48.8), out to Serpent 49094 60.8
    //     (wander 5); Adder 200617 66.1 stays out. The four
    //     cobras (6.7-15.8) are gone (D2, Df-30), so nothing comes with him; the patrols 497510 and 497520 pass
    //     within 29 / 27 yd and are taken when they are inside.
    constexpr float VENOXIS_X = -12029.8f;
    constexpr float VENOXIS_Y = -1707.93f;
    constexpr float VENOXIS_Z = 39.41f;
    constexpr float VENOXIS_ROOM_RADIUS = 62.0f;
    constexpr float VENOXIS_ROOM_PULLOUT = 30.0f;
    //   Mar'li (-12326.5, -1577.1, 133.6): the Witherbark Speaker 49257 9.3 yd (pulled out, D3), the Venombrood pack
    //     at (-12332, -1590) (49232 20.6), the Skitterer patrol 492010 (40.5 at its spawn), the Broodwidows and the
    //     Shadowcaster 48-54, and the Venombrood pack on the route at (-12284, -1638) (49249 54.3, 49247 59.9, D3's
    //     centroid 74 yd out, its last members 49248 / 49255 at 79.2), with the Skitterers 49137 / 49766 / 49767 at
    //     65.5.
    constexpr float MARLI_X = -12326.5f;
    constexpr float MARLI_Y = -1577.11f;
    constexpr float MARLI_Z = 133.59f;
    constexpr float MARLI_ROOM_RADIUS = 80.0f;
    constexpr float MARLI_ROOM_PULLOUT = 8.0f;
    //   Thekal (-11700.8, -1998.9, 62.4): his formation (tigers 49311 / 49312 6.2 / 6.3, the zealots 6.5) comes with
    //     him (pull-out 10, D4 DQ7); the route's tiger packs round (-11722, -1933) (49296 63.6 to 49803 76.7; 49299
    //     80.5 stays out), the Axe Throwers 49309 58.9, 49308 68.0, 51584 71.9 (wander 5), 49307 75.2 and S0's
    //     moved 51582 (-11709.6, -1941.2, 56.3) 58.8.
    constexpr float THEKAL_X = -11700.8f;
    constexpr float THEKAL_Y = -1998.94f;
    constexpr float THEKAL_Z = 62.42f;
    constexpr float THEKAL_ROOM_RADIUS = 78.0f;
    constexpr float THEKAL_ROOM_PULLOUT = 10.0f;
    //   Jin'do (-11515.8, -1275.5, 79.7): his ten guards 8.0-20.3 yd (four Withered and four Atal'ai Mistresses, two
    //     Voodoo Slaves: D9 "pre-clear", pulled out), the pack of four at (-11547, -1248) 39.9-46.4, the formations
    //     at (-11573.3, -1292.3) 59.9 (49359 stands since D9) and (-11550.1, -1223.9) 61.9 (the patrol 496510 comes
    //     to 33.8), and the pack of ten at (-11571, -1313) 64.3-70.7.
    constexpr float JINDO_X = -11515.8f;
    constexpr float JINDO_Y = -1275.48f;
    constexpr float JINDO_Z = 79.66f;
    constexpr float JINDO_ROOM_RADIUS = 72.0f;
    constexpr float JINDO_ROOM_PULLOUT = 7.0f;

    // Point clears (ClearRadius steps).
    //   Jeklik's bowl round her ground spot (D1, s7 #24 A): the Headhunters on it and the Witch Doctor 10.6, the bat
    //     pack 15-17, the packs at (-12200, -1433) 31.0, (-12230, -1411) 55, (-12152, -1485) 61 and (-12140, -1462)
    //     69.5-70.5, (-12280, -1438) 74.6, and the bat patrol 521360 (3 yd at its nearest). The ledge bats wander in
    //     the air at z 143.5-160.6 (91548-91554) off the mesh: the band (z 118.8-142.8) leaves them (D1).
    constexpr PointClear JEKLIK_BOWL{ JEKLIK_GROUND, 78.0f, 12.0f };
    constexpr float JEKLIK_BOWL_ACTIVATE = 100.0f;   // the tank this close (2D) to the spot first arms the clear
    //   Arlokk's plaza, from its middle (D5): the Berserker patrol 914440 and the Panther 513860 when inside, the
    //     gallery Panthers (z 49.5: 49335-49338 at (-11574, -1667), 51375 / 51381-51383 at (-11519, -1637)), the
    //     Shadow Hunters 49329 (z 60.5), 51365 / 51366 (z 49.6), the Panthers at (-11536, -1611, z 60.4), the Blood
    //     Drinkers 51592 / 51593 and the gallery pack at (-11504, -1622). The upper gallery (z 71.4) is out of band
    //     and out of reach. She is absent until the gong, so the packs are fought where they stand.
    constexpr PointClear ARLOKK_PLAZA{ { -11550.f, -1630.f, 41.4f, 0.f }, 55.0f, 20.0f };
    constexpr float ARLOKK_GONG_ACTIVATE = 75.0f;    // the gong event's reach (2D from the gong) while she is next
    //   Mandokir's plaza round the fight spot (D6): the Blood Drinker 49279, the Priest 49281 and three Champions at
    //     (-12187, -1979) 29.8-35.6, the Champions at (-12215, -1910) 38-48, the Raptors 38-56, the pack at (-12253,
    //     -1957) 54.6-60.8 and the Raptor pack of six at (-12245, -1904) 58.9-68.8. Trash entries only: the Speaker
    //     at its center is the start, not trash.
    constexpr PointClear MANDOKIR_PLAZA{ MANDOKIR_FIGHT, 70.0f, 12.0f };
    constexpr float MANDOKIR_SPEAKER_ACTIVATE = 90.0f;  // the Speaker event's reach (2D) while he is next
    constexpr std::array<std::uint32_t, 5> MANDOKIR_PLAZA_TRASH{ 11356, 14821, 11353, 11830, 11352 };
    //   The plaza's north arc first (DC-12 open item: a social pull of the Speaker starts Mandokir mid-trash). The
    //     raid enters from the north (-12228, -1824). Nearest-first from there walks the shortest path to the south
    //     pack (-12187, -1979) and the east Raptors (-12155, -1953) past the Speaker at 14 / 15 yd, inside his aggro
    //     reach (about 21 yd at level 61 against 60); from the Champions at (-12217, -1910) it walks straight through
    //     him (1.2 yd). Clearing this arc first (the route Raptors (-12245, -1905), those Champions and the Raptors
    //     at (-12182, -1900)) leaves the west pack (-12254, -1957) nearest; nearest-first then runs west pack, south
    //     pack, east Raptors, and every leg keeps 27.8 yd or more off him (navmesh grid paths, STAGE-F-f). The center
    //     is on the floor (grid node at 0.4 yd); the Speaker stands 50 yd from it, outside the radius.
    constexpr PointClear MANDOKIR_NORTH{ { -12215.f, -1902.f, 133.5f, 0.f }, 45.0f, 12.0f };
    //   Gahz'ranka's bank (D7) round the staging: the crocolisks 49707, 49708 (z 15-16), the bowl pack south of the
    //     back edge (Skullsplitter Speaker 49657, Son 49660, Priest 49661), the Champions' pack at (-11775, -1622)
    //     (51430 / 51431, Sons 49666 / 49667, Blood Priest 49675 78.0) and the Hooktooth Frenzies in the shallows
    //     (z 8.6: 49729 73.8, 49069 74.0, 49075 77.3, the patrols 496730 / 497260 when inside). D7's rev deletes the
    //     Berserker 49677 and the north crocolisks 91513-91517 (STAGE-R-W2-A m4); the clear is by entry, so a deleted
    //     spawn is simply not there. The Berserker 49668 (79.1, 28 yd west of the arena) stays out; his entry 11352
    //     stays on the list for a Berserker that walks in.
    //     The band (z 8-36) leaves the ring ledge (z 37-41) and Hakkar's deck pack (z 53). Trash entries only: he is
    //     not a roster boss, so an any-entry clear would take his body after a wipe.
    constexpr PointClear GAHZ_BANK_CLEAR{ GAHZ_BANK, 79.0f, 14.0f };
    constexpr std::array<std::uint32_t, 9> GAHZ_BANK_TRASH{ 15043, 11390, 11830, 11357, 11352, 11356, 11340, 11374,
                                                            11359 };
    //   The Edge's brazier (D8, Df-32): the eleven Mad Servants 5-40 yd (patrols 490530, 490570, 490620, 490650) and
    //     the two Blood Priests 49051 / 49052 (8.6 / 11.7). Trash entries only: the four bodies are not roster
    //     bosses either.
    constexpr PointClear EDGE_BRAZIER_CLEAR{ EDGE_BRAZIER, 45.0f, 10.0f };
    constexpr std::array<std::uint32_t, 2> EDGE_BRAZIER_TRASH{ 15111, 11340 };

    // The summoned encounters wait for their pre-clear (DcTestRunJob: the test summon is written only once the
    // tank stands on a cleared spot). nullptr for any other kind.
    inline PointClear const* SummonPreClear(std::uint32_t summonKind)
    {
        if (summonKind == SUMMON_EDGE)
            return &EDGE_BRAZIER_CLEAR;
        if (summonKind == SUMMON_GAHZRANKA)
            return &GAHZ_BANK_CLEAR;
        return nullptr;
    }
    // How close to the clear's center the tank must stand for its "nothing left" to count (the ClearRadius judge
    // radius, DungeonEventExecutor DC_EVENT_CLEAR_JUDGE_RADIUS).
    constexpr float PRE_CLEAR_JUDGE_RADIUS = 12.0f;
    // The summoned objectives' arrival radius: a yard inside the judge radius. Arriving holds the tank still every
    // tick (DcObjectiveArriveAction), and the clear's walk back to its center lasts only that one tick, so a tank that
    // arrives outside the judge radius stays there. tr-20261207-081100-1 stalled three times that way at the bank,
    // 12.4 yd from the anchor and 12.6 from the clear's center (STAGE-BR-GZ3).
    constexpr float SUMMON_ARRIVE_RADIUS = 11.0f;
    static_assert(SUMMON_ARRIVE_RADIUS + 1.0f <= PRE_CLEAR_JUDGE_RADIUS, "arrive inside the clear's judge radius");

    //   Hakkar (-11787.4, -1649.3, 54.1) on his deck (D10): the deck pack at (-11769, -1674.9, 53.0) 31.6 (Blood
    //     Priest 51403 on patrol 514030, Priests 51414 / 51417, Soulflayers 51415 / 51418, Champion 51416), the Blood
    //     Priest 51388 at (-11805.7, -1675.3, 53.0) 31.8 (patrol 513880); the two patrols come to 27.7 / 30.2 and
    //     climb from z 37. The radius is 3D and stops short of the stock Sons, Priests and Blood Priests below the
    //     deck (z 21: the nearest, Priest 49661, 36.4 yd 3D; section 7 #22 A keeps them). Pull-out 20: the deck
    //     pack is dragged away from him. His Sons and pools are the fight's (BM-Z3's ledger): nothing for DC.
    constexpr float HAKKAR_X = -11787.4f;
    constexpr float HAKKAR_Y = -1649.34f;
    constexpr float HAKKAR_Z = 54.10f;
    constexpr float HAKKAR_ROOM_RADIUS = 34.0f;
    constexpr float HAKKAR_ROOM_PULLOUT = 20.0f;

    // The raid test profile's per-encounter table: boss key (`.dbtest zg` keys and the
    // DungeonClear.TestRun.ZulGurub.TestHealth conf), the slot, the anchor entry DC's roster uses,
    // the summon kind (0 = none) and the entries a live body may carry.
    struct Encounter
    {
        std::string_view key;
        std::uint32_t slot;
        std::uint32_t entry;           // the roster's anchor entry (an objective entry for Gahz'ranka and the Edge)
        std::uint32_t summon;          // SUMMON_EDGE / SUMMON_GAHZRANKA, 0 when the boss is not summoned
        std::array<std::uint32_t, 4> bodies;  // live creature entries (0 = unused)
    };
}

#endif  // _PLAYERBOT_ZULGURUBDATA_H
