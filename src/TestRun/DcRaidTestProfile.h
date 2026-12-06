/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#ifndef _PLAYERBOT_DCRAIDTESTPROFILE_H
#define _PLAYERBOT_DCRAIDTESTPROFILE_H

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>

#include "Ai/Dungeon/DungeonClear/Data/Events/ZulGurubData.h"
#include "TestRun/DcTestComp.h"
#include "TestRun/DcTestGearTiers.h"

// The acceptance harness for a reworked raid (Zul'Gurub build HANDOFF section 3.12, section 7 #10-#12, Df-33):
// what a `.dc test` run on such a map does beyond an ordinary raid run. One profile per map; today one row, Zul'Gurub.
//
//  * the raid comp is 2 tanks / 4 healers / 14 DPS at 20 (RaidQuota), the default size 20;
//  * the bots are geared at item level 66 for normal (the tier the tuning assumes) and 76 for the raid heroic,
//    epic quality, unless the run asked for its own ilvl= / quality=;
//  * the test health scale (`.dbtest zg health`, KT-R's RaidTest) is armed before every boss pull, the retry after
//    a wipe included, from `testhealth=N` or the per-boss conf table (section 7 #11 A); enrage clocks are never
//    scaled (the boss frame's rule, not DC's);
//  * the summoned encounters (Gahz'ranka, the Edge of Madness) are summoned through the instance's one summon path
//    when they are the run's next anchor (Df-36: the same as the item summon, logged as a test);
//  * the run ends at the wipe cap (the second wipe: "at most one wipe", section 7 #10 A) or 3 s after the kill;
//  * a run whose budget would cross the daily 04:00 UTC reset (Saturday's is the weekly one, user 2026-12-04) is
//    refused (Df-33).
//
// Engine-free on purpose (like DcTestGearTiers / DcTestPlan): every rule is a pure function pinned in
// t/TestRaidTestProfile.cpp; DcTestRunJob reads the instance and applies them.
namespace DcRaidTestProfile
{
    struct Profile
    {
        std::uint32_t mapId = 0;
        std::uint32_t defaultSize = 0;      // a run with no size= fields this many
        std::uint32_t gearIlvlNormal = 0;   // section 7 #12 A
        std::uint32_t gearIlvlHeroic = 0;
        std::uint32_t gearQuality = 0;      // 4 = epic
        std::uint32_t resetHourUtc = 0;     // Df-33: the daily reset hour (UTC); Saturday's is the weekly one
        std::uint32_t wipeCap = 0;          // the run fails at this many wipes (0 = no cap)
        std::uint32_t killTailMs = 0;       // a success is held this long after the kill
        std::uint32_t testHealthDataId = 0; // instance data id of the test health knob (0 = none)
        std::uint32_t summonDataId = 0;     // instance data id of the summon path (0 = none)
        std::uint32_t summonByGm = 0;       // or-ed into a summon request (logged as a test)
        float summonNearYd = 0.f;           // the tank must be this close to the anchor before the summon
        char const* healthConfKey = "";     // the worldserver conf key of the per-boss test health table
        DcZulGurub::Encounter const* encounters = nullptr;
        std::size_t encounterCount = 0;
    };

    // The profile of a map, nullptr for every map without one.
    Profile const* Find(std::uint32_t mapId);

    // The encounter whose roster anchor or live body is `entry`, nullptr when none.
    DcZulGurub::Encounter const* EncounterOf(Profile const& p, std::uint32_t entry);
    // The encounter of a boss key ("jeklik", ... "edge"), nullptr when none.
    DcZulGurub::Encounter const* EncounterByKey(Profile const& p, std::string_view key);

    // Role quotas of a profile raid: 2 tanks from 10 players (3 from 30), a healer per 5 (rounded), the rest DPS.
    // 20 -> 2 / 4 / 14, 10 -> 2 / 2 / 6, 25 -> 2 / 5 / 18, 40 -> 3 / 8 / 29, 5 -> 1 / 1 / 3.
    DcTestComp::Quota RaidQuota(std::size_t size);

    // The gear a run gets: what it asked for, with each field it left at the server default (0) filled from the
    // profile (ilvl by difficulty, the profile's quality). `ilvl=none` (kNoLimit) is kept.
    DcTestGearTiers::Spec DefaultGear(Profile const& p, bool heroic, DcTestGearTiers::Spec requested);

    // ---- Df-33: runs never span the daily or the weekly reset ---------------------------------------------------
    // Unix second of the next daily reset strictly after nowS (raw epoch arithmetic = UTC, as the core).
    std::uint64_t NextDailyResetS(std::uint64_t nowS, std::uint32_t hourUtc);
    // Is that reset Saturday's (the weekly one)? 1970-01-01 was a Thursday, so Saturdays are day 2 mod 7.
    bool IsWeeklyReset(std::uint64_t resetS);
    // "" when a run started at nowS with budgetS seconds ends before the next reset; otherwise the refusal.
    std::string ResetRefusal(std::uint64_t nowS, std::uint64_t budgetS, std::uint32_t hourUtc);

    // ---- The test health scale (section 7 #11 A) ---------------------------------------------------------------
    // "jeklik=45 venoxis=50" (spaces, commas or semicolons between pairs; '=' or ':' inside one). A pct outside
    // 1-100 or an unknown key is an error (*err names it; the bad pair is skipped).
    std::map<std::string, std::uint32_t> ParseHealthTable(Profile const& p, std::string_view text, std::string* err);
    // The scale for one boss: the run's override when set (1-99), else the table's, else 0 (full health).
    // 100 anywhere means full health (0).
    std::uint32_t HealthFor(std::map<std::string, std::uint32_t> const& table, std::string_view key,
                            std::uint32_t runOverride);
    // What to write to the knob now: 0 = nothing; a pct 1-99 = arm it; 100 = clear a stale knob. Only while the
    // boss is idle (not IN_PROGRESS, not DONE) and no raid fight runs in the instance (the knob refuses then).
    std::uint32_t ArmValue(std::uint32_t want, std::uint32_t slotState, bool anyFightLive, std::uint32_t armedNow);

    // ---- The summoned encounters (Df-36) -----------------------------------------------------------------------
    // Summon when the encounter is idle (NOT_STARTED or FAIL), no body of it lives, the tank is near and the
    // staging ground's pre-clear is done (DcZulGurub::SummonPreClear: the tank on the clear's center with no trash
    // left in it), so the body never lands in a half-cleared room (DC-12).
    bool SummonDue(std::uint32_t slotState, bool bodyAlive, bool tankNear, bool groundClear);

    // ---- The wipe cap --------------------------------------------------------------------------------------------
    // An attempt ended without a kill: IN_PROGRESS went back to NOT_STARTED or FAIL.
    bool AttemptEnded(std::uint32_t before, std::uint32_t after);
    bool WipeCapHit(std::uint32_t wipes, std::uint32_t cap);
}

#endif  // _PLAYERBOT_DCRAIDTESTPROFILE_H
