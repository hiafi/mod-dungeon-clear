/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

// Authored-data lints for the classic raid patches that summon a boss with no
// creature spawn row: Zul'Gurub's Arlokk (the Gong of Bethekk; the rework's
// roster also moves Jeklik and Mandokir and adds the summoned Gahz'ranka and
// Edge of Madness as optional objectives) and Temple of
// Ahn'Qiraj's Ouro (his mound), plus the BWL panel placement of the Razorgore
// orb run. No world state: these pin the shapes the runtime relies on.

#include "gtest/gtest.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "Ai/Dungeon/DungeonClear/Data/DungeonEventRegistry.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonEventTables.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/ZulGurubData.h"
#include "Ai/Dungeon/DungeonClear/Data/BossPullbackRegistry.h"
#include "Ai/Dungeon/DungeonClear/Data/DcEventDoorRegistry.h"
#include "Ai/Dungeon/DungeonClear/Overrides/BossRosterRegistry.h"
#include "Ai/Dungeon/DungeonClear/Util/DcDifficulty.h"

namespace
{
    DungeonBossInfo Static(uint32 entry, uint32 index, uint32 mapId)
    {
        DungeonBossInfo b;
        b.entry = entry;
        b.encounterIndex = index;
        b.mapId = mapId;
        return b;
    }

    DungeonBossInfo const* FindEntry(std::vector<DungeonBossInfo> const& v, uint32 entry)
    {
        for (DungeonBossInfo const& b : v)
            if (b.entry == entry)
                return &b;
        return nullptr;
    }
}

TEST(DcClassicRaidsTest, ZulGurubAddsArlokkOnTheGong)
{
    // The seven ZG bosses that do have spawn rows, at their DBC order.
    std::vector<DungeonBossInfo> base = {
        Static(14507, 0, 309), Static(14517, 1, 309), Static(14510, 2, 309),
        Static(11382, 3, 309), Static(14509, 5, 309), Static(11380, 8, 309),
        Static(14834, 9, 309),
    };
    auto const out = BossRosterRegistry::Apply(309, DcDiffKey::Raid(0), base);
    // Jeklik and Mandokir re-anchored; Arlokk, Gahz'ranka and the Edge added.
    ASSERT_EQ(out.size(), 10u);

    DungeonBossInfo const* arlokk = FindEntry(out, 14515);
    ASSERT_NE(arlokk, nullptr);
    EXPECT_EQ(arlokk->kind, DungeonAnchorKind::Boss);
    EXPECT_EQ(arlokk->doneBossStateIndex, 3);  // DATA_ARLOKK
    EXPECT_GE(arlokk->encounterIndex, 32u);    // never aliases a DBC bit
    EXPECT_EQ(arlokk->orderOverride, 7);
    EXPECT_NEAR(arlokk->x, -11569.2f, 0.1f);   // on the gong
}

TEST(DcClassicRaidsTest, ZulGurubForcesJeklikToHerGroundSpot)
{
    // The rework lands her at a fixed ground spot in the bowl (section 7 #24 A); the
    // pull-back row's camp moved there from the west rim, still forcing her off
    // the ledge the navmesh can't reach.
    BossPullback const* row = BossPullbackRegistry::Find(309, 14517);
    ASSERT_NE(row, nullptr);
    EXPECT_GT(row->forceAggroRange, 0.0f);
    EXPECT_FALSE(row->summonWhenStuckBelow);
    EXPECT_FLOAT_EQ(row->campX, DcZulGurub::JEKLIK_GROUND.x);
    EXPECT_FLOAT_EQ(row->campY, DcZulGurub::JEKLIK_GROUND.y);
    EXPECT_FLOAT_EQ(row->campZ, DcZulGurub::JEKLIK_GROUND.z);

    // Her roster anchor has to be the same camp, or boss navigation walks the
    // party under the ledge and the pull never arms (it gates on the anchor).
    std::vector<DungeonBossInfo> base = {
        Static(14507, 0, 309), Static(14517, 1, 309), Static(14510, 2, 309),
        Static(11382, 3, 309), Static(14509, 5, 309), Static(11380, 8, 309),
        Static(14834, 9, 309),
    };
    auto const out = BossRosterRegistry::Apply(309, DcDiffKey::Raid(0), base);
    DungeonBossInfo const* jeklik = FindEntry(out, 14517);
    ASSERT_NE(jeklik, nullptr);
    EXPECT_EQ(jeklik->kind, DungeonAnchorKind::Boss);
    EXPECT_EQ(jeklik->encounterIndex, 1u) << "keeps her own kill-bit";
    EXPECT_FLOAT_EQ(jeklik->x, row->campX);
    EXPECT_FLOAT_EQ(jeklik->y, row->campY);
    EXPECT_FLOAT_EQ(jeklik->z, row->campZ);
}

