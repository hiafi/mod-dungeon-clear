/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonEventTables.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonRosterBuilders.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/ZulGurubData.h"

#include "Creature.h"
#include "GameObject.h"
#include "InstanceScript.h"
#include "MotionMaster.h"
#include "Player.h"
#include "SharedDefines.h"
#include "Ai/Dungeon/DungeonClear/Util/DcTargeting.h"
#include "Ai/Dungeon/DungeonClear/Util/DungeonEventExecutor.h"
#include "AiObjectContext.h"
#include "Ai/Dungeon/DungeonClear/DcValueKeys.h"

#include <array>
#include <cstddef>
#include <optional>
#include <unordered_set>
#include <vector>

// --- Zul'Gurub (map 309), the rework -------------------------------------------
//
// Ten encounters (mod-dungeon-bosses src/ZulGurub; ZulGurubRework.h holds the
// instance contract, mirrored in ZulGurubData.h). A raid: DC owns everything
// BETWEEN fights and stands down inside an encounter (DcBossStandDown); the boss
// frames, BM and the playerbots raid strategies run the fights. The roster the
// clear walks (Zul'Gurub build HANDOFF section 3.12):
//
//   * Venoxis, Mar'li, Thekal, Jin'do, Hakkar auto-derive from BossSpawnIndex
//     (kill-credit rows + spawns) and keep their DBC bits.
//   * JEKLIK (14517) spawns on her cave ledge, off the mesh, and flies to her
//     ground spot in the bowl's open middle (section 7 #24 A) once pulled. Her
//     anchor is that ground spot, where the raid stages; BossPullbackRegistry's
//     row (same spot) has the tank force her into combat from under the ledge
//     and run home, so she lands on the raid. The bowl round the spot is
//     cleared first (D1's list, a point clear: event 6), out to 78 yd.
//   * ARLOKK (14515) has no spawn row: the Gong of Bethekk (GO 180526) summons
//     her. A boss anchor ON the gong and the repeatable ring event below; the
//     rework keeps the gong as her start (D5; the second, in-fight gong is
//     hers, not DC's). Completion reads slot 3 (DATA_ARLOKK). The event
//     clears the plaza and its galleries first (D5's list), then rings. She
//     appears 55 yd east and walks home NOT under evade (aggressive on the
//     way): the walk event (7) holds the raid on the gong until she is home
//     or has pulled, so DC never pulls her mid-walk.
//   * MANDOKIR (11382) waits on his ledge 23.5 yd above the plaza until the
//     Vilebranch Speaker (11391) dies at the fight spot; then he rides down
//     (stock, kept by D6). His anchor is the fight spot, and the Speaker event
//     clears the plaza round it (D6's list, trash entries only; its north arc
//     first, so no walk between packs passes the Speaker) and then kills
//     the Speaker there. The Speaker respawns on Mandokir's reset (Df-18), so
//     the event is repeatable.
//   * GAHZ'RANKA (15114) and the EDGE OF MADNESS (15082-15085) have no spawn
//     rows: a Mudskunk Lure or Gurubashi Mojo Madness summons them in the game.
//     Bots cannot farm those items, so they are OBJECTIVE anchors, optional by
//     design (skipped on every run unless a test run opts them in: the
//     zg-gahzranka / zg-edge rows focus them, and DcTestRunJob's raid test
//     profile summons them through the instance's one summon path, Df-36). The
//     event clears the staging ground (D7's bank, D8's brazier: trash entries
//     only), holds the raid there until the body stands (the summon waits for
//     the clear), lets it land or the heroic three stand, engages it and holds
//     until the slot reads DONE, rewinding on a wipe.
//   * VENOXIS, MAR'LI, THEKAL, JIN'DO and HAKKAR stand on the mesh before their
//     pulls: RoomAggroRegistry rows clear their rooms with pull-outs (event 5).
//     Hakkar's is his deck only (D10); his Sons and pools are the fight's.
//
// What the clear must NOT do here: touch the five altars (the hard modes are a
// human's call, Df-9), the floor gong 301425, the brazier, the Tablet or the
// lure items; no step names them. Arlokk's forcefield (the only door that ever
// shuts) and the Gates behind the entrance are navigation-ignored as one cluster
// (DcEventDoorRegistry).
//
// Every number is the rework's (ZulGurubData.h); the stock-authored version this
// replaces forced Jeklik at the west rim (-12286.9, -1384.0) and left Mandokir,
// Gahz'ranka and the Edge to the auto-derived list.

