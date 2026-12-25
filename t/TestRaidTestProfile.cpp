/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

// The raid test profile (Zul'Gurub build HANDOFF section 3.12, section 7 #10-#12, Df-33, Df-36): the pure rules
// DcTestRunJob applies on a profile map. Engine-free.

#include "gtest/gtest.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "Ai/Dungeon/DungeonClear/Data/Events/ZulGurubData.h"
#include "TestRun/DcRaidTestProfile.h"
#include "TestRun/DcTestComp.h"
#include "TestRun/DcTestGearTiers.h"

namespace
{
    namespace P = DcRaidTestProfile;
    namespace Z = DcZulGurub;

    P::Profile const& Zg()
    {
        P::Profile const* p = P::Find(Z::MAP_ID);
        if (!p)
            throw std::runtime_error("no Zul'Gurub profile");
        return *p;
    }

    // 2026-12-03 was a Thursday.
    constexpr std::uint64_t kThu0300 = 1796266800;   // 2026-12-03 03:00 UTC
    constexpr std::uint64_t kThu0400 = 1796270400;   // 2026-12-03 04:00 UTC (the weekly reset)
    constexpr std::uint64_t kWed2330 = 1796254200;   // 2026-12-02 23:30 UTC
    constexpr std::uint64_t kFri0100 = 1796346000;   // 2026-12-04 01:00 UTC
}

TEST(DcRaidTestProfileTest, OnlyTheTwoReworkedRaidsHaveAProfile)
{
    EXPECT_NE(P::Find(309), nullptr);
    EXPECT_NE(P::Find(409), nullptr);   // Molten Core (t/TestMoltenCore.cpp)
    EXPECT_NE(P::Find(309), P::Find(409));
    EXPECT_EQ(P::Find(469), nullptr);   // Blackwing Lair: an ordinary raid row
    EXPECT_EQ(P::Find(209), nullptr);   // Zul'Farrak
    EXPECT_EQ(P::Find(0), nullptr);
}

TEST(DcRaidTestProfileTest, ZulGurubProfileMatchesTheRulings)
{
    P::Profile const& p = Zg();
    EXPECT_EQ(p.defaultSize, 20u);          // tuned at 20 (section 1)
    EXPECT_EQ(p.gearIlvlNormal, 66u);       // section 7 #12 A
    EXPECT_EQ(p.gearIlvlHeroic, 76u);
    EXPECT_EQ(p.gearQuality, 4u);           // epic
    EXPECT_EQ(p.resetHourUtc, 4u);          // Df-33
    EXPECT_EQ(p.wipeCap, 0u);               // replaced by the deferral (user 2026-12-06)
    EXPECT_TRUE(p.deferOnWipe);
    EXPECT_EQ(p.attemptsPerBoss, 2u);       // the first pull plus one retry
    EXPECT_EQ(p.finalBossEntry, Z::NPC_HAKKAR);
    EXPECT_EQ(p.killTailMs, 3000u);         // end 3 s after the kill (section 3.12)
    EXPECT_EQ(p.testHealthDataId, Z::DATA_TEST_HEALTH);
    EXPECT_EQ(p.summonDataId, Z::DATA_SUMMON);
    EXPECT_EQ(p.summonByGm, 0x100u);        // logged as a test (Df-36)
    EXPECT_STREQ(p.healthConfKey, "DungeonClear.TestRun.ZulGurub.TestHealth");
    EXPECT_EQ(p.encounterCount, 10u);
    // None of what Molten Core adds: no runes, no slot writes, a wiped scenario back at the entrance, no needs.
    EXPECT_EQ(p.runes.heldDataId, 0u);
    EXPECT_EQ(p.slotWriteDataId, 0u);
    EXPECT_FALSE(p.regroupAtDrop);
    for (std::size_t i = 0; i < p.encounterCount; ++i)
    {
        EXPECT_EQ(p.encounters[i].needs, 0u) << p.encounters[i].key;
        EXPECT_EQ(p.encounters[i].lead, 0u) << p.encounters[i].key;
        EXPECT_TRUE(P::ScenarioSlotWrites(p, { p.encounters[i].entry }).empty()) << p.encounters[i].key;
    }
}

// The kernel's states are the ones Zul'Gurub's contract names.
TEST(DcRaidTestProfileTest, StatesMatchTheZulGurubContract)
{
    EXPECT_EQ(P::STATE_NOT_STARTED, Z::STATE_NOT_STARTED);
    EXPECT_EQ(P::STATE_IN_PROGRESS, Z::STATE_IN_PROGRESS);
    EXPECT_EQ(P::STATE_FAIL, Z::STATE_FAIL);
    EXPECT_EQ(P::STATE_DONE, Z::STATE_DONE);
    EXPECT_EQ(P::STATE_SPECIAL, Z::STATE_SPECIAL);
}

TEST(DcRaidTestProfileTest, EncountersCoverTheTenSlotsOnce)
{
    P::Profile const& p = Zg();
    std::map<std::uint32_t, std::string> slots;
    for (std::size_t i = 0; i < p.encounterCount; ++i)
    {
        P::Encounter const& e = p.encounters[i];
        EXPECT_LT(e.slot, Z::ENCOUNTER_SLOTS) << e.key;
        EXPECT_TRUE(slots.emplace(e.slot, std::string(e.key)).second) << e.key;
        EXPECT_EQ(P::EncounterByKey(p, e.key), &e) << e.key;
        EXPECT_EQ(P::EncounterOf(p, e.entry), &e) << e.key;
        for (std::uint32_t body : e.bodies)
            if (body)
                EXPECT_EQ(P::EncounterOf(p, body), &e) << e.key;
    }
    EXPECT_EQ(slots.size(), 10u);
}

