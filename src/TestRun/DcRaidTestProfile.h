/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#ifndef _PLAYERBOT_DCRAIDTESTPROFILE_H
#define _PLAYERBOT_DCRAIDTESTPROFILE_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "TestRun/DcTestComp.h"
#include "TestRun/DcTestGearTiers.h"

// The acceptance harness for a reworked raid (Zul'Gurub build HANDOFF section 3.12, section 7 #10-#12, Df-33):
// what a `.dc test` run on such a map does beyond an ordinary raid run. One profile per map: Zul'Gurub and
// Molten Core (Molten Core build HANDOFF section 3.14).
//
//  * the raid comp is 2 tanks / 4 healers / 14 DPS at 20 (RaidQuota), the default size 20;
//  * the bots are geared at item level 66 for normal (the tier the tuning assumes) and 76 for the raid heroic,
//    epic quality, unless the run asked for its own ilvl= / quality=;
//  * the test health scale (`.dbtest zg health`, KT-R's RaidTest) is armed before every boss pull, the retry after
//    a wipe included, from `testhealth=N` or the per-boss conf table (section 7 #11 A); enrage clocks are never
//    scaled (the boss frame's rule, not DC's);
//  * the summoned encounters (Gahz'ranka, the Edge of Madness) are summoned through the instance's one summon path
//    when they are the run's next anchor (Df-36: the same as the item summon, logged as a test);
//  * a wipe on a boss defers it (user 2026-12-06): the run goes on to the next boss, comes back for the deferred
//    ones once every other boss is killed or tried, gives a boss up after attemptsPerBoss wipes and holds the
//    final boss (Hakkar, Ragnaros) until nothing else is left to try; a profile that does not defer keeps the wipe
//    cap. A boss that only exists once others are dead (Majordomo, Ragnaros, Geddon's walk) waits for them;
//  * a defer or a give-up moves the raid off that boss (combat broken, targets dropped, the dead revived, everyone
//    at the entrance, or at the drop point of a Molten Core scenario), and a full raid wipe is recovered the same
//    way while something is left to try;
//  * `skip=<keys>` takes bosses out of the run (neither killed nor failed), and what needs them with them; a
//    scenario row takes out everything but its focus the same way;
//  * `brands=douse|keep|all`: what a heroic Molten Core run does with the runes its kills leave burning. The douse is
//    instance data, never a click: no bot walks to a rune;
//  * the run ends 3 s after the final boss's kill, when the final boss is out of attempts or nothing is left to
//    try; it succeeds only when every encounter not skipped died;
//  * a run whose budget would cross the daily 04:00 UTC reset (Saturday's is the weekly one, user 2026-12-04) is
//    refused (Df-33).
//
// Engine-free on purpose (like DcTestGearTiers / DcTestPlan): every rule is a pure function pinned in
// t/TestRaidTestProfile.cpp; DcTestRunJob reads the instance and applies them.
namespace DcRaidTestProfile
{
    // EncounterState values (InstanceScript.h).
    constexpr std::uint32_t STATE_NOT_STARTED = 0;
    constexpr std::uint32_t STATE_IN_PROGRESS = 1;
    constexpr std::uint32_t STATE_FAIL        = 2;
    constexpr std::uint32_t STATE_DONE        = 3;
    constexpr std::uint32_t STATE_SPECIAL     = 4;

    // One encounter of a profile: the boss key (`.dbtest` keys and the TestHealth conf), its boss-state slot, the
    // anchor entry DC's roster uses and the entries a live body may carry.
    struct Encounter
    {
        std::string_view key;
        std::uint32_t slot;
        std::uint32_t entry;           // the roster's anchor entry (an objective entry for a summoned encounter)
        std::uint32_t summon;          // the test summon's kind (Profile::summonDataId), 0 = not summoned by it
        std::array<std::uint32_t, 4> bodies;  // live creature entries (0 = unused)
        // The encounters (bit = their slot) that must be won before this one exists: Majordomo and Ragnaros. Until
        // then it is Held and no other boss waits for its turn; once one of them is given up it is Blocked.
        std::uint32_t needs = 0;
        // The roster objective that starts it, skipped and released together with it (0 = none).
        std::uint32_t lead = 0;
    };

    // What a heroic run does with the runes left burning by its kills (Profile::runes).
    enum class Brands : std::uint8_t
    {
        Douse,  // every rune, as soon as its boss is dead (the default)
        Keep,   // the profile's keep mask stays, the rest are doused; never the hard mode
        All,    // none: all of them at the final boss start his hard mode, so only a run that asks for it
    };