namespace
{
    namespace Z = DcZulGurub;

    // The gong event's reach: it first clears the plaza (out to 55 yd from its
    // middle), so it stays due while the tank chases a pack across it. The ring
    // itself is a UseGO from the search radius.
    constexpr float kGongSearch = 80.0f;

    // Pull stand-down radius around the gong and around Arlokk once she is up.
    // The default 80yd holds the pull off ~58 elites (the Zulian Panther pens,
    // Hakkari Shadow Hunters, the Blood Drinkers and Berserker on the way in), so
    // the tank would walk into them instead of pulling them. 20yd covers the gong
    // platform and her home point (7yd from the gong).
    constexpr float kGongHoldRadius = 20.0f;

    // Arlokk's walk home: the raid stands on the gong (7 yd west of her home,
    // her walk comes from the east) and re-checks once a second.
    constexpr float kArlokkWalkHoldRadius = 8.0f;
    constexpr uint32 kArlokkWalkPollMs = 1000;

    // The Speaker stands at the fight spot; the event engages him from this far.
    constexpr float kSpeakerSearch = 60.0f;
    // Pull stand-down around the fight spot while the Speaker event is due: the
    // plaza packs beyond it are pulled first (NM: 1 / 11 / 18 within 25 / 45 / 65).
    constexpr float kSpeakerHoldRadius = 25.0f;

    // The summoned encounters: the raid holds within this of the staging spot
    // until the body stands, then engages it from up to kSummonEngageSearch.
    constexpr float kSummonHoldRadius = 12.0f;
    // The leading MoveTo must be done on the tick the tank arrives (STAGE-BR-GZ4).
    static_assert(kSummonHoldRadius >= Z::SUMMON_ARRIVE_RADIUS + 0.5f, "arriving completes the leading MoveTo");
    constexpr float kSummonEngageSearch = 120.0f;
    // After the body stands: Gahz'ranka surfaces and leaps onto the bank,
    // passive and unattackable until he lands (D7: about 1.5 s, a 4 s timeout
    // teleport); the heroic Edge stands its other three bodies 3 s after the
    // first (D8). One wait covers both on either difficulty.
    constexpr uint32 kGahzLandMs = 4500;
    constexpr uint32 kEdgeStandMs = 3500;
    // A point clear's own budget (the room's packs, a wipe on one included).
    constexpr uint32 kPointClearTimeoutMs = 15 * 60 * 1000;
    // A fight plus its walk-in: the event's own clock (Persistent: it keeps
    // running across the combat gaps of a wipe and the retry).
    constexpr uint32 kSummonFightTimeoutMs = 25 * 60 * 1000;

    // True when `entry` is the run's next anchor. The ZG start events are tied
    // to their boss's turn: the plaza and the bowl are crossed on the way to
    // other bosses, and an early Speaker kill or gong would start a fight out
    // of order.
    bool IsNext(AiObjectContext* context, uint32 entry)
    {
        if (!context)
            return false;
        std::optional<DungeonBossInfo> const next =
            context->GetValue<std::optional<DungeonBossInfo>>(DcKey::NextDungeonBoss)->Get();
        return next.has_value() && next->entry == entry;
    }

    bool SlotIdle(InstanceScript* inst, uint32 slot)
    {
        if (!inst)
            return false;
        EncounterState const state = inst->GetBossState(slot);
        return state != DONE && state != IN_PROGRESS;
    }

    // Due while she is next, absent and not dead, and the gong selectable, with
    // the tank within kGongSearch of it (the plaza clear's chase stays inside).
    bool ArlokkGongDue(Player* bot, AiObjectContext* context)
    {
        if (!IsNext(context, Z::NPC_ARLOKK))
            return false;
        if (DcTargeting::FindLiveCreatureOnMap(bot, Z::NPC_ARLOKK))
            return false;
        InstanceScript* inst = DcTargeting::GetInstanceScript(bot);
        if (inst && inst->GetBossState(Z::SLOT_ARLOKK) == DONE)
            return false;
        GameObject* gong = bot->FindNearestGameObject(Z::GO_GONG_OF_BETHEKK, 200.0f);
        if (!gong || gong->HasGameObjectFlag(GO_FLAG_NOT_SELECTABLE))
            return false;
        return bot->GetDistance2d(gong) <= Z::ARLOKK_GONG_ACTIVATE;
    }