TEST(DcRaidTestProfileTest, OnlyTheTwoItemEncountersAreSummoned)
{
    P::Profile const& p = Zg();
    P::Encounter const* gahz = P::EncounterByKey(p, "gahzranka");
    P::Encounter const* edge = P::EncounterByKey(p, "edge");
    ASSERT_NE(gahz, nullptr);
    ASSERT_NE(edge, nullptr);
    EXPECT_EQ(gahz->summon, Z::SUMMON_GAHZRANKA);
    EXPECT_EQ(gahz->slot, Z::SLOT_GAHZRANKA);
    EXPECT_EQ(gahz->entry, 0x4F000000u | Z::OBJ_GAHZRANKA);   // the roster's objective anchor
    EXPECT_EQ(edge->summon, Z::SUMMON_EDGE);
    EXPECT_EQ(edge->slot, Z::SLOT_EDGE);
    EXPECT_EQ(edge->entry, 0x4F000000u | Z::OBJ_EDGE);
    // Any of the four bodies is the Edge (UpdateEntry on normal, four on heroic).
    EXPECT_EQ(P::EncounterOf(p, Z::NPC_GRILEK), edge);
    EXPECT_EQ(P::EncounterOf(p, Z::NPC_WUSHOOLAY), edge);
    EXPECT_EQ(P::EncounterOf(p, Z::NPC_GAHZRANKA), gahz);
    for (std::size_t i = 0; i < p.encounterCount; ++i)
        if (&p.encounters[i] != gahz && &p.encounters[i] != edge)
            EXPECT_EQ(p.encounters[i].summon, 0u) << p.encounters[i].key;
    EXPECT_EQ(P::EncounterOf(p, 0), nullptr);
    EXPECT_EQ(P::EncounterOf(p, Z::NPC_VILEBRANCH_SPEAKER), nullptr);
    EXPECT_EQ(P::EncounterByKey(p, "gahz"), nullptr);
}

TEST(DcRaidTestProfileTest, RaidQuotaIsTwoFourFourteenAtTwenty)
{
    auto check = [](std::size_t size, std::size_t t, std::size_t h, std::size_t d)
    {
        DcTestComp::Quota const q = P::RaidQuota(size);
        EXPECT_EQ(q.tanks, t) << size;
        EXPECT_EQ(q.healers, h) << size;
        EXPECT_EQ(q.dps, d) << size;
        EXPECT_EQ(q.tanks + q.healers + q.dps, std::min<std::size_t>(std::max<std::size_t>(size, 2), 40)) << size;
    };
    check(20, 2, 4, 14);   // section 7 #12 A
    check(10, 2, 2, 6);    // the g10 count run
    check(25, 2, 5, 18);
    check(30, 3, 6, 21);
    check(40, 3, 8, 29);
    check(5, 1, 1, 3);
    check(2, 1, 1, 0);
    check(99, 3, 8, 29);   // clamped to 40
}

TEST(DcRaidTestProfileTest, QuotaCompDrawsTheQuota)
{
    DcTestComp::Quota const q = P::RaidQuota(20);
    std::vector<DcTestComp::Slot> const comp = DcTestComp::BuildComp(77u, q, DcTestComp::Roster::NoDeathKnights);
    ASSERT_EQ(comp.size(), 20u);
    std::map<std::string, std::size_t> roles;
    for (DcTestComp::Slot const& s : comp)
        ++roles[s.role];
    EXPECT_EQ(roles["tank"], 2u);
    EXPECT_EQ(roles["heal"], 4u);
    EXPECT_EQ(roles["dps"], 14u);
    // The sized form is the quota form over RoleQuota (old seeds replay).
    std::vector<DcTestComp::Slot> const a =
        DcTestComp::BuildComp(9u, std::size_t(25), DcTestComp::Roster::NoDeathKnights);
    std::vector<DcTestComp::Slot> const b =
        DcTestComp::BuildComp(9u, DcTestComp::RoleQuota(25), DcTestComp::Roster::NoDeathKnights);
    ASSERT_EQ(a.size(), b.size());
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        EXPECT_EQ(a[i].classId, b[i].classId) << i;
        EXPECT_STREQ(a[i].specName, b[i].specName);
    }
}

TEST(DcRaidTestProfileTest, DefaultGearFillsOnlyWhatTheRunLeftOpen)
{
    P::Profile const& p = Zg();
    DcTestGearTiers::Spec none;
    DcTestGearTiers::Spec g = P::DefaultGear(p, /*heroic*/ false, none);
    EXPECT_EQ(g.ilvl, 66);
    EXPECT_EQ(g.quality, 4u);
    g = P::DefaultGear(p, /*heroic*/ true, none);
    EXPECT_EQ(g.ilvl, 76);
    EXPECT_EQ(g.quality, 4u);

    DcTestGearTiers::Spec asked;
    asked.ilvl = 71;
    g = P::DefaultGear(p, true, asked);
    EXPECT_EQ(g.ilvl, 71);          // the run's own ilvl wins
    EXPECT_EQ(g.quality, 4u);       // the quality it left open is filled
    asked.ilvl = DcTestGearTiers::kNoLimit;
    asked.quality = 3;
    g = P::DefaultGear(p, false, asked);
    EXPECT_EQ(g.ilvl, DcTestGearTiers::kNoLimit);
    EXPECT_EQ(g.quality, 3u);
}

