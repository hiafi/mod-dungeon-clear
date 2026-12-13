/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "gtest/gtest.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "Ai/Dungeon/DungeonClear/Data/DungeonBossInfo.h"
#include "Ai/Dungeon/DungeonClear/Data/DcEventDoorRegistry.h"
#include "Ai/Dungeon/DungeonClear/Data/DungeonEventRegistry.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/BlackfathomDeepsData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonEventTables.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonRosterBuilders.h"
#include "Ai/Dungeon/DungeonClear/Overrides/BossRosterRegistry.h"
#include "Ai/Dungeon/DungeonClear/Overrides/ObjectiveHookRegistry.h"
#include "Ai/Dungeon/DungeonClear/Util/DcBreathSource.h"
#include "Ai/Dungeon/DungeonClear/Util/DcPartyWideChain.h"
#include "Ai/Dungeon/DungeonClear/Util/DcPoolExitDecision.h"
#include "Ai/Dungeon/DungeonClear/Util/DcRawPathDrive.h"

// Blackfathom Deeps (map 48): the pure kernels behind the party-wide chains
// (the raw-path cursor, the follower release rule, the fall volume, the breath
// planner and watchdog rule, the pooled-spawn resolution), the shape of the
// rework's six authored events + the roster patch, and the instance contract
// mirrored in BlackfathomDeepsData.h.

namespace
{
    constexpr uint32 BFD = 48;

    DungeonEvent const* Ev(uint32 id)
    {
        DungeonEvent const* ev = DungeonEventRegistry::Find(BFD, id);
        EXPECT_NE(ev, nullptr) << "map 48 event " << id << " is not registered";
        return ev;
    }

    std::vector<G3D::Vector3> Line()
    {
        return {G3D::Vector3(0, 0, 0), G3D::Vector3(10, 0, 0), G3D::Vector3(20, 0, 0),
                G3D::Vector3(30, 0, 0)};
    }
}

// --- DcRawPathDrive ---------------------------------------------------------

TEST(DcRawPathDrive, FirstTickIssuesFromTheCursorAndArmsTheWatch)
{
    DcProgressWatchdog w;
    auto const d = DcRawPathDrive::Step(Line(), 0, G3D::Vector3(-5, 0, 0), 3.0f, /*spline*/ false, 1000, w);
    EXPECT_EQ(d.verdict, DcRawPathDrive::Verdict::Issue);
    EXPECT_EQ(d.cursor, 0u);
    EXPECT_EQ(w.lastProgressMs, 1000u);
}

TEST(DcRawPathDrive, CursorAdvancesPastReachedPointsAndRearmsPerPoint)
{
    DcProgressWatchdog w;
    DcRawPathDrive::Step(Line(), 0, G3D::Vector3(-5, 0, 0), 3.0f, false, 1000, w);
    // Standing on point 1 (10,0,0): points 0 and 1 are consumed, the cursor
    // moves to 2, and the watchdog is re-armed for the new point.
    auto const d = DcRawPathDrive::Step(Line(), 0, G3D::Vector3(10.5f, 0, 0), 3.0f, true, 3000, w);
    EXPECT_EQ(d.cursor, 2u);
    EXPECT_EQ(d.verdict, DcRawPathDrive::Verdict::InFlight);
    EXPECT_EQ(w.lastProgressMs, 3000u);
}

TEST(DcRawPathDrive, LastPointIsNeverConsumedShortOfTheArriveRadius)
{
    DcProgressWatchdog w;
    // 2.9yd from the last point with pointReached 3 but arriveRadius 1.5: the
    // leg is NOT done and the cursor stays on the last point.
    auto const d = DcRawPathDrive::Step(Line(), 3, G3D::Vector3(27.1f, 0, 0), 1.5f, false, 1000, w);
    EXPECT_NE(d.verdict, DcRawPathDrive::Verdict::Arrived);
    EXPECT_EQ(d.cursor, 3u);
    auto const e = DcRawPathDrive::Step(Line(), 3, G3D::Vector3(29.0f, 0, 0), 1.5f, false, 1000, w);
    EXPECT_EQ(e.verdict, DcRawPathDrive::Verdict::Arrived);
}

TEST(DcRawPathDrive, ArrivedIsIdempotentFromAnyCursor)
{
    DcProgressWatchdog w;
    auto const d = DcRawPathDrive::Step(Line(), 0, G3D::Vector3(30, 0.5f, 0), 3.0f, false, 1000, w);
    EXPECT_EQ(d.verdict, DcRawPathDrive::Verdict::Arrived);
}

TEST(DcRawPathDrive, NoProgressForStuckMsIsAWedge)
{
    DcProgressWatchdog w;
    DcRawPathDrive::Step(Line(), 0, G3D::Vector3(-5, 0, 0), 3.0f, false, 1000, w);
    EXPECT_EQ(DcRawPathDrive::Step(Line(), 0, G3D::Vector3(-5, 0, 0), 3.0f, true, 6000, w).verdict,
              DcRawPathDrive::Verdict::InFlight);
    EXPECT_EQ(DcRawPathDrive::Step(Line(), 0, G3D::Vector3(-5, 0, 0), 3.0f, true, 7100, w).verdict,
              DcRawPathDrive::Verdict::Wedged);
    // Closing again (after the caller re-issued) is progress and clears the wedge.
    w.Reset();
    EXPECT_EQ(DcRawPathDrive::Step(Line(), 0, G3D::Vector3(-2, 0, 0), 3.0f, true, 7200, w).verdict,
              DcRawPathDrive::Verdict::InFlight);
}

TEST(DcRawPathDrive, FarFromTheCurrentPointIsOffLeg)
{
    DcProgressWatchdog w;
    auto const d = DcRawPathDrive::Step(Line(), 1, G3D::Vector3(10, 80, 0), 3.0f, false, 1000, w);
    EXPECT_EQ(d.verdict, DcRawPathDrive::Verdict::OffLeg);
}

TEST(DcRawPathDrive, EmptyPathIsArrived)
{
    DcProgressWatchdog w;
    EXPECT_EQ(DcRawPathDrive::Step({}, 0, G3D::Vector3(0, 0, 0), 3.0f, false, 1, w).verdict,
              DcRawPathDrive::Verdict::Arrived);
}

// --- DcChainRelease ----------------------------------------------------------

TEST(DcChainRelease, ReleaseAfterStepIsTheFirstJumpElseTheFirstRawPath)
{
    // The dive: breath gate(0), MoveTo take-off(1), Jump in(2), swim(3): a
    // follower starts once the bot ahead is PAST step 2, i.e. in the water.
    DungeonEvent const* dive = Ev(DcBlackfathomDeeps::EVENT_DIVE);
    ASSERT_NE(dive, nullptr);
    EXPECT_EQ(DcChainRelease::ReleaseAfterStep(*dive), 2u);

    // Off the rocks: the lone Jump is step 0.
    DungeonEvent const* rocks = Ev(DcBlackfathomDeeps::EVENT_ROCKS);
    ASSERT_NE(rocks, nullptr);
    EXPECT_EQ(DcChainRelease::ReleaseAfterStep(*rocks), 0u);

    DungeonEvent const* swim = Ev(1);
    ASSERT_NE(swim, nullptr);
    EXPECT_EQ(DcChainRelease::ReleaseAfterStep(*swim), 1u);
}

