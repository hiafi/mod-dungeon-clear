/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonEventTables.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonRosterBuilders.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/RazorfenDownsData.h"

#include "InstanceScript.h"
#include "Player.h"
#include "Playerbots.h"
#include "SharedDefines.h"
#include "Ai/Dungeon/DungeonClear/Util/DcTargeting.h"

// --- Razorfen Downs (map 129), the rework ---------------------------------------
//
// Six encounters (mod-dungeon-bosses src/RazorfenDowns; RazorfenDownsRework.h holds
// the instance contract this file reads, mirrored in RazorfenDownsData.h). One
// Finder entry (20, heroic 337, both ending on Amnennar) and one run, the route
// order (HANDOFF s3.12; the DBC bits would take Tuten'kash first and the Idol, bit 4,
// last, so every anchor is ordered by an explicit key, ORDER_*):
//
//   1. The Idol            an objective at the channel point (event 3, "Begin the
//                          ritual"): clear the idol room's stock trash, take
//                          Belnistrasz's gossip, hold at the channel point through
//                          the four waves and Plaguemaw until slot 4 reads DONE.
//                          Plaguemaw (7356) is a summon: no anchor ever points at
//                          him (D1).
//   2. The gong            an objective on the gong's platform (event 1): clear the
//                          platform's pack, ring once. Finished by the gong phase
//                          reading rung (data 148917 == 1) or by Tuten'kash's slot.
//      Tuten'kash          anchored at his fight spot in the room west of the gong
//                          (HANDOFF s10 #14 A), where the ring summons him (S0
//                          rev); event 2 walks the party onto the spot once he is
//                          up, inside his 12 yd notice.
//   3. Mordresh Fire Eye   anchored at the foot of his mound (D3); Ambassador Malcin
//                          (normal only, S0) is cleared first (room row).
//   4. Glutton             his hall's stock trash first (room row, D4's list).
//   5. Ragglesnout         the 30% rare when the instance rolled him up: no slot and
//                          no encounter row, so his anchor finishes on the saved roll
//                          reading absent or on his kill flag (data 106).
//   6. Amnennar            plain boss-nav to his room; the run ends here.
//
// Heroic keeps the normal entries and bits (1180-1184 copy them), so the patch's
// gate is Any. The fights' own jobs (the waves and the oven, the strands, the
// flock, the corpses, the marks, the spectres and storms) are the boss mechanics
// registry's (BM descriptors): no step here touches one.
//
// What the clear must NOT do here:
//   * use the Coldbringer's Phylactery (301590, The Long Cold, heroic only, a
//     human's choice): its script refuses a bot and no step here is on it;
//   * attack Belnistrasz (friendly; not selectable and immune while he channels):
//     the only step on him is the gossip;
//   * ring the gong twice: the ring is skipped once the phase reads rung, and the
//     objective is finished then.

namespace
{
    namespace R = DcRazorfenDowns;

    // --- "Approach Tuten'kash" (event 2, conditional, repeatable) ---------------
    // Due while the ring has summoned him and his slot is not yet DONE. He is a
    // TempSummon (no spawn id), invisible to the map-wide spawn-store scan
    // (FindLiveCreatureOnMap), but a grid FindNearestCreature sees him. Reads false
    // before the ring (the gong objective owns that phase) and once his encounter
    // bit is set (dead).
    bool RfdTutenkashUp(Player* bot, AiObjectContext* /*context*/)
    {
        InstanceScript* inst = DcTargeting::GetInstanceScript(bot);
        if (inst && (inst->GetCompletedEncounterMask() & (1u << R::SLOT_TUTENKASH)))
            return false;
        return bot->FindNearestCreature(R::NPC_TUTENKASH, R::TUTENKASH_SCAN, /*alive*/ true) != nullptr;
    }
}

