/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonEventTables.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonRosterBuilders.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/SunkenTempleData.h"
#include "Ai/Dungeon/DungeonClear/Data/DungeonWingRegistry.h"
#include "Ai/Dungeon/DungeonClear/Overrides/BossRosterRegistry.h"

#include <unordered_map>

// --- Sunken Temple (the Temple of Atal'Hakkar, map 109), the rework ------------------------------------------------
//
// Eight encounters (mod-dungeon-bosses src/SunkenTemple; SunkenTempleRework.h holds the instance contract this file
// reads, mirrored in SunkenTempleData.h). Two Finder sections and an optional wing on one connected map, each its
// own run wing, plus the whole dungeon (HANDOFF s3.12, s7 #6, #7 A, #33 A). Every row starts at the zone-in. Bots
// never jump (s7 #7 A): the ring and the main level are separate runs, the wing is reached by the ramp.
//
//   The ring (sunk-ring; LFG 341, heroic 343), B-first: up stair B, then south along the east straight.
//     1. Dreamscythe      his runway; the R1 re-home pack 8 yd past the mist line first (room row).
//     2. The pair         Hazzas is the anchor and the pull (D3): Morphaz is passive in phase 2 and nobody but a
//                         dreamer sees him; the pool kills both, so slots 5 and 6 read DONE together. Morphaz is
//                         not an anchor.
//     3. Weaver           her spot at the ring's north end. The section ends here.
//   The main level (sunk-main; LFG 28, heroic 342): the east stair, the disc, the lair.
//     4. Jammal'an        the lair packs first (room row); Ogom comes with him. Slot 3 reads DONE at the second
//                         death (encounter 488 / 1197 is a spell credit now, so the derived roster never lists him:
//                         he is re-added on bit 3).
//     5. The Avatar       the start object (event 2): any member out of combat uses it, he lands 5 s later at the
//                         focus and engages everyone in his room; the doors shut at the use and open at his death or
//                         a wipe, and a wipe readies the object again.
//     6. The Shade        not selectable until slot 3 is DONE (the route already has it); a plain pull. The section
//                         ends here.
//   The wing (sunk-wing; no Finder entry): from the zone-in down the ramp to the Altar, then down to the pit.
//     7. Atal'alarion     in the pit at the ramp's foot; no pre-clear, no door, no hold. The run ends here.
//   The whole dungeon (sunk, the default wing; alias st) runs all seven in this order: the ring, back down the
//   stairs, the main level, then the wing by the ramp.
//
// Heroic keeps the normal entries and bits (1193-1200 copy them), so the patch's gate is Any. The fights' own jobs
// are the boss mechanics registry's (BM descriptors); no step here touches one. The only holds are the room
// pre-clear's (stands down when the room is empty) and the Avatar event's (its last hold ends at slot 7 DONE and
// rewinds on a wipe, which also opens the doors).
//
// What the clear must NOT do here (rule 160; both hard modes are a human's or a GM's):
//   * use the Essence Font (148512) or its twin (301629): Wake the Dreamer, the Shade's hard mode;
//   * click a statue (148830-148835) or the Altar of Hakkar (148836): The Wardens Return, Atal'alarion's hard
//     mode, and its puzzle; take the Idol (148838);
//   * kill a statue Defender (5712-5717; DcNeverTargetRegistry rows) or pull a statue guard pack (P085, P086, P088,
//     P089, P094, P095; no anchor or step sits on the statue level);
//   * jump: into the pit, off a balcony or off the ring;
//   * send the GM arms (data 191, 192) or read either armed flag to act on it;
//   * attack an insane teammate (the Avatar's plague; PB-ST's guard).
// No event step names any of those, and no roster anchor sits on them (t/TestSunkenTemple.cpp pins it).

