/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

// Navmesh probe for Zul'Gurub (map 309): the walk into the Hakkar bowl to
// Gahz'ranka's staging spot on the north bank, GAHZ_BANK (-11740, -1690, 18.5).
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
// Run tr-20261207-081100-1 then stalled three times 12 yd short of the bank, on
// the lower floor at (-11737.8, -1677.8, 17.1), with a complete 4-point route.
// Not a routing fault: the bank was at z 22, 3.5 yd over the floor. The roster
// anchor is snapped to the floor, so the tank "arrived" (12 yd, held still every
// tick) while the bank's ClearRadius, judged from z 22, still read it as too far
// (12.6 yd) and its one-tick walk back was cancelled by the hold. GAHZ_BANK is on
// the floor now and the arrival ring sits a yard inside the judge radius.
//
// Not a committed regression: reads the FULL mmaps dir from env DC_PROBE_MMAPS
// and GTEST_SKIPs when unset, same contract as the other route probes.
//
//   DC_PROBE_MMAPS=<dir holding mmaps/> ./dungeon_clear_tests --gtest_filter='ZulGurubRouteProbe.*'

#include "gtest/gtest.h"
#include "NavHarness.h"

#include "Ai/Dungeon/DungeonClear/Data/DcNavPenaltyRegistry.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/ZulGurubData.h"