    struct Runes
    {
        std::uint32_t heldDataId = 0;       // instance data: the mask of burning runes (0 = the map has none)
        std::uint32_t douseDataId = 0;      // instance data: Set(boss slot) douses that boss's rune
        std::uint32_t verdictDataId = 0;    // instance data: the last douse's verdict, 0 = doused
        std::uint32_t firstSlot = 0;        // the boss slot of mask bit 0
        std::uint32_t count = 0;
        std::uint32_t keepMask = 0;         // Brands::Keep
    };

    struct Profile
    {
        std::uint32_t mapId = 0;
        std::uint32_t defaultSize = 0;      // a run with no size= fields this many
        std::uint32_t gearIlvlNormal = 0;   // section 7 #12 A
        std::uint32_t gearIlvlHeroic = 0;
        std::uint32_t gearQuality = 0;      // 4 = epic
        std::uint32_t resetHourUtc = 0;     // Df-33: the daily reset hour (UTC); Saturday's is the weekly one
        std::uint32_t wipeCap = 0;          // the run fails at this many wipes (0 = no cap)
        bool deferOnWipe = false;           // a wipe defers the boss instead of counting toward a cap
        std::uint32_t attemptsPerBoss = 0;  // deferral: the attempts each boss gets (first pull included)
        std::uint32_t finalBossEntry = 0;   // deferral: the encounter held until nothing else is left (0 = none)
        std::uint32_t killTailMs = 0;       // a success is held this long after the kill
        std::uint32_t testHealthDataId = 0; // instance data id of the test health knob (0 = none)
        std::uint32_t summonDataId = 0;     // instance data id of the summon path (0 = none)
        std::uint32_t summonByGm = 0;       // or-ed into a summon request (logged as a test)
        float summonNearYd = 0.f;           // the tank must be this close to the anchor before the summon
        char const* healthConfKey = "";     // the worldserver conf key of the per-boss test health table
        Runes runes;
        std::uint32_t slotWriteDataId = 0;  // instance data: Set((slot << 8) | state), a scenario's setup (0 = none)
        bool regroupAtDrop = false;         // a wiped scenario regroups where its row dropped it, not at the entrance
        Encounter const* encounters = nullptr;
        std::size_t encounterCount = 0;
    };

    // The profile of a map, nullptr for every map without one.
    Profile const* Find(std::uint32_t mapId);

    // The encounter whose roster anchor, lead objective or live body is `entry`, nullptr when none.
    Encounter const* EncounterOf(Profile const& p, std::uint32_t entry);
    // The encounter of a boss key ("jeklik", ... "edge"), nullptr when none.
    Encounter const* EncounterByKey(Profile const& p, std::string_view key);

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

    // ---- Wipe deferral (user 2026-12-06: "skip that boss until we have tried them all except Hakkar") --------
    // One entry per profile encounter, in the profile's order.
    struct BossProgress
    {
        bool killed = false;
        std::uint32_t wipes = 0;    // attempts that ended without a kill
        bool skipped = false;       // `.dc test start ... skip=<keys>`: out of the run, neither killed nor failed
    };

    enum class Disposition : std::uint8_t
    {
        Open,       // a target: its first attempt, or its retry once every other boss had its turn
        Deferred,   // wiped; skipped until every other unkilled boss has had as many attempts
        Held,       // skipped for now: the final boss while any other boss still has an attempt left, or an
                    // encounter whose needs are not won yet
        GivenUp,    // out of attempts: skipped for the rest of the run
        Killed,
        Skipped,    // the run's skip= option: skipped for the whole run, not a failure
        Blocked,    // a boss it needs was given up: it can never start, skipped for the rest of the run
    };

    bool IsFinal(Profile const& p, std::size_t i);
    // Whether the encounters that i needs are won (or out of the run: a scenario's setup has them), still to be won,
    // or lost for good. Met for an encounter without needs.
    enum class Needs : std::uint8_t { Met, Waiting, Lost };
    Needs NeedsOf(Profile const& p, std::vector<BossProgress> const& prog, std::size_t i);
    // What encounter i is now. A non-final boss with w wipes is Deferred while another unkilled non-final boss
    // with attempts left has fewer than w (so with 2 attempts: the retries come back once every boss is tried).
    Disposition DispositionOf(Profile const& p, std::vector<BossProgress> const& prog, std::size_t i);
    // Should the run keep encounter i in DC's skip set?
    bool SkipNow(Disposition d);
    // Nothing left to try: the final boss is out of attempts, or every encounter is killed, given up, blocked or
    // skipped.
    bool DeferRunOver(Profile const& p, std::vector<BossProgress> const& prog);
    // Every encounter not skipped by the run's skip= option died (the run's success predicate).
    bool AllKilled(std::vector<BossProgress> const& prog);
    // End the run now, failed: nothing is left to try and the final boss (or, with none or skipped, every other
    // encounter) is not down. A final boss kill ends through the kill tail instead (DC's all-cleared), failed after
    // it unless AllKilled.
    bool DeferEndNow(Profile const& p, std::vector<BossProgress> const& prog);
    // "not killed: mandokir (2 wipes), hakkar (not tried)"; "" when every encounter died (skipped ones left out).
    std::string NotKilledReason(Profile const& p, std::vector<BossProgress> const& prog);
    // "jeklik killed (1 attempt), mandokir not killed (2 attempts), edge skipped, ...": every encounter, the
    // profile's order.
    std::string Summary(Profile const& p, std::vector<BossProgress> const& prog);
    char const* DispositionName(Disposition d);

