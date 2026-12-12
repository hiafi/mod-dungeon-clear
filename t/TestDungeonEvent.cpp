/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "gtest/gtest.h"

#include <algorithm>
#include <cmath>

#include "Ai/Dungeon/DungeonClear/Data/DcEventDoorRegistry.h"
#include "Ai/Dungeon/DungeonClear/Data/DcNeverTargetRegistry.h"
#include "Ai/Dungeon/DungeonClear/Data/DungeonEventRegistry.h"
#include "Ai/Dungeon/DungeonClear/Data/FightInPlaceRegistry.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DireMaulData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonEventTables.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/RazorfenKraulData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/StockadeData.h"
#include "Ai/Dungeon/DungeonClear/Overrides/BossRosterRegistry.h"
#include "Ai/Dungeon/DungeonClear/Overrides/ObjectiveHookRegistry.h"
#include "Ai/Dungeon/DungeonClear/Util/DungeonEventExecutor.h"
#include "Ai/Dungeon/DungeonClear/Util/DcBrdHurleyWakeDecision.h"
#include "Ai/Dungeon/DungeonClear/Util/DcBrdVaultDecision.h"
#include "Ai/Dungeon/DungeonClear/Util/DcLyceumCloseUpDecision.h"
#include "Ai/Dungeon/DungeonClear/Util/DcPackLeashDecision.h"

namespace
{
    DungeonEventProgress Prog(uint32 eventId, uint32 stepIndex = 0, uint32 stepStartMs = 0)
    {
        DungeonEventProgress p;
        p.eventId = eventId;
        p.stepIndex = stepIndex;
        p.stepStartMs = stepStartMs;
        // Drive stamps progressMs on activation and on every high-water step
        // advance; baseline it to the step start so the forward-progress watchdog
        // isn't spuriously charged for time before the scenario under test began.
        p.maxStepIndex = stepIndex;
        p.progressMs = stepStartMs;
        return p;
    }
}

// --- EventBuilder ---------------------------------------------------------

TEST(EventBuilderTest, BuildsTypedStepsInOrder)
{
    DungeonEvent e = EventBuilder(5, 9, "x")
                         .Anchored(7)
                         .MoveTo(1.0f, 2.0f, 3.0f, 7.0f)
                         .UseGO(100, 12.0f)
                         .WaitForGOState(100, 1, 8000)
                         .Build();

    ASSERT_EQ(e.steps.size(), 3u);
    EXPECT_EQ(e.mapId, 5u);
    EXPECT_EQ(e.id, 9u);
    EXPECT_EQ(e.orderIndex, 7u);
    EXPECT_TRUE(e.required);
    EXPECT_EQ(e.activation, EventActivation::Anchored);

    EXPECT_EQ(e.steps[0].kind, EventStepKind::MoveTo);
    EXPECT_FLOAT_EQ(e.steps[0].radius, 7.0f);
    EXPECT_FLOAT_EQ(e.steps[0].x, 1.0f);

    EXPECT_EQ(e.steps[1].kind, EventStepKind::UseGameObject);
    EXPECT_EQ(e.steps[1].goEntry, 100u);
    EXPECT_FLOAT_EQ(e.steps[1].radius, 12.0f);

    EXPECT_EQ(e.steps[2].kind, EventStepKind::WaitForGameObjectState);
    EXPECT_EQ(e.steps[2].wantState, 1u);
    EXPECT_EQ(e.steps[2].timeoutMs, 8000u);
}

TEST(EventBuilderTest, ReportUseIsOptInAndTagsOnlyTheStepItFollows)
{
    // GameObject::Use() and the report-use opcode are not interchangeable: Use()
    // hands the script GossipHello(player, FALSE), and a GameObjectAI that keys
    // its work off that flag does nothing (BWL's Chromaggus lever does worse —
    // it marks itself spent without opening the cage). So the executor has to be
    // told which delivery a step wants, and the default must stay Use().
    DungeonEvent e = EventBuilder(469, 99, "two levers")
                         .Anchored(1)
                         .UseGO(179148, 80.0f)
                         .ReportUse()
                         .UseGO(100, 10.0f)
                         .Build();

    ASSERT_EQ(e.steps.size(), 2u);
    EXPECT_TRUE(e.steps[0].reportUse);
    EXPECT_FALSE(e.steps[1].reportUse)
        << "the modifier tags the LAST step at the time it is chained, not the event";
}

TEST(EventBuilderTest, JumpStepCarriesLandingAndRadius)
{
    // A drop-down event: walk onto the lip, then jump the off-mesh gap onto the
    // landing shelf (Wailing Caverns → Lord Serpentis).
    DungeonEvent e = EventBuilder(43, 1, "Drop to Lord Serpentis")
                         .Anchored(3)
                         .MoveTo(-100.0f, 10.0f, -20.0f, 3.0f)
                         .Jump(-120.0f, -24.0f, -28.0f, 5.0f)
                         .Build();

    ASSERT_EQ(e.steps.size(), 2u);
    EXPECT_EQ(e.steps[0].kind, EventStepKind::MoveTo);

    EventStep const& j = e.steps[1];
    EXPECT_EQ(j.kind, EventStepKind::Jump);
    EXPECT_FLOAT_EQ(j.x, -120.0f);
    EXPECT_FLOAT_EQ(j.y, -24.0f);
    EXPECT_FLOAT_EQ(j.z, -28.0f);
    EXPECT_FLOAT_EQ(j.radius, 5.0f);
}

TEST(EventBuilderTest, JumpStepDefaultRadius)
{
    DungeonEvent e = EventBuilder(43, 2, "j").Jump(1.0f, 2.0f, 3.0f).Build();
    ASSERT_EQ(e.steps.size(), 1u);
    EXPECT_EQ(e.steps[0].kind, EventStepKind::Jump);
    EXPECT_FLOAT_EQ(e.steps[0].radius, 4.0f);
}

TEST(EventBuilderTest, OptionalAndConditionalFlags)
{
    DungeonEvent e = EventBuilder(1, 1, "c").Conditional([](Player*, AiObjectContext*) { return false; }).Wait(500).Optional().Build();
    EXPECT_EQ(e.activation, EventActivation::Conditional);
    EXPECT_TRUE(static_cast<bool>(e.condition));
    EXPECT_FALSE(e.required);
    ASSERT_EQ(e.steps.size(), 1u);
    EXPECT_EQ(e.steps[0].kind, EventStepKind::Wait);
    EXPECT_EQ(e.steps[0].durationMs, 500u);
}

TEST(EventBuilderTest, EscortCreatureCarriesEscorteeAndCompletionGate)
{
    DungeonEvent e = EventBuilder(43, 2, "Escort the Disciple of Naralex")
                         .EscortCreature(/*escortee*/ 3678, /*startGossipOption*/ 0,
                                         /*doneEntry*/ 3654, /*doneBit*/ 7)
                         .Build();
    ASSERT_EQ(e.steps.size(), 1u);
    EventStep const& s = e.steps[0];
    EXPECT_EQ(s.kind, EventStepKind::EscortCreature);
    EXPECT_EQ(s.creatureEntry, 3678u);   // escortee
    EXPECT_EQ(s.gossipOption, 0);        // start option
    EXPECT_EQ(s.escortDoneEntry, 3654u); // Mutanus
    EXPECT_EQ(s.escortDoneBit, 7);       // his DungeonEncounter bit
    // Defaults applied.
    EXPECT_FLOAT_EQ(s.escortStandoff, 5.0f);
    EXPECT_FLOAT_EQ(s.escortThreatRadius, 18.0f);
    EXPECT_FLOAT_EQ(s.zBand, 20.0f);
    EXPECT_FLOAT_EQ(s.radius, 80.0f);
}

// --- DungeonEventExecutor::Advance (pure) ---------------------------------

TEST(DungeonEventAdvance, EmptyEventCompletes)
{
    DungeonEvent ev = EventBuilder(0, 1, "e").Build();
    DungeonEventProgress p = Prog(1);
    EXPECT_EQ(DungeonEventExecutor::Advance(ev, p, StepResult::Running, 1000, 30000),
              EventDriveOutcome::Completed);
}

TEST(DungeonEventAdvance, DoneWalksThroughStepsThenCompletes)
{
    DungeonEvent ev = EventBuilder(0, 1, "e").Wait(1000).Wait(1000).Build();
    DungeonEventProgress p = Prog(1, 0, 0);

    // First step Done -> still running, cursor advanced and step clock re-stamped.
    EXPECT_EQ(DungeonEventExecutor::Advance(ev, p, StepResult::Done, 500, 30000),
              EventDriveOutcome::Running);
    EXPECT_EQ(p.stepIndex, 1u);
    EXPECT_EQ(p.stepStartMs, 500u);

    // Last step Done -> whole event complete.
    EXPECT_EQ(DungeonEventExecutor::Advance(ev, p, StepResult::Done, 800, 30000),
              EventDriveOutcome::Completed);
    EXPECT_EQ(p.stepIndex, 2u);
}

TEST(DungeonEventAdvance, RunningHoldsBeforeTimeout)
{
    DungeonEvent ev = EventBuilder(0, 1, "e").WaitForSpawn(5, true, 5000).Build();
    DungeonEventProgress p = Prog(1, 0, 1000);
    EXPECT_EQ(DungeonEventExecutor::Advance(ev, p, StepResult::Running, 3000, 30000),
              EventDriveOutcome::Running);  // elapsed 2000 < 5000
    EXPECT_EQ(p.stepIndex, 0u);
}

TEST(DungeonEventAdvance, RunningTimesOutRequiredStallsOptionalSkips)
{
    DungeonEvent req = EventBuilder(0, 1, "e").WaitForSpawn(5, true, 5000).Build();
    DungeonEventProgress p1 = Prog(1, 0, 1000);
    EXPECT_EQ(DungeonEventExecutor::Advance(req, p1, StepResult::Running, 7000, 30000),
              EventDriveOutcome::Stalled);  // elapsed 6000 >= 5000

    DungeonEvent opt = EventBuilder(0, 1, "e").WaitForSpawn(5, true, 5000).Optional().Build();
    DungeonEventProgress p2 = Prog(1, 0, 1000);
    EXPECT_EQ(DungeonEventExecutor::Advance(opt, p2, StepResult::Running, 7000, 30000),
              EventDriveOutcome::Skipped);
}

TEST(DungeonEventAdvance, DefaultTimeoutUsedWhenStepHasNone)
{
    DungeonEvent ev = EventBuilder(0, 1, "e").Wait(1000).Build();  // step timeoutMs 0
    DungeonEventProgress p = Prog(1, 0, 0);
    EXPECT_EQ(DungeonEventExecutor::Advance(ev, p, StepResult::Running, 2000, 3000),
              EventDriveOutcome::Running);  // 2000 < default 3000
    EXPECT_EQ(DungeonEventExecutor::Advance(ev, p, StepResult::Running, 4000, 3000),
              EventDriveOutcome::Stalled);  // 4000 >= default 3000
}

TEST(DungeonEventAdvance, EscortCreatureNeverTimesOut)
{
    // The escort's own dead-air watchdog owns liveness; Advance must NOT escalate
    // a long-Running EscortCreature step to Failed even far past any timeout (else
    // it would fire during the Disciple's 32.5s banish / the long ritual hold).
    DungeonEvent ev = EventBuilder(43, 2, "e")
                          .EscortCreature(3678, 0, 3654, 7)
                          .Build();
    DungeonEventProgress p = Prog(2, 0, 0);
    EXPECT_EQ(DungeonEventExecutor::Advance(ev, p, StepResult::Running, 10u * 60u * 1000u, 30000),
              EventDriveOutcome::Running);
    EXPECT_EQ(p.stepIndex, 0u);  // still on the escort step
}

TEST(DungeonEventAdvance, RewindLoopReDoningStepZeroIsCaughtByForwardProgress)
{
    // Regression: Steamvault's "Open the Main Chambers Door" wedged for a whole
    // run with no stall and no log. The stale-gap rewind fired every tick (the
    // tank's out-of-combat AI tick is slower than the old flat 1s threshold), so
    // each Drive re-ran the already-satisfied leading MoveTo, which reports Done
    // and re-stamps stepStartMs. The per-step timeout could therefore never
    // accumulate, the UseGO step was never reached, and the event returned Running
    // forever. The high-water step index is the clock the rewind can't forge.
    DungeonEvent ev = EventBuilder(545, 1, "Open the Main Chambers Door")
                          .MoveTo(1.0f, 2.0f, 3.0f, 6.0f)
                          .UseGO(184126, 14.0f)
                          .Wait(6000)
                          .Build();

    DungeonEventProgress p = Prog(1, 0, 0);
    uint32 now = 0;

    // Simulate the loop: rewind to step 0, MoveTo reports Done, step -> 1, repeat.
    // The first Done is genuine forward progress (0 -> 1) and stamps progressMs;
    // every later one is not.
    for (int i = 0; i < 100; ++i)
    {
        now += 2000;  // a tick slower than the old 1s gap threshold
        p.stepIndex = 0;
        p.stepStartMs = now;  // what the rewind used to do
        EventDriveOutcome const out =
            DungeonEventExecutor::Advance(ev, p, StepResult::Done, now, 30000);
        if (out == EventDriveOutcome::Stalled)
            return;  // escalated as it should
    }
    FAIL() << "rewind loop never escalated: the event would run Running forever";
}

TEST(DungeonEventAdvance, ForwardProgressWatchdogDoesNotFireWhileStepsAdvance)
{
    // The watchdog must only catch a wedge. An event whose steps keep advancing —
    // even slowly, well past a single step timeout in total — is healthy.
    DungeonEvent ev = EventBuilder(545, 2, "e")
                          .MoveTo(0.0f, 0.0f, 0.0f, 5.0f)
                          .MoveTo(1.0f, 0.0f, 0.0f, 5.0f)
                          .MoveTo(2.0f, 0.0f, 0.0f, 5.0f)
                          .Wait(1000)
                          .Build();
    DungeonEventProgress p = Prog(2, 0, 0);

    uint32 now = 0;
    for (int i = 0; i < 3; ++i)
    {
        now += 25000;  // each step takes most of, but not all of, its timeout
        EXPECT_EQ(DungeonEventExecutor::Advance(ev, p, StepResult::Done, now, 30000),
                  EventDriveOutcome::Running);
    }
    now += 25000;
    EXPECT_EQ(DungeonEventExecutor::Advance(ev, p, StepResult::Done, now, 30000),
              EventDriveOutcome::Completed);
}

TEST(DungeonEventAdvance, ForwardProgressWatchdogSpareEscortCreature)
{
    // EscortCreature owns its own liveness (see EscortCreatureNeverTimesOut); the
    // forward-progress watchdog must respect that exemption too, or a long escort
    // that legitimately sits on one step would be failed at 3x the step timeout.
    DungeonEvent ev = EventBuilder(43, 3, "e")
                          .EscortCreature(3678, 0, 3654, 7)
                          .Build();
    DungeonEventProgress p = Prog(3, 0, 0);
    EXPECT_EQ(DungeonEventExecutor::Advance(ev, p, StepResult::Running, 10u * 60u * 1000u, 30000),
              EventDriveOutcome::Running);
}

TEST(DungeonEventAdvance, BlockedAlwaysStallsEvenWhenOptional)
{
    // Blocked means "needs the human", distinct from Failed — an optional event
    // does NOT silently skip a hard block.
    DungeonEvent ev = EventBuilder(0, 1, "e").Custom(1).Optional().Build();
    DungeonEventProgress p = Prog(1);
    EXPECT_EQ(DungeonEventExecutor::Advance(ev, p, StepResult::Blocked, 0, 30000),
              EventDriveOutcome::Stalled);
}

TEST(DungeonEventAdvance, FailedRequiredStallsOptionalSkips)
{
    DungeonEvent req = EventBuilder(0, 1, "e").Wait(1).Build();
    DungeonEventProgress p1 = Prog(1);
    EXPECT_EQ(DungeonEventExecutor::Advance(req, p1, StepResult::Failed, 0, 30000),
              EventDriveOutcome::Stalled);

    DungeonEvent opt = EventBuilder(0, 1, "e").Wait(1).Optional().Build();
    DungeonEventProgress p2 = Prog(1);
    EXPECT_EQ(DungeonEventExecutor::Advance(opt, p2, StepResult::Failed, 0, 30000),
              EventDriveOutcome::Skipped);
}

// --- DungeonEventRegistry (shipped table) ---------------------------------

TEST(DungeonEventRegistryTest, FindAndHasEvents)
{
    EXPECT_NE(DungeonEventRegistry::Find(109, 1), nullptr);  // Sunken Temple forcefield
    EXPECT_NE(DungeonEventRegistry::Find(209, 1), nullptr);  // ZulFarrak Pyramid
    EXPECT_NE(DungeonEventRegistry::Find(209, 2), nullptr);  // ZulFarrak pool
    EXPECT_NE(DungeonEventRegistry::Find(230, 1), nullptr);  // BRD Ring of Law
    EXPECT_NE(DungeonEventRegistry::Find(109, 11), nullptr);  // ST Atal'alarion
    EXPECT_EQ(DungeonEventRegistry::Find(109, 99), nullptr);  // no such event
    EXPECT_EQ(DungeonEventRegistry::Find(0, 1), nullptr);    // no such map
    EXPECT_EQ(DungeonEventRegistry::Find(109, 0), nullptr);  // id 0 is "none"

    EXPECT_TRUE(DungeonEventRegistry::HasEvents(109));
    EXPECT_TRUE(DungeonEventRegistry::HasEvents(209));
    EXPECT_TRUE(DungeonEventRegistry::HasEvents(90));   // Gnomeregan
    EXPECT_TRUE(DungeonEventRegistry::HasEvents(34));   // The Stockade: room gate, Bazil's arrival
    EXPECT_FALSE(DungeonEventRegistry::HasEvents(1));   // a map with no dungeon
}

// Sunken Temple GATE 1: the forcefield is dropped via SIX Anchored ring-anchor
// events (ids 1/12/13/14/15/16), one per Atal'ai defender, each engage-killing
// exactly ONE defender. Anchored (not conditional) because each defender sits on
// its own balcony only boss-nav's LongRangePathfinder can reach — a raw MoveTo
// walks the tank to the wrong floor-level room. Pairing two per anchor skipped
// the second (far) defender, the reported bug. The kill step has a generous
// per-step timeout (mini-boss walk + fight).
TEST(DungeonEventRegistryTest, SunkenTempleForcefieldRingAnchors)
{
    struct Anchor { uint32 id; uint32 defender; };
    for (Anchor const& a : { Anchor{1, 5717},    // Mijan
                             Anchor{12, 5716},   // Zul'Lor
                             Anchor{13, 5712},   // Zolo
                             Anchor{14, 5713},   // Gasher
                             Anchor{15, 5714},   // Loro
                             Anchor{16, 5715} }) // Hukku
    {
        DungeonEvent const* e = DungeonEventRegistry::Find(109, a.id);
        ASSERT_NE(e, nullptr);
        EXPECT_EQ(e->activation, EventActivation::Anchored);
        EXPECT_TRUE(e->required);
        ASSERT_EQ(e->steps.size(), 1u);
        EXPECT_EQ(e->steps[0].kind, EventStepKind::KillCreature);
        EXPECT_TRUE(e->steps[0].engage);
        EXPECT_EQ(e->steps[0].creatureEntry, a.defender);
        EXPECT_EQ(e->steps[0].timeoutMs, 120000u);
    }
}

// Sunken Temple GATE 2: events 2-7 are the six statue clicks, one Anchored
// (Optional) UseGO each, in entry/click order 148830..148835.
TEST(DungeonEventRegistryTest, SunkenTempleStatueClicks)
{
    uint32 const statues[6] = {148830, 148831, 148832, 148833, 148834, 148835};
    for (uint32 i = 0; i < 6; ++i)
    {
        DungeonEvent const* e = DungeonEventRegistry::Find(109, 2 + i);
        ASSERT_NE(e, nullptr);
        EXPECT_EQ(e->activation, EventActivation::Anchored);
        EXPECT_FALSE(e->required);  // optional pit wing
        ASSERT_EQ(e->steps.size(), 1u);
        EXPECT_EQ(e->steps[0].kind, EventStepKind::UseGameObject);
        EXPECT_EQ(e->steps[0].goEntry, statues[i]);
    }
}

// Sunken Temple GATE 3 + reordered bosses: the summon (8), Avatar (9),
// Weaver & Dreamscythe (10), and Atal'alarion (11) events.
TEST(DungeonEventRegistryTest, SunkenTempleIdolAvatarAndReorderedBosses)
{
    // Event 8 — Awaken the Soulflayer (optional pit-wing beat 1). The encounter
    // starts only by USING the Egg of Hakkar (10465) at the Sanctum centre — the
    // idol click is a QUESTGIVER no-op and a bare spell cast is rejected. The egg
    // summon FAILS unless used from dead centre and the objective arrive radius
    // lets boss-nav park the tank short, so a tight MoveTo precedes the UseItem to
    // walk the tank precisely to centre first (egg-positioning fix 2026-06-15).
    DungeonEvent const* idol = DungeonEventRegistry::Find(109, 8);
    ASSERT_NE(idol, nullptr);
    EXPECT_EQ(idol->activation, EventActivation::Anchored);
    EXPECT_FALSE(idol->required);
    ASSERT_EQ(idol->steps.size(), 2u);
    EXPECT_EQ(idol->steps[0].kind, EventStepKind::MoveTo);
    EXPECT_EQ(idol->steps[1].kind, EventStepKind::UseItem);
    EXPECT_EQ(idol->steps[1].itemId, 10465u);

    // Event 9 — the Avatar fight: Persistent + Optional. The summon cast spawns
    // the Shade of Hakkar, which transforms into the Avatar (8443) ON ITS OWN
    // once the Nightmare Suppressors drive its counter to 25 (~79s). The bots
    // must NOT engage the suppressors (combat stops their counter tick), so the
    // event has NO channeler pre-kill steps — it only waits for the Avatar to
    // manifest, then kills it.
    DungeonEvent const* avatar = DungeonEventRegistry::Find(109, 9);
    ASSERT_NE(avatar, nullptr);
    EXPECT_EQ(avatar->activation, EventActivation::Anchored);
    EXPECT_TRUE(avatar->persistent);
    EXPECT_FALSE(avatar->required);
    ASSERT_EQ(avatar->steps.size(), 2u);
    EXPECT_EQ(avatar->steps[0].kind, EventStepKind::WaitForSpawn);
    EXPECT_EQ(avatar->steps[0].creatureEntry, 8443u);  // Avatar of Hakkar
    EXPECT_GE(avatar->steps[0].timeoutMs, 120000u);    // long enough to manifest
    EXPECT_EQ(avatar->steps[1].kind, EventStepKind::KillCreature);
    EXPECT_EQ(avatar->steps[1].creatureEntry, 8443u);  // Avatar
    EXPECT_TRUE(avatar->steps[1].engage);

    // Event 10 — Weaver & Dreamscythe (required spine, Persistent), both engaged.
    DungeonEvent const* wd = DungeonEventRegistry::Find(109, 10);
    ASSERT_NE(wd, nullptr);
    EXPECT_TRUE(wd->persistent);
    EXPECT_TRUE(wd->required);
    ASSERT_EQ(wd->steps.size(), 2u);
    EXPECT_EQ(wd->steps[0].creatureEntry, 5720u);  // Weaver
    EXPECT_TRUE(wd->steps[0].engage);
    EXPECT_EQ(wd->steps[1].creatureEntry, 5721u);  // Dreamscythe
    EXPECT_TRUE(wd->steps[1].engage);

    // Event 11 — Atal'alarion (optional pit wing, Persistent), engaged.
    DungeonEvent const* atal = DungeonEventRegistry::Find(109, 11);
    ASSERT_NE(atal, nullptr);
    EXPECT_TRUE(atal->persistent);
    EXPECT_FALSE(atal->required);
    ASSERT_EQ(atal->steps.size(), 1u);
    EXPECT_EQ(atal->steps[0].kind, EventStepKind::KillCreature);
    EXPECT_EQ(atal->steps[0].creatureEntry, 8580u);
    EXPECT_TRUE(atal->steps[0].engage);
}

// Event 17 — central-circle PRE-CLEAR (before Jammal'an): a ClearRadius step, a
// position-based area sweep, on a Persistent + Optional objective. Cleared
// before Weaver/Dreamscythe un-phase and circle the floor.
TEST(DungeonEventRegistryTest, SunkenTempleCentralCirclePreClear)
{
    DungeonEvent const* circle = DungeonEventRegistry::Find(109, 17);
    ASSERT_NE(circle, nullptr);
    EXPECT_EQ(circle->activation, EventActivation::Anchored);
    EXPECT_TRUE(circle->persistent);
    EXPECT_FALSE(circle->required);
    ASSERT_EQ(circle->steps.size(), 1u);
    EXPECT_EQ(circle->steps[0].kind, EventStepKind::ClearRadius);
    EXPECT_TRUE(circle->steps[0].engage);          // driving action seeks & fights
    EXPECT_GT(circle->steps[0].radius, 0.0f);
    EXPECT_GT(circle->steps[0].zBand, 0.0f);       // floor band set
}