TEST(DcClassicRaidsTest, ZulGurubMandokirWaitsAtTheSpeaker)
{
    std::vector<DungeonBossInfo> base = {
        Static(14507, 0, 309), Static(14517, 1, 309), Static(14510, 2, 309),
        Static(11382, 3, 309), Static(14509, 5, 309), Static(11380, 8, 309),
        Static(14834, 9, 309),
    };
    auto const out = BossRosterRegistry::Apply(309, DcDiffKey::Raid(0), base);
    DungeonBossInfo const* mandokir = FindEntry(out, 11382);
    ASSERT_NE(mandokir, nullptr);
    EXPECT_EQ(mandokir->encounterIndex, 3u) << "keeps his own kill-bit";
    EXPECT_FLOAT_EQ(mandokir->x, DcZulGurub::MANDOKIR_FIGHT.x);   // the plaza, not his ledge
    EXPECT_FLOAT_EQ(mandokir->y, DcZulGurub::MANDOKIR_FIGHT.y);

    // The Speaker's death starts him: a repeatable engage folded into his panel.
    DungeonEvent const* ev = DungeonEventRegistry::Find(309, DcZulGurub::EVENT_SPEAKER);
    ASSERT_NE(ev, nullptr);
    EXPECT_EQ(ev->activation, EventActivation::Conditional);
    EXPECT_TRUE(ev->repeatable);
    EXPECT_EQ(ev->panelGatesBossEntry, 11382u);
    ASSERT_EQ(ev->steps.size(), 3u);
    // First the plaza's north arc, then the rest (D6), trash entries only: the Speaker is the start, never trash.
    EventStep const& north = ev->steps[0];
    EXPECT_EQ(north.kind, EventStepKind::ClearRadius);
    EXPECT_FLOAT_EQ(north.x, DcZulGurub::MANDOKIR_NORTH.center.x);
    EXPECT_FLOAT_EQ(north.y, DcZulGurub::MANDOKIR_NORTH.center.y);
    EXPECT_FLOAT_EQ(north.radius, DcZulGurub::MANDOKIR_NORTH.radius);
    EXPECT_EQ(std::count(north.entryFilter.begin(), north.entryFilter.end(), 11391u), 0);
    EXPECT_FALSE(north.entryFilter.empty());
    EventStep const& clear = ev->steps[1];
    EXPECT_EQ(clear.kind, EventStepKind::ClearRadius);
    EXPECT_FLOAT_EQ(clear.x, DcZulGurub::MANDOKIR_FIGHT.x);
    EXPECT_FLOAT_EQ(clear.y, DcZulGurub::MANDOKIR_FIGHT.y);
    EXPECT_FLOAT_EQ(clear.radius, DcZulGurub::MANDOKIR_PLAZA.radius);
    EXPECT_FALSE(clear.entryFilter.empty());
    EXPECT_EQ(std::count(clear.entryFilter.begin(), clear.entryFilter.end(), 11391u), 0);
    EXPECT_EQ(ev->steps[2].kind, EventStepKind::KillCreature);
    EXPECT_EQ(ev->steps[2].creatureEntry, 11391u);
    // The plaza's chase stays inside the event's reach (the condition keeps it due).
    EXPECT_GT(DcZulGurub::MANDOKIR_SPEAKER_ACTIVATE, DcZulGurub::MANDOKIR_PLAZA.radius);
}

// D6's plaza list (live spawns, SELECT 2026-12-04, 2D from the fight spot): every unit inside the clear's radius and
// band, and its entry on the trash list.
TEST(DcClassicRaidsTest, ZulGurubMandokirPlazaClearCoversD6List)
{
    namespace Z = DcZulGurub;
    struct U
    {
        float x, y, z;
        std::uint32_t entry;
    };
    U const units[] = {
        { -12186.9f, -1977.0f, 133.1f, 11353 },   // Blood Drinker 49279 (29.7)
        { -12187.0f, -1978.9f, 133.3f, 11830 },   // Hakkari Priest 49281
        { -12181.4f, -1980.7f, 134.6f, 11356 },   // Champion 49270
        { -12160.1f, -1952.0f, 134.9f, 14821 },   // Raptor 51453
        { -12222.1f, -1910.3f, 133.5f, 11356 },   // Champion 49793
        { -12258.5f, -1954.7f, 131.7f, 11356 },   // Champion 52104 (60.8)
        { -12241.4f, -1896.1f, 133.2f, 14821 },   // Raptor 51969, the route pack's last (68.8)
    };
    for (U const& u : units)
    {
        float const d = std::hypot(u.x - Z::MANDOKIR_PLAZA.center.x, u.y - Z::MANDOKIR_PLAZA.center.y);
        EXPECT_LE(d, Z::MANDOKIR_PLAZA.radius) << u.x;
        EXPECT_LE(std::fabs(u.z - Z::MANDOKIR_PLAZA.center.z), Z::MANDOKIR_PLAZA.zBand) << u.x;
        EXPECT_NE(std::find(Z::MANDOKIR_PLAZA_TRASH.begin(), Z::MANDOKIR_PLAZA_TRASH.end(), u.entry),
                  Z::MANDOKIR_PLAZA_TRASH.end()) << u.entry;
    }
}

