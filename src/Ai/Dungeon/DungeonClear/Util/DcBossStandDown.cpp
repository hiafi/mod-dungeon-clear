/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "Ai/Dungeon/DungeonClear/Util/DcBossStandDown.h"

#include <vector>

#include "CombatManager.h"
#include "Creature.h"
#include "Group.h"
#include "InstanceScript.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Pet.h"
#include "Player.h"
#include "Playerbots.h"
#include "Timer.h"

#include "Ai/Dungeon/DungeonClear/Data/DungeonBossInfo.h"
#include "Ai/Dungeon/DungeonClear/DcValueKeys.h"
#include "Ai/Dungeon/DungeonClear/Util/DcLeaderSignal.h"
#include "Ai/Dungeon/DungeonClear/Util/DcRun.h"
#include "Ai/Dungeon/DungeonClear/Util/DcTargeting.h"

namespace
{
    // (b) the no-script fallback: is any member held in PvE combat by a unit
    // whose entry is a roster BOSS? Walked off the leader's roster value so the
    // answer matches what the run is actually clearing. (A unit merely SHARING
    // a boss's encounter credit is not matched here — every scripted classic
    // raid answers through IsEncounterInProgress first, so this fallback only
    // carries instances with no usable script.)
    bool RosterBossHoldsAnyMember(Player* leader, PlayerbotAI* leaderAI)
    {
        std::vector<DungeonBossInfo> const& bosses =
            leaderAI->GetAiObjectContext()
                ->GetValue<std::vector<DungeonBossInfo>>(DcKey::DungeonBosses)
                ->Get();
        if (bosses.empty())
            return false;

        auto const isRosterBoss = [&bosses](uint32 entry)
        {
            for (DungeonBossInfo const& info : bosses)
                if (info.kind == DungeonAnchorKind::Boss && info.entry == entry)
                    return true;
            return false;
        };

        auto const heldByBoss = [&](Player* member)
        {
            if (!member || member->GetMap() != leader->GetMap())
                return false;
            for (auto const& kv : member->GetCombatManager().GetPvECombatRefs())
            {
                Unit* other = kv.second->GetOther(member);
                if (other && other->GetTypeId() == TYPEID_UNIT &&
                    isRosterBoss(other->GetEntry()))
                    return true;
            }
            return false;
        };

        Group* group = leader->GetGroup();
        if (!group)
            return heldByBoss(leader);
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (heldByBoss(ref->GetSource()))
                return true;
        return false;
    }

    // The raw per-tick observation both stand-down signals fold into.
    bool EncounterSignal(Player* leader, PlayerbotAI* leaderAI)
    {
        InstanceScript* const script = DcTargeting::GetInstanceScript(leader);
        if (script && script->IsEncounterInProgress())
            return true;
        return RosterBossHoldsAnyMember(leader, leaderAI);
    }

    // (c) a five-man TABLE boss: alive and in combat. Neither signal above can see
    // one — The Oculus never calls SetBossState (IsEncounterInProgress is always
    // false) and Eregos is not a roster boss row — so the instance's own guid slot
    // resolves him.
    bool TableBossEngaged(Player* at, DcBossStandDown::TableRow const& row)
    {
        InstanceScript* const script = DcTargeting::GetInstanceScript(at);
        if (!script)
            return false;
        ObjectGuid const guid = script->GetGuidData(row.guidSlot);
        if (guid.IsEmpty())
            return false;
        Creature* const boss = ObjectAccessor::GetCreature(*at, guid);
        return boss && boss->IsAlive() && boss->GetEntry() == row.bossEntry && boss->IsInCombat();
    }

    // FiveManBossFightLive's boss test: the core's dungeon-boss flag, or a roster
    // BOSS row of the run (`roster`: the owner's value, read once per call; null
    // when there is no owner).
    bool IsFiveManBoss(Creature const* creature, std::vector<DungeonBossInfo> const* roster)
    {
        if (creature->IsDungeonBoss())
            return true;
        if (!roster)
            return false;
        for (DungeonBossInfo const& info : *roster)
            if (info.kind == DungeonAnchorKind::Boss && info.entry == creature->GetEntry())
                return true;
        return false;
    }
}

namespace DcBossStandDown
{
    bool IsActive(Player* bot)
    {
        if (!bot)
            return false;
        Map* const map = bot->GetMap();
        if (!map)
            return false;
        TableRow const* const tableRow = FindTableRow(map->GetId());
        if (!map->IsRaid() && !tableRow)
            return false;

        // The verdict is the RUN's, so it lives on the run's leader. No leader
        // (DC off / not in a DC party) -> nothing of DC's needs gating.
        Player* const leader = DcLeaderSignal::FindRunOwner(bot);
        if (!leader)
            return false;
        PlayerbotAI* const leaderAI = GET_PLAYERBOT_AI(leader);
        if (!leaderAI)
            // Human-led edge: no leader-owned state to hysteresis through. Gate
            // on the instant script signal alone — still correct for every
            // scripted raid, just without the exit grace.
            {
                if (tableRow)
                    return TableBossEngaged(bot, *tableRow);
                InstanceScript* const script = DcTargeting::GetInstanceScript(bot);
                return script && script->IsEncounterInProgress();
            }

        DcRunState& run = DcRun::Of(leaderAI);
        uint32 const now = getMSTime();

        // Per-tick memo: the first member through this window evaluates for
        // everyone (same dedupe contract as DcTickMemo — never across ticks).
        if (run.standDownEvalMs && now - run.standDownEvalMs < kEvalWindowMs)
            return run.standDownActive;
        run.standDownEvalMs = now;

        bool const signal = tableRow ? TableBossEngaged(leader, *tableRow) : EncounterSignal(leader, leaderAI);
        Verdict const v = Update(run.standDownActive, run.standDownSignalMs, signal, now);
        run.standDownActive   = v.active;
        run.standDownSignalMs = v.lastSignalMs;
        return v.active;
    }

