/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonEventTables.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonRosterBuilders.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/RazorfenKraulData.h"

#include "Ai/Dungeon/DungeonClear/Data/DungeonBossInfo.h"
#include "Ai/Dungeon/DungeonClear/Data/DungeonWingRegistry.h"

#include <unordered_map>

// --- Razorfen Kraul (map 47), the rework ---------------------------------------
//
// Nine encounters (mod-dungeon-bosses src/RazorfenKraul; RazorfenKraulRework.h
// holds the instance contract this file reads, mirrored in RazorfenKraulData.h).
// One Finder entry (16, heroic 335, ending on Charlga) and two run wings on one
// connected map, each its own test row (rfk, rfk-lower):
//
//   The main route, `rfk` (the default wing; the Finder's), from the zone-in:
//     1. Roogug            moved onto the trunk (D1); the trunk pack the hides
//                          leave, 26 to 32 yd off, first (RoomAggroRegistry).
//     2. Death Speaker Jargba  his room's trash first (D2's list).
//     3. Aggem Thorncurse  moved onto the trunk (D3); the Defender and the two
//                          Champions before him first.
//     4. Overlord Ramtusk  the room below his dais first; the Spearhides are his
//                          band and come with him.
//     5. Earthcaller Halmgar (the 30% rare) when the instance rolled him up: no
//                          encounter row, so his anchor finishes on his slot 6
//                          DONE or on the saved roll reading absent. His arena's
//                          three first.
//     6. The ward door     an objective at the hall's mouth (event 2): clear the
//                          hall in front of the door (the keepers last, by
//                          distance), then hold until Agathelos has walked to his
//                          stop (GetData(120) == 2, D6's contract).
//        Agathelos the Raging  anchored at that stop, the hall's center
//                          (2081, 1995), not at his pen behind the door.
//     7. The Blind Hunter (the 30% rare) when up: slot 7 DONE or roll absent.
//     8. Charlga Razorflank   anchored at the ramp foot on the hall side: she
//                          walks down her ramp at the pull and fights in the hall
//                          (D8), so the party is brought to the foot, not up the
//                          narrow ramp onto her 8 x 8 platform. The run ends here.
//   The lower caves, `rfk-lower` (HANDOFF s7 #18 A), from the zone-in:
//     9. The Tainted Blood  the mini boss (D9), slot 8, no encounter row; his
//                          approach's three Agam'ar first. The run ends here.
//
// The DBC bits (Roogug 0, Aggem 1, Jargba 2, Ramtusk 3, Charlga 4, Agathelos 5)
// would take Aggem before Jargba and Charlga before Agathelos; the roster patch
// orders every anchor by the route's keys (RazorfenKraulData.h ORDER_*). Heroic
// keeps the normal entries and bits (1164-1169 copy them), so the patch's gate is
// Any.
//
// The fights' own jobs (the slicks, the Stolen Bodies, the boar spirits, the War
// Banner, the totems, Agathelos's Gore and Sweep, Charlga's pools, the Clots) are
// the boss mechanics registry's (BM descriptors): no step here touches one.
//
// What the clear must NOT do here:
//   * start Willix's defense (Q, ruling 40): a quest NPC in the lower caves, 261 yd
//     past the Tainted Blood; no row goes there and no step here is a Gossip;
//   * use the Vial of Tainted Blood (the hard mode, a human's choice) or drink a
//     tainted pool: no step here is a UseItem, the vial's SpellScript refuses a
//     bot user, and the tainted pool's Soak is human-only (D8H);
//   * click the ward door (21099, lock 85): only its SmartAI may open it, once the
//     keepers are dead, which is also what starts Agathelos's walk. Script-only
//     and navigation-ignored in DcEventDoorRegistry (the map's only door).