TEST(DcRaidTestProfileTest, ResetClockIsUtcAndSaturdayIsWeekly)
{
    EXPECT_EQ(P::NextDailyResetS(kThu0300, 4), kThu0400);
    EXPECT_EQ(P::NextDailyResetS(kThu0400, 4), kThu0400 + 86400);   // strictly after
    EXPECT_EQ(P::NextDailyResetS(kWed2330, 4), kThu0400);
    EXPECT_FALSE(P::IsWeeklyReset(kThu0400));
    EXPECT_FALSE(P::IsWeeklyReset(kThu0400 + 86400));
    EXPECT_TRUE(P::IsWeeklyReset(kThu0400 + 2 * 86400));      // Saturday 04:00 (user 2026-12-04)
    EXPECT_TRUE(P::IsWeeklyReset(kThu0400 + 9 * 86400));
    EXPECT_FALSE(P::IsWeeklyReset(P::NextDailyResetS(kFri0100, 4)));
}

TEST(DcRaidTestProfileTest, RunsNeverSpanAReset)
{
    // Df-33. A 45 minute encounter run at 03:00 ends 03:45: fine. A three hour clear
    // at Saturday 03:00 crosses Saturday 04:00, the weekly reset.
    EXPECT_EQ(P::ResetRefusal(kThu0300 + 2 * 86400, 2700, 4), "");
    std::string const weekly = P::ResetRefusal(kThu0300 + 2 * 86400, 10800, 4);
    EXPECT_NE(weekly, "");
    EXPECT_NE(weekly.find("weekly"), std::string::npos) << weekly;
    EXPECT_NE(weekly.find("1h 00m"), std::string::npos) << weekly;
    // Friday 01:00 + 3 h crosses Friday 04:00, the daily one.
    std::string const daily = P::ResetRefusal(kFri0100, 10800 + 1, 4);
    EXPECT_NE(daily.find("daily"), std::string::npos) << daily;
    // Ending exactly at the reset second is still inside the day.
    EXPECT_EQ(P::ResetRefusal(kThu0300, 3600, 4), "");
    EXPECT_NE(P::ResetRefusal(kThu0300, 3601, 4), "");
    EXPECT_EQ(P::ResetRefusal(kThu0300, 0, 4), "");   // no budget, no refusal
}

TEST(DcRaidTestProfileTest, HealthTableParses)
{
    P::Profile const& p = Zg();
    std::string err;
    auto const t = P::ParseHealthTable(p, "jeklik=45 venoxis:50, Hakkar=40;edge=100", &err);
    EXPECT_EQ(err, "");
    EXPECT_EQ(t.size(), 4u);
    EXPECT_EQ(t.at("jeklik"), 45u);
    EXPECT_EQ(t.at("venoxis"), 50u);
    EXPECT_EQ(t.at("hakkar"), 40u);
    EXPECT_EQ(t.at("edge"), 100u);

    err.clear();
    auto const bad = P::ParseHealthTable(p, "jeklik=0 nobody=40 marli=101 thekal= arlokk=x mandokir=35", &err);
    EXPECT_EQ(bad.size(), 1u);
    EXPECT_EQ(bad.at("mandokir"), 35u);
    for (char const* pair : { "jeklik=0", "nobody=40", "marli=101", "thekal=", "arlokk=x" })
        EXPECT_NE(err.find(pair), std::string::npos) << pair << " in " << err;
    EXPECT_TRUE(P::ParseHealthTable(p, "", &err).empty());
}

TEST(DcRaidTestProfileTest, HealthForPrefersTheRunOverride)
{
    std::map<std::string, std::uint32_t> const t = { { "jeklik", 45 }, { "edge", 100 } };
    EXPECT_EQ(P::HealthFor(t, "jeklik", 0), 45u);
    EXPECT_EQ(P::HealthFor(t, "venoxis", 0), 0u);     // not in the table: full health
    EXPECT_EQ(P::HealthFor(t, "edge", 0), 0u);        // 100 = full health
    EXPECT_EQ(P::HealthFor(t, "jeklik", 30), 30u);    // testhealth=30 beats the table
    EXPECT_EQ(P::HealthFor(t, "venoxis", 30), 30u);
    EXPECT_EQ(P::HealthFor(t, "jeklik", 100), 0u);    // testhealth=100: full health everywhere
}