void RegisterRazorfenDownsEvents(std::vector<DungeonEvent>& out)
{
    namespace R = DcRazorfenDowns;

    // --- 1. Ring the gong (OBJ(2), key 2, before Tuten'kash) -------------------
    // One ring (HANDOFF s7 #15 A): the gong's stock SmartAI row 0 summons four Tomb
    // Fiends, two Tomb Reavers and Tuten'kash at his fight spot in the room west of
    // the gong, 34.8 yd away, while GetData(148917) == 0; the Fiends and Reavers zone
    // into combat and come to the gong. The objective sits on the platform so boss-nav carries the
    // tank there (an event-driven long walk fights the pull camps); the
    // objective is finished the moment the phase reads rung (1) or his slot DONE, so
    // the event is due exactly while GetData(148917) == 0 and he lives undefeated.
    //   1. Settle on the platform (a leading MoveTo marks the event started, RB-83).
    //   2. Clear the platform's pack (the Quilguard 2.3 yd from the gong and the
    //      three with it) and the north mouth pack of Tuten'kash's room (23.9 to
    //      28.9 yd, 3.6 yd down), so the ring's waves and his fight do not land on
    //      a live pack (F-1c: both stay live, in or at his arena).
    //   3. Ring, skipped when the phase already reads rung (never twice).
    // PERSISTENT: the clear reaches past the arrive ring (RB-138), and a combat gap
    // must not rewind it to a second clear judged from off the platform.
    out.push_back(EventBuilder(R::MAP_ID, R::EVENT_GONG, "Ring the gong (one ring)")
                      .Anchored(R::ORDER_TUTENKASH)
                      .Persistent()
                      .MoveTo(R::GONG.x, R::GONG.y, R::GONG.z, R::GONG_SETTLE_RADIUS)
                      .ClearRadius(R::GONG.x, R::GONG.y, R::GONG.z, R::GONG_CLEAR_RADIUS, R::GONG_CLEAR_ZBAND)
                      .UseGO(R::GO_GONG, R::GONG_USE_SEARCH).SkipIfInstanceData(R::DATA_GONG, R::GONG_RUNG)
                      .Build());

    // --- 2. Approach Tuten'kash (conditional, repeatable) -----------------------
    // He waits at his fight spot with a 12 yd notice (D2). Boss-nav reaches his
    // anchor there, but live-boss tracking cannot see a summon, so the tank could
    // hold at the anchor's edge outside his notice ("holding for at-boss", live=0).
    // This walks the party onto his spot. REPEATABLE: the completed step holds the
    // tank planted there until aggro lands and the combat engine takes over, and it
    // heals itself if he evades and walks home. Folded under him in the panel; the
    // pending-summon hold keeps the dynamic pull from towing the tank off while he
    // is up (DcTargeting::IsHoldingForSummonEvent).
    out.push_back(EventBuilder(R::MAP_ID, R::EVENT_APPROACH_TUTENKASH, "Approach Tuten'kash")
                      .Conditional(&RfdTutenkashUp)
                      .Repeatable()
                      .PanelBeforeBoss(R::NPC_TUTENKASH)
                      .MoveTo(R::WEB_FIGHT_SPOT.x, R::WEB_FIGHT_SPOT.y, R::WEB_FIGHT_SPOT.z,
                              R::WEB_APPROACH_RADIUS)
                      .Build());

    // --- 3. Begin the ritual (OBJ(1), key 1, the Idol) --------------------------
    // D1's contract. Belnistrasz stands at the channel point and offers "Begin the
    // ritual." while slot 4 is NOT_STARTED; the start is refused while a living
    // hostile non-critter unit stands in the idol room (s7 #21 A).
    //   1. Settle on the channel point (a leading MoveTo marks the event started,
    //      RB-83; the ring a yard outside the objective's).
    //   2. Clear the room: 40 yd round the channel point on the room's floor band
    //      (z 49.6 to 60.6, the level above out), the whole box and both wave
    //      doorways (the twelve stock hostiles stand 4.3 to 22.8 yd out; the next
    //      cave's 41.7); HANDOFF s10 #78 B.
    //   3. The gossip, by action (D1's "Begin the ritual.", 1001). No wait after it
    //      (#78 B): the select runs in the same tick, so the slot already reads
    //      IN_PROGRESS when the hold looks; a refusal rewinds to step 1.
    //   4. Hold at the channel point from the start until slot 4 reads DONE
    //      (Plaguemaw's death); the waves come to the party by the north-west and
    //      south-west exits, Plaguemaw by the north-east (HANDOFF s10 (d)). A wipe
    //      (no living player in the room, its doorways counted inside, for 3 s)
    //      ends the ritual by script:
    //      the slot goes back to NOT_STARTED (FAIL also counts), the hold stands
    //      down and the event rewinds to the clear and the gossip (B17).
    // PERSISTENT: the clear reaches past the arrive ring (RB-138), and the hold must
    // survive the combat gaps between waves. A persistent anchored event also
    // stands the pull system down while it drives, so no drag-back camp walks the
    // party out of the room (the ritual's wipe rule). The objective is finished by
    // slot 4 DONE, so a re-entered instance never replays it.
    out.push_back(EventBuilder(R::MAP_ID, R::EVENT_RITUAL, "Begin the ritual (the Idol)")
                      .Anchored(R::ORDER_IDOL)
                      .Persistent()
                      .MoveTo(R::CHANNEL_POINT.x, R::CHANNEL_POINT.y, R::CHANNEL_POINT.z, R::IDOL_SETTLE_RADIUS)
                      .ClearRadius(R::CHANNEL_POINT.x, R::CHANNEL_POINT.y, R::IDOL_CLEAR_Z, R::IDOL_CLEAR_RADIUS,
                                   R::IDOL_CLEAR_ZBAND)
                      .Gossip(R::NPC_BELNISTRASZ, /*option*/ 0).GossipByAction(R::GOSSIP_ACTION_BEGIN)
                      .MoveToHoldUntilBossState(R::CHANNEL_POINT.x, R::CHANNEL_POINT.y, R::CHANNEL_POINT.z,
                                                R::IDOL_HOLD_RADIUS, R::SLOT_IDOL, DcBossStateBit(R::STATE_DONE))
                          .RestartOnBossState(DcBossStateBit(R::STATE_NOT_STARTED) | DcBossStateBit(R::STATE_FAIL))
                          .Timeout(R::IDOL_RITUAL_TIMEOUT_MS)
                      .Build());

    // --- 4. The room pre-clears (RoomAggroRegistry rows) ------------------------
    // The Stockade shape: one Conditional gate, never latched, that holds each
    // room-aggro boss's pull until its room is empty (Mordresh: Malcin; Glutton:
    // his hall).
    out.push_back(EventBuilder(R::MAP_ID, R::EVENT_ROOM_AGGRO, "Clear the room (room-aggro pre-clear)")
                      .Conditional(&DcRoomAggroPreClearCondition)
                      .KillCreature(/*room trash*/ 0)
                      .Build());
}

