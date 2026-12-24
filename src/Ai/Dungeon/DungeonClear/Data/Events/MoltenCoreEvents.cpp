/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonEventTables.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonRosterBuilders.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/MoltenCoreData.h"
#include "Ai/Dungeon/DungeonClear/Overrides/ObjectiveHookRegistry.h"

#include "Creature.h"
#include "InstanceScript.h"
#include "Player.h"
#include "SharedDefines.h"
#include "Ai/Dungeon/DungeonClear/DcValueKeys.h"
#include "Ai/Dungeon/DungeonClear/Util/DcTargeting.h"
#include "AiObjectContext.h"

#include <optional>
#include <utility>
#include <vector>

// --- Molten Core (map 409), the rework -----------------------------------------
//
// Ten encounters (mod-dungeon-bosses src/MoltenCore; the contract is mirrored in
// MoltenCoreData.h). DC owns everything BETWEEN fights and stands down inside an
// encounter (DcBossStandDown); the boss scripts, BossMechanics and the playerbots
// raid strategies run the fights, and no step here moves anybody during one.
//
//   * The eight spawned bosses auto-derive from BossSpawnIndex in slot order, which
//     is the kill order. Seven need only a room pre-clear.
//   * BARON GEDDON spawns on the shelf and walks to Shazzrah's room after Shazzrah
//     dies. His anchor is where he settles, and an event holds the raid until then.
//   * MAJORDOMO EXECUTUS is summoned once slots 0 to 7 are DONE. He is never killed
//     and cannot be attacked: a guard is pulled, the fight ends on slot 8, and after
//     a scene of about 37 s he stands by Ragnaros's pool with a gossip. The raid
//     walks there (about 1,700 yd, past the patrol of pull 33).
//   * RAGNAROS is summoned by that gossip and zone-pulls the raid when his intro
//     ends. After a wipe he stays up, so an ordinary pull starts the next attempt.
//
// The two finale bosses have no DungeonEncounter kill credit DC could derive, so
// they complete on their boss-state slots (doneBossStateIndex).

namespace
{
    namespace M = DcMoltenCore;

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
        EncounterState const state = inst->GetBossState(slot);
        return state != DONE && state != IN_PROGRESS;
    }

    // Due from Shazzrah's death until Geddon has settled in the room.
    bool GeddonWalkDue(Player* bot, AiObjectContext* context)
    {
        if (!IsNext(context, M::NPC_GEDDON))
            return false;
        InstanceScript* inst = DcTargeting::GetInstanceScript(bot);
        if (!inst || !M::GeddonWalkHolds(inst->GetBossState(M::SLOT_SHAZZRAH) == DONE, SlotIdle(inst, M::SLOT_GEDDON),
                                         inst->GetData(M::DATA_GEDDON_WALKED)))
            return false;
        return bot->GetDistance2d(M::GATHER_SHAZZRAH.x, M::GATHER_SHAZZRAH.y) <= M::GEDDON_HOLD_ACTIVATE;
    }

    // Due while Majordomo is next and idle, a guard lives and the tank is on his floor.
    bool MajordomoPullDue(Player* bot, AiObjectContext* context)
    {
        if (!IsNext(context, M::NPC_MAJORDOMO))
            return false;
        InstanceScript* inst = DcTargeting::GetInstanceScript(bot);
        if (!inst || !SlotIdle(inst, M::SLOT_MAJORDOMO))
            return false;
        if (bot->GetExactDist(M::MAJORDOMO.x, M::MAJORDOMO.y, M::MAJORDOMO.z) > M::MAJORDOMO_PULL_ACTIVATE)
            return false;
        return bot->FindNearestCreature(M::NPC_FLAMEWAKER_ELITE, M::MAJORDOMO_GUARD_SEARCH) != nullptr;
    }
}

