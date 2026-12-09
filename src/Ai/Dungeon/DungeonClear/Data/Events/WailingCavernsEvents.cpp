/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonEventTables.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonRosterBuilders.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/WailingCavernsData.h"

#include "Ai/Dungeon/DungeonClear/Data/DungeonBossInfo.h"
#include "Ai/Dungeon/DungeonClear/Data/DungeonWingRegistry.h"
#include "Ai/Dungeon/DungeonClear/DcValueKeys.h"
#include "Ai/Dungeon/DungeonClear/Util/DcTargeting.h"
#include "AiObjectContext.h"
#include "Creature.h"
#include "InstanceScript.h"
#include "Player.h"
#include "Playerbots.h"

#include <optional>
#include <unordered_map>

// --- Wailing Caverns (map 43), the rework --------------------------------------
//
// Nine encounters (mod-dungeon-bosses src/WailingCaverns; WailingCavernsRework.h
// holds the instance contract this file reads, mirrored in WailingCavernsData.h).
// Two Finder sections and the full clear, each its own run wing (wc-s1, wc-s2, wc):
//
//   Section 1, The Pit of Fangs (LFG 1, heroic 333), from the entrance:
//     1. Lady Anacondra   her four Deviate Guardians first (RoomAggroRegistry).
//     2. Kresh            faction 7, NEUTRAL (s10 #14 B): he never aggroes and
//                         patrols path 273680 in the water. His anchor is the
//                         derived one at his spawn; the clear finds him by entry
//                         wherever he is (DcTargeting::GetLiveBoss scans the map)
//                         and the boss rung's EngageDirect force-engages a
//                         non-hostile boss (Creature::EngageWithTarget), which IS
//                         the explicit attack he needs. No step of its own.
//     3. Lord Cobrahn     his two Pythons and the Druid first. The section ends
//                         here (his kill is section 1's Finder end).
//   Section 2, The Winding Chasm (LFG 332, heroic 334), from (-118.1, -73.1):
//     4. The Deviate Faerie Dragon (the 15% rare) when the instance rolled him
//                         up: no encounter row, so his anchor finishes on his
//                         slot 8 DONE or on the saved roll reading absent. His
//                         Druids and Shambler first.
//     5. Lord Pythas      his room first.
//     6. Skum             the two Druids 22 yd off first.
//     7. The drop         event 1 (kept): settle on the lip, leap onto the island
//                         pad (ruling 70; a run-speed jump lands, a walker falls).
//     8. Lord Serpentis   his Venomwing and Druid first.
//     9. Verdan           the section ends here.
//   The full clear (the default wing) runs both, then:
//    10. The shaft        event 3 (kept): off Verdan's shelf down the open shaft;
//                         the instance gives the leader at the lip its Slow Fall
//                         copy (219404), so the 76.8 yd fall costs nothing.
//    11. Mutanus          the reworked awakening (D9): the Disciple flies to the
//                         ritual spot by himself at the fourth fang lord's DONE.
//                         The anchor is Mutanus's stop beside the bed; at it the
//                         wake event gossips "Wake him." (the Waiting menu's
//                         option 0), the ritual event holds the party in the
//                         chamber through the 10 s channel until he spawns, and
//                         the boss rung fights him. A ritual that ends with
//                         nobody inside, or a wipe, puts the awakening back to
//                         Waiting: the wake event is due again and gossips again.
//
// The stock escort (event 2, OBJ 2) is RETIRED: the rework's Disciple never walks
// a route, so there is nothing to escort. Its ids are never reused.
//
// The Shared Dream portals, the rods, the thorns and the dream twins are the
// kit's held-Soak jobs (BM registry): no step here touches one.
//
// What the clear must NOT do here:
//   * select the Disciple's "Wake him all at once." (the hard mode) or the
//     stand-down (U8): neither is shown to a bot, the wake selects by action
//     (never by position), and it is not due while the hard mode is armed (a
//     human armed it, so a human wakes him);
//   * attack a Fragment of Nightmare (301754, heroic, in the dream): a never-target
//     (s7 #12 A);
//   * talk to Naralex, Disciple Tamra or Disciple Halwen (quest NPCs).
// The nav fence on the Pythas -> Skum wall (DcNavPenaltyRegistry) stays.

