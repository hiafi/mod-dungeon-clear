/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonEventTables.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonRosterBuilders.h"

#include "Ai/Dungeon/DungeonClear/Data/DungeonBossInfo.h"
#include "Ai/Dungeon/DungeonClear/Data/DungeonWingRegistry.h"
#include "Ai/Dungeon/DungeonClear/Overrides/ObjectiveHookRegistry.h"
#include "Ai/Dungeon/DungeonClear/Util/DcTargeting.h"
#include "Ai/Dungeon/DungeonClear/Util/DungeonEventExecutor.h"
#include "AiObjectContext.h"
#include "Creature.h"
#include "GameObject.h"
#include "GameObjectData.h"
#include "InstanceScript.h"
#include "Log.h"
#include "Player.h"
#include "Playerbots.h"
#include "Timer.h"

#include <atomic>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include "Ai/Dungeon/DungeonClear/DcValueKeys.h"

// --- Uldaman (map 70), the rework -------------------------------------------
//
// Nine encounters (mod-dungeon-bosses src/Uldaman; UldamanRework.h holds the
// instance contract this file reads, mirrored in DcUldaman). Three Finder
// sections and a full clear, each its own run wing (uldaman-s1, uldaman-s2,
// uldaman-s3, uldaman):
//
//   Section 1 (LFG 22, heroic 325), from the entrance (area trigger 286):
//     1. Revelosh          a plain pull in his hall; the hall's Oracles and
//                          Rockchewers are cleared first (RoomAggroRegistry).
//     2. The Lost Dwarves  friendly (faction 35) to both factions until Baelog's
//                          gossip starts the fight (event 4, below).
//     3. Ironaya           behind the Seal of Khaz'Mul; the Keystone's gossip
//                          opens it 27s later (event 1) and she fights in her
//                          own chamber (s7 #13 B). The section ends here.
//   Section 2 (LFG 323, heroic 326), from the back door (area trigger 902):
//     4. The Obsidian Sentinel  his dig camp first (RoomAggroRegistry); the
//                          Echomok Door between him and the back door is open
//                          from the load on (s7 #15 A).
//     5. The Ancient Stone Keeper  his hall's Earthen first.
//     6. Galgann Firehammer  his two Geologists and the camp first (STAGE-D6).
//     7. Grimlok           his Brawler, Geomancer and warren first; his
//                          basilisk comes with him. The section ends here.
//   Section 3 (LFG 324, heroic 327), from the West Temple Door:
//     8. The Stone Keepers  the altar's trial (event 2).
//     9. Archaedas         the altar wakes him (event 3). The section ends here.
//   The full clear (the default wing) runs all nine in this order: from
//   Ironaya by the front route to the Sentinel (no gate), then on.
//
// The doors are all the instance's (UldamanRework.h DoorShouldBeOpen): the
// Echomok Door and the West Temple Door are open from the load on; the Keepers'
// door 124367 opens at the fourth Keeper's death; the lower Temple Door 141869
// shuts only while Archaedas fights; the Vault opens at his death. The navmesh
// knows no objects and routes through them shut, so all five are
// navigation-ignored and script-only (DcEventDoorRegistry). The Seal is not:
// only the Keystone opens it, and a run held at it shut is a real stall.
//
// What the clear must NOT do here: open the Keystone by the staff's lock (event
// 1 fires its gossip, the stock no-lock path), touch the Keeper's Conduit in
// Ironaya's chamber (the hard mode's trigger, a human's call: no step names it
// and DcNeverTargetRegistry keeps the clear's scans off it), open the Vault or
// click the Discs. No event step names any of those, and bots never arm the
// hard mode: its flag is committed only from the Conduit's latch.

namespace
{
    namespace U = DcUldaman;