    // ---- Moving the raid off a deferred boss (ZG run 2: Venoxis re-pulled 5 s after his defer) ----------------
    // A change into Deferred or GivenUp is a boss the run walks away from: the raid breaks combat, drops its
    // targets, is revived if dead and is moved to the entrance before it can re-engage him.
    bool MovesRaidAway(Disposition was, Disposition now);
    // R-BR m1: the move never teleports the raid out of a live fight with another boss (a deferred boss that aggroed
    // a passer-by on the way to the next one). It waits until no encounter slot reads IN_PROGRESS.
    struct PendingMove
    {
        std::string key;            // the boss the raid walks away from ("" = none pending)
        std::string why;            // "its defer" / "its give-up"
        bool waitLogged = false;    // "held: a fight is live", once per pending move
    };
    enum class MoveOffAction : std::uint8_t
    {
        None,       // nothing pending
        WaitFirst,  // pending, a fight is live: hold it (log the wait now)
        Wait,       // pending, a fight is live: hold it (already logged)
        Move,       // pending and no fight live: move now (the caller clears the pending move)
    };
    // One tick. `key` non-empty offers this tick's move (the first pending one is kept: one move covers both).
    MoveOffAction MoveOffStep(PendingMove& m, std::string const& key, char const* why, bool anyFightLive);

    // ---- Full raid wipe recovery (ZG run 2: a full wipe on Thekal ended the run) ------------------------------
    // At most this many full-wipe recoveries in one run: the run's total attempts (attemptsPerBoss x encounters).
    std::uint32_t FullWipeRecoveryCap(Profile const& p);
    // A full wipe may be recovered while the run defers and something is still left to try, under the cap.
    bool FullWipeRecoverable(Profile const& p, std::vector<BossProgress> const& prog, std::uint32_t recoveries);
    enum class FullWipeAction : std::uint8_t
    {
        None,       // not recoverable: the harness's wipe verdict stands
        Wait,       // a boss fight still reads live: give it time to reset first (the wipe verdict is held)
        Recover,    // revive the raid at the entrance and go on
    };
    // wipedForMs: how long every member has been dead. A fight still live after maxWaitMs is recovered anyway
    // (moving the raid away makes the boss leash and reset).
    FullWipeAction FullWipeDecide(bool recoverable, bool anyFightLive, std::uint32_t wipedForMs,
                                  std::uint32_t maxWaitMs);

    // ---- skip= (`.dc test start zg skip=jeklik,marli`): focus a run on the bosses not killed yet ---------------
    // The profile's boss keys, space separated: "jeklik venoxis marli ...".
    std::string ValidKeys(Profile const& p);
    // Comma separated keys (case-insensitive) to encounter indexes, in the profile's order, no duplicates. An
    // unknown or empty key fails the whole list: false, with *err naming it and the valid keys. A list that skips
    // every encounter fails too (nothing left to fight: the run would "succeed" at once).
    // An encounter that needs a listed one is skipped with it (`*added` names those).
    bool ParseSkipList(Profile const& p, std::string_view text, std::vector<std::size_t>* out, std::string* err,
                       std::string* added = nullptr);

    // ---- Scenario rows -------------------------------------------------------------------------------------------
    // Is encounter e in a scenario's focus (the row's focusEntries)? The others are skipped for the whole run.
    bool InFocus(Encounter const& e, std::vector<std::uint32_t> const& focus);
    // The slot writes ((slot << 8) | DONE) a scenario makes before it starts: what its focus needs and does not fight
    // itself, needs of needs included. Highest slot first: Majordomo's own slot has to read DONE before the eight
    // that summon him, so that he appears by Ragnaros's pool and not for his own fight. Empty without needs.
    std::vector<std::uint32_t> ScenarioSlotWrites(Profile const& p, std::vector<std::uint32_t> const& focus);

    // ---- brands= (Molten Core's runes; heroic only) ----------------------------------------------------------------
    // "douse", "keep" or "all" (case-insensitive). False for anything else.
    bool ParseBrands(std::string_view text, Brands* out);
    char const* BrandsName(Brands b);
    // The runes to douse now, as a mask of held bits.
    std::uint32_t RunesToDouse(Runes const& r, Brands policy, std::uint32_t held);
}

#endif  // _PLAYERBOT_DCRAIDTESTPROFILE_H