    // Due while Mandokir is next and still up on his ledge: his encounter
    // neither DONE nor running, the Speaker alive and the tank within reach of
    // the plaza (the clear's chase stays inside it).
    bool MandokirSpeakerDue(Player* bot, AiObjectContext* context)
    {
        if (!IsNext(context, Z::NPC_MANDOKIR))
            return false;
        if (!SlotIdle(DcTargeting::GetInstanceScript(bot), Z::SLOT_MANDOKIR))
            return false;
        if (bot->GetDistance2d(Z::MANDOKIR_FIGHT.x, Z::MANDOKIR_FIGHT.y) > Z::MANDOKIR_SPEAKER_ACTIVATE)
            return false;
        return DcTargeting::FindLiveCreatureOnMap(bot, Z::NPC_VILEBRANCH_SPEAKER) != nullptr;
    }

    // Arlokk's walk home: due while she is next and up, out of combat with her
    // encounter idle, and still walking home (the summon walk from the gong, or
    // the evade walk after a wipe). Not under evade on the summon walk (D5,
    // STAGE-R-PRI-B m3), so a pull before she arrives would take her on the
    // way; holding here leaves the pull to her (she aggroes the raid on the
    // gong as she comes in) or to the ordinary engage once she stands home.
    bool ArlokkWalkDue(Player* bot, AiObjectContext* context)
    {
        if (!IsNext(context, Z::NPC_ARLOKK))
            return false;
        if (!SlotIdle(DcTargeting::GetInstanceScript(bot), Z::SLOT_ARLOKK))
            return false;
        Creature* arlokk = DcTargeting::FindLiveCreatureOnMap(bot, Z::NPC_ARLOKK);
        if (!arlokk || arlokk->IsInCombat())
            return false;
        bool const homeMotion = arlokk->GetMotionMaster()->GetCurrentMovementGeneratorType() == HOME_MOTION_TYPE;
        return Z::ArlokkWalkingHome(homeMotion, arlokk->isMoving(),
                                    arlokk->GetExactDist2d(Z::ARLOKK_HOME.x, Z::ARLOKK_HOME.y));
    }

    // Jeklik's bowl: due while she is next and idle on her ledge. Proximity arms
    // the first activation only; once seen due it stays due until the clear
    // latches (a chase across the bowl must not read as completion to the
    // conditional sweep: Uldaman DIAG-1 A). Her pull ends it either way.
    bool JeklikBowlDue(Player* bot, AiObjectContext* context)
    {
        if (!IsNext(context, Z::NPC_JEKLIK))
            return false;
        if (!SlotIdle(DcTargeting::GetInstanceScript(bot), Z::SLOT_JEKLIK))
            return false;
        Creature* jeklik = DcTargeting::FindLiveCreatureOnMap(bot, Z::NPC_JEKLIK);
        if (!jeklik || jeklik->IsInCombat())
            return false;
        auto const& seen = context->GetValue<std::unordered_set<uint32>&>(DcKey::SeenDueEvents)->Get();
        if (seen.count(DungeonEventExecutor::ConditionalLatchKey(Z::EVENT_JEKLIK_BOWL)))
            return true;
        return bot->GetDistance2d(Z::JEKLIK_GROUND.x, Z::JEKLIK_GROUND.y) <= Z::JEKLIK_BOWL_ACTIVATE;
    }

    template <std::size_t N>
    std::vector<uint32> Entries(std::array<std::uint32_t, N> const& a)
    {
        return std::vector<uint32>(a.begin(), a.end());
    }
}