TEST(DcRaidTestProfileTest, ArmValueArmsOnlyAnIdleBossBetweenFights)
{
    using P::STATE_DONE;
    using P::STATE_FAIL;
    using P::STATE_IN_PROGRESS;
    using P::STATE_NOT_STARTED;
    EXPECT_EQ(P::ArmValue(45, STATE_NOT_STARTED, false, 0), 45u);   // arm
    EXPECT_EQ(P::ArmValue(45, STATE_FAIL, false, 0), 45u);          // the retry after a wipe
    EXPECT_EQ(P::ArmValue(45, STATE_NOT_STARTED, false, 45), 0u);   // already armed
    EXPECT_EQ(P::ArmValue(45, STATE_NOT_STARTED, false, 60), 45u);  // a stale pct from another boss
    EXPECT_EQ(P::ArmValue(45, STATE_IN_PROGRESS, false, 0), 0u);    // the knob refuses mid-fight
    EXPECT_EQ(P::ArmValue(45, STATE_DONE, false, 0), 0u);
    EXPECT_EQ(P::ArmValue(45, STATE_NOT_STARTED, true, 0), 0u);     // another raid fight runs
    EXPECT_EQ(P::ArmValue(0, STATE_NOT_STARTED, false, 60), 100u);  // full health: clear a stale knob
    EXPECT_EQ(P::ArmValue(0, STATE_NOT_STARTED, false, 0), 0u);
    EXPECT_EQ(P::ArmValue(0, STATE_IN_PROGRESS, false, 60), 0u);
}

TEST(DcRaidTestProfileTest, SummonOnlyAnIdleAbsentEncounterWithTheTankNear)
{
    EXPECT_TRUE(P::SummonDue(P::STATE_NOT_STARTED, false, true, true));
    EXPECT_TRUE(P::SummonDue(P::STATE_FAIL, false, true, true));
    EXPECT_FALSE(P::SummonDue(P::STATE_NOT_STARTED, true, true, true));    // its body stands: it waits at home
    EXPECT_FALSE(P::SummonDue(P::STATE_NOT_STARTED, false, false, true));  // the tank is not there yet
    EXPECT_FALSE(P::SummonDue(P::STATE_NOT_STARTED, false, true, false));  // the staging ground still holds trash
    EXPECT_FALSE(P::SummonDue(P::STATE_IN_PROGRESS, false, true, true));
    EXPECT_FALSE(P::SummonDue(P::STATE_DONE, false, true, true));
}

// DC-12: each summoned encounter waits for its own staging ground's clear, centered where the event holds the raid.
TEST(DcRaidTestProfileTest, SummonedEncountersWaitForTheirOwnPreClear)
{
    Z::PointClear const* edge = Z::SummonPreClear(Z::SUMMON_EDGE);
    Z::PointClear const* gahz = Z::SummonPreClear(Z::SUMMON_GAHZRANKA);
    ASSERT_NE(edge, nullptr);
    ASSERT_NE(gahz, nullptr);
    EXPECT_EQ(Z::SummonPreClear(0), nullptr);
    EXPECT_FLOAT_EQ(edge->center.x, Z::EDGE_BRAZIER.x);
    EXPECT_FLOAT_EQ(edge->center.y, Z::EDGE_BRAZIER.y);
    EXPECT_FLOAT_EQ(gahz->center.x, Z::GAHZ_BANK.x);
    EXPECT_FLOAT_EQ(gahz->center.y, Z::GAHZ_BANK.y);
    // The summon's own "near" gate (80 yd) contains the clear's judge radius.
    EXPECT_LT(Z::PRE_CLEAR_JUDGE_RADIUS, P::Find(Z::MAP_ID)->summonNearYd);
}

TEST(DcRaidTestProfileTest, WipesCountAttemptsThatEndedWithoutAKill)
{
    EXPECT_TRUE(P::AttemptEnded(P::STATE_IN_PROGRESS, P::STATE_NOT_STARTED));
    EXPECT_TRUE(P::AttemptEnded(P::STATE_IN_PROGRESS, P::STATE_FAIL));
    EXPECT_FALSE(P::AttemptEnded(P::STATE_IN_PROGRESS, P::STATE_DONE));
    EXPECT_FALSE(P::AttemptEnded(P::STATE_IN_PROGRESS, P::STATE_IN_PROGRESS));
    EXPECT_FALSE(P::AttemptEnded(P::STATE_NOT_STARTED, P::STATE_NOT_STARTED));
    EXPECT_FALSE(P::AttemptEnded(P::STATE_SPECIAL, P::STATE_NOT_STARTED));   // Mandokir's Speaker reset
    EXPECT_FALSE(P::WipeCapHit(1, 2));   // one wipe is allowed
    EXPECT_TRUE(P::WipeCapHit(2, 2));
    EXPECT_FALSE(P::WipeCapHit(9, 0));   // no cap
}

// ---- Wipe deferral (user 2026-12-06: "skip that boss until we have tried them all except Hakkar") ----------------
namespace
{
    using D = P::Disposition;

    struct RaidRun
    {
        P::Profile const& p = Zg();
        std::vector<P::BossProgress> prog = std::vector<P::BossProgress>(Zg().encounterCount);

        std::size_t Idx(char const* key) const
        {
            P::Profile const& zg = p;
            for (std::size_t i = 0; i < zg.encounterCount; ++i)
                if (zg.encounters[i].key == std::string_view(key))
                    return i;
            throw std::runtime_error(std::string("no encounter ") + key);
        }
        void Wipe(char const* key) { ++prog[Idx(key)].wipes; }
        void Kill(char const* key) { prog[Idx(key)].killed = true; }
        D Of(char const* key) const { return P::DispositionOf(p, prog, Idx(key)); }
        void KillAllBut(std::vector<std::string> const& keep)
        {
            for (std::size_t i = 0; i < p.encounterCount; ++i)
                if (std::find(keep.begin(), keep.end(), std::string(p.encounters[i].key)) == keep.end() &&
                    !P::IsFinal(p, i))
                    prog[i].killed = true;
        }
    };
}