void RegisterSunkenTempleEvents(std::vector<DungeonEvent>& out)
{
    namespace S = DcSunkenTemple;

    // --- 1. The room pre-clears (RoomAggroRegistry rows) --------------------------------------------------------
    // The Stockade shape: one Conditional gate, never latched, that holds each room-aggro boss's pull until its room
    // is empty (Dreamscythe's runway pack, Jammal'an's lair). It stands down the moment the room reads empty.
    out.push_back(EventBuilder(S::MAP_ID, S::EVENT_ROOM_AGGRO, "Clear the room (room-aggro pre-clear)")
                      .Conditional(&DcRoomAggroPreClearCondition)
                      .KillCreature(/*room trash*/ 0)
                      .Build());

    // --- 2. The Avatar of Hakkar (the start object), ANCHORED ---------------------------------------------------
    // Anchored at OBJ(1), after Jammal'an and before the Avatar's boss row (same key: the objective sorts first).
    // The Uldaman altar shape (the Archaedas altar and the Lost Dwarves' stack):
    //   1) the pack leash holds the party on the leader (the doors shut at the use and keep anyone outside out);
    //   2) onto the focus;
    //   3) clear the room: the two Frostwing pairs just outside the south door (the route meets them there anyway;
    //      a pull still running at the use would make the object refuse a fighting user);
    //   4) back onto the focus and use the start object (UseGO is idempotent: once used it reads ACTIVE and not
    //      selectable, so a gap that re-runs the list never clicks twice);
    //   5) wait out the 5 s countdown (slot 7 reads NOT_STARTED until he lands, and the gate would rewind on it);
    //   6) the use took: slot 7 reads IN_PROGRESS (or DONE); NOT_STARTED (a refused use, or nobody left in the room
    //      at the 5 s mark) rewinds to 1) and the object is used again;
    //   7) his fight, to his death; a wipe (slot 7 back to NOT_STARTED, the doors open, the object ready) rewinds to
    //      1).
    // PERSISTENT; the objective also finishes on slot 7 reading DONE.
    out.push_back(EventBuilder(S::MAP_ID, S::EVENT_AVATAR, "Summon the Avatar of Hakkar (the start object)")
                      .Anchored(S::ORDER_AVATAR)
                      .Persistent()
                      .PackLeash(S::AVATAR_STACK_RADIUS)
                      .MoveTo(S::AVATAR_FOCUS.x, S::AVATAR_FOCUS.y, S::AVATAR_FOCUS.z, S::AVATAR_STAND_RADIUS)
                      .ClearRadius(S::AVATAR_FOCUS.x, S::AVATAR_FOCUS.y, S::AVATAR_FOCUS.z, S::AVATAR_CLEAR_RADIUS,
                                   S::AVATAR_CLEAR_ZBAND)
                          .Timeout(S::AVATAR_CLEAR_TIMEOUT_MS)
                      .MoveTo(S::AVATAR_FOCUS.x, S::AVATAR_FOCUS.y, S::AVATAR_FOCUS.z, S::AVATAR_STAND_RADIUS)
                      .UseGO(S::GO_AVATAR_FOCUS, S::AVATAR_USE_SEARCH)
                      .Wait(S::AVATAR_LAND_WAIT_MS)
                      .MoveToHoldUntilBossState(S::AVATAR_FOCUS.x, S::AVATAR_FOCUS.y, S::AVATAR_FOCUS.z,
                                                S::AVATAR_HOLD_RADIUS, S::SLOT_AVATAR,
                                                DcBossStateBit(S::STATE_IN_PROGRESS) |
                                                    DcBossStateBit(S::STATE_DONE))
                          .RestartOnBossState(DcBossStateBit(S::STATE_NOT_STARTED) |
                                              DcBossStateBit(S::STATE_FAIL))
                          .Timeout(S::AVATAR_START_TIMEOUT_MS)
                      .MoveToHoldUntilBossState(S::AVATAR_FOCUS.x, S::AVATAR_FOCUS.y, S::AVATAR_FOCUS.z,
                                                S::AVATAR_HOLD_RADIUS, S::SLOT_AVATAR,
                                                DcBossStateBit(S::STATE_DONE))
                          .RestartOnBossState(DcBossStateBit(S::STATE_NOT_STARTED) |
                                              DcBossStateBit(S::STATE_FAIL))
                          .Timeout(S::AVATAR_FIGHT_TIMEOUT_MS)
                      .Build());
}

