/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonEventTables.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonRosterBuilders.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DireMaulData.h"
#include "Ai/Dungeon/DungeonClear/Data/DungeonWingRegistry.h"

#include "GameObject.h"
#include "Log.h"
#include "Player.h"
#include "Playerbots.h"
#include "SharedDefines.h"
#include "Timer.h"

#include <atomic>
#include <unordered_map>

// --- Dire Maul (map 429), the rework ---------------------------------------
// Three Finder sections on one map (East 34 / 329, West 36 / 330, North 38 / 331),
// each a run of its own: the wing layout below filters every run to its section,
// and nothing here reads another section's state. The instance contract is
// mirrored in DireMaulData.h (namespace DcDireMaul).
//
// What the rework changed for the clear:
//   - East: unchanged mechanics on the path. Zevrim's DONE writes data 0 = 1,
//     which brings Ironbark the Redeemed; his gossip opens the Conservatory Door
//     (event 1). The Fel-Ripe Pods (the hard mode) are a human's choice: no step
//     here ever uses a pod.
//   - West: the stock Crystal Generators are gone. Immol'thar's force field
//     (179503) opens at the Prince's DONE, so the clear kills the Prince before
//     Immol'thar (D8), and the pylon events 4 to 8 and objectives 2 to 7 are
//     retired. The two West Crescent doors open freely now (lock 0, flags 32);
//     events 9 and 10 stay as a harmless backstop. The Arcane Limiter (the hard
//     mode) is never used.
//   - North: the five henchmen may YIELD instead of dying. A yield sets the
//     henchman's slot DONE and credits his encounter (the instance's CommitYield),
//     so the anchor ends on the mask bit or the slot, never on a corpse; a
//     yielded henchman stays alive and friendly. Cho'Rush joins the King and is
//     credited at the King's DONE: never an anchor. Kromcrush's gossip (Da Court,
//     the hard mode) is never used.
//
// Ironbark (event 1). Alzzin's grove is sealed behind the Conservatory Door (GO
// 176907), which the party cannot open. Ironbark the Redeemed (14241), at the west
// entrance corridor, opens it: pick his single gossip option and his SmartAI walks
// him east to the door and, about 7s after arriving, swings it open (data 0 = 2),
// then despawns. Gossip to open is about 20 to 30s.
//
// Anchored (not Conditional like the on-path doors): the tank is far away in the
// southern boss chamber when this becomes relevant, and a Conditional Gossip step
// has no long-range navigation (HopTo only). The anchored objective lets boss-nav
// deliver the tank to Ironbark first (ordered just after Zevrim, before Alzzin);
// then this gossips him and waits for the door. While WaitForGOState holds, the
// tank stays at Ironbark's anchor and Ironbark walks east himself. Holding the run
// here also keeps the DC door machinery from force-opening the lock-free door
// (which would bypass Ironbark) or auto-pausing on the door-blocked timeout.
//
// Persistent so a combat tick-gap can't rewind to step 0 and re-gossip (Ironbark
// drops his gossip flag on the first select). SkipIfTargetMissing lets the gossip
// step skip once he has walked off; Optional degrades a non-firing script to the
// normal door-blocked stall.

namespace
{
    bool GordokCourtyardDoor(Player* bot, AiObjectContext* context);
    bool GordokInnerDoor(Player* bot, AiObjectContext* context);
    bool CrescentDoorLower(Player* bot, AiObjectContext* context);
    bool CrescentDoorUpper(Player* bot, AiObjectContext* context);
}