void RegisterRazorfenKraulEvents(std::vector<DungeonEvent>& out)
{
    namespace K = DcRazorfenKraul;

    // --- 1. The room pre-clears (RoomAggroRegistry rows) ---------------------
    // The Stockade shape: one Conditional gate, never latched, that holds each
    // room-aggro boss's pull until its room is empty.
    out.push_back(EventBuilder(K::MAP_ID, K::EVENT_ROOM_AGGRO, "Clear the room (room-aggro pre-clear)")
                      .Conditional(&DcRoomAggroPreClearCondition)
                      .KillCreature(/*room trash*/ 0)
                      .Build());

    // --- 2. The ward door: clear the hall, then wait for Agathelos's walk ----
    // The door's stock SmartAI (kept, s7 #14 A) opens it once no Ward Keeper lives
    // within 50 yd and sends Agathelos SetData(1, 0); D6 walks him from his pen to
    // the hall's center and reports Walking, then AtStop (saved, forward only).
    //   1. Settle on the hold spot (the anchor). A plain leading MoveTo marks the
    //      event started on its first drive, so the clear below may walk the tank
    //      into the hall (the stop clear's center is 30 yd from the hold, the
    //      keepers 50 to 54), out of the anchor's 5 yd ring, without the advance
    //      action hauling it back each tick (RB-83, DML D14). That exemption is
    //      the persistent latch's, so the event is Persistent (below).
    //   2. Clear round the hold first (F-1b, R-1-FW m-3): the bats at the mouth,
    //      30 to 50 yd from the stop, that the next circle misses and that would
    //      otherwise find the held party. Same entry filter and floor band.
    //   3. Clear the hall round his stop, entry-filtered to its stock trash so
    //      the sweep never reaches for Agathelos himself if he arrives mid-clear.
    //      Nearest first from the mouth: the Seer, the Guardians and the bats, then
    //      the keepers at the door, whose deaths open it.
    //   4. A by-entry backstop for the keepers (the gate), an instant no-op once
    //      both are dead.
    //   5. Hold at the hall's mouth, outside his 20 yd notice, until the walk
    //      reads AtStop; the boss anchor at the stop then pulls him. A pull during
    //      the walk is legal (D6: the walker stops; an evade homes him to the
    //      stop), so a party still near the door when he comes out just fights.
    //      A walk that never arrives is ended by the instance (F-1a's fallback
    //      places him at the stop and reports AtStop); the hold outlasts it
    //      (WARD_WAIT_TIMEOUT_MS), and the placement lands him 30 yd from the
    //      hold, outside his notice, so the anchor pulls him as after a walk.
    // Persistent (CLEAR1 (2026-12-12), bug 2): the leading MoveTo's "started"
    // exemption lives in the persistent latch (IsPersistentAnchoredEventActive),
    // so without it every step that walks the tank out of the 5 yd ring (the
    // engages, the judge hop to the stop, the keeper walk) dropped the
    // at-objective trigger, Advance hauled the tank back and Drive rewound the
    // event to step 0 (PITFALLS CP-29). Once started, a fight in the hall no
    // longer rewinds it: the clears are stateless gates already passed, and the
    // hold waits while the combat engine fights anything that arrives. The
    // objective also finishes on his slot's DONE, so a re-entered instance with
    // him dead never waits; with him alive at his stop (a reload past Penned
    // places him there) every step passes at once.
    out.push_back(EventBuilder(K::MAP_ID, K::EVENT_WARD_DOOR, "The ward door (wait for Agathelos's walk)")
                      .Anchored(K::ORDER_AGATHELOS)
                      .Persistent()
                      .MoveTo(K::WARD_HOLD.x, K::WARD_HOLD.y, K::WARD_HOLD.z, K::WARD_SETTLE_RADIUS)
                      .ClearRadius(K::WARD_HOLD.x, K::WARD_HOLD.y, K::WARD_HOLD.z, K::WARD_HOLD_CLEAR_RADIUS,
                                   K::WARD_CLEAR_ZBAND)
                          .OnlyEntries({ K::NPC_WARD_KEEPER, K::NPC_WARD_GUARDIAN, K::NPC_DEATHS_HEAD_SEER,
                                         K::NPC_KRAUL_BAT, K::NPC_GREATER_KRAUL_BAT })
                          .Timeout(300000)
                      .ClearRadius(K::AGATHELOS_STOP.x, K::AGATHELOS_STOP.y, K::AGATHELOS_STOP.z,
                                   K::WARD_CLEAR_RADIUS, K::WARD_CLEAR_ZBAND)
                          .OnlyEntries({ K::NPC_WARD_KEEPER, K::NPC_WARD_GUARDIAN, K::NPC_DEATHS_HEAD_SEER,
                                         K::NPC_KRAUL_BAT, K::NPC_GREATER_KRAUL_BAT })
                          .Timeout(300000)
                      .KillCreatureEngage(K::NPC_WARD_KEEPER, /*count (doc; "any alive")*/ 2,
                                          /*searchRadius*/ 40.0f)
                          .Timeout(120000)
                      .MoveToHoldUntilInstanceData(K::WARD_HOLD.x, K::WARD_HOLD.y, K::WARD_HOLD.z,
                                                   K::WARD_HOLD_RADIUS, K::DATA_AGATHELOS_WALK, K::WALK_AT_STOP)
                          .Timeout(K::WARD_WAIT_TIMEOUT_MS)
                      .Build());
}