TEST(DcChainRelease, ThreeFollowersReleaseOneStoneApart)
{
    using namespace DcChainRelease;
    uint32 const after = 2;
    uint32 const spacing = 8000;

    // Leader not started: nobody goes.
    Ahead leader;
    EXPECT_FALSE(MayStart(leader, after, 1000, spacing));
    leader.known = true;
    EXPECT_FALSE(MayStart(leader, after, 1000, spacing));

    // Leader on the rim (step 1) / on A's hop (step 2): follower 1 waits.
    leader.startedMs = 1000;
    leader.stepIndex = 1;
    EXPECT_FALSE(MayStart(leader, after, 2000, spacing));
    leader.stepIndex = 2;
    EXPECT_FALSE(MayStart(leader, after, 3000, spacing));
    // Leader landed A, now on B's hop (step 3): follower 1 is released.
    leader.stepIndex = 3;
    EXPECT_TRUE(MayStart(leader, after, 4000, spacing));

    // Follower 2 keys on follower 1, not on the leader: still waiting while
    // follower 1 is on the rim ...
    Ahead f1;
    f1.known = true;
    f1.startedMs = 4000;
    f1.stepIndex = 1;
    EXPECT_FALSE(MayStart(f1, after, 5000, spacing));
    // ... released once it has left stone A ...
    f1.stepIndex = 3;
    EXPECT_TRUE(MayStart(f1, after, 6000, spacing));
    // ... or when it finished, or by the time-spacing fallback.
    Ahead f2;
    f2.known = true;
    f2.startedMs = 6000;
    f2.stepIndex = 1;
    EXPECT_FALSE(MayStart(f2, after, 10000, spacing));
    EXPECT_TRUE(MayStart(f2, after, 14000, spacing));
    f2.done = true;
    EXPECT_TRUE(MayStart(f2, after, 6500, spacing));
}

// --- DcFallVolume ------------------------------------------------------------
// The jump puzzle that carried the only fall volume is retired (HANDOFF s7 #16
// A); the kernel stays for any later chain, pinned on a stand-in built the same
// way (the old first-pool box and points).

namespace
{
    DungeonEvent FirstPoolChain()
    {
        return EventBuilder(1, 1, "stand-in jump chain")
            .Anchored(0)
            .Persistent()
            .PartyWide()
            .FallVolume(-366.0f, -265.0f, 0.0f, 120.0f, -57.0f, -360.27f, 34.96f, -53.09f, -314.77f, 68.71f,
                        -53.57f, /*maxFalls*/ 3)
            .MoveTo(-360.27f, 34.96f, -53.09f, 1.5f)
            .Jump(-354.35f, 35.09f, -52.12f, 1.5f)
            .MoveTo(-337.57f, 43.21f, -53.12f, 1.5f)
            .Jump(-314.77f, 68.71f, -53.57f, 2.0f)
            .Build();
    }
}

TEST(DcFallVolume, ClassifiesPoolTakeOffIslandsAndLanding)
{
    DungeonEvent const puzzle = FirstPoolChain();
    DcFallVolume const& f = puzzle.fall;
    ASSERT_TRUE(f.enabled);
    // In the pool: inside the cavern box, below the water line.
    EXPECT_TRUE(f.Contains(-300.0f, 60.0f, -59.0f));
    EXPECT_TRUE(f.Contains(-344.0f, 46.0f, -59.0f));
    EXPECT_TRUE(f.Contains(-357.1f, 33.1f, -58.1f));
    // On the take-off / an island / the landing: above the water line.
    EXPECT_FALSE(f.Contains(-360.27f, 34.96f, -53.09f));
    EXPECT_FALSE(f.Contains(-337.57f, 43.21f, -53.12f));
    EXPECT_FALSE(f.Contains(-314.77f, 68.71f, -53.57f));
    // Deep but outside the box: not a fall.
    EXPECT_FALSE(f.Contains(-400.0f, 200.0f, -66.0f));
    // Disabled volume never matches.
    DcFallVolume off;
    EXPECT_FALSE(off.Contains(-300.0f, 60.0f, -59.0f));
}

TEST(DcFallVolume, ArmedFromTheFirstHopNotOnTheApproachSwim)
{
    DungeonEvent const puzzle = FirstPoolChain();
    // Step 0 is the approach: a follower may still be swimming it, through
    // the very water the volume covers. Armed from the first jump on.
    EXPECT_FALSE(DcPartyWideChain::FallArmed(puzzle, 0));
    for (uint32 i = 1; i < puzzle.steps.size(); ++i)
        EXPECT_TRUE(DcPartyWideChain::FallArmed(puzzle, i)) << "step " << i;

    // A submerged RawPath is an approach, not a hop: never arms the volume.
    DungeonEvent swim;
    EventStep move;
    move.kind = EventStepKind::MoveTo;
    EventStep sub;
    sub.kind = EventStepKind::RawPath;
    sub.swim = true;
    swim.steps = {move, sub};
    EXPECT_FALSE(DcPartyWideChain::FallArmed(swim, 1));
    swim.steps[1].swim = false;
    EXPECT_TRUE(DcPartyWideChain::FallArmed(swim, 1));

    // The rework's dive arms nothing: no fall volume (the pool is where it goes).
    DungeonEvent const* dive = Ev(DcBlackfathomDeeps::EVENT_DIVE);
    ASSERT_NE(dive, nullptr);
    EXPECT_FALSE(dive->fall.enabled);
}

// --- DcBreathSource -----------------------------------------------------------

namespace
{
    DcBreathSource::Member Bot(bool aura = false, bool shaman = false, bool warlock = false)
    {
        DcBreathSource::Member m;
        m.isBot = true;
        m.alive = true;
        m.hasAura = aura;
        m.canCastShamanBreath = shaman;
        m.canCastWarlockBreath = warlock;
        return m;
    }
}

TEST(DcBreathSource, ShamanCoversEveryoneIncludingItself)
{
    std::vector<DcBreathSource::Member> party = {Bot(), Bot(false, true), Bot(), Bot(), Bot()};
    auto const plan = DcBreathSource::Plan(party);
    ASSERT_EQ(plan.size(), 5u);
    for (auto const& a : plan)
    {
        EXPECT_EQ(a.kind, DcBreathSource::Kind::Shaman);
        EXPECT_EQ(a.caster, 1);
    }
    EXPECT_FALSE(DcBreathSource::AllBotsCovered(plan));
}

TEST(DcBreathSource, WarlockWithoutShamanThenElixirWithNeither)
{
    std::vector<DcBreathSource::Member> party = {Bot(), Bot(false, false, true), Bot()};
    auto const plan = DcBreathSource::Plan(party);
    for (auto const& a : plan)
    {
        EXPECT_EQ(a.kind, DcBreathSource::Kind::Warlock);
        EXPECT_EQ(a.caster, 1);
    }
    std::vector<DcBreathSource::Member> none = {Bot(), Bot(), Bot()};
    for (auto const& a : DcBreathSource::Plan(none))
    {
        EXPECT_EQ(a.kind, DcBreathSource::Kind::Elixir);
        EXPECT_EQ(a.caster, -1);
    }
}

TEST(DcBreathSource, ShamanBeatsWarlockAndCoveredHumanDeadAreLeftAlone)
{
    DcBreathSource::Member human;
    human.isBot = false;
    human.alive = true;
    DcBreathSource::Member dead = Bot();
    dead.alive = false;
    std::vector<DcBreathSource::Member> party = {Bot(true), Bot(false, false, true), Bot(false, true), human, dead};
    auto const plan = DcBreathSource::Plan(party);
    EXPECT_EQ(plan[0].kind, DcBreathSource::Kind::Covered);
    EXPECT_EQ(plan[1].kind, DcBreathSource::Kind::Shaman);
    EXPECT_EQ(plan[1].caster, 2);
    EXPECT_EQ(plan[2].kind, DcBreathSource::Kind::Shaman);
    EXPECT_EQ(plan[3].kind, DcBreathSource::Kind::Human);
    EXPECT_EQ(plan[4].kind, DcBreathSource::Kind::Dead);

    std::vector<DcBreathSource::Member> covered = {Bot(true), Bot(true), human, dead};
    EXPECT_TRUE(DcBreathSource::AllBotsCovered(DcBreathSource::Plan(covered)));
}