TEST(DcRaidTestProfileTest, DeferralHoldsOnlyHakkarAtTheStart)
{
    RaidRun r;
    EXPECT_TRUE(P::IsFinal(r.p, r.Idx("hakkar")));
    EXPECT_FALSE(P::IsFinal(r.p, r.Idx("mandokir")));
    for (std::size_t i = 0; i < r.p.encounterCount; ++i)
        EXPECT_EQ(P::DispositionOf(r.p, r.prog, i), P::IsFinal(r.p, i) ? D::Held : D::Open) << r.p.encounters[i].key;
    EXPECT_TRUE(P::SkipNow(D::Held));
    EXPECT_TRUE(P::SkipNow(D::Deferred));
    EXPECT_TRUE(P::SkipNow(D::GivenUp));
    EXPECT_FALSE(P::SkipNow(D::Open));
    EXPECT_FALSE(P::SkipNow(D::Killed));
    EXPECT_FALSE(P::DeferRunOver(r.p, r.prog));
    EXPECT_FALSE(P::DeferEndNow(r.p, r.prog));
}

TEST(DcRaidTestProfileTest, FirstRoundWipeDefersAndTheRunGoesOn)
{
    RaidRun r;
    r.Kill("jeklik");
    r.Wipe("venoxis");
    EXPECT_EQ(r.Of("venoxis"), D::Deferred);
    EXPECT_EQ(r.Of("jeklik"), D::Killed);
    EXPECT_EQ(r.Of("marli"), D::Open);       // the next boss in route order is a target
    EXPECT_EQ(r.Of("hakkar"), D::Held);
    EXPECT_FALSE(P::DeferEndNow(r.p, r.prog));
}

TEST(DcRaidTestProfileTest, RetryReleasesOnlyOnceEveryOtherBossIsResolved)
{
    RaidRun r;
    r.Wipe("venoxis");
    r.Wipe("mandokir");
    r.KillAllBut({ "venoxis", "mandokir", "edge" });
    EXPECT_EQ(r.Of("venoxis"), D::Deferred);   // the Edge is still untried
    EXPECT_EQ(r.Of("mandokir"), D::Deferred);
    EXPECT_EQ(r.Of("edge"), D::Open);
    r.Wipe("edge");
    // Every non-final boss is killed or tried: the deferred ones come back, all at once (DC takes them in route
    // order), and the Edge goes straight to its retry.
    EXPECT_EQ(r.Of("venoxis"), D::Open);
    EXPECT_EQ(r.Of("mandokir"), D::Open);
    EXPECT_EQ(r.Of("edge"), D::Open);
    EXPECT_EQ(r.Of("hakkar"), D::Held);         // they still have an attempt left
}

TEST(DcRaidTestProfileTest, SecondWipeGivesTheBossUp)
{
    RaidRun r;
    r.KillAllBut({ "mandokir" });
    r.Wipe("mandokir");
    EXPECT_EQ(r.Of("mandokir"), D::Open);       // the last untried boss: its retry is at once
    EXPECT_EQ(r.Of("hakkar"), D::Held);
    r.Wipe("mandokir");
    EXPECT_EQ(r.Of("mandokir"), D::GivenUp);
    EXPECT_EQ(r.Of("hakkar"), D::Open);          // released: nothing else has an attempt left
    EXPECT_FALSE(P::DeferRunOver(r.p, r.prog));
}

TEST(DcRaidTestProfileTest, BossKilledOnItsRetry)
{
    RaidRun r;
    r.Wipe("thekal");
    r.KillAllBut({ "thekal" });
    EXPECT_EQ(r.Of("thekal"), D::Open);
    EXPECT_EQ(r.Of("hakkar"), D::Held);
    r.Kill("thekal");
    EXPECT_EQ(r.Of("thekal"), D::Killed);
    EXPECT_EQ(r.Of("hakkar"), D::Open);
    r.Kill("hakkar");
    EXPECT_TRUE(P::DeferRunOver(r.p, r.prog));
    EXPECT_FALSE(P::DeferEndNow(r.p, r.prog));   // the kill tail ends it
    EXPECT_TRUE(P::AllKilled(r.prog));
    EXPECT_EQ(P::NotKilledReason(r.p, r.prog), "");
    std::string const sum = P::Summary(r.p, r.prog);
    EXPECT_NE(sum.find("thekal killed (2 attempts)"), std::string::npos) << sum;
    EXPECT_NE(sum.find("jeklik killed (1 attempt)"), std::string::npos) << sum;
}

TEST(DcRaidTestProfileTest, HakkarGetsHisOwnTwoAttempts)
{
    RaidRun r;
    r.KillAllBut({});
    EXPECT_EQ(r.Of("hakkar"), D::Open);
    r.Wipe("hakkar");
    EXPECT_EQ(r.Of("hakkar"), D::Open);          // his retry
    EXPECT_FALSE(P::DeferEndNow(r.p, r.prog));
    r.Wipe("hakkar");
    EXPECT_EQ(r.Of("hakkar"), D::GivenUp);
    EXPECT_TRUE(P::DeferRunOver(r.p, r.prog));
    EXPECT_TRUE(P::DeferEndNow(r.p, r.prog));
    EXPECT_EQ(P::NotKilledReason(r.p, r.prog), "not killed: hakkar (2 wipes)");
}