void RegisterZulGurubEvents(std::vector<DungeonEvent>& out)
{
    // RING THE GONG: clear the plaza and its galleries (D5's list), then one
    // click. REPEATABLE so the event stays pending (which keeps the not-spawned
    // stall off Arlokk's anchor) until she is up; after a wipe she walks home and
    // stays (D5), so the gong is not needed again. PanelBeforeBoss folds the row
    // into Arlokk's and holds the dynamic pull off while the tank parks on the
    // gong, but only within kGongHoldRadius. She spawns 55yd east and walks home
    // beside the gong, aggressive on the way (not under evade): the walk event
    // below holds the raid on the gong until she arrives or pulls.
    out.push_back(EventBuilder(Z::MAP_ID, Z::EVENT_RING_GONG, "Ring the Gong of Bethekk")
                      .Conditional(&ArlokkGongDue)
                      .Repeatable()
                      .PanelBeforeBoss(Z::NPC_ARLOKK)
                      .SummonHoldRadius(kGongHoldRadius)
                      .ClearRadius(Z::ARLOKK_PLAZA.center.x, Z::ARLOKK_PLAZA.center.y, Z::ARLOKK_PLAZA.center.z,
                                   Z::ARLOKK_PLAZA.radius, Z::ARLOKK_PLAZA.zBand)
                          .Timeout(kPointClearTimeoutMs)
                      .UseGO(Z::GO_GONG_OF_BETHEKK, kGongSearch)
                      .Build());

    // ARLOKK WALKS HOME: hold on the gong (one-second waits, re-run while due)
    // until she stands home or has pulled; the condition going false ends it
    // and the ordinary engage (or her own aggro on the raid) takes over.
    // Repeatable: the evade walk after a wipe holds the same way. Folded into
    // her row; the gong event (registered first) keeps the pull hold radius.
    out.push_back(EventBuilder(Z::MAP_ID, Z::EVENT_ARLOKK_WALK, "Wait for Arlokk to walk home")
                      .Conditional(&ArlokkWalkDue)
                      .Repeatable()
                      .PanelBeforeBoss(Z::NPC_ARLOKK)
                      .SummonHoldRadius(kGongHoldRadius)
                      .MoveTo(Z::GONG.x, Z::GONG.y, Z::GONG.z, kArlokkWalkHoldRadius)
                      .Wait(kArlokkWalkPollMs)
                      .Build());

    // KILL THE SPEAKER: Mandokir's start (D6, Df-18), after the plaza's trash:
    // its north arc first (MANDOKIR_NORTH: the walks between the packs keep off
    // the Speaker's aggro reach), then the rest nearest-first. Repeatable: he
    // respawns on Mandokir's reset, so a wipe runs it again (the clears are
    // no-ops by then). The test health knob is armed before it: the
    // frame takes the knobs at Mandokir's engage, 5-8 s after the Speaker dies.
    out.push_back(EventBuilder(Z::MAP_ID, Z::EVENT_SPEAKER, "Kill the Vilebranch Speaker")
                      .Conditional(&MandokirSpeakerDue)
                      .Repeatable()
                      .PanelBeforeBoss(Z::NPC_MANDOKIR)
                      .SummonHoldRadius(kSpeakerHoldRadius)
                      .ClearRadius(Z::MANDOKIR_NORTH.center.x, Z::MANDOKIR_NORTH.center.y, Z::MANDOKIR_NORTH.center.z,
                                   Z::MANDOKIR_NORTH.radius, Z::MANDOKIR_NORTH.zBand)
                          .OnlyEntries(Entries(Z::MANDOKIR_PLAZA_TRASH))
                          .Timeout(kPointClearTimeoutMs)
                      .ClearRadius(Z::MANDOKIR_PLAZA.center.x, Z::MANDOKIR_PLAZA.center.y, Z::MANDOKIR_PLAZA.center.z,
                                   Z::MANDOKIR_PLAZA.radius, Z::MANDOKIR_PLAZA.zBand)
                          .OnlyEntries(Entries(Z::MANDOKIR_PLAZA_TRASH))
                          .Timeout(kPointClearTimeoutMs)
                      .KillCreatureEngage(Z::NPC_VILEBRANCH_SPEAKER, /*count*/ 1, kSpeakerSearch)
                      .Build());

    // GAHZ'RANKA: an optional objective (the test summon, Df-36). Clear the
    // bank (D7), hold on it until he surfaces, let him land, engage, hold until
    // his slot is DONE. A wipe rewinds to the start (the clear is a no-op by then); he waits
    // at his bank home, so no new summon follows.
    //
    // The leading MoveTo is done on arrival (the anchor's 11 yd ring is inside
    // its 12 yd), and a persistent event whose first step is a MoveTo counts as
    // started from its first Drive (IsPersistentAnchoredEventActive). That keeps
    // the tank "arrived" while the clear walks it out to a pack beyond the ring.
    // Without it the clear's engage pulled the tank toward the Champions north of
    // the bank on one tick, the arrival read 11.01 yd on the next, and the
    // advance pulled it back: 0.05 yd a tick, tr-20261207-095951-1 (STAGE-BR-GZ4).
    out.push_back(EventBuilder(Z::MAP_ID, Z::EVENT_GAHZRANKA, "Gahz'ranka (summoned)")
                      .Anchored(Z::SLOT_GAHZRANKA)
                      .Persistent()
                      .Optional()
                      .MoveTo(Z::GAHZ_BANK.x, Z::GAHZ_BANK.y, Z::GAHZ_BANK.z, kSummonHoldRadius)
                      .ClearRadius(Z::GAHZ_BANK_CLEAR.center.x, Z::GAHZ_BANK_CLEAR.center.y,
                                   Z::GAHZ_BANK_CLEAR.center.z, Z::GAHZ_BANK_CLEAR.radius, Z::GAHZ_BANK_CLEAR.zBand)
                          .OnlyEntries(Entries(Z::GAHZ_BANK_TRASH))
                          .Timeout(kPointClearTimeoutMs)
                      .MoveToHoldUntilSpawn(Z::GAHZ_BANK.x, Z::GAHZ_BANK.y, Z::GAHZ_BANK.z, kSummonHoldRadius,
                                            Z::NPC_GAHZRANKA)
                          .Timeout(180000)
                      .Wait(kGahzLandMs)
                      .KillCreatureEngage(Z::NPC_GAHZRANKA, /*count*/ 1, kSummonEngageSearch)
                      .MoveToHoldUntilBossState(Z::GAHZ_BANK.x, Z::GAHZ_BANK.y, Z::GAHZ_BANK.z,
                                                kSummonHoldRadius, Z::SLOT_GAHZRANKA, DcBossStateBit(Z::STATE_DONE))
                          .RestartOnBossState(DcBossStateBit(Z::STATE_NOT_STARTED) | DcBossStateBit(Z::STATE_FAIL))
                          .Timeout(kSummonFightTimeoutMs)
                      .Build());

    // THE EDGE OF MADNESS: the same shape at the brazier (section 7 #17 A: the
    // fight is centered there; D8 Df-32 clears the Mad Servants and Blood
    // Priests first). The summon stands Gri'lek (normal: UpdateEntry rotates
    // the one body; heroic: the other three stand 3 s later): any of the four
    // counts as standing, and Gri'lek is the one engaged (D8: normal is Gri'lek
    // again after a wipe). The same leading MoveTo latch as Gahz'ranka's.
    out.push_back(EventBuilder(Z::MAP_ID, Z::EVENT_EDGE, "The Edge of Madness (summoned)")
                      .Anchored(Z::SLOT_EDGE)
                      .Persistent()
                      .Optional()
                      .MoveTo(Z::EDGE_BRAZIER.x, Z::EDGE_BRAZIER.y, Z::EDGE_BRAZIER.z, kSummonHoldRadius)
                      .ClearRadius(Z::EDGE_BRAZIER_CLEAR.center.x, Z::EDGE_BRAZIER_CLEAR.center.y,
                                   Z::EDGE_BRAZIER_CLEAR.center.z, Z::EDGE_BRAZIER_CLEAR.radius,
                                   Z::EDGE_BRAZIER_CLEAR.zBand)
                          .OnlyEntries(Entries(Z::EDGE_BRAZIER_TRASH))
                          .Timeout(kPointClearTimeoutMs)
                      .MoveToHoldUntilSpawn(Z::EDGE_BRAZIER.x, Z::EDGE_BRAZIER.y, Z::EDGE_BRAZIER.z,
                                            kSummonHoldRadius, Z::NPC_GRILEK)
                          .OrSpawnOf({ Z::NPC_HAZZARAH, Z::NPC_RENATAKI, Z::NPC_WUSHOOLAY })
                          .Timeout(180000)
                      .Wait(kEdgeStandMs)
                      .KillCreatureEngage(Z::NPC_GRILEK, /*count*/ 1, kSummonEngageSearch)
                      .MoveToHoldUntilBossState(Z::EDGE_BRAZIER.x, Z::EDGE_BRAZIER.y, Z::EDGE_BRAZIER.z,
                                                kSummonHoldRadius, Z::SLOT_EDGE, DcBossStateBit(Z::STATE_DONE))
                          .RestartOnBossState(DcBossStateBit(Z::STATE_NOT_STARTED) | DcBossStateBit(Z::STATE_FAIL))
                          .Timeout(kSummonFightTimeoutMs)
                      .Build());

    // THE ROOM PRE-CLEARS: Venoxis, Mar'li, Thekal, Jin'do, Hakkar (RoomAggroRegistry
    // rows, DcZulGurub::*_ROOM_*): the shared predicate is due only while the
    // next boss's room still holds trash. Never latched.
    out.push_back(EventBuilder(Z::MAP_ID, Z::EVENT_ROOM_AGGRO, "Clear the room (room-aggro pre-clear)")
                      .Conditional(&DcRoomAggroPreClearCondition)
                      .KillCreature(/*room trash*/ 0)
                      .Build());

    // JEKLIK'S BOWL: she is on her ledge (no RoomAggro row reaches the bowl from
    // there), so a point clear round her ground spot (D1) before the pull-back
    // tags her. Not repeatable: it latches when the bowl is clear (raid trash
    // does not come back within a run), and her pull ends it.
    out.push_back(EventBuilder(Z::MAP_ID, Z::EVENT_JEKLIK_BOWL, "Clear Jeklik's bowl")
                      .Conditional(&JeklikBowlDue)
                      .PanelBeforeBoss(Z::NPC_JEKLIK)
                      .ClearRadius(Z::JEKLIK_BOWL.center.x, Z::JEKLIK_BOWL.center.y, Z::JEKLIK_BOWL.center.z,
                                   Z::JEKLIK_BOWL.radius, Z::JEKLIK_BOWL.zBand)
                          .Timeout(kPointClearTimeoutMs)
                      .Build());
}