// --- roster patch ----------------------------------------------------------
// Every anchor on the route's key (R::ORDER_*), never by DBC bit. The derived
// roster (post-deploy and pre-deploy alike) holds Mordresh, Glutton and Amnennar at
// their spawns; Tuten'kash and Plaguemaw have no spawn, Ragglesnout no encounter
// row. Final order:
//   1 the Idol | 2 the gong -> Tuten'kash | 3 Mordresh | 4 Glutton |
//   5 Ragglesnout | 6 Amnennar.
void RegisterRazorfenDownsRoster(std::vector<BossRosterPatch>& t)
{
    using namespace DcRoster;
    namespace R = DcRazorfenDowns;

    // THE IDOL (event 3): a travel objective at the channel point, finished by its
    // slot 4 DONE (Plaguemaw's death; encounter 1179, bit 4). Never a boss anchor
    // on Plaguemaw: he is the ritual's last summon.
    DungeonBossInfo idol = MakeObjective(OBJ(R::OBJ_IDOL), R::SLOT_IDOL, R::MAP_ID, "The Idol (begin the ritual)",
                                         R::CHANNEL_POINT.x, R::CHANNEL_POINT.y, R::CHANNEL_POINT.z,
                                         R::IDOL_ARRIVE_RADIUS, /*gateEntry*/ 0, /*hook*/ 0, R::EVENT_RITUAL,
                                         R::ORDER_IDOL);
    idol.doneBossStateIndex = static_cast<int32>(R::SLOT_IDOL);

    // THE GONG (event 1): a travel objective on the platform, sharing Tuten'kash's
    // key (an objective sorts before a boss at the same key). Finished by the phase
    // reading rung (data 148917 == 1) or by his slot DONE; a reload before his kill
    // reads 0 again (his summon is gone), so the run rings again.
    DungeonBossInfo gong = MakeObjective(OBJ(R::OBJ_GONG), R::SLOT_TUTENKASH, R::MAP_ID, "Ring the gong",
                                         R::GONG.x, R::GONG.y, R::GONG.z, R::GONG_ARRIVE_RADIUS, /*gateEntry*/ 0,
                                         /*hook*/ 0, R::EVENT_GONG, R::ORDER_TUTENKASH);
    gong.doneBossStateIndex = static_cast<int32>(R::SLOT_TUTENKASH);
    gong.doneInstanceDataId = static_cast<int32>(R::DATA_GONG);
    gong.doneInstanceDataValue = R::GONG_RUNG;

    // TUTEN'KASH. No DB spawn (the ring summons him), so BossSpawnIndex never lists
    // him. Added with his kill-bit at his fight spot, where he waits and fights.
    DungeonBossInfo tutenkash = MakeBossWithBit(R::NPC_TUTENKASH, R::MAP_ID, "Tuten'kash", R::WEB_FIGHT_SPOT.x,
                                                R::WEB_FIGHT_SPOT.y, R::WEB_FIGHT_SPOT.z, R::SLOT_TUTENKASH,
                                                R::ORDER_TUTENKASH);

    // MORDRESH. Anchored at the foot of his mound (D3), not on the mound top where
    // his spawn stands; re-added with his own kill-bit.
    DungeonBossInfo mordresh = MakeBossWithBit(R::NPC_MORDRESH, R::MAP_ID, "Mordresh Fire Eye", R::MORDRESH_FOOT.x,
                                               R::MORDRESH_FOOT.y, R::MORDRESH_FOOT.z, R::SLOT_MORDRESH,
                                               R::ORDER_MORDRESH);

    // RAGGLESNOUT, the rare. No slot and no encounter row (s7 #10 A), so his
    // encounterIndex is parked past bit 31 (MakeBoss leaves it 0 without a slot,
    // which is Tuten'kash's bit). Finished by the saved roll reading absent or by
    // the instance's kill flag: an absent rare is a finished anchor, never a stall,
    // and a corpse that despawns never makes him a target again. Not
    // optionalByDesign (an optional anchor starts skipped and the run would pass
    // him when he is up).
    DungeonBossInfo ragglesnout = MakeBoss(R::NPC_RAGGLESNOUT, R::MAP_ID, "Ragglesnout", R::RAGGLESNOUT_SPAWN.x,
                                           R::RAGGLESNOUT_SPAWN.y, R::RAGGLESNOUT_SPAWN.z, /*completionFrom*/ 0,
                                           R::ORDER_RAGGLESNOUT);
    ragglesnout.encounterIndex = 64;
    ragglesnout.doneInstanceDataId = static_cast<int32>(R::DATA_RAGGLESNOUT_ROLL);
    ragglesnout.doneInstanceDataValue = R::RARE_ABSENT;
    ragglesnout.doneInstanceDataAltId = static_cast<int32>(R::DATA_RAGGLESNOUT_KILLED);
    ragglesnout.doneInstanceDataAltValue = 1;

    BossRosterPatch p;
    p.mapId = R::MAP_ID;
    p.reorder = {
        { R::NPC_GLUTTON, R::ORDER_GLUTTON },
        { R::NPC_AMNENNAR, R::ORDER_AMNENNAR },
    };
    // The re-anchored and the never-derived: one anchor each, whatever the database
    // listed (Plaguemaw too, should a spawn ever appear).
    p.remove = { R::NPC_TUTENKASH, R::NPC_PLAGUEMAW, R::NPC_MORDRESH, R::NPC_RAGGLESNOUT };
    p.add = { idol, gong, tutenkash, mordresh, ragglesnout };
    t.push_back(std::move(p));
}