TEST(DcBreathSource, UnderwaterVerdicts)
{
    using namespace DcBreathSource;
    // Short dips are nothing.
    EXPECT_EQ(DecideUnderwater(5000, false, false), Verdict::None);
    // 20s under with no swim leg and no fight: stranded -> rescue.
    EXPECT_EQ(DecideUnderwater(21000, false, false), Verdict::Rescue);
    // The same 20s ON a swim leg, or in combat: leave it.
    EXPECT_EQ(DecideUnderwater(21000, true, false), Verdict::None);
    EXPECT_EQ(DecideUnderwater(21000, false, true), Verdict::None);
    // 150s of the 180s timer: rescue out of combat, log only in it.
    EXPECT_EQ(DecideUnderwater(151000, true, false), Verdict::Rescue);
    EXPECT_EQ(DecideUnderwater(151000, true, true), Verdict::LogOnly);
}

// --- pooled spawns -------------------------------------------------------------

TEST(DcPooledSpawn, ResolveLiveSpawnPicksTheOneWithALiveCreatureElseTheFirst)
{
    std::vector<DcSpawnPoint> spawns = {{-622.4f, -10.4f, -22.8f}, {-455.9f, -40.0f, -32.5f},
                                        {-474.2f, -86.9f, -39.9f}};
    auto near = [](float x, float y, float) { return std::fabs(x + 455.9f) < 1.0f && std::fabs(y + 40.0f) < 1.0f; };
    EXPECT_EQ(ResolveLiveSpawn(spawns, near), 1u);
    auto none = [](float, float, float) { return false; };
    EXPECT_EQ(ResolveLiveSpawn(spawns, none), 0u);
    std::vector<DcSpawnPoint> single;
    EXPECT_EQ(ResolveLiveSpawn(single, near), 0u);
}

// --- the authored events ------------------------------------------------------

TEST(DungeonEventBlackfathom, TheJumpChainIsRetiredAndTheRocksAreLeftByOneJump)
{
    namespace B = DcBlackfathomDeeps;
    // HANDOFF s7 #16 A: the jump chain (event 6) is gone, and so are the 2026-10
    // Serra'kis legs (3, 4, 7).
    for (uint32 id : {3u, 4u, 6u, 7u})
        EXPECT_EQ(DungeonEventRegistry::Find(BFD, id), nullptr) << id;

    DungeonEvent const* ev = Ev(B::EVENT_ROCKS);
    ASSERT_NE(ev, nullptr);
    EXPECT_EQ(ev->activation, EventActivation::Anchored);
    EXPECT_EQ(ev->orderIndex, static_cast<uint32>(B::ORDER_GHAMOORA));
    EXPECT_TRUE(ev->persistent);
    EXPECT_TRUE(ev->partyWide);
    EXPECT_FALSE(ev->fall.enabled);
    ASSERT_EQ(ev->steps.size(), 1u);
    EXPECT_EQ(ev->steps[0].kind, EventStepKind::Jump);
    EXPECT_TRUE(ev->steps[0].lastMovementStep);
    // The landing is the old chain's last one, on the trunk [GPS].
    EXPECT_FLOAT_EQ(ev->steps[0].x, -314.77f);
    EXPECT_FLOAT_EQ(ev->steps[0].y, 68.71f);
    EXPECT_FLOAT_EQ(ev->steps[0].z, -53.57f);
    // Only the three rocks launch (R-1 Q8 A): the launch boxes are BM's islands.
    EXPECT_EQ(ev->steps[0].jumpFrom.size(), 3u);
}

// R-1-FW MN-4, user ruling R-1 Q8 A: a bot on a rock jumps to the trunk; a bot
// already off the rocks (on the trunk inside the 55 yd ring, or in the water)
// walks there, never a flat jump through rock.
TEST(DungeonEventBlackfathom, OnlyBotsOnTheRocksJumpTheRestWalkToTheTrunk)
{
    namespace B = DcBlackfathomDeeps;
    DungeonEvent const* ev = Ev(B::EVENT_ROCKS);
    ASSERT_NE(ev, nullptr);
    ASSERT_EQ(ev->steps.size(), 1u);
    EventStep const& jump = ev->steps[0];
    // The rock tops (-53.13): the old chain's stones and the user's hop captures.
    float const rocks[][3] = {{-354.35f, 35.09f, -53.13f}, {-341.8f, 36.7f, -52.6f},   {-337.73f, 42.63f, -53.13f},
                              {-335.21f, 49.03f, -53.13f}, {-329.72f, 49.54f, -53.13f}, {-323.25f, 49.45f, -53.13f},
                              {-315.25f, 61.75f, -53.13f}};
    for (auto const& p : rocks)
        EXPECT_TRUE(DcPartyWideChain::JumpLaunchesFrom(jump, p[0], p[1], p[2])) << p[0] << "," << p[1];
    // Off the rocks: the landing itself, the trunk round the pool inside the
    // arrive ring (the 52 yd jump the old rule flew), Baron's spot over the
    // water, a swimmer between the rocks, a bot under a rock in the water.
    float const off[][3] = {{B::ROCKS_LANDING.x, B::ROCKS_LANDING.y, B::ROCKS_LANDING.z},
                            {-314.77f, 75.0f, -53.6f},    {-290.0f, 60.0f, -53.5f},
                            {-360.0f, 60.0f, -53.5f},     {B::BARON_SPOT.x, B::BARON_SPOT.y, B::BARON_SPOT.z},
                            {-330.0f, 45.5f, -59.0f},     {-341.8f, 36.7f, -60.0f}};
    for (auto const& p : off)
        EXPECT_FALSE(DcPartyWideChain::JumpLaunchesFrom(jump, p[0], p[1], p[2])) << p[0] << "," << p[1];
    // A Jump with no launch box keeps the old rule: every bot jumps.
    EventStep plain;
    plain.kind = EventStepKind::Jump;
    EXPECT_TRUE(DcPartyWideChain::JumpLaunchesFrom(plain, -314.77f, 75.0f, -53.6f));
    // The landing is outside every box, so a bot there is never launched back.
    for (DcJumpLaunchBox const& b : jump.jumpFrom)
        EXPECT_FALSE(b.Contains(B::ROCKS_LANDING.x, B::ROCKS_LANDING.y, B::ROCKS_LANDING.z));
}

// RF-1 RF-n4: a bot that walks to the trunk (outside every launch box) after a
// short jump never counts its walk's stops as short jumps, and a walk that keeps
// stopping short in place gives the step up on its own count.
TEST(DungeonEventBlackfathom, TheTrunkWalkKeepsItsOwnStopCount)
{
    using DcPartyWideChain::WalkTick;
    using DcPartyWideChain::WalkVerdict;
    float const x = -330.0f, y = 45.5f, z = -59.0f;   // in the water by the rocks, never moving
    DcChainState st;
    st.BeginStep(1000);
    st.jumpIssuedMs = 1000;   // a jump that ended short, in the water
    st.wedges = 1;            // DriveJump counted it once
    EXPECT_EQ(WalkTick(st, 6000, 4000, 3, x, y, z), WalkVerdict::Issue);
    EXPECT_EQ(st.jumpIssuedMs, 0u);   // the walk is no jump: later stops are not short jumps
    EXPECT_EQ(st.walkIssuedMs, 6000u);
    EXPECT_EQ(st.walkStops, 0u);
    EXPECT_EQ(WalkTick(st, 9999, 4000, 3, x, y, z), WalkVerdict::Walking);   // settling
    EXPECT_EQ(WalkTick(st, 10000, 4000, 3, x, y, z), WalkVerdict::Issue);    // stop 1
    EXPECT_EQ(WalkTick(st, 14000, 4000, 3, x, y, z), WalkVerdict::Issue);    // stop 2
    EXPECT_EQ(WalkTick(st, 18000, 4000, 3, x, y, z), WalkVerdict::Stalled);  // stop 3
    EXPECT_EQ(st.walkStops, 3u);
    EXPECT_EQ(st.wedges, 1u);   // the jump wedge count never moved
    st.BeginStep(20000);
    EXPECT_EQ(st.walkIssuedMs, 0u);
    EXPECT_EQ(st.walkStops, 0u);
    // A bot that never jumped walks at once.
    EXPECT_EQ(WalkTick(st, 20000, 4000, 3, x, y, z), WalkVerdict::Issue);
}