// The north arc (live spawns, SELECT 2026-12-04): the route Raptors, the Champions at (-12217, -1910) and the
// Raptors at (-12182, -1900) inside it; the west pack, the south pack and the east Raptors outside, so the second
// clear takes them nearest-first from the arc (west, south, east: every walk 27.8 yd or more off the Speaker, the
// navmesh grid's shortest paths), and the Speaker himself well out of it.
TEST(DcClassicRaidsTest, ZulGurubMandokirNorthArcFirst)
{
    namespace Z = DcZulGurub;
    struct U
    {
        float x, y, z;
    };
    U const in[] = {
        { -12250.2f, -1900.5f, 131.8f },   // route Raptor 51571 (the arc's far west)
        { -12241.4f, -1896.1f, 133.2f },   // route Raptor 51969
        { -12243.5f, -1912.1f, 130.7f },   // route Raptor 51572
        { -12222.1f, -1910.3f, 133.5f },   // Champion 49793
        { -12212.8f, -1914.3f, 133.5f },   // Champion 49796
        { -12191.9f, -1898.7f, 134.9f },   // Raptor 49274
        { -12179.5f, -1905.8f, 131.4f },   // Raptor 51564
        { -12172.2f, -1899.2f, 132.1f },   // Raptor 51462 (the arc's far east)
    };
    U const out[] = {
        { -12252.2f, -1956.2f, 131.8f },   // west pack, Champion 49798
        { -12186.9f, -1977.0f, 133.1f },   // south pack, Blood Drinker 49279
        { -12160.1f, -1952.0f, 134.9f },   // east Raptor 51453
        { -12147.3f, -1941.8f, 134.2f },   // east Raptor 51978
    };
    auto dist = [](U const& u)
    {
        return std::hypot(u.x - Z::MANDOKIR_NORTH.center.x, u.y - Z::MANDOKIR_NORTH.center.y);
    };
    for (U const& u : in)
    {
        EXPECT_LE(dist(u), Z::MANDOKIR_NORTH.radius) << u.x;
        EXPECT_LE(std::fabs(u.z - Z::MANDOKIR_NORTH.center.z), Z::MANDOKIR_NORTH.zBand) << u.x;
    }
    for (U const& u : out)
        EXPECT_GT(dist(u), Z::MANDOKIR_NORTH.radius) << u.x;
    // The Speaker (-12196.3, -1948.4) is outside the arc; the arc's center is inside the event's reach.
    EXPECT_GT(std::hypot(-12196.3f - Z::MANDOKIR_NORTH.center.x, -1948.4f - Z::MANDOKIR_NORTH.center.y),
              Z::MANDOKIR_NORTH.radius);
    EXPECT_LE(std::hypot(Z::MANDOKIR_NORTH.center.x - Z::MANDOKIR_FIGHT.x, Z::MANDOKIR_NORTH.center.y -
                         Z::MANDOKIR_FIGHT.y) + Z::PRE_CLEAR_JUDGE_RADIUS, Z::MANDOKIR_SPEAKER_ACTIVATE);
    // From the arc's judge spot the west pack is nearer than the south pack and the east Raptors.
    U const judge{ Z::MANDOKIR_NORTH.center.x, Z::MANDOKIR_NORTH.center.y, 0.f };
    auto from = [&judge](U const& u) { return std::hypot(u.x - judge.x, u.y - judge.y); };
    EXPECT_LT(from(out[0]), from(out[1]));
    EXPECT_LT(from(out[0]), from(out[2]));
}