namespace
{
    namespace W = DcWailingCaverns;

    // The awakening's state, or AWAKE_IDLE off the rework's instance.
    uint32 AwakeningState(Player* bot)
    {
        InstanceScript* inst = DcTargeting::GetInstanceScript(bot);
        return inst ? inst->GetData(W::DATA_AWAKENING) : W::AWAKE_IDLE;
    }

    // Shared gate of the two awakening events: the run's next anchor is Mutanus
    // (so a section run never touches the Disciple), he is not DONE and not up, and
    // the tank stands at the ritual spot (the Mutanus anchor brought it there).
    bool AtTheRitualWithNoMutanus(Player* bot, AiObjectContext* context)
    {
        if (!bot || !context || bot->GetMapId() != W::MAP_ID)
            return false;
        std::optional<DungeonBossInfo> const next =
            context->GetValue<std::optional<DungeonBossInfo>>(DcKey::NextDungeonBoss)->Get();
        if (!next.has_value() || next->entry != W::NPC_MUTANUS)
            return false;
        InstanceScript* inst = DcTargeting::GetInstanceScript(bot);
        if (!inst)
            return false;
        if ((inst->GetCompletedEncounterMask() & (1u << W::BIT_MUTANUS)) ||
            inst->GetBossState(W::SLOT_MUTANUS) == DONE)
            return false;
        if (bot->FindNearestCreature(W::NPC_MUTANUS, W::MUTANUS_SCAN, /*alive*/ true))
            return false;
        return bot->GetDistance(W::RITUAL_SPOT.x, W::RITUAL_SPOT.y, W::RITUAL_SPOT.z) <= W::WAKE_RANGE;
    }

    // DUE while the Disciple waits at the ritual spot with "Wake him." on offer:
    // the awakening reads Waiting and the hard mode is not armed (an armed flag
    // hides the plain wake; the human who armed it wakes him).
    bool WailingCavernsWakeDue(Player* bot, AiObjectContext* context)
    {
        if (!AtTheRitualWithNoMutanus(bot, context))
            return false;
        InstanceScript* inst = DcTargeting::GetInstanceScript(bot);
        return AwakeningState(bot) == W::AWAKE_WAITING && inst->GetData(W::DATA_HARD_MODE) == 0;
    }

    // DUE through the 10 s ritual until Mutanus is up: hold the party in the
    // chamber (he engages only the players inside it when the channel ends).
    bool WailingCavernsRitualDue(Player* bot, AiObjectContext* context)
    {
        return AtTheRitualWithNoMutanus(bot, context) && AwakeningState(bot) == W::AWAKE_RITUAL;
    }
}

