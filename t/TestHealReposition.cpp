/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "gtest/gtest.h"

#include <cmath>

#include "DungeonClearMath.h"
#include "Ai/Dungeon/DungeonClear/Util/DcBossStandDown.h"

using DungeonClearMath::HealCandidate;
using DungeonClearMath::HealTargetNone;
using DungeonClearMath::SelectHealTarget;
using DungeonClearMath::HealStandoffCandidates;

namespace
{
    constexpr float kFloor = 90.0f;
    constexpr float kBias = 15.0f;
}

// Nobody below the floor -> no target.
TEST(DungeonClearHealRepositionTest, AllHealthyNoTarget)
{
    std::vector<HealCandidate> m = {
        { 100.0f, false }, { 95.0f, true }, { 92.0f, false }
    };
    EXPECT_EQ(SelectHealTarget(m, kFloor, kBias), HealTargetNone);
}

// A single hurt member is picked.
TEST(DungeonClearHealRepositionTest, SingleHurtPicked)
{
    std::vector<HealCandidate> m = {
        { 100.0f, false }, { 40.0f, false }, { 95.0f, true }
    };
    EXPECT_EQ(SelectHealTarget(m, kFloor, kBias), 1u);
}

// Tank bias breaks the pick toward the tank when both need healing and are
// close in health (tank 85 vs dps 80: 85-15=70 < 80).
TEST(DungeonClearHealRepositionTest, TankBiasFavoursTank)
{
    std::vector<HealCandidate> m = {
        { 80.0f, false },  // dps, idx 0
        { 85.0f, true }    // tank, idx 1
    };
    EXPECT_EQ(SelectHealTarget(m, kFloor, kBias), 1u);
}

// A HEALTHY tank above the floor never steals the pick from a hurt dps — the
// "needs healing" gate is on raw health, applied before the bias.
TEST(DungeonClearHealRepositionTest, HealthyTankNeverStealsPick)
{
    std::vector<HealCandidate> m = {
        { 80.0f, false },  // dps, idx 0 (hurt)
        { 95.0f, true }    // tank, idx 1 (above floor -> excluded)
    };
    EXPECT_EQ(SelectHealTarget(m, kFloor, kBias), 0u);
}

// A clearly more-hurt dps still beats the tank even with the bias.
TEST(DungeonClearHealRepositionTest, MuchLowerDpsBeatsTank)
{
    std::vector<HealCandidate> m = {
        { 20.0f, false },  // dps, idx 0
        { 88.0f, true }    // tank, idx 1 (88-15=73 > 20)
    };
    EXPECT_EQ(SelectHealTarget(m, kFloor, kBias), 0u);
}

// Empty input is handled.
TEST(DungeonClearHealRepositionTest, EmptyNoTarget)
{
    std::vector<HealCandidate> m;
    EXPECT_EQ(SelectHealTarget(m, kFloor, kBias), HealTargetNone);
}

// Candidate count is ringPoints + 1.
TEST(DungeonClearHealRepositionTest, StandoffCount)
{
    Position target(100.0f, 100.0f, 50.0f, 0.0f);
    Position bot(80.0f, 100.0f, 50.0f, 0.0f);
    auto pts = HealStandoffCandidates(target, bot, 10.0f, 7);
    EXPECT_EQ(pts.size(), 8u);
}

// Every candidate lies on the standoff circle around the target.
TEST(DungeonClearHealRepositionTest, StandoffOnCircle)
{
    Position target(100.0f, 100.0f, 50.0f, 0.0f);
    Position bot(60.0f, 130.0f, 50.0f, 0.0f);
    float const r = 12.0f;
    auto pts = HealStandoffCandidates(target, bot, r, 7);
    for (Position const& p : pts)
    {
        float const dx = p.GetPositionX() - target.GetPositionX();
        float const dy = p.GetPositionY() - target.GetPositionY();
        EXPECT_NEAR(std::sqrt(dx * dx + dy * dy), r, 1e-2f);
    }
}