// The ClearRadius builder packs the centre, radius and floor z-band, and marks
// the step engage-driven (the objective action walks the tank in to fight).
TEST(DungeonEventBuilderTest, ClearRadiusStep)
{
    DungeonEvent e = EventBuilder(1, 1, "e")
                         .ClearRadius(10.0f, 20.0f, 30.0f, 55.0f, /*zBand*/ 18.0f)
                         .Build();
    ASSERT_EQ(e.steps.size(), 1u);
    EXPECT_EQ(e.steps[0].kind, EventStepKind::ClearRadius);
    EXPECT_FLOAT_EQ(e.steps[0].x, 10.0f);
    EXPECT_FLOAT_EQ(e.steps[0].y, 20.0f);
    EXPECT_FLOAT_EQ(e.steps[0].z, 30.0f);
    EXPECT_FLOAT_EQ(e.steps[0].radius, 55.0f);
    EXPECT_FLOAT_EQ(e.steps[0].zBand, 18.0f);
    EXPECT_TRUE(e.steps[0].engage);
}

// --- Zul'Farrak (209), the rework (ZulFarrakEvents.cpp) --------------------

// The Pyramid (event 1, the top): pull the Executioner, open a cage only after
// he is dead, then hold the LANDING until the instance's stage data reads the
// Altar. The old ramp hold (1886, 1250, 30) is inside the barrel lane, and the
// stock phase gate (DATA_PYRAMID 7) is gone.
TEST(DungeonEventRegistryTest, ZulFarrakPyramidEventShape)
{
    namespace Z = DcZulFarrak;
    DungeonEvent const* e = DungeonEventRegistry::Find(209, Z::EVENT_PYRAMID);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    EXPECT_TRUE(e->persistent);
    EXPECT_TRUE(e->required);

    ASSERT_EQ(e->steps.size(), 3u);
    EXPECT_EQ(e->steps[0].kind, EventStepKind::KillCreature);
    EXPECT_EQ(e->steps[0].creatureEntry, 7274u);  // the Executioner, before any cage
    EXPECT_TRUE(e->steps[0].engage);
    EXPECT_EQ(e->steps[1].kind, EventStepKind::UseGameObject);
    EXPECT_EQ(e->steps[1].goEntry, 141073u);

    EventStep const& hold = e->steps[2];
    EXPECT_EQ(hold.kind, EventStepKind::MoveTo);
    EXPECT_EQ(hold.instanceDataId, 20);   // DATA_PYRAMID_STAGE
    EXPECT_EQ(hold.instanceDataMin, 3u);  // the Altar in play
    EXPECT_NEAR(hold.x, 1885.8f, 0.01f);
    EXPECT_NEAR(hold.y, 1271.2f, 0.01f);
    EXPECT_NEAR(hold.z, 42.0f, 0.01f);
    // Inside the instance's landing disc (r 10), where a living player restarts
    // a wiped Stair after 10s; above the lane's lip (y 1259).
    EXPECT_LE(hold.radius + 3.0f, Z::LANDING_INSTANCE_RADIUS);
    EXPECT_GT(hold.y - hold.radius, 1259.0f);
    EXPECT_GE(hold.timeoutMs, 600000u);
}

// The Altar (event 7): wait for Nekrum or Sezz'ziz to exist (they spawn idle 5s
// after the Stair is won; a kill step run before that completes on nothing),
// kill both, hold until the stage reads won, and rewind when a stage 3 wipe has
// put them back idle.
TEST(DungeonEventRegistryTest, ZulFarrakAltarEventShape)
{
    namespace Z = DcZulFarrak;
    DungeonEvent const* e = DungeonEventRegistry::Find(209, Z::EVENT_ALTAR);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    EXPECT_TRUE(e->persistent);
    ASSERT_EQ(e->steps.size(), 4u);
    EXPECT_EQ(e->steps[0].kind, EventStepKind::Custom);
    EXPECT_EQ(e->steps[0].hookId, Z::HOOK_ALTAR_READY);
    EXPECT_EQ(e->steps[1].creatureEntry, 7796u);  // Nekrum
    EXPECT_TRUE(e->steps[1].engage);
    EXPECT_EQ(e->steps[2].creatureEntry, 7275u);  // Sezz'ziz
    EXPECT_TRUE(e->steps[2].engage);
    EXPECT_EQ(e->steps[3].kind, EventStepKind::MoveTo);
    EXPECT_EQ(e->steps[3].instanceDataId, 20);
    EXPECT_EQ(e->steps[3].instanceDataMin, 4u);
    EXPECT_EQ(e->steps[3].hookId, Z::HOOK_ALTAR_REARM);
    for (uint32 hook : { Z::HOOK_ALTAR_READY, Z::HOOK_ALTAR_REARM })
        EXPECT_TRUE(ObjectiveHookRegistry::Has(hook)) << hook;
}

// Bly's crew (event 8): gossip option 0 (the betrayal: the Test is option 1 and
// never resolves to 0), then the crew slot, then the End Door. The fight's end is
// slot 6 DONE, not a kill of Bly: on heroic the fallen bodies die together with
// the last one, whatever the order.
TEST(DungeonEventRegistryTest, ZulFarrakCrewEventShape)
{
    namespace Z = DcZulFarrak;
    DungeonEvent const* e = DungeonEventRegistry::Find(209, Z::EVENT_CREW);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    EXPECT_TRUE(e->persistent);
    EXPECT_TRUE(e->required);
    ASSERT_EQ(e->steps.size(), 4u);

    EXPECT_EQ(e->steps[0].kind, EventStepKind::Gossip);
    EXPECT_EQ(e->steps[0].creatureEntry, 7604u);  // Bly
    EXPECT_EQ(e->steps[0].gossipOption, 0);        // the betrayal
    EXPECT_TRUE(e->steps[0].waitForStill);
    EXPECT_FALSE(e->steps[0].skipIfMissing);

    // Hold until the fight is on (stock lines first: slot 6 still NOT_STARTED,
    // so no restart here) ...
    EXPECT_EQ(e->steps[1].bossStateId, 6);
    EXPECT_EQ(e->steps[1].bossStateClearMask,
              DcBossStateBit(Z::STATE_IN_PROGRESS) | DcBossStateBit(Z::STATE_DONE));
    EXPECT_EQ(e->steps[1].restartOnBossStateMask, 0u);
    // ... then until it is won; a crew wipe re-gossips.
    EXPECT_EQ(e->steps[2].bossStateId, 6);
    EXPECT_EQ(e->steps[2].bossStateClearMask, DcBossStateBit(Z::STATE_DONE));
    EXPECT_EQ(e->steps[2].restartOnBossStateMask,
              DcBossStateBit(Z::STATE_NOT_STARTED) | DcBossStateBit(Z::STATE_FAIL));
    EXPECT_EQ(DecideBossStateGate(Z::STATE_NOT_STARTED, e->steps[1].bossStateClearMask,
                                  e->steps[1].restartOnBossStateMask),
              BossStateGateVerdict::Hold);
    EXPECT_EQ(DecideBossStateGate(Z::STATE_NOT_STARTED, e->steps[2].bossStateClearMask,
                                  e->steps[2].restartOnBossStateMask),
              BossStateGateVerdict::Restart);

    // The End Door, blown (GO_STATE_ACTIVE_ALTERNATIVE), reached from the plaza.
    EXPECT_EQ(e->steps[3].kind, EventStepKind::WaitForGameObjectState);
    EXPECT_EQ(e->steps[3].goEntry, 146084u);
    EXPECT_EQ(e->steps[3].wantState, 2u);
    float const doorDist = std::hypot(1854.53f - Z::BLY_GATHER_X, 1142.89f - Z::BLY_GATHER_Y);
    EXPECT_GT(e->steps[3].radius, doorDist + 10.0f);
    // Weegli's walk, the plant and the fuse, or the instance's 60s fallback.
    EXPECT_GT(e->steps[3].timeoutMs, 60000u);
}

// The pool (event 2): a normal pull of Velratha (no gong: she strikes it at 30%,
// the rework's gong is inert), then Gahz'rilla once he is ashore. Optional: the
// acceptance bar is the clear through Ukorz.
TEST(DungeonEventRegistryTest, ZulFarrakPoolEventShape)
{
    namespace Z = DcZulFarrak;
    DungeonEvent const* e = DungeonEventRegistry::Find(209, Z::EVENT_POOL);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    EXPECT_TRUE(e->persistent);
    EXPECT_FALSE(e->required);
    ASSERT_EQ(e->steps.size(), 4u);
    EXPECT_EQ(e->steps[0].creatureEntry, 7795u);  // Velratha
    EXPECT_TRUE(e->steps[0].engage);
    EXPECT_EQ(e->steps[1].kind, EventStepKind::Custom);
    EXPECT_EQ(e->steps[1].hookId, Z::HOOK_POOL_READY);
    EXPECT_TRUE(ObjectiveHookRegistry::Has(Z::HOOK_POOL_READY));
    EXPECT_EQ(e->steps[2].creatureEntry, 7273u);  // Gahz'rilla
    EXPECT_TRUE(e->steps[2].engage);
    EXPECT_TRUE(e->steps[2].engageOnlyWhenActive);
    EXPECT_EQ(e->steps[3].bossStateId, 1);
    EXPECT_EQ(e->steps[3].bossStateClearMask, DcBossStateBit(Z::STATE_DONE));
    EXPECT_EQ(e->steps[3].restartOnBossStateMask,
              DcBossStateBit(Z::STATE_NOT_STARTED) | DcBossStateBit(Z::STATE_FAIL));
    for (EventStep const& s : e->steps)
        EXPECT_NE(s.kind, EventStepKind::UseGameObject) << "the rework's gong is never clicked";
}

// The plaza (event 6): one floor-keeping sweep before the cages open.
TEST(DungeonEventRegistryTest, ZulFarrakPlazaPreClearShape)
{
    namespace Z = DcZulFarrak;
    DungeonEvent const* e = DungeonEventRegistry::Find(209, Z::EVENT_PLAZA);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    ASSERT_EQ(e->steps.size(), 1u);
    EXPECT_EQ(e->steps[0].kind, EventStepKind::ClearRadius);
    EXPECT_FLOAT_EQ(e->steps[0].radius, 47.0f);
    EXPECT_FLOAT_EQ(e->steps[0].zBand, 5.0f);
    EXPECT_TRUE(e->steps[0].entryFilter.empty());
    // Live spawns (2026-11-25): the farthest kept unit and the nearest left out.
    EXPECT_LT(std::hypot(1849.2f - Z::PLAZA_X, 1184.6f - Z::PLAZA_Y), Z::PLAZA_CLEAR_RADIUS);  // 81539
    EXPECT_GT(std::hypot(1878.7f - Z::PLAZA_X, 1159.7f - Z::PLAZA_Y), Z::PLAZA_CLEAR_RADIUS);  // 81538
    // The stair foot (y 1227) and the crew's gather points are inside it.
    EXPECT_LT(std::hypot(1888.0f - Z::PLAZA_X, 1227.0f - Z::PLAZA_Y), Z::PLAZA_CLEAR_RADIUS);
}

// Antu'sul's wake (event 5): clear the chamber, stand inside area trigger 1447's
// sphere, then SetData(1, 1) (hook 69). Conditional and repeatable like Zum'rah's.
TEST(DungeonEventConditional, ZulFarrakAntusulWakeEventShape)
{
    namespace Z = DcZulFarrak;
    DungeonEvent const* e = DungeonEventRegistry::Find(209, Z::EVENT_WAKE_ANTUSUL);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Conditional);
    EXPECT_TRUE(static_cast<bool>(e->condition));
    EXPECT_TRUE(e->repeatable);
    EXPECT_EQ(e->panelGatesBossEntry, 8127u);
    EXPECT_FLOAT_EQ(e->summonHoldRadius, Z::ANTUSUL_SUMMON_HOLD_RADIUS);

    ASSERT_EQ(e->steps.size(), 3u);
    EXPECT_EQ(e->steps[0].kind, EventStepKind::ClearRadius);
    EXPECT_EQ(e->steps[1].kind, EventStepKind::MoveTo);
    EXPECT_EQ(e->steps[2].kind, EventStepKind::Custom);
    EXPECT_EQ(e->steps[2].hookId, Z::HOOK_WAKE_ANTUSUL);
    EXPECT_TRUE(ObjectiveHookRegistry::Has(Z::HOOK_WAKE_ANTUSUL));

    // The stand is inside the trigger's sphere with its arrive radius to spare,
    // and in the chamber (y 712-750), not the throat.
    float const standToTrigger = std::hypot(Z::WAKE_STAND_X - Z::WAKE_TRIGGER_X, Z::WAKE_STAND_Y - Z::WAKE_TRIGGER_Y);
    EXPECT_LT(standToTrigger + Z::WAKE_STAND_RADIUS, Z::WAKE_TRIGGER_RADIUS);
    EXPECT_GE(Z::WAKE_STAND_Y - Z::WAKE_STAND_RADIUS, 712.0f);

    // D2's two (live spawns, wander included) inside the chamber clear; the east
    // shelf (81515 / 81516) outside it.
    EXPECT_LT(std::hypot(1802.2f - Z::CHAMBER_X, 738.7f - Z::CHAMBER_Y) + 5.0f, Z::CHAMBER_CLEAR_RADIUS);  // 81512
    EXPECT_LT(std::hypot(1793.9f - Z::CHAMBER_X, 747.2f - Z::CHAMBER_Y) + 3.0f, Z::CHAMBER_CLEAR_RADIUS);  // 81482
    EXPECT_GT(std::hypot(1843.8f - Z::CHAMBER_X, 722.0f - Z::CHAMBER_Y) - 3.0f, Z::CHAMBER_CLEAR_RADIUS);  // 81515
    EXPECT_GT(std::hypot(1843.6f - Z::CHAMBER_X, 729.0f - Z::CHAMBER_Y) - 5.0f, Z::CHAMBER_CLEAR_RADIUS);  // 81516
    // Theka's spot is far outside the approach gate: the wake cannot fire before
    // his turn.
    EXPECT_GT(std::hypot(1778.01f - Z::CHAMBER_X, 859.67f - Z::CHAMBER_Y), Z::WAKE_APPROACH_RADIUS + 50.0f);
}

// The pure gates behind hooks 67-70.
TEST(DungeonEventRegistryTest, ZulFarrakHookDecisions)
{
    namespace Z = DcZulFarrak;
    using G = Z::Gate;
    // Altar ready: not before either boss exists, at once when the stage is won.
    EXPECT_EQ(Z::AltarReady(Z::STAGE_ALTAR, false), G::Running);
    EXPECT_EQ(Z::AltarReady(Z::STAGE_ALTAR, true), G::Done);
    EXPECT_EQ(Z::AltarReady(Z::STAGE_WON, false), G::Done);
    // Altar rearm: only a stage 3 wipe (in play, not running, a boss idle).
    EXPECT_EQ(Z::AltarRearm(Z::STAGE_ALTAR, false, true), G::Restart);
    EXPECT_EQ(Z::AltarRearm(Z::STAGE_ALTAR, true, true), G::Running);
    EXPECT_EQ(Z::AltarRearm(Z::STAGE_ALTAR, false, false), G::Running);
    EXPECT_EQ(Z::AltarRearm(Z::STAGE_WON, false, true), G::Running);
    // Pool: wait in the water window, restart on a living Velratha (pool wipe).
    EXPECT_EQ(Z::PoolReady(Z::STATE_NOT_STARTED, false, false), G::Running);
    EXPECT_EQ(Z::PoolReady(Z::STATE_NOT_STARTED, true, false), G::Done);
    EXPECT_EQ(Z::PoolReady(Z::STATE_DONE, false, false), G::Done);
    EXPECT_EQ(Z::PoolReady(Z::STATE_NOT_STARTED, false, true), G::Restart);
    // Antu'sul: only alive, calm, and with someone in the sphere.
    EXPECT_TRUE(Z::WakeAntusulDue(true, false, false, true));
    EXPECT_FALSE(Z::WakeAntusulDue(true, false, false, false));
    EXPECT_FALSE(Z::WakeAntusulDue(true, true, false, true));
    EXPECT_FALSE(Z::WakeAntusulDue(true, false, true, true));
    EXPECT_FALSE(Z::WakeAntusulDue(false, false, false, true));
}

// The End Door is the instance's alone: never clicked, never a reason to park.
// The cages stay ordinary doors (the Pyramid event opens one by UseGO, and their
// lock keeps the generic rung off them).
TEST(DungeonEventRegistryTest, ZulFarrakEndDoorIsScriptOnlyAndNavigationIgnored)
{
    EXPECT_TRUE(DcEventDoorRegistry::IsScriptOnly(146084));
    EXPECT_TRUE(DcEventDoorRegistry::IsNavigationIgnored(146084));
    for (uint32 cage = 141070; cage <= 141074; ++cage)
    {
        EXPECT_FALSE(DcEventDoorRegistry::IsScriptOnly(cage)) << cage;
        EXPECT_FALSE(DcEventDoorRegistry::IsNavigationIgnored(cage)) << cage;
    }
}

// --- Gnomeregan (90), the rework (GnomereganEvents.cpp) ---------------------

// Two events: the room pre-clear gate and the full clear's Workshop Door. The door
// event holds on the door's inside until the instance reads it unlocked, clicks it
// (unless it already reads open), then waits for the engine's open state. It is
// the only step anywhere on the map that names an object.
TEST(DungeonEventGnomeregan, TheRoomGateAndTheWorkshopDoorFromTheInside)
{
    namespace G = DcGnomeregan;
    std::size_t count = 0;
    for (DungeonEvent const& e : DungeonEventRegistry::AllEvents())
        if (e.mapId == G::MAP_ID)
            ++count;
    EXPECT_EQ(count, 2u);

    DungeonEvent const* room = DungeonEventRegistry::Find(G::MAP_ID, G::EVENT_ROOM_AGGRO);
    ASSERT_NE(room, nullptr);
    EXPECT_TRUE(DungeonEventRegistry::IsRoomAggroPreClear(*room));
    EXPECT_TRUE(DungeonEventRegistry::HasRoomAggroEvent(G::MAP_ID));

    DungeonEvent const* e = DungeonEventRegistry::Find(G::MAP_ID, G::EVENT_WORKSHOP_DOOR);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    EXPECT_EQ(e->orderIndex, static_cast<uint32>(G::ORDER_ALERT));
    EXPECT_TRUE(e->required);
    EXPECT_TRUE(e->persistent);   // a combat gap at the door never rewinds the click
    EXPECT_EQ(e->gate, DcDifficultyGate::Any);
    ASSERT_EQ(e->steps.size(), 3u);

    EventStep const& hold = e->steps[0];
    EXPECT_EQ(hold.kind, EventStepKind::MoveTo);
    EXPECT_EQ(hold.instanceDataId, 10);   // DATA_WORKSHOP_DOOR
    EXPECT_EQ(hold.instanceDataMin, 1u);  // unlocked: Electrocutioner is dead
    EXPECT_NEAR(hold.x, -762.8f, 0.01f);
    EXPECT_NEAR(hold.y, 269.2f, 0.01f);
    // On the inside (the main side, y > the door's 260.4) within the click's reach.
    float const standToDoor = std::hypot(hold.x - G::DOOR_X, hold.y - G::DOOR_Y);
    EXPECT_GT(hold.y - hold.radius, G::DOOR_Y);
    EXPECT_LT(standToDoor + hold.radius, G::DOOR_SEARCH);

    EventStep const& click = e->steps[1];
    EXPECT_EQ(click.kind, EventStepKind::UseGameObject);
    EXPECT_EQ(click.goEntry, 90858u);
    EXPECT_EQ(click.skipIfDataId, 10);
    EXPECT_EQ(click.skipIfDataValue, 2u);  // already open: no click

    EventStep const& wait = e->steps[2];
    EXPECT_EQ(wait.kind, EventStepKind::WaitForGameObjectState);
    EXPECT_EQ(wait.goEntry, 90858u);
    EXPECT_EQ(wait.wantState, 0u);         // GO_STATE_ACTIVE
    EXPECT_GT(wait.timeoutMs, 0u);
}

// The Workshop Door is the instance's: never the generic rung's to click, never a
// reason to park (the mesh routes through it shut). The Final Chamber is held open
// by the instance, so it is navigation-ignored only. The Cave Ins stay ordinary
// doors (shut scenery off every route).
TEST(DungeonEventGnomeregan, DoorRules)
{
    namespace G = DcGnomeregan;
    EXPECT_TRUE(DcEventDoorRegistry::IsScriptOnly(G::GO_WORKSHOP_DOOR));
    EXPECT_TRUE(DcEventDoorRegistry::IsNavigationIgnored(G::GO_WORKSHOP_DOOR));
    EXPECT_TRUE(DcEventDoorRegistry::IsNavigationIgnored(G::GO_FINAL_CHAMBER));
    EXPECT_FALSE(DcEventDoorRegistry::IsScriptOnly(G::GO_FINAL_CHAMBER));
    EXPECT_FALSE(DcEventDoorRegistry::IsKeyExempt(G::GO_WORKSHOP_DOOR));   // keyless in the rework
    for (uint32 go : { G::GO_CAVE_IN_1, G::GO_CAVE_IN_2 })
    {
        EXPECT_FALSE(DcEventDoorRegistry::IsScriptOnly(go)) << go;
        EXPECT_FALSE(DcEventDoorRegistry::IsNavigationIgnored(go)) << go;
    }
}

// Never clicked: no event step names the console, a Punchograph, a Sparklematic,
// a Gnome Face or a Button, and no door rule does either (none is a door).
TEST(DungeonEventGnomeregan, NoObjectButTheWorkshopDoorIsEverClicked)
{
    namespace G = DcGnomeregan;
    std::vector<uint32> never = { G::GO_CLEARANCE_CONSOLE, G::GO_PUNCHOGRAPH_A, G::GO_PUNCHOGRAPH_B,
                                  G::GO_PUNCHOGRAPH_C,     G::GO_PUNCHOGRAPH_D, G::GO_SPARKLEMATIC_1,
                                  G::GO_SPARKLEMATIC_2,    G::GO_SPARKLEMATIC_3, G::GO_PUMMELER_CHEST,
                                  G::GO_PUMMELER_CHEST_HEROIC };
    for (uint32 go = G::GO_GNOME_FACE_FIRST; go <= G::GO_BUTTON_LAST; ++go)
        never.push_back(go);
    EXPECT_EQ(G::GO_GNOME_FACE_LAST + 1, G::GO_BUTTON_FIRST);
    for (DungeonEvent const& e : DungeonEventRegistry::AllEvents())
    {
        if (e.mapId != G::MAP_ID)
            continue;
        for (EventStep const& step : e.steps)
        {
            EXPECT_TRUE(step.goEntry == 0 || step.goEntry == G::GO_WORKSHOP_DOOR) << e.id << " " << step.goEntry;
            EXPECT_NE(step.creatureEntry, G::NPC_KERNOBEE) << e.id;   // his escort is a human's
            EXPECT_NE(step.kind, EventStepKind::Gossip) << e.id;
        }
    }
    for (uint32 go : never)
    {
        EXPECT_FALSE(DcEventDoorRegistry::IsNavigationIgnored(go)) << go;
        EXPECT_FALSE(DcEventDoorRegistry::IsScriptOnly(go)) << go;
        EXPECT_FALSE(DcEventDoorRegistry::IsKeyExempt(go)) << go;
    }
}

// Crowd Pummeler in the glass: his pocket is a fight-in-place room (no ranged tag,
// no drag-to-camp: a pull from outside the pocket box makes him evade), his own
// origin included. The corridors the party arrives by stay ordinary.
TEST(DungeonEventGnomeregan, PummelersPocketIsFoughtInPlace)
{
    namespace G = DcGnomeregan;
    EXPECT_TRUE(FightInPlaceRegistry::IsNoPullZone(G::MAP_ID, G::PUMMELER_X, G::PUMMELER_Y));
    EXPECT_TRUE(FightInPlaceRegistry::IsNoPullZone(G::MAP_ID, G::PUMMELER_FIGHT_X, G::PUMMELER_FIGHT_Y));
    EXPECT_TRUE(FightInPlaceRegistry::IsNoPullZone(G::MAP_ID, -898.8f, 359.8f));   // the pocket's free disc
    EXPECT_TRUE(FightInPlaceRegistry::IsNoPullZone(G::MAP_ID, -893.0f, 384.0f));   // the west tip
    // Outside: the y 280 corridor from the hall (the stopped Frostwalker 30305),
    // the east tip's approach (-903, 326), the junction and the hall.
    EXPECT_FALSE(FightInPlaceRegistry::IsNoPullZone(G::MAP_ID, -795.2f, 283.4f));
    EXPECT_FALSE(FightInPlaceRegistry::IsNoPullZone(G::MAP_ID, -903.0f, 326.0f));
    EXPECT_FALSE(FightInPlaceRegistry::IsNoPullZone(G::MAP_ID, -761.0f, 406.0f));
    EXPECT_FALSE(FightInPlaceRegistry::IsNoPullZone(G::MAP_ID, -756.67f, 224.55f));
    // Another map at the same coordinates is never vetoed.
    EXPECT_FALSE(FightInPlaceRegistry::IsNoPullZone(91, G::PUMMELER_FIGHT_X, G::PUMMELER_FIGHT_Y));
}