// STAGE-R-W2-A m4: every elite D7 keeps at the edge of Gahz'ranka's arena (Q10's five) is inside the bank clear and
// on its trash list. D7's rev deletes the Berserker 49677 and the north crocolisks 91513-91517; their entries stay on
// the list for the kept Berserker 49668 and crocolisks 49707 / 49708.
TEST(DcClassicRaidsTest, ZulGurubGahzrankaBankClearCoversTheKeptArenaEdge)
{
    namespace Z = DcZulGurub;
    struct U
    {
        float x, y, z;
        std::uint32_t entry;
    };
    U const units[] = {
        { -11790.3f, -1671.5f, 21.2f, 11390 },   // Skullsplitter Speaker 49657
        { -11795.4f, -1670.9f, 21.2f, 11357 },   // Son of Hakkar 49660
        { -11789.1f, -1664.9f, 21.2f, 11830 },   // Hakkari Priest 49661
        { -11726.1f, -1736.4f, 15.7f, 15043 },   // crocolisk 49707
        { -11730.4f, -1743.0f, 15.4f, 15043 },   // crocolisk 49708
    };
    for (U const& u : units)
    {
        EXPECT_LE(std::hypot(u.x - Z::GAHZ_BANK_CLEAR.center.x, u.y - Z::GAHZ_BANK_CLEAR.center.y),
                  Z::GAHZ_BANK_CLEAR.radius) << u.x;
        EXPECT_LE(std::fabs(u.z - Z::GAHZ_BANK_CLEAR.center.z), Z::GAHZ_BANK_CLEAR.zBand) << u.x;
        EXPECT_NE(std::find(Z::GAHZ_BANK_TRASH.begin(), Z::GAHZ_BANK_TRASH.end(), u.entry), Z::GAHZ_BANK_TRASH.end())
            << u.entry;
    }
}

TEST(DcClassicRaidsTest, ZulGurubSummonedEncountersAreOptionalObjectives)
{
    std::vector<DungeonBossInfo> base = {
        Static(14507, 0, 309), Static(14517, 1, 309), Static(14510, 2, 309),
        Static(11382, 3, 309), Static(14509, 5, 309), Static(11380, 8, 309),
        Static(14834, 9, 309),
    };
    auto const out = BossRosterRegistry::Apply(309, DcDiffKey::Raid(0), base);
    struct Want
    {
        std::uint32_t obj, slot, eventId;
        int32 order;
        DcZulGurub::Spot spot;
    };
    for (Want const& w : { Want{ DcZulGurub::OBJ_GAHZRANKA, DcZulGurub::SLOT_GAHZRANKA, DcZulGurub::EVENT_GAHZRANKA,
                                 6, DcZulGurub::GAHZ_BANK },
                           Want{ DcZulGurub::OBJ_EDGE, DcZulGurub::SLOT_EDGE, DcZulGurub::EVENT_EDGE, 4,
                                 DcZulGurub::EDGE_BRAZIER } })
    {
        std::uint32_t const entry = BossRosterRegistry::ObjectiveEntry(w.obj);
        EXPECT_EQ(entry, 0x4F000000u | w.obj);   // the raid test profile's spelling (DcRaidTestProfile.cpp)
        DungeonBossInfo const* o = FindEntry(out, entry);
        ASSERT_NE(o, nullptr) << w.obj;
        EXPECT_EQ(o->kind, DungeonAnchorKind::Objective);
        EXPECT_TRUE(o->optionalByDesign) << "live bot groups cannot summon it";
        EXPECT_EQ(o->doneBossStateIndex, static_cast<int32>(w.slot));
        EXPECT_EQ(o->eventId, w.eventId);
        EXPECT_EQ(o->orderOverride, w.order);
        EXPECT_FLOAT_EQ(o->x, w.spot.x);
        // Arrival holds the tank still, so it must already be inside the staging clear's judge radius
        // (tr-20261207-081100-1: arrived at 12, judged at 12.6 from a center 3.5 yd over the floor, STAGE-BR-GZ3).
        EXPECT_LE(o->arriveRadius + 1.0f, DcZulGurub::PRE_CLEAR_JUDGE_RADIUS) << w.obj;

        DungeonEvent const* ev = DungeonEventRegistry::Find(309, w.eventId);
        ASSERT_NE(ev, nullptr) << w.eventId;
        EXPECT_EQ(ev->activation, EventActivation::Anchored);
        ASSERT_EQ(ev->steps.size(), 6u);
        // A leading MoveTo, done on the tick the tank arrives: a persistent event that starts with a MoveTo stays
        // "arrived" while its clear walks the tank out to a pack past the ring (tr-20261207-095951-1, STAGE-BR-GZ4).
        EXPECT_TRUE(ev->persistent);
        EXPECT_EQ(ev->steps[0].kind, EventStepKind::MoveTo);
        EXPECT_EQ(ev->steps[0].bossStateId, -1);
        EXPECT_EQ(ev->steps[0].creatureEntry, 0u);
        EXPECT_FLOAT_EQ(ev->steps[0].x, w.spot.x);
        EXPECT_FLOAT_EQ(ev->steps[0].y, w.spot.y);
        EXPECT_FLOAT_EQ(ev->steps[0].z, w.spot.z);
        EXPECT_GE(ev->steps[0].radius, o->arriveRadius + 0.5f);
        EXPECT_EQ(ev->steps[1].kind, EventStepKind::ClearRadius);    // the staging ground's trash (D7, D8)
        EXPECT_FLOAT_EQ(ev->steps[1].x, w.spot.x);
        EXPECT_FLOAT_EQ(ev->steps[1].y, w.spot.y);
        EXPECT_FLOAT_EQ(ev->steps[1].z, w.spot.z);   // judged from the anchor's own spot
        EXPECT_FALSE(ev->steps[1].entryFilter.empty()) << "trash entries only: the bodies are no roster bosses";
        for (std::uint32_t body : { DcZulGurub::NPC_GAHZRANKA, DcZulGurub::NPC_GRILEK, DcZulGurub::NPC_HAZZARAH,
                                    DcZulGurub::NPC_RENATAKI, DcZulGurub::NPC_WUSHOOLAY })
            EXPECT_EQ(std::count(ev->steps[1].entryFilter.begin(), ev->steps[1].entryFilter.end(), body), 0);
        DcZulGurub::PointClear const* pre = DcZulGurub::SummonPreClear(
            w.obj == DcZulGurub::OBJ_EDGE ? DcZulGurub::SUMMON_EDGE : DcZulGurub::SUMMON_GAHZRANKA);
        ASSERT_NE(pre, nullptr);
        EXPECT_FLOAT_EQ(ev->steps[1].radius, pre->radius);   // the summon waits on the same clear
        EXPECT_EQ(ev->steps[2].kind, EventStepKind::MoveTo);         // hold until the summon stands
        EXPECT_FLOAT_EQ(ev->steps[2].x, w.spot.x);
        EXPECT_EQ(ev->steps[3].kind, EventStepKind::Wait);           // he lands / the heroic three stand
        EXPECT_GE(ev->steps[3].durationMs, 3000u);
        EXPECT_EQ(ev->steps[4].kind, EventStepKind::KillCreature);   // engage it
        EXPECT_EQ(ev->steps[5].kind, EventStepKind::MoveTo);         // hold until the slot is DONE
        EXPECT_EQ(ev->steps[5].bossStateId, static_cast<int32>(w.slot));
    }
}