TEST(DcRaidTestProfileTest, HakkarStaysHeldWhileARetryIsLeftEvenAfterAStrayPull)
{
    RaidRun r;
    r.Wipe("arlokk");
    r.Wipe("hakkar");                            // pulled out of turn
    EXPECT_EQ(r.Of("hakkar"), D::Held);
    r.KillAllBut({ "arlokk" });
    EXPECT_EQ(r.Of("hakkar"), D::Held);          // Arlokk still has her retry
    r.Wipe("arlokk");
    EXPECT_EQ(r.Of("hakkar"), D::Open);
    r.Wipe("hakkar");
    EXPECT_TRUE(P::DeferEndNow(r.p, r.prog));
}

TEST(DcRaidTestProfileTest, HakkarKilledWithABossGivenUpFailsAfterTheTail)
{
    RaidRun r;
    r.KillAllBut({ "mandokir" });
    r.Wipe("mandokir");
    r.Wipe("mandokir");
    r.Wipe("hakkar");
    r.Kill("hakkar");
    EXPECT_TRUE(P::DeferRunOver(r.p, r.prog));
    EXPECT_FALSE(P::DeferEndNow(r.p, r.prog));   // the kill tail, then the job fails it
    EXPECT_FALSE(P::AllKilled(r.prog));
    EXPECT_EQ(P::NotKilledReason(r.p, r.prog), "not killed: mandokir (2 wipes)");
    std::string const sum = P::Summary(r.p, r.prog);
    EXPECT_NE(sum.find("mandokir not killed (2 attempts)"), std::string::npos) << sum;
    EXPECT_NE(sum.find("hakkar killed (2 attempts)"), std::string::npos) << sum;
}

TEST(DcRaidTestProfileTest, FailReasonNamesEveryBossNotKilled)
{
    RaidRun r;
    r.KillAllBut({ "mandokir", "jindo" });
    r.Wipe("mandokir");
    r.Wipe("mandokir");
    r.Wipe("jindo");
    r.Wipe("jindo");
    r.Wipe("hakkar");
    r.Wipe("hakkar");
    EXPECT_TRUE(P::DeferEndNow(r.p, r.prog));
    // The profile's order: Hakkar's slot sits before Mandokir's.
    EXPECT_EQ(P::NotKilledReason(r.p, r.prog), "not killed: hakkar (2 wipes), mandokir (2 wipes), jindo (2 wipes)");
    EXPECT_EQ(P::DispositionName(D::GivenUp), std::string("given up"));
}

TEST(DcRaidTestProfileTest, ProfileWithoutAFinalBossEndsWhenEverythingIsResolved)
{
    P::Profile p = Zg();
    p.finalBossEntry = 0;
    std::vector<P::BossProgress> prog(p.encounterCount);
    for (std::size_t i = 0; i < prog.size(); ++i)
        prog[i].killed = true;
    EXPECT_TRUE(P::DeferRunOver(p, prog));
    EXPECT_FALSE(P::DeferEndNow(p, prog));        // all killed: DC's all-cleared ends it
    prog[0].killed = false;
    prog[0].wipes = 1;
    EXPECT_EQ(P::DispositionOf(p, prog, 0), D::Open);
    EXPECT_FALSE(P::DeferRunOver(p, prog));
    prog[0].wipes = 2;
    EXPECT_TRUE(P::DeferEndNow(p, prog));
    EXPECT_EQ(P::NotKilledReason(p, prog), "not killed: jeklik (2 wipes)");
}

// ---- skip= (`.dc test start zg skip=jeklik,marli,mandokir,edge`) ---------------------------------------------------
TEST(DcRaidTestProfileTest, SkipListParsesKnownKeysInProfileOrder)
{
    RaidRun r;
    std::vector<std::size_t> idx;
    std::string err;
    ASSERT_TRUE(P::ParseSkipList(r.p, "edge,Jeklik,marli,mandokir,jeklik", &idx, &err)) << err;
    EXPECT_EQ(err, "");
    std::vector<std::size_t> const want{ r.Idx("jeklik"), r.Idx("marli"), r.Idx("mandokir"), r.Idx("edge") };
    EXPECT_EQ(idx, want);
    ASSERT_TRUE(P::ParseSkipList(r.p, "hakkar", &idx, &err));    // the final boss may be skipped too
    EXPECT_EQ(idx, std::vector<std::size_t>{ r.Idx("hakkar") });
}

TEST(DcRaidTestProfileTest, SkipListRefusesUnknownNamesListingTheValidKeys)
{
    RaidRun r;
    std::vector<std::size_t> idx{ 7 };
    std::string err;
    EXPECT_FALSE(P::ParseSkipList(r.p, "jeklik,venoxys", &idx, &err));
    EXPECT_EQ(err, "unknown boss 'venoxys' in skip= (valid: jeklik venoxis marli arlokk thekal hakkar mandokir jindo "
                   "gahzranka edge)");
    err.clear();
    EXPECT_FALSE(P::ParseSkipList(r.p, "", &idx, &err));
    EXPECT_NE(err.find("an empty boss name"), std::string::npos) << err;
    err.clear();
    EXPECT_FALSE(P::ParseSkipList(r.p, "jeklik,", &idx, &err));
    EXPECT_NE(err.find("an empty boss name"), std::string::npos) << err;
    EXPECT_EQ(P::ValidKeys(r.p), "jeklik venoxis marli arlokk thekal hakkar mandokir jindo gahzranka edge");
    // R-BR n1: every boss skipped leaves nothing to fight (the run would "succeed" at once): refused.
    err.clear();
    EXPECT_FALSE(P::ParseSkipList(r.p, "jeklik,venoxis,marli,arlokk,thekal,hakkar,mandokir,jindo,gahzranka,edge",
                                  &idx, &err));
    EXPECT_NE(err.find("skip= lists every boss"), std::string::npos) << err;
    err.clear();
    EXPECT_TRUE(P::ParseSkipList(r.p, "jeklik,venoxis,marli,arlokk,thekal,mandokir,jindo,gahzranka,edge", &idx, &err))
        << err;
    EXPECT_EQ(idx.size(), 9u);                  // one left (Hakkar): fine
}