// --- Uldaman (70), the rework (UldamanEvents.cpp) ---------------------------

// Five events: the Seal (conditional), the two altars and the Lost Dwarves
// (anchored on objectives), the room pre-clear gate.
TEST(DungeonEventUldaman, FiveEvents)
{
    namespace U = DcUldaman;
    std::size_t count = 0;
    for (DungeonEvent const& e : DungeonEventRegistry::AllEvents())
        if (e.mapId == U::MAP_ID)
            ++count;
    EXPECT_EQ(count, 5u);
    DungeonEvent const* room = DungeonEventRegistry::Find(U::MAP_ID, U::EVENT_ROOM_AGGRO);
    ASSERT_NE(room, nullptr);
    EXPECT_TRUE(DungeonEventRegistry::IsRoomAggroPreClear(*room));
}

// The Lost Dwarves (D2): the leader stacks the party within 6yd at the dish
// (pack leash, a persistent anchored event: followers cancel a nudge), talks to
// Baelog (by entry, never Eric or Olaf) for his start option 0, then holds the
// fight; a refused start or a wipe reads NOT_STARTED and rewinds to talk again.
TEST(DungeonEventUldaman, TheLostDwarvesStackThenBaelogsGossip)
{
    namespace U = DcUldaman;
    DungeonEvent const* e = DungeonEventRegistry::Find(U::MAP_ID, U::EVENT_LOST_DWARVES);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    EXPECT_EQ(e->orderIndex, static_cast<uint32>(U::ORDER_DWARVES));
    EXPECT_TRUE(e->required);
    EXPECT_TRUE(e->persistent);
    EXPECT_EQ(e->gate, DcDifficultyGate::Any);
    EXPECT_EQ(e->panelTeam, TEAM_NEUTRAL);          // both factions (the faction-122 flyby is gone)
    EXPECT_FLOAT_EQ(e->packLeash, 6.0f);
    ASSERT_EQ(e->steps.size(), 4u);

    EventStep const& stand = e->steps[0];
    EXPECT_EQ(stand.kind, EventStepKind::MoveTo);
    EXPECT_NEAR(stand.x, -355.5f, 0.01f);
    EXPECT_NEAR(stand.y, 121.0f, 0.01f);
    EXPECT_EQ(stand.bossStateId, -1);               // a plain hop

    EventStep const& talk = e->steps[1];
    EXPECT_EQ(talk.kind, EventStepKind::Gossip);
    EXPECT_EQ(talk.creatureEntry, U::NPC_BAELOG);   // the picker talks to Baelog, never Eric or Olaf
    EXPECT_EQ(talk.gossipOption, 0);                // "We came for that Medallion." (menu 5300023)
    EXPECT_TRUE(talk.waitForStill);                 // a wipe walks him home first
    EXPECT_GT(talk.timeoutMs, 0u);

    uint32 const reset = DcBossStateBit(U::STATE_NOT_STARTED) | DcBossStateBit(U::STATE_FAIL);
    EventStep const& started = e->steps[2];
    EXPECT_EQ(started.bossStateId, static_cast<int32>(U::SLOT_LOST_DWARVES));
    EXPECT_EQ(started.bossStateClearMask, DcBossStateBit(U::STATE_IN_PROGRESS) | DcBossStateBit(U::STATE_DONE));
    EXPECT_EQ(started.restartOnBossStateMask, reset);
    EventStep const& fight = e->steps[3];
    EXPECT_EQ(fight.bossStateId, static_cast<int32>(U::SLOT_LOST_DWARVES));
    EXPECT_EQ(fight.bossStateClearMask, DcBossStateBit(U::STATE_DONE));
    EXPECT_EQ(fight.restartOnBossStateMask, reset);
    EXPECT_GE(fight.timeoutMs, 300000u);

    // The stack spot: Baelog within talking reach of the leader's walk, Olaf (the
    // one the picker meets first) further than Baelog and the stack radius.
    float const toBaelog = std::hypot(-353.01f - stand.x, 117.19f - stand.y);
    float const toOlaf = std::hypot(-356.98f - stand.x, 132.09f - stand.y);
    EXPECT_LT(toBaelog, 5.0f);
    EXPECT_GT(toOlaf, toBaelog);
    EXPECT_GT(toOlaf, e->packLeash);
}

// The doors are the instance's: never the generic rung's to click, never a
// reason to park, as one cluster. The Seal stays an ordinary lock-free door
// (only the Keystone opens it), the Keystone an ordinary event target.
TEST(DungeonEventUldaman, DoorRules)
{
    namespace U = DcUldaman;
    for (uint32 go : { U::GO_ECHOMOK_DOOR, U::GO_TEMPLE_DOOR_WEST, U::GO_TEMPLE_DOOR_EAST, U::GO_TEMPLE_DOOR_LOWER,
                       U::GO_ANCIENT_VAULT })
    {
        EXPECT_TRUE(DcEventDoorRegistry::IsScriptOnly(go)) << go;
        EXPECT_TRUE(DcEventDoorRegistry::IsNavigationIgnored(go)) << go;
        EXPECT_FALSE(DcEventDoorRegistry::IsKeyExempt(go)) << go;
    }
    for (uint32 go : { U::GO_SEAL, U::GO_KEYSTONE })
    {
        EXPECT_FALSE(DcEventDoorRegistry::IsScriptOnly(go)) << go;
        EXPECT_FALSE(DcEventDoorRegistry::IsNavigationIgnored(go)) << go;
        EXPECT_FALSE(DcEventDoorRegistry::IsKeyExempt(go)) << go;
    }
}

// Never touched: no event step names the Vault, the hard mode's Conduit, the
// chests or the altars' GOs (the altars are cast, not clicked); the only object
// a step names is the Keystone (its gossip) and the two doors it waits on; the
// only gossip is Baelog's. The Conduit is never one of the clear's targets.
TEST(DungeonEventUldaman, NothingButTheKeystoneIsEverClickedAndTheConduitIsNeverHunted)
{
    namespace U = DcUldaman;
    for (DungeonEvent const& e : DungeonEventRegistry::AllEvents())
    {
        if (e.mapId != U::MAP_ID)
            continue;
        for (EventStep const& step : e.steps)
        {
            EXPECT_TRUE(step.goEntry == 0 || step.goEntry == U::GO_KEYSTONE || step.goEntry == U::GO_SEAL ||
                        step.goEntry == U::GO_TEMPLE_DOOR_EAST) << e.id << " " << step.goEntry;
            if (step.kind == EventStepKind::UseGameObject)
            {
                EXPECT_EQ(step.goEntry, U::GO_KEYSTONE) << e.id;
            }
            if (step.kind == EventStepKind::Gossip)
            {
                EXPECT_EQ(step.creatureEntry, U::NPC_BAELOG) << e.id;
            }
            EXPECT_NE(step.creatureEntry, U::NPC_KEEPERS_CONDUIT) << e.id;
            if (step.kind == EventStepKind::CastSpell)
            {
                EXPECT_TRUE(step.spellId == U::SPELL_AWAKEN_KEEPERS || step.spellId == U::SPELL_AWAKEN_ARCHAEDAS)
                    << e.id << " " << step.spellId;
            }
        }
    }
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(U::MAP_ID, U::NPC_KEEPERS_CONDUIT));
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(U::MAP_ID + 1, U::NPC_KEEPERS_CONDUIT));
    for (uint32 boss : { U::NPC_IRONAYA, U::NPC_ARCHAEDAS, U::NPC_KEEPER, U::NPC_GRIMLOKS_BASILISK })
        EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(U::MAP_ID, boss)) << boss;
    for (uint32 go : { U::GO_ALTAR_KEEPERS, U::GO_ALTAR_ARCHAEDAS, U::GO_BAELOGS_CHEST, U::GO_KEEPERS_CHEST,
                       U::GO_KEEPERS_CHEST_HEROIC })
    {
        EXPECT_FALSE(DcEventDoorRegistry::IsScriptOnly(go)) << go;
        EXPECT_FALSE(DcEventDoorRegistry::IsNavigationIgnored(go)) << go;
    }
}

// Blackrock Depths Ring of Law (map 230): a PERSISTENT anchored event that walks
// the tank onto the centre trigger, ensures the encounter started (Custom
// fallback), then holds dead-centre until TYPE_RING_OF_LAW (1) reaches DONE (3)
// while the random waves + boss are fought reactively. NOT a ClearRadius/count
// gate (those would false-complete in the empty-floor windows).
TEST(DungeonEventRegistryTest, BlackrockRingOfLawEventShape)
{
    DungeonEvent const* e = DungeonEventRegistry::Find(230, 1);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    EXPECT_EQ(e->orderIndex, 3u);  // between Grebmar (2) and Loregrain (4)
    EXPECT_TRUE(e->persistent);
    EXPECT_TRUE(e->required);

    ASSERT_EQ(e->steps.size(), 3u);

    // 1. settle on the arena centre (area trigger 1526 spot).
    EXPECT_EQ(e->steps[0].kind, EventStepKind::MoveTo);
    EXPECT_FLOAT_EQ(e->steps[0].x, 596.432f);
    EXPECT_EQ(e->steps[0].instanceDataId, -1);  // plain MoveTo, no gate

    // 2. ensure the encounter started (Custom -> EnsureRingStarted hook id 1).
    EXPECT_EQ(e->steps[1].kind, EventStepKind::Custom);
    EXPECT_EQ(e->steps[1].hookId, 1u);

    // 3. garrison the centre until TYPE_RING_OF_LAW (1) reaches DONE (3); long
    //    timeout for the boss fight. The garrison re-runs the SAME start hook
    //    while it holds, because the state is not monotonic (npc_grimstone's
    //    no-victim watchdog resets it to NOT_STARTED).
    EXPECT_EQ(e->steps[2].kind, EventStepKind::MoveTo);
    EXPECT_EQ(e->steps[2].instanceDataId, 1);    // TYPE_RING_OF_LAW
    EXPECT_EQ(e->steps[2].instanceDataMin, 3u);  // EncounterState::DONE
    // The rework: an opener wave and two champions, credit after the second
    // (or after the Encore), and a wipe resets the whole trial.
    EXPECT_EQ(e->steps[2].timeoutMs, DcBlackrockDepths::RING_TIMEOUT_MS);
    EXPECT_GE(e->steps[2].timeoutMs, 900000u);
    EXPECT_EQ(e->steps[2].hookId, 1u);           // .WhileHolding(EnsureRingStarted)
    EXPECT_FLOAT_EQ(e->steps[2].radius, e->steps[0].radius)
        << "walk-in and hold must agree on where the centre is";
}

// Blackrock Depths' reworked Vault (map 230 event 9, Finder section 2): an
// optional, persistent anchored event between Stilgiss and Fineous whose one
// Custom step (hook 66, RunTheVault) does the whole thing between fights. It
// must be OPTIONAL — its timeout (a party that cannot win it) skips it instead of
// stalling the run — and PERSISTENT — the fight is a Drive gap.
TEST(DungeonEventRegistryTest, BlackrockVaultEventShape)
{
    namespace B = DcBlackrockDepths;
    DungeonEvent const* e = DungeonEventRegistry::Find(230, B::EVENT_VAULT);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    EXPECT_TRUE(e->persistent);
    EXPECT_FALSE(e->required) << "the Vault is optional: its timeout must skip, not stall";

    ASSERT_EQ(e->steps.size(), 2u);
    EXPECT_EQ(e->steps[0].kind, EventStepKind::MoveTo);
    EXPECT_FLOAT_EQ(e->steps[0].x, B::VAULT_HOLD_X);
    EXPECT_FLOAT_EQ(e->steps[0].y, B::VAULT_HOLD_Y);
    EXPECT_EQ(e->steps[1].kind, EventStepKind::Custom);
    EXPECT_EQ(e->steps[1].hookId, B::HOOK_RUN_THE_VAULT);
    EXPECT_EQ(e->steps[1].timeoutMs, B::VAULT_TIMEOUT_MS);
    EXPECT_TRUE(ObjectiveHookRegistry::Has(B::HOOK_RUN_THE_VAULT));
    // The muster wait fits well inside the step.
    EXPECT_LT(B::VAULT_MUSTER_WAIT_MS * 4, B::VAULT_TIMEOUT_MS);

    // The hold spot is inside the rim (on the floor the muster counts), in reach
    // of the coffer (804.3, -356.1), and 10yd off the centre.
    EXPECT_TRUE(DcBrdVault::InsideRim(B::VAULT_HOLD_X, B::VAULT_HOLD_Y, B::VAULT_FLOOR_Z));
    EXPECT_LT(std::hypot(B::VAULT_HOLD_X - 804.3f, B::VAULT_HOLD_Y - -356.1f), 3.0f);
    EXPECT_LT(std::hypot(B::VAULT_HOLD_X - 804.3f, B::VAULT_HOLD_Y - -356.1f) + B::VAULT_HOLD_RADIUS,
              B::VAULT_KEY_REACH);
    EXPECT_NEAR(std::hypot(B::VAULT_HOLD_X - B::VAULT_CENTER_X, B::VAULT_HOLD_Y - B::VAULT_CENTER_Y), 10.0f,
                0.5f);
    // The room's entrance (Doomgrip's summon spot, 11.4yd out) is outside the
    // muster ring, so a member standing in the doorway is not "inside".
    EXPECT_FALSE(DcBrdVault::InsideRim(821.905f, -338.382f, -50.134f));
    // A floor above or below is not inside.
    EXPECT_FALSE(DcBrdVault::InsideRim(B::VAULT_CENTER_X, B::VAULT_CENTER_Y, B::VAULT_FLOOR_Z + 10.0f));
}

// The Vault's decision, row by row (DcBrdVaultDecision.h).
// The Dark Coffer is a door-type GO whose opening STARTS the Vault: only
// RunTheVault may use it, so navigation's door rung must never open it on
// sight (smoke run 2026-11-19: the tank held the key, the rung opened it
// mid-walk and the run stalled on "Opening the door to The Vault.").
TEST(DcBlackrockDepthsVaultTest, TheDarkCofferIsNavigationIgnored)
{
    EXPECT_EQ(DcBlackrockDepths::GO_DARK_COFFER_DOOR, 174565u);
    EXPECT_TRUE(DcEventDoorRegistry::IsNavigationIgnored(DcBlackrockDepths::GO_DARK_COFFER_DOOR));

    // ... and so are the Vault's other shut doors, or the blocking-door value
    // flags the next one on the route's last leg (smoke run 2026-11-19: Relic
    // Coffer Door 174559, lock 639, auto-paused the run 13.8yd from the hold
    // spot, short of the event's 8yd arrive radius). The Secret Door 174553 is
    // instance-scripted; 174554-174564 and 174566 are the Relic Coffer Doors.
    EXPECT_TRUE(DcEventDoorRegistry::IsNavigationIgnored(174553));
    for (uint32 relicDoor = 174554; relicDoor <= 174564; ++relicDoor)
        EXPECT_TRUE(DcEventDoorRegistry::IsNavigationIgnored(relicDoor)) << relicDoor;
    EXPECT_TRUE(DcEventDoorRegistry::IsNavigationIgnored(174566));
    // The Vault's chairs (174550-174552) are not doors, and the Vault's
    // neighbours are not swept up with it.
    EXPECT_FALSE(DcEventDoorRegistry::IsNavigationIgnored(174552));
    EXPECT_FALSE(DcEventDoorRegistry::IsNavigationIgnored(174567));
}

// Hurley's wake ends in an attack on the nearest player: the party gathers on
// the tank before the first keg, bounded (smoke run 2026-11-19: the healer
// stood 8yd from his walk end, the tank 25yd away, and the party wiped in 13 s).
TEST(DcBlackrockDepthsHurleyTest, TheFirstKegWaitsForTheGather)
{
    namespace H = DcBrdHurleyWake;
    using H::Gate;
    uint32 const start = 100000;

    EXPECT_FALSE(H::Straggles(H::GATHER_RADIUS));
    EXPECT_TRUE(H::Straggles(H::GATHER_RADIUS + 0.1f));

    // Everyone gathered: wake at once.
    EXPECT_EQ(H::Decide(false, 0, start, start), Gate::Wake);
    // A straggler holds the first keg, up to the wait.
    EXPECT_EQ(H::Decide(false, 1, start, start), Gate::Gather);
    EXPECT_EQ(H::Decide(false, 4, start, start + H::GATHER_WAIT_MS - 1), Gate::Gather);
    // Past it, the keg is used anyway.
    EXPECT_EQ(H::Decide(false, 1, start, start + H::GATHER_WAIT_MS), Gate::WakeUngathered);
    // A keg already used: the chain is under way, never held.
    EXPECT_EQ(H::Decide(true, 3, start, start), Gate::Wake);
    // The clock wraps with getMSTime.
    EXPECT_EQ(H::Decide(false, 1, 0xFFFFFF00u, 0x00000010u), Gate::Gather);

    // The walk aims inside the radius, on the straggler's own side of the tank.
    H::Aim const a = H::AimFor(20.0f, 0.0f, 0.0f, 0.0f);
    EXPECT_NEAR(a.x, H::GATHER_AIM, 0.001f);
    EXPECT_NEAR(a.y, 0.0f, 0.001f);
    EXPECT_FALSE(H::Straggles(std::hypot(a.x, a.y)));
    H::Aim const close = H::AimFor(1.0f, 1.0f, 0.0f, 0.0f);
    EXPECT_FLOAT_EQ(close.x, 1.0f);
    EXPECT_FLOAT_EQ(close.y, 1.0f);
}

TEST(DcBlackrockDepthsVaultTest, DecideFollowsTheTriggerRules)
{
    namespace B = DcBlackrockDepths;
    using DcBrdVault::Action;
    using DcBrdVault::Decide;

    // A party at a shut coffer with a bot's key, warders dead, everyone inside.
    DcBrdVault::View ready;
    ready.vaultState = B::STATE_NOT_STARTED;
    ready.wardersState = B::STATE_DONE;
    ready.cofferLoaded = true;
    ready.cofferOpen = false;
    ready.keyOnBot = true;
    ready.keyInReach = true;
    ready.mustered = true;
    EXPECT_EQ(Decide(ready), Action::Open);

    DcBrdVault::View v = ready;
    v.vaultState = B::STATE_DONE;
    EXPECT_EQ(Decide(v), Action::Finish);

    v = ready;
    v.vaultState = B::STATE_IN_PROGRESS;
    EXPECT_EQ(Decide(v), Action::Hold);
    v.vaultState = 2;   // FAIL, settling back to NOT_STARTED
    EXPECT_EQ(Decide(v), Action::Hold);
    v.vaultState = 5;   // TO_BE_DECIDED before the instance's first Update
    EXPECT_EQ(Decide(v), Action::Hold);

    // Warders alive (or a stock instance with no slot 6) with no sign of a
    // settling fight: the instance would refuse the trigger, so the event is
    // skipped, key or no key.
    v = ready;
    v.wardersState = B::STATE_IN_PROGRESS;
    EXPECT_EQ(Decide(v), Action::Skip);
    v.wardersState = 5;
    EXPECT_EQ(Decide(v), Action::Skip);

    // No key and a shut coffer: skipped. No key but an OPEN coffer (a human
    // opened it, or a wipe reset the Vault): its gossip restarts the Vault.
    v = ready;
    v.keyOnBot = false;
    v.keyInReach = false;
    EXPECT_EQ(Decide(v), Action::Skip);
    v.cofferOpen = true;
    EXPECT_EQ(Decide(v), Action::Open);

    // The coffer not in the grid yet: wait, never skip on it.
    v = ready;
    v.cofferLoaded = false;
    EXPECT_EQ(Decide(v), Action::Hold);

    // Someone outside the rim (or dead, or away): muster, until the wait runs out.
    v = ready;
    v.mustered = false;
    EXPECT_EQ(Decide(v), Action::Muster);
    v.musterExpired = true;
    EXPECT_EQ(Decide(v), Action::Open);

    // The key is on a bot but not at the coffer: bring it. Once the coffer is
    // open the key is not needed.
    v = ready;
    v.keyInReach = false;
    EXPECT_EQ(Decide(v), Action::BringKey);
    v.cofferOpen = true;
    EXPECT_EQ(Decide(v), Action::Open);
}

// R-1-B m6 + the user ruling (2026-11-17): a human's Dark Keeper Key is the
// human's to use. DC never opens the shut coffer for them: it holds and waits,
// whether or not the human stands at the coffer. A bot's own key still opens.
TEST(DcBlackrockDepthsVaultTest, AHumansKeyIsWaitedForNeverUsed)
{
    namespace B = DcBlackrockDepths;
    using DcBrdVault::Action;
    using DcBrdVault::Decide;

    DcBrdVault::View v;
    v.vaultState = B::STATE_NOT_STARTED;
    v.wardersState = B::STATE_DONE;
    v.cofferLoaded = true;
    v.keyOnHuman = true;
    v.mustered = true;
    EXPECT_EQ(Decide(v), Action::WaitForHuman);
    v.musterExpired = true;
    EXPECT_EQ(Decide(v), Action::WaitForHuman) << "an expired muster must not open it either";
    v.keyInReach = true;    // (only ever set for a bot holder)
    EXPECT_EQ(Decide(v), Action::WaitForHuman);

    // The human opened it: the attempt runs; after a wipe the open coffer's
    // gossip restarts it without anyone's key.
    v.cofferOpen = true;
    EXPECT_EQ(Decide(v), Action::Open);
    v.vaultState = B::STATE_IN_PROGRESS;
    EXPECT_EQ(Decide(v), Action::Hold);

    // A bot carries one too: the bot opens (opening never spends a key).
    v = DcBrdVault::View{};
    v.wardersState = B::STATE_DONE;
    v.cofferLoaded = true;
    v.keyOnHuman = true;
    v.keyOnBot = true;
    v.keyInReach = true;
    v.mustered = true;
    EXPECT_EQ(Decide(v), Action::Open);
}

// R-1-B m10: a key on a dead (or away) member is not "no key": hold for them.
TEST(DcBlackrockDepthsVaultTest, AKeyOnADeadMemberIsWaitedFor)
{
    namespace B = DcBlackrockDepths;
    using DcBrdVault::Action;
    using DcBrdVault::Decide;

    DcBrdVault::View v;
    v.wardersState = B::STATE_DONE;
    v.cofferLoaded = true;
    v.keyOnAbsent = true;
    EXPECT_EQ(Decide(v), Action::WaitForKey);
    v.keyOnHuman = true;    // a living human's key wins the wait's wording
    EXPECT_EQ(Decide(v), Action::WaitForHuman);
    v.keyOnHuman = false;
    v.keyOnBot = true;      // a living bot's key does not wait at all
    v.mustered = true;
    v.keyInReach = true;
    EXPECT_EQ(Decide(v), Action::Open);
    v.keyOnBot = false;
    v.keyOnAbsent = false;
    EXPECT_EQ(Decide(v), Action::Skip);
}

// R-1-B m9: Stilgiss's credit bit set (or a warder still standing near the
// Vault) while slot 6 is not DONE yet is a fight settling, not "the warders
// live": hold, never latch a Skip for the whole run.
TEST(DcBlackrockDepthsVaultTest, SettlingWardersHoldInsteadOfSkipping)
{
    namespace B = DcBlackrockDepths;
    using DcBrdVault::Action;
    using DcBrdVault::Decide;

    DcBrdVault::View v;
    v.wardersState = B::STATE_IN_PROGRESS;
    v.wardersSettling = true;
    v.cofferLoaded = true;
    v.keyOnBot = true;
    EXPECT_EQ(Decide(v), Action::Hold);
    v.wardersState = B::STATE_NOT_STARTED;  // evaded: the slot fell back
    EXPECT_EQ(Decide(v), Action::Hold);
    v.wardersSettling = false;
    EXPECT_EQ(Decide(v), Action::Skip);
    v.wardersState = B::STATE_DONE;
    v.mustered = true;
    v.keyInReach = true;
    EXPECT_EQ(Decide(v), Action::Open);
}