    // --- 1. The Seal: due while Ironaya is next and the Seal still reads shut -
    // Proximity gate to the Keystone hall; the GO and creature are co-loaded, so
    // this doubles as a grid-safety check. The ordering guard keeps it off the
    // earlier legs: the shut Seal sits within SEAL_SCAN of the Revelosh and Lost
    // Dwarves approaches, and the hall's ClearRadius must not fire before
    // Ironaya is the next anchor. Reads false the instant the Seal opens (its GO
    // state, or the instance's latch after a reload), so it fires once.
    bool UldamanIronayaSeal(Player* bot, AiObjectContext* context)
    {
        std::optional<DungeonBossInfo> const next =
            context->GetValue<std::optional<DungeonBossInfo>>(DcKey::NextDungeonBoss)->Get();
        bool const ironayaIsNext = next.has_value() && next->entry == U::NPC_IRONAYA;

        GameObject* seal = bot->FindNearestGameObject(U::GO_SEAL, U::SEAL_SCAN);
        Creature* ironaya = bot->FindNearestCreature(U::NPC_IRONAYA, U::SEAL_SCAN, /*alive*/ true);
        InstanceScript* inst = DcTargeting::GetInstanceScript(bot);
        bool const sealLatched = inst && inst->GetData(U::DATA_SEAL_OPEN) != 0;

        // Throttled diagnostic: one line / 5s so a live run shows WHY the event
        // is or is not due. atomic because bot AI ticks run on the
        // MapUpdate.Threads pool (the check-then-set race is benign).
        static std::atomic<uint32> lastLog{0};
        uint32 const now = getMSTime();
        if (getMSTimeDiff(lastLog, now) >= 5000)
        {
            lastLog = now;
            LOG_DEBUG("playerbots.dungeonclear",
                      "[DC:{}] Uldaman Ironaya seal cond: seal={} state={} latched={} ironaya={} nextBoss={} ({})",
                      bot->GetName(), seal ? "found" : "MISSING", seal ? static_cast<int>(seal->GetGoState()) : -1,
                      sealLatched ? 1 : 0, ironaya ? "present" : "no", next.has_value() ? next->entry : 0,
                      ironayaIsNext ? "her turn" : "not yet");
        }

        if (!ironayaIsNext || sealLatched)
            return false;                            // earlier bosses still up, or the Seal is open for good
        if (seal && seal->GetGoState() != U::GO_STATE_READY)
            return false;                            // already open
        // Proximity gates the FIRST activation only. Once due, stay due until the Seal opens: a camp drag that pulls
        // the tank past SEAL_SCAN must not read as completion to the conditional sweep (DIAG-1 A, 2026-12-02).
        auto const& seen = context->GetValue<std::unordered_set<uint32>&>(DcKey::SeenDueEvents)->Get();
        if (seen.count(DungeonEventExecutor::ConditionalLatchKey(U::EVENT_SEAL)))
            return true;
        return seal != nullptr && ironaya != nullptr;
    }

    // --- 2. The Keepers' trial reset under the party --------------------------
    // Run every tick while the trial's hold waits for slot 8 DONE. The trial
    // reads dormant before the altar and after a wipe (the awake Keeper evaded:
    // everything is stone again and the dead respawn), and only then: the
    // altar's cast sets it running at once (the spell script wakes the nearest
    // Keeper synchronously). Dormant rewinds the event to its first step: the
    // hall is checked again, the leader steps onto the altar and casts it again.
    ObjectiveArriveResult KeepersRearm(Player* bot, AiObjectContext* /*context*/, DungeonBossInfo const& /*info*/)
    {
        InstanceScript* inst = DcTargeting::GetInstanceScript(bot);
        if (!inst)
            return ObjectiveArriveResult::Running;
        if (!U::KeepersTrialReset(inst->GetData(U::DATA_TRIAL_STATE)))
            return ObjectiveArriveResult::Running;
        LOG_INFO("playerbots.dungeonclear",
                 "DungeonClear: Uldaman: the Keepers' trial reads dormant (a wipe, or the altar did not take): "
                 "{} casts the altar again", bot->GetName());
        return ObjectiveArriveResult::Restart;
    }
}

void RegisterUldamanHooks(ObjectiveHookRegistry::HookTable& out)
{
    ObjectiveHookRegistry::AddHook(out, U::HOOK_KEEPERS_REARM, &KeepersRearm);
}