void RegisterWailingCavernsEvents(std::vector<DungeonEvent>& out)
{
    // --- 1. The drop to the island (Serpentis and Verdan) ---------------------
    // The island is a navmesh component the party reaches only by leaping off a
    // ledge (ruling 70): Recast bakes no off-mesh link across the gap, so stock
    // boss-nav calls Serpentis unreachable. The drop objective's anchor is the lip
    // (approach-side mesh, reachable); the event settles the tank on it and jumps
    // the one off-mesh leg onto the pad, and the followers are brought across
    // after it (the sanctioned one-way-drop pattern). The instance's own ledge
    // helper leaves a group with no human to this event.
    //
    // PERSISTENT because the drop is ONE-WAY: a non-persistent anchored event
    // rewinds to step 0 after a >1 s gap (a fight on the pad), and MoveTo(lip)
    // would then walk the bot back toward the unreachable lip. The Jump step is
    // idempotent (Done within its radius of the landing), a second guard.
    out.push_back(
        EventBuilder(W::MAP_ID, W::EVENT_DROP, "Drop to Lord Serpentis")
            .Anchored(/*orderIndex, doc-only*/ W::ORDER_DROP)
            .Persistent()
            // Settle exactly on the lip (the objective's arrive radius may leave
            // the tank a few yards off; too far off and the leap misses the pad).
            .MoveTo(W::DROP_LIP.x, W::DROP_LIP.y, W::DROP_LIP.z, /*radius*/ 3.0f)
            // Leap onto the pad; done once landed, stock boss-nav takes it from there.
            .Jump(W::DROP_LANDING.x, W::DROP_LANDING.y, W::DROP_LANDING.z, /*radius*/ 5.0f)
            .Build());

    // --- 3. The shaft down to the lower caverns (the full clear) -------------
    // After Verdan, Mutanus's chamber is back down in the lower caverns, reached
    // only by the shaft behind Verdan into the pool. The lip column stacks four
    // tiers (shelf -27.5, a mid-shaft ledge -58, the pool floor -105.8 / -111.5):
    // a MoveFall off the lip catches the ledge and a Jump clips the wall, so
    // DropInHole glides the leader over the open mouth (+7 yd in x) and falls pure
    // vertical into the pool; the followers hold at the top and are teleported to
    // the landing once the leader is down. The instance gives anyone at the lip or
    // the mouth its Slow Fall copy, so the fall is harmless. A poly-adjacency walk
    // confirms the pool floor is one component with the chamber.
    //
    // PERSISTENT + ANCHORED, the drop's one-way reasoning.
    out.push_back(
        EventBuilder(W::MAP_ID, W::EVENT_SHAFT, "Drop down to the lower caverns")
            .Anchored(/*orderIndex, doc-only*/ W::ORDER_SHAFT)
            .Persistent()
            // Settle on the lip (and reach stepIndex 1, the persistence sticky).
            .MoveTo(W::SHAFT_LIP.x, W::SHAFT_LIP.y, W::SHAFT_LIP.z, /*radius*/ 4.0f)
            // Glide over the open mouth, fall into the pool, bring the followers down.
            .DropInHole(W::SHAFT_MOUTH.x, W::SHAFT_MOUTH.y, W::SHAFT_MOUTH.z,
                        W::SHAFT_LANDING.x, W::SHAFT_LANDING.y, W::SHAFT_LANDING.z)
            .Build());

    // --- 4. The room pre-clears (RoomAggroRegistry rows) ---------------------
    // The Stockade shape: one Conditional gate, never latched, that holds each
    // room-aggro boss's pull until its room is empty.
    out.push_back(EventBuilder(W::MAP_ID, W::EVENT_ROOM_AGGRO, "Clear the room (room-aggro pre-clear)")
                      .Conditional(&DcRoomAggroPreClearCondition)
                      .KillCreature(/*room trash*/ 0)
                      .Build());

    // --- 5. Wake Naralex: the Disciple's gossip ------------------------------
    // CONDITIONAL + REPEATABLE, folded under Mutanus (the RFD gong shape): the boss
    // rung reads him as a pending summon (no "not spawned" stall) while the tank
    // stands on his anchor, and this event gossips each time the awakening reads
    // Waiting: the first time, after a ritual nobody stayed in, and after a wipe.
    // The step selects "Wake him." by its ACTION (D9's kActionWake), never by
    // position: a human's menu can also hold "Wake him all at once." and the
    // stand-down (D9H), and an armed hard mode hides the plain wake. With the
    // flag armed the event is not due at all, so the run holds on Mutanus's
    // anchor (a human-led run waits for the human; a headless run, which never
    // arms it, cannot meet this) and the test harness's no-progress watchdog
    // fails a run that sits there.
    out.push_back(EventBuilder(W::MAP_ID, W::EVENT_WAKE, "Wake Naralex (the Disciple's gossip)")
                      .Conditional(&WailingCavernsWakeDue)
                      .Repeatable()
                      .PanelBeforeBoss(W::NPC_MUTANUS)
                      .SummonHoldRadius(W::RITUAL_HOLD_RADIUS)
                      .Gossip(W::NPC_DISCIPLE, W::GOSSIP_OPTION_WAKE, W::WAKE_GOSSIP_SEARCH)
                      .GossipByAction(W::GOSSIP_ACTION_WAKE)
                      .Build());

    // --- 6. The ritual: hold in the chamber until Mutanus is up --------------
    // Due while the awakening reads Ritual and he is not up: the party holds where
    // it stands (inside the chamber, at the ritual spot) through the 10 s channel,
    // because Mutanus engages only the players inside the chamber when it ends.
    // A separate event from the wake on purpose: a ritual that falls back to
    // Waiting makes this one not due (it lapses and rewinds) and the wake due
    // again, where one Gossip + WaitForSpawn chain would sit in the wait until its
    // timeout stalled the run. The timeout is a real fault (the scene stuck).
    out.push_back(EventBuilder(W::MAP_ID, W::EVENT_RITUAL, "Naralex's ritual (wait for Mutanus)")
                      .Conditional(&WailingCavernsRitualDue)
                      .Repeatable()
                      .PanelBeforeBoss(W::NPC_MUTANUS)
                      .SummonHoldRadius(W::RITUAL_HOLD_RADIUS)
                      .WaitForSpawn(W::NPC_MUTANUS, /*wantAlive*/ true, W::RITUAL_SPAWN_TIMEOUT_MS)
                      .Build());
}