// R-1-B m7 / m8: the step clock is re-stamped while an attempt is live (the
// timeout counts only time between attempts), and a party that keeps losing
// gives up after VAULT_MAX_ATTEMPTS.
TEST(DcBlackrockDepthsVaultTest, AttemptsAreBoundedAndFightsDoNotBurnTheTimeout)
{
    namespace B = DcBlackrockDepths;
    using DcBrdVault::Action;
    using DcBrdVault::AttemptLive;
    using DcBrdVault::Decide;

    EXPECT_FALSE(AttemptLive(B::STATE_NOT_STARTED));
    EXPECT_TRUE(AttemptLive(B::STATE_IN_PROGRESS));
    EXPECT_TRUE(AttemptLive(2));    // FAIL settling
    EXPECT_TRUE(AttemptLive(5));    // TO_BE_DECIDED
    EXPECT_FALSE(AttemptLive(B::STATE_DONE));

    DcBrdVault::View v;
    v.wardersState = B::STATE_DONE;
    v.cofferLoaded = true;
    v.cofferOpen = true;            // after a wipe: the coffer stays open
    v.mustered = true;
    v.failedAttempts = B::VAULT_MAX_ATTEMPTS - 1;
    EXPECT_EQ(Decide(v), Action::Open);
    v.failedAttempts = B::VAULT_MAX_ATTEMPTS;
    EXPECT_EQ(Decide(v), Action::Skip);
    v.vaultState = B::STATE_IN_PROGRESS;   // the cap never ends a live attempt
    EXPECT_EQ(Decide(v), Action::Hold);
    v.vaultState = B::STATE_DONE;
    EXPECT_EQ(Decide(v), Action::Finish);

    // The between-attempts budget fits a corpse run from S2g (about 750yd).
    EXPECT_GE(B::VAULT_TIMEOUT_MS, 300000u);
}

// R-2-B MJ-2: after a wipe the leader respawns at S2g and the run back takes
// about 110 s, with the hook ticking all the way. The muster wait must be
// timed from the leader's return, not from the Vault going NOT_STARTED, or
// the bot key holder opens the coffer with the party still at the entrance.
TEST(DcBlackrockDepthsVaultTest, TheMusterIsTimedFromTheLeadersReturn)
{
    namespace B = DcBlackrockDepths;
    using DcBrdVault::Action;
    using DcBrdVault::Decide;
    using DcBrdVault::MusterExpired;
    using DcBrdVault::NextMusterStamp;

    uint32 stamp = 0;
    uint32 now = 1000000;
    // The wipe: the attempt is live, then settles (FAIL) -> no muster clock.
    stamp = NextMusterStamp(stamp, B::STATE_IN_PROGRESS, true, true, now);
    EXPECT_EQ(stamp, 0u);
    stamp = NextMusterStamp(stamp, 2, true, false, now += 5000);
    EXPECT_EQ(stamp, 0u);
    // NOT_STARTED, the leader at S2g: the coffer is out of the grid for 120 s.
    for (int i = 0; i < 120; ++i)
    {
        stamp = NextMusterStamp(stamp, B::STATE_NOT_STARTED, false, false, now += 1000);
        EXPECT_EQ(stamp, 0u);
        EXPECT_FALSE(MusterExpired(stamp, now));
    }

    // Back in the coffer's scan, the party still outside the rim: Muster, not
    // Open, and the clock has not started while the leader is outside too.
    DcBrdVault::View v;
    v.wardersState = B::STATE_DONE;
    v.cofferLoaded = true;
    v.keyOnBot = true;
    v.keyInReach = true;
    v.mustered = false;
    stamp = NextMusterStamp(stamp, B::STATE_NOT_STARTED, true, false, now += 1000);
    v.musterExpired = MusterExpired(stamp, now);
    EXPECT_EQ(stamp, 0u);
    EXPECT_EQ(Decide(v), Action::Muster) << "the walk back must not have used the muster wait up";

    // The leader steps inside the rim: the wait starts now, and runs its full
    // length while the others are still coming.
    stamp = NextMusterStamp(stamp, B::STATE_NOT_STARTED, true, true, now += 1000);
    uint32 const back = now;
    EXPECT_EQ(stamp, back);
    stamp = NextMusterStamp(stamp, B::STATE_NOT_STARTED, true, true, now = back + B::VAULT_MUSTER_WAIT_MS - 1);
    v.musterExpired = MusterExpired(stamp, now);
    EXPECT_EQ(Decide(v), Action::Muster);
    // The leader stepping out of the rim within the coffer's scan (walking a
    // key in) keeps the clock: it never restarts on the doorstep.
    stamp = NextMusterStamp(stamp, B::STATE_NOT_STARTED, true, false, now);
    EXPECT_EQ(stamp, back);
    // Everybody home: open at once. Nobody comes: open when the wait is out.
    v.mustered = true;
    EXPECT_EQ(Decide(v), Action::Open);
    v.mustered = false;
    stamp = NextMusterStamp(stamp, B::STATE_NOT_STARTED, true, true, now = back + B::VAULT_MUSTER_WAIT_MS);
    v.musterExpired = MusterExpired(stamp, now);
    EXPECT_EQ(Decide(v), Action::Open);

    // The next wipe clears it again, and losing the coffer from the grid too.
    EXPECT_EQ(NextMusterStamp(stamp, B::STATE_IN_PROGRESS, true, true, now), 0u);
    EXPECT_EQ(NextMusterStamp(stamp, B::STATE_NOT_STARTED, false, false, now), 0u);
    // A stamp is never 0 (0 means "not running"), even at getMSTime() == 0.
    EXPECT_NE(NextMusterStamp(0, B::STATE_NOT_STARTED, true, true, 0), 0u);
    // And the clock wraps safely.
    uint32 const late = 0xFFFFFF00u;
    EXPECT_TRUE(MusterExpired(late, late + B::VAULT_MUSTER_WAIT_MS));
    EXPECT_FALSE(MusterExpired(late, late + B::VAULT_MUSTER_WAIT_MS - 1));
}

// R-2-B MN-2: a live attempt holds the step clock for
// VAULT_ATTEMPT_LIVE_CAP_MS at most (a warder kept in combat by a stuck unit
// would hold TYPE_VAULT IN_PROGRESS forever); every new attempt gets a fresh
// cap, and the clock is cleared between attempts.
TEST(DcBlackrockDepthsVaultTest, ALiveAttemptHoldsTheTimeoutOnlyUpToTheCap)
{
    namespace B = DcBlackrockDepths;
    using DcBrdVault::HoldsStepClock;
    using DcBrdVault::NextLiveStamp;

    uint32 now = 5000;
    uint32 live = NextLiveStamp(0, B::STATE_NOT_STARTED, now);
    EXPECT_EQ(live, 0u);
    EXPECT_FALSE(HoldsStepClock(live, now));

    live = NextLiveStamp(live, B::STATE_IN_PROGRESS, now);
    uint32 const start = now;
    EXPECT_EQ(live, start);
    EXPECT_TRUE(HoldsStepClock(live, now));
    live = NextLiveStamp(live, B::STATE_IN_PROGRESS, now = start + B::VAULT_ATTEMPT_LIVE_CAP_MS - 1);
    EXPECT_TRUE(HoldsStepClock(live, now));
    live = NextLiveStamp(live, B::STATE_IN_PROGRESS, now = start + B::VAULT_ATTEMPT_LIVE_CAP_MS);
    EXPECT_EQ(live, start) << "the stamp is the attempt's start, never refreshed while it stays live";
    EXPECT_FALSE(HoldsStepClock(live, now)) << "past the cap the event timeout runs again";

    // The wipe settles (FAIL, then NOT_STARTED): cleared; the next attempt
    // starts a new cap.
    live = NextLiveStamp(live, 2, now += 1000);
    EXPECT_EQ(live, start);
    live = NextLiveStamp(live, B::STATE_NOT_STARTED, now += 1000);
    EXPECT_EQ(live, 0u);
    live = NextLiveStamp(live, B::STATE_IN_PROGRESS, now += 1000);
    EXPECT_EQ(live, now);
    EXPECT_TRUE(HoldsStepClock(live, now));
    EXPECT_EQ(NextLiveStamp(live, B::STATE_DONE, now), 0u);

    // A stuck attempt is bounded: the cap plus one between-attempts timeout.
    EXPECT_LE(B::VAULT_ATTEMPT_LIVE_CAP_MS + B::VAULT_TIMEOUT_MS, 20u * 60u * 1000u);
    EXPECT_GT(B::VAULT_ATTEMPT_LIVE_CAP_MS, 5u * 60u * 1000u) << "a real attempt must fit under the cap";
}

// R-2-B MN-3 / MN-4: a `.bot self` human's key is a human's (DC waits for
// them), and a member off the leader's map is never read: they count by the
// last on-map reading.
TEST(DcBlackrockDepthsVaultTest, KeyHoldersAreClassifiedWithoutCrossMapReads)
{
    using DcBrdVault::ClassifyKeyHolder;
    using DcBrdVault::KeyHolder;

    // onMap, keyNow, lastSeenWithKey, alive, humanControlled
    EXPECT_EQ(ClassifyKeyHolder(true, true, false, true, false), KeyHolder::Bot);
    EXPECT_EQ(ClassifyKeyHolder(true, true, false, true, true), KeyHolder::Human)
        << "a self-bot human (IsHumanControlled) is a human, not a bot key holder";
    EXPECT_EQ(ClassifyKeyHolder(true, true, true, false, false), KeyHolder::Absent) << "dead on the map";
    EXPECT_EQ(ClassifyKeyHolder(true, false, true, true, false), KeyHolder::None)
        << "an on-map reading overrides the cache";
    // Off the map: only the cached reading counts; keyNow is never read there.
    EXPECT_EQ(ClassifyKeyHolder(false, false, true, false, false), KeyHolder::Absent);
    EXPECT_EQ(ClassifyKeyHolder(false, false, false, false, false), KeyHolder::None);
    EXPECT_EQ(ClassifyKeyHolder(false, false, true, false, true), KeyHolder::Absent);
}

// Blackrock Depths Shadowforge Lock (map 230 event 2): walk to the lever in the
// East Garrison, pull it, then confirm the Giant Doors it drives actually closed.
// ANCHORED because the lever is 113yd from — and a floor above — the doors it
// moves, so only boss-nav can deliver the tank to it.
TEST(DungeonEventRegistryTest, BlackrockShadowforgeLockEventShape)
{
    DungeonEvent const* e = DungeonEventRegistry::Find(230, 2);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    EXPECT_EQ(e->orderIndex, 9u);  // between Bael'Gar (8) and Angerforge (9)
    EXPECT_TRUE(e->required);

    ASSERT_EQ(e->steps.size(), 3u);

    // 1. settle at the lever, on the garrison floor beneath it.
    EXPECT_EQ(e->steps[0].kind, EventStepKind::MoveTo);
    EXPECT_FLOAT_EQ(e->steps[0].x, 615.61f);
    EXPECT_FLOAT_EQ(e->steps[0].y, -49.78f);
    EXPECT_EQ(e->steps[0].instanceDataId, -1);  // plain MoveTo, no gate

    // 2. pull it. UseGO goes straight through GameObject::Use(), whose DOOR
    //    branch has no lock check — which is how the Shadowforge Key is bypassed.
    EXPECT_EQ(e->steps[1].kind, EventStepKind::UseGameObject);
    EXPECT_EQ(e->steps[1].goEntry, 161460u);  // The Shadowforge Lock

    // 3. gate on the DOORS, not on the lever: the lever flipping only proves the
    //    click landed, GO_STATE_READY (1) on 157923 proves its SmartAI chain ran.
    EXPECT_EQ(e->steps[2].kind, EventStepKind::WaitForGameObjectState);
    EXPECT_EQ(e->steps[2].goEntry, 157923u);  // Giant Doors
    EXPECT_EQ(e->steps[2].wantState, 1u);     // GO_STATE_READY == shut
    EXPECT_GT(e->steps[2].radius, 113.0f)
        << "the doors are 113yd from the lever — the scan must reach them";
}

// Blackrock Depths Hurley's Kegs (map 230 event 3): walk between the kegs, then
// hook 52 uses all three kegs and gates on Hurley having arrived. A WaitForSpawn would be
// the wrong gate — Hurley exists (invisible, immune) from spawn — so the hook is
// both the click and the gate.
TEST(DungeonEventRegistryTest, BlackrockHurleyKegsEventShape)
{
    namespace B = DcBlackrockDepths;
    DungeonEvent const* e = DungeonEventRegistry::Find(B::MAP_ID, B::EVENT_HURLEY_KEGS);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    EXPECT_EQ(e->orderIndex, 11u);  // Hurley's own bit
    EXPECT_TRUE(e->required);
    EXPECT_TRUE(e->persistent) << "the pre-wake gather needs the followers' scout-lag off";

    ASSERT_EQ(e->steps.size(), 2u);
    EXPECT_EQ(e->steps[0].kind, EventStepKind::MoveTo);
    EXPECT_FLOAT_EQ(e->steps[0].x, B::KEG_X);
    EXPECT_FLOAT_EQ(e->steps[0].y, B::KEG_Y);
    EXPECT_EQ(e->steps[1].kind, EventStepKind::Custom);
    EXPECT_EQ(e->steps[1].hookId, B::HOOK_WAKE_HURLEY);
    EXPECT_GT(e->steps[1].timeoutMs, 30000u) << "covers Hurley's walk to the floor";
    for (EventStep const& st : e->steps)
        EXPECT_NE(st.kind, EventStepKind::WaitForSpawn)
            << "Hurley is alive from spawn; a spawn gate would pass before any keg is used";
}

// Blackrock Depths Ribbly's Challenge (map 230 event 4): one gossip, menu 1970
// option 0, whose SmartAI turns Ribbly and his cronies hostile on the speaker. A
// dead Ribbly completes the objective rather than stalling it.
TEST(DungeonEventRegistryTest, BlackrockRibblyChallengeEventShape)
{
    namespace B = DcBlackrockDepths;
    DungeonEvent const* e = DungeonEventRegistry::Find(B::MAP_ID, B::EVENT_RIBBLY);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    EXPECT_EQ(e->orderIndex, 12u);  // Ribbly's reordered slot
    ASSERT_EQ(e->steps.size(), 1u);
    EXPECT_EQ(e->steps[0].kind, EventStepKind::Gossip);
    EXPECT_EQ(e->steps[0].creatureEntry, B::NPC_RIBBLY);
    EXPECT_EQ(e->steps[0].gossipOption, 0);
    EXPECT_TRUE(e->steps[0].skipIfMissing);
}

// Blackrock Depths Phalanx's Challenge (map 230 event 5): the reworked Phalanx's
// gossip (menu 2283 option 0) wakes him, and the one Custom step (hook 55) both
// takes the challenge and latches only once he is hostile at the Bar Door — never
// on the click, or the roster's Phalanx row would chase a friendly golem. It
// replaces Rocknot's ale run, whose two hooks (47 buy, 54 hand-in) are retired.
TEST(DungeonEventRegistryTest, BlackrockPhalanxChallengeEventShape)
{
    namespace B = DcBlackrockDepths;
    DungeonEvent const* e = DungeonEventRegistry::Find(B::MAP_ID, B::EVENT_PHALANX_CHALLENGE);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    EXPECT_EQ(e->orderIndex, 13u);  // Phalanx's reordered slot
    EXPECT_TRUE(e->persistent) << "a bar fight during his walk must not rewind it";
    EXPECT_TRUE(e->required);

    ASSERT_EQ(e->steps.size(), 1u);
    EXPECT_EQ(e->steps[0].kind, EventStepKind::Custom);
    EXPECT_EQ(e->steps[0].hookId, B::HOOK_CHALLENGE_PHALANX);
    EXPECT_GE(e->steps[0].timeoutMs, 30000u) << "his walk to the door has a 15s watchdog of its own";
    EXPECT_TRUE(ObjectiveHookRegistry::Has(B::HOOK_CHALLENGE_PHALANX));
    EXPECT_FALSE(ObjectiveHookRegistry::Has(47)) << "Rocknot's ale hand-in is retired";
    EXPECT_FALSE(ObjectiveHookRegistry::Has(54)) << "Plugger's ale purchase is retired";
    for (EventStep const& st : e->steps)
        EXPECT_NE(st.kind, EventStepKind::WaitForGameObjectState)
            << "the Bar Door opens on his DEATH now; nothing waits on it before the fight";

    // The objective that carries it stands in his corner, and his door spot is
    // a short walk away (the hook waits there for the turn).
    EXPECT_LT(std::hypot(B::PHALANX_SPAWN_X - B::PHALANX_DOOR_X, B::PHALANX_SPAWN_Y - B::PHALANX_DOOR_Y), 25.0f);
}

// Blackrock Depths Tomb of the Seven (map 230 event 6): garrison Doom'rel's tier,
// muster everyone inside (the gossip seals both doors), take his challenge, then
// hold until TYPE_TOMB_OF_SEVEN is DONE. The hold carries the reset watch, whose
// Restart rewinds the event to re-muster and re-challenge after a wipe (once
// every ghost is home: the reworked Doom'rel refuses the challenge before).
TEST(DungeonEventRegistryTest, BlackrockTombOfSevenEventShape)
{
    namespace B = DcBlackrockDepths;
    DungeonEvent const* e = DungeonEventRegistry::Find(B::MAP_ID, B::EVENT_TOMB_OF_SEVEN);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    EXPECT_EQ(e->orderIndex, 16u);  // Anger'rel's credit bit
    EXPECT_TRUE(e->persistent);
    EXPECT_TRUE(e->required);

    ASSERT_EQ(e->steps.size(), 4u);
    EXPECT_EQ(e->steps[0].kind, EventStepKind::MoveTo);
    EXPECT_FLOAT_EQ(e->steps[0].x, B::TOMB_HOLD_X);
    EXPECT_EQ(e->steps[1].kind, EventStepKind::Custom);
    EXPECT_EQ(e->steps[1].hookId, B::HOOK_TOMB_MUSTER);
    EXPECT_EQ(e->steps[2].kind, EventStepKind::Gossip);
    EXPECT_EQ(e->steps[2].creatureEntry, B::NPC_DOOMREL);
    EXPECT_EQ(e->steps[2].gossipOption, 0);
    EXPECT_EQ(e->steps[3].kind, EventStepKind::MoveTo);
    EXPECT_EQ(e->steps[3].instanceDataId, static_cast<int32>(B::TYPE_TOMB_OF_SEVEN));
    EXPECT_EQ(e->steps[3].instanceDataMin, B::STATE_DONE);
    EXPECT_EQ(e->steps[3].hookId, B::HOOK_TOMB_RESET_WATCH);
    EXPECT_FLOAT_EQ(e->steps[3].radius, e->steps[0].radius)
        << "walk-in and hold must agree on where the garrison is";
    EXPECT_GE(e->steps[3].timeoutMs, 7u * 30000u) << "the fight, a wipe and the walk home";
    EXPECT_TRUE(ObjectiveHookRegistry::Has(B::HOOK_TOMB_MUSTER));
    EXPECT_TRUE(ObjectiveHookRegistry::Has(B::HOOK_TOMB_RESET_WATCH));
}

// The garrison has to be a spot every ghost can wake onto: each one picks the
// nearest player within 130yd of its OWN spawn, and a ghost that wakes with
// nobody in range sits idle out of combat until the 15s reset. And a member
// standing inside the muster must be well inside the tomb's entrance door.
TEST(DungeonEventRegistryTest, BlackrockTombGarrisonReachesEveryGhost)
{
    namespace B = DcBlackrockDepths;
    for (B::TombGhost const& g : B::TOMB_GHOSTS)
    {
        float const d = std::hypot(g.x - B::TOMB_HOLD_X, g.y - B::TOMB_HOLD_Y);
        // The whole muster circle, not just its centre.
        EXPECT_LT(d + B::TOMB_MUSTER_RADIUS, B::TOMB_WAKE_RANGE) << "ghost " << g.entry << " at " << d << "yd";
    }
    // Entrance door 170576 at (1230.33, -205.21).
    EXPECT_GT(std::hypot(1230.33f - B::TOMB_HOLD_X, -205.21f - B::TOMB_HOLD_Y), B::TOMB_MUSTER_RADIUS + 30.0f);
}

// Blackrock Depths Lyceum (map 230 events 7/8): one event per brazier, each
// hunt -> loot -> walk -> light. The torch hook can Restart back to the hunt, so
// the hunt and the hook MUST scan with the same radius (a hook that sees a keeper
// the hunt does not would rewind forever), and every pool-1550 point must be
// inside it from both stands.
TEST(DungeonEventRegistryTest, BlackrockLyceumBrazierEventShapes)
{
    namespace B = DcBlackrockDepths;
    // ax/ay: the event's anchor (its step 0) — the door for the south event, the
    // south stand for the north one, never its own brazier. sx/sy: its brazier
    // stand (step 3).
    struct Want { uint32 eventId; uint32 lightHook; float ax, ay, sx, sy; uint32 completeGo; };
    Want const wants[] = {
        { B::EVENT_LYCEUM_SOUTH, B::HOOK_LIGHT_BRAZIER_S, B::LYCEUM_ENTRY_X, B::LYCEUM_ENTRY_Y,
          B::BRAZIER_S_X, B::BRAZIER_S_Y, B::GO_BRAZIER_S },
        { B::EVENT_LYCEUM_NORTH, B::HOOK_LIGHT_BRAZIER_N, B::BRAZIER_S_X, B::BRAZIER_S_Y,
          B::BRAZIER_N_X, B::BRAZIER_N_Y, B::GO_GOLEM_DOOR_N },
    };
    for (Want const& w : wants)
    {
        DungeonEvent const* e = DungeonEventRegistry::Find(B::MAP_ID, w.eventId);
        ASSERT_NE(e, nullptr) << w.eventId;
        EXPECT_EQ(e->activation, EventActivation::Anchored);
        EXPECT_EQ(e->orderIndex, 17u);  // Magmus's bit
        EXPECT_TRUE(e->persistent);
        EXPECT_FALSE(e->drivesInCombat) << "the in-combat rung is conditional-only";
        EXPECT_EQ(e->completeGoEntry, w.completeGo);
        EXPECT_EQ(e->completeGoState, B::GO_STATE_LIT_OR_OPEN);

        ASSERT_GE(e->steps.size(), 5u);
        // Step 0 arms the persistence sticky (a leading MoveTo is the only shape
        // IsPersistentAnchoredEventActive counts as started); led by the hunt, the
        // tank ping-ponged on the arriveRadius ring (tr-20261018-093304-1). Its
        // radius is the hunt's scan, so a Restart rewind is Done on the spot.
        EXPECT_EQ(e->steps[0].kind, EventStepKind::MoveTo);
        EXPECT_FLOAT_EQ(e->steps[0].x, w.ax);
        EXPECT_FLOAT_EQ(e->steps[0].y, w.ay);
        EXPECT_FLOAT_EQ(e->steps[0].radius, B::LYCEUM_KEEPER_SCAN);
        EXPECT_EQ(e->steps[0].hookId, 0u) << "a plain MoveTo, never a garrison";
        EXPECT_EQ(e->steps[0].creatureEntry, 0u) << "a plain MoveTo, never a garrison";
        EXPECT_EQ(e->steps[1].kind, EventStepKind::KillCreature);
        EXPECT_TRUE(e->steps[1].engage);
        EXPECT_EQ(e->steps[1].creatureEntry, B::NPC_FLAME_KEEPER);
        EXPECT_FLOAT_EQ(e->steps[1].radius, B::LYCEUM_KEEPER_SCAN);
        EXPECT_EQ(e->steps[2].kind, EventStepKind::Custom);
        EXPECT_EQ(e->steps[2].hookId, B::HOOK_GATHER_TORCH);
        EXPECT_EQ(e->steps[2].timeoutMs, B::TORCH_WAIT_MS);
        EXPECT_GT(B::TORCH_WAIT_MS, 300000u) << "one pool respawn plus slack";
        EXPECT_EQ(e->steps[3].kind, EventStepKind::MoveTo);
        EXPECT_FLOAT_EQ(e->steps[3].x, w.sx);
        EXPECT_FLOAT_EQ(e->steps[3].y, w.sy);
        EXPECT_EQ(e->steps[4].kind, EventStepKind::Custom);
        EXPECT_EQ(e->steps[4].hookId, w.lightHook);
        for (EventStep const& st : e->steps)
        {
            EXPECT_NE(st.kind, EventStepKind::ClearRadius) << "the Lyceum refills; it is never cleared";
            if (st.kind == EventStepKind::Custom)
                EXPECT_TRUE(ObjectiveHookRegistry::Has(st.hookId)) << st.hookId;
        }
        for (B::PoolPoint const& p : B::FLAME_KEEPER_POINTS)
        {
            EXPECT_LT(std::hypot(p.x - w.sx, p.y - w.sy) + 15.0f, B::LYCEUM_KEEPER_SCAN)
                << "keeper point (" << p.x << ", " << p.y << ") is outside the hunt from event " << w.eventId;
            EXPECT_LT(std::hypot(p.x - w.ax, p.y - w.ay) + 15.0f, B::LYCEUM_KEEPER_SCAN)
                << "keeper point (" << p.x << ", " << p.y << ") is outside the hunt from the anchor of event "
                << w.eventId;
        }

        // Move as one: the tank holds between fights for a strung-out party.
        EXPECT_FLOAT_EQ(e->packLeash, B::LYCEUM_PACK_LEASH);
        // The completion scan is room-wide, so a fight that drags the tank off
        // its stand cannot lose the brazier (tr-20261018-190617-15 stalled at
        // 102yd from a lit one with a 40yd scan).
        EXPECT_FLOAT_EQ(e->completeGoRadius, B::LYCEUM_ROOM_SCAN);
    }
    EXPECT_GT(B::LYCEUM_PACK_LEASH, 15.0f) << "a ranged healer trails the tank by 15-20yd";
    EXPECT_LT(B::LYCEUM_PACK_LEASH, 30.0f);

    // The room box holds everything the two events stand on or hunt, and the
    // room scan reaches the far brazier from anywhere in it.
    auto inBox = [&](float x, float y) {
        return x >= B::LYCEUM_BOX_X_MIN && x <= B::LYCEUM_BOX_X_MAX &&
               y >= B::LYCEUM_BOX_Y_MIN && y <= B::LYCEUM_BOX_Y_MAX;
    };
    EXPECT_TRUE(inBox(B::BRAZIER_S_X, B::BRAZIER_S_Y));
    EXPECT_TRUE(inBox(B::BRAZIER_N_X, B::BRAZIER_N_Y));
    EXPECT_TRUE(inBox(B::LYCEUM_ENTRY_X, B::LYCEUM_ENTRY_Y)) << "the south anchor is inside the room";
    EXPECT_GE(B::LYCEUM_ENTRY_Z, B::LYCEUM_BOX_Z_MIN);
    EXPECT_LE(B::LYCEUM_ENTRY_Z, B::LYCEUM_BOX_Z_MAX);
    // Just past the Lyceum door (1311.48, -343.07), on the room side.
    EXPECT_LT(std::hypot(B::LYCEUM_ENTRY_X - 1311.48f, B::LYCEUM_ENTRY_Y + 343.07f), 15.0f);
    EXPECT_LT(B::LYCEUM_ENTRY_Y, -343.07f);
    // The hunt starts at the door: its scan is room-wide.
    EXPECT_FLOAT_EQ(B::LYCEUM_KEEPER_SCAN, B::LYCEUM_ROOM_SCAN);
    for (B::PoolPoint const& p : B::FLAME_KEEPER_POINTS)
    {
        EXPECT_TRUE(inBox(p.x, p.y)) << p.x << ", " << p.y;
        EXPECT_GE(p.z, B::LYCEUM_BOX_Z_MIN);
        EXPECT_LE(p.z, B::LYCEUM_BOX_Z_MAX);
    }
    struct Pt { float x, y; };
    Pt const targets[] = { { 1330.14f, -508.86f },    // south brazier 174744
                           { 1431.13f, -508.94f },    // north brazier 174745
                           { 1389.55f, -555.85f } };  // Golem Room North 170573
    Pt const corners[] = { { B::LYCEUM_BOX_X_MIN, B::LYCEUM_BOX_Y_MIN }, { B::LYCEUM_BOX_X_MIN, B::LYCEUM_BOX_Y_MAX },
                           { B::LYCEUM_BOX_X_MAX, B::LYCEUM_BOX_Y_MIN }, { B::LYCEUM_BOX_X_MAX, B::LYCEUM_BOX_Y_MAX } };
    for (Pt const& t : targets)
        for (Pt const& c : corners)
            EXPECT_LT(std::hypot(t.x - c.x, t.y - c.y), B::LYCEUM_ROOM_SCAN)
                << "(" << t.x << ", " << t.y << ") is out of the room scan from (" << c.x << ", " << c.y << ")";

    // The north event confirms on the Golem door it walks through.
    DungeonEvent const* n = DungeonEventRegistry::Find(B::MAP_ID, B::EVENT_LYCEUM_NORTH);
    ASSERT_NE(n, nullptr);
    ASSERT_EQ(n->steps.size(), 6u);
    EXPECT_EQ(n->steps[5].kind, EventStepKind::WaitForGameObjectState);
    EXPECT_EQ(n->steps[5].goEntry, B::GO_GOLEM_DOOR_N);
    EXPECT_EQ(n->steps[5].wantState, B::GO_STATE_LIT_OR_OPEN);
}