TEST(DcRaidTestProfileTest, SkippedBossesAreOutOfTheRunAndNotFailures)
{
    RaidRun r;
    for (char const* k : { "jeklik", "marli", "mandokir", "edge" })
        r.prog[r.Idx(k)].skipped = true;
    EXPECT_EQ(r.Of("jeklik"), D::Skipped);
    EXPECT_TRUE(P::SkipNow(D::Skipped));
    EXPECT_EQ(r.Of("venoxis"), D::Open);
    EXPECT_EQ(r.Of("hakkar"), D::Held);
    // A wipe on a non-skipped boss still defers it: skipped bosses never count as "not yet tried".
    r.Wipe("venoxis");
    EXPECT_EQ(r.Of("venoxis"), D::Deferred);
    for (char const* k : { "arlokk", "thekal", "jindo", "gahzranka" })
        r.Kill(k);
    EXPECT_EQ(r.Of("venoxis"), D::Open);        // every other non-skipped boss is resolved: his retry
    EXPECT_EQ(r.Of("hakkar"), D::Held);
    r.Kill("venoxis");
    EXPECT_EQ(r.Of("hakkar"), D::Open);         // released once every other non-skipped boss is killed
    r.Kill("hakkar");
    EXPECT_TRUE(P::DeferRunOver(r.p, r.prog));
    EXPECT_FALSE(P::DeferEndNow(r.p, r.prog));
    EXPECT_TRUE(P::AllKilled(r.prog));           // every non-skipped boss killed: a success
    EXPECT_EQ(P::NotKilledReason(r.p, r.prog), "");
    std::string const sum = P::Summary(r.p, r.prog);
    EXPECT_NE(sum.find("jeklik skipped"), std::string::npos) << sum;
    EXPECT_NE(sum.find("edge skipped"), std::string::npos) << sum;
    EXPECT_NE(sum.find("venoxis killed (2 attempts)"), std::string::npos) << sum;
    EXPECT_EQ(P::DispositionName(D::Skipped), std::string("skipped"));
}

TEST(DcRaidTestProfileTest, SkippingHakkarEndsOnTheOtherBosses)
{
    RaidRun r;
    r.prog[r.Idx("hakkar")].skipped = true;
    EXPECT_EQ(r.Of("hakkar"), D::Skipped);
    r.KillAllBut({ "thekal" });
    EXPECT_FALSE(P::DeferRunOver(r.p, r.prog));
    r.Kill("thekal");
    EXPECT_TRUE(P::DeferRunOver(r.p, r.prog));
    EXPECT_FALSE(P::DeferEndNow(r.p, r.prog));   // all killed: DC's all-cleared ends it, a success
    EXPECT_TRUE(P::AllKilled(r.prog));
    r.prog[r.Idx("thekal")].killed = false;    // replay it the other way: Thekal out of attempts
    r.Wipe("thekal");
    r.Wipe("thekal");                            // given up
    EXPECT_TRUE(P::DeferEndNow(r.p, r.prog));    // nothing left to try, Thekal not down: failed at once
    EXPECT_EQ(P::NotKilledReason(r.p, r.prog), "not killed: thekal (2 wipes)");
}

// A scenario row takes everything but its focus out of the run (DcTestRunJob::InitRaidProfile): the focus dying is
// the whole run, and a wipe on it is retried at once instead of being deferred behind bosses nobody will fight.
TEST(DcRaidTestProfileTest, ScenarioFocusIsTheWholeRun)
{
    RaidRun r;
    std::vector<std::uint32_t> const focus{ Z::NPC_THEKAL };
    for (std::size_t i = 0; i < r.p.encounterCount; ++i)
        r.prog[i].skipped = !P::InFocus(r.p.encounters[i], focus);
    EXPECT_EQ(r.Of("thekal"), D::Open);
    EXPECT_EQ(r.Of("jeklik"), D::Skipped);
    EXPECT_EQ(r.Of("hakkar"), D::Skipped);
    r.Wipe("thekal");
    EXPECT_EQ(r.Of("thekal"), D::Open);
    EXPECT_FALSE(P::DeferEndNow(r.p, r.prog));
    std::vector<P::BossProgress> const wiped = r.prog;
    r.Kill("thekal");
    EXPECT_TRUE(P::AllKilled(r.prog));
    EXPECT_FALSE(P::DeferEndNow(r.p, r.prog));
    r.prog = wiped;
    r.Wipe("thekal");
    EXPECT_TRUE(P::DeferEndNow(r.p, r.prog));
    EXPECT_EQ(P::NotKilledReason(r.p, r.prog), "not killed: thekal (2 wipes)");
    // The summoned encounters are focused by their objective entry.
    EXPECT_TRUE(P::InFocus(*P::EncounterByKey(r.p, "edge"), { 0x4F000000u | Z::OBJ_EDGE }));
    EXPECT_FALSE(P::InFocus(*P::EncounterByKey(r.p, "edge"), { 0x4F000000u | Z::OBJ_GAHZRANKA }));
}