TEST(DcClassicRaidsTest, ZulGurubGongEventGatesArlokk)
{
    DungeonEvent const* ev = DungeonEventRegistry::Find(309, 1);
    ASSERT_NE(ev, nullptr);
    EXPECT_EQ(ev->activation, EventActivation::Conditional);
    // Repeatable keeps it pending (no not-spawned stall) until she dies.
    EXPECT_TRUE(ev->repeatable);
    EXPECT_EQ(ev->panelGatesBossEntry, 14515u);
    // The pull hold covers the gong platform only, not the ~58 elites within the
    // default 80yd.
    EXPECT_FLOAT_EQ(ev->summonHoldRadius, 20.0f);
    ASSERT_EQ(ev->steps.size(), 2u);
    // The plaza and its galleries first (D5), then the ring.
    EXPECT_EQ(ev->steps[0].kind, EventStepKind::ClearRadius);
    EXPECT_FLOAT_EQ(ev->steps[0].radius, DcZulGurub::ARLOKK_PLAZA.radius);
    EXPECT_EQ(ev->steps[1].kind, EventStepKind::UseGameObject);
    EXPECT_EQ(ev->steps[1].goEntry, 180526u);
    EXPECT_NE(ev->steps[1].goEntry, 301425u) << "the floor gong is the fight's, never DC's";
}