// F-CLEAR3 (tr-20261213-051001-2): the tank walked from Baron's ridge toward
// the trunk corner, met Blindlight Murlocs on the way twice, and each time the
// pull dragged them to a camp 45 yd back and fought there. Each fight was
// charged as a walk stop, so after the second one the walk gave up 47.8 yd
// short and then re-counted that give-up every tick (3..556) until the 120 s
// stall watchdog. A walk that moved the bot, or a fight that moved it, is no
// stop; a walk given up stays given up quietly; a bot moved off that spot
// walks again.
TEST(DungeonEventBlackfathom, TheTrunkWalkCountsOnlyStopsInPlace)
{
    using DcPartyWideChain::NoteWalkMotion;
    using DcPartyWideChain::WalkTick;
    using DcPartyWideChain::WalkVerdict;
    // The chain's start, the two fights' camp and the tank's last spot.
    float const ridge[3] = {-331.2f, 40.7f, -55.6f};
    float const toward[3] = {-305.8f, 106.1f, -52.9f};
    float const camp[3] = {-351.6f, 97.5f, -43.4f};
    DcChainState st;
    st.BeginStep(1000);

    // Walk 1 from the ridge; the bot is seen walking away from it, then the
    // fight takes the tick and leaves it at the camp, not moving.
    EXPECT_EQ(WalkTick(st, 1000, 4000, 3, ridge[0], ridge[1], ridge[2]), WalkVerdict::Issue);
    NoteWalkMotion(st, toward[0], toward[1], toward[2]);
    EXPECT_TRUE(st.walkMoved);
    EXPECT_EQ(WalkTick(st, 40000, 4000, 3, camp[0], camp[1], camp[2]), WalkVerdict::Issue);
    EXPECT_EQ(st.walkStops, 0u);
    EXPECT_FALSE(st.walkMoved);   // a fresh walk from the camp
    EXPECT_FLOAT_EQ(st.walkFromX, camp[0]);

    // Walk 2 from the camp; the fight drags the tank back to the same camp: it
    // stops 0 yd from where the walk started, but it was seen walking away.
    NoteWalkMotion(st, -310.7f, 112.9f, -51.7f);
    EXPECT_EQ(WalkTick(st, 80000, 4000, 3, camp[0], camp[1], camp[2]), WalkVerdict::Issue);
    EXPECT_EQ(st.walkStops, 0u);

    // A stop with no motion seen, but the bot itself 3 yd+ off the start (a walk
    // that finished between two ticks): moved, not counted.
    EXPECT_EQ(WalkTick(st, 84000, 4000, 3, camp[0] + 4.0f, camp[1], camp[2]), WalkVerdict::Issue);
    EXPECT_EQ(st.walkStops, 0u);

    // Motion under 3 yd from the start is not a move.
    NoteWalkMotion(st, camp[0] + 4.0f + 2.9f, camp[1], camp[2]);
    EXPECT_FALSE(st.walkMoved);

    // Three walks that go nowhere: given up, once.
    float const at[3] = {camp[0] + 4.0f, camp[1], camp[2]};
    EXPECT_EQ(WalkTick(st, 88000, 4000, 3, at[0], at[1], at[2]), WalkVerdict::Issue);   // stop 1
    EXPECT_EQ(WalkTick(st, 92000, 4000, 3, at[0], at[1], at[2]), WalkVerdict::Issue);   // stop 2
    EXPECT_EQ(WalkTick(st, 96000, 4000, 3, at[0], at[1], at[2]), WalkVerdict::Stalled); // stop 3
    EXPECT_EQ(st.walkStops, 3u);
    // Re-entered every tick (the leader's stall): stays Stalled, never re-counts.
    for (uint32 t = 96100; t < 200000; t += 200)
        ASSERT_EQ(WalkTick(st, t, 4000, 3, at[0], at[1], at[2]), WalkVerdict::Stalled) << t;
    EXPECT_EQ(st.walkStops, 3u);
    EXPECT_EQ(st.walkIssuedMs, 92000u);

    // Something else moves the bot off that spot (a fight, a knockback): the
    // walk is issued again from there, with a fresh count.
    NoteWalkMotion(st, at[0] + 10.0f, at[1], at[2]);
    EXPECT_TRUE(st.walkMoved);
    EXPECT_EQ(WalkTick(st, 200000, 4000, 3, at[0] + 10.0f, at[1], at[2]), WalkVerdict::Issue);
    EXPECT_EQ(st.walkStops, 0u);
    EXPECT_EQ(st.walkIssuedMs, 200000u);
}

TEST(DungeonEventBlackfathom, TheRocksArriveRingTakesInEveryRockAndBaron)
{
    namespace B = DcBlackfathomDeeps;
    auto dist = [](B::Point const& a, float x, float y, float z)
    {
        return std::sqrt((a.x - x) * (a.x - x) + (a.y - y) * (a.y - y) + (a.z - z) * (a.z - z));
    };
    // The rocks' far ends (the old chain's points and the user's hop captures,
    // every top at -53.13) and Baron's own spot.
    float const pts[][3] = {{-354.35f, 35.09f, -53.13f}, {-337.73f, 42.63f, -53.13f}, {-335.21f, 49.03f, -53.13f},
                            {-329.72f, 49.54f, -53.13f}, {-323.25f, 49.45f, -53.13f}, {-315.25f, 61.75f, -53.13f},
                            {B::BARON_SPOT.x, B::BARON_SPOT.y, B::BARON_SPOT.z}};
    for (auto const& p : pts)
        EXPECT_LT(dist(B::ROCKS_LANDING, p[0], p[1], p[2]), B::ROCKS_ARRIVE_RADIUS) << p[0] << "," << p[1];
}

TEST(DungeonEventBlackfathom, SwimsAreMoveToThenASubmergedRawPathBothWays)
{
    namespace B = DcBlackfathomDeeps;
    for (uint32 id : {1u, 2u})
    {
        DungeonEvent const* ev = Ev(id);
        ASSERT_NE(ev, nullptr);
        EXPECT_TRUE(ev->persistent) << id;
        EXPECT_TRUE(ev->partyWide) << id;
        ASSERT_EQ(ev->steps.size(), 2u) << id;
        EXPECT_EQ(ev->steps[0].kind, EventStepKind::MoveTo) << id;
        EXPECT_EQ(ev->steps[1].kind, EventStepKind::RawPath) << id;
        EXPECT_TRUE(ev->steps[1].swim) << id;
        EXPECT_TRUE(ev->steps[1].lastMovementStep) << id;
    }
    EXPECT_EQ(Ev(1)->orderIndex, static_cast<uint32>(B::ORDER_SAREVESS));
    EXPECT_EQ(Ev(2)->orderIndex, static_cast<uint32>(B::ORDER_GELIHAST));
    // The return legs are the forward legs reversed: event 2 ends where 1 starts.
    DungeonEvent const* there = Ev(1);
    DungeonEvent const* back = Ev(2);
    ASSERT_NE(there, nullptr);
    ASSERT_NE(back, nullptr);
    EXPECT_FLOAT_EQ(back->steps[1].path.back().x, there->steps[0].x);
    EXPECT_FLOAT_EQ(there->steps[1].path.back().x, back->steps[0].x);
}