void RegisterDireMaulEvents(std::vector<DungeonEvent>& out)
{
    namespace D = DcDireMaul;

    out.push_back(EventBuilder(D::MAP_ID, D::EVENT_IRONBARK, "Ironbark opens the Conservatory Door")
                      .Anchored(/*orderIndex, doc-only*/ 4)
                      .Gossip(D::NPC_IRONBARK_REDEEMED, /*option*/ 0, /*searchRadius*/ 20.0f)
                          .SkipIfTargetMissing()
                      // Ironbark's SmartAI opens the door with SetGoState(2) =
                      // GO_STATE_ACTIVE_ALTERNATIVE (not the usual ACTIVE=0), so
                      // wait for 2. Wide search: the tank holds at Ironbark's
                      // spawn while the door is ~187 yds east down the corridor,
                      // far beyond the 20yd GO-search default.
                      .WaitForGOState(D::GO_CONSERVATORY_DOOR,
                                      /*GO_STATE_ACTIVE_ALTERNATIVE*/ 2,
                                      /*timeout*/ 90000, /*searchRadius*/ 250.0f)
                      .Persistent()
                      .Optional()
                      .Build());

    // --- Dire Maul North: Gordok Courtyard & Inner Doors -------------------
    // The North section is gated by two doors the party can't path through while
    // shut: the Gordok Courtyard Door (GO 177219) at the front of the courtyard
    // and the Gordok Inner Door (GO 177217) before King Gordok's chamber. Both
    // are GAMEOBJECT_TYPE_DOOR with SmartGameObjectAI: a gossip-hello SET_INST_DATA
    // (data 3 = 1 courtyard / 2 inner) and the door's own On-Update
    // GO_SET_GO_STATE(0) swings it to GO_STATE_ACTIVE; autoclose is off so it
    // stays open. GameObject::Use() fires the AI's GossipHello BEFORE any lock/key
    // check, so a plain UseGO opens them, even though both carry GO_FLAG_LOCKED
    // (DcEventDoorRegistry also exempts them, the belt to these braces).
    //
    // CONDITIONAL, not Anchored: these doors sit directly ON the corridor, so an
    // anchored objective-arrive cannot fire (the shut door truncates the route
    // short of any anchor at it) and the door-blocked stall would park the tank.
    // The door-blocked trigger stands down only when a CONDITIONAL event is due
    // (relevance 31 > 22), so an on-path door must be conditional to preempt it.
    // The door-blocked action MoveTo-delivers the tank to the door first; the
    // condition scan is kept tight (= the UseGO search radius) so that delivery
    // happens before the condition goes true. Open state is GO_STATE_ACTIVE (0).
    // Optional so a misfire degrades to the normal door-blocked stall.
    //
    // PanelAfterBoss anchors each door to a North boss: it sorts the panel row
    // (the courtyard door after Fengus, the inner door after Slip'kik) AND scopes
    // the row to the North section, so these events don't surface in the East or
    // West panels.
    out.push_back(EventBuilder(D::MAP_ID, D::EVENT_COURTYARD_DOOR, "Open the Gordok Courtyard Door")
                      .Conditional(&GordokCourtyardDoor)
                      .UseGO(D::GO_GORDOK_COURTYARD, /*searchRadius*/ 25.0f)
                      .WaitForGOState(D::GO_GORDOK_COURTYARD, /*GO_STATE_ACTIVE*/ 0,
                                      /*timeout*/ 30000, /*searchRadius*/ 25.0f)
                      .PanelAfterBoss(D::NPC_FENGUS)
                      .Optional()
                      .Build());

    out.push_back(EventBuilder(D::MAP_ID, D::EVENT_INNER_DOOR, "Open the Gordok Inner Door")
                      .Conditional(&GordokInnerDoor)
                      .UseGO(D::GO_GORDOK_INNER, /*searchRadius*/ 25.0f)
                      .WaitForGOState(D::GO_GORDOK_INNER, /*GO_STATE_ACTIVE*/ 0,
                                      /*timeout*/ 30000, /*searchRadius*/ 25.0f)
                      .PanelAfterBoss(D::NPC_SLIPKIK)
                      .Optional()
                      .Build());

    // Events 4 to 8 were the stock Crystal Generator pylons (Immol'thar's shield).
    // The rework removed the generators (the field opens at the Prince's DONE), so
    // the ids are retired and must not be reused (t/TestDireMaul.cpp pins it).

    // --- Dire Maul West: Warpwood entrance SWEEP ---------------------------
    // The entrance hall is HUGE: the Petrified Treant / Petrified Guardian (plus
    // Ironbark Protector) packs blanket the whole room, x -97..+135 by y 185..360,
    // in three latitude bands. One ClearRadius reaches only the few packs by the
    // door, and the Eldreth ghosts (behind Tendris, y>=410) and the imprisoned
    // Highborne (z+28) must NOT be woken, so a single huge radius is out. Instead
    // SWEEP a GRID of small clears that together tile the treant field
    // (BossRosterRegistry OBJ(8)..OBJ(14)):
    //   Band 1 entrance  (y~195, z~-4): west / center / east.
    //   Band 2 mid hall  (y~270, z~-8): east / west.
    //   Band 3 approach  (y~357, z~-4): west / east; r kept tight so the y>=410
    //                    Eldreth stay asleep.
    // Each stop's ClearRadius engages the local pack (treants are aggro-on-sight)
    // and the gate holds until that stop is clear. zBand 20 (centerd on the band's
    // floor) excludes the z+28 Highborne. All three bands order before Tendris, so
    // the tank tiles the room front-to-back in one northward pass.
    //
    // Every waypoint sits on OPEN FLOOR where treants stand, so the tank reaches
    // it closely and "arrives" AMONG the treants (the ClearRadius engages instead
    // of completing in 0ms). arriveRadius (30) < ClearRadius; REACHABLE-only;
    // Persistent; Optional; generous timeout.
    struct SweepWaypoint { uint32 eventId; float x, y, z, radius; char const* name; };
    static constexpr SweepWaypoint kEntranceSweep[] = {
        // Band 1: entrance lip (west / center / east).
        {  12, -97.0f, 202.0f, -4.0f, 45.0f, "Clear the Warpwood entrance (west)" },
        {  11, -15.0f, 192.0f, -3.5f, 45.0f, "Clear the Warpwood entrance (center)" },
        {  13, 128.0f, 200.0f, -4.0f, 45.0f, "Clear the Warpwood entrance (east)" },
        // Band 2: mid hall (west / east).
        {  14, -44.0f, 280.0f, -7.5f, 48.0f, "Clear the Warpwood hall (west)" },
        {  15,  60.0f, 285.0f, -8.0f, 45.0f, "Clear the Warpwood hall (east)" },
        // Band 3: northern approach (west / east); tight so the Eldreth sleep.
        {  16, -93.0f, 357.0f, -4.0f, 42.0f, "Clear the Warpwood approach (west)" },
        {  17, 126.0f, 357.0f, -4.0f, 42.0f, "Clear the Warpwood approach (east)" },
    };
    for (SweepWaypoint const& wp : kEntranceSweep)
    {
        out.push_back(EventBuilder(D::MAP_ID, wp.eventId, wp.name)
                          .Anchored(/*orderIndex, doc-only*/ wp.eventId)
                          .ClearRadius(wp.x, wp.y, wp.z, wp.radius,
                                       /*zBand*/ 20.0f)
                              .Timeout(180000)
                          .Persistent()
                          .Optional()
                          .Build());
    }

    // --- Dire Maul West: Crescent doors --------------------------------------
    // Two doors (GO 177221 after Tendris, GO 179550 before Immol'thar) sit on the
    // West path. The rework's S0 rev takes their lock off (flags 32, s7 #14 A), so
    // they open freely and the stock door machinery can open them too; these
    // CONDITIONAL events stay as the on-path backstop (same shape as the Gordok
    // doors: rel 31 preempts the door-blocked stall). The third Crescent door
    // (179549, North) is sealed by the rework and no section's route crosses it.
    out.push_back(EventBuilder(D::MAP_ID, D::EVENT_CRESCENT_LOWER, "Open the Crescent Door (lower)")
                      .Conditional(&CrescentDoorLower)
                      .UseGO(D::GO_CRESCENT_DOOR_WEST, /*searchRadius*/ 25.0f)
                      .WaitForGOState(D::GO_CRESCENT_DOOR_WEST, /*GO_STATE_ACTIVE*/ 0,
                                      /*timeout*/ 30000, /*searchRadius*/ 25.0f)
                      .PanelAfterBoss(D::NPC_TENDRIS)
                      .Optional()
                      .Build());

    out.push_back(EventBuilder(D::MAP_ID, D::EVENT_CRESCENT_UPPER, "Open the Crescent Door (upper)")
                      .Conditional(&CrescentDoorUpper)
                      .UseGO(D::GO_CRESCENT_DOOR_WEST_2, /*searchRadius*/ 25.0f)
                      .WaitForGOState(D::GO_CRESCENT_DOOR_WEST_2, /*GO_STATE_ACTIVE*/ 0,
                                      /*timeout*/ 30000, /*searchRadius*/ 25.0f)
                      .PanelAfterBoss(D::NPC_KALENDRIS)
                      .Optional()
                      .Build());

    // --- Room pre-clears (all sections) ---------------------------------------
    // The RoomAggroRegistry rows for map 429 (DcDireMaul::*_ROOM_*) name the packs
    // a pull at each boss would wake; this gate holds the next boss's engage until
    // its room is clear. The registry's rows carry the per-boss reasoning.
    out.push_back(EventBuilder(D::MAP_ID, D::EVENT_ROOM_AGGRO, "Clear the room (room-aggro pre-clear)")
                      .Conditional(&DcRoomAggroPreClearCondition)
                      .KillCreature(/*room trash*/ 0)
                      .Build());
}

