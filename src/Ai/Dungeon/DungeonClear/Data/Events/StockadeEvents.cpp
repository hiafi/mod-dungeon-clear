/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonEventTables.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonRosterBuilders.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/StockadeData.h"

// --- The Stockade (map 34), the rework ---------------------------------------
//
// Six encounters (mod-dungeon-bosses src/Stockade; StockadeRework.h holds the
// instance contract this file reads, mirrored in StockadeData.h). One Finder
// section (12, heroic 328), one run from the entrance ramp, the spec's kill order:
//
//   1. Targorr the Dread    his dead-end room north of the cross corridor; the
//                           Prisoner and the Captive wandering beside him and the
//                           Captive by his door first (RoomAggroRegistry).
//   2. Bruegal Ironknuckle  the 30% rare, only when the instance rolled him
//                           present (DATA_BRUEGAL_ROLL, saved): no encounter row,
//                           so his anchor is finished by his own slot 5 or by the
//                           roll reading absent. The cell's trash first.
//   3. Dextren Ward         his chamber off the west hall; the chamber's crowd and
//                           the hall in front of it first.
//   4. Kam Deepfury         his room off the east wing corridor; its four
//                           wanderers first (one stands on trail 3's start).
//   5. Hamhock              the round hall; the units at its doors and in its two
//                           dead-end arms first (Bazil fights in this hall too).
//   6. Bazil Thredd         summoned at Hamhock's death with his Insurgent and
//                           Convict in his chamber (no DB spawn). The party waits
//                           for the summon at the hall's center (objective + event
//                           2), drags the two companions out to the hall
//                           (RoomAggroRegistry), then the tank pulls him in his
//                           chamber; he runs out through his door and fights at
//                           the hall's center (user ruling #20), where the party
//                           already stands.
//
// The DBC bits (Targorr 0, Kam 1, Hamhock 2, Bazil 3, Dextren 4) would take Kam
// before Dextren; the roster patch reorders the four derived bosses (their bits
// stay, so the kill mask still completes them) and adds Bruegal and Bazil.
// Heroic keeps the normal entries and bits (1135-1139 copy them), so the patch's
// gate is Any.
//
// The hostages and the guards are combat work for the boss fights (the BM
// registry and the descriptors carry them), not clear work: nothing here walks
// to a hostage, frees one or counts them.
//
// What the clear must NOT do here:
//   * talk to the dialogue guard (301528, heroic, across Hamhock's hall): his
//     gossip arms Storm the Room, the hard mode, a human's choice. No step here is
//     a Gossip, and the clear gossips nothing on its own;
//   * target a Captured Stockade Guard (301520, faction 35, not selectable), a
//     door roster guard (301527, faction 35, immune) or a freed guard fighting
//     beside the party (faction 495, the escortee's): none of them is hostile to
//     either team, and every clear-side scan (the room pre-clears included, whose
//     rows carry no member whitelist) gates on IsHostileTo;
//   * pick the build's props (the kegs 301524 and sparks 301523, the Dead Inmates
//     301525, the chain anchors and the stalkers 301536-301539): not selectable,
//     so IsPossibleTarget drops them.
//
// The first hall's forced Advanced pulls (RouteSweepRegistry, map 34) stay as
// they are: the cells flank the corridor on both sides.
void RegisterStockadeEvents(std::vector<DungeonEvent>& out)
{
    namespace S = DcStockade;

    // --- 1. The room pre-clears (every boss's room) ---------------------------
    // The Scarlet Monastery shape: one Conditional gate, never latched, that holds
    // each room-aggro boss's pull until its room is empty.
    out.push_back(EventBuilder(S::MAP_ID, S::EVENT_ROOM_AGGRO, "Clear the room (room-aggro pre-clear)")
                      .Conditional(&DcRoomAggroPreClearCondition)
                      .KillCreature(/*room trash*/ 0)
                      .Build());

    // --- 2. Bazil's arrival (after Hamhock) -----------------------------------
    // The instance summons Bazil and his companions within one update of Hamhock's
    // DONE (2s after a reload). Without this gate the picker could read his anchor
    // with no live creature for an update and walk on into his chamber; with it the
    // party stands at the hall's center, his fight's floor, until he exists, and
    // only then does the room pre-clear see his companions. The objective is
    // finished by his slot too, so a re-entered instance with him dead never waits.
    out.push_back(EventBuilder(S::MAP_ID, S::EVENT_BAZIL_ARRIVAL, "Bazil Thredd's arrival (after Hamhock)")
                      .Anchored(S::ORDER_BAZIL)
                      .WaitForSpawn(S::NPC_BAZIL, /*wantAlive*/ true, S::BAZIL_SPAWN_TIMEOUT_MS)
                      .Build());
}