// STAGE-R-PRI-B m3: her walk home from the summon is not under evade, so DC holds the raid on the gong while she
// walks (no pull before she arrives) and lets go when she stands home or has pulled.
TEST(DcClassicRaidsTest, ZulGurubArlokkWalkHoldsOnTheGong)
{
    namespace Z = DcZulGurub;
    DungeonEvent const* ev = DungeonEventRegistry::Find(309, Z::EVENT_ARLOKK_WALK);
    ASSERT_NE(ev, nullptr);
    EXPECT_EQ(ev->activation, EventActivation::Conditional);
    EXPECT_TRUE(ev->repeatable) << "the evade walk after a wipe holds the same way";
    EXPECT_EQ(ev->panelGatesBossEntry, Z::NPC_ARLOKK);
    ASSERT_EQ(ev->steps.size(), 2u);
    EXPECT_EQ(ev->steps[0].kind, EventStepKind::MoveTo);
    EXPECT_FLOAT_EQ(ev->steps[0].x, Z::GONG.x);
    EXPECT_FLOAT_EQ(ev->steps[0].y, Z::GONG.y);
    EXPECT_EQ(ev->steps[1].kind, EventStepKind::Wait);
    EXPECT_LE(ev->steps[1].durationMs, 2000u) << "a short poll: the condition ends the hold";
    // No step engages, rings or clicks anything.
    for (EventStep const& st : ev->steps)
        EXPECT_TRUE(st.kind == EventStepKind::MoveTo || st.kind == EventStepKind::Wait);

    // The gong event comes first among her conditional rows, so the pull hold keeps its radius
    // (DcTargeting's FindPendingSummonEvent takes the first).
    std::vector<DungeonEvent const*> const rows = DungeonEventRegistry::Conditional(309, DcDiffKey::Raid(0));
    auto const gongAt = std::find_if(rows.begin(), rows.end(),
                                     [](DungeonEvent const* e) { return e->id == DcZulGurub::EVENT_RING_GONG; });
    auto const walkAt = std::find_if(rows.begin(), rows.end(),
                                     [](DungeonEvent const* e) { return e->id == DcZulGurub::EVENT_ARLOKK_WALK; });
    ASSERT_NE(gongAt, rows.end());
    ASSERT_NE(walkAt, rows.end());
    EXPECT_LT(gongAt, walkAt);

    // The gong stands 7 yd west of her home; the summon spot is 55 yd east, so the hold is off her path.
    EXPECT_NEAR(std::hypot(Z::GONG.x - Z::ARLOKK_HOME.x, Z::GONG.y - Z::ARLOKK_HOME.y), 7.3f, 0.2f);
    EXPECT_GT(std::hypot(-11507.2f - Z::GONG.x, -1628.1f - Z::GONG.y),
              std::hypot(-11507.2f - Z::ARLOKK_HOME.x, -1628.1f - Z::ARLOKK_HOME.y));
}

TEST(DcClassicRaidsTest, ZulGurubArlokkWalkingHomeReadsTheMotion)
{
    using DcZulGurub::ArlokkWalkingHome;
    // The home motion holds anywhere on the walk, even when its spline pauses.
    EXPECT_TRUE(ArlokkWalkingHome(/*homeMotion*/ true, /*moving*/ true, 55.0f));
    EXPECT_TRUE(ArlokkWalkingHome(true, false, 20.0f));
    // Another move (a passive walk a fix may give her) holds only while it is still short of home.
    EXPECT_TRUE(ArlokkWalkingHome(false, true, 20.0f));
    EXPECT_FALSE(ArlokkWalkingHome(false, true, DcZulGurub::ARLOKK_HOME_ARRIVE - 0.5f));
    // Standing still anywhere is arrived: a walk that stops short never holds the raid.
    EXPECT_FALSE(ArlokkWalkingHome(false, false, 20.0f));
    EXPECT_FALSE(ArlokkWalkingHome(false, false, 0.0f));
}

// D5's plaza list (live spawns, 2D from the clear's center): every unit inside it and its band; the upper gallery
// (z 71.4) out of band.
TEST(DcClassicRaidsTest, ZulGurubArlokkPlazaClearCoversD5List)
{
    namespace Z = DcZulGurub;
    struct U
    {
        float x, y, z;
    };
    U const in[] = {
        { -11595.6f, -1622.8f, 46.5f },   // Berserker 91444 (patrol 914440's spawn)
        { -11573.4f, -1665.5f, 49.5f },   // gallery Panther 49338
        { -11519.3f, -1642.4f, 49.5f },   // gallery Panther 51375
        { -11542.2f, -1609.8f, 60.5f },   // Shadow Hunter 49329
        { -11534.6f, -1610.8f, 60.5f },   // Panther 49339
        { -11511.8f, -1643.5f, 49.6f },   // Shadow Hunter 51365
        { -11588.0f, -1663.9f, 51.7f },   // Blood Drinker 51592
        { -11504.f, -1622.f, 49.5f },     // the gallery pack at (-11504, -1622)
    };
    for (U const& u : in)
    {
        EXPECT_LE(std::hypot(u.x - Z::ARLOKK_PLAZA.center.x, u.y - Z::ARLOKK_PLAZA.center.y), Z::ARLOKK_PLAZA.radius)
            << u.x;
        EXPECT_LE(std::fabs(u.z - Z::ARLOKK_PLAZA.center.z), Z::ARLOKK_PLAZA.zBand) << u.x;
    }
    // The upper gallery's Shadow Hunter 51354 (z 71.4) stays out.
    EXPECT_GT(std::fabs(71.4f - Z::ARLOKK_PLAZA.center.z), Z::ARLOKK_PLAZA.zBand);
    // The gong event stays due across the clear: its reach covers the plaza's far edge from the gong.
    float const gongToFar = std::hypot(Z::GONG.x - Z::ARLOKK_PLAZA.center.x, Z::GONG.y - Z::ARLOKK_PLAZA.center.y) +
                            Z::ARLOKK_PLAZA.radius;
    EXPECT_GE(Z::ARLOKK_GONG_ACTIVATE, gongToFar);
}

