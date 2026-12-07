/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

// Navmesh probe for Zul'Gurub (map 309): the walk into the Hakkar bowl to
// Gahz'ranka's staging spot on the north bank, GAHZ_BANK (-11740, -1690, 22).
//
// Run tr-20261206-225124-1 stalled 100yd short of the bank, on the north slab of
// the bowl. The corridor itself was fine: the smoothed polyline was not. The
// slab's south edge is the tile seam at y -1600, and the tile stitching links it
// to the lower floor polys of the next tile as well as to the slab's own
// continuation. A corridor that steps off there smooths into a 4yd ping-pong
// between (-11723.4, -1600.1) and (-11719.4, -1599.5) until the 4096-point buffer
// fills, and the tank walks that shuttle until the stuck ladder gives up. The
// seam row in DcNavPenaltyRegistry keeps the corridor off that edge.
//
// Not a committed regression: reads the FULL mmaps dir from env DC_PROBE_MMAPS
// and GTEST_SKIPs when unset, same contract as the other route probes.
//
//   DC_PROBE_MMAPS=<dir holding mmaps/> ./dungeon_clear_tests --gtest_filter='ZulGurubRouteProbe.*'

#include "gtest/gtest.h"
#include "NavHarness.h"

#include "Ai/Dungeon/DungeonClear/Data/DcNavPenaltyRegistry.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/ZulGurubData.h"

#include "DetourNavMesh.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>

namespace
{
    namespace Z = DcZulGurub;

    // A map id with no rows: the router on the same mesh without the fence.
    constexpr uint32_t UNFENCED = 99999;

    // LongRangePathfinder's smoothed-point buffer. A route that fills it never
    // reached its end: the smoother was shuttling between two points.
    constexpr uint32_t SMOOTH_BUFFER = 4096;

    struct Pt { float x, y, z; char const* name; };

    // Where the tank stood when it stalled (TESTRUN DIAG pos), on the slab top.
    constexpr Pt STALL      = { -11726.8f, -1591.0f, 21.1f, "stall spot" };
    // The tank during the Berserker fight, at the north-west mouth of the bowl.
    constexpr Pt BOWL_ENTRY = { -11771.1f, -1557.7f, 19.4f, "bowl entry" };
    // The Berserker's spot, standing on the slab there (ground 21.2).
    constexpr Pt BERSERKER  = { -11777.0f, -1581.0f, 21.2f, "Berserker slab" };
    // A point of the bowl route itself, lifted onto the slab as Finalize lifts it.
    constexpr Pt ROUTE_SLAB = { -11732.6f, -1579.0f, 21.1f, "route on the slab" };
    constexpr Pt THEKAL     = { Z::STAGE_THEKAL.x, Z::STAGE_THEKAL.y, Z::STAGE_THEKAL.z, "Thekal staging" };
    constexpr Pt GONG       = { Z::GONG.x, Z::GONG.y, Z::GONG.z, "Arlokk's gong" };
    constexpr Pt HAKKAR     = { Z::STAGE_HAKKAR.x, Z::STAGE_HAKKAR.y, Z::STAGE_HAKKAR.z, "Hakkar staging" };

    std::shared_ptr<dtNavMesh> LoadOrSkip()
    {
        char const* dir = std::getenv("DC_PROBE_MMAPS");
        if (!dir || !*dir)
            return nullptr;
        return DcNavHarness::LoadMap(dir, Z::MAP_ID);
    }

    DcNavHarness::RouteResult ToBank(dtNavMesh const* mesh, Pt const& from, uint32_t mapId = Z::MAP_ID)
    {
        DcNavHarness::RouteResult const r = DcNavHarness::Route(mesh, mapId, from.x, from.y, from.z,
                                                                Z::GAHZ_BANK.x, Z::GAHZ_BANK.y, Z::GAHZ_BANK.z);
        G3D::Vector3 const end = r.points.empty() ? G3D::Vector3(0.0f, 0.0f, 0.0f) : r.points.back();
        std::printf("  %-18s %s complete=%d pts=%u len2d=%.0f maxStepZ=%.1f end (%.1f, %.1f, %.1f) %s\n", from.name,
                    mapId == Z::MAP_ID ? "fenced  " : "unfenced", r.corridorComplete, r.pointCount, r.routeLength2d,
                    r.maxStepZ, end.x, end.y, end.z, r.failureReason.c_str());
        return r;
    }

    float BankGap(DcNavHarness::RouteResult const& r)
    {
        if (r.points.empty())
            return 1e9f;
        return std::hypot(r.points.back().x - Z::GAHZ_BANK.x, r.points.back().y - Z::GAHZ_BANK.y);
    }
}

// Every way in reaches the bank: complete, short of the smoothing buffer, and the
// polyline really ends on the staging spot.
TEST(ZulGurubRouteProbe, EveryApproachReachesGahzrankasBank)
{
    std::shared_ptr<dtNavMesh> mesh = LoadOrSkip();
    if (!mesh)
        GTEST_SKIP() << "DC_PROBE_MMAPS unset or map 309 mmaps missing";

    for (Pt const& from : { STALL, BOWL_ENTRY, BERSERKER, ROUTE_SLAB, THEKAL, GONG, HAKKAR })
    {
        DcNavHarness::RouteResult const r = ToBank(mesh.get(), from);
        EXPECT_TRUE(r.reachable) << from.name;
        EXPECT_TRUE(r.corridorComplete) << from.name;
        EXPECT_LT(r.pointCount, SMOOTH_BUFFER) << from.name;
        EXPECT_LT(BankGap(r), 1.0f) << from.name;
    }
}

// The bug the seam row stops: without it the stall spot's route shuttles at the
// seam and never gets near the bank. If this starts passing unfenced, a mmaps
// regen has changed the seam and the row should be re-measured.
TEST(ZulGurubRouteProbe, WithoutTheSeamRowTheStallSpotShuttles)
{
    std::shared_ptr<dtNavMesh> mesh = LoadOrSkip();
    if (!mesh)
        GTEST_SKIP() << "DC_PROBE_MMAPS unset or map 309 mmaps missing";

    DcNavHarness::RouteResult const open = ToBank(mesh.get(), STALL, UNFENCED);
    EXPECT_EQ(open.pointCount, SMOOTH_BUFFER);
    EXPECT_GT(BankGap(open), 80.0f);
    ASSERT_FALSE(open.points.empty());
    // ... and it shuttles across the row.
    EXPECT_TRUE(DcNavPenaltyRegistry::IsInsideRegion(Z::MAP_ID, open.points.back().x, open.points.back().y,
                                                     open.points.back().z));
}