// --- roster patch ----------------------------------------------------------
void RegisterWailingCavernsRoster(std::vector<BossRosterPatch>& t)
{
    using namespace DcRoster;

    // ORDER. The DBC bits (Anacondra 0, Cobrahn 1, Kresh 2, Pythas 3, Skum 4,
    // Serpentis 5, Verdan 6) would take Cobrahn before Kresh, who stands between
    // Anacondra and him on the route. The seven derived bosses keep their bits and
    // take the route's keys (WailingCavernsData.h ORDER_*).
    //
    // THE RARE. No DungeonEncounter row, so BossSpawnIndex never lists him. Added
    // as a boss finished by his slot 8 (his kill) OR by the saved roll reading
    // absent: an absent dragon is a finished anchor, never a stall. Not
    // optionalByDesign (an optional anchor starts skipped and the run would pass
    // him when he is up).
    DungeonBossInfo rare = MakeBoss(W::NPC_FAERIE_DRAGON, W::MAP_ID, "Deviate Faerie Dragon",
                                    W::FAERIE_DRAGON_SPAWN.x, W::FAERIE_DRAGON_SPAWN.y, W::FAERIE_DRAGON_SPAWN.z,
                                    /*completionFrom*/ 0, W::ORDER_FAERIE_DRAGON,
                                    static_cast<int32>(W::SLOT_FAERIE_DRAGON));
    rare.doneInstanceDataId = static_cast<int32>(W::DATA_RARE_ROLL);
    rare.doneInstanceDataValue = W::RARE_ABSENT;

    // MUTANUS. Summoned by D9's ritual (no spawn), so BossSpawnIndex cannot derive
    // him; his encounter (592, heroic 1163) is a kill credit on bit 7. Anchored at
    // his stop beside the bed, 1.2 yd from the ritual spot, which is where the wake
    // and ritual events need the tank. His slot 7 DONE ends the anchor too.
    DungeonBossInfo mutanus = MakeBossWithBit(W::NPC_MUTANUS, W::MAP_ID, "Mutanus the Devourer", W::MUTANUS_STOP.x,
                                              W::MUTANUS_STOP.y, W::MUTANUS_STOP.z, W::BIT_MUTANUS,
                                              W::ORDER_MUTANUS);
    mutanus.doneBossStateIndex = static_cast<int32>(W::SLOT_MUTANUS);

    // THE DROP (event 1): the lip, on the approach side. Latched by the event (the
    // Jump's landing); objectives carry no kill-bit.
    DungeonBossInfo drop = MakeObjective(OBJ(W::OBJ_DROP), /*encounterIndex*/ W::SLOT_SERPENTIS, W::MAP_ID,
                                         "Drop to Lord Serpentis", W::DROP_LIP.x, W::DROP_LIP.y, W::DROP_LIP.z,
                                         W::DROP_ARRIVE_RADIUS, /*gateEntry*/ 0, /*hook*/ 0, W::EVENT_DROP,
                                         W::ORDER_DROP);

    // THE SHAFT (event 3, the full clear only): the lip behind Verdan.
    DungeonBossInfo shaft = MakeObjective(OBJ(W::OBJ_SHAFT), /*encounterIndex*/ W::SLOT_MUTANUS, W::MAP_ID,
                                          "Drop down to the lower caverns", W::SHAFT_LIP.x, W::SHAFT_LIP.y,
                                          W::SHAFT_LIP.z, W::SHAFT_ARRIVE_RADIUS, /*gateEntry*/ 0, /*hook*/ 0,
                                          W::EVENT_SHAFT, W::ORDER_SHAFT);

    BossRosterPatch p;
    p.mapId = W::MAP_ID;
    p.reorder = {
        { W::NPC_ANACONDRA, W::ORDER_ANACONDRA },
        { W::NPC_KRESH, W::ORDER_KRESH },
        { W::NPC_COBRAHN, W::ORDER_COBRAHN },
        { W::NPC_PYTHAS, W::ORDER_PYTHAS },
        { W::NPC_SKUM, W::ORDER_SKUM },
        { W::NPC_SERPENTIS, W::ORDER_SERPENTIS },
        { W::NPC_VERDAN, W::ORDER_VERDAN },
    };
    // Neither is ever derived (no spawn, no encounter row); removed so a database
    // that did list one keeps a single anchor.
    p.remove = { W::NPC_MUTANUS, W::NPC_FAERIE_DRAGON };
    p.add = { rare, drop, shaft, mutanus };
    t.push_back(std::move(p));
}