// D1: the bowl round her ground spot is cleared before her pull. Not repeatable (it latches), folded into her row.
TEST(DcClassicRaidsTest, ZulGurubJeklikBowlIsClearedFirst)
{
    namespace Z = DcZulGurub;
    DungeonEvent const* ev = DungeonEventRegistry::Find(309, Z::EVENT_JEKLIK_BOWL);
    ASSERT_NE(ev, nullptr);
    EXPECT_EQ(ev->activation, EventActivation::Conditional);
    EXPECT_FALSE(ev->repeatable);
    EXPECT_EQ(ev->panelGatesBossEntry, Z::NPC_JEKLIK);
    ASSERT_EQ(ev->steps.size(), 1u);
    EventStep const& clear = ev->steps[0];
    EXPECT_EQ(clear.kind, EventStepKind::ClearRadius);
    EXPECT_FLOAT_EQ(clear.x, Z::JEKLIK_GROUND.x);
    EXPECT_FLOAT_EQ(clear.y, Z::JEKLIK_GROUND.y);
    EXPECT_FLOAT_EQ(clear.radius, Z::JEKLIK_BOWL.radius);
    EXPECT_FLOAT_EQ(clear.zBand, Z::JEKLIK_BOWL.zBand);

    struct U
    {
        float x, y, z;
    };
    // D1's four packs and the bat patrol's spawn, on the bowl floor.
    U const in[] = {
        { -12139.7f, -1462.7f, 130.7f },   // (-12140, -1462)
        { -12138.7f, -1462.7f, 132.7f },   // Bat Rider 49189, its farthest member (70.5)
        { -12199.8f, -1432.7f, 133.3f },   // (-12200, -1433)
        { -12229.8f, -1411.0f, 131.8f },   // (-12230, -1411), the patrol 521360's spawn
        { -12279.7f, -1437.8f, 130.7f },   // (-12280, -1438) (74.6)
    };
    for (U const& u : in)
    {
        EXPECT_LE(std::hypot(u.x - clear.x, u.y - clear.y), clear.radius) << u.x;
        EXPECT_LE(std::fabs(u.z - clear.z), clear.zBand) << u.x;
    }
    // The ledge bats wander in the air off the mesh: the band leaves the lowest of them (91551, z 143.5).
    EXPECT_GT(143.5f - clear.z, clear.zBand);
    // Her ledge is far outside: the clear never reaches for her.
    EXPECT_GT(std::hypot(Z::JEKLIK_LEDGE.x - clear.x, Z::JEKLIK_LEDGE.y - clear.y), clear.radius);
}

// The DungeonEncounter bits DC's completion reads (DT-RH: normal and heroic rows carry the same bit), on both
// difficulties' rosters.
TEST(DcClassicRaidsTest, ZulGurubRosterKeepsTheEncounterBitsOnBothDifficulties)
{
    namespace Z = DcZulGurub;
    std::vector<DungeonBossInfo> base = {
        Static(Z::NPC_VENOXIS, Z::BIT_VENOXIS, 309), Static(Z::NPC_JEKLIK, Z::BIT_JEKLIK, 309),
        Static(Z::NPC_MARLI, Z::BIT_MARLI, 309), Static(Z::NPC_MANDOKIR, Z::BIT_MANDOKIR, 309),
        Static(Z::NPC_THEKAL, Z::BIT_THEKAL, 309), Static(Z::NPC_JINDO, Z::BIT_JINDO, 309),
        Static(Z::NPC_HAKKAR, Z::BIT_HAKKAR, 309),
    };
    for (std::uint32_t diff : { 0u, 2u })   // normal, the raid heroic (RAID_DIFFICULTY_10MAN_HEROIC)
    {
        auto const out = BossRosterRegistry::Apply(309, DcDiffKey::Raid(diff), base);
        ASSERT_EQ(out.size(), 10u) << diff;
        struct Bit
        {
            std::uint32_t entry, bit;
        };
        for (Bit const& b : { Bit{ Z::NPC_VENOXIS, Z::BIT_VENOXIS }, Bit{ Z::NPC_JEKLIK, Z::BIT_JEKLIK },
                              Bit{ Z::NPC_MARLI, Z::BIT_MARLI }, Bit{ Z::NPC_MANDOKIR, Z::BIT_MANDOKIR },
                              Bit{ Z::NPC_THEKAL, Z::BIT_THEKAL }, Bit{ Z::NPC_JINDO, Z::BIT_JINDO },
                              Bit{ Z::NPC_HAKKAR, Z::BIT_HAKKAR } })
        {
            DungeonBossInfo const* b2 = FindEntry(out, b.entry);
            ASSERT_NE(b2, nullptr) << b.entry;
            EXPECT_EQ(b2->encounterIndex, b.bit) << b.entry << " diff " << diff;
        }
        // The three with no spawn row complete on their slots, never on a DBC bit they could alias.
        DungeonBossInfo const* arlokk = FindEntry(out, Z::NPC_ARLOKK);
        ASSERT_NE(arlokk, nullptr);
        EXPECT_EQ(arlokk->doneBossStateIndex, static_cast<int32>(Z::SLOT_ARLOKK));
        DungeonBossInfo const* gahz = FindEntry(out, BossRosterRegistry::ObjectiveEntry(Z::OBJ_GAHZRANKA));
        ASSERT_NE(gahz, nullptr);
        EXPECT_EQ(gahz->doneBossStateIndex, static_cast<int32>(Z::SLOT_GAHZRANKA));
        EXPECT_EQ(gahz->orderOverride, static_cast<int32>(Z::BIT_GAHZRANKA));
        DungeonBossInfo const* edge = FindEntry(out, BossRosterRegistry::ObjectiveEntry(Z::OBJ_EDGE));
        ASSERT_NE(edge, nullptr);
        EXPECT_EQ(edge->doneBossStateIndex, static_cast<int32>(Z::SLOT_EDGE));
        EXPECT_EQ(edge->orderOverride, static_cast<int32>(Z::BIT_EDGE));
        EXPECT_EQ(arlokk->orderOverride, static_cast<int32>(Z::BIT_ARLOKK));
    }
}

