/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include <vector>

#include "gtest/gtest.h"

#include "DcRezStandoff.h"

using DcRezStandoff::Hostile;
using DcRezStandoff::Point;

namespace
{
    // The Stockade, tr-20261207-105915-2: the leader (bear tank) died at (94.9, -109.6),
    // 10.6yd from Hamhock's spawn; he notices a level 24 player at 13yd (12 detection,
    // one level above). The priest raised her by walking to the body and pulled him again.
    // The hall's wing door is 26yd from the body and 16.5yd from him.
    Point const kBody{ 94.9f, -109.6f, -35.2f };
    Hostile const kHamhock{ { 105.5f, -105.8f, -35.1f }, 13.0f };
    Point const kWingDoor{ 113.2f, -91.2f, -34.0f };
    Point const kCorridor{ 118.1f, -83.6f, -33.9f };
    // A priest's Resurrection reaches 30yd; the cast spot stands kRangeSlack inside it.
    float const kCastRange = 30.0f - DcRezStandoff::kRangeSlack;
}

TEST(DcRezStandoffTest, BodyInsideAnIdleReachNeedsTheStandoff)
{
    std::vector<Hostile> const hostiles{ kHamhock };
    EXPECT_TRUE(DcRezStandoff::NeedsStandoff(kBody, hostiles));
    // Walking to the old 20yd cast range from the door ends inside his reach: what woke him.
    EXPECT_FALSE(DcRezStandoff::SpotSafe({ 101.0f, -101.0f, -35.2f }, hostiles));
}

TEST(DcRezStandoffTest, NothingIdleNearTheBodyKeepsTheOrdinaryWalk)
{
    // Generic safety: no hostile, or one whose reach plus the margin stops short of the
    // body, changes nothing about the walk.
    EXPECT_FALSE(DcRezStandoff::NeedsStandoff(kBody, {}));
    Hostile const far{ { kBody.x + 20.0f, kBody.y, kBody.z }, 15.0f };
    EXPECT_FALSE(DcRezStandoff::NeedsStandoff(kBody, { far }));
    Hostile const edge{ { kBody.x + 17.5f, kBody.y, kBody.z }, 15.0f };
    EXPECT_TRUE(DcRezStandoff::NeedsStandoff(kBody, { edge }));   // 2.5yd past the reach: inside the margin
}

TEST(DcRezStandoffTest, TheWingDoorCastsWithoutWakingHamhock)
{
    std::vector<Hostile> const hostiles{ kHamhock };
    EXPECT_TRUE(DcRezStandoff::CastFromHere(kWingDoor, kBody, kCastRange, hostiles));
    // Deeper in the corridor the spell does not reach: walk to a spot first.
    EXPECT_FALSE(DcRezStandoff::CastFromHere(kCorridor, kBody, kCastRange, hostiles));
    // Inside his reach never casts, however close the body.
    EXPECT_FALSE(DcRezStandoff::CastFromHere({ 100.0f, -107.0f, -35.2f }, kBody, kCastRange, hostiles));
}

TEST(DcRezStandoffTest, CandidatesAreSafeInRangeAndNearestTheRezzerFirst)
{
    std::vector<Hostile> const hostiles{ kHamhock };
    std::vector<Point> const spots = DcRezStandoff::Candidates(kBody, kCorridor, kCastRange, hostiles, 10);
    ASSERT_FALSE(spots.empty());
    EXPECT_LE(spots.size(), 10u);
    float last = 0.0f;
    for (Point const& p : spots)
    {
        EXPECT_TRUE(DcRezStandoff::SpotSafe(p, hostiles));
        EXPECT_LE(DcRezStandoff::Dist2d(p, kBody), kCastRange + 0.01f);
        EXPECT_GE(DcRezStandoff::Dist2d(p, kBody), DcRezStandoff::kMinRing - 0.01f);
        float const walk = DcRezStandoff::Dist2d(p, kCorridor);
        EXPECT_GE(walk + 0.001f, last);
        last = walk;
    }
    // The first is on the corridor's side, and the straight walk to it from the
    // corridor stays out of his reach.
    Point const& best = spots.front();
    EXPECT_TRUE(DcRezStandoff::CastFromHere(best, kBody, kCastRange, hostiles));
    EXPECT_TRUE(DcRezStandoff::PathClear({ kCorridor, best }, hostiles));
}

TEST(DcRezStandoffTest, NoSafeRingLeavesNoCandidate)
{
    // A body in the middle of a wide reach: every ring point is inside it. The glue then
    // walks to the body as before.
    Hostile const wide{ kBody, 45.0f };
    EXPECT_TRUE(DcRezStandoff::Candidates(kBody, kCorridor, kCastRange, { wide }, 10).empty());
    EXPECT_TRUE(DcRezStandoff::Candidates(kBody, kCorridor, 4.0f, {}, 10).empty());   // range under the min ring
    EXPECT_TRUE(DcRezStandoff::Candidates(kBody, kCorridor, kCastRange, {}, 0).empty());
}