namespace
{
    constexpr uint32 DM_COURTYARD_DOOR = DcDireMaul::GO_GORDOK_COURTYARD;
    constexpr uint32 DM_INNER_DOOR = DcDireMaul::GO_GORDOK_INNER;
    constexpr uint32 DM_CRESCENT_DOOR_LO = DcDireMaul::GO_CRESCENT_DOOR_WEST;    // after Tendris
    constexpr uint32 DM_CRESCENT_DOOR_HI = DcDireMaul::GO_CRESCENT_DOOR_WEST_2;  // before Immol'thar
    // Tight scan: see the CONDITIONAL note above. The condition is true only once
    // the bot is within reach of the (still-shut) door, so the door-blocked action
    // delivers the bot to the door first; then this preempts the stall and UseGO
    // (search 25yd) opens it. Keep this <= the event's UseGO search radius.
    constexpr float DM_DOOR_SCAN = 25.0f;

    // Generic on-path door condition: due iff the door GO is found within reach
    // and is still closed (GO_STATE_READY). Once UseGO opens it (-> ACTIVE) this
    // reads false and the event latches done. FindNearestGameObject inherently
    // localizes to map 429 near the door, so no extra section or coord gate is
    // needed.
    bool GordokDoorShut(Player* bot, uint32 doorEntry, char const* which)
    {
        GameObject* door = bot->FindNearestGameObject(doorEntry, DM_DOOR_SCAN);

        // Throttled diagnostic (one line / 5s) so a live run shows whether the
        // door is in reach and its state. Lands in DungeonClear.log. atomic because
        // bot AI ticks run on the MapUpdate.Threads pool (the check-then-set race
        // is benign).
        static std::atomic<uint32> lastLog{0};
        uint32 const now = getMSTime();
        if (getMSTimeDiff(lastLog, now) >= 5000)
        {
            lastLog = now;
            LOG_DEBUG("playerbots.dungeonclear",
                      "[DC:{}] Dire Maul door cond ({}): door={} state={}",
                      bot->GetName(), which, door ? "in-reach" : "far/MISSING",
                      door ? static_cast<int>(door->GetGoState()) : -1);
        }

        return door && door->GetGoState() == GO_STATE_READY;
    }