// ---- Moving the raid off a deferred boss, full wipe recovery ------------------------------------------------------
TEST(DcRaidTestProfileTest, DeferAndGiveUpMoveTheRaidAway)
{
    EXPECT_TRUE(P::MovesRaidAway(D::Open, D::Deferred));
    EXPECT_TRUE(P::MovesRaidAway(D::Open, D::GivenUp));
    EXPECT_FALSE(P::MovesRaidAway(D::Deferred, D::Deferred));
    EXPECT_FALSE(P::MovesRaidAway(D::GivenUp, D::GivenUp));
    EXPECT_FALSE(P::MovesRaidAway(D::Open, D::Held));      // Hakkar held at the start: nothing to walk away from
    EXPECT_FALSE(P::MovesRaidAway(D::Open, D::Skipped));   // skip= at the start
    EXPECT_FALSE(P::MovesRaidAway(D::Deferred, D::Open));  // a retry release
    EXPECT_FALSE(P::MovesRaidAway(D::Open, D::Killed));
}

// R-BR m1: a defer that lands while the raid fights another boss (the deferred one aggroed a passer-by) never
// teleports the raid out of that fight: the move is held, logged once, and runs on the first tick with no fight live.
TEST(DcRaidTestProfileTest, MoveOffWaitsUntilNoFightIsLive)
{
    using A = P::MoveOffAction;
    P::PendingMove m;
    EXPECT_EQ(P::MoveOffStep(m, "", "", false), A::None);
    EXPECT_EQ(P::MoveOffStep(m, "", "", true), A::None);
    // No other fight live (run 2's Venoxis and Thekal): the move goes in the same tick, as before.
    EXPECT_EQ(P::MoveOffStep(m, "venoxis", "its defer", false), A::Move);
    EXPECT_EQ(m.key, "venoxis");
    m = P::PendingMove{};
    // Mandokir is live when Jeklik's defer lands: held, the wait logged once.
    EXPECT_EQ(P::MoveOffStep(m, "jeklik", "its defer", true), A::WaitFirst);
    EXPECT_EQ(P::MoveOffStep(m, "", "", true), A::Wait);
    EXPECT_EQ(P::MoveOffStep(m, "", "", true), A::Wait);
    // Another move offered while one is held: the first is kept (one move covers both).
    EXPECT_EQ(P::MoveOffStep(m, "mandokir", "its give-up", true), A::Wait);
    EXPECT_EQ(m.key, "jeklik");
    EXPECT_EQ(m.why, "its defer");
    // The fight ends: the held move goes.
    EXPECT_EQ(P::MoveOffStep(m, "", "", false), A::Move);
    EXPECT_EQ(m.key, "jeklik");
    // The caller clears it; a new move logs its own wait.
    m = P::PendingMove{};
    EXPECT_EQ(P::MoveOffStep(m, "", "", false), A::None);
    EXPECT_EQ(P::MoveOffStep(m, "thekal", "its defer", true), A::WaitFirst);
}

TEST(DcRaidTestProfileTest, FullWipeRecoveredWhileSomethingIsLeftUnderTheCap)
{
    RaidRun r;
    EXPECT_EQ(P::FullWipeRecoveryCap(r.p), 20u);   // 2 attempts x 10 encounters
    EXPECT_TRUE(P::FullWipeRecoverable(r.p, r.prog, 0));
    EXPECT_TRUE(P::FullWipeRecoverable(r.p, r.prog, 19));
    EXPECT_FALSE(P::FullWipeRecoverable(r.p, r.prog, 20));
    // Thekal's full wipe in run 2: one attempt used, everything else open: recover.
    r.Wipe("thekal");
    EXPECT_TRUE(P::FullWipeRecoverable(r.p, r.prog, 0));
    // Nothing left to try: the run ends on the deferral's own verdict instead.
    r.KillAllBut({});
    r.Wipe("hakkar");
    r.Wipe("hakkar");
    EXPECT_FALSE(P::FullWipeRecoverable(r.p, r.prog, 0));
    // A profile that does not defer never recovers.
    P::Profile p = Zg();
    p.deferOnWipe = false;
    EXPECT_FALSE(P::FullWipeRecoverable(p, std::vector<P::BossProgress>(p.encounterCount), 0));
}

TEST(DcRaidTestProfileTest, FullWipeWaitsForTheBossToResetFirst)
{
    using A = P::FullWipeAction;
    EXPECT_EQ(P::FullWipeDecide(false, false, 0, 30000), A::None);
    EXPECT_EQ(P::FullWipeDecide(false, true, 0, 30000), A::None);
    EXPECT_EQ(P::FullWipeDecide(true, true, 1000, 30000), A::Wait);
    EXPECT_EQ(P::FullWipeDecide(true, false, 0, 30000), A::Recover);
    EXPECT_EQ(P::FullWipeDecide(true, true, 30000, 30000), A::Recover);   // a fight that never resets
}
