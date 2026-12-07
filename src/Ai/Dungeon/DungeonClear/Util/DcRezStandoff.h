/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#ifndef _PLAYERBOT_DCREZSTANDOFF_H
#define _PLAYERBOT_DCREZSTANDOFF_H

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

// REZ FROM RANGE: where the elected rezzer stands to raise a body that lies inside an
// idle hostile's aggro reach.
//
// The rez rung walks the rezzer at the body and casts from DC_REZ_CAST_RANGE (20yd). A
// body that lies beside an idle mob is a body the rezzer walks into that mob's reach to
// raise. DcRezDecision already stands the recovery down over such a corpse, EXCEPT the
// leader's: the run only ticks on its leader, so standing down over that body leaves
// nobody to carry on (Karazhan's Attumen stables). The Stockade showed what the walk then
// costs: the tank died 10.6yd from Hamhock (12yd notice), the reset boss stood idle on
// his spawn, and the priest walked to the body and pulled him again with two players in
// the hall (tr-20261207-105915-2, the run's end).
//
// A party resurrect reaches 30yd, and the raised player does not stand up on the corpse:
// Player::ResurectUsingRequestData teleports them to the CASTER's position first (the
// request stores the caster's spot, SpellEffects.cpp EffectResurrect). So a cast from a
// spot outside every idle hostile's reach wakes nothing and brings the body out to the
// rezzer. This kernel picks that spot; the glue (DungeonClearRezPartyAction) checks each
// candidate against the live map (navmesh, line of sight to the body, a path that stays
// out of every reach) in the order given here, takes the first that passes, and walks to
// the body as before when none does.
//
// Generic: it only changes anything when the body lies inside an idle hostile's reach
// plus the margin. Every other body is walked to exactly as before.
//
// Pure: no engine types, unit-tested in t/TestRezStandoff.cpp.
namespace DcRezStandoff
{
    struct Point
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    // One idle, live hostile near the body: where it stands (its home when it is walking
    // back from an evade) and the reach at which it notices the rezzer
    // (Creature::GetAggroRange, centre to centre, 3D).
    struct Hostile
    {
        Point at;
        float reach = 0.0f;
    };

    // Yards kept beyond every reach: a spot this close to the edge still holds when the
    // navmesh snap or the arrival moves the rezzer a yard or two.
    inline constexpr float kMargin = 3.0f;
    // Yards inside the spell's range the cast spot stands: the arrival band, and the
    // range check's own rounding.
    inline constexpr float kRangeSlack = 2.0f;
    // The innermost ring searched: closer than this to the body is no standoff.
    inline constexpr float kMinRing = 6.0f;
    // Ring step and bearings per ring.
    inline constexpr float kRingStep = 4.0f;
    inline constexpr int kBearings = 16;

    inline float Dist(Point const& a, Point const& b)
    {
        float const dx = a.x - b.x;
        float const dy = a.y - b.y;
        float const dz = a.z - b.z;
        return std::sqrt(dx * dx + dy * dy + dz * dz);
    }

    inline float Dist2d(Point const& a, Point const& b)
    {
        float const dx = a.x - b.x;
        float const dy = a.y - b.y;
        return std::sqrt(dx * dx + dy * dy);
    }

    // Outside every hostile's reach plus `margin`?
    inline bool SpotSafe(Point const& p, std::vector<Hostile> const& hostiles, float margin = kMargin)
    {
        for (Hostile const& h : hostiles)
            if (Dist(p, h.at) < h.reach + margin)
                return false;
        return true;
    }

    // Does the body need a cast from range: does it lie inside some idle hostile's reach
    // plus `margin`? Walking within DC_REZ_CAST_RANGE of it is then a walk into that reach
    // or right up to its edge.
    inline bool NeedsStandoff(Point const& body, std::vector<Hostile> const& hostiles, float margin = kMargin)
    {
        return !SpotSafe(body, hostiles, margin);
    }

    // May the rezzer cast from where it stands: in range of the body (`castRange`, the
    // spell's reach less kRangeSlack) and outside every reach? Line of sight is the glue's.
    inline bool CastFromHere(Point const& rezzer, Point const& body, float castRange,
                             std::vector<Hostile> const& hostiles, float margin = kMargin)
    {
        return Dist(rezzer, body) <= castRange && SpotSafe(rezzer, hostiles, margin);
    }