    bool GordokCourtyardDoor(Player* bot, AiObjectContext* /*context*/)
    {
        return GordokDoorShut(bot, DM_COURTYARD_DOOR, "courtyard");
    }

    bool GordokInnerDoor(Player* bot, AiObjectContext* /*context*/)
    {
        return GordokDoorShut(bot, DM_INNER_DOOR, "inner");
    }

    // The West Crescent doors reuse the identical on-path door predicate.
    bool CrescentDoorLower(Player* bot, AiObjectContext* /*context*/)
    {
        return GordokDoorShut(bot, DM_CRESCENT_DOOR_LO, "crescent-lo");
    }

    bool CrescentDoorUpper(Player* bot, AiObjectContext* /*context*/)
    {
        return GordokDoorShut(bot, DM_CRESCENT_DOOR_HI, "crescent-hi");
    }
}

// --- roster patch ------------------------------------------------------------
void RegisterDireMaulRoster(std::vector<BossRosterPatch>& t)
{
    using namespace DcRoster;
    namespace D = DcDireMaul;

    // ONE patch for the whole map (FindPatch returns the first patch for a map).
    // The wing filter (RegisterDireMaulWings) runs after this patch's sort, so the
    // three sections' order keys may repeat; each run sees only its own section.
    //
    // EAST: Lethtendris, Hydrospawn, Zevrim, Ironbark (OBJ(1), event 1), Alzzin.
    // The shortest walk from the East start, and Zevrim last before Ironbark: his
    // DONE (data 0 = 1) is what brings Ironbark the Redeemed. The objective's
    // encounterIndex 40 is a synthetic high, never a real kill bit; it completes
    // on the event latch.
    //
    // WEST: the Warpwood sweep (OBJ(8)..OBJ(14), events 11..17, keys 2/3/4), then
    // Tendris, Illyanna, Kalendris, the Prince and Immol'thar. The Prince's DONE
    // opens Immol'thar's force field (D8), so the Prince is killed first; Immol'thar
    // is West's end. The stock pylon objectives (OBJ(2)..OBJ(7)) are retired.
    //
    // NORTH: Mol'dar, Kreeg, Fengus, Slip'kik, Kromcrush, the King. The five
    // henchmen are removed and re-added with their DBC bit AND their boss-state
    // slot: a YIELD leaves the henchman alive and friendly (no corpse), sets his
    // slot DONE and credits his encounter, so either signal ends the anchor and the
    // run never waits on a kill. The King keeps his derived row (a kill).
    //
    // CHO'RUSH THE OBSERVER (14324, bit 14) is removed. He joins the King's fight
    // and is never killed; the instance credits his encounter at the King's DONE
    // (s7 #8 A). As an anchor the clear could never satisfy him, and an unsatisfiable
    // anchor deadlocks the run (the stock-era tr-20260816-061103-16 parked on him
    // after the King died). His bit is credited, so the timeline still counts it.
    // He is also never a target (DcNeverTargetRegistry).
    auto henchman = [](uint32 entry, char const* name, D::Point const& at, uint32 bit, uint32 slot,
                       int32 order)
    {
        DungeonBossInfo b = MakeBossWithBit(entry, D::MAP_ID, name, at.x, at.y, at.z, bit, order);
        b.doneBossStateIndex = static_cast<int32>(slot);
        return b;
    };

    auto sweep = [](uint32 seq, uint32 encounterIndex, char const* name, float x, float y, float z,
                    uint32 eventId, int32 order)
    {
        return MakeObjective(OBJ(seq), encounterIndex, D::MAP_ID, name, x, y, z, /*arriveRadius*/ 30.0f,
                             /*gateEntry*/ 0, /*hook*/ 0, eventId, order);
    };

    BossRosterPatch p;
    p.mapId = D::MAP_ID;
    p.remove = { D::NPC_CHORUSH, D::NPC_MOLDAR, D::NPC_KREEG, D::NPC_FENGUS, D::NPC_SLIPKIK, D::NPC_KROMCRUSH };
    p.reorder = {
        // East
        { D::NPC_LETHTENDRIS, D::ORDER_LETHTENDRIS },
        { D::NPC_HYDROSPAWN, D::ORDER_HYDROSPAWN },
        { D::NPC_ZEVRIM, D::ORDER_ZEVRIM },
        { D::NPC_ALZZIN, D::ORDER_ALZZIN },
        // West
        { D::NPC_TENDRIS, D::ORDER_TENDRIS },
        { D::NPC_ILLYANNA, D::ORDER_ILLYANNA },
        { D::NPC_KALENDRIS, D::ORDER_KALENDRIS },
        { D::NPC_PRINCE, D::ORDER_PRINCE },
        { D::NPC_IMMOLTHAR, D::ORDER_IMMOLTHAR },
        // North
        { D::NPC_GORDOK, D::ORDER_GORDOK },
    };
    p.add = {
        // East: Ironbark / Conservatory Door.
        MakeObjective(OBJ(D::OBJ_IRONBARK), /*encounterIndex*/ 40, D::MAP_ID,
                      "Ironbark the Redeemed (Conservatory Door)",
                      D::IRONBARK_SPAWN.x, D::IRONBARK_SPAWN.y, D::IRONBARK_SPAWN.z,
                      /*arriveRadius*/ 12.0f, /*gateEntry*/ 0, /*hook*/ 0, D::EVENT_IRONBARK,
                      D::ORDER_IRONBARK),
        // West: the Warpwood sweep. Within a band, same-key siblings are visited
        // in add order (stable sort): a serpentine (entrance W, C, E; hall E, W;
        // approach W, E) so each band starts near where the last one ended.
        sweep(8, 47, "Clear the Warpwood entrance (west)", -97.0f, 202.0f, -4.0f, 12,
              D::ORDER_SWEEP_ENTRANCE),
        sweep(9, 48, "Clear the Warpwood entrance (center)", -15.0f, 192.0f, -3.5f, 11,
              D::ORDER_SWEEP_ENTRANCE),
        sweep(10, 49, "Clear the Warpwood entrance (east)", 128.0f, 200.0f, -4.0f, 13,
              D::ORDER_SWEEP_ENTRANCE),
        sweep(11, 50, "Clear the Warpwood hall (east)", 60.0f, 285.0f, -8.0f, 15, D::ORDER_SWEEP_HALL),
        sweep(12, 51, "Clear the Warpwood hall (west)", -44.0f, 280.0f, -7.5f, 14, D::ORDER_SWEEP_HALL),
        sweep(13, 52, "Clear the Warpwood approach (west)", -93.0f, 357.0f, -4.0f, 16,
              D::ORDER_SWEEP_APPROACH),
        sweep(14, 53, "Clear the Warpwood approach (east)", 126.0f, 357.0f, -4.0f, 17,
              D::ORDER_SWEEP_APPROACH),
        // North: the henchmen (a kill or a yield ends each).
        henchman(D::NPC_MOLDAR, "Guard Mol'dar", D::MOLDAR_SPAWN, D::BIT_MOLDAR, D::SLOT_MOLDAR,
                 D::ORDER_MOLDAR),
        henchman(D::NPC_KREEG, "Stomper Kreeg", D::KREEG_SPAWN, D::BIT_KREEG, D::SLOT_KREEG, D::ORDER_KREEG),
        henchman(D::NPC_FENGUS, "Guard Fengus", D::FENGUS_SPAWN, D::BIT_FENGUS, D::SLOT_FENGUS,
                 D::ORDER_FENGUS),
        henchman(D::NPC_SLIPKIK, "Guard Slip'kik", D::SLIPKIK_SPAWN, D::BIT_SLIPKIK, D::SLOT_SLIPKIK,
                 D::ORDER_SLIPKIK),
        henchman(D::NPC_KROMCRUSH, "Captain Kromcrush", D::KROMCRUSH_SPAWN, D::BIT_KROMCRUSH,
                 D::SLOT_KROMCRUSH, D::ORDER_KROMCRUSH),
    };
    t.push_back(std::move(p));
}