// --- roster patch ----------------------------------------------------------
void RegisterStockadeRoster(std::vector<BossRosterPatch>& t)
{
    using namespace DcRoster;
    namespace S = DcStockade;

    // BRUEGAL, the rare. No DungeonEncounter row (ruling 3), so BossSpawnIndex never
    // lists him. Added as a boss finished by the instance's slot 5 (his kill) OR by
    // the saved roll reading absent: an absent Bruegal is a finished anchor, never a
    // stall, and a present one is a plain pull in his cell. Not optionalByDesign: an
    // optional anchor starts in the skipped set, so the run would pass him even when
    // he is up (the acceptance clear wants him dead when he is up).
    DungeonBossInfo bruegal = MakeBoss(S::NPC_BRUEGAL, S::MAP_ID, "Bruegal Ironknuckle", S::BRUEGAL_SPAWN.x,
                                       S::BRUEGAL_SPAWN.y, S::BRUEGAL_SPAWN.z, /*completionFrom*/ 0,
                                       S::ORDER_BRUEGAL, static_cast<int32>(S::SLOT_BRUEGAL));
    bruegal.doneInstanceDataId = static_cast<int32>(S::DATA_BRUEGAL_ROLL);
    bruegal.doneInstanceDataValue = S::BRUEGAL_ABSENT;

    // BAZIL. His DB spawn is gone (the instance summons him), so BossSpawnIndex
    // cannot derive him either; his encounter (539, heroic 1139) is a kill credit on
    // bit 3, so the kill mask completes him. Anchored at his summon spot.
    DungeonBossInfo bazil = MakeBossWithBit(S::NPC_BAZIL, S::MAP_ID, "Bazil Thredd", S::BAZIL_SPAWN.x,
                                            S::BAZIL_SPAWN.y, S::BAZIL_SPAWN.z, S::BIT_BAZIL, S::ORDER_BAZIL);

    // His arrival: a travel objective at the hall's center whose event waits for
    // the summon. It shares his key and sorts before him.
    DungeonBossInfo arrival = MakeObjective(OBJ(S::OBJ_BAZIL_ARRIVAL), /*encounterIndex*/ S::BIT_BAZIL, S::MAP_ID,
                                            "Bazil Thredd's arrival (the hall)", S::HALL_CENTER.x, S::HALL_CENTER.y,
                                            S::HALL_CENTER.z, S::BAZIL_ARRIVAL_RADIUS, /*gateEntry*/ 0, /*hook*/ 0,
                                            S::EVENT_BAZIL_ARRIVAL, S::ORDER_BAZIL);
    arrival.doneBossStateIndex = static_cast<int32>(S::SLOT_BAZIL);

    BossRosterPatch p;
    p.mapId = S::MAP_ID;
    p.reorder = {
        { S::NPC_TARGORR, S::ORDER_TARGORR },
        { S::NPC_DEXTREN, S::ORDER_DEXTREN },
        { S::NPC_KAM, S::ORDER_KAM },
        { S::NPC_HAMHOCK, S::ORDER_HAMHOCK },
    };
    // A database that still spawns Bazil (before the build's rev) would derive him
    // at his old spot as well: one anchor only.
    p.remove = { S::NPC_BAZIL, S::NPC_BRUEGAL };
    p.add = { bruegal, arrival, bazil };
    t.push_back(std::move(p));
}