void RegisterMoltenCoreEvents(std::vector<DungeonEvent>& out)
{
    // SUMMON RAGNAROS: rest and rebuff on the pool's edge, then the gossip on
    // Majordomo, then wait for the body. He zone-pulls the raid when his intro ends.
    // A run that comes back with Ragnaros already up finds no Majordomo to talk to:
    // the gossip is skipped and the wait is over at once.
    out.push_back(EventBuilder(M::MAP_ID, M::EVENT_SUMMON_RAGNAROS, "Summon Ragnaros")
                      .Anchored(10)
                      .Custom(DC_HOOK_RAID_MUSTER)
                          .Timeout(M::MUSTER_TIMEOUT_MS)
                      .Gossip(M::NPC_MAJORDOMO, M::RAGNAROS_GOSSIP_OPTION, M::RAGNAROS_GOSSIP_SEARCH)
                          .SkipIfTargetMissing()
                      .WaitForSpawn(M::NPC_RAGNAROS, /*wantAlive*/ true, M::RAGNAROS_SPAWN_TIMEOUT_MS)
                      .Build());

    // WAIT FOR GEDDON: hold on Shazzrah's gather spot until the instance says he has
    // settled. Folded into his row; registered before the room pre-clear so the hold
    // comes first. Repeatable: the condition alone ends it.
    out.push_back(EventBuilder(M::MAP_ID, M::EVENT_GEDDON_WALK, "Wait for Baron Geddon to walk in")
                      .Conditional(&GeddonWalkDue)
                      .Repeatable()
                      .PanelBeforeBoss(M::NPC_GEDDON)
                      .MoveToHoldUntilInstanceData(M::GATHER_SHAZZRAH.x, M::GATHER_SHAZZRAH.y, M::GATHER_SHAZZRAH.z,
                                                   M::GEDDON_HOLD_RADIUS, M::DATA_GEDDON_WALKED, /*minValue*/ 1)
                          .Timeout(M::GEDDON_WALK_TIMEOUT_MS)
                      .Build());

    // THE ROOM PRE-CLEARS (RoomAggroRegistry's 409 rows): due only while the next
    // boss's room still holds trash. Never latched.
    out.push_back(EventBuilder(M::MAP_ID, M::EVENT_ROOM_AGGRO, "Clear the room (room-aggro pre-clear)")
                      .Conditional(&DcRoomAggroPreClearCondition)
                      .KillCreature(/*room trash*/ 0)
                      .Build());

    // MUSTER FOR MAJORDOMO: his guards stand between the ramp and him, so walking up
    // to him pulls them. The raid tops off and rebuffs on the gather spot first.
    out.push_back(EventBuilder(M::MAP_ID, M::EVENT_MAJORDOMO_MUSTER, "Muster for Majordomo")
                      .Anchored(8)
                      .Custom(DC_HOOK_RAID_MUSTER)
                          .Timeout(M::MUSTER_TIMEOUT_MS)
                      .Build());

    // PULL A GUARD: one Elite links the household. Repeatable: a wipe stands all
    // eight up again.
    out.push_back(EventBuilder(M::MAP_ID, M::EVENT_MAJORDOMO_PULL, "Pull Majordomo's guards")
                      .Conditional(&MajordomoPullDue)
                      .Repeatable()
                      .PanelBeforeBoss(M::NPC_MAJORDOMO)
                      .KillCreatureEngage(M::NPC_FLAMEWAKER_ELITE, /*count*/ 1, M::MAJORDOMO_GUARD_SEARCH)
                      .Build());
}

void RegisterMoltenCoreRoster(std::vector<BossRosterPatch>& t)
{
    using namespace DcRoster;

    BossRosterPatch p;
    p.mapId = M::MAP_ID;
    p.remove = { M::NPC_GEDDON };
    // Geddon: anchored where he settles, keeping his own kill-bit and place.
    p.add.push_back(MakeBoss(M::NPC_GEDDON, M::MAP_ID, "Baron Geddon", M::GEDDON_SETTLED.x, M::GEDDON_SETTLED.y,
                             M::GEDDON_SETTLED.z, /*completionFrom*/ M::NPC_GEDDON,
                             /*orderOverride*/ static_cast<int32>(M::SLOT_GEDDON)));
    p.add.push_back(MakeObjective(OBJ(M::OBJ_MAJORDOMO_MUSTER), /*encounterIndex*/ 8, M::MAP_ID,
                                  "Muster for Majordomo", M::GATHER_MAJORDOMO.x, M::GATHER_MAJORDOMO.y,
                                  M::GATHER_MAJORDOMO.z, M::MUSTER_ARRIVE_RADIUS, /*gateEntry*/ 0, /*hook*/ 0,
                                  M::EVENT_MAJORDOMO_MUSTER, /*orderOverride*/ 8));
    p.add.push_back(MakeBoss(M::NPC_MAJORDOMO, M::MAP_ID, "Majordomo Executus", M::MAJORDOMO.x, M::MAJORDOMO.y,
                             M::MAJORDOMO.z, /*completionFrom*/ 0, /*orderOverride*/ 9,
                             static_cast<int32>(M::SLOT_MAJORDOMO)));
    p.add.push_back(MakeObjective(OBJ(M::OBJ_SUMMON_RAGNAROS), /*encounterIndex*/ 10, M::MAP_ID, "Summon Ragnaros",
                                  M::MAJORDOMO_POOL.x, M::MAJORDOMO_POOL.y, M::MAJORDOMO_POOL.z,
                                  M::MUSTER_ARRIVE_RADIUS, /*gateEntry*/ M::NPC_RAGNAROS, /*hook*/ 0,
                                  M::EVENT_SUMMON_RAGNAROS, /*orderOverride*/ 10));
    p.add.push_back(MakeBoss(M::NPC_RAGNAROS, M::MAP_ID, "Ragnaros", M::MAJORDOMO_POOL.x, M::MAJORDOMO_POOL.y,
                             M::MAJORDOMO_POOL.z, /*completionFrom*/ 0, /*orderOverride*/ 11,
                             static_cast<int32>(M::SLOT_RAGNAROS)));
    t.push_back(std::move(p));
}