TEST(DcRezStandoffTest, PathThroughAReachIsRefused)
{
    std::vector<Hostile> const hostiles{ kHamhock };
    // From the wing door straight across the hall to the west side passes beside him.
    Point const west{ 88.0f, -100.0f, -35.2f };
    EXPECT_FALSE(DcRezStandoff::PathClear({ kWingDoor, west }, hostiles));
    // Round the outside of his reach is clear.
    EXPECT_TRUE(DcRezStandoff::PathClear({ kCorridor, kWingDoor }, hostiles));
    // A one-point path (already there) is clear.
    EXPECT_TRUE(DcRezStandoff::PathClear({ kWingDoor }, hostiles));
}

TEST(DcRezStandoffTest, PathIgnoresAReachItStartsInAndAnotherFloor)
{
    // The rezzer stands in a reach unnoticed (a wall, a floor between): every path out
    // starts there, so that hostile is not judged.
    Hostile const besideStart{ { kWingDoor.x + 2.0f, kWingDoor.y, kWingDoor.z }, 10.0f };
    EXPECT_TRUE(DcRezStandoff::PathClear({ kWingDoor, kCorridor }, { besideStart }));
    // A hostile a floor below the whole walk does not count.
    Hostile const below{ { 116.0f, -87.0f, kWingDoor.z - 15.0f }, 10.0f };
    EXPECT_TRUE(DcRezStandoff::PathClear({ kCorridor, kWingDoor }, { below }));
    Hostile const level{ { 116.0f, -87.0f, kWingDoor.z }, 10.0f };
    EXPECT_FALSE(DcRezStandoff::PathClear({ { 125.0f, -75.0f, -33.9f }, kWingDoor }, { level }));
}

// ---- Stranded-recovery landing (LandingCandidates) ---------------------------------

namespace
{
    // Stockade CLEAR2, tr-20261207-130817-1, pull 2: the tank's corpse lay at
    // (107.0, -97.6), 8.3yd from Hamhock's spawn; the rescue put the last bot beside it
    // and he engaged at 7.6yd. Hamhock notices a level 24 player at 13yd.
    Point const kTankCorpse{ 107.0f, -97.6f, -35.2f };
}

TEST(DcRezStandoffTest, StrandedLandingBesideACorpseInHamhocksReachMovesOut)
{
    std::vector<Hostile> const hostiles{ kHamhock };
    // The old landing (1.5yd off the corpse) is inside his reach.
    EXPECT_TRUE(DcRezStandoff::NeedsStandoff({ kTankCorpse.x + 1.5f, kTankCorpse.y, kTankCorpse.z }, hostiles));

    // RescueSpread 25 at a 5-man less kRangeSlack is 23; the glue caps it at
    // DC_STRANDED_LANDING_MAX_RING (20).
    float const ring = 20.0f;
    std::vector<Point> const spots = DcRezStandoff::LandingCandidates(kTankCorpse, ring, hostiles, 24);
    ASSERT_FALSE(spots.empty());
    float prev = 0.0f;
    for (Point const& p : spots)
    {
        EXPECT_TRUE(DcRezStandoff::SpotSafe(p, hostiles));
        EXPECT_GE(DcRezStandoff::Dist(p, kHamhock.at), kHamhock.reach + DcRezStandoff::kMargin);
        float const d = DcRezStandoff::Dist2d(p, kTankCorpse);
        EXPECT_LE(d, ring + 1e-3f);                 // still in the rescue's range of the corpse
        EXPECT_GE(d, prev - 1e-3f);                 // nearest the corpse first
        prev = d;
    }
    // The nearest ring that clears him is the first one tried (8yd: 20, 16, 12, 8).
    EXPECT_NEAR(DcRezStandoff::Dist2d(spots.front(), kTankCorpse), 8.0f, 1e-3f);
}

TEST(DcRezStandoffTest, StrandedLandingWithNothingIdleNearbyKeepsTheOldSpot)
{
    // Generic safety: no hostile in reach of the landing, no standoff (the glue keeps the
    // old fan beside the anchor).
    EXPECT_FALSE(DcRezStandoff::NeedsStandoff({ kTankCorpse.x + 1.5f, kTankCorpse.y, kTankCorpse.z }, {}));
}

TEST(DcRezStandoffTest, StrandedLandingRingNeverDropsBelowTheInnermost)
{
    // A tiny rescue range still searches the innermost ring, not nothing.
    std::vector<Hostile> const hostiles{ { { kTankCorpse.x + 2.0f, kTankCorpse.y, kTankCorpse.z }, 1.0f } };
    std::vector<Point> const spots = DcRezStandoff::LandingCandidates(kTankCorpse, 2.0f, hostiles, 24);
    ASSERT_FALSE(spots.empty());
    EXPECT_NEAR(DcRezStandoff::Dist2d(spots.front(), kTankCorpse), DcRezStandoff::kMinRing, 1e-3f);
    // Surrounded: a reach covering every ring leaves nothing, and the glue skips the teleport.
    std::vector<Hostile> const wall{ { kTankCorpse, 40.0f } };
    EXPECT_TRUE(DcRezStandoff::LandingCandidates(kTankCorpse, 20.0f, wall, 24).empty());
}