#include "DetourCommon.h"
#include "DetourNavMesh.h"
#include "DetourNavMeshQuery.h"
#include "MapDefines.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <vector>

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

    // Where the tank stood each time it stalled in tr-20261207-081100-1 (stuck context lines), lower floor.
    constexpr Pt BANK_STALL_1 = { -11737.8f, -1677.8f, 17.1f, "bank stall 1" };
    constexpr Pt BANK_STALL_2 = { -11737.9f, -1677.5f, 17.1f, "bank stall 2" };
    constexpr Pt BANK_STALL_3 = { -11738.0f, -1678.0f, 17.1f, "bank stall 3" };

    // The live data before BR-GZ3: the bank 3.5 yd over the floor, arrival on the judge radius.
    constexpr float OLD_BANK_Z = 22.0f;
    constexpr float OLD_ARRIVE_RADIUS = 12.0f;

    float Dist3(G3D::Vector3 const& a, float x, float y, float z)
    {
        return std::sqrt((a.x - x) * (a.x - x) + (a.y - y) * (a.y - y) + (a.z - z) * (a.z - z));
    }

    // The roster anchor as the server sees it: GAHZ_BANK snapped onto the navmesh (NavmeshSnap, a 10 yd column).
    std::optional<G3D::Vector3> SnapToMesh(dtNavMesh const* mesh, float x, float y, float z)
    {
        dtNavMeshQuery* q = dtAllocNavMeshQuery();
        std::optional<G3D::Vector3> out;
        if (q && dtStatusSucceed(q->init(mesh, 2048)))
        {
            dtQueryFilter f;
            f.setIncludeFlags(0xffff);
            float const c[3] = { y, z, x };
            float const ext[3] = { 3.0f, 10.0f, 3.0f };
            dtPolyRef ref = 0;
            float p[3];
            if (dtStatusSucceed(q->findNearestPoly(c, ext, &f, &ref, p)) && ref)
                out = G3D::Vector3(p[2], p[0], p[1]);
        }
        dtFreeNavMeshQuery(q);
        return out;
    }

    // Walk the polyline in 0.25 yd steps, the tank's feet zDrop under it (the VMAP ground runs up to 0.5 yd under
    // the navmesh here), and return the first spot inside `arrive` of the anchor.
    std::optional<G3D::Vector3> FirstArrival(DcNavHarness::RouteResult const& r, G3D::Vector3 const& anchor,
                                             float arrive, float zDrop)
    {
        for (std::size_t i = 1; i < r.points.size(); ++i)
        {
            G3D::Vector3 const a = r.points[i - 1];
            G3D::Vector3 const b = r.points[i];
            int const steps = std::max(1, static_cast<int>((b - a).length() / 0.25f));
            for (int k = 0; k <= steps; ++k)
            {
                G3D::Vector3 p = a + (b - a) * (static_cast<float>(k) / steps);
                p.z -= zDrop;
                if (Dist3(p, anchor.x, anchor.y, anchor.z) <= arrive)
                    return p;
            }
        }
        return std::nullopt;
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

// The bank stall: wherever the walk first crosses the objective's arrival ring,
// the bank's ClearRadius already judges the tank inside its radius, so the clear
// can certify (and the summon's onCentre check pass) without another step. The
// old data reproduces the stall: arrival at 12 yd of the floor anchor is outside
// 12 yd of the z 22 center.
TEST(ZulGurubRouteProbe, ArrivingAtTheBankIsInsideTheClearsJudgeRadius)
{
    std::shared_ptr<dtNavMesh> mesh = LoadOrSkip();
    if (!mesh)
        GTEST_SKIP() << "DC_PROBE_MMAPS unset or map 309 mmaps missing";

    std::optional<G3D::Vector3> const anchor = SnapToMesh(mesh.get(), Z::GAHZ_BANK.x, Z::GAHZ_BANK.y, Z::GAHZ_BANK.z);
    ASSERT_TRUE(anchor.has_value());
    std::printf("  anchor snapped (%.2f, %.2f, %.2f), clear center z %.2f\n", anchor->x, anchor->y, anchor->z,
                Z::GAHZ_BANK_CLEAR.center.z);
    // The bank is on the floor: the snap does not move it.
    EXPECT_LT(std::fabs(anchor->z - Z::GAHZ_BANK.z), 0.5f);
    EXPECT_FLOAT_EQ(Z::GAHZ_BANK_CLEAR.center.z, Z::GAHZ_BANK.z);
    std::optional<G3D::Vector3> const oldAnchor = SnapToMesh(mesh.get(), Z::GAHZ_BANK.x, Z::GAHZ_BANK.y, OLD_BANK_Z);
    ASSERT_TRUE(oldAnchor.has_value());

    for (Pt const& from : { BANK_STALL_1, BANK_STALL_2, BANK_STALL_3, BOWL_ENTRY, THEKAL })
    {
        DcNavHarness::RouteResult const r = ToBank(mesh.get(), from);
        ASSERT_TRUE(r.reachable) << from.name;
        EXPECT_LT(BankGap(r), 1.0f) << from.name;
        for (float zDrop : { 0.0f, 0.5f, 1.0f })
        {
            std::optional<G3D::Vector3> const at = FirstArrival(r, *anchor, Z::SUMMON_ARRIVE_RADIUS, zDrop);
            ASSERT_TRUE(at.has_value()) << from.name;
            float const judged = Dist3(*at, Z::GAHZ_BANK_CLEAR.center.x, Z::GAHZ_BANK_CLEAR.center.y,
                                       Z::GAHZ_BANK_CLEAR.center.z);
            EXPECT_LE(judged, Z::PRE_CLEAR_JUDGE_RADIUS - 0.5f) << from.name << " zDrop " << zDrop;

            std::optional<G3D::Vector3> const old = FirstArrival(r, *oldAnchor, OLD_ARRIVE_RADIUS, zDrop);
            ASSERT_TRUE(old.has_value()) << from.name;
            float const oldJudged = Dist3(*old, Z::GAHZ_BANK.x, Z::GAHZ_BANK.y, OLD_BANK_Z);
            EXPECT_GT(oldJudged, Z::PRE_CLEAR_JUDGE_RADIUS) << from.name << " zDrop " << zDrop;
            if (zDrop == 0.5f)
                std::printf("    arrive at (%.1f, %.1f, %.1f): judged %.2f yd (old data: %.2f yd)\n", at->x, at->y,
                            at->z, judged, oldJudged);
        }
    }
}

// What the tank's point move asks the core for: PathGenerator's start and end
// polys (a 3/5/3 box) and corridor under the headless-bot filter (ground and
// water, no steep slopes, lava or slime). From each stall spot the end is on the
// bank's own poly, the corridor is complete, and the straight path ends on the
// bank: nothing on the mesh keeps the tank off it.
TEST(ZulGurubRouteProbe, TheCorePathFromTheBankStallsReachesTheBank)
{
    std::shared_ptr<dtNavMesh> mesh = LoadOrSkip();
    if (!mesh)
        GTEST_SKIP() << "DC_PROBE_MMAPS unset or map 309 mmaps missing";

    dtNavMeshQuery* q = dtAllocNavMeshQuery();
    ASSERT_TRUE(q && dtStatusSucceed(q->init(mesh.get(), 2048)));
    dtQueryFilter f;
    f.setIncludeFlags(NAV_GROUND | NAV_WATER);
    f.setExcludeFlags(NAV_MAGMA | NAV_SLIME | NAV_GROUND_STEEP);
    f.setAreaCost(NAV_WATER, 5.0f);
    float const ext[3] = { 3.0f, 5.0f, 3.0f };

    for (Pt const& from : { BANK_STALL_1, BANK_STALL_2, BANK_STALL_3 })
    {
        float const s[3] = { from.y, from.z, from.x };
        float const e[3] = { Z::GAHZ_BANK.y, Z::GAHZ_BANK.z, Z::GAHZ_BANK.x };
        dtPolyRef sref = 0, eref = 0;
        float sn[3], en[3];
        ASSERT_TRUE(dtStatusSucceed(q->findNearestPoly(s, ext, &f, &sref, sn)) && sref) << from.name;
        ASSERT_TRUE(dtStatusSucceed(q->findNearestPoly(e, ext, &f, &eref, en)) && eref) << from.name;
        EXPECT_LT(dtVdist(s, sn), 7.0f) << from.name;   // PathGenerator's far-from-poly limit
        EXPECT_LT(dtVdist(e, en), 1.0f) << from.name;   // the bank is on the mesh
        std::vector<dtPolyRef> corr(256);
        int n = 0;
        ASSERT_TRUE(dtStatusSucceed(q->findPath(sref, eref, sn, en, &f, corr.data(), &n, 256))) << from.name;
        ASSERT_GT(n, 0) << from.name;
        EXPECT_EQ(corr[n - 1], eref) << from.name;
        float pts[32 * 3];
        int np = 0;
        q->findStraightPath(sn, en, corr.data(), n, pts, nullptr, nullptr, &np, 32);
        ASSERT_GE(np, 2) << from.name;
        float const gap = std::hypot(pts[(np - 1) * 3 + 2] - Z::GAHZ_BANK.x, pts[(np - 1) * 3] - Z::GAHZ_BANK.y);
        std::printf("  %-18s core path: %d polys, %d pts, end (%.1f, %.1f, %.1f), %.2f yd from the bank\n", from.name,
                    n, np, pts[(np - 1) * 3 + 2], pts[(np - 1) * 3], pts[(np - 1) * 3 + 1], gap);
        EXPECT_LT(gap, 0.5f) << from.name;
    }
    dtFreeNavMeshQuery(q);
}

namespace
{
    // The bank-trash packs that were up when tr-20261207-095951-1 stalled at the bank (both pulled right after it):
    // the Champions north of it and the Skullsplitter Speaker's pack west of it, inside GAHZ_BANK_CLEAR.
    constexpr Pt CHAMPION = { -11772.2f, -1625.2f, 21.2f, "Champion 51431" };
    constexpr Pt SPEAKER  = { -11790.3f, -1671.5f, 21.2f, "Speaker 49657" };
    // Where the tank stood (stuck context line), and just inside the arrival ring on its route.
    constexpr Pt BANK_STALL_4 = { -11738.2f, -1679.0f, 17.0f, "bank stall 4" };

    // PathGenerator's straight path under the headless-bot filter, as in TheCorePathFromTheBankStallsReachesTheBank.
    std::vector<G3D::Vector3> CorePath(dtNavMesh const* mesh, G3D::Vector3 const& from, Pt const& to)
    {
        std::vector<G3D::Vector3> out;
        dtNavMeshQuery* q = dtAllocNavMeshQuery();
        if (q && dtStatusSucceed(q->init(mesh, 2048)))
        {
            dtQueryFilter f;
            f.setIncludeFlags(NAV_GROUND | NAV_WATER);
            f.setExcludeFlags(NAV_MAGMA | NAV_SLIME | NAV_GROUND_STEEP);
            f.setAreaCost(NAV_WATER, 5.0f);
            float const ext[3] = { 3.0f, 5.0f, 3.0f };
            float const s[3] = { from.y, from.z, from.x };
            float const e[3] = { to.y, to.z, to.x };
            dtPolyRef sref = 0, eref = 0;
            float sn[3], en[3];
            std::vector<dtPolyRef> corr(512);
            int n = 0;
            if (dtStatusSucceed(q->findNearestPoly(s, ext, &f, &sref, sn)) && sref &&
                dtStatusSucceed(q->findNearestPoly(e, ext, &f, &eref, en)) && eref &&
                dtStatusSucceed(q->findPath(sref, eref, sn, en, &f, corr.data(), &n, 512)) && n > 0)
            {
                std::vector<float> pts(74 * 3);
                int np = 0;
                q->findStraightPath(sn, en, corr.data(), n, pts.data(), nullptr, nullptr, &np, 74);
                for (int i = 0; i < np; ++i)
                    out.emplace_back(pts[i * 3 + 2], pts[i * 3], pts[i * 3 + 1]);
            }
        }
        dtFreeNavMeshQuery(q);
        return out;
    }

    // The point `along` yards down a polyline (the last point when it is shorter).
    G3D::Vector3 Along(std::vector<G3D::Vector3> const& pts, float along)
    {
        for (std::size_t i = 1; i < pts.size(); ++i)
        {
            float const leg = (pts[i] - pts[i - 1]).length();
            if (along <= leg)
                return pts[i - 1] + (pts[i] - pts[i - 1]) * (along / leg);
            along -= leg;
        }
        return pts.back();
    }
}

// The fourth bank stall (STAGE-BR-GZ4): not the mesh. From where the tank stood, and from the first point of its
// route inside the arrival ring, the walk to either live bank pack leaves the ring within a yard, while the route
// walks back into it. So the clear's engage (on an "arrived" tick) and the advance (on the next, "not arrived" tick)
// undo each other: 0.02-0.12 yd a tick in the live log. The leading MoveTo in the event (it latches the arrival for
// the whole persistent event) is the fix; this pins the geometry that made it necessary.
TEST(ZulGurubRouteProbe, TheBankPacksPullTheTankOutOfTheArrivalRing)
{
    std::shared_ptr<dtNavMesh> mesh = LoadOrSkip();
    if (!mesh)
        GTEST_SKIP() << "DC_PROBE_MMAPS unset or map 309 mmaps missing";

    std::optional<G3D::Vector3> const anchor = SnapToMesh(mesh.get(), Z::GAHZ_BANK.x, Z::GAHZ_BANK.y, Z::GAHZ_BANK.z);
    ASSERT_TRUE(anchor.has_value());

    DcNavHarness::RouteResult const r = ToBank(mesh.get(), BANK_STALL_4);
    ASSERT_TRUE(r.reachable);
    EXPECT_LT(BankGap(r), 1.0f);
    std::optional<G3D::Vector3> const ring = FirstArrival(r, *anchor, Z::SUMMON_ARRIVE_RADIUS, 0.0f);
    ASSERT_TRUE(ring.has_value());

    G3D::Vector3 const stall(BANK_STALL_4.x, BANK_STALL_4.y, BANK_STALL_4.z);
    for (G3D::Vector3 const& from : { stall, *ring })
    {
        float const d0 = Dist3(from, anchor->x, anchor->y, anchor->z);
        for (Pt const& pack : { CHAMPION, SPEAKER })
        {
            std::vector<G3D::Vector3> const path = CorePath(mesh.get(), from, pack);
            ASSERT_GE(path.size(), 2u) << pack.name;
            EXPECT_LT(Dist3(path.back(), pack.x, pack.y, pack.z), 3.0f) << pack.name << " reachable";
            float const d1 = Dist3(Along(path, 1.0f), anchor->x, anchor->y, anchor->z);
            std::printf("  from (%.1f, %.1f, %.1f) %.2f yd off the anchor: 1 yd toward %-14s -> %.2f yd (%zu pts)\n",
                        from.x, from.y, from.z, d0, pack.name, d1, path.size());
            EXPECT_GT(d1, d0) << pack.name;
            EXPECT_GT(d1, Z::SUMMON_ARRIVE_RADIUS) << pack.name << " leaves the arrival ring";
        }
    }
}