// --- roster patch ----------------------------------------------------------
void RegisterRazorfenKraulRoster(std::vector<BossRosterPatch>& t)
{
    using namespace DcRoster;
    namespace K = DcRazorfenKraul;

    // THE MOVED BOSSES. Roogug and Aggem stand on the trunk (D1, D3's revs move
    // their spawns 87346 and 87357). Re-added with their own kill-bits at the new
    // spots, so the anchor is right whatever the database the index read.
    DungeonBossInfo roogug = MakeBossWithBit(K::NPC_ROOGUG, K::MAP_ID, "Roogug", K::ROOGUG_SPOT.x, K::ROOGUG_SPOT.y,
                                             K::ROOGUG_SPOT.z, K::SLOT_ROOGUG, K::ORDER_ROOGUG);
    DungeonBossInfo aggem = MakeBossWithBit(K::NPC_AGGEM, K::MAP_ID, "Aggem Thorncurse", K::AGGEM_SPOT.x,
                                            K::AGGEM_SPOT.y, K::AGGEM_SPOT.z, K::SLOT_AGGEM, K::ORDER_AGGEM);

    // THE RARES. No DungeonEncounter row, so BossSpawnIndex never lists them.
    // Each is a boss finished by its slot (the kill) OR by the saved roll reading
    // absent: an absent rare is a finished anchor, never a stall. Not
    // optionalByDesign (an optional anchor starts skipped and the run would pass
    // one that is up).
    DungeonBossInfo halmgar = MakeBoss(K::NPC_HALMGAR, K::MAP_ID, "Earthcaller Halmgar", K::HALMGAR_SPOT.x,
                                       K::HALMGAR_SPOT.y, K::HALMGAR_SPOT.z, /*completionFrom*/ 0, K::ORDER_HALMGAR,
                                       static_cast<int32>(K::SLOT_HALMGAR));
    halmgar.doneInstanceDataId = static_cast<int32>(K::DATA_HALMGAR_ROLL);
    halmgar.doneInstanceDataValue = K::RARE_ABSENT;

    DungeonBossInfo hunter = MakeBoss(K::NPC_BLIND_HUNTER, K::MAP_ID, "Blind Hunter", K::BLIND_HUNTER_SPOT.x,
                                      K::BLIND_HUNTER_SPOT.y, K::BLIND_HUNTER_SPOT.z, /*completionFrom*/ 0,
                                      K::ORDER_BLIND_HUNTER, static_cast<int32>(K::SLOT_BLIND_HUNTER));
    hunter.doneInstanceDataId = static_cast<int32>(K::DATA_HUNTER_ROLL);
    hunter.doneInstanceDataValue = K::RARE_ABSENT;

    // THE WARD DOOR (event 2): a travel objective at the hall's mouth, sharing
    // Agathelos's key (an objective sorts before a boss at the same key). Finished
    // by the event, or by his slot's DONE (read live).
    DungeonBossInfo wardDoor = MakeObjective(OBJ(K::OBJ_WARD_DOOR), /*encounterIndex*/ K::SLOT_AGATHELOS, K::MAP_ID,
                                             "The ward door (wait for Agathelos)", K::WARD_HOLD.x, K::WARD_HOLD.y,
                                             K::WARD_HOLD.z, K::WARD_ARRIVE_RADIUS, /*gateEntry*/ 0, /*hook*/ 0,
                                             K::EVENT_WARD_DOOR, K::ORDER_AGATHELOS);
    wardDoor.doneBossStateIndex = static_cast<int32>(K::SLOT_AGATHELOS);

    // AGATHELOS. His spawn is his pen behind the shut door; the derived anchor
    // there would route the party at the door. Re-added with his kill-bit at his
    // stop in the hall, where he is fought.
    DungeonBossInfo agathelos = MakeBossWithBit(K::NPC_AGATHELOS, K::MAP_ID, "Agathelos the Raging",
                                                K::AGATHELOS_STOP.x, K::AGATHELOS_STOP.y, K::AGATHELOS_STOP.z,
                                                K::SLOT_AGATHELOS, K::ORDER_AGATHELOS);

    // CHARLGA. Anchored at the ramp foot on the hall side (D8: she walks down at
    // the pull and fights in the hall). The boss rung finds her on her platform by
    // entry and tags her from the ramp; the party waits at the foot.
    DungeonBossInfo charlga = MakeBossWithBit(K::NPC_CHARLGA, K::MAP_ID, "Charlga Razorflank", K::CHARLGA_RAMP_FOOT.x,
                                              K::CHARLGA_RAMP_FOOT.y, K::CHARLGA_RAMP_FOOT.z, K::SLOT_CHARLGA,
                                              K::ORDER_CHARLGA);

    // THE TAINTED BLOOD (the lower caves' wing only). No encounter row: finished
    // by his slot 8.
    DungeonBossInfo tainted = MakeBoss(K::NPC_TAINTED_BLOOD, K::MAP_ID, "The Tainted Blood", K::TAINTED_BLOOD_SPOT.x,
                                       K::TAINTED_BLOOD_SPOT.y, K::TAINTED_BLOOD_SPOT.z, /*completionFrom*/ 0,
                                       K::ORDER_TAINTED_BLOOD, static_cast<int32>(K::SLOT_TAINTED_BLOOD));

    BossRosterPatch p;
    p.mapId = K::MAP_ID;
    p.reorder = {
        { K::NPC_JARGBA, K::ORDER_JARGBA },
        { K::NPC_RAMTUSK, K::ORDER_RAMTUSK },
    };
    // The moved, the re-anchored and the never-derived: one anchor each, whatever
    // the database listed.
    p.remove = { K::NPC_ROOGUG, K::NPC_AGGEM, K::NPC_AGATHELOS, K::NPC_CHARLGA, K::NPC_HALMGAR,
                 K::NPC_BLIND_HUNTER, K::NPC_TAINTED_BLOOD };
    p.add = { roogug, aggem, halmgar, wardDoor, agathelos, hunter, charlga, tainted };
    t.push_back(std::move(p));
}