TEST(DungeonEventBlackfathom, TheDiveBreathesThenJumpsInAndSwimsTheFloorProbeIntoHisArena)
{
    namespace B = DcBlackfathomDeeps;
    DungeonEvent const* ev = Ev(B::EVENT_DIVE);
    ASSERT_NE(ev, nullptr);
    EXPECT_EQ(ev->activation, EventActivation::Anchored);
    EXPECT_EQ(ev->orderIndex, static_cast<uint32>(B::ORDER_SERRAKIS));
    EXPECT_TRUE(ev->persistent);
    EXPECT_TRUE(ev->partyWide);
    ASSERT_EQ(ev->steps.size(), 4u);
    EXPECT_EQ(ev->steps[0].kind, EventStepKind::EnsureWaterBreathing) << "DcBreathProvision live";
    EXPECT_EQ(ev->steps[1].kind, EventStepKind::MoveTo);
    EXPECT_FLOAT_EQ(ev->steps[1].z, -29.6f) << "the walkway over the Fathom Stone";
    EXPECT_EQ(ev->steps[2].kind, EventStepKind::Jump);
    EXPECT_LT(ev->steps[2].z, -31.77f) << "lands under the surface [GPS]";
    EventStep const& swim = ev->steps[3];
    EXPECT_EQ(swim.kind, EventStepKind::RawPath);
    EXPECT_TRUE(swim.swim);
    EXPECT_TRUE(swim.lastMovementStep);
    // The four probe points, each BM-B2's ArrivalSpot (1.5 yd over the user's
    // floor), appear in order; the points between are on the straight lines.
    float const probes[][3] = {{-783.96f, -70.52f, -44.51f}, {-803.39f, -110.30f, -37.83f},
                               {-799.00f, -140.62f, -38.64f}, {-780.88f, -159.45f, -46.82f}};
    size_t at = 0;
    for (size_t i = 0; i < swim.path.size() && at < 4; ++i)
        if (std::fabs(swim.path[i].x - probes[at][0]) < 0.01f && std::fabs(swim.path[i].y - probes[at][1]) < 0.01f)
        {
            EXPECT_NEAR(swim.path[i].z, probes[at][2] + 1.5f, 0.01f) << at;
            ++at;
        }
    EXPECT_EQ(at, 4u) << "every probe point is on the leg, in order";
    EXPECT_FLOAT_EQ(swim.path.front().x, probes[0][0]) << "the leg starts at the dive landing";
    for (size_t i = 0; i < swim.path.size(); ++i)
    {
        EXPECT_LT(swim.path[i].z, -31.77f - 1.0f) << "under the surface, point " << i;
        // Over the floor: the probed floors to probe 4, then the floor under his
        // patrol point 4 (-49.4 [navmesh]) on the last stretch.
        EXPECT_GT(swim.path[i].z, B::SERRAKIS_PATROL_4_FLOOR_Z) << "over the floor, point " << i;
        if (i > 0)
            EXPECT_LE((swim.path[i] - swim.path[i - 1]).length(), 12.01f) << i;
    }
    // The leg ends inside his arena (25 yd of the centroid) and that is his anchor.
    G3D::Vector3 const end = swim.path.back();
    float const dx = end.x - B::SERRAKIS_CENTROID.x;
    float const dy = end.y - B::SERRAKIS_CENTROID.y;
    EXPECT_LT(std::sqrt(dx * dx + dy * dy), B::SERRAKIS_ARENA_RADIUS);
    EXPECT_FLOAT_EQ(end.x, B::SERRAKIS_ARRIVAL.x);
    EXPECT_FLOAT_EQ(end.z, B::SERRAKIS_ARRIVAL.z);
}

// R-1-FW MN-3, user ruling R-1 Q9 A: the arrival sits ON his patrol loop. Every
// reworked boss detects at 12 yd (not 20): the probe's far end alone, 18.2 yd
// off the loop, would never see him pass.
TEST(DungeonEventBlackfathom, TheArrivalSitsOnHisPatrolLoopInsideHisDetection)
{
    namespace B = DcBlackfathomDeeps;
    EXPECT_FLOAT_EQ(B::SERRAKIS_DETECTION, 12.0f) << "_common.py BOSS_DETECTION_RANGE";
    // His DB patrol, path 274020 [DB]; the arrival is under point 4, on the
    // floor (+1.5), so he swims through the party on every lap.
    float const loop[][3] = {{-746.744f, -169.427f, -50.6239f}, {-774.67f, -188.332f, -43.1585f},
                             {-791.471f, -170.21f, -38.9471f},  {-762.794f, -157.082f, -46.5348f}};
    auto dist3 = [](B::Point const& a, float const* p)
    {
        return std::sqrt((a.x - p[0]) * (a.x - p[0]) + (a.y - p[1]) * (a.y - p[1]) + (a.z - p[2]) * (a.z - p[2]));
    };
    float nearest = 1e9f;
    for (auto const& p : loop)
        nearest = std::min(nearest, dist3(B::SERRAKIS_ARRIVAL, p));
    EXPECT_LT(nearest, 3.0f) << "on the loop: point 4 is right over it";
    EXPECT_LT(nearest + B::DIVE_ARRIVE_RADIUS, B::SERRAKIS_DETECTION) << "a bot anywhere in the arrive ring";
    EXPECT_FLOAT_EQ(B::SERRAKIS_ARRIVAL.x, loop[3][0]);
    EXPECT_FLOAT_EQ(B::SERRAKIS_ARRIVAL.y, loop[3][1]);
    EXPECT_NEAR(B::SERRAKIS_ARRIVAL.z, B::SERRAKIS_PATROL_4_FLOOR_Z + 1.5f, 0.01f) << "BM-B2 ArrivalSpot";
    EXPECT_LT(B::SERRAKIS_ARRIVAL.z, loop[3][2]) << "under his pass, on the floor";
    // The old anchor (the probe's far end) was outside his detection: the bug.
    B::Point const oldEnd = {B::DIVE_FLOOR_4.x, B::DIVE_FLOOR_4.y, B::DIVE_FLOOR_4.z + 1.5f};
    float oldNearest = 1e9f;
    for (auto const& p : loop)
        oldNearest = std::min(oldNearest, dist3(oldEnd, p));
    EXPECT_GT(oldNearest, B::SERRAKIS_DETECTION);
    // The dive's last leg reaches it from probe 4: the swim's last two points.
    DungeonEvent const* ev = Ev(B::EVENT_DIVE);
    ASSERT_NE(ev, nullptr);
    ASSERT_EQ(ev->steps.size(), 4u);
    std::vector<G3D::Vector3> const& path = ev->steps[3].path;
    bool sawProbe4 = false;
    for (G3D::Vector3 const& q : path)
        if (std::fabs(q.x - B::DIVE_FLOOR_4.x) < 0.01f && std::fabs(q.y - B::DIVE_FLOOR_4.y) < 0.01f)
            sawProbe4 = true;
    EXPECT_TRUE(sawProbe4) << "probe 4 stays on the leg";
}