// Deadmines Defias Cannon: walk to the cannon, fire it (Custom hook 2 casts the
// gunpowder spell at GO 16398), then hold until the Iron Clad Door (16397) opens.
TEST(DungeonEventRegistryTest, DeadminesCannonEventShape)
{
    DungeonEvent const* e = DungeonEventRegistry::Find(36, 1);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    EXPECT_EQ(e->orderIndex, 3u);  // between Gilnid (2) and Mr. Smite (3)
    EXPECT_TRUE(e->persistent);
    EXPECT_TRUE(e->required);

    ASSERT_EQ(e->steps.size(), 3u);

    // 1. step onto the cannon.
    EXPECT_EQ(e->steps[0].kind, EventStepKind::MoveTo);
    EXPECT_FLOAT_EQ(e->steps[0].x, -107.56f);

    // 2. fire it (Custom -> FireDefiasCannon hook id 2).
    EXPECT_EQ(e->steps[1].kind, EventStepKind::Custom);
    EXPECT_EQ(e->steps[1].hookId, 2u);

    // 3. hold until the Iron Clad Door opens (GO_STATE_ACTIVE_ALTERNATIVE).
    EXPECT_EQ(e->steps[2].kind, EventStepKind::WaitForGameObjectState);
    EXPECT_EQ(e->steps[2].goEntry, 16397u);
    EXPECT_EQ(e->steps[2].wantState, 2u);
    EXPECT_EQ(e->steps[2].timeoutMs, 30000u);
}

// Wailing Caverns drop to Lord Serpentis: settle on the lip, then jump the
// off-mesh gap onto Serpentis's shelf. Persistent (the drop is one-way; a rewind
// would walk back to the now-unreachable lip).
TEST(DungeonEventRegistryTest, WailingCavernsSerpentisDropEventShape)
{
    DungeonEvent const* e = DungeonEventRegistry::Find(43, 1);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    EXPECT_EQ(e->orderIndex, 7u);  // doc-only: the drop's key, between Skum (6) and Serpentis (8)
    EXPECT_TRUE(e->persistent);
    EXPECT_TRUE(e->required);

    ASSERT_EQ(e->steps.size(), 2u);

    // 1. settle on the jump lip.
    EXPECT_EQ(e->steps[0].kind, EventStepKind::MoveTo);
    EXPECT_FLOAT_EQ(e->steps[0].x, -290.65567f);
    EXPECT_FLOAT_EQ(e->steps[0].radius, 3.0f);

    // 2. leap onto the landing shelf.
    EXPECT_EQ(e->steps[1].kind, EventStepKind::Jump);
    EXPECT_FLOAT_EQ(e->steps[1].x, -285.45773f);
    EXPECT_FLOAT_EQ(e->steps[1].y, 4.021016f);
    EXPECT_FLOAT_EQ(e->steps[1].z, -63.919395f);
    EXPECT_FLOAT_EQ(e->steps[1].radius, 5.0f);
}

// Wailing Caverns return-fall (event 3, the full clear): off Verdan's shelf down
// the narrow shaft to the lower caverns. Settle on the lip, then DropInHole: glide
// over the open shaft mouth and fall pure-vertical into the pool (the instance's
// Slow Fall copy makes the fall harmless). Persistent (the drop is one-way; a
// rewind would walk back to the now-unreachable lip).
TEST(DungeonEventRegistryTest, WailingCavernsReturnFallEventShape)
{
    DungeonEvent const* e = DungeonEventRegistry::Find(43, 3);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    EXPECT_EQ(e->orderIndex, 10u);  // doc-only: after Verdan (9), before Mutanus (11)
    EXPECT_TRUE(e->persistent);
    EXPECT_TRUE(e->required);

    ASSERT_EQ(e->steps.size(), 2u);

    // 1. settle on the lip (so stepIndex reaches 1, the persistence sticky).
    EXPECT_EQ(e->steps[0].kind, EventStepKind::MoveTo);
    EXPECT_FLOAT_EQ(e->steps[0].x, -55.89f);
    EXPECT_FLOAT_EQ(e->steps[0].radius, 4.0f);

    // 2. drop: x/y/z is the over-hole nudge target; landX/Y/Z the deep-floor
    //    landing the leader falls onto and the followers teleport to.
    EventStep const& drop = e->steps[1];
    EXPECT_EQ(drop.kind, EventStepKind::DropInHole);
    EXPECT_FLOAT_EQ(drop.x, -49.5f);
    EXPECT_FLOAT_EQ(drop.y, 47.6f);
    EXPECT_FLOAT_EQ(drop.z, -29.0f);
    EXPECT_FLOAT_EQ(drop.landX, -49.5f);
    EXPECT_FLOAT_EQ(drop.landY, 47.6f);
    EXPECT_FLOAT_EQ(drop.landZ, -105.83f);
}

// The Slave Pens (547) post-Mennu drop: a single TeleportParty step that
// relocates the whole party across a one-way navmesh break (ramp ledge -> lower
// level). Anchored on the ledge objective, NOT persistent (the teleport is one
// synchronous tick, idempotent on restart). x/y/z is the ledge checkpoint;
// landX/Y/Z the lower landing the party is teleported to.
TEST(DungeonEventRegistryTest, SlavePensDropDownEventShape)
{
    DungeonEvent const* e = DungeonEventRegistry::Find(547, 1);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    EXPECT_EQ(e->orderIndex, 1u);  // between Mennu (bit 0) and Rokmar (bit 1)
    EXPECT_FALSE(e->persistent);
    EXPECT_TRUE(e->required);

    ASSERT_EQ(e->steps.size(), 1u);
    EventStep const& tp = e->steps[0];
    EXPECT_EQ(tp.kind, EventStepKind::TeleportParty);
    EXPECT_FLOAT_EQ(tp.x, -186.52f);
    EXPECT_FLOAT_EQ(tp.y, -412.79f);
    EXPECT_FLOAT_EQ(tp.z, 55.32f);
    EXPECT_FLOAT_EQ(tp.landX, -209.02f);
    EXPECT_FLOAT_EQ(tp.landY, -384.32f);
    EXPECT_FLOAT_EQ(tp.landZ, 8.53f);
    // Gate radius is generous so the objective arrival always satisfies it (no
    // mid-ramp teleport). Must comfortably exceed the objective's 6yd arrive
    // radius.
    EXPECT_GT(tp.radius, 6.0f);

    // Anchored, so it is not in the map's conditional set.
    EXPECT_TRUE(DungeonEventRegistry::Conditional(547).empty());
}

// The Underbog (546) post-Ghaz'an drop: a TWO-hop TeleportParty with a 10s pause
// between, relocating the party down a tiered navmesh break (upper ledge -> mid
// landing -> lower landing). Anchored on the ledge objective and PERSISTENT (the
// first hop moves the leader far from the anchor, so the at-objective trigger
// must stay sticky for the Wait + second hop to run).
TEST(DungeonEventRegistryTest, UnderbogDropDownEventShape)
{
    DungeonEvent const* e = DungeonEventRegistry::Find(546, 1);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    EXPECT_EQ(e->orderIndex, 2u);  // between Ghaz'an (bit 1) and Swamplord (bit 2)
    EXPECT_TRUE(e->persistent);
    EXPECT_TRUE(e->required);

    ASSERT_EQ(e->steps.size(), 3u);

    // Hop 1: upper ledge -> mid landing.
    EventStep const& hop1 = e->steps[0];
    EXPECT_EQ(hop1.kind, EventStepKind::TeleportParty);
    EXPECT_FLOAT_EQ(hop1.x, 274.72f);
    EXPECT_FLOAT_EQ(hop1.y, -462.60f);
    EXPECT_FLOAT_EQ(hop1.z, 81.37f);
    EXPECT_FLOAT_EQ(hop1.landX, 333.63f);
    EXPECT_FLOAT_EQ(hop1.landY, -471.46f);
    EXPECT_FLOAT_EQ(hop1.landZ, 52.10f);
    EXPECT_GT(hop1.radius, 6.0f);  // comfortably exceeds the 6yd objective arrive

    // Pause between hops.
    EventStep const& wait = e->steps[1];
    EXPECT_EQ(wait.kind, EventStepKind::Wait);
    EXPECT_EQ(wait.durationMs, 10000u);

    // Hop 2: mid landing (the prior hop's landing, now the checkpoint) -> lower.
    EventStep const& hop2 = e->steps[2];
    EXPECT_EQ(hop2.kind, EventStepKind::TeleportParty);
    EXPECT_FLOAT_EQ(hop2.x, 333.63f);
    EXPECT_FLOAT_EQ(hop2.y, -471.46f);
    EXPECT_FLOAT_EQ(hop2.z, 52.10f);
    EXPECT_FLOAT_EQ(hop2.landX, 355.71f);
    EXPECT_FLOAT_EQ(hop2.landY, -471.68f);
    EXPECT_FLOAT_EQ(hop2.landZ, 24.32f);

    // Anchored, so it is not itself in the map's conditional set — which is not
    // empty: 546 also carries the conditional "Send Ghaz'an up to his platform".
    for (DungeonEvent const* c : DungeonEventRegistry::Conditional(546))
        EXPECT_NE(c->id, 1u) << "the drop-down chain must stay Anchored";
}

// Stratholme (329) dead-side "Baron run": the persistent Slaughterhouse chain
// (eventId 4), anchored at Ramstein's DBC bit 11 (after the ziggurats + Barthilas,
// before Baron 12). Abominations+Ramstein (one ClearRadius) -> wait+clear undead
// wave (ClearRadius) -> wait+kill guard wave (KillCreatureEngage, since the
// guards post far off and a bot-centred ClearRadius can't see them) -> gate on
// the Baron door opening. Slaughter progress isn't exposed via GetData, so the
// phase barriers are the monotonic doors (combat-gap proof), not transient
// creature checks.
TEST(DungeonEventRegistryTest, StratholmeSlaughterhouseEventShape)
{
    DungeonEvent const* e = DungeonEventRegistry::Find(329, 4);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    EXPECT_EQ(e->orderIndex, 11u);  // Ramstein's bit, between Barthilas (10) and Baron (12)
    EXPECT_TRUE(e->persistent);
    EXPECT_TRUE(e->required);

    ASSERT_EQ(e->steps.size(), 9u);

    // 1. clear the hall of the pre-spawned abominations (bulk).
    EXPECT_EQ(e->steps[0].kind, EventStepKind::ClearRadius);
    EXPECT_TRUE(e->steps[0].engage);
    EXPECT_FLOAT_EQ(e->steps[0].x, 4032.0f);
    EXPECT_FLOAT_EQ(e->steps[0].y, -3415.0f);

    // 1b/1c. actively seek any straggler abomination the centre clear couldn't
    //    reach (Bile Spewer 10416 / Venom Belcher 10417) — a bot-centred,
    //    reachability-filtered ClearRadius can leave far ones, and Ramstein spawns
    //    only when EVERY abomination dies (issue #5).
    EXPECT_EQ(e->steps[1].kind, EventStepKind::KillCreature);
    EXPECT_TRUE(e->steps[1].engage);
    EXPECT_EQ(e->steps[1].creatureEntry, 10416u);
    EXPECT_EQ(e->steps[2].kind, EventStepKind::KillCreature);
    EXPECT_TRUE(e->steps[2].engage);
    EXPECT_EQ(e->steps[2].creatureEntry, 10417u);

    // 1d. all abominations dead -> seek + kill the summoned Ramstein (10439).
    EXPECT_EQ(e->steps[3].kind, EventStepKind::KillCreature);
    EXPECT_TRUE(e->steps[3].engage);
    EXPECT_EQ(e->steps[3].creatureEntry, 10439u);

    // 2. wave 1: gate on the side gate Ramstein's death opens (monotonic), then
    //    ClearRadius whatever of the wave is left. NOT WaitForSpawn(Mindless
    //    11030): that needs an out-of-combat tick while the wave is alive, and the
    //    wave holds the party in combat until it is dead — five of five failures
    //    in sk-20261003-174711 sat on it with the wave long gone.
    EXPECT_EQ(e->steps[4].kind, EventStepKind::WaitForGameObjectState);
    EXPECT_EQ(e->steps[4].goEntry, 175358u);
    EXPECT_EQ(e->steps[4].wantState, 0u);
    EXPECT_GT(e->steps[4].radius, 75.0f);  // ~75yd west of the hall centre
    EXPECT_EQ(e->steps[5].kind, EventStepKind::ClearRadius);

    // 3. wave 2: wait for the black guards, then actively seek+kill them
    //    (KillCreatureEngage) — they post far off, so a bot-centred ClearRadius
    //    can't see them.
    EXPECT_EQ(e->steps[6].kind, EventStepKind::WaitForSpawn);
    EXPECT_EQ(e->steps[6].creatureEntry, 10394u);
    EXPECT_EQ(e->steps[7].kind, EventStepKind::KillCreature);
    EXPECT_EQ(e->steps[7].creatureEntry, 10394u);

    // 4. monotonic completion gate: the Baron door (175796) opens when the guards
    //    die. GO_STATE_ACTIVE (0) = open.
    EXPECT_EQ(e->steps[8].kind, EventStepKind::WaitForGameObjectState);
    EXPECT_EQ(e->steps[8].goEntry, 175796u);
    EXPECT_EQ(e->steps[8].wantState, 0u);
    EXPECT_GT(e->steps[8].radius, 100.0f);  // reaches the door from across the hall

    // ...and the same door completes the whole chain from ANY step: the party
    // fights these waves reactively (outside the arrival radius, with the event
    // engine dormant in combat), so the chain must converge however far the
    // world ran ahead of it.
    EXPECT_EQ(e->completeGoEntry, 175796u);
    EXPECT_EQ(e->completeGoState, 0u);
    EXPECT_GT(e->completeGoRadius, 100.0f);
}

// Stratholme (329) live side: Grand Crusader Dathrohan -> Balnazzar (eventId 5),
// anchored at the Dathrohan objective (bit 6, after Galford). Balnazzar (10813)
// has no spawn — he is Dathrohan (10812) after an UpdateEntry at 40% HP — so two
// KillCreatureEngage steps: pull 10812 (Done when he transforms away), then hold
// on 10813 until he's dead. Non-persistent: both steps are idempotent kill-gates.
TEST(DungeonEventRegistryTest, StratholmeDathrohanBalnazzarEventShape)
{
    DungeonEvent const* e = DungeonEventRegistry::Find(329, 5);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    EXPECT_EQ(e->orderIndex, 6u);  // Balnazzar's DBC bit, right after Galford (5)
    EXPECT_FALSE(e->persistent);
    EXPECT_TRUE(e->required);

    ASSERT_EQ(e->steps.size(), 2u);

    // 1. seek + engage Dathrohan; Done once he UpdateEntry's away (no live 10812).
    EXPECT_EQ(e->steps[0].kind, EventStepKind::KillCreature);
    EXPECT_TRUE(e->steps[0].engage);
    EXPECT_EQ(e->steps[0].creatureEntry, 10812u);

    // 2. finish the transformed Balnazzar; Done when 10813 is dead.
    EXPECT_EQ(e->steps[1].kind, EventStepKind::KillCreature);
    EXPECT_TRUE(e->steps[1].engage);
    EXPECT_EQ(e->steps[1].creatureEntry, 10813u);
}

// The three ziggurat acolyte clears (eventIds 1/2/3) are conditional events
// (conditions 5/6/7) that fire when a ziggurat door is open but the chamber not
// yet cleared: a ClearRadius of the acolyte chamber, then the crystal-repair
// hook (44/45/46) that holds until the state reads 2. Latching on the clear
// alone hid a spent Ash'ari Crystal (state stuck at 1, Slaughter Square gates
// shut forever — tr-20261003-200149-149). Timmy's pre-clear (id 6) stays a
// single ClearRadius.
TEST(DungeonEventConditional, StratholmeZigguratAcolyteEvents)
{
    std::vector<DungeonEvent const*> str = DungeonEventRegistry::Conditional(329);
    // the 3 ziggurats + Timmy's pack pre-clear (id 6) + the trap-alley pit rescue
    // (id 7, t/TestStratTrapAlley); the Slaughterhouse is anchored
    ASSERT_EQ(str.size(), 5u);
    for (DungeonEvent const* e : str)
    {
        if (e->id == 7)
            continue;
        EXPECT_EQ(e->activation, EventActivation::Conditional);
        EXPECT_TRUE(e->required);
        ASSERT_FALSE(e->steps.empty());
        EXPECT_EQ(e->steps[0].kind, EventStepKind::ClearRadius);
        EXPECT_TRUE(e->steps[0].engage);
    }
    EXPECT_EQ(DungeonEventRegistry::Find(329, 6)->steps.size(), 1u);

    struct Zig { uint32 eventId; uint32 hookId; };
    for (Zig const z : { Zig{ 1, 44 }, Zig{ 2, 45 }, Zig{ 3, 46 } })
    {
        DungeonEvent const* e = DungeonEventRegistry::Find(329, z.eventId);
        ASSERT_NE(e, nullptr);
        ASSERT_EQ(e->steps.size(), 2u);
        EXPECT_EQ(e->steps[1].kind, EventStepKind::Custom);
        EXPECT_EQ(e->steps[1].hookId, z.hookId);
        EXPECT_TRUE(ObjectiveHookRegistry::Has(z.hookId));
    }

    // event id N maps to condition N+4 (1->5, 2->6, 3->7).
    for (uint32 id : {1u, 2u, 3u})
    {
        DungeonEvent const* e = DungeonEventRegistry::Find(329, id);
        ASSERT_NE(e, nullptr);
        EXPECT_TRUE(static_cast<bool>(e->condition));
    }

    // Each acolyte clear sorts in the panel just before the next anchor (so it
    // renders right after the boss whose door it follows, not dumped at the end):
    // zig1 -> before Nerub'enkan, zig2 -> before Maleki, zig3 -> before the
    // Slaughterhouse objective.
    EXPECT_EQ(DungeonEventRegistry::Find(329, 1)->panelGatesBossEntry, 10437u);
    EXPECT_EQ(DungeonEventRegistry::Find(329, 2)->panelGatesBossEntry, 10438u);
    EXPECT_EQ(DungeonEventRegistry::Find(329, 3)->panelGatesBossEntry,
              BossRosterRegistry::ObjectiveEntry(1));

    // Timmy's pre-clear (id 6) is conditional too and sorts in the panel just
    // before Timmy himself (10808).
    DungeonEvent const* timmy = DungeonEventRegistry::Find(329, 6);
    ASSERT_NE(timmy, nullptr);
    EXPECT_EQ(timmy->activation, EventActivation::Conditional);
    EXPECT_TRUE(static_cast<bool>(timmy->condition));
    EXPECT_EQ(timmy->panelGatesBossEntry, 10808u);

    // These are NOT room-aggro pre-clears (ClearRadius, not KillCreature(0)).
    EXPECT_FALSE(DungeonEventRegistry::HasRoomAggroEvent(329));
}

// Uldaman (70): the Ironaya seal: a conditional event that clears the Keystone
// hall, uses the Keystone, then waits for the Seal of Khaz'Mul to open. Ironaya
// fights in her chamber now (s7 #13 B): the event ends at the open Seal and the
// boss rung walks in to her (a conditional event is driven only while due). Proximity gates only the first
// activation: once due it stays due until the Seal opens, so a camp drag past SEAL_SCAN cannot latch it done
// (DIAG-1 A; a live condition, so the harness cannot assert it).
TEST(DungeonEventConditional, UldamanIronayaSeal)
{
    namespace U = DcUldaman;
    DungeonEvent const* e = DungeonEventRegistry::Find(U::MAP_ID, U::EVENT_SEAL);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Conditional);
    EXPECT_TRUE(static_cast<bool>(e->condition));
    EXPECT_TRUE(e->required);
    EXPECT_FALSE(e->repeatable);
    EXPECT_EQ(e->panelGatesBossEntry, U::NPC_IRONAYA);

    ASSERT_EQ(e->steps.size(), 4u);
    EXPECT_EQ(e->steps[0].kind, EventStepKind::ClearRadius);
    EXPECT_TRUE(e->steps[0].engage);
    EXPECT_FLOAT_EQ(e->steps[0].radius, 55.0f);
    // The hall's clear stays short of her chamber (she stands 61.6yd from its center).
    EXPECT_GT(std::hypot(U::IRONAYA_X - e->steps[0].x, U::IRONAYA_Y - e->steps[0].y), e->steps[0].radius);
    EXPECT_EQ(e->steps[1].kind, EventStepKind::MoveTo);
    EXPECT_EQ(e->steps[2].kind, EventStepKind::UseGameObject);
    EXPECT_EQ(e->steps[2].goEntry, 124371u);            // the Keystone
    EXPECT_EQ(e->steps[3].kind, EventStepKind::WaitForGameObjectState);
    EXPECT_EQ(e->steps[3].goEntry, 124372u);            // the Seal of Khaz'Mul
    EXPECT_EQ(e->steps[3].wantState, 0u);               // GO_STATE_ACTIVE (open)
    EXPECT_GE(e->steps[3].timeoutMs, 27000u + 10000u);  // the Keystone's 27s timer, with margin

    // Two conditional events on the map: the Seal and the room pre-clear gate.
    // The two altars and the Lost Dwarves are anchored events on objectives.
    EXPECT_EQ(DungeonEventRegistry::Conditional(U::MAP_ID).size(), 2u);
    EXPECT_FALSE(DungeonEventRegistry::IsRoomAggroPreClear(*e));
    EXPECT_TRUE(DungeonEventRegistry::HasRoomAggroEvent(U::MAP_ID));
}