// --- roster patch ---------------------------------------------------------------------------------------------------
// Every anchor on the route's key (S::ORDER_*), never by DBC bit. The derived roster holds the bosses credited by a
// kill with a static spawn: Atal'alarion (bit 0), Dreamscythe (1), Weaver (2), Morphaz (5), Hazzas (6) and the Shade
// (8), plus Jammal'an (3) until the deploy makes his encounter a spell credit. Final order:
//   1 Dreamscythe | 2 the pair (Hazzas) | 3 Weaver | 4 Jammal'an | 5 the Avatar (objective, then boss) |
//   6 the Shade | 7 Atal'alarion.
void RegisterSunkenTempleRoster(std::vector<BossRosterPatch>& t)
{
    using namespace DcRoster;
    namespace S = DcSunkenTemple;

    // DREAMSCYTHE and WEAVER: S0 moved both from the stock flight paths to the ring's floor ([GPS] spots, still,
    // phase 1). Re-added with their own bits at those spots, so the anchor never follows a stale spawn row.
    DungeonBossInfo dreamscythe = MakeBossWithBit(S::NPC_DREAMSCYTHE, S::MAP_ID, "Dreamscythe", S::DREAMSCYTHE_SPOT.x,
                                                  S::DREAMSCYTHE_SPOT.y, S::DREAMSCYTHE_SPOT.z, S::SLOT_DREAMSCYTHE,
                                                  S::ORDER_DREAMSCYTHE);
    DungeonBossInfo weaver = MakeBossWithBit(S::NPC_WEAVER, S::MAP_ID, "Weaver", S::WEAVER_SPOT.x, S::WEAVER_SPOT.y,
                                             S::WEAVER_SPOT.z, S::SLOT_WEAVER, S::ORDER_WEAVER);

    // THE PAIR: one stop (D3). Hazzas is the pull and the anchor, on his own bit 6 (the pool kills both, so bit 5
    // lands in the same tick). Morphaz is removed: passive in phase 2, he is no bot's target, and an anchor on him
    // would wait on a unit the party cannot see.
    DungeonBossInfo hazzas = MakeBossWithBit(S::NPC_HAZZAS, S::MAP_ID, "Morphaz and Hazzas", S::HAZZAS_SPAWN.x,
                                             S::HAZZAS_SPAWN.y, S::HAZZAS_SPAWN.z, S::SLOT_HAZZAS, S::ORDER_PAIR);

    // JAMMAL'AN and OGOM: one entry on bit 3 (D4), at his spawn. Encounter 488 / 1197 completes on spell 224500 at
    // the second death, so BossSpawnIndex drops him once the deploy is in (the Drak'Tharon Keep Tharon'ja case);
    // before it, he is derived on a kill credit and the remove keeps him single.
    DungeonBossInfo jammalan = MakeBossWithBit(S::NPC_JAMMALAN, S::MAP_ID, "Jammal'an the Prophet",
                                               S::JAMMALAN_SPAWN.x, S::JAMMALAN_SPAWN.y, S::JAMMALAN_SPAWN.z,
                                               S::SLOT_JAMMALAN, S::ORDER_JAMMALAN);

    // THE AVATAR: summoned, never spawned, so never derived. The start object's event (2) is the objective at the
    // focus, finished on slot 7 reading DONE (read live: a re-entered instance never replays a won fight, and while
    // slot 7 reads IN_PROGRESS the stuck-combat breaker stands down). His boss row on bit 7 sits at the same key
    // behind it, so the record lists him; it is finished by the time the objective is.
    DungeonBossInfo avatarStart = MakeObjective(OBJ(S::OBJ_AVATAR), /*encounterIndex*/ S::SLOT_AVATAR, S::MAP_ID,
                                                "The Avatar of Hakkar (the start object)", S::AVATAR_FOCUS.x,
                                                S::AVATAR_FOCUS.y, S::AVATAR_FOCUS.z, S::AVATAR_ARRIVE_RADIUS,
                                                /*gateEntry*/ 0, /*hook*/ 0, S::EVENT_AVATAR, S::ORDER_AVATAR);
    avatarStart.doneBossStateIndex = static_cast<int32>(S::SLOT_AVATAR);
    DungeonBossInfo avatar = MakeBossWithBit(S::NPC_AVATAR_OF_HAKKAR, S::MAP_ID, "Avatar of Hakkar", S::AVATAR_FOCUS.x,
                                             S::AVATAR_FOCUS.y, S::AVATAR_FOCUS.z, S::SLOT_AVATAR, S::ORDER_AVATAR);

    BossRosterPatch p;
    p.mapId = S::MAP_ID;
    p.reorder = {
        { S::NPC_SHADE_OF_ERANIKUS, S::ORDER_SHADE },
        { S::NPC_ATALALARION, S::ORDER_ATALALARION },
    };
    // The re-anchored and the never-anchored: one anchor each, whatever the database listed.
    p.remove = { S::NPC_DREAMSCYTHE, S::NPC_WEAVER, S::NPC_MORPHAZ, S::NPC_HAZZAS, S::NPC_JAMMALAN,
                 S::NPC_AVATAR_OF_HAKKAR };
    p.add = { dreamscythe, hazzas, weaver, jammalan, avatarStart, avatar };
    t.push_back(std::move(p));
}