// --- wing layout ---------------------------------------------------------------
void RegisterDireMaulWings(std::unordered_map<uint32, DungeonWingLayout>& store)
{
    namespace D = DcDireMaul;

    // Three sections, each entered through its own portal; no in-instance route
    // connects them (the North Crescent door is sealed). Grouping verified against
    // the spawns (East at y < -100, West at x < 150 / y > 150, North at x > 250),
    // which is also why nearest-boss section detection is unambiguous; a test run
    // starts at its section's Finder spot. isolated == true: filter to the bot's
    // section. Synthetic objective entries are listed so the filter keeps them.
    store[D::MAP_ID] = {true, {
        {"Dire Maul (East)", {
            D::NPC_LETHTENDRIS,
            D::NPC_HYDROSPAWN,
            D::NPC_ZEVRIM,
            BossRosterRegistry::ObjectiveEntry(D::OBJ_IRONBARK),
            D::NPC_ALZZIN,
        }, "dm-east", D::LFG_EAST, /*terminalBossEntry*/ D::NPC_ALZZIN, D::EAST_ENCOUNTER_MASK,
         D::LFG_EAST_HEROIC},
        {"Dire Maul (West)", {
            BossRosterRegistry::ObjectiveEntry(8),   // entrance (W)
            BossRosterRegistry::ObjectiveEntry(9),   // entrance (center)
            BossRosterRegistry::ObjectiveEntry(10),  // entrance (E)
            BossRosterRegistry::ObjectiveEntry(11),  // mid hall (E)
            BossRosterRegistry::ObjectiveEntry(12),  // mid hall (W)
            BossRosterRegistry::ObjectiveEntry(13),  // approach (W)
            BossRosterRegistry::ObjectiveEntry(14),  // approach (E)
            D::NPC_TENDRIS,
            D::NPC_ILLYANNA,
            D::NPC_KALENDRIS,
            D::NPC_PRINCE,
            D::NPC_IMMOLTHAR,
        }, "dm-west", D::LFG_WEST, /*terminalBossEntry*/ D::NPC_IMMOLTHAR, D::WEST_ENCOUNTER_MASK,
         D::LFG_WEST_HEROIC},
        {"Dire Maul (North)", {
            D::NPC_MOLDAR,
            D::NPC_KREEG,
            D::NPC_FENGUS,
            D::NPC_SLIPKIK,
            D::NPC_KROMCRUSH,
            // Cho'Rush (14324) is absent: the roster patch removes him (credited
            // at the King's DONE, never an anchor).
            D::NPC_GORDOK,
        }, "dm-north", D::LFG_NORTH, /*terminalBossEntry*/ D::NPC_GORDOK, D::NORTH_ENCOUNTER_MASK,
         D::LFG_NORTH_HEROIC},
    }};
}