TEST(DungeonEventBlackfathom, FiresClearTheHallNeverReclickAndWaitForThePortal)
{
    namespace B = DcBlackfathomDeeps;
    DungeonEvent const* ev = Ev(B::EVENT_FIRES);
    ASSERT_NE(ev, nullptr);
    EXPECT_EQ(ev->orderIndex, static_cast<uint32>(B::ORDER_AKUMAI));
    EXPECT_TRUE(ev->persistent);
    EXPECT_FALSE(ev->partyWide);
    ASSERT_EQ(ev->steps.size(), 11u);
    // A leading MoveTo latches the event started (RB-83): its ring a yard outside
    // the objective's arrive ring.
    EXPECT_EQ(ev->steps[0].kind, EventStepKind::MoveTo);
    EXPECT_FLOAT_EQ(ev->steps[0].radius, B::FIRES_ARRIVE_RADIUS + 1.0f);
    EXPECT_EQ(ev->steps[1].kind, EventStepKind::ClearRadius);
    EXPECT_GE(ev->steps[1].radius, 39.5f) << "the hall's Shadowmages and Elementalists stand 31.8 to 39.1 yd out";
    EXPECT_LE(ev->steps[1].zBand, 8.0f) << "never down into the Forgotten Pool under the hall";
    uint32 const fires[] = {21118, 21119, 21120, 21121};
    // The rework's wave copies (301920, 301921), never the static stock 4825 / 4823.
    uint32 const waves[] = {301920, 4977, 301921, 4978};
    for (int i = 0; i < 4; ++i)
    {
        EventStep const& use = ev->steps[2 + 2 * i];
        EventStep const& kill = ev->steps[3 + 2 * i];
        EXPECT_EQ(use.kind, EventStepKind::UseGameObject) << i;
        EXPECT_EQ(use.goEntry, fires[i]) << i;
        EXPECT_EQ(use.skipIfDataId, 1 + i) << "GetData(" << i + 1 << ")";
        EXPECT_EQ(use.skipIfDataValue, 3u) << "DONE";
        EXPECT_GE(use.radius, 95.0f);
        EXPECT_EQ(kill.kind, EventStepKind::KillCreature) << i;
        EXPECT_TRUE(kill.engage) << i;
        EXPECT_EQ(kill.creatureEntry, waves[i]) << i;
        EXPECT_GE(kill.radius, 86.0f) << "both spawn ends sit 43yd out";
    }
    EXPECT_EQ(ev->steps[10].kind, EventStepKind::WaitForGameObjectState);
    EXPECT_EQ(ev->steps[10].goEntry, 21117u);
    EXPECT_GE(ev->steps[10].radius, 70.0f) << "the west wave spots stand about 63 yd from the portal";
    EXPECT_EQ(ev->steps[10].wantState, 0u) << "GO_STATE_ACTIVE";
    EXPECT_TRUE(DcEventDoorRegistry::IsScriptOnly(21117));
}

namespace
{
    // A stand-in derived roster: the seven stock bosses on their DBC bits at
    // their DB spots (Sarevess at her stock spot), plus Baron when the index also
    // read S0's encounter 1170 and spawn (post-deploy).
    std::vector<DungeonBossInfo> DerivedBfd(bool withBaron)
    {
        struct Row { uint32 entry; uint32 bit; char const* name; float x, y, z; };
        std::vector<Row> rows = {
            {4887, 0, "Ghamoo-ra", -442.424f, 211.822f, -52.637f},
            {4831, 1, "Lady Sarevess", -299.917f, 413.755f, -57.123f},
            {6243, 2, "Gelihast", -412.653f, 40.919f, -48.136f},
            {12902, 3, "Lorgus Jett", -622.355f, -10.350f, -22.777f},
            {4830, 5, "Old Serra'kis", -746.744f, -169.427f, -50.624f},
            {4832, 6, "Twilight Lord Kelris", -818.832f, -155.576f, -25.792f},
            {4829, 7, "Aku'mai", -848.446f, -453.865f, -33.892f}};
        if (withBaron)
            rows.push_back({12876, 4, "Baron Aquanis", -328.73f, 43.61f, -56.11f});
        std::vector<DungeonBossInfo> base;
        for (Row const& r : rows)
        {
            DungeonBossInfo b;
            b.entry = r.entry;
            b.encounterIndex = r.bit;
            b.name = r.name;
            b.mapId = BFD;
            b.x = r.x;
            b.y = r.y;
            b.z = r.z;
            base.push_back(b);
        }
        return base;
    }
}

TEST(DungeonEventBlackfathom, RosterRunsTheRouteOrderWithEveryBossOnItsOwnBit)
{
    namespace B = DcBlackfathomDeeps;
    ASSERT_TRUE(BossRosterRegistry::HasPatch(BFD));
    struct Want { uint32 entry; uint32 bit; DungeonAnchorKind kind; uint32 key; uint32 eventId; };
    std::vector<Want> const want = {
        {12876, 4, DungeonAnchorKind::Boss, 1, 0},
        {DcRoster::OBJ(0), 0, DungeonAnchorKind::Objective, 2, 9},
        {4887, 0, DungeonAnchorKind::Boss, 2, 0},
        {DcRoster::OBJ(1), 0, DungeonAnchorKind::Objective, 3, 1},
        {4831, 1, DungeonAnchorKind::Boss, 3, 0},
        {DcRoster::OBJ(2), 0, DungeonAnchorKind::Objective, 4, 2},
        {6243, 2, DungeonAnchorKind::Boss, 4, 0},
        {12902, 3, DungeonAnchorKind::Boss, 5, 0},
        {4832, 6, DungeonAnchorKind::Boss, 6, 0},
        {DcRoster::OBJ(4), 0, DungeonAnchorKind::Objective, 7, 10},
        {4830, 5, DungeonAnchorKind::Boss, 7, 0},
        {DcRoster::OBJ(3), 0, DungeonAnchorKind::Objective, 8, 5},
        {4829, 7, DungeonAnchorKind::Boss, 8, 0},
    };
    // Pre-deploy (no Baron row) and post-deploy (Baron derived) read the same;
    // normal and heroic too (the heroic encounters keep the bits).
    for (bool withBaron : {false, true})
        for (DcDiffKey key : {DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL),
                              DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_HEROIC)})
        {
            std::vector<DungeonBossInfo> const roster = BossRosterRegistry::Apply(BFD, key, DerivedBfd(withBaron));
            ASSERT_EQ(roster.size(), want.size()) << withBaron;
            uint32 mask = 0;
            for (size_t i = 0; i < want.size(); ++i)
            {
                DungeonBossInfo const& b = roster[i];
                EXPECT_EQ(b.entry, want[i].entry) << i;
                EXPECT_EQ(b.kind, want[i].kind) << i;
                EXPECT_EQ(BossOrderKey(b), want[i].key) << i << " " << b.name;
                if (b.kind == DungeonAnchorKind::Boss)
                {
                    EXPECT_EQ(b.encounterIndex, want[i].bit) << b.name;
                    EXPECT_EQ(b.doneBossStateIndex, -1) << b.name << ": completion rides the DBC bit";
                    mask |= 1u << b.encounterIndex;
                    continue;
                }
                // Each objective runs its event, anchored on its own key, and is
                // finished by the slot of the boss it precedes.
                EXPECT_EQ(b.eventId, want[i].eventId) << b.name;
                DungeonEvent const* ev = DungeonEventRegistry::Find(BFD, b.eventId);
                ASSERT_NE(ev, nullptr) << b.name;
                EXPECT_EQ(ev->activation, EventActivation::Anchored) << b.name;
                EXPECT_EQ(ev->orderIndex, BossOrderKey(b)) << b.name;
                ASSERT_LT(i + 1, roster.size());
                EXPECT_EQ(b.doneBossStateIndex, static_cast<int32>(roster[i + 1].encounterIndex)) << b.name;
            }
            EXPECT_EQ(mask, 0xFFu) << "all eight bits, each once";
        }

    std::vector<DungeonBossInfo> const roster =
        BossRosterRegistry::Apply(BFD, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), DerivedBfd(false));
    auto find = [&roster](uint32 entry) -> DungeonBossInfo const*
    {
        for (DungeonBossInfo const& b : roster)
            if (b.entry == entry)
                return &b;
        return nullptr;
    };
    // The re-added bosses stand at the rework's spots, not the database's.
    ASSERT_NE(find(4831), nullptr);
    EXPECT_FLOAT_EQ(find(4831)->y, B::SAREVESS_SPOT.y) << "moved by the S0 rev";
    ASSERT_NE(find(4830), nullptr);
    EXPECT_FLOAT_EQ(find(4830)->z, B::SERRAKIS_ARRIVAL.z) << "on the floor under his loop, at the dive's end";
    ASSERT_NE(find(12876), nullptr);
    EXPECT_FLOAT_EQ(find(12876)->x, B::BARON_SPOT.x);
    // The derived five keep their spots (Kelris on his dais).
    ASSERT_NE(find(4832), nullptr);
    EXPECT_FLOAT_EQ(find(4832)->x, -818.832f);
    // The fires are also finished by the open portal (data 5 DONE).
    DungeonBossInfo const* fires = find(DcRoster::OBJ(B::OBJ_FIRES));
    ASSERT_NE(fires, nullptr);
    EXPECT_EQ(fires->doneInstanceDataId, 5);
    EXPECT_EQ(fires->doneInstanceDataValue, 3u);
    // The rocks objective arrives anywhere round the pool; the dive at the
    // walkway's take-off.
    DungeonBossInfo const* rocks = find(DcRoster::OBJ(B::OBJ_ROCKS));
    ASSERT_NE(rocks, nullptr);
    EXPECT_FLOAT_EQ(rocks->arriveRadius, B::ROCKS_ARRIVE_RADIUS);
    DungeonBossInfo const* dive = find(DcRoster::OBJ(B::OBJ_DIVE));
    ASSERT_NE(dive, nullptr);
    EXPECT_FLOAT_EQ(dive->z, -29.6f);
}