    // Candidate cast spots around the body, best first: rings from `castRange` in to
    // kMinRing at kBearings each, at the body's height, kept only when outside every
    // reach plus `margin`, ordered by the rezzer's straight-line walk to them (the
    // rezzer comes from the cleared side; the nearest safe spot is on it). At most
    // `maxOut`.
    inline std::vector<Point> Candidates(Point const& body, Point const& rezzer, float castRange,
                                         std::vector<Hostile> const& hostiles, std::size_t maxOut,
                                         float margin = kMargin)
    {
        std::vector<Point> out;
        if (castRange < kMinRing || maxOut == 0)
            return out;
        constexpr float kTwoPi = 6.28318530718f;
        for (float ring = castRange; ring >= kMinRing - 1e-3f; ring -= kRingStep)
            for (int i = 0; i < kBearings; ++i)
            {
                float const a = kTwoPi * float(i) / float(kBearings);
                Point const p{ body.x + std::cos(a) * ring, body.y + std::sin(a) * ring, body.z };
                if (SpotSafe(p, hostiles, margin))
                    out.push_back(p);
            }
        std::stable_sort(out.begin(), out.end(), [&rezzer](Point const& l, Point const& r)
                         { return Dist2d(l, rezzer) < Dist2d(r, rezzer); });
        if (out.size() > maxOut)
            out.resize(maxOut);
        return out;
    }

    // STRANDED-RECOVERY LANDING. The rescue teleports a stray beside its anchor (the tank,
    // or the run owner's corpse after a wipe). An anchor inside an idle hostile's reach
    // makes that landing a pull: the last bot alive was put on the tank's corpse 8.3yd
    // from a reset Hamhock (12yd notice) and pulled him alone (Stockade CLEAR2,
    // tr-20261207-130817-1, pull 2). A landing spot that `NeedsStandoff` is replaced by
    // the nearest of these: rings round the anchor from kMinRing out to `maxRing`, kept
    // outside every reach plus `margin`, nearest the anchor first (the rescued member
    // must still read in range of it). The glue checks each against the live map
    // (navmesh, line of sight and a path from the anchor) and skips the rescue for this
    // member when none passes: a teleport into a reach is worse than a late one.
    inline std::vector<Point> LandingCandidates(Point const& anchor, float maxRing,
                                                std::vector<Hostile> const& hostiles, std::size_t maxOut,
                                                float margin = kMargin)
    {
        return Candidates(anchor, anchor, std::max(maxRing, kMinRing), hostiles, maxOut, margin);
    }

    // 2D distance from `p` to the segment a-b.
    inline float SegmentDist2d(Point const& p, Point const& a, Point const& b)
    {
        float const dx = b.x - a.x;
        float const dy = b.y - a.y;
        float const len2 = dx * dx + dy * dy;
        float t = 0.0f;
        if (len2 > 1e-6f)
            t = std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / len2, 0.0f, 1.0f);
        float const cx = a.x + t * dx - p.x;
        float const cy = a.y + t * dy - p.y;
        return std::sqrt(cx * cx + cy * cy);
    }

    // Does the walk (the rezzer's navmesh path, first point = where it stands) stay outside
    // every reach? A hostile whose reach already covers the start is not judged: the
    // rezzer stands in it unnoticed (a wall, a floor), and every path out begins there.
    // 2D, so a hostile one floor below the path (more than `zBand` off every point of the
    // segment) is left out of that segment.
    inline bool PathClear(std::vector<Point> const& path, std::vector<Hostile> const& hostiles,
                          float margin = 0.0f, float zBand = 8.0f)
    {
        if (path.size() < 2)
            return true;
        for (Hostile const& h : hostiles)
        {
            if (Dist(path.front(), h.at) < h.reach + margin)
                continue;
            for (std::size_t i = 1; i < path.size(); ++i)
            {
                Point const& a = path[i - 1];
                Point const& b = path[i];
                if (std::fabs(a.z - h.at.z) > zBand && std::fabs(b.z - h.at.z) > zBand)
                    continue;
                if (SegmentDist2d(h.at, a, b) < h.reach + margin)
                    return false;
            }
        }
        return true;
    }
}

#endif  // _PLAYERBOT_DCREZSTANDOFF_H