// First candidate is on the bot's side of the target (shortest reposition):
// it is the closest of all candidates to the bot.
TEST(DungeonClearHealRepositionTest, StandoffFirstIsBotSide)
{
    Position target(100.0f, 100.0f, 50.0f, 0.0f);
    Position bot(70.0f, 100.0f, 50.0f, 0.0f);  // due -X of target
    auto pts = HealStandoffCandidates(target, bot, 10.0f, 7);
    ASSERT_FALSE(pts.empty());
    // First candidate should sit between target and bot (x ~ 90).
    EXPECT_NEAR(pts[0].GetPositionX(), 90.0f, 1e-2f);
    EXPECT_NEAR(pts[0].GetPositionY(), 100.0f, 1e-2f);

    float const fdx = pts[0].GetPositionX() - bot.GetPositionX();
    float const fdy = pts[0].GetPositionY() - bot.GetPositionY();
    float const firstDist = std::sqrt(fdx * fdx + fdy * fdy);
    for (std::size_t i = 1; i < pts.size(); ++i)
    {
        float const dx = pts[i].GetPositionX() - bot.GetPositionX();
        float const dy = pts[i].GetPositionY() - bot.GetPositionY();
        EXPECT_LE(firstDist, std::sqrt(dx * dx + dy * dy) + 1e-3f);
    }
}

// Degenerate bot-on-target input falls back to +X without NaNs.
TEST(DungeonClearHealRepositionTest, StandoffDegenerate)
{
    Position target(100.0f, 100.0f, 50.0f, 0.0f);
    Position bot(100.0f, 100.0f, 50.0f, 0.0f);
    auto pts = HealStandoffCandidates(target, bot, 10.0f, 7);
    ASSERT_EQ(pts.size(), 8u);
    EXPECT_NEAR(pts[0].GetPositionX(), 110.0f, 1e-2f);
    EXPECT_NEAR(pts[0].GetPositionY(), 100.0f, 1e-2f);
}

// --- the close-on-target fallback walks the ROUTE, not the chord -------------
//
// The fallback used to be a point on the straight bot->target line. On Karazhan's
// Maiden hairpin the two legs of the corridor sit a few yards apart through a wall
// with no navmesh in it, so that point was inside the wall and healers/DPS walked
// through it (tr-20260927-184653-9, -190943-12). The point is now taken along the
// route (DcEngageGeometry::PathedCloseOn -> PointShortOfPathEnd).

// The hairpin: up one leg, through the doorway, back down the other. The target
// at the end is 10yd from the start through the wall and 70yd along the route.
// Stopping 5yd short lands on the far leg, never between the legs.
TEST(DungeonClearHealRepositionTest, FallbackWalksBackAlongTheRouteNotTheChord)
{
    std::vector<G3D::Vector3> const hairpin = {
        { 0.0f, 0.0f, 92.0f },   // bot, on the west leg
        { 0.0f, 30.0f, 92.0f },  // up the west leg to the doorway
        { 10.0f, 30.0f, 92.0f }, // through it
        { 10.0f, 0.0f, 92.0f },  // down the east leg to the target
    };
    G3D::Vector3 const p = DungeonClearMath::PointShortOfPathEnd(hairpin, 5.0f);
    EXPECT_NEAR(p.x, 10.0f, 1e-3f);  // on the east leg, not x 0..10 through the wall
    EXPECT_NEAR(p.y, 5.0f, 1e-3f);
    EXPECT_NEAR(p.z, 92.0f, 1e-3f);
}

// The walk-back crosses vertices: 12yd short of the end is 2yd before the
// doorway corner on the leg before it.
TEST(DungeonClearHealRepositionTest, FallbackCrossesRouteVertices)
{
    std::vector<G3D::Vector3> const path = {
        { 0.0f, 0.0f, 0.0f }, { 0.0f, 20.0f, 0.0f }, { 10.0f, 20.0f, 0.0f } };
    G3D::Vector3 const p = DungeonClearMath::PointShortOfPathEnd(path, 12.0f);
    EXPECT_NEAR(p.x, 0.0f, 1e-3f);
    EXPECT_NEAR(p.y, 18.0f, 1e-3f);
}