// Hellfire Ramparts (543): the "Approach Vazruden" event — a CONDITIONAL +
// REPEATABLE single MoveTo that walks the tank onto the lower platform between
// the two Hellfire Sentries, whose deaths fly the summoned final boss down.
// Same summon-boss shape as RFD's "Approach Tuten'kash": the real boss (17537)
// is a TempSummon invisible to the live-boss spawn-store scan, so the repeatable
// MoveTo holds the tank on the trigger until aggro lands. Folded under Vazruden
// in the panel.
TEST(DungeonEventConditional, HellfireRampartsApproachVazruden)
{
    DungeonEvent const* e = DungeonEventRegistry::Find(543, 1);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Conditional);
    EXPECT_TRUE(static_cast<bool>(e->condition));
    EXPECT_TRUE(e->repeatable);
    EXPECT_EQ(e->panelGatesBossEntry, 17537u);  // folded under Vazruden

    ASSERT_EQ(e->steps.size(), 1u);
    EXPECT_EQ(e->steps[0].kind, EventStepKind::MoveTo);
    EXPECT_FLOAT_EQ(e->steps[0].x, -1378.0f);
    EXPECT_FLOAT_EQ(e->steps[0].y, 1718.0f);
    EXPECT_FLOAT_EQ(e->steps[0].radius, 6.0f);

    // It is the map's only conditional event, and not a room-aggro pre-clear.
    EXPECT_EQ(DungeonEventRegistry::Conditional(543).size(), 1u);
    EXPECT_FALSE(DungeonEventRegistry::IsRoomAggroPreClear(*e));
}

// Blood Furnace (542): Broggok's cell-door event — two CONDITIONAL + REPEATABLE
// events. Event 1 (condition 17) Use()s the "Cell Door Lever" once boss-nav has
// parked the tank by it, starting the four cell waves; event 2 (condition 18)
// holds the tank at the lever spot through the waves until the rear gate opens
// and Broggok becomes attackable. Both folded under Broggok in the panel.
TEST(DungeonEventConditional, BloodFurnaceBroggokCellDoor)
{
    DungeonEvent const* lever = DungeonEventRegistry::Find(542, 1);
    ASSERT_NE(lever, nullptr);
    EXPECT_EQ(lever->activation, EventActivation::Conditional);
    EXPECT_TRUE(static_cast<bool>(lever->condition));
    EXPECT_TRUE(lever->repeatable);
    EXPECT_EQ(lever->panelGatesBossEntry, 17380u);   // folded under Broggok

    ASSERT_EQ(lever->steps.size(), 1u);
    EXPECT_EQ(lever->steps[0].kind, EventStepKind::UseGameObject);
    EXPECT_EQ(lever->steps[0].goEntry, 181982u);     // Cell Door Lever
    EXPECT_FLOAT_EQ(lever->steps[0].radius, 35.0f);

    DungeonEvent const* hold = DungeonEventRegistry::Find(542, 2);
    ASSERT_NE(hold, nullptr);
    EXPECT_EQ(hold->activation, EventActivation::Conditional);
    EXPECT_TRUE(static_cast<bool>(hold->condition));
    EXPECT_TRUE(hold->repeatable);
    EXPECT_EQ(hold->panelGatesBossEntry, 17380u);    // folded under Broggok

    ASSERT_EQ(hold->steps.size(), 1u);
    EXPECT_EQ(hold->steps[0].kind, EventStepKind::MoveTo);
    EXPECT_FLOAT_EQ(hold->steps[0].x, 456.56f);
    EXPECT_FLOAT_EQ(hold->steps[0].y, 54.35f);
    EXPECT_FLOAT_EQ(hold->steps[0].radius, 6.0f);

    // Two conditional events on the map, neither a room-aggro pre-clear.
    EXPECT_EQ(DungeonEventRegistry::Conditional(542).size(), 2u);
    EXPECT_FALSE(DungeonEventRegistry::IsRoomAggroPreClear(*lever));
    EXPECT_FALSE(DungeonEventRegistry::IsRoomAggroPreClear(*hold));
}

// Uldaman (70): the Altar of the Keepers, an ANCHORED event on roster objective
// OBJ(1). Boss-nav delivers the tank into the hall; the event clears the live
// trash, steps onto the altar, casts its SEND_EVENT to wake the nearest Keeper,
// holds the trial to slot 8 DONE (rewinding when the trial reads dormant again:
// a wipe), then the kill gate and the Keepers' door. Persistent.
TEST(DungeonEventAnchored, UldamanStoneKeepers)
{
    namespace U = DcUldaman;
    DungeonEvent const* e = DungeonEventRegistry::Find(U::MAP_ID, U::EVENT_KEEPERS_ALTAR);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    EXPECT_EQ(e->orderIndex, static_cast<uint32>(U::ORDER_KEEPERS_ALTAR));
    EXPECT_TRUE(e->required);
    EXPECT_TRUE(e->persistent);
    EXPECT_EQ(e->gate, DcDifficultyGate::Any);

    ASSERT_EQ(e->steps.size(), 6u);
    EXPECT_EQ(e->steps[0].kind, EventStepKind::ClearRadius);  // clear live hall trash
    EXPECT_TRUE(e->steps[0].engage);
    EXPECT_FLOAT_EQ(e->steps[0].radius, 40.0f);
    EXPECT_FLOAT_EQ(e->steps[0].zBand, 15.0f);               // Archaedas's floor 25yd below stays out
    EXPECT_EQ(e->steps[1].kind, EventStepKind::MoveTo);
    EXPECT_EQ(e->steps[2].kind, EventStepKind::CastSpell);
    EXPECT_EQ(e->steps[2].spellId, 11568u);                  // Altar of The Keepers SEND_EVENT

    EventStep const& hold = e->steps[3];
    EXPECT_EQ(hold.kind, EventStepKind::MoveTo);
    EXPECT_EQ(hold.bossStateId, static_cast<int32>(U::SLOT_KEEPERS));
    EXPECT_EQ(hold.bossStateClearMask, DcBossStateBit(U::STATE_DONE));
    EXPECT_EQ(hold.restartOnBossStateMask, 0u);               // slot 8 never reads anything but DONE / NOT_STARTED
    EXPECT_EQ(hold.hookId, U::HOOK_KEEPERS_REARM);           // the rewind rides the trial state instead
    EXPECT_GE(hold.radius, 15.0f);                           // the Keepers stand 13.7-14.4yd out: no tug mid-trial
    EXPECT_TRUE(ObjectiveHookRegistry::Has(U::HOOK_KEEPERS_REARM));

    EXPECT_EQ(e->steps[4].kind, EventStepKind::KillCreature);
    EXPECT_EQ(e->steps[4].creatureEntry, 4857u);              // Stone Keeper
    EXPECT_EQ(e->steps[4].count, 4u);
    EXPECT_FALSE(e->steps[4].engage);                         // plain gate
    EXPECT_EQ(e->steps[5].kind, EventStepKind::WaitForGameObjectState);
    EXPECT_EQ(e->steps[5].goEntry, 124367u);                  // the Keepers' door
    EXPECT_EQ(e->steps[5].wantState, 0u);                     // GO_STATE_ACTIVE (open)

    // The rewind rule: only a dormant trial (before the altar, after a wipe).
    EXPECT_TRUE(U::KeepersTrialReset(U::TRIAL_DORMANT));
    EXPECT_FALSE(U::KeepersTrialReset(U::TRIAL_RUNNING));
    EXPECT_FALSE(U::KeepersTrialReset(U::TRIAL_DONE));
}

// Uldaman (70): the Altar of Archaedas, an ANCHORED event on roster objective
// OBJ(2). It steps onto the altar (the pocket past the lower Temple Door is cleared on the way in),
// fires its SEND_EVENT, and holds his whole fight: slot 7 back to NOT_STARTED
// (a wipe, or nobody on his floor at the wake) rewinds it to cast again.
TEST(DungeonEventAnchored, UldamanArchaedasAltar)
{
    namespace U = DcUldaman;
    DungeonEvent const* e = DungeonEventRegistry::Find(U::MAP_ID, U::EVENT_ARCH_ALTAR);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    EXPECT_EQ(e->orderIndex, static_cast<uint32>(U::ORDER_ARCH_ALTAR));
    EXPECT_TRUE(e->required);
    EXPECT_TRUE(e->persistent);

    // DIAG-1 B: no leading pocket clear (41yd off the altar it looped the event); the run clears the pocket on the
    // way in, so the event leads straight onto the altar.
    ASSERT_EQ(e->steps.size(), 4u);
    EXPECT_EQ(e->steps[0].kind, EventStepKind::MoveTo);
    EXPECT_EQ(e->steps[1].kind, EventStepKind::CastSpell);
    EXPECT_EQ(e->steps[1].spellId, 10340u);                  // Altar of Archaedas SEND_EVENT

    uint32 const reset = DcBossStateBit(U::STATE_NOT_STARTED) | DcBossStateBit(U::STATE_FAIL);
    EventStep const& woke = e->steps[2];
    EXPECT_EQ(woke.bossStateId, static_cast<int32>(U::SLOT_ARCHAEDAS));
    EXPECT_EQ(woke.bossStateClearMask, DcBossStateBit(U::STATE_IN_PROGRESS) | DcBossStateBit(U::STATE_DONE));
    EXPECT_EQ(woke.restartOnBossStateMask, reset);
    EventStep const& fight = e->steps[3];
    EXPECT_EQ(fight.bossStateId, static_cast<int32>(U::SLOT_ARCHAEDAS));
    EXPECT_EQ(fight.bossStateClearMask, DcBossStateBit(U::STATE_DONE));
    EXPECT_EQ(fight.restartOnBossStateMask, reset);
    EXPECT_EQ(DecideBossStateGate(U::STATE_IN_PROGRESS, fight.bossStateClearMask, fight.restartOnBossStateMask),
              BossStateGateVerdict::Hold);
    EXPECT_EQ(DecideBossStateGate(U::STATE_NOT_STARTED, fight.bossStateClearMask, fight.restartOnBossStateMask),
              BossStateGateVerdict::Restart);
    // The hold covers his chamber (the leash is 35yd round him; the altar is 8.5yd off him).
    EXPECT_GE(fight.radius, 35.0f - 8.5f);
}

// Garrison MoveTo (MoveToHoldUntilSpawn): a MoveTo step carrying a spawn-gate
// creature, so the executor holds at the point until that creature is up.
TEST(DungeonEventBuilderTest, MoveToHoldUntilSpawn)
{
    DungeonEvent e = EventBuilder(1, 1, "e")
                         .MoveTo(1.0f, 2.0f, 3.0f, 5.0f)
                         .MoveToHoldUntilSpawn(4.0f, 5.0f, 6.0f, 8.0f, /*until*/ 7275)
                         .Build();
    ASSERT_EQ(e.steps.size(), 2u);
    EXPECT_EQ(e.steps[0].kind, EventStepKind::MoveTo);
    EXPECT_EQ(e.steps[0].creatureEntry, 0u);  // plain MoveTo, no gate
    EXPECT_EQ(e.steps[1].kind, EventStepKind::MoveTo);
    EXPECT_EQ(e.steps[1].creatureEntry, 7275u);  // garrison gate
    EXPECT_TRUE(e.steps[1].wantAlive);
    EXPECT_EQ(e.steps[1].instanceDataId, -1);  // no instance gate on the spawn variant
}

// Garrison MoveTo, instance-data variant: a MoveTo carrying a monotonic phase
// gate (GetData(id) >= min), preferred for content the party kills mid-combat.
TEST(DungeonEventBuilderTest, MoveToHoldUntilInstanceData)
{
    DungeonEvent e = EventBuilder(1, 1, "e")
                         .MoveToHoldUntilInstanceData(1.0f, 2.0f, 3.0f, 10.0f,
                                                      /*dataId*/ 0, /*min*/ 7)
                         .Build();
    ASSERT_EQ(e.steps.size(), 1u);
    EXPECT_EQ(e.steps[0].kind, EventStepKind::MoveTo);
    EXPECT_EQ(e.steps[0].instanceDataId, 0);
    EXPECT_EQ(e.steps[0].instanceDataMin, 7u);
    EXPECT_EQ(e.steps[0].creatureEntry, 0u);  // instance gate, not a creature gate
}

// The builder's KillCreatureEngage marks the engage flag (vs plain KillCreature
// which only gates), and Timeout() tunes the last-added step's timeout.
TEST(DungeonEventBuilderTest, KillCreatureEngageAndTimeout)
{
    DungeonEvent e = EventBuilder(1, 1, "e")
                         .KillCreature(100)
                         .KillCreatureEngage(200)
                         .WaitForSpawn(300, true).Timeout(900000)
                         .Build();
    ASSERT_EQ(e.steps.size(), 3u);
    EXPECT_FALSE(e.steps[0].engage);
    EXPECT_TRUE(e.steps[1].engage);
    EXPECT_EQ(e.steps[1].creatureEntry, 200u);
    EXPECT_EQ(e.steps[2].timeoutMs, 900000u);
}

// UseItemAt carries the item, its use-spell, the RECEIPT gameobject and the
// anchor — and the GO means the opposite of what UseItemOnGO's does. There it is
// the TARGET of the cast; here it is the object the mechanic leaves BEHIND, which
// is what makes the step idempotent (the Culling of Stratholme's helper deletes
// the Suspicious Grain Crate and summons a Plagued one in its place, so there is
// no cast target to latch on afterwards).
TEST(DungeonEventBuilderTest, UseItemAtCarriesTheItemSpellReceiptAndAnchor)
{
    DungeonEvent e = EventBuilder(1, 1, "e")
                         .UseItemAt(/*itemId*/ 37888, /*spellId*/ 49590,
                                    /*receiptGoEntry*/ 190095,
                                    1579.42f, 621.45f, 99.73f)
                         .Timeout(120000)
                         .UseItemAt(37888, 49590, 190095, 1570.92f, 669.93f, 102.31f,
                                    /*radius*/ 6.0f)
                         .Build();
    ASSERT_EQ(e.steps.size(), 2u);

    EXPECT_EQ(e.steps[0].kind, EventStepKind::UseItemAt);
    EXPECT_EQ(e.steps[0].itemId, 37888u);
    EXPECT_EQ(e.steps[0].spellId, 49590u);
    EXPECT_EQ(e.steps[0].goEntry, 190095u);
    EXPECT_FLOAT_EQ(e.steps[0].x, 1579.42f);
    EXPECT_FLOAT_EQ(e.steps[0].y, 621.45f);
    EXPECT_FLOAT_EQ(e.steps[0].z, 99.73f);
    // radius 0 => the executor's own default arrival reach.
    EXPECT_FLOAT_EQ(e.steps[0].radius, 0.0f);
    EXPECT_EQ(e.steps[0].timeoutMs, 120000u);

    // An explicit radius overrides the default, and Timeout() tuned only the step
    // it followed.
    EXPECT_FLOAT_EQ(e.steps[1].radius, 6.0f);
    EXPECT_EQ(e.steps[1].timeoutMs, 0u);
}

// SkipIfTargetMissing / WaitTargetStill flag the last-added step's gossip bits.
TEST(DungeonEventBuilderTest, SkipIfTargetMissing)
{
    DungeonEvent e = EventBuilder(1, 1, "e")
                         .Gossip(100, 0)
                         .Gossip(200, 0).SkipIfTargetMissing().WaitTargetStill()
                         .Build();
    ASSERT_EQ(e.steps.size(), 2u);
    EXPECT_FALSE(e.steps[0].skipIfMissing);
    EXPECT_FALSE(e.steps[0].waitForStill);
    EXPECT_TRUE(e.steps[1].skipIfMissing);
    EXPECT_TRUE(e.steps[1].waitForStill);
}

// --- Milestone 2: conditional activation ----------------------------------

// Conditional() returns only EventActivation::Conditional events for the map.
// Sunken Temple (109) is anchored-only (forcefield ring anchors + statues etc.);
// Shadowfang Keep (33) has the conditional courtyard-door event; ZulFarrak (209)
// has three conditionals (the Zum'rah wake-up, the room pre-clears, the Antu'sul
// wake-up) alongside its five anchored.
TEST(DungeonEventConditional, ConditionalListFiltersByActivation)
{
    EXPECT_TRUE(DungeonEventRegistry::Conditional(109).empty());  // anchored only

    std::vector<DungeonEvent const*> zf = DungeonEventRegistry::Conditional(209);
    ASSERT_EQ(zf.size(), 3u);
    EXPECT_EQ(zf[0]->id, 3u);  // Wake Witch Doctor Zum'rah
    EXPECT_EQ(zf[1]->id, 4u);  // Clear the room (room-aggro pre-clear)
    EXPECT_EQ(zf[2]->id, 5u);  // Wake Antu'sul

    // SFK has the two faction-specific courtyard events (Alliance + Horde) plus
    // the Sorcerer's Gate voidwalker sweep.
    std::vector<DungeonEvent const*> sfk = DungeonEventRegistry::Conditional(33);
    ASSERT_EQ(sfk.size(), 3u);
    EXPECT_EQ(sfk[0]->id, 1u);
    EXPECT_TRUE(static_cast<bool>(sfk[0]->condition));  // Alliance
    EXPECT_EQ(sfk[1]->id, 2u);
    EXPECT_TRUE(static_cast<bool>(sfk[1]->condition));  // Horde
    EXPECT_EQ(sfk[2]->id, 3u);
    EXPECT_TRUE(static_cast<bool>(sfk[2]->condition));  // Arugal's Voidwalkers
    for (DungeonEvent const* e : sfk)
        EXPECT_EQ(e->activation, EventActivation::Conditional);
}

// Each SFK courtyard event: walk to the faction's cell lever, pull it (UseGO) to
// open the prison gate, gossip the freed prisoner (option 0), then wait for the
// Courtyard Door (18895) to open. Optional so a non-firing script degrades to the
// normal door-blocked stall instead of livelocking. Alliance frees Ashcrombe via
// lever 18901; Horde frees Adamant via lever 18900.
TEST(DungeonEventConditional, ShadowfangCourtyardEventShape)
{
    struct Faction { uint32 id; uint32 lever; uint32 prisoner; };
    for (Faction const& f : { Faction{1, 18901, 3850}, Faction{2, 18900, 3849} })
    {
        DungeonEvent const* e = DungeonEventRegistry::Find(33, f.id);
        ASSERT_NE(e, nullptr);
        EXPECT_EQ(e->activation, EventActivation::Conditional);
        EXPECT_FALSE(e->required);
        ASSERT_EQ(e->steps.size(), 5u);

        EXPECT_EQ(e->steps[0].kind, EventStepKind::MoveTo);  // to the lever

        EXPECT_EQ(e->steps[1].kind, EventStepKind::UseGameObject);
        EXPECT_EQ(e->steps[1].goEntry, f.lever);

        EXPECT_EQ(e->steps[2].kind, EventStepKind::Gossip);
        EXPECT_EQ(e->steps[2].creatureEntry, f.prisoner);
        EXPECT_EQ(e->steps[2].gossipOption, 0);

        EXPECT_EQ(e->steps[3].kind, EventStepKind::MoveTo);  // to the courtyard door

        EXPECT_EQ(e->steps[4].kind, EventStepKind::WaitForGameObjectState);
        EXPECT_EQ(e->steps[4].goEntry, 18895u);
        EXPECT_EQ(e->steps[4].wantState, 0u);  // GO_STATE_ACTIVE (open)
    }
}

// The Sorcerer's Gate (18972) is opened by 'Arugal's Voidwalker - On Just Died -
// Set GO State', not by the party. The gate wears an empty lock 85, so before
// this event the door-blocked action rated itself entitled and clicked it open
// inside the ~6s window between Fenrus dying and Arugal summoning the adds — the
// party walked out, the voidwalkers spawned behind it, and the run wedged.
//
// The shape that fixes it, and why each piece is load-bearing:
//   - an ARRIVAL step first, anchored on the summon ring, so the party is inside
//     the adds' 40yd Attack-Start radius when they appear (and so the event
//     can't false-latch "done" from across the map — the Stratholme #5 lint);
//   - a WaitForSpawn gate BEFORE the sweep, or the sweep certifies the empty
//     6s-window room clear and latches having killed nothing;
//   - the sweep entry-filtered to the voidwalkers, with a by-entry
//     KillCreatureEngage backstop for anything the position sweep can't see;
//   - Persistent, because the sweep is a real fight and a combat gap would
//     otherwise rewind a non-persistent event to step 0;
//   - Optional, so a wipe that burned the adds' 60s out-of-combat despawn
//     degrades to the door-blocked pause (which auto-resumes on open) instead
//     of a hard event stall.
TEST(DungeonEventConditional, ShadowfangSorcererGateVoidwalkerEventShape)
{
    DungeonEvent const* e = DungeonEventRegistry::Find(33, 3);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Conditional);
    EXPECT_TRUE(static_cast<bool>(e->condition));
    EXPECT_TRUE(e->persistent);
    EXPECT_FALSE(e->required);

    ASSERT_EQ(e->steps.size(), 5u);

    // 1. Arrival on the summon ring — never straight to the gate.
    EXPECT_EQ(e->steps[0].kind, EventStepKind::MoveTo);

    // 2. Wait for the adds to exist before judging the room.
    EXPECT_EQ(e->steps[1].kind, EventStepKind::WaitForSpawn);
    EXPECT_EQ(e->steps[1].creatureEntry, 4627u);  // Arugal's Voidwalker

    // 3. Sweep the ring, voidwalkers only.
    EXPECT_EQ(e->steps[2].kind, EventStepKind::ClearRadius);
    ASSERT_EQ(e->steps[2].entryFilter.size(), 1u);
    EXPECT_EQ(e->steps[2].entryFilter[0], 4627u);
    // The clear verdict is only trusted from within DC_EVENT_CLEAR_JUDGE_RADIUS
    // (12) of the centre, so the arrival radius must land the tank inside it.
    EXPECT_LE(e->steps[0].radius, 12.0f);

    // 4. By-entry backstop for anything the position sweep couldn't resolve.
    EXPECT_EQ(e->steps[3].kind, EventStepKind::KillCreature);
    EXPECT_TRUE(e->steps[3].engage);
    EXPECT_EQ(e->steps[3].creatureEntry, 4627u);

    // 5. Confirm the gate the voidwalkers' death opens.
    EXPECT_EQ(e->steps[4].kind, EventStepKind::WaitForGameObjectState);
    EXPECT_EQ(e->steps[4].goEntry, 18972u);  // Sorcerer's Gate
    EXPECT_EQ(e->steps[4].wantState, 0u);    // GO_STATE_ACTIVE (open)
}

// The synthetic latch key is pure, injective, and lives in a high range that
// can't collide with real creature/anchor entries.
TEST(DungeonEventConditional, ConditionalLatchKeyIsHighAndInjective)
{
    EXPECT_EQ(DungeonEventExecutor::ConditionalLatchKey(1),
              DungeonEventExecutor::ConditionalLatchKey(1));
    EXPECT_NE(DungeonEventExecutor::ConditionalLatchKey(1),
              DungeonEventExecutor::ConditionalLatchKey(2));
    EXPECT_GT(DungeonEventExecutor::ConditionalLatchKey(1), 1000000u);
}

// --- Milestone 3: room-aggro pre-clear -----------------------------------

// The Scarlet Monastery (189) room-aggro pre-clear is a Conditional gate
// (condition 3) with a single KillCreature step in "room-trash mode"
// (creatureEntry 0). It is required (hold the boss pull until the room is clear).
// It began as the stock Cathedral's pre-clear; the rework's rooms use it now.
TEST(DungeonEventRoomAggro, ScarletRoomAggroEventShape)
{
    DungeonEvent const* e = DungeonEventRegistry::Find(189, 1);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Conditional);
    EXPECT_TRUE(static_cast<bool>(e->condition));
    EXPECT_TRUE(e->required);
    ASSERT_EQ(e->steps.size(), 1u);
    EXPECT_EQ(e->steps[0].kind, EventStepKind::KillCreature);
    EXPECT_EQ(e->steps[0].creatureEntry, 0u);  // room-trash mode
}