TEST(DungeonEventBlackfathom, TheInstanceContractMirrorsTheRework)
{
    namespace B = DcBlackfathomDeeps;
    // BlackfathomDeepsRework.h (S0): slots in DBC bit order, Baron on bit 4.
    EXPECT_EQ(B::MAP_ID, 48u);
    EXPECT_EQ(B::SLOT_GHAMOORA, 0u);
    EXPECT_EQ(B::SLOT_SAREVESS, 1u);
    EXPECT_EQ(B::SLOT_GELIHAST, 2u);
    EXPECT_EQ(B::SLOT_LORGUS, 3u);
    EXPECT_EQ(B::SLOT_BARON, 4u);
    EXPECT_EQ(B::SLOT_SERRAKIS, 5u);
    EXPECT_EQ(B::SLOT_KELRIS, 6u);
    EXPECT_EQ(B::SLOT_AKUMAI, 7u);
    EXPECT_EQ(B::BOSS_COUNT, 8u);
    EXPECT_EQ(B::DATA_FIRE_1, 1u);
    EXPECT_EQ(B::DATA_FIRE_4, 4u);
    EXPECT_EQ(B::DATA_AKUMAI_EVENT, 5u);
    EXPECT_EQ(B::NPC_WAVE_SNAPJAW, 301920u);
    EXPECT_EQ(B::NPC_WAVE_CRUSTACEAN, 301921u);
    EXPECT_EQ(B::GO_TWILIGHT_RELIQUARY, 301580u);
    EXPECT_EQ(B::LFG_NORMAL, 10u);
    EXPECT_EQ(B::LFG_HEROIC, 336u);
    // The order keys run 1..8, one per boss, in the route order.
    std::int32_t const keys[] = {B::ORDER_BARON, B::ORDER_GHAMOORA, B::ORDER_SAREVESS, B::ORDER_GELIHAST,
                                 B::ORDER_LORGUS, B::ORDER_KELRIS, B::ORDER_SERRAKIS, B::ORDER_AKUMAI};
    for (std::int32_t i = 0; i < 8; ++i)
        EXPECT_EQ(keys[i], i + 1);
}

TEST(DungeonEventBlackfathom, PoolExitStandsDownOnlyForTheDiveAndHisFight)
{
    namespace B = DcBlackfathomDeeps;
    uint32 const dive = DcRoster::OBJ(B::OBJ_DIVE);
    // Diving (the jump in or later), or waiting for him on the floor: the water
    // is where the run wants it.
    EXPECT_TRUE(B::PoolExitHeld(dive, dive, false, /*diveBegun*/ true));
    EXPECT_TRUE(B::PoolExitHeld(B::NPC_SERRAKIS, dive, false, false));
    EXPECT_TRUE(B::PoolExitHeld(B::NPC_SERRAKIS, dive, false, true));
    // He is dead: climb out whatever the next anchor says.
    EXPECT_FALSE(B::PoolExitHeld(B::NPC_SERRAKIS, dive, true, true));
    EXPECT_FALSE(B::PoolExitHeld(DcRoster::OBJ(B::OBJ_FIRES), dive, true, false));
    // A fall off the walkway on the way to Kelris (or before the run picked a
    // target): climb out.
    EXPECT_FALSE(B::PoolExitHeld(B::NPC_KELRIS, dive, false, false));
    EXPECT_FALSE(B::PoolExitHeld(B::NPC_LORGUS, dive, false, false));
    EXPECT_FALSE(B::PoolExitHeld(0u, dive, false, false));
}

// R-1-FW MJ-2: the dive objective is "next" from the moment Kelris dies, while
// the tank still walks the walkway to the take-off. A fall into the pool then
// (or a run re-enabled with the party in the water) must climb out: boss-nav
// cannot reach the walkway from the water. The hold starts at the jump in.
TEST(DungeonEventBlackfathom, PoolExitClimbsOutOfAFallBeforeTheDiveJump)
{
    namespace B = DcBlackfathomDeeps;
    uint32 const dive = DcRoster::OBJ(B::OBJ_DIVE);
    uint32 const inst = 7;
    // The step the hold starts on is the dive's jump in.
    DungeonEvent const* ev = Ev(B::EVENT_DIVE);
    ASSERT_NE(ev, nullptr);
    ASSERT_GT(ev->steps.size(), B::DIVE_JUMP_STEP);
    EXPECT_EQ(ev->steps[B::DIVE_JUMP_STEP].kind, EventStepKind::Jump);
    for (uint32 i = 0; i < B::DIVE_JUMP_STEP; ++i)
        EXPECT_NE(ev->steps[i].kind, EventStepKind::Jump) << i;
    // Not begun: no event, another event (the pool exit itself, the fires), the
    // breathing and the walk to the take-off, or a progress left by another
    // instance.
    EXPECT_FALSE(B::DiveBegun(0, 0, inst, inst));
    EXPECT_FALSE(B::DiveBegun(DcBlackfathomDeeps::EVENT_POOL_EXIT, 3, inst, inst));
    EXPECT_FALSE(B::DiveBegun(B::EVENT_FIRES, 5, inst, inst));
    EXPECT_FALSE(B::DiveBegun(B::EVENT_DIVE, 0, inst, inst));
    EXPECT_FALSE(B::DiveBegun(B::EVENT_DIVE, 1, inst, inst));
    EXPECT_FALSE(B::DiveBegun(B::EVENT_DIVE, 3, inst + 1, inst));
    // Begun: the jump, the floor swim, and a finished dive still waiting for him.
    EXPECT_TRUE(B::DiveBegun(B::EVENT_DIVE, 2, inst, inst));
    EXPECT_TRUE(B::DiveBegun(B::EVENT_DIVE, 3, inst, inst));
    EXPECT_TRUE(B::DiveBegun(B::EVENT_DIVE, 4, inst, inst));
    // The fall on the walk to the take-off: the dive is next, not begun -> out.
    EXPECT_FALSE(B::PoolExitHeld(dive, dive, false, B::DiveBegun(B::EVENT_DIVE, 1, inst, inst)));
    EXPECT_FALSE(B::PoolExitHeld(dive, dive, false, B::DiveBegun(0, 0, inst, inst)));
    // In the water after the jump: held.
    EXPECT_TRUE(B::PoolExitHeld(dive, dive, false, B::DiveBegun(B::EVENT_DIVE, 2, inst, inst)));
}