void RegisterZulGurubRoster(std::vector<BossRosterPatch>& t)
{
    using namespace DcRoster;

    // The summoned encounters, optional by design. The Edge's body changes entry
    // on normal (UpdateEntry), so both complete on the slot, never on an entry's
    // death. Ordered by their DBC bits (Edge 4, Gahz'ranka 6).
    DungeonBossInfo gahz = MakeObjective(OBJ(Z::OBJ_GAHZRANKA), /*encounterIndex*/ Z::SLOT_GAHZRANKA, Z::MAP_ID,
                                         "Gahz'ranka", Z::GAHZ_BANK.x, Z::GAHZ_BANK.y, Z::GAHZ_BANK.z,
                                         Z::SUMMON_ARRIVE_RADIUS, /*gateEntry*/ 0, /*hook*/ 0, Z::EVENT_GAHZRANKA,
                                         /*orderOverride*/ 6);
    gahz.doneBossStateIndex = static_cast<int32>(Z::SLOT_GAHZRANKA);
    gahz.optionalByDesign = true;

    DungeonBossInfo edge = MakeObjective(OBJ(Z::OBJ_EDGE), /*encounterIndex*/ Z::SLOT_EDGE, Z::MAP_ID,
                                         "The Edge of Madness", Z::EDGE_BRAZIER.x, Z::EDGE_BRAZIER.y,
                                         Z::EDGE_BRAZIER.z, Z::SUMMON_ARRIVE_RADIUS, /*gateEntry*/ 0, /*hook*/ 0,
                                         Z::EVENT_EDGE, /*orderOverride*/ 4);
    edge.doneBossStateIndex = static_cast<int32>(Z::SLOT_EDGE);
    edge.optionalByDesign = true;

    BossRosterPatch p;
    p.mapId = Z::MAP_ID;
    p.remove = { Z::NPC_JEKLIK, Z::NPC_MANDOKIR };
    // Jeklik: re-anchored on her ground spot, keeping her own kill-bit (must match
    // her BossPullbackRegistry row).
    p.add.push_back(MakeBoss(Z::NPC_JEKLIK, Z::MAP_ID, "High Priestess Jeklik", Z::JEKLIK_GROUND.x,
                             Z::JEKLIK_GROUND.y, Z::JEKLIK_GROUND.z, /*completionFrom*/ Z::NPC_JEKLIK));
    // Arlokk: on the gong, completed by slot 3. Order 7, between Thekal and
    // Jin'do (the DBC encounter order the statics sort by).
    p.add.push_back(MakeBoss(Z::NPC_ARLOKK, Z::MAP_ID, "High Priestess Arlokk", Z::GONG.x, Z::GONG.y, Z::GONG.z,
                             /*completionFrom*/ 0, /*orderOverride*/ 7, static_cast<int32>(Z::SLOT_ARLOKK)));
    // Mandokir: at the plaza's fight spot (his ledge is off the mesh), keeping
    // his kill-bit.
    p.add.push_back(MakeBoss(Z::NPC_MANDOKIR, Z::MAP_ID, "Bloodlord Mandokir", Z::MANDOKIR_FIGHT.x,
                             Z::MANDOKIR_FIGHT.y, Z::MANDOKIR_FIGHT.z, /*completionFrom*/ Z::NPC_MANDOKIR));
    p.add.push_back(gahz);
    p.add.push_back(edge);
    t.push_back(std::move(p));
}