void RegisterUldamanEvents(std::vector<DungeonEvent>& out)
{
    // --- 1. The Seal of Khaz'Mul (Ironaya), CONDITIONAL ---------------------
    // Anchored ordering cannot slot this (it runs between Baelog and Ironaya
    // with the Seal in the way), so it is conditional like Shadowfang Keep's
    // courtyard door: the conditional driver preempts the boss pull and the
    // door-blocked stall, clears the hall, then drives the Keystone and the wait.
    //
    // The Keystone (lock 359: the Staff of Prehistoria) runs SmartAI on its
    // GOSSIP_HELLO: GameObject::Use(bot) fires that chain with no lock check
    // (the gossip path runs before the type switch), so a plain UseGO triggers
    // it without the staff. Its row 2 sets DATA_IRONAYA_DOORS, its 27s timer
    // opens the Seal and frees Ironaya; the S0 rev dropped row 6, so she stays
    // in her chamber (s7 #13 B). The event ends the moment the Seal reads open
    // (the condition goes false and the sweep latches it), and Ironaya is the
    // next anchor at her spawn inside the chamber: the boss rung walks the party
    // through the Seal and pulls her there (nothing hostile stands in it). No
    // step after the wait could run: a conditional event is driven only while
    // its condition holds.
    //
    // Required: Ironaya is section 1's last boss, so a Seal that never opens
    // stalls for the human rather than walking into a dead end at the shut Seal.
    out.push_back(EventBuilder(U::MAP_ID, U::EVENT_SEAL, "Unseal Ironaya (the Keystone, the Seal of Khaz'Mul)")
                      .Conditional(&UldamanIronayaSeal)
                      // Render in the panel just before Ironaya (cosmetic).
                      .PanelBeforeBoss(U::NPC_IRONAYA)
                      // 1) clear the Keystone hall (her chamber is past the radius).
                      .ClearRadius(U::KEYSTONE_HALL_X, U::KEYSTONE_HALL_Y, U::KEYSTONE_HALL_Z,
                                   U::KEYSTONE_HALL_RADIUS, U::KEYSTONE_HALL_ZBAND)
                          .Timeout(120000)
                      // 2) step onto the Keystone (a short hop south of the hall's middle).
                      .MoveTo(U::KEYSTONE_X, U::KEYSTONE_Y, U::KEYSTONE_Z, /*radius*/ 5.0f)
                      // 3) its gossip opens the Seal on the timer. UseGO skips an
                      //    already-used GO, so a combat gap re-running the list is safe.
                      .UseGO(U::GO_KEYSTONE, /*searchRadius*/ 10.0f)
                      // 4) the Seal opens 27s after the click: the timeout clears it
                      //    with margin (a 10s timeout used to stall spuriously).
                      .WaitForGOState(U::GO_SEAL, U::GO_STATE_ACTIVE, /*timeoutMs*/ 45000)
                      .Build());

    // --- 2. The Altar of the Keepers (the Stone Keepers), ANCHORED ----------
    // Anchored at OBJ(1), ordered after Grimlok and before the Archaedas altar:
    // boss-nav delivers the tank into the hall, this clears its live trash
    // (Stewards, Stonebreakers, Stonecarvers; the four Keepers are stone and
    // immune, so the clear passes them), steps onto the altar and casts its
    // ritual's SEND_EVENT (11568) on the leader, as the ritual's own completion
    // does: the spell script wakes the Keeper nearest the caster and the trial
    // starts (D8: one Keeper awake at a time, the heir wakes 6s after each death).
    //
    // The hold waits for slot 8 DONE (the fourth death) wherever the fight
    // carries the tank within 30yd of the altar, and its rearm hook rewinds the
    // event when the trial reads dormant again (a wipe: stone again, the dead
    // back), so the altar is cast again. Then the kill gate (all four dead by
    // now) and the door, which the instance opens at the fourth death.
    // PERSISTENT: four kills with 6s gaps; the objective also finishes on slot 8
    // reading DONE, so a re-entered instance never runs it again.
    out.push_back(EventBuilder(U::MAP_ID, U::EVENT_KEEPERS_ALTAR, "Awaken the Stone Keepers (Altar of the Keepers)")
                      .Anchored(U::ORDER_KEEPERS_ALTAR)
                      .Persistent()
                      // 1) clear the hall's live trash before the altar.
                      .ClearRadius(U::KEEPERS_ALTAR_X, U::KEEPERS_ALTAR_Y, U::KEEPERS_ALTAR_Z,
                                   U::KEEPERS_HALL_RADIUS, U::KEEPERS_HALL_ZBAND)
                          .Timeout(120000)
                      // 2) onto the altar.
                      .MoveTo(U::KEEPERS_ALTAR_X, U::KEEPERS_ALTAR_Y, U::KEEPERS_ALTAR_Z, /*radius*/ 6.0f)
                      // 3) the ritual's SEND_EVENT: wakes the nearest Keeper.
                      .CastSpell(U::SPELL_AWAKEN_KEEPERS)
                      // 4) the trial, to the fourth death; a reset rewinds to 1).
                      .MoveToHoldUntilBossState(U::KEEPERS_ALTAR_X, U::KEEPERS_ALTAR_Y, U::KEEPERS_ALTAR_Z,
                                                U::KEEPERS_HOLD_RADIUS, U::SLOT_KEEPERS,
                                                DcBossStateBit(U::STATE_DONE))
                          .WhileHolding(U::HOOK_KEEPERS_REARM)
                          .Timeout(900000)
                      // 5) all four dead (a plain gate: they died in the trial).
                      .KillCreature(U::NPC_KEEPER, /*count*/ 4, U::KEEPERS_SCAN)
                      // 6) the Keepers' door has opened (it stands ~36yd off the altar).
                      .WaitForGOState(U::GO_TEMPLE_DOOR_EAST, U::GO_STATE_ACTIVE, /*timeoutMs*/ 60000,
                                      U::KEEPERS_DOOR_SEARCH)
                      .Build());

    // --- 3. The Altar of Archaedas (the last boss), ANCHORED ----------------
    // Anchored at OBJ(2), after the Keepers' altar and before Archaedas the
    // boss. Straight onto the altar (the pocket past the lower Temple Door, the
    // floor's only live pack, is cleared on the way in): its SEND_EVENT
    // (10340) sets slot 7 IN_PROGRESS (the instance shuts 141869) and wakes him
    // 4s later on the closest player on his floor (D9). His fight runs inside
    // the event's last hold, as Zul'Farrak's crew does: a wipe (or nobody on his
    // floor 4s after the altar) puts him back to stone and slot 7 to NOT_STARTED,
    // and the hold rewinds the event, so the altar is cast again. The stock
    // #8024 guard refuses a ritual while he fights or once he is dead.
    // PERSISTENT; the objective also finishes on slot 7 reading DONE.
    out.push_back(EventBuilder(U::MAP_ID, U::EVENT_ARCH_ALTAR, "Summon Archaedas (Altar of Archaedas)")
                      .Anchored(U::ORDER_ARCH_ALTAR)
                      .Persistent()
                      // 1) onto the altar in his chamber (the pocket past 141869 is on the only route in, so the
                      //    run clears it on the way; a leading pocket clear 41yd off looped the event, DIAG-1 B).
                      .MoveTo(U::ARCH_ALTAR_X, U::ARCH_ALTAR_Y, U::ARCH_ALTAR_Z, U::ARCH_ALTAR_RADIUS)
                      // 2) the ritual's SEND_EVENT.
                      .CastSpell(U::SPELL_AWAKEN_ARCHAEDAS)
                      // 3) the cast took: slot 7 IN_PROGRESS (or DONE); a cast that
                      //    did not take reads NOT_STARTED and casts again.
                      .MoveToHoldUntilBossState(U::ARCH_ALTAR_X, U::ARCH_ALTAR_Y, U::ARCH_ALTAR_Z,
                                                U::ARCH_HOLD_RADIUS, U::SLOT_ARCHAEDAS,
                                                DcBossStateBit(U::STATE_IN_PROGRESS) |
                                                    DcBossStateBit(U::STATE_DONE))
                          .RestartOnBossState(DcBossStateBit(U::STATE_NOT_STARTED) |
                                              DcBossStateBit(U::STATE_FAIL))
                          .Timeout(20000)
                      // 4) his fight, to his death; a wipe or a re-stone rewinds to 1).
                      .MoveToHoldUntilBossState(U::ARCH_ALTAR_X, U::ARCH_ALTAR_Y, U::ARCH_ALTAR_Z,
                                                U::ARCH_HOLD_RADIUS, U::SLOT_ARCHAEDAS,
                                                DcBossStateBit(U::STATE_DONE))
                          .RestartOnBossState(DcBossStateBit(U::STATE_NOT_STARTED) |
                                              DcBossStateBit(U::STATE_FAIL))
                          .Timeout(900000)
                      .Build());

    // --- 4. The Lost Dwarves (Baelog's gossip), ANCHORED --------------------
    // The three stand friendly (faction 35) to both factions until a player
    // picks Baelog's "We came for that Medallion." (menu 5300023, option 0):
    // all three turn hostile and engage every player within 60yd, Olaf first,
    // with 1 threat seeded on the picker (D2). So the LEADER (the tank) picks
    // it, and only once the party has stacked within 6yd of it at the dish:
    // the pack leash holds every step until the party is in (followers cancel
    // a MovePoint nudge, so the stack is the persistent anchored event's, not a
    // nudge). The gossip step talks to Baelog by entry (never Eric, who stands
    // nearer the stack, nor Olaf) and waits for him to stand still (a wipe walks
    // all three home).
    //
    // Then the fight: the first hold waits for slot 1 to read IN_PROGRESS (the
    // start can be refused while a dwarf is still walking home after a wipe: it
    // then reads NOT_STARTED and the event rewinds to talk again); the second
    // holds to DONE (the pool kills all three in one tick, Baelog last) and
    // rewinds on a wipe (all three friendly at their spots again, the gossip
    // back). PERSISTENT; the objective also finishes on slot 1 reading DONE.
    out.push_back(EventBuilder(U::MAP_ID, U::EVENT_LOST_DWARVES, "The Lost Dwarves (Baelog's gossip)")
                      .Anchored(U::ORDER_DWARVES)
                      .Persistent()
                      .PackLeash(U::DWARVES_STACK_RADIUS)
                      // 1) the stack spot at the dish.
                      .MoveTo(U::DWARVES_X, U::DWARVES_Y, U::DWARVES_Z, U::DWARVES_STAND_RADIUS)
                      // 2) Baelog's start option (the leash has the party within 6yd).
                      .Gossip(U::NPC_BAELOG, U::GOSSIP_OPTION_DWARVES, U::DWARVES_GOSSIP_SEARCH)
                          .Timeout(60000)
                          .WaitTargetStill()
                      // 3) the start took: slot 1 IN_PROGRESS (or DONE).
                      .MoveToHoldUntilBossState(U::DWARVES_X, U::DWARVES_Y, U::DWARVES_Z, U::DWARVES_HOLD_RADIUS,
                                                U::SLOT_LOST_DWARVES,
                                                DcBossStateBit(U::STATE_IN_PROGRESS) |
                                                    DcBossStateBit(U::STATE_DONE))
                          .RestartOnBossState(DcBossStateBit(U::STATE_NOT_STARTED) |
                                              DcBossStateBit(U::STATE_FAIL))
                          .Timeout(20000)
                      // 4) the fight, to the pool's last tick; a wipe rewinds to 1).
                      .MoveToHoldUntilBossState(U::DWARVES_X, U::DWARVES_Y, U::DWARVES_Z, U::DWARVES_HOLD_RADIUS,
                                                U::SLOT_LOST_DWARVES, DcBossStateBit(U::STATE_DONE))
                          .RestartOnBossState(DcBossStateBit(U::STATE_NOT_STARTED) |
                                              DcBossStateBit(U::STATE_FAIL))
                          .Timeout(900000)
                      .Build());

    // --- 5. The room pre-clears ---------------------------------------------
    // The Scarlet Monastery shape: one Conditional gate, never latched, that
    // holds each room-aggro boss's pull until its room is empty (Revelosh, the
    // Sentinel, the Ancient Stone Keeper, Galgann, Grimlok).
    out.push_back(EventBuilder(U::MAP_ID, U::EVENT_ROOM_AGGRO, "Clear the room (room-aggro pre-clear)")
                      .Conditional(&DcRoomAggroPreClearCondition)
                      .KillCreature(/*room trash*/ 0)
                      .Build());
}