    namespace
    {
        // The roster the five-man reads judge bosses by: the run owner's rows, or
        // none (the core flag alone) when there is no owner.
        std::vector<DungeonBossInfo> OwnerRoster(Player* bot, bool& hasOwner)
        {
            Player* const owner = DcLeaderSignal::FindRunOwner(bot);
            PlayerbotAI* const ownerAI = owner ? GET_PLAYERBOT_AI(owner) : nullptr;
            hasOwner = ownerAI != nullptr;
            // Read once per call (Get returns the value by copy).
            return ownerAI
                ? ownerAI->GetAiObjectContext()->GetValue<std::vector<DungeonBossInfo>>(DcKey::DungeonBosses)->Get()
                : std::vector<DungeonBossInfo>{};
        }

        Creature* FindBossFightingParty(Player* bot, Group* group, std::vector<DungeonBossInfo> const* roster,
                                        bool askerCounts)
        {
            Map* const map = bot->GetMap();

            // Another party member (or a member's pet) in the creature's combat: the
            // asker being its victim is then no "boss holds only this bot" case.
            // Maraudon CLEAR6 (tr-20261220-022024-2): Vyletongue (never moves) held the
            // tank from 49-77 yd out of sight while the party fought him, and the
            // breaker wiped the tank's combat and threat mid-boss.
            auto const holdsOtherMember = [&](Creature* creature)
            {
                if (!group)
                    return false;
                for (auto const& kv : creature->GetCombatManager().GetPvECombatRefs())
                {
                    Unit* const other = kv.second->GetOther(creature);
                    Player* const player = other ? other->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
                    if (player && player != bot && group->IsMember(player->GetGUID()))
                        return true;
                }
                return false;
            };

            // The holder's victim, as the player it belongs to (a pet's owner): a
            // member of the party; the asker's own body only when `askerCounts`, or
            // when the creature also holds another member (holdsOtherMember).
            auto const victimHolds = [&](Creature* creature)
            {
                Unit* const victim = creature->GetVictim();
                Player* const player = victim ? victim->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
                if (!player)
                    return false;
                bool const inParty = player == bot || (group && group->IsMember(player->GetGUID()));
                bool const isAsker = victim == bot;
                bool const counts = askerCounts || (isAsker && holdsOtherMember(creature));
                return VictimHoldsPartyInFight(inParty, isAsker, counts);
            };

            auto const holder = [&](Unit* member) -> Creature*
            {
                if (!member || !member->IsInWorld() || member->GetMap() != map)
                    return nullptr;
                for (auto const& kv : member->GetCombatManager().GetPvECombatRefs())
                {
                    Unit* const other = kv.second->GetOther(member);
                    Creature* const creature = other ? other->ToCreature() : nullptr;
                    // The cheap reads first; the boss test (a roster scan) last.
                    if (!creature || !creature->IsAlive() || !creature->IsInCombat() ||
                        creature->GetCombatManager().IsInEvadeMode() || !victimHolds(creature))
                        continue;
                    if (HoldsFiveManBossFight(IsFiveManBoss(creature, roster), true, true, false, true))
                        return creature;
                }
                return nullptr;
            };

            // A member's pet can hold the boss on its own (the Raptor tanked Hamhock
            // for 70s after the healer died), so its references are walked too.
            auto const memberOrPet = [&](Player* member) -> Creature*
            {
                if (Creature* const c = holder(member))
                    return c;
                return member ? holder(member->GetPet()) : nullptr;
            };

            if (!group)
                return memberOrPet(bot);
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                if (Creature* const c = memberOrPet(ref->GetSource()))
                    return c;
            return nullptr;
        }
    }

    bool FiveManBossFightLive(Player* bot, bool askerCounts)
    {
        if (!bot)
            return false;
        Map* const map = bot->GetMap();
        if (!map || !map->IsDungeon() || map->IsRaid())
            return false;

        Group* const group = bot->GetGroup();
        if (!group)
            return false;  // no party: nobody else for a boss to be fighting
        bool hasOwner = false;
        std::vector<DungeonBossInfo> const rosterRows = OwnerRoster(bot, hasOwner);
        std::vector<DungeonBossInfo> const* const roster = hasOwner ? &rosterRows : nullptr;

        // A boss-less encounter the run is standing in (the SM Last Stand): its
        // objective's slot reads IN_PROGRESS, whoever holds whom.
        if (InstanceScript const* const script = DcTargeting::GetInstanceScript(bot))
            for (DungeonBossInfo const& info : rosterRows)
            {
                if (info.doneBossStateIndex < 0)
                    continue;
                uint32 const state = uint32(script->GetBossState(uint32(info.doneBossStateIndex)));
                if (ObjectiveEncounterLive(info.kind == DungeonAnchorKind::Objective, info.doneBossStateIndex, state))
                    return true;
            }

        return FindBossFightingParty(bot, group, roster, askerCounts) != nullptr;
    }

    Creature* BossFightingParty(Player* bot, bool askerCounts)
    {
        if (!bot)
            return nullptr;
        Map* const map = bot->GetMap();
        if (!map || !map->IsDungeon() || map->IsRaid())
            return nullptr;
        Group* const group = bot->GetGroup();
        if (!group)
            return nullptr;
        bool hasOwner = false;
        std::vector<DungeonBossInfo> const rosterRows = OwnerRoster(bot, hasOwner);
        return FindBossFightingParty(bot, group, hasOwner ? &rosterRows : nullptr, askerCounts);
    }
}