// Scarlet Monastery (189): the hard mode triggers are human work (D4H's
// gravestones and blood rite, D8H's evidence pages, D14H's Torch; Herod's is a
// /taunt) and the sealed doors are the scripts' (Doan's Chamber Seal; Herod's
// Lever, unselectable while he fights; the High Inquisitor's Door and the Secret
// Door). No event step on the map may name one: DC clicks doors, chests and
// event-step objects only, so this is the whole of "bots never touch them". The
// one object an SM event clicks is the Chapel Door (the Last Stand's start).
TEST(DungeonEventScarletMonastery, NeverClicksAHardModeTriggerOrTheSeal)
{
    namespace S = DcScarletMonastery;
    auto const forbidden = [](uint32 go)
    {
        return (go >= S::GO_DESECRATION_FIRST && go <= S::GO_DESECRATION_LAST) ||
               (go >= S::GO_HERESY_PAGE_FIRST && go <= S::GO_HERESY_PAGE_LAST) || go == S::GO_CHAMBER_SEAL ||
               go == S::GO_TORCH || go == S::GO_SECRET_DOOR || go == S::GO_HERODS_LEVER ||
               go == S::GO_HERODS_DOOR || go == S::GO_HIGH_INQUISITOR_DOOR || go == S::GO_CHAPEL_LEVER;
    };
    EXPECT_TRUE(forbidden(301310) && forbidden(301314) && forbidden(301320) && forbidden(301323));
    EXPECT_TRUE(forbidden(97701) && forbidden(97700) && forbidden(101855) && forbidden(104600));
    std::vector<uint32> clicked;
    for (DungeonEvent const& e : DungeonEventRegistry::AllEvents())
    {
        if (e.mapId != S::MAP_ID)
            continue;
        for (EventStep const& step : e.steps)
        {
            EXPECT_FALSE(forbidden(step.goEntry)) << e.id << " names GO " << step.goEntry;
            if (step.goEntry)
                clicked.push_back(step.goEntry);
        }
    }
    EXPECT_EQ(clicked, std::vector<uint32>{ S::GO_CHAPEL_DOOR });

    // The script-owned doors are never opened by the generic door rung either.
    for (uint32 go : { S::GO_CHAMBER_SEAL, S::GO_HIGH_INQUISITOR_DOOR, S::GO_SECRET_DOOR })
        EXPECT_TRUE(DcEventDoorRegistry::IsScriptOnly(go)) << go;
}

// The Last Stand (STAGE-D13's DC contract). The Chapel Door's use starts it, so
// one anchored, persistent event owns the door: kill the landing's door
// Centurions, open the door, walk into the nave and hold there until slot 5
// (BOSS_LAST_STAND) reads DONE at Mograine's fall. Mograine is never pulled.
TEST(DungeonEventScarletMonastery, LastStandOpensTheChapelDoorAndHoldsTheNave)
{
    namespace S = DcScarletMonastery;
    DungeonEvent const* e = DungeonEventRegistry::Find(S::MAP_ID, S::EVENT_LAST_STAND);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    EXPECT_TRUE(e->persistent);
    EXPECT_TRUE(e->required);
    EXPECT_EQ(e->gate, DcDifficultyGate::Any);
    EXPECT_FALSE(DungeonEventRegistry::IsRoomAggroPreClear(*e));
    ASSERT_EQ(e->steps.size(), 4u);

    // 1. The landing's door Centurions (39993 / 39994 / 39996 / 39997, 11.9-16.9yd
    //    from the objective) before the door; the floor band keeps the lower
    //    garden (z 27.4) out.
    EventStep const& clear = e->steps[0];
    EXPECT_EQ(clear.kind, EventStepKind::ClearRadius);
    EXPECT_FLOAT_EQ(clear.x, S::LANDING_X);
    EXPECT_FLOAT_EQ(clear.y, S::LANDING_Y);
    struct Spot { float x, y, z; };
    for (Spot c : { Spot{ 1063.1f, 1382.2f, 30.85f }, Spot{ 1064.4f, 1387.3f, 30.85f },
                    Spot{ 1064.8f, 1410.8f, 30.85f }, Spot{ 1063.2f, 1415.9f, 30.85f } })
    {
        EXPECT_LT(std::hypot(c.x - clear.x, c.y - clear.y), clear.radius) << c.y;
        EXPECT_LE(std::fabs(c.z - clear.z), clear.zBand) << c.y;
    }
    EXPECT_GT(std::fabs(27.39f - clear.z), clear.zBand);

    // 2. The door: from the landing outside it (8yd west, in its opening).
    EventStep const& door = e->steps[1];
    EXPECT_EQ(door.kind, EventStepKind::UseGameObject);
    EXPECT_EQ(door.goEntry, S::GO_CHAPEL_DOOR);
    EXPECT_FALSE(door.reportUse);
    EXPECT_LT(S::LANDING_X, S::CHAPEL_DOOR_X);
    EXPECT_LT(std::hypot(S::LANDING_X - S::CHAPEL_DOOR_X, S::LANDING_Y - S::CHAPEL_DOOR_Y), door.radius);

    // 3-4. Into the nave and hold until the stand is DONE. The walk is a short hop
    //      down the center aisle and crosses the strip where the instance restarts
    //      a wiped stand; the hold keeps clear of Mograine on the altar steps.
    EventStep const& walk = e->steps[2];
    EventStep const& hold = e->steps[3];
    EXPECT_EQ(walk.kind, EventStepKind::MoveTo);
    EXPECT_EQ(hold.kind, EventStepKind::MoveTo);
    EXPECT_FLOAT_EQ(walk.x, hold.x);
    EXPECT_FLOAT_EQ(walk.y, hold.y);
    EXPECT_LT(std::hypot(walk.x - S::CHAPEL_DOOR_X, walk.y - S::CHAPEL_DOOR_Y), 40.0f);
    EXPECT_GT(walk.x, S::CROSSING_MAX_X);
    EXPECT_GE(S::CHAPEL_DOOR_Y, S::CROSSING_MIN_Y);
    EXPECT_LE(S::CHAPEL_DOOR_Y, S::CROSSING_MAX_Y);
    EXPECT_GE(walk.y, S::CROSSING_MIN_Y);
    EXPECT_LE(walk.y, S::CROSSING_MAX_Y);
    EXPECT_GT(std::hypot(hold.x - S::MOGRAINE_X, hold.y - S::MOGRAINE_Y), 45.0f);
    EXPECT_EQ(hold.bossStateId, S::SLOT_LAST_STAND);
    EXPECT_EQ(hold.bossStateClearMask, DcBossStateBit(S::STATE_DONE));
    EXPECT_EQ(hold.restartOnBossStateMask, 0u);
    EXPECT_EQ(hold.timeoutMs, S::LAST_STAND_TIMEOUT_MS);
    EXPECT_EQ(DecideBossStateGate(S::STATE_DONE, hold.bossStateClearMask, hold.restartOnBossStateMask),
              BossStateGateVerdict::Clear);
    for (uint32 state : { 0u, 1u, 2u })
        EXPECT_EQ(DecideBossStateGate(state, hold.bossStateClearMask, hold.restartOnBossStateMask),
                  BossStateGateVerdict::Hold) << state;

    // The door cluster is the event's alone: navigation never flags or opens it.
    EXPECT_TRUE(DcEventDoorRegistry::IsNavigationIgnored(S::GO_CHAPEL_DOOR));
    EXPECT_TRUE(DcEventDoorRegistry::IsNavigationIgnored(S::GO_CHAPEL_LEVER));
    // Herod's Door is the party's to open on the way in (keyless; never ignored).
    EXPECT_FALSE(DcEventDoorRegistry::IsNavigationIgnored(S::GO_HERODS_DOOR));
    EXPECT_FALSE(DcEventDoorRegistry::IsScriptOnly(S::GO_HERODS_DOOR));
    EXPECT_TRUE(DcEventDoorRegistry::IsKeyExempt(S::GO_HERODS_DOOR));
}

// Ragefire Chasm (389): the room pre-clear gate and nothing else. No event step
// names an object, so the heroic hard mode's Blood Shrine and pour spot, the stock
// Orb and the Searing Spike are never clicked; none of them is a door either, so
// no door rule may ever name one.
// The Stockade (34): the room pre-clear gate and Bazil's arrival, nothing else. No
// step names an object (the map has no door or lever) and no step is a Gossip: the
// dialogue guard's option arms the hard mode, a human's choice, and the hostages
// and guards are never a step's creature.
TEST(DungeonEventStockade, OnlyTheRoomGateAndBazilsArrivalAndNeverAGossip)
{
    namespace S = DcStockade;
    std::size_t count = 0;
    for (DungeonEvent const& e : DungeonEventRegistry::AllEvents())
    {
        if (e.mapId != S::MAP_ID)
            continue;
        ++count;
        EXPECT_TRUE(e.id == S::EVENT_ROOM_AGGRO || e.id == S::EVENT_BAZIL_ARRIVAL) << e.id;
        EXPECT_TRUE(e.required) << e.id;
        EXPECT_EQ(e.gate, DcDifficultyGate::Any) << e.id;
        for (EventStep const& step : e.steps)
        {
            EXPECT_EQ(step.goEntry, 0u) << e.id;
            EXPECT_NE(step.kind, EventStepKind::Gossip) << e.id;
            EXPECT_NE(step.kind, EventStepKind::EscortCreature) << e.id;
            EXPECT_NE(step.kind, EventStepKind::Custom) << e.id;
            for (uint32 friendly : { S::NPC_CAPTURED_GUARD, S::NPC_RESCUED_GUARD, S::NPC_DIALOGUE_GUARD })
                EXPECT_NE(step.creatureEntry, friendly) << e.id;
        }
    }
    EXPECT_EQ(count, 2u);
    EXPECT_TRUE(DungeonEventRegistry::HasRoomAggroEvent(S::MAP_ID));

    DungeonEvent const* gate = DungeonEventRegistry::Find(S::MAP_ID, S::EVENT_ROOM_AGGRO);
    ASSERT_NE(gate, nullptr);
    EXPECT_TRUE(DungeonEventRegistry::IsRoomAggroPreClear(*gate));
    EXPECT_TRUE(static_cast<bool>(gate->condition));

    DungeonEvent const* arrival = DungeonEventRegistry::Find(S::MAP_ID, S::EVENT_BAZIL_ARRIVAL);
    ASSERT_NE(arrival, nullptr);
    EXPECT_EQ(arrival->activation, EventActivation::Anchored);
    EXPECT_EQ(arrival->orderIndex, static_cast<uint32>(S::ORDER_BAZIL));
    EXPECT_FALSE(static_cast<bool>(arrival->condition));
}

TEST(DungeonEventRagefireChasm, OnlyTheRoomGateAndNoObjectIsEverClicked)
{
    namespace R = DcRagefireChasm;
    std::size_t count = 0;
    for (DungeonEvent const& e : DungeonEventRegistry::AllEvents())
    {
        if (e.mapId != R::MAP_ID)
            continue;
        ++count;
        EXPECT_EQ(e.id, R::EVENT_ROOM_AGGRO);
        EXPECT_TRUE(DungeonEventRegistry::IsRoomAggroPreClear(e));
        EXPECT_TRUE(static_cast<bool>(e.condition));
        EXPECT_TRUE(e.required);
        EXPECT_EQ(e.gate, DcDifficultyGate::Any);
        for (EventStep const& step : e.steps)
            EXPECT_EQ(step.goEntry, 0u) << e.id;
    }
    EXPECT_EQ(count, 1u);
    EXPECT_TRUE(DungeonEventRegistry::HasRoomAggroEvent(R::MAP_ID));

    for (uint32 go : { R::GO_BLOOD_FILLED_ORB, R::GO_BLOOD_SHRINE, R::GO_POUR_SPOT, R::GO_SEARING_SPIKE })
    {
        EXPECT_FALSE(DcEventDoorRegistry::IsNavigationIgnored(go)) << go;
        EXPECT_FALSE(DcEventDoorRegistry::IsScriptOnly(go)) << go;
        EXPECT_FALSE(DcEventDoorRegistry::IsKeyExempt(go)) << go;
    }
}

// Scholomance (289) has no event rows: the Viewing Room students are unattackable
// props, so the Marduk & Vectus room-aggro pre-clear is gone. Nothing for the
// clear to click either (the hard mode goobers are human-started).
TEST(DungeonEventRoomAggro, ScholomanceHasNoEvents)
{
    EXPECT_EQ(DungeonEventRegistry::Find(289, 1), nullptr);
    EXPECT_FALSE(DungeonEventRegistry::HasRoomAggroEvent(289));
}

// IsRoomAggroPreClear distinguishes the room-trash gate from the step-driven
// SFK gossip events and from anchored objectives — only the lone-KillCreature(0)
// Conditional shape qualifies, so HasRoomAggroEvent flags only those maps.
TEST(DungeonEventRoomAggro, PredicateAndHasRoomAggroEvent)
{
    DungeonEvent const* cath = DungeonEventRegistry::Find(189, 1);
    DungeonEvent const* sfk = DungeonEventRegistry::Find(33, 1);   // gossip event
    DungeonEvent const* st = DungeonEventRegistry::Find(109, 1);   // forcefield anchor
    ASSERT_NE(cath, nullptr);
    ASSERT_NE(sfk, nullptr);
    ASSERT_NE(st, nullptr);

    EXPECT_TRUE(DungeonEventRegistry::IsRoomAggroPreClear(*cath));
    EXPECT_FALSE(DungeonEventRegistry::IsRoomAggroPreClear(*sfk));
    // ST's forcefield is an Anchored ring-anchor event, not the lone
    // Conditional KillCreature(0) room-trash shape.
    EXPECT_FALSE(DungeonEventRegistry::IsRoomAggroPreClear(*st));

    EXPECT_TRUE(DungeonEventRegistry::HasRoomAggroEvent(189));
    EXPECT_FALSE(DungeonEventRegistry::HasRoomAggroEvent(33));   // gossip only
    EXPECT_FALSE(DungeonEventRegistry::HasRoomAggroEvent(109));  // anchored only
    EXPECT_FALSE(DungeonEventRegistry::HasRoomAggroEvent(0));

    // A non-Conditional KillCreature(0) (e.g. a hypothetical anchored row) is NOT
    // a room-aggro pre-clear — the activation guard matters.
    DungeonEvent anchored = EventBuilder(1, 1, "x").Anchored(0).KillCreature(0).Build();
    EXPECT_FALSE(DungeonEventRegistry::IsRoomAggroPreClear(anchored));
}

// --- Dire Maul (map 429), the rework ----------------------------------------

// The map's events, all of them: Ironbark (1), the Gordok doors (2, 3), the West
// Crescent doors (9, 10), the Warpwood sweep (11 to 17) and the room gate (18).
// The stock pylons (4 to 8) are retired. No step ever arms a hard mode: no object
// step names the Fel-Ripe Pod or the Arcane Limiter, the only Gossip is Ironbark
// the Redeemed's (never Kromcrush, whose gossip calls Da Court), and no step names
// Pimgib, Cho'Rush or the squad.
TEST(DungeonEventDireMaul, TheMapsEventsAndNoHardModeArming)
{
    namespace D = DcDireMaul;
    std::vector<uint32> ids;
    for (DungeonEvent const& e : DungeonEventRegistry::AllEvents())
    {
        if (e.mapId != D::MAP_ID)
            continue;
        ids.push_back(e.id);
        EXPECT_EQ(e.gate, DcDifficultyGate::Any) << e.id;
        for (EventStep const& step : e.steps)
        {
            EXPECT_NE(step.goEntry, D::GO_FEL_RIPE_POD) << e.id;
            EXPECT_NE(step.goEntry, D::GO_ARCANE_LIMITER) << e.id;
            EXPECT_NE(step.goEntry, D::GO_CRESCENT_DOOR_NORTH) << e.id << ": the sealed door";
            EXPECT_NE(step.kind, EventStepKind::EscortCreature) << e.id;
            EXPECT_NE(step.kind, EventStepKind::Custom) << e.id;
            if (step.kind == EventStepKind::Gossip)
                EXPECT_EQ(step.creatureEntry, D::NPC_IRONBARK_REDEEMED) << e.id;
            for (uint32 never : { D::NPC_KROMCRUSH, D::NPC_PIMGIB, D::NPC_CHORUSH, D::NPC_SQUAD_FIRST,
                                  D::NPC_SQUAD_LAST, D::NPC_COURT_REAVER })
                EXPECT_NE(step.creatureEntry, never) << e.id;
        }
    }
    std::sort(ids.begin(), ids.end());
    std::vector<uint32> const expected = { 1, 2, 3, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18 };
    EXPECT_EQ(ids, expected);
    for (uint32 id = D::RETIRED_EVENT_FIRST; id <= D::RETIRED_EVENT_LAST; ++id)
        EXPECT_EQ(DungeonEventRegistry::Find(D::MAP_ID, id), nullptr) << "retired pylon event " << id;

    EXPECT_TRUE(DungeonEventRegistry::HasRoomAggroEvent(D::MAP_ID));
    DungeonEvent const* gate = DungeonEventRegistry::Find(D::MAP_ID, D::EVENT_ROOM_AGGRO);
    ASSERT_NE(gate, nullptr);
    EXPECT_TRUE(DungeonEventRegistry::IsRoomAggroPreClear(*gate));
    EXPECT_TRUE(static_cast<bool>(gate->condition));
}

// East: Ironbark gossips once, then the tank holds while he walks to the door and
// opens it to state 2 (GO_STATE_ACTIVE_ALTERNATIVE). Persistent (no re-gossip after
// a combat gap) and Optional.
TEST(DungeonEventAnchored, DireMaulEastIronbarkShape)
{
    namespace D = DcDireMaul;
    DungeonEvent const* e = DungeonEventRegistry::Find(D::MAP_ID, D::EVENT_IRONBARK);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    EXPECT_TRUE(e->persistent);
    EXPECT_FALSE(e->required);
    ASSERT_EQ(e->steps.size(), 2u);
    EXPECT_EQ(e->steps[0].kind, EventStepKind::Gossip);
    EXPECT_EQ(e->steps[0].creatureEntry, D::NPC_IRONBARK_REDEEMED);
    EXPECT_EQ(e->steps[1].kind, EventStepKind::WaitForGameObjectState);
    EXPECT_EQ(e->steps[1].goEntry, D::GO_CONSERVATORY_DOOR);
    EXPECT_EQ(e->steps[1].wantState, 2u);
    EXPECT_GE(e->steps[1].radius, 200.0f) << "the door is ~187yd east of Ironbark";
}

// West: the Warpwood entrance is swept by seven small ClearRadius-only Anchored
// waypoints (events 11 to 17), ordered first. Small radius (the tank fights the
// closing pack in place); no object step.
TEST(DungeonEventAnchored, DireMaulWestEntranceSweepShape)
{
    namespace D = DcDireMaul;
    for (uint32 id = D::EVENT_SWEEP_FIRST; id <= D::EVENT_SWEEP_LAST; ++id)
    {
        DungeonEvent const* e = DungeonEventRegistry::Find(D::MAP_ID, id);
        ASSERT_NE(e, nullptr) << "missing entrance sweep event " << id;
        EXPECT_EQ(e->activation, EventActivation::Anchored);
        EXPECT_TRUE(e->persistent);
        EXPECT_FALSE(e->required);  // Optional
        ASSERT_EQ(e->steps.size(), 1u);
        EXPECT_EQ(e->steps[0].kind, EventStepKind::ClearRadius);
        EXPECT_GT(e->steps[0].radius, 30.0f);
        EXPECT_LT(e->steps[0].radius, 60.0f);  // small -> fight in place
        EXPECT_GT(e->steps[0].zBand, 0.0f) << "keeps the z+28 Highborne out";
        EXPECT_GT(e->steps[0].timeoutMs, 30000u);
    }
}

// The on-path doors (Gordok 2 / 3, West Crescent 9 / 10) are Conditional UseGO +
// WaitForGameObjectState events, so they preempt the door-blocked stall. The West
// Crescent doors open freely in the rework; the events stay as the backstop.
TEST(DungeonEventConditional, DireMaulOnPathDoorEventShape)
{
    namespace D = DcDireMaul;
    struct Door { uint32 eventId; uint32 goEntry; uint32 panelBoss; };
    for (Door const& d : { Door{ D::EVENT_COURTYARD_DOOR, D::GO_GORDOK_COURTYARD, D::NPC_FENGUS },
                           Door{ D::EVENT_INNER_DOOR, D::GO_GORDOK_INNER, D::NPC_SLIPKIK },
                           Door{ D::EVENT_CRESCENT_LOWER, D::GO_CRESCENT_DOOR_WEST, D::NPC_TENDRIS },
                           Door{ D::EVENT_CRESCENT_UPPER, D::GO_CRESCENT_DOOR_WEST_2, D::NPC_KALENDRIS } })
    {
        DungeonEvent const* e = DungeonEventRegistry::Find(D::MAP_ID, d.eventId);
        ASSERT_NE(e, nullptr) << "missing door event " << d.eventId;
        EXPECT_EQ(e->activation, EventActivation::Conditional);
        EXPECT_TRUE(static_cast<bool>(e->condition));
        EXPECT_FALSE(e->required);  // Optional
        EXPECT_EQ(e->panelSortAfterBossEntry, d.panelBoss);
        ASSERT_EQ(e->steps.size(), 2u);
        EXPECT_EQ(e->steps[0].kind, EventStepKind::UseGameObject);
        EXPECT_EQ(e->steps[0].goEntry, d.goEntry);
        EXPECT_EQ(e->steps[1].kind, EventStepKind::WaitForGameObjectState);
        EXPECT_EQ(e->steps[1].goEntry, d.goEntry);
        EXPECT_EQ(e->steps[1].wantState, 0u);  // GO_STATE_ACTIVE (open)
    }
}

// Wailing Caverns FINALE, the rework: the stock Disciple escort (event 2) is
// RETIRED (the rework's Disciple flies to the ritual spot by himself), and the
// awakening is two CONDITIONAL + REPEATABLE events folded under Mutanus: the wake
// (event 5) gossips the Waiting menu's ordinal 0, "Wake him." (the only option a
// bot is shown), and the ritual (event 6) holds the party in the chamber until
// Mutanus is up. Repeatable, never latched: a ritual nobody stayed in, or a wipe,
// sends the awakening back to Waiting and the wake is due again.
TEST(DungeonEventRegistryTest, WailingCavernsDiscipleEscortIsRetired)
{
    EXPECT_EQ(DungeonEventRegistry::Find(43, 2), nullptr);
    for (DungeonEvent const& ev : DungeonEventRegistry::AllEvents())
    {
        if (ev.mapId != 43)
            continue;
        for (EventStep const& s : ev.steps)
            EXPECT_NE(s.kind, EventStepKind::EscortCreature) << ev.name;
    }
}

TEST(DungeonEventConditional, WailingCavernsWakeGossipsTheDiscipleOptionZero)
{
    DungeonEvent const* e = DungeonEventRegistry::Find(43, 5);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Conditional);
    EXPECT_TRUE(static_cast<bool>(e->condition));
    EXPECT_TRUE(e->repeatable);
    EXPECT_TRUE(e->required);
    EXPECT_EQ(e->panelGatesBossEntry, 3654u);   // Mutanus: a pending summon, never a "not spawned" stall
    EXPECT_FLOAT_EQ(e->summonHoldRadius, 35.0f);

    ASSERT_EQ(e->steps.size(), 1u);
    EventStep const& g = e->steps[0];
    EXPECT_EQ(g.kind, EventStepKind::Gossip);
    EXPECT_EQ(g.creatureEntry, 3678u);   // the Disciple of Naralex
    // "Wake him." by its ACTION (D9's kActionWake, GOSSIP_ACTION_INFO_DEF + 1), never
    // by position: the menu can also hold the hard mode (+ 2) and the stand-down (+ 3).
    EXPECT_EQ(g.gossipAction, 1001u);
    EXPECT_NE(g.gossipAction, 1002u);
    EXPECT_NE(g.gossipAction, 1003u);
    EXPECT_EQ(g.gossipOption, 0);
    EXPECT_FLOAT_EQ(g.radius, 30.0f);
}

TEST(EventBuilderTest, GossipByActionTagsOnlyTheLastGossipStep)
{
    DungeonEvent e = EventBuilder(1, 1, "g").Gossip(100, 0, 10.0f).GossipByAction(1001).Build();
    ASSERT_EQ(e.steps.size(), 1u);
    EXPECT_EQ(e.steps[0].gossipAction, 1001u);
    DungeonEvent plain = EventBuilder(1, 2, "p").Gossip(100, 1).Build();
    EXPECT_EQ(plain.steps[0].gossipAction, 0u);   // by position, as before
    DungeonEvent other = EventBuilder(1, 3, "w").Wait(10).GossipByAction(1001).Build();
    EXPECT_EQ(other.steps[0].gossipAction, 0u);   // not a Gossip step: ignored
}

TEST(DungeonEventConditional, WailingCavernsRitualWaitsForMutanus)
{
    DungeonEvent const* e = DungeonEventRegistry::Find(43, 6);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Conditional);
    EXPECT_TRUE(static_cast<bool>(e->condition));
    EXPECT_TRUE(e->repeatable);
    EXPECT_EQ(e->panelGatesBossEntry, 3654u);
    EXPECT_FLOAT_EQ(e->summonHoldRadius, 35.0f);

    ASSERT_EQ(e->steps.size(), 1u);
    EventStep const& w = e->steps[0];
    EXPECT_EQ(w.kind, EventStepKind::WaitForSpawn);
    EXPECT_EQ(w.creatureEntry, 3654u);
    EXPECT_TRUE(w.wantAlive);
    EXPECT_EQ(w.timeoutMs, 30000u);   // the 10 s ritual and margin; longer is a stuck scene
}

// Neither awakening event is due off its map, without a bot or with no run
// context (the predicate reads the run's next anchor and the instance).
TEST(DungeonEventConditional, WailingCavernsAwakeningIsNotDueWithoutARun)
{
    for (uint32 id : { 5u, 6u })
    {
        DungeonEvent const* e = DungeonEventRegistry::Find(43, id);
        ASSERT_NE(e, nullptr);
        EXPECT_FALSE(e->condition(nullptr, nullptr)) << id;
    }
}