// The map's two door GOs, ignored by navigation as one cluster; only the forcefield is the instance's.
TEST(DcClassicRaidsTest, ZulGurubDoorsAreNavigationIgnoredAsOneCluster)
{
    EXPECT_TRUE(DcEventDoorRegistry::IsNavigationIgnored(DcZulGurub::GO_FORCEFIELD));
    EXPECT_TRUE(DcEventDoorRegistry::IsNavigationIgnored(DcZulGurub::GO_GATES_OF_ZULGURUB));
    EXPECT_TRUE(DcEventDoorRegistry::IsScriptOnly(DcZulGurub::GO_FORCEFIELD));
    EXPECT_FALSE(DcEventDoorRegistry::IsNavigationIgnored(DcZulGurub::GO_GONG_OF_BETHEKK));
}

TEST(DcClassicRaidsTest, AhnQirajAddsOuroOnHisMound)
{
    std::vector<DungeonBossInfo> base = {
        Static(15263, 0, 531), Static(15544, 1, 531), Static(15516, 2, 531),
        Static(15510, 3, 531), Static(15299, 4, 531), Static(15509, 5, 531),
        Static(15275, 6, 531), Static(15727, 8, 531),
    };
    auto const out = BossRosterRegistry::Apply(531, DcDiffKey::Raid(0), base);
    ASSERT_EQ(out.size(), 9u);

    DungeonBossInfo const* ouro = FindEntry(out, 15517);
    ASSERT_NE(ouro, nullptr);
    EXPECT_EQ(ouro->kind, DungeonAnchorKind::Boss);
    EXPECT_EQ(ouro->doneBossStateIndex, 8);  // DATA_OURO
    EXPECT_GE(ouro->encounterIndex, 32u);
    EXPECT_EQ(ouro->orderOverride, 7);
    EXPECT_NEAR(ouro->x, -9173.09f, 0.1f);   // on the spawner
}

TEST(DcClassicRaidsTest, AhnQirajMoundEventGarrisonsUntilOuroIsUp)
{
    DungeonEvent const* ev = DungeonEventRegistry::Find(531, 1);
    ASSERT_NE(ev, nullptr);
    EXPECT_EQ(ev->activation, EventActivation::Conditional);
    EXPECT_TRUE(ev->repeatable);
    EXPECT_EQ(ev->panelGatesBossEntry, 15517u);
    EXPECT_FLOAT_EQ(ev->summonHoldRadius, 0.0f);  // default 80yd: no trash near the mound
    ASSERT_EQ(ev->steps.size(), 1u);
    EXPECT_EQ(ev->steps[0].kind, EventStepKind::MoveTo);
    EXPECT_EQ(ev->steps[0].creatureEntry, 15517u);  // the spawn gate
}

TEST(DcClassicRaidsTest, RazorgoreOrbRunListsAfterGrethok)
{
    // Display placement only: it must NOT gate Razorgore, which would also stand
    // the pull pipeline down around him.
    DungeonEvent const* ev = DungeonEventRegistry::Find(469, DcBlackwingLair::EVENT_RAZORGORE_ORB);
    ASSERT_NE(ev, nullptr);
    EXPECT_EQ(ev->panelSortAfterBossEntry, DcBlackwingLair::NPC_GRETHOK_THE_CONTROLLER);
    EXPECT_EQ(ev->panelGatesBossEntry, 0u);
}