// --- roster patch ------------------------------------------------------------
void RegisterUldamanRoster(std::vector<BossRosterPatch>& t)
{
    using namespace DcRoster;

    // ORDER. The eight kill-credit bosses keep their DBC bits (slot = bit:
    // Revelosh 0 to Archaedas 7) and take the ruled order's keys. The Keepers'
    // trial (bit 8) is a cast-spell credit, so BossSpawnIndex never lists it:
    // its altar objective stands for it. Archaedas sorts after both altars.
    //
    // THE OBJECTIVES. Each names the slot that finishes it, read live: a
    // re-entered instance never replays a won fight, and while the slot reads
    // IN_PROGRESS the stuck-combat breaker stands down
    // (DcBossStandDown::ObjectiveEncounterLive).
    //   * The Lost Dwarves' gossip (event 4) at the stack spot, on Baelog's key:
    //     an objective sorts before a boss at the same key. Slot 1.
    //   * The Altar of the Keepers (event 2), arrive radius 30 so the hall's
    //     clear drives from its entrance inward. Slot 8.
    //   * The Altar of Archaedas (event 3). The Keepers' altar stands a full
    //     floor above him at nearly the same x/y, so visiting it first also stops
    //     the boss-nav dragging the tank straight down to him. Slot 7.
    DungeonBossInfo dwarves = MakeObjective(OBJ(U::OBJ_LOST_DWARVES), /*encounterIndex*/ U::SLOT_LOST_DWARVES,
                                            U::MAP_ID, "The Lost Dwarves (Baelog's gossip)", U::DWARVES_X,
                                            U::DWARVES_Y, U::DWARVES_Z, U::DWARVES_ARRIVE_RADIUS, /*gateEntry*/ 0,
                                            /*hook*/ 0, U::EVENT_LOST_DWARVES, U::ORDER_DWARVES);
    dwarves.doneBossStateIndex = static_cast<int32>(U::SLOT_LOST_DWARVES);

    DungeonBossInfo keepers = MakeObjective(OBJ(U::OBJ_KEEPERS_ALTAR), /*encounterIndex*/ U::SLOT_KEEPERS, U::MAP_ID,
                                            "Altar of the Keepers", U::KEEPERS_ALTAR_X, U::KEEPERS_ALTAR_Y,
                                            U::KEEPERS_ALTAR_Z, U::KEEPERS_ARRIVE_RADIUS, /*gateEntry*/ 0,
                                            /*hook*/ 0, U::EVENT_KEEPERS_ALTAR, U::ORDER_KEEPERS_ALTAR);
    keepers.doneBossStateIndex = static_cast<int32>(U::SLOT_KEEPERS);

    DungeonBossInfo altar = MakeObjective(OBJ(U::OBJ_ARCH_ALTAR), /*encounterIndex*/ U::SLOT_ARCHAEDAS, U::MAP_ID,
                                          "Altar of Archaedas", U::ARCH_ALTAR_X, U::ARCH_ALTAR_Y, U::ARCH_ALTAR_Z,
                                          U::ARCH_ARRIVE_RADIUS, /*gateEntry*/ 0, /*hook*/ 0, U::EVENT_ARCH_ALTAR,
                                          U::ORDER_ARCH_ALTAR);
    altar.doneBossStateIndex = static_cast<int32>(U::SLOT_ARCHAEDAS);

    BossRosterPatch p;
    p.mapId = U::MAP_ID;
    p.reorder = {
        { U::NPC_REVELOSH, U::ORDER_REVELOSH },
        { U::NPC_BAELOG, U::ORDER_DWARVES },
        { U::NPC_IRONAYA, U::ORDER_IRONAYA },
        { U::NPC_SENTINEL, U::ORDER_SENTINEL },
        { U::NPC_STONE_KEEPER, U::ORDER_STONE_KEEPER },
        { U::NPC_GALGANN, U::ORDER_GALGANN },
        { U::NPC_GRIMLOK, U::ORDER_GRIMLOK },
        { U::NPC_ARCHAEDAS, U::ORDER_ARCHAEDAS },
    };
    p.add = { dwarves, keepers, altar };
    t.push_back(std::move(p));
}