// Along a ramp the point stays on the ramp: z follows the route, so it is never
// the target's floor over our own x/y (the Blackwing Lair ceiling clip,
// tp-20260828-171530-1).
TEST(DungeonClearHealRepositionTest, FallbackFollowsTheRampHeight)
{
    std::vector<G3D::Vector3> const ramp = {
        { 0.0f, 0.0f, 424.5f }, { 0.0f, 20.0f, 424.5f }, { 0.0f, 40.0f, 449.3f } };
    G3D::Vector3 const p = DungeonClearMath::PointShortOfPathEnd(ramp, 5.0f);
    EXPECT_GT(p.z, 424.5f);
    EXPECT_LT(p.z, 449.3f);
    EXPECT_GT(p.y, 20.0f);
}

// A route no longer than the gap is already close enough: its first point (the
// bot), so the caller issues nothing. Empty and zero-length inputs stay finite.
TEST(DungeonClearHealRepositionTest, FallbackShortOrDegenerateRoute)
{
    std::vector<G3D::Vector3> const shortPath = { { 1.0f, 2.0f, 3.0f }, { 1.0f, 5.0f, 3.0f } };
    G3D::Vector3 const a = DungeonClearMath::PointShortOfPathEnd(shortPath, 5.0f);
    EXPECT_NEAR(a.y, 2.0f, 1e-3f);

    std::vector<G3D::Vector3> const stacked = { { 4.0f, 4.0f, 4.0f }, { 4.0f, 4.0f, 4.0f } };
    G3D::Vector3 const b = DungeonClearMath::PointShortOfPathEnd(stacked, 0.0f);
    EXPECT_FALSE(std::isnan(b.x));
    EXPECT_NEAR(b.z, 4.0f, 1e-3f);

    G3D::Vector3 const c = DungeonClearMath::PointShortOfPathEnd({}, 5.0f);
    EXPECT_FALSE(std::isnan(c.x));
}

// ---------------------------------------------------------------------------
// HealLeashRegistry — the per-map camp leash (tr-20260926-192642-1).
// ---------------------------------------------------------------------------

#include "Ai/Dungeon/DungeonClear/Data/HealLeashRegistry.h"

TEST(DungeonClearHealRepositionTest, LeashOnlyOnKarazhan)
{
    EXPECT_GT(HealLeashRegistry::Radius(532), 0.0f);
    // Corridor dungeons and raids keep the unleashed reposition.
    EXPECT_EQ(HealLeashRegistry::Radius(585), 0.0f);  // Magisters' Terrace
    EXPECT_EQ(HealLeashRegistry::Radius(469), 0.0f);  // Blackwing Lair
    EXPECT_EQ(HealLeashRegistry::Radius(0), 0.0f);
}

TEST(DungeonClearHealRepositionTest, LeashKeepsHealerOffTheBanquetFloor)
{
    // Camp and healer positions from the run: the camp on the landing, and the
    // floor spots the two healers aggroed from.
    float const campX = -11012.0f, campY = -1964.2f;
    float const r = HealLeashRegistry::Radius(532);
    EXPECT_TRUE(HealLeashRegistry::WithinLeash(campX, campY, r, -11006.0f, -1960.0f));
    EXPECT_FALSE(HealLeashRegistry::WithinLeash(campX, campY, r, -10975.0f, -1970.0f));  // Zuntun
    EXPECT_FALSE(HealLeashRegistry::WithinLeash(campX, campY, r, -10983.0f, -1995.0f));  // Laihmora
    // The nearest idle floor pack must sit well outside the leash.
    EXPECT_FALSE(HealLeashRegistry::WithinLeash(campX, campY, r + 10.0f, -10972.7f, -1969.2f));
}

TEST(DungeonClearHealRepositionTest, ZeroRadiusIsUnleashed)
{
    EXPECT_TRUE(HealLeashRegistry::WithinLeash(0.0f, 0.0f, 0.0f, 500.0f, 500.0f));
}

// ---- The fallback ladder (BRD Phalanx, PHALANX-DIAG) ------------------------

using DungeonClearMath::ChooseHealRepositionMove;
using DungeonClearMath::HealRepositionMove;

// A sampled standoff always wins, leash or not (FindStandoffPoint applied it).
TEST(DungeonClearHealRepositionTest, LadderStandoffFirst)
{
    EXPECT_EQ(ChooseHealRepositionMove(true, true, false, true, true), HealRepositionMove::Standoff);
    EXPECT_EQ(ChooseHealRepositionMove(true, false, true, false, false), HealRepositionMove::Standoff);
}