TEST(DungeonEventBlackfathom, BuilderStampsPartyWideAndLastMovementOntoSteps)
{
    DungeonEvent ev = EventBuilder(1, 1, "x")
                          .Anchored(0)
                          .Persistent()
                          .PartyWide()
                          .EnsureWaterBreathing()
                          .MoveTo(0, 0, 0, 2)
                          .RawPath({G3D::Vector3(1, 0, 0), G3D::Vector3(2, 0, 0)}, 1.5f)
                          .Swim()
                          .Jump(3, 0, 0, 1.5f)
                          .JumpSpeedZ(5.0f)
                          .UseGO(7, 10)
                          .SkipIfInstanceData(4, 3)
                          .Build();
    ASSERT_EQ(ev.steps.size(), 5u);
    EXPECT_TRUE(ev.partyWide);
    for (EventStep const& s : ev.steps)
        EXPECT_TRUE(s.partyWide);
    EXPECT_FALSE(ev.steps[1].lastMovementStep);
    EXPECT_FALSE(ev.steps[2].lastMovementStep);
    EXPECT_TRUE(ev.steps[3].lastMovementStep);
    EXPECT_FALSE(ev.steps[4].lastMovementStep);
    EXPECT_TRUE(ev.steps[2].swim);
    EXPECT_FLOAT_EQ(ev.steps[2].x, 2.0f) << "RawPath mirrors its last point into x/y/z";
    EXPECT_FLOAT_EQ(ev.steps[3].jumpSpeedZ, 5.0f);
    EXPECT_EQ(ev.steps[4].skipIfDataId, 4);
    EXPECT_EQ(ev.steps[4].skipIfDataValue, 3u);
    EXPECT_TRUE(IsMovementStepKind(EventStepKind::RawPath));
    EXPECT_TRUE(IsOffMeshStepKind(EventStepKind::Jump));
    EXPECT_FALSE(IsOffMeshStepKind(EventStepKind::MoveTo));
    EXPECT_FALSE(IsMovementStepKind(EventStepKind::EnsureWaterBreathing));
}

// --- the Forgotten Pool exit --------------------------------------------------
// Positions are the sk-20261022-002111 timeouts' own (tank parked under Kelris,
// swimming the pool) and the walkway they fell from; floors are the offline
// navmesh/VMAP reads. A bot is "in the pool" only over deep water inside it.

TEST(DcPoolExit, InPoolOnlyOverDeepWaterInsideThePool)
{
    DcPoolExit::Pool const& pool = DcBlackfathomDeeps::ForgottenPool();
    // tr-...-1026's final tank position, on the pool floor under Kelris.
    EXPECT_TRUE(DcPoolExit::InPool(pool, -808.3f, -153.0f, -36.2f, -38.4f));
    // tr-...-690's, bobbing at the surface under the walkway overhang.
    EXPECT_TRUE(DcPoolExit::InPool(pool, -818.8f, -154.5f, -29.5f, -40.0f));
    // Swimming mid-pool where it fell in.
    EXPECT_TRUE(DcPoolExit::InPool(pool, -689.9f, -55.9f, -36.6f, -37.2f));

    // The walkway's north end: ankle-deep water at the surface level.
    EXPECT_FALSE(DcPoolExit::InPool(pool, -770.1f, -14.5f, -31.3f, -31.3f));
    // Kelris's walkway: above the surface.
    EXPECT_FALSE(DcPoolExit::InPool(pool, -818.8f, -155.6f, -25.9f, -25.9f));
    // The ramp top itself (the leg's end) is out, whatever is under it.
    EXPECT_FALSE(DcPoolExit::InPool(pool, -740.39f, -2.38f, -31.28f, -40.0f));
    // Outside the box: Aku'mai's lake, and the corridor in from Lorgus.
    EXPECT_FALSE(DcPoolExit::InPool(pool, -848.4f, -453.9f, -33.9f, -50.0f));
    EXPECT_FALSE(DcPoolExit::InPool(pool, -709.7f, 28.4f, -29.8f, -40.0f));
}

TEST(DcPoolExit, LegFollowsTheFloorCorridorOffTheFloorThenUpTheRamp)
{
    DcPoolExit::Pool const& pool = DcBlackfathomDeeps::ForgottenPool();
    // pathq's floor corridor from the -1026 spot (start point first).
    std::vector<G3D::Vector3> const corridor = {
        {-808.3f, -153.0f, -38.4f}, {-801.6f, -110.7f, -37.8f}, {-768.0f, -64.0f, -44.2f},
        {-760.8f, -49.1f, -40.5f},  {-746.7f, -10.9f, -35.2f}};
    std::vector<G3D::Vector3> const leg = DcPoolExit::BuildLeg(pool, corridor);
    // Start dropped, the four corridor points, then the ramp top (the foot is
    // already the corridor's end, so it is not doubled).
    ASSERT_EQ(leg.size(), 5u);
    EXPECT_FLOAT_EQ(leg[0].x, -801.6f);
    EXPECT_FLOAT_EQ(leg[1].z, -44.2f + pool.floorLift) << "swum off the floor";
    for (G3D::Vector3 const& q : leg)
        EXPECT_LE(q.z, pool.surfaceZ) << "never above the water";
    EXPECT_EQ(leg.back(), pool.rampTop);
    // It reaches the walkway (#0) at the user's .gps.
    EXPECT_FLOAT_EQ(leg.back().x, -740.39f);
    EXPECT_FLOAT_EQ(leg.back().y, -2.38f);
}

TEST(DcPoolExit, NoCorridorStillSwimsToTheFootAndUpTheRamp)
{
    DcPoolExit::Pool const& pool = DcBlackfathomDeeps::ForgottenPool();
    std::vector<G3D::Vector3> const leg = DcPoolExit::BuildLeg(pool, {});
    ASSERT_EQ(leg.size(), 2u);
    EXPECT_FLOAT_EQ(leg[0].x, pool.rampFoot.x);
    EXPECT_EQ(leg[1], pool.rampTop);
    // A partial corridor that stops short gets the foot appended.
    std::vector<G3D::Vector3> const partial = DcPoolExit::BuildLeg(
        pool, {{-808.3f, -153.0f, -38.4f}, {-783.7f, -133.6f, -31.4f}});
    ASSERT_EQ(partial.size(), 3u);
    EXPECT_FLOAT_EQ(partial[1].x, pool.rampFoot.x);
}

TEST(DungeonEventBlackfathom, PoolExitIsARepeatableConditionalCustomHook)
{
    using namespace DcBlackfathomDeeps;
    DungeonEvent const* ev = Ev(EVENT_POOL_EXIT);
    ASSERT_NE(ev, nullptr);
    EXPECT_EQ(ev->activation, EventActivation::Conditional);
    EXPECT_TRUE(ev->condition != nullptr);
    EXPECT_TRUE(ev->repeatable) << "a second fall must re-arm it";
    EXPECT_TRUE(ev->stepsOwnMovement) << "the hook issues its own spline";
    EXPECT_FALSE(ev->drivesInCombat) << "a fight in the water is the combat engine's";
    ASSERT_EQ(ev->steps.size(), 1u);
    EXPECT_EQ(ev->steps[0].kind, EventStepKind::Custom);
    EXPECT_EQ(ev->steps[0].hookId, HOOK_POOL_EXIT);
    EXPECT_EQ(ev->steps[0].timeoutMs, POOL_EXIT_TIMEOUT_MS);
    EXPECT_TRUE(ObjectiveHookRegistry::Has(HOOK_POOL_EXIT));
    // PanelBeforeBoss on a Repeatable event is a permanent pull hold.
    EXPECT_EQ(ev->panelGatesBossEntry, 0u);
    EXPECT_EQ(ev->panelSortAfterBossEntry, NPC_LORGUS_JETT);
}