// ZulFarrak Zum'rah wake-up (map 209, id 3). He spawns FRIENDLY (faction 35) and
// only turns hostile when someone crosses area trigger 962 — a client packet no
// bot sends for a non-teleport trigger, so an all-bot party deadlocks on a live
// but unattackable boss. CONDITIONAL (his state, not a travel anchor, decides) +
// REPEATABLE (a wipe restores faction 35, and a one-shot latch would leave the
// retry deadlocked). A single Custom step (hook 5) sets the faction the trigger's
// SmartAI row would have set; forging the packet was tried first and did not work
// live, so no MoveTo-onto-the-trigger step remains.
TEST(DungeonEventConditional, ZulFarrakZumrahWakeEventShape)
{
    DungeonEvent const* e = DungeonEventRegistry::Find(209, 3);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Conditional);
    EXPECT_TRUE(static_cast<bool>(e->condition));
    EXPECT_TRUE(e->repeatable);
    EXPECT_EQ(e->panelGatesBossEntry, 7271u);  // folds under Zum'rah in the panel

    ASSERT_EQ(e->steps.size(), 1u);
    EXPECT_EQ(e->steps[0].kind, EventStepKind::Custom);
    EXPECT_EQ(e->steps[0].hookId, 5u);
    EXPECT_TRUE(ObjectiveHookRegistry::Has(e->steps[0].hookId));
}

// --- DungeonEventProgress::BeginEvent -------------------------------------

// THE REGRESSION GATE FOR tr-20260910-073715-4, where the Culling of Stratholme
// Town Hall leg stalled on its FIRST tick instead of after the escort watchdog's
// 15-second dead-air window.
//
// Drive re-bases the per-activation clocks whenever the event id changes, but the
// two escort clocks used not to be among them. They are only ever stamped by
// escort PROGRESS, never by entering an escort, so a run whose second escort leg
// began eleven minutes after its first inherited an eleven-minute-old
// escortProgressMs — already far past DC_ESCORT_DEAD_AIR_MS before the new leg had
// looked at anything. The leg is entitled to its full grace; that is the whole
// point of a dead-air window rather than a flat timeout.
TEST(DungeonEventProgressTest, BeginEventRebasesTheEscortClocks)
{
    DungeonEventProgress p = Prog(/*eventId*/ 1, /*stepIndex*/ 3, /*stepStartMs*/ 1000);
    // Leg one ran long and left both escort clocks stamped.
    p.escortProgressMs = 1234;
    p.escortCombatWedgeMs = 5678;

    p.BeginEvent(/*newEventId*/ 2, /*now*/ 700000);

    EXPECT_EQ(p.escortProgressMs, 0u)
        << "the new event inherited the previous escort leg's dead-air clock — its"
           " first tick that cannot see the escortee will stall immediately instead"
           " of after the 15s window";
    EXPECT_EQ(p.escortCombatWedgeMs, 0u)
        << "the new event inherited the previous escort leg's combat-wedge clock,"
           " so a fresh escortee could be force-evaded on its first in-combat tick";

    // And it still does everything it did before.
    EXPECT_EQ(p.eventId, 2u);
    EXPECT_EQ(p.stepIndex, 0u);
    EXPECT_EQ(p.attempts, 0u);
    EXPECT_EQ(p.maxStepIndex, 0u);
    EXPECT_EQ(p.stepStartMs, 700000u);
    EXPECT_EQ(p.progressMs, 700000u);
}

// The clocks that OUTLIVE an event must survive it: instanceId is what detects a
// re-entered instance (a Reset, not a BeginEvent), and lastDriveMs is the gap
// detector that decides whether this activation is a continuation or a lapse.
// Zeroing either here would turn every event change into a false fresh-instance
// or false-lapse signal.
TEST(DungeonEventProgressTest, BeginEventLeavesCrossEventStateAlone)
{
    DungeonEventProgress p = Prog(1);
    p.instanceId = 42;
    p.lastDriveMs = 9999;
    p.relocationCombatHoldMs = 4321;

    p.BeginEvent(2, 700000);

    EXPECT_EQ(p.instanceId, 42u);
    EXPECT_EQ(p.lastDriveMs, 9999u);
    EXPECT_EQ(p.relocationCombatHoldMs, 4321u);
}

// --- any-of spawn gate (OrSpawnOf) ------------------------------------------
// A spawn whose entry the script rolls per instance (Karazhan's Opera cast) is
// waited on by listing every entry it may be; the gate clears on any of them.

TEST(EventBuilderAnyOfTest, OrSpawnOfWidensTheGarrisonGate)
{
    DungeonEvent const ev = EventBuilder(1, 1, "any-of")
                                .MoveToHoldUntilSpawn(1.0f, 2.0f, 3.0f, 5.0f, 100)
                                .OrSpawnOf({200, 300})
                                .Build();
    ASSERT_EQ(ev.steps.size(), 1u);
    std::vector<uint32> const gate = EventStepGateEntries(ev.steps[0]);
    ASSERT_EQ(gate.size(), 3u);
    for (uint32 entry : {100u, 200u, 300u})
        EXPECT_NE(std::find(gate.begin(), gate.end(), entry), gate.end()) << entry;
}

TEST(EventBuilderAnyOfTest, OrSpawnOfAppliesToWaitForSpawnToo)
{
    DungeonEvent const ev = EventBuilder(1, 1, "any-of")
                                .WaitForSpawn(100)
                                .OrSpawnOf({200})
                                .Build();
    EXPECT_EQ(EventStepGateEntries(ev.steps[0]), (std::vector<uint32>{100, 200}));
}

TEST(EventBuilderAnyOfTest, PlainGateIsTheSingleEntry)
{
    DungeonEvent const ev = EventBuilder(1, 1, "plain").WaitForSpawn(100).Build();
    EXPECT_EQ(EventStepGateEntries(ev.steps[0]), (std::vector<uint32>{100}));
    // A gate listing only alternatives (creatureEntry 0) still has entries.
    EventStep s;
    s.orEntries = {0, 7};
    EXPECT_EQ(EventStepGateEntries(s), (std::vector<uint32>{7}));
}

// --- boss-state garrison gate ---------------------------------------------
// A boss state is not monotonic (an evade puts it back to NOT_STARTED, a wipe to
// FAIL), so the gate takes a set of states to clear on and a set that rewinds the
// event. EncounterState values: NOT_STARTED 0, IN_PROGRESS 1, FAIL 2, DONE 3.

TEST(EventBuilderBossStateTest, GarrisonCarriesSlotAndMasks)
{
    DungeonEvent const ev = EventBuilder(1, 1, "boss state")
                                .MoveToHoldUntilBossState(1.0f, 2.0f, 3.0f, 8.0f, 4,
                                                          DcBossStateBit(3))
                                .RestartOnBossState(DcBossStateBit(2))
                                .Build();
    ASSERT_EQ(ev.steps.size(), 1u);
    EventStep const& s = ev.steps[0];
    EXPECT_EQ(s.kind, EventStepKind::MoveTo);
    EXPECT_EQ(s.bossStateId, 4);
    EXPECT_EQ(s.bossStateClearMask, DcBossStateBit(3));
    EXPECT_EQ(s.restartOnBossStateMask, DcBossStateBit(2));
    // No other gate is armed by it.
    EXPECT_EQ(s.creatureEntry, 0u);
    EXPECT_EQ(s.instanceDataId, -1);
    EXPECT_EQ(s.persistentDataId, -1);
}

TEST(EventBuilderBossStateTest, PlainGarrisonHasNoBossStateGate)
{
    DungeonEvent const ev = EventBuilder(1, 1, "plain").MoveTo(1.0f, 2.0f, 3.0f).Build();
    EXPECT_EQ(ev.steps[0].bossStateId, -1);
}

TEST(EventBuilderBossStateTest, GateVerdicts)
{
    uint32 const clear = DcBossStateBit(3);                        // DONE
    uint32 const restart = DcBossStateBit(0) | DcBossStateBit(2);  // NOT_STARTED, FAIL
    EXPECT_EQ(DecideBossStateGate(3, clear, restart), BossStateGateVerdict::Clear);
    EXPECT_EQ(DecideBossStateGate(1, clear, restart), BossStateGateVerdict::Hold);
    EXPECT_EQ(DecideBossStateGate(2, clear, restart), BossStateGateVerdict::Restart);
    EXPECT_EQ(DecideBossStateGate(0, clear, restart), BossStateGateVerdict::Restart);
    // Without a restart mask a reset state just holds.
    EXPECT_EQ(DecideBossStateGate(2, clear, 0), BossStateGateVerdict::Hold);
    // Clear wins when a state is in both masks.
    EXPECT_EQ(DecideBossStateGate(3, clear, clear), BossStateGateVerdict::Clear);
    // Out-of-range states never match.
    EXPECT_EQ(DecideBossStateGate(40, ~0u, ~0u), BossStateGateVerdict::Hold);
}

// CarryItem tags the LAST UseGO step with a key item the clicker must hold; the
// click step is otherwise an ordinary UseGameObject.
TEST(DungeonEventBuilderTest, CarryItemTagsOnlyTheLastUseGO)
{
    DungeonEvent e = EventBuilder(1, 1, "e")
                         .UseGO(100, 10.0f)
                         .UseGO(200, 10.0f)
                         .CarryItem(24140)
                         .Build();
    ASSERT_EQ(e.steps.size(), 2u);
    EXPECT_EQ(e.steps[0].itemId, 0u);
    EXPECT_EQ(e.steps[1].kind, EventStepKind::UseGameObject);
    EXPECT_EQ(e.steps[1].goEntry, 200u);
    EXPECT_EQ(e.steps[1].itemId, 24140u);
    EXPECT_FALSE(e.steps[1].reportUse);
}

// Karazhan's urn: mod-individual-progression's go_blackened_urn refuses a clicker
// without the Blackened Urn item (24140), silently, so the intro never started
// and every run stalled at the urn (tp-20260924-004412-1, 5/5).
TEST(DungeonEventBuilderTest, KarazhanUrnClickCarriesTheBlackenedUrn)
{
    DungeonEvent const* ev = DungeonEventRegistry::Find(532, 2);
    ASSERT_NE(ev, nullptr) << "Karazhan (532) event 2 (Nightbane urn) is missing";
    ASSERT_FALSE(ev->steps.empty());
    EventStep const& click = ev->steps[0];
    EXPECT_EQ(click.kind, EventStepKind::UseGameObject);
    EXPECT_EQ(click.goEntry, 194092u);
    EXPECT_EQ(click.itemId, 24140u);
}

// --- DcPackLeash: an event's between-fights pack hold ------------------------
TEST(DcPackLeashTest, FormedUpPartyWalksAndClearsBothClocks)
{
    DcPackLeash::Inputs in;
    in.outside = 0;
    in.nowMs = 50000;
    in.holdSinceMs = 40000;
    in.releasedAtMs = 45000;
    in.holdBudgetMs = 20000;
    in.walkWindowMs = 6000;
    DcPackLeash::Verdict const v = DcPackLeash::Decide(in);
    EXPECT_FALSE(v.hold);
    EXPECT_FALSE(v.timedOut);
    EXPECT_EQ(v.holdSinceMs, 0u);
    EXPECT_EQ(v.releasedAtMs, 0u);
}

TEST(DcPackLeashTest, StragglerStartsAHoldAndKeepsItsClock)
{
    DcPackLeash::Inputs in;
    in.outside = 1;
    in.nowMs = 10000;
    in.holdBudgetMs = 20000;
    in.walkWindowMs = 6000;
    DcPackLeash::Verdict v = DcPackLeash::Decide(in);
    EXPECT_TRUE(v.hold);
    EXPECT_EQ(v.holdSinceMs, 10000u);

    in.nowMs = 25000;
    in.holdSinceMs = v.holdSinceMs;
    v = DcPackLeash::Decide(in);
    EXPECT_TRUE(v.hold);
    EXPECT_EQ(v.holdSinceMs, 10000u) << "the hold keeps its original clock";
}

// A wedged member costs a duty cycle, never the run: hold for the budget, walk
// for the window, then hold again with a fresh budget.
TEST(DcPackLeashTest, WatchdogIsADutyCycleNotALatch)
{
    DcPackLeash::Inputs in;
    in.outside = 1;
    in.holdBudgetMs = 20000;
    in.walkWindowMs = 6000;
    in.holdSinceMs = 10000;
    in.nowMs = 30000;
    DcPackLeash::Verdict v = DcPackLeash::Decide(in);
    EXPECT_FALSE(v.hold);
    EXPECT_TRUE(v.timedOut);
    EXPECT_EQ(v.releasedAtMs, 30000u);
    EXPECT_EQ(v.holdSinceMs, 0u);

    in.holdSinceMs = v.holdSinceMs;
    in.releasedAtMs = v.releasedAtMs;
    in.nowMs = 33000;
    v = DcPackLeash::Decide(in);
    EXPECT_FALSE(v.hold) << "inside the walk window";
    EXPECT_FALSE(v.timedOut) << "the release is reported once";
    EXPECT_EQ(v.releasedAtMs, 30000u);

    in.holdSinceMs = v.holdSinceMs;
    in.releasedAtMs = v.releasedAtMs;
    in.nowMs = 36000;
    v = DcPackLeash::Decide(in);
    EXPECT_TRUE(v.hold) << "window over: the leash re-arms";
    EXPECT_EQ(v.holdSinceMs, 36000u) << "with a fresh budget";
}

TEST(DcPackLeashTest, ClocksSurviveTheMsTimerWrap)
{
    DcPackLeash::Inputs in;
    in.outside = 2;
    in.holdBudgetMs = 20000;
    in.walkWindowMs = 6000;
    in.holdSinceMs = 0xFFFFF000u;  // 4096ms before the wrap
    in.nowMs = 1000;               // 5096ms elapsed
    DcPackLeash::Verdict v = DcPackLeash::Decide(in);
    EXPECT_TRUE(v.hold);
    EXPECT_EQ(v.holdSinceMs, 0xFFFFF000u);

    in.nowMs = 16000;  // 20096ms elapsed
    v = DcPackLeash::Decide(in);
    EXPECT_TRUE(v.timedOut);
}

// Blackrock Depths' Lyceum close-up (DcLyceumCloseUp): in a fight inside the room,
// every member but the tank stands within LEASH of it. Begun past LEASH, the walk
// runs to CLOSE_TO; a member already inside LEASH at rest is left alone.
TEST(DcLyceumCloseUpTest, AMemberInsideTheLeashIsLeftWhereItStands)
{
    using namespace DcLyceumCloseUp;
    EXPECT_FALSE(Decide(1340.0f, -450.0f, 1340.0f, -440.0f, /*closing*/ false).close);  // 10yd
    EXPECT_FALSE(Decide(1340.0f, -455.0f, 1340.0f, -440.0f, /*closing*/ false).close);  // 15yd, on the line
}

TEST(DcLyceumCloseUpTest, AMemberPastTheLeashWalksBackOnItsOwnSideOfTheTank)
{
    using namespace DcLyceumCloseUp;
    Verdict const v = Decide(1340.0f, -465.0f, 1340.0f, -440.0f, /*closing*/ false);  // 25yd south
    ASSERT_TRUE(v.close);
    EXPECT_NEAR(Dist2d(v.x, v.y, 1340.0f, -440.0f), AIM, 0.01f);
    EXPECT_LT(v.y, -440.0f) << "stays south of the tank, never walks through the adds";
    EXPECT_NEAR(v.x, 1340.0f, 0.01f);
}

TEST(DcLyceumCloseUpTest, AWalkBackRunsToCloseToNotJustInsideTheLeash)
{
    using namespace DcLyceumCloseUp;
    // 12yd: inside LEASH, but a member already closing keeps walking...
    EXPECT_TRUE(Decide(1340.0f, -452.0f, 1340.0f, -440.0f, /*closing*/ true).close);
    // ...until it is inside CLOSE_TO.
    EXPECT_FALSE(Decide(1340.0f, -448.0f, 1340.0f, -440.0f, /*closing*/ true).close);
    EXPECT_LT(AIM, CLOSE_TO) << "arriving reads closed-up at once";
    EXPECT_LT(CLOSE_TO, LEASH) << "hysteresis";
}

TEST(DcLyceumCloseUpTest, ChasingAStrayOutsideTheLeashIsRefused)
{
    using namespace DcLyceumCloseUp;
    EXPECT_FALSE(ChaseLeavesThePack(1345.0f, -440.0f, 1340.0f, -440.0f));
    EXPECT_TRUE(ChaseLeavesThePack(1365.0f, -440.0f, 1340.0f, -440.0f));
}

TEST(DcLyceumCloseUpTest, TheRoomIsTheLyceumBoxAndBothAnchorsAreInIt)
{
    namespace B = DcBlackrockDepths;
    using DcLyceumCloseUp::InRoom;
    EXPECT_TRUE(InRoom(B::LYCEUM_ENTRY_X, B::LYCEUM_ENTRY_Y, B::LYCEUM_ENTRY_Z));
    EXPECT_TRUE(InRoom(B::BRAZIER_S_X, B::BRAZIER_S_Y, B::BRAZIER_S_Z));
    EXPECT_TRUE(InRoom(B::BRAZIER_N_X, B::BRAZIER_N_Y, B::BRAZIER_N_Z));
    EXPECT_FALSE(InRoom(B::MAGMUS_X, B::MAGMUS_Y, B::MAGMUS_Z)) << "the Iron Hall is not the Lyceum";
    EXPECT_FALSE(InRoom(B::TOMB_HOLD_X, B::TOMB_HOLD_Y, B::TOMB_HOLD_Z));
    // The fight rule is tighter than the walking one.
    EXPECT_LT(DcLyceumCloseUp::LEASH, B::LYCEUM_PACK_LEASH);
}

// Razorfen Kraul, the ward door wait (event 2, on Agathelos's key): settle on the
// hold spot (a leading MoveTo, so the event counts as started and the clear may
// leave the anchor's ring: RB-83), clear the hall round his stop
// (entry-filtered to its stock trash, never him), make sure both
// keepers are dead (their deaths open the door), then hold at the hall's mouth
// until the walk reads AtStop. Persistent (CLEAR1 bug 2): the leading MoveTo's
// "started" exemption is the persistent latch's, and the clears reach past the
// anchor's ring, so without it each step out of the ring rewound the event.
TEST(DungeonEventRegistryTest, RazorfenKraulWardDoorWaitShape)
{
    namespace K = DcRazorfenKraul;
    DungeonEvent const* e = DungeonEventRegistry::Find(K::MAP_ID, K::EVENT_WARD_DOOR);
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->activation, EventActivation::Anchored);
    EXPECT_EQ(e->orderIndex, static_cast<uint32>(K::ORDER_AGATHELOS));
    EXPECT_TRUE(e->persistent);
    EXPECT_TRUE(e->required);
    ASSERT_EQ(e->steps.size(), 5u);
    // Why it must be: the stop clear's center lies past the anchor's arrive ring.
    EXPECT_GT(std::hypot(K::AGATHELOS_STOP.x - K::WARD_HOLD.x, K::AGATHELOS_STOP.y - K::WARD_HOLD.y),
              K::WARD_ARRIVE_RADIUS);

    EventStep const& settle = e->steps[0];
    EXPECT_EQ(settle.kind, EventStepKind::MoveTo);
    EXPECT_FLOAT_EQ(settle.x, K::WARD_HOLD.x);
    EXPECT_FLOAT_EQ(settle.y, K::WARD_HOLD.y);
    EXPECT_FLOAT_EQ(settle.radius, K::WARD_SETTLE_RADIUS);
    EXPECT_GT(settle.radius, K::WARD_ARRIVE_RADIUS);   // arrival always finishes it (RB-83, DML D13)
    EXPECT_EQ(settle.instanceDataId, -1);

    std::vector<uint32> const filter = { K::NPC_WARD_KEEPER, K::NPC_WARD_GUARDIAN, K::NPC_DEATHS_HEAD_SEER,
                                         K::NPC_KRAUL_BAT, K::NPC_GREATER_KRAUL_BAT };

    // F-1b (R-1-FW m-3): the bats at the mouth, round the hold, before the hall.
    EventStep const& mouth = e->steps[1];
    EXPECT_EQ(mouth.kind, EventStepKind::ClearRadius);
    EXPECT_FLOAT_EQ(mouth.x, K::WARD_HOLD.x);
    EXPECT_FLOAT_EQ(mouth.y, K::WARD_HOLD.y);
    EXPECT_FLOAT_EQ(mouth.radius, K::WARD_HOLD_CLEAR_RADIUS);
    EXPECT_FLOAT_EQ(mouth.zBand, K::WARD_CLEAR_ZBAND);
    EXPECT_TRUE(mouth.engage);
    EXPECT_GT(mouth.timeoutMs, 0u);
    EXPECT_EQ(mouth.entryFilter, filter);

    EventStep const& clear = e->steps[2];
    EXPECT_EQ(clear.kind, EventStepKind::ClearRadius);
    EXPECT_FLOAT_EQ(clear.x, K::AGATHELOS_STOP.x);
    EXPECT_FLOAT_EQ(clear.y, K::AGATHELOS_STOP.y);
    EXPECT_FLOAT_EQ(clear.radius, K::WARD_CLEAR_RADIUS);
    EXPECT_FLOAT_EQ(clear.zBand, K::WARD_CLEAR_ZBAND);
    EXPECT_TRUE(clear.engage);
    EXPECT_GT(clear.timeoutMs, 0u);
    EXPECT_EQ(clear.entryFilter, filter);
    EXPECT_EQ(std::count(clear.entryFilter.begin(), clear.entryFilter.end(), K::NPC_AGATHELOS), 0);

    EventStep const& keepers = e->steps[3];
    EXPECT_EQ(keepers.kind, EventStepKind::KillCreature);
    EXPECT_EQ(keepers.creatureEntry, K::NPC_WARD_KEEPER);
    EXPECT_FLOAT_EQ(keepers.radius, K::WARD_KEEPER_SEARCH);   // CLEAR1 bug 3: reaches them from the hold
    EXPECT_TRUE(keepers.engage);
    EXPECT_GT(keepers.timeoutMs, 0u);

    EventStep const& hold = e->steps[4];
    EXPECT_EQ(hold.kind, EventStepKind::MoveTo);
    EXPECT_FLOAT_EQ(hold.x, K::WARD_HOLD.x);
    EXPECT_FLOAT_EQ(hold.y, K::WARD_HOLD.y);
    EXPECT_FLOAT_EQ(hold.radius, K::WARD_HOLD_RADIUS);
    EXPECT_EQ(hold.instanceDataId, static_cast<int32>(K::DATA_AGATHELOS_WALK));
    EXPECT_EQ(hold.instanceDataMin, K::WALK_AT_STOP);
    EXPECT_EQ(hold.timeoutMs, K::WARD_WAIT_TIMEOUT_MS);
}

// What the bots never do on map 47: start Willix's defense (an escort or a gossip),
// use the hard mode vial or drink a tainted pool (an item, a spell or a GO use),
// click the ward door (the keepers' deaths open it). Only the room gate and the
// ward door wait exist.
TEST(DungeonEventRegistryTest, RazorfenKraulBotsNeverTalkUseOrEscort)
{
    namespace K = DcRazorfenKraul;
    std::size_t events = 0;
    for (DungeonEvent const& ev : DungeonEventRegistry::AllEvents())
    {
        if (ev.mapId != K::MAP_ID)
            continue;
        ++events;
        for (EventStep const& s : ev.steps)
        {
            EXPECT_NE(s.kind, EventStepKind::Gossip) << ev.name;
            EXPECT_NE(s.kind, EventStepKind::EscortCreature) << ev.name;
            EXPECT_NE(s.kind, EventStepKind::UseItem) << ev.name;
            EXPECT_NE(s.kind, EventStepKind::UseItemOnGO) << ev.name;
            EXPECT_NE(s.kind, EventStepKind::UseGameObject) << ev.name;
            EXPECT_NE(s.kind, EventStepKind::CastSpell) << ev.name;
            EXPECT_NE(s.kind, EventStepKind::Custom) << ev.name;
            EXPECT_NE(s.creatureEntry, K::NPC_WILLIX) << ev.name;
        }
    }
    EXPECT_EQ(events, 2u);
    EXPECT_NE(DungeonEventRegistry::Find(K::MAP_ID, K::EVENT_ROOM_AGGRO), nullptr);
}

// The ward door opens by script (the keepers' deaths, SmartAI 21099); the clear
// never clicks it and never treats it as a wall when it plans the walk in.
TEST(DungeonEventRegistryTest, RazorfenKraulWardDoorIsScriptOnlyAndNavigationIgnored)
{
    EXPECT_TRUE(DcEventDoorRegistry::IsScriptOnly(DcRazorfenKraul::GO_WARD_DOOR));
    EXPECT_TRUE(DcEventDoorRegistry::IsNavigationIgnored(DcRazorfenKraul::GO_WARD_DOOR));
}