// No standoff: the pathed close, inside the leash or with none, for any target.
TEST(DungeonClearHealRepositionTest, LadderPathedClose)
{
    EXPECT_EQ(ChooseHealRepositionMove(false, true, false, true, true), HealRepositionMove::PathedClose);
    EXPECT_EQ(ChooseHealRepositionMove(false, true, true, true, false), HealRepositionMove::PathedClose);
}

// A close past the camp leash still holds (the Banquet Hall walk).
TEST(DungeonClearHealRepositionTest, LadderCloseOutsideLeashHolds)
{
    EXPECT_EQ(ChooseHealRepositionMove(false, true, true, false, true), HealRepositionMove::Hold);
}

// Neither: the tank's breadcrumbs, not a hold (the Phalanx healer held 133 times
// off the bar floor while the tank died) -- unless leashed to a camp.
TEST(DungeonClearHealRepositionTest, LadderNoRouteTrailsTheTank)
{
    EXPECT_EQ(ChooseHealRepositionMove(false, false, false, false, true), HealRepositionMove::Trail);
    EXPECT_EQ(ChooseHealRepositionMove(false, false, true, false, true), HealRepositionMove::Hold);
}

// The trail leads to the tank only: an unreachable DPS keeps the old hold.
TEST(DungeonClearHealRepositionTest, LadderTrailOnlyForTheTank)
{
    EXPECT_EQ(ChooseHealRepositionMove(false, false, false, false, false), HealRepositionMove::Hold);
}

using DungeonClearMath::HealTrailWindowEnd;

// The glide stops at the first window point she can heal from (index 0 is her
// own live position, never a stop), else rides the whole window.
TEST(DungeonClearHealRepositionTest, TrailWindowStopsAtFirstHealableCrumb)
{
    std::vector<bool> const healable = { true, false, false, true, true, false };
    EXPECT_EQ(HealTrailWindowEnd(healable.size(), [&](std::size_t i) { return bool(healable[i]); }), 4u);
    EXPECT_EQ(HealTrailWindowEnd(5, [](std::size_t) { return false; }), 5u);
    EXPECT_EQ(HealTrailWindowEnd(2, [](std::size_t i) { return i == 1; }), 2u);
    EXPECT_EQ(HealTrailWindowEnd(3, [](std::size_t) { return true; }), 2u);
}

// ---- The stuck-combat breaker's five-man boss gate ---------------------------

using DcBossStandDown::HoldsFiveManBossFight;

// A live boss fighting another member holds the fight: the breaker stands down.
TEST(DungeonClearFiveManBossFightTest, BossFightingAnotherMemberHolds)
{
    EXPECT_TRUE(HoldsFiveManBossFight(true, true, true, false, true));
}

// Anything less is not a boss fight for the gate: a trash holder, a dead or idle
// boss, an evading one, or a boss whose victim is the asking bot itself (the
// phantom shape the breaker exists for) or nobody in the party.
TEST(DungeonClearFiveManBossFightTest, EveryOtherShapeLetsTheBreakerRun)
{
    EXPECT_FALSE(HoldsFiveManBossFight(false, true, true, false, true));
    EXPECT_FALSE(HoldsFiveManBossFight(true, false, true, false, true));
    EXPECT_FALSE(HoldsFiveManBossFight(true, true, false, false, true));
    EXPECT_FALSE(HoldsFiveManBossFight(true, true, true, true, true));
    EXPECT_FALSE(HoldsFiveManBossFight(true, true, true, false, false));
}

// ---- Whose victim puts the party in the boss's fight (Stockade CLEAR2) ---------

using DcBossStandDown::VictimHoldsPartyInFight;

// Another member is the fight in every mode.
TEST(DungeonClearFiveManBossFightTest, AnotherMemberAsVictimHolds)
{
    EXPECT_TRUE(VictimHoldsPartyInFight(/*inParty*/ true, /*isAsker*/ false, /*askerCounts*/ false));
    EXPECT_TRUE(VictimHoldsPartyInFight(true, false, true));
}