// --- wing layout -------------------------------------------------------------
void RegisterUldamanWings(std::unordered_map<uint32, DungeonWingLayout>& store)
{
    // One connected interior queued as three Finder sections (the doors between
    // them are open from the load on, s7 #15 A, #16 A). The wing is chosen per
    // RUN (WingSelect::Explicit, see DcRunWing): the queue-fill latches the LFG
    // dungeon's section (the instance's DATA_SECTION follows the same first LFG
    // group), a test row or `dc on <wing>` picks one by hand. Anything else runs
    // the whole dungeon, the default wing, which sits last so WingOf / WingName
    // still label each boss with its section. No wing region: every start
    // reaches every boss, so a walk-in anywhere can run the whole dungeon.
    //
    // Each section ends on its last boss (Ironaya, Grimlok, Archaedas). The full
    // clear has no terminal boss: it is complete when its list is.
    using DcRoster::OBJ;
    store[U::MAP_ID] = {true, {
        {"Uldaman (The Excavation)", {
            U::NPC_REVELOSH,
            OBJ(U::OBJ_LOST_DWARVES),   // Baelog's gossip (event 4)
            U::NPC_BAELOG,
            U::NPC_IRONAYA,
        }, "uldaman-s1", U::LFG_SECTION_1, /*terminalBossEntry*/ U::NPC_IRONAYA, U::SECTION_1_ENCOUNTER_MASK,
           U::LFG_SECTION_1_HEROIC},
        {"Uldaman (Stonevault)", {
            U::NPC_SENTINEL,
            U::NPC_STONE_KEEPER,
            U::NPC_GALGANN,
            U::NPC_GRIMLOK,
        }, "uldaman-s2", U::LFG_SECTION_2, /*terminalBossEntry*/ U::NPC_GRIMLOK, U::SECTION_2_ENCOUNTER_MASK,
           U::LFG_SECTION_2_HEROIC},
        {"Uldaman (Temple of the Keepers)", {
            OBJ(U::OBJ_KEEPERS_ALTAR),  // the Stone Keepers' trial (event 2)
            OBJ(U::OBJ_ARCH_ALTAR),     // Archaedas's wake and fight (event 3)
            U::NPC_ARCHAEDAS,
        }, "uldaman-s3", U::LFG_SECTION_3, /*terminalBossEntry*/ U::NPC_ARCHAEDAS, U::SECTION_3_ENCOUNTER_MASK,
           U::LFG_SECTION_3_HEROIC},
        {"Uldaman", {
            U::NPC_REVELOSH,
            OBJ(U::OBJ_LOST_DWARVES),
            U::NPC_BAELOG,
            U::NPC_IRONAYA,
            U::NPC_SENTINEL,
            U::NPC_STONE_KEEPER,
            U::NPC_GALGANN,
            U::NPC_GRIMLOK,
            OBJ(U::OBJ_KEEPERS_ALTAR),
            OBJ(U::OBJ_ARCH_ALTAR),
            U::NPC_ARCHAEDAS,
        }, "uldaman"},
    }, WingSelect::Explicit, /*defaultWing*/ "uldaman"};
}