// --- wing layout ----------------------------------------------------------------------------------------------------
void RegisterSunkenTempleWings(std::unordered_map<uint32, DungeonWingLayout>& store)
{
    using DcRoster::OBJ;
    namespace S = DcSunkenTemple;

    // One connected interior: two Finder sections and the optional wing. The wing is chosen per RUN
    // (WingSelect::Explicit, see DcRunWing): the queue-fill latches the LFG dungeon's section (its normal or heroic
    // entry), a test row or `dc on <wing>` picks one by hand. Anything else runs the whole dungeon, the default wing,
    // which sits last so WingOf / WingName still label each boss with its section. No wing region: the zone-in
    // reaches every boss without a jump.
    //
    // Each section ends on its last boss (Weaver, the Shade: the Finder credits, SunkenTempleRework.h kSectionEnd;
    // Atal'alarion ends the wing). The full clear has no terminal boss: it is complete when its list is. The masks
    // are the sections' DungeonEncounter bits.
    store[S::MAP_ID] = {true, {
        {"Sunken Temple (The Ring)", {
            S::NPC_DREAMSCYTHE,
            S::NPC_HAZZAS,          // the pair (Morphaz dies in the same pool)
            S::NPC_WEAVER,
        }, "sunk-ring", S::LFG_RING, /*terminalBossEntry*/ S::NPC_WEAVER, S::ENCOUNTER_MASK_RING, S::LFG_RING_HEROIC},
        {"Sunken Temple (Main Level)", {
            S::NPC_JAMMALAN,
            OBJ(S::OBJ_AVATAR),     // the start object and his fight (event 2)
            S::NPC_AVATAR_OF_HAKKAR,
            S::NPC_SHADE_OF_ERANIKUS,
        }, "sunk-main", S::LFG_MAIN, /*terminalBossEntry*/ S::NPC_SHADE_OF_ERANIKUS, S::ENCOUNTER_MASK_MAIN,
           S::LFG_MAIN_HEROIC},
        {"Sunken Temple (Atal'alarion)", {
            S::NPC_ATALALARION,
        }, "sunk-wing", /*lfgDungeonId*/ 0, /*terminalBossEntry*/ S::NPC_ATALALARION, S::ENCOUNTER_MASK_WING},
        {"Sunken Temple", {
            S::NPC_DREAMSCYTHE,
            S::NPC_HAZZAS,
            S::NPC_WEAVER,
            S::NPC_JAMMALAN,
            OBJ(S::OBJ_AVATAR),
            S::NPC_AVATAR_OF_HAKKAR,
            S::NPC_SHADE_OF_ERANIKUS,
            S::NPC_ATALALARION,
        }, "sunk"},
    }, WingSelect::Explicit, /*defaultWing*/ "sunk"};
}