// Hamhock on Ushun's Raptor: the asker's pet is a party unit and not the asker's own
// body, so the breaker stands down (it force-cleared the hunter twice mid-fight).
TEST(DungeonClearFiveManBossFightTest, TheAskersPetAsVictimHolds)
{
    EXPECT_TRUE(VictimHoldsPartyInFight(/*inParty*/ true, /*isAsker*/ false, /*askerCounts*/ false));
}

// The asker's own body: the breaker's phantom shape stays (false), the whole-party
// readers (stranded-recovery, the pull rung) count it.
TEST(DungeonClearFiveManBossFightTest, TheAskerAsVictimCountsOnlyWhenAsked)
{
    EXPECT_FALSE(VictimHoldsPartyInFight(true, /*isAsker*/ true, /*askerCounts*/ false));
    EXPECT_TRUE(VictimHoldsPartyInFight(true, true, true));
}

// Nobody of the party: never a party fight.
TEST(DungeonClearFiveManBossFightTest, AnOutsiderAsVictimNeverHolds)
{
    EXPECT_FALSE(VictimHoldsPartyInFight(false, false, false));
    EXPECT_FALSE(VictimHoldsPartyInFight(false, false, true));
}

// The pull rung's question at Hamhock (tr-20261207-130817-1): the boss is in combat with
// the tank but his arena grip holds the healer. That is a boss fighting the party, so
// the first combat tick fights him in place instead of dragging to the stale camp. A
// pull-back row or a planned pull of the boss keeps its drag; an evading boss is no fight.
TEST(DungeonClearFiveManBossFightTest, ABossOnTheHealerIsFoughtInPlaceNotDragged)
{
    using DungeonClearMath::BossAggroFightsInPlace;
    bool const victimHealer = VictimHoldsPartyInFight(/*inParty*/ true, /*isAsker*/ false, /*askerCounts*/ true);
    bool const engaged = HoldsFiveManBossFight(/*isBoss*/ true, /*alive*/ true, /*inCombat*/ true,
                                               /*evading*/ false, victimHealer);
    EXPECT_TRUE(BossAggroFightsInPlace(engaged, /*planned*/ false, /*hasPullbackRow*/ false));
    EXPECT_FALSE(BossAggroFightsInPlace(engaged, /*planned*/ true, false));
    EXPECT_FALSE(BossAggroFightsInPlace(engaged, false, /*hasPullbackRow*/ true));
    bool const evading = HoldsFiveManBossFight(true, true, true, /*evading*/ true, victimHealer);
    EXPECT_FALSE(BossAggroFightsInPlace(evading, false, false));
    bool const trash = HoldsFiveManBossFight(/*isBoss*/ false, true, true, false, victimHealer);
    EXPECT_FALSE(BossAggroFightsInPlace(trash, false, false));
}

// ---- The breaker gate's objective shape (SM Last Stand, R-2-FW MJ-1) ----------

using DcBossStandDown::ObjectiveEncounterLive;

// An objective whose boss-state slot reads IN_PROGRESS is a live encounter: the
// breaker must not clear a healer's combat while the waves run.
TEST(DungeonClearFiveManBossFightTest, ObjectiveSlotInProgressHolds)
{
    EXPECT_TRUE(ObjectiveEncounterLive(true, 5, 1));  // the Last Stand: slot 5 IN_PROGRESS
    EXPECT_TRUE(ObjectiveEncounterLive(true, 0, DcBossStandDown::kEncounterInProgress));
}

// Before the start, after the end, after a wipe, with no slot, or on a BOSS row
// (bosses answer through the holder walk), the breaker keeps its normal rule.
TEST(DungeonClearFiveManBossFightTest, ObjectiveOtherwiseLetsTheBreakerRun)
{
    EXPECT_FALSE(ObjectiveEncounterLive(true, 5, 0));   // NOT_STARTED
    EXPECT_FALSE(ObjectiveEncounterLive(true, 5, 2));   // FAIL
    EXPECT_FALSE(ObjectiveEncounterLive(true, 5, 3));   // DONE
    EXPECT_FALSE(ObjectiveEncounterLive(true, 5, 4));   // SPECIAL
    EXPECT_FALSE(ObjectiveEncounterLive(true, -1, 1));  // no slot authored
    EXPECT_FALSE(ObjectiveEncounterLive(false, 5, 1));  // a Boss row
}