// --- wing layout -------------------------------------------------------------
void RegisterRazorfenKraulWings(std::unordered_map<uint32, DungeonWingLayout>& store)
{
    // One connected map with a there-and-back branch (the Wailing Caverns shape):
    // the wing is chosen per RUN (WingSelect::Explicit, see DcRunWing). The
    // queue-fill latches the main route from Finder 16 / 335, a test row or
    // `dc on <wing>` picks one by hand, and anything else runs the main route, the
    // default wing. No region rows: the lower caves leave the trunk 134 yd from
    // the zone-in, so a fallback by position would guess.
    //
    // The main route ends on Charlga (bit 4), its mask the six DBC bits; the lower
    // caves end on the Tainted Blood, who has no bit (mask 0: the wing's kill is
    // his slot and his corpse).
    namespace K = DcRazorfenKraul;
    using DcRoster::OBJ;
    store[K::MAP_ID] = {true, {
        {"Razorfen Kraul (the lower caves)", {
            K::NPC_TAINTED_BLOOD,
        }, "rfk-lower", /*lfgDungeonId*/ 0, /*terminalBossEntry*/ K::NPC_TAINTED_BLOOD, /*encounterMask*/ 0},
        {"Razorfen Kraul", {
            K::NPC_ROOGUG,
            K::NPC_JARGBA,
            K::NPC_AGGEM,
            K::NPC_RAMTUSK,
            K::NPC_HALMGAR,
            OBJ(K::OBJ_WARD_DOOR),
            K::NPC_AGATHELOS,
            K::NPC_BLIND_HUNTER,
            K::NPC_CHARLGA,
        }, "rfk", K::LFG_NORMAL, /*terminalBossEntry*/ K::NPC_CHARLGA, K::MAIN_ENCOUNTER_MASK, K::LFG_HEROIC},
    }, WingSelect::Explicit, /*defaultWing*/ "rfk"};
}