// --- wing layout -------------------------------------------------------------
void RegisterWailingCavernsWings(std::unordered_map<uint32, DungeonWingLayout>& store)
{
    // One connected map queued as two Finder sections (the Gnomeregan shape). The
    // wing is chosen per RUN (WingSelect::Explicit, see DcRunWing): the queue-fill
    // latches the LFG dungeon's section (1 / 333 -> wc-s1, 332 / 334 -> wc-s2), a
    // test row or `dc on <wing>` picks one by hand, and anything else runs the
    // whole dungeon, the default wing, which sits last so WingOf / WingName still
    // label each boss with its section. No region rows: section 2's start is on
    // the same floor as the entrance, so a fallback by position would guess.
    //
    // Each section ends on its Finder end boss (Cobrahn, Verdan); the full clear
    // on Mutanus. The masks are the sections' DungeonEncounter bits; the rare
    // (slot 8) and the hard mode (slot 9) have none.
    using DcRoster::OBJ;
    store[W::MAP_ID] = {true, {
        {"Wailing Caverns (The Pit of Fangs)", {
            W::NPC_ANACONDRA,
            W::NPC_KRESH,
            W::NPC_COBRAHN,
        }, "wc-s1", W::LFG_SECTION_1, /*terminalBossEntry*/ W::NPC_COBRAHN, W::SECTION_1_ENCOUNTER_MASK,
           W::LFG_SECTION_1_HEROIC},
        {"Wailing Caverns (The Winding Chasm)", {
            W::NPC_FAERIE_DRAGON,
            W::NPC_PYTHAS,
            W::NPC_SKUM,
            OBJ(W::OBJ_DROP),
            W::NPC_SERPENTIS,
            W::NPC_VERDAN,
        }, "wc-s2", W::LFG_SECTION_2, /*terminalBossEntry*/ W::NPC_VERDAN, W::SECTION_2_ENCOUNTER_MASK,
           W::LFG_SECTION_2_HEROIC},
        {"Wailing Caverns", {
            W::NPC_ANACONDRA,
            W::NPC_KRESH,
            W::NPC_COBRAHN,
            W::NPC_FAERIE_DRAGON,
            W::NPC_PYTHAS,
            W::NPC_SKUM,
            OBJ(W::OBJ_DROP),
            W::NPC_SERPENTIS,
            W::NPC_VERDAN,
            OBJ(W::OBJ_SHAFT),
            W::NPC_MUTANUS,
        }, "wc", /*lfgDungeonId*/ 0, /*terminalBossEntry*/ W::NPC_MUTANUS, W::FULL_CLEAR_ENCOUNTER_MASK},
    }, WingSelect::Explicit, /*defaultWing*/ "wc"};
}
