/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

// Molten Core (map 409), the rework: the mirrored instance contract, the roster and the start events, the room
// pre-clears against the build's spawns, and the raid test profile's own parts (needs, scenario setup, runes).

#include "gtest/gtest.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "Ai/Dungeon/DungeonClear/Data/DungeonEventRegistry.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/MoltenCoreData.h"
#include "Ai/Dungeon/DungeonClear/Data/RoomAggroRegistry.h"
#include "Ai/Dungeon/DungeonClear/Overrides/BossRosterRegistry.h"
#include "Ai/Dungeon/DungeonClear/Overrides/ObjectiveHookRegistry.h"
#include "Ai/Dungeon/DungeonClear/Util/DcDifficulty.h"
#include "TestRun/DcRaidTestProfile.h"

namespace
{
    namespace M = DcMoltenCore;
    namespace P = DcRaidTestProfile;
    using D = P::Disposition;

    constexpr uint32 kEight[] = { M::NPC_LUCIFRON, M::NPC_MAGMADAR, M::NPC_GEHENNAS, M::NPC_GARR,
                                  M::NPC_SHAZZRAH, M::NPC_GEDDON,   M::NPC_SULFURON, M::NPC_GOLEMAGG };

    // The roster as BossSpawnIndex derives it: the eight spawned bosses on DBC bits 0 to 7.
    std::vector<DungeonBossInfo> Statics()
    {
        std::vector<DungeonBossInfo> base;
        for (uint32 i = 0; i < 8; ++i)
        {
            DungeonBossInfo b;
            b.entry = kEight[i];
            b.encounterIndex = i;
            b.mapId = M::MAP_ID;
            base.push_back(b);
        }
        return base;
    }

    P::Profile const& Mc()
    {
        P::Profile const* p = P::Find(M::MAP_ID);
        if (!p)
            throw std::runtime_error("no Molten Core profile");
        return *p;
    }

    struct RaidRun
    {
        P::Profile const& p = Mc();
        std::vector<P::BossProgress> prog = std::vector<P::BossProgress>(Mc().encounterCount);

        std::size_t Idx(std::string_view key) const
        {
            for (std::size_t i = 0; i < p.encounterCount; ++i)
                if (p.encounters[i].key == key)
                    return i;
            throw std::runtime_error("no encounter " + std::string(key));
        }
        void Wipe(std::string_view key) { ++prog[Idx(key)].wipes; }
        void Kill(std::string_view key) { prog[Idx(key)].killed = true; }
        D Of(std::string_view key) const { return P::DispositionOf(p, prog, Idx(key)); }
        void KillFirst(std::size_t n)
        {
            for (std::size_t i = 0; i < n; ++i)
                prog[i].killed = true;
        }
    };

    float Dist(M::Spot const& a, float x, float y, float z)
    {
        return std::sqrt((a.x - x) * (a.x - x) + (a.y - y) * (a.y - y) + (a.z - z) * (a.z - z));
    }

    // A spawn of a trash pull (its nearest or farthest member), or a patrol's nearest point.
    struct Trash
    {
        uint32 pull;
        uint32 entry;
        float x, y, z;
    };

    void ExpectInRoom(uint32 boss, M::Spot const& at, std::vector<Trash> const& in, std::vector<Trash> const& out)
    {
        RoomAggroBoss const* r = RoomAggroRegistry::Find(M::MAP_ID, boss);
        ASSERT_NE(r, nullptr) << boss;
        // Without a pull-out the computed aggro sphere applies, about 28 yd.
        float const safe = r->pullOutRadius > 0.0f ? r->pullOutRadius : 28.0f;
        for (Trash const& t : in)
            EXPECT_TRUE(RoomAggroRegistry::IsRoomTrash(*r, t.entry, Dist(at, t.x, t.y, t.z), safe))
                << boss << " pull " << t.pull << " at " << Dist(at, t.x, t.y, t.z);
        for (Trash const& t : out)
            EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(*r, t.entry, Dist(at, t.x, t.y, t.z), safe))
                << boss << " pull " << t.pull << " at " << Dist(at, t.x, t.y, t.z);
    }
}

// ---- The roster ----------------------------------------------------------------------------------------------------
TEST(DcMoltenCoreTest, RosterIsTheKillOrder)
{
    auto const out = BossRosterRegistry::Apply(M::MAP_ID, DcDiffKey::Raid(0), Statics());
    ASSERT_EQ(out.size(), 12u);
    for (uint32 i = 0; i < 8; ++i)
    {
        EXPECT_EQ(out[i].entry, kEight[i]) << i;   // Shazzrah before Geddon: the slot order
        EXPECT_EQ(BossOrderKey(out[i]), i) << i;
        EXPECT_EQ(out[i].encounterIndex, i) << i;  // each keeps his own kill-bit
        EXPECT_EQ(out[i].kind, DungeonAnchorKind::Boss) << i;
    }
    EXPECT_EQ(out[8].entry, BossRosterRegistry::ObjectiveEntry(M::OBJ_MAJORDOMO_MUSTER));
    EXPECT_EQ(out[9].entry, M::NPC_MAJORDOMO);
    EXPECT_EQ(out[10].entry, BossRosterRegistry::ObjectiveEntry(M::OBJ_SUMMON_RAGNAROS));
    EXPECT_EQ(out[11].entry, M::NPC_RAGNAROS);
}

TEST(DcMoltenCoreTest, GeddonIsAnchoredWhereHeSettles)
{
    auto const out = BossRosterRegistry::Apply(M::MAP_ID, DcDiffKey::Raid(2), Statics());
    ASSERT_GT(out.size(), 5u);
    EXPECT_FLOAT_EQ(out[5].x, M::GEDDON_SETTLED.x);
    EXPECT_FLOAT_EQ(out[5].y, M::GEDDON_SETTLED.y);
    // His shelf is a different place: 230 yd off.
    EXPECT_GT(Dist(M::GEDDON_SETTLED, M::GEDDON_SHELF.x, M::GEDDON_SHELF.y, M::GEDDON_SHELF.z), 200.0f);
    // The hold stands outside a boss's aggro of the spot he settles on.
    EXPECT_GT(Dist(M::GEDDON_SETTLED, M::GATHER_SHAZZRAH.x, M::GATHER_SHAZZRAH.y, M::GATHER_SHAZZRAH.z), 40.0f);
}

TEST(DcMoltenCoreTest, TheFinaleCompletesOnBossStateSlots)
{
    auto const out = BossRosterRegistry::Apply(M::MAP_ID, DcDiffKey::Raid(0), Statics());
    ASSERT_EQ(out.size(), 12u);
    // Majordomo is never killed: his slot, never his body.
    EXPECT_EQ(out[9].doneBossStateIndex, 8);
    EXPECT_EQ(out[11].doneBossStateIndex, 9);
    // Parked out of the kill mask's range, so no spawned boss's bit reads as theirs.
    EXPECT_GE(out[9].encounterIndex, 32u);
    EXPECT_GE(out[11].encounterIndex, 32u);

    EXPECT_EQ(out[8].kind, DungeonAnchorKind::Objective);
    EXPECT_EQ(out[8].eventId, M::EVENT_MAJORDOMO_MUSTER);
    EXPECT_EQ(out[10].kind, DungeonAnchorKind::Objective);
    EXPECT_EQ(out[10].eventId, M::EVENT_SUMMON_RAGNAROS);
    EXPECT_EQ(out[10].gateEntry, M::NPC_RAGNAROS);   // a Ragnaros already up satisfies it
    // Ragnaros stands in lava: his anchor is the pool's edge, inside the 23 yd he is reached from.
    EXPECT_FLOAT_EQ(out[11].x, M::MAJORDOMO_POOL.x);
    EXPECT_FLOAT_EQ(out[11].y, M::MAJORDOMO_POOL.y);
    EXPECT_LT(Dist(M::MAJORDOMO_POOL, 838.308f, -831.467f, -232.185f), 23.0f);
}

// ---- The events ----------------------------------------------------------------------------------------------------
TEST(DcMoltenCoreTest, SummonRagnarosRestsThenTalksThenWaits)
{
    DungeonEvent const* ev = DungeonEventRegistry::Find(M::MAP_ID, M::EVENT_SUMMON_RAGNAROS);
    ASSERT_NE(ev, nullptr);
    EXPECT_EQ(ev->activation, EventActivation::Anchored);
    EXPECT_TRUE(ev->required);
    // Not persistent: a persistent event counts as arrived from anywhere once it has started.
    EXPECT_FALSE(ev->persistent);

    ASSERT_EQ(ev->steps.size(), 3u);
    EXPECT_EQ(ev->steps[0].kind, EventStepKind::Custom);
    EXPECT_EQ(ev->steps[0].hookId, DC_HOOK_RAID_MUSTER);

    EXPECT_EQ(ev->steps[1].kind, EventStepKind::Gossip);
    EXPECT_EQ(ev->steps[1].creatureEntry, M::NPC_MAJORDOMO);
    EXPECT_EQ(ev->steps[1].gossipOption, 0);
    EXPECT_TRUE(ev->steps[1].skipIfMissing);   // Ragnaros already up: nobody to talk to

    EXPECT_EQ(ev->steps[2].kind, EventStepKind::WaitForSpawn);
    EXPECT_EQ(ev->steps[2].creatureEntry, M::NPC_RAGNAROS);
    EXPECT_TRUE(ev->steps[2].wantAlive);
    EXPECT_GE(ev->steps[2].timeoutMs, 60000u);
}

TEST(DcMoltenCoreTest, TheRaidHoldsUntilGeddonHasSettled)
{
    EXPECT_TRUE(M::GeddonWalkHolds(true, true, 0));
    EXPECT_FALSE(M::GeddonWalkHolds(false, true, 0));   // Shazzrah lives: he has not left the shelf
    EXPECT_FALSE(M::GeddonWalkHolds(true, false, 0));   // his fight runs or is won
    EXPECT_FALSE(M::GeddonWalkHolds(true, true, 1));    // settled

    DungeonEvent const* ev = DungeonEventRegistry::Find(M::MAP_ID, M::EVENT_GEDDON_WALK);
    ASSERT_NE(ev, nullptr);
    EXPECT_EQ(ev->activation, EventActivation::Conditional);
    EXPECT_TRUE(ev->repeatable);
    ASSERT_EQ(ev->steps.size(), 1u);
    EXPECT_EQ(ev->steps[0].kind, EventStepKind::MoveTo);
    EXPECT_FLOAT_EQ(ev->steps[0].x, M::GATHER_SHAZZRAH.x);
    EXPECT_FLOAT_EQ(ev->steps[0].y, M::GATHER_SHAZZRAH.y);
    EXPECT_GT(ev->steps[0].timeoutMs, 2 * M::GEDDON_WALK_MAX_MS);
}

TEST(DcMoltenCoreTest, MajordomoIsPulledThroughAGuard)
{
    DungeonEvent const* muster = DungeonEventRegistry::Find(M::MAP_ID, M::EVENT_MAJORDOMO_MUSTER);
    ASSERT_NE(muster, nullptr);
    EXPECT_EQ(muster->activation, EventActivation::Anchored);
    ASSERT_EQ(muster->steps.size(), 1u);
    EXPECT_EQ(muster->steps[0].hookId, DC_HOOK_RAID_MUSTER);

    DungeonEvent const* pull = DungeonEventRegistry::Find(M::MAP_ID, M::EVENT_MAJORDOMO_PULL);
    ASSERT_NE(pull, nullptr);
    EXPECT_EQ(pull->activation, EventActivation::Conditional);
    EXPECT_TRUE(pull->repeatable);   // a wipe stands the guards up again
    ASSERT_EQ(pull->steps.size(), 1u);
    EXPECT_EQ(pull->steps[0].kind, EventStepKind::KillCreature);
    EXPECT_TRUE(pull->steps[0].engage);
    EXPECT_EQ(pull->steps[0].creatureEntry, M::NPC_FLAMEWAKER_ELITE);
    EXPECT_NE(pull->steps[0].creatureEntry, M::NPC_MAJORDOMO);   // he cannot be attacked

    // The muster happens outside the pull's reach, or the pull would cut it short.
    EXPECT_GT(Dist(M::MAJORDOMO, M::GATHER_MAJORDOMO.x, M::GATHER_MAJORDOMO.y, M::GATHER_MAJORDOMO.z),
              M::MAJORDOMO_PULL_ACTIVATE);
}

TEST(DcMoltenCoreTest, TheWaitForGeddonComesBeforeTheRoomClear)
{
    // The first due conditional event drives: a clear registered first would chase packs while he walks past.
    std::size_t walk = 0;
    std::size_t room = 0;
    std::size_t n = 0;
    for (DungeonEvent const& ev : DungeonEventRegistry::AllEvents())
    {
        ++n;
        if (ev.mapId != M::MAP_ID)
            continue;
        if (ev.id == M::EVENT_GEDDON_WALK)
            walk = n;
        if (ev.id == M::EVENT_ROOM_AGGRO)
            room = n;
    }
    ASSERT_NE(walk, 0u);
    ASSERT_NE(room, 0u);
    EXPECT_LT(walk, room);
    EXPECT_TRUE(DungeonEventRegistry::HasRoomAggroEvent(M::MAP_ID));
}

// ---- The room pre-clears (the build's spawns, 2026-12-23) -----------------------------------------------------------
TEST(DcMoltenCoreTest, RoomsTakeTrashAndNeverABossesOwnAdds)
{
    for (uint32 const boss : kEight)
    {
        RoomAggroBoss const* r = RoomAggroRegistry::Find(M::MAP_ID, boss);
        ASSERT_NE(r, nullptr) << boss;
        for (uint32 const own : { 12119u, 11661u, 12099u, 11662u, 11672u })
            EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(*r, own, 40.0f, 20.0f)) << boss << " " << own;
        for (uint32 const trash : M::TRASH)
            EXPECT_TRUE(RoomAggroRegistry::IsRoomTrash(*r, trash, 40.0f, 20.0f)) << boss << " " << trash;
    }
    // Nothing to clear at the finale: a room row there would chase the ring's patrol out of the muster.
    EXPECT_EQ(RoomAggroRegistry::Find(M::MAP_ID, M::NPC_MAJORDOMO), nullptr);
    EXPECT_EQ(RoomAggroRegistry::Find(M::MAP_ID, M::NPC_RAGNAROS), nullptr);
}

TEST(DcMoltenCoreTest, RoomsAPatrolReachesAreClearedTo110Yards)
{
    for (uint32 const boss : { M::NPC_GEHENNAS, M::NPC_GARR, M::NPC_SHAZZRAH, M::NPC_GEDDON, M::NPC_SULFURON,
                               M::NPC_GOLEMAGG })
    {
        RoomAggroBoss const* r = RoomAggroRegistry::Find(M::MAP_ID, boss);
        ASSERT_NE(r, nullptr) << boss;
        EXPECT_FLOAT_EQ(r->radius, 110.0f) << boss;
        EXPECT_GT(r->pullOutRadius, 0.0f) << boss;
    }
}

TEST(DcMoltenCoreTest, LucifronAndMagmadarRooms)
{
    // Lucifron's is round the way into his pocket; the bots' gather spot is outside what he pulls.
    RoomAggroBoss const* luc = RoomAggroRegistry::Find(M::MAP_ID, M::NPC_LUCIFRON);
    ASSERT_NE(luc, nullptr);
    ASSERT_TRUE(luc->hasRoomCenter);
    auto const inLucifronsRoom = [luc](uint32 entry, float x, float y, float z)
    {
        float const room = RoomAggroRegistry::RoomDistance(*luc, M::LUCIFRON.x, M::LUCIFRON.y, M::LUCIFRON.z, x, y, z);
        return RoomAggroRegistry::IsRoomTrashAt(*luc, entry, room, Dist(M::LUCIFRON, x, y, z), 28.0f);
    };
    EXPECT_TRUE(inLucifronsRoom(11668, 966.6f, -893.9f, -173.8f));      // pull 8
    EXPECT_TRUE(inLucifronsRoom(11669, 958.7f, -894.3f, -175.3f));      // its imp nearest to him
    EXPECT_TRUE(inLucifronsRoom(11669, 954.2f, -878.5f, -173.9f));      // its imp farthest from the center
    EXPECT_TRUE(inLucifronsRoom(12101, 1028.5f, -908.0f, -161.4f));     // patrol 9
    EXPECT_TRUE(inLucifronsRoom(12101, 966.8f, -899.8f, -175.7f));      // where it comes nearest to him
    EXPECT_FALSE(inLucifronsRoom(11669, 1043.4f, -864.5f, -158.8f));    // pull 7
    EXPECT_FALSE(inLucifronsRoom(12101, 913.8f, -875.5f, -214.2f));     // pull 33's patrol, a level below
    EXPECT_FALSE(inLucifronsRoom(12076, 891.3f, -988.8f, -197.3f));     // Golemagg's side of the rock
    EXPECT_GT(Dist(M::LUCIFRON, M::GATHER_LUCIFRON.x, M::GATHER_LUCIFRON.y, M::GATHER_LUCIFRON.z), 60.0f);
    ExpectInRoom(M::NPC_MAGMADAR, M::MAGMADAR,
                 { { 11, 11671, 1074.4f, -1017.5f, -185.8f },
                   { 11, 11671, 1098.8f, -1017.3f, -187.0f },
                   { 12, 11671, 1108.3f, -982.7f, -184.9f },
                   { 12, 11671, 1126.8f, -999.5f, -186.1f } },
                 {});
}

TEST(DcMoltenCoreTest, GehennasRoomTakesItsPatrolAndLeavesPull13)
{
    ExpectInRoom(M::NPC_GEHENNAS, M::GEHENNAS,
                 { { 14, 11673, 891.6f, -563.2f, -204.2f },   // the patrol's nearest point
                   { 15, 11668, 896.7f, -631.0f, -199.6f },
                   { 16, 11659, 876.5f, -545.8f, -203.1f },
                   { 16, 11668, 875.0f, -550.3f, -203.1f },
                   { 17, 11659, 858.0f, -573.7f, -204.0f },
                   { 17, 11658, 862.1f, -589.3f, -203.5f } },
                 { { 13, 11659, 961.9f, -646.3f, -199.6f }, { 14, 11673, 811.9f, -635.0f, -202.7f } });
}

TEST(DcMoltenCoreTest, GarrRoomHoldsWhileHeWanders)
{
    std::vector<Trash> const pull19{ { 19, 11673, 708.8f, -494.5f, -213.9f }, { 19, 11665, 709.5f, -486.5f, -212.8f } };
    std::vector<Trash> all = pull19;
    all.push_back({ 18, 11659, 760.4f, -499.9f, -212.7f });
    all.push_back({ 18, 11659, 768.7f, -512.4f, -212.4f });
    ExpectInRoom(M::NPC_GARR, M::GARR, all, {});
    // Pull 19 patrols his room while he wanders 10 yd: standing next to him it is still trash, not a cleared room.
    M::Spot near = M::GARR;
    near.x += 9.7f;
    near.y += 2.1f;
    ExpectInRoom(M::NPC_GARR, near, pull19, {});
}

TEST(DcMoltenCoreTest, ShazzrahAndGeddonShareARoom)
{
    std::vector<Trash> const in{ { 21, 11666, 679.9f, -801.3f, -209.0f }, { 22, 12076, 660.8f, -750.9f, -208.9f },
                                 { 22, 11666, 646.2f, -753.2f, -208.8f }, { 23, 11667, 598.6f, -775.9f, -207.3f },
                                 { 23, 11666, 607.9f, -765.3f, -208.1f }, { 24, 11666, 661.1f, -863.0f, -207.9f },
                                 { 24, 11667, 644.1f, -855.8f, -208.4f }, { 25, 12101, 679.2f, -847.4f, -208.2f },
                                 { 25, 12101, 665.0f, -813.2f, -208.8f } };
    ExpectInRoom(M::NPC_SHAZZRAH, M::SHAZZRAH, in, {});
    ExpectInRoom(M::NPC_GEDDON, M::GEDDON_SETTLED, in, {});
    // Measured round the settled spot whatever he does meanwhile: he is still on the shelf when he becomes next.
    RoomAggroBoss const* r = RoomAggroRegistry::Find(M::MAP_ID, M::NPC_GEDDON);
    ASSERT_NE(r, nullptr);
    EXPECT_TRUE(r->hasRoomCenter);
    EXPECT_FLOAT_EQ(RoomAggroRegistry::RoomDistance(*r, M::GEDDON_SHELF.x, M::GEDDON_SHELF.y, M::GEDDON_SHELF.z,
                                                    M::GEDDON_SETTLED.x, M::GEDDON_SETTLED.y, M::GEDDON_SETTLED.z),
                    0.0f);
}

TEST(DcMoltenCoreTest, SulfuronAndGolemaggRoomsTakeTheirPatrols)
{
    ExpectInRoom(M::NPC_SULFURON, M::SULFURON,
                 { { 28, 11673, 610.0f, -1155.7f, -198.8f },   // the patrol's nearest point
                   { 28, 11673, 619.3f, -1131.2f, -201.6f },
                   { 28, 11668, 640.0f, -1131.1f, -199.0f },
                   { 29, 11666, 591.3f, -1117.5f, -201.0f },
                   { 29, 12076, 601.5f, -1097.2f, -199.9f } },
                 {});
    ExpectInRoom(M::NPC_GOLEMAGG, M::GOLEMAGG,
                 { { 30, 11673, 811.1f, -995.5f, -207.8f },    // the patrol's nearest point
                   { 30, 11673, 868.7f, -1030.4f, -192.4f },
                   { 31, 11665, 836.9f, -1024.2f, -199.9f },
                   { 31, 11668, 855.9f, -1030.1f, -193.7f },
                   { 32, 11667, 841.2f, -983.2f, -205.1f },
                   { 32, 12076, 891.3f, -988.8f, -197.3f },
                   { 27, 11666, 734.6f, -1037.4f, -175.6f } },
                 {});
}

// ---- The raid test profile -----------------------------------------------------------------------------------------
TEST(DcMoltenCoreTest, ProfileMatchesTheHandoff)
{
    P::Profile const& p = Mc();
    EXPECT_EQ(p.defaultSize, 20u);
    EXPECT_EQ(p.gearIlvlNormal, 66u);
    EXPECT_EQ(p.gearIlvlHeroic, 76u);
    EXPECT_EQ(p.gearQuality, 4u);
    EXPECT_EQ(p.resetHourUtc, 4u);
    EXPECT_TRUE(p.deferOnWipe);
    EXPECT_EQ(p.attemptsPerBoss, 2u);
    EXPECT_EQ(p.wipeCap, 0u);
    EXPECT_EQ(p.finalBossEntry, M::NPC_RAGNAROS);
    EXPECT_EQ(p.summonDataId, 0u);
    EXPECT_TRUE(p.regroupAtDrop);
    EXPECT_STREQ(p.healthConfKey, "DungeonClear.TestRun.MoltenCore.TestHealth");
    ASSERT_EQ(p.encounterCount, 10u);
    for (std::uint32_t i = 0; i < 10; ++i)
    {
        EXPECT_EQ(p.encounters[i].slot, i) << p.encounters[i].key;   // the kill order
        EXPECT_EQ(p.encounters[i].summon, 0u) << p.encounters[i].key;
        EXPECT_EQ(P::EncounterOf(p, p.encounters[i].entry), &p.encounters[i]) << p.encounters[i].key;
    }
    EXPECT_EQ(P::ValidKeys(p), "lucifron magmadar gehennas garr shazzrah geddon sulfuron golemagg majordomo ragnaros");
    std::string bad;
    auto const table = P::ParseHealthTable(p, "lucifron=40 ragnaros=55 hakkar=10", &bad);
    EXPECT_EQ(table.size(), 2u);
    EXPECT_EQ(bad, "hakkar=10");
}

TEST(DcMoltenCoreTest, LeadObjectivesBelongToTheirBoss)
{
    // The knob is armed on the walk to the summon, and a held boss's objective is skipped with him.
    P::Profile const& p = Mc();
    P::Encounter const* majordomo = P::EncounterByKey(p, "majordomo");
    P::Encounter const* ragnaros = P::EncounterByKey(p, "ragnaros");
    ASSERT_NE(majordomo, nullptr);
    ASSERT_NE(ragnaros, nullptr);
    EXPECT_EQ(majordomo->lead, BossRosterRegistry::ObjectiveEntry(M::OBJ_MAJORDOMO_MUSTER));
    EXPECT_EQ(ragnaros->lead, BossRosterRegistry::ObjectiveEntry(M::OBJ_SUMMON_RAGNAROS));
    EXPECT_EQ(P::EncounterOf(p, majordomo->lead), majordomo);
    EXPECT_EQ(P::EncounterOf(p, ragnaros->lead), ragnaros);
    EXPECT_EQ(P::EncounterOf(p, 0), nullptr);
}

TEST(DcMoltenCoreTest, BossesThatDoNotExistYetAreHeld)
{
    RaidRun r;
    for (char const* k : { "lucifron", "magmadar", "gehennas", "garr", "shazzrah", "sulfuron", "golemagg" })
        EXPECT_EQ(r.Of(k), D::Open) << k;
    EXPECT_EQ(r.Of("geddon"), D::Held);
    EXPECT_EQ(r.Of("majordomo"), D::Held);
    EXPECT_EQ(r.Of("ragnaros"), D::Held);
    r.KillFirst(5);
    EXPECT_EQ(r.Of("geddon"), D::Open);        // Shazzrah is dead
    EXPECT_EQ(r.Of("majordomo"), D::Held);
    r.KillFirst(8);
    EXPECT_EQ(r.Of("majordomo"), D::Open);
    EXPECT_EQ(r.Of("ragnaros"), D::Held);
    r.Kill("majordomo");
    EXPECT_EQ(r.Of("ragnaros"), D::Open);
    r.Kill("ragnaros");
    EXPECT_TRUE(P::DeferRunOver(r.p, r.prog));
    EXPECT_TRUE(P::AllKilled(r.prog));
    EXPECT_FALSE(P::DeferEndNow(r.p, r.prog));
}

TEST(DcMoltenCoreTest, ARetryNeverWaitsForABossThatNeedsIt)
{
    // Counting Majordomo as "not tried yet" would lock both: Lucifron waits for his turn, he for Lucifron's death.
    RaidRun r;
    r.KillFirst(8);
    r.prog[r.Idx("lucifron")] = { false, 1, false };
    EXPECT_EQ(r.Of("lucifron"), D::Open);
    EXPECT_EQ(r.Of("majordomo"), D::Held);
    // An untried boss that can start still goes first.
    r.prog[r.Idx("golemagg")] = { false, 0, false };
    EXPECT_EQ(r.Of("lucifron"), D::Deferred);
    EXPECT_EQ(r.Of("golemagg"), D::Open);

    // Geddon is not waited for either while Shazzrah holds him back.
    RaidRun s;
    s.KillFirst(4);
    s.Kill("sulfuron");
    s.Kill("golemagg");
    s.Wipe("shazzrah");
    EXPECT_EQ(s.Of("shazzrah"), D::Open);
    EXPECT_EQ(s.Of("geddon"), D::Held);
}

TEST(DcMoltenCoreTest, EveryStateOfTheRunHasATargetOrIsOver)
{
    // No deadlock: over every mix of untried, wiped once, given up and killed, the run ends or offers a boss. The
    // four bosses nothing singles out stand for one another, so one of them (Golemagg) is enough.
    RaidRun r;
    r.KillFirst(8);
    std::size_t const mixed[] = { r.Idx("lucifron"), r.Idx("shazzrah"), r.Idx("geddon"),
                                  r.Idx("golemagg"), r.Idx("majordomo"), r.Idx("ragnaros") };
    std::uint32_t stuck = 0;
    for (std::uint32_t c = 0; c < 4096; ++c)
    {
        std::uint32_t v = c;
        for (std::size_t const i : mixed)
        {
            r.prog[i] = { v % 4 == 3, v % 4 == 3 ? 0u : v % 4, false };
            v /= 4;
        }
        if (P::DeferRunOver(r.p, r.prog))
            continue;
        bool open = false;
        for (std::size_t i = 0; i < r.prog.size(); ++i)
            open = open || P::DispositionOf(r.p, r.prog, i) == D::Open;
        stuck += open ? 0 : 1;
    }
    EXPECT_EQ(stuck, 0u);
}

TEST(DcMoltenCoreTest, AGivenUpBossBlocksWhatNeedsIt)
{
    RaidRun r;
    r.Wipe("garr");
    r.Wipe("garr");
    EXPECT_EQ(r.Of("garr"), D::GivenUp);
    EXPECT_EQ(r.Of("majordomo"), D::Blocked);
    EXPECT_EQ(r.Of("ragnaros"), D::Blocked);
    EXPECT_TRUE(P::SkipNow(D::Blocked));
    EXPECT_FALSE(P::MovesRaidAway(D::Held, D::Blocked));   // nobody stands there
    EXPECT_FALSE(P::DeferRunOver(r.p, r.prog));             // the others are still fought
    for (char const* k : { "lucifron", "magmadar", "gehennas", "shazzrah", "geddon", "sulfuron", "golemagg" })
        r.Kill(k);
    EXPECT_TRUE(P::DeferRunOver(r.p, r.prog));
    EXPECT_TRUE(P::DeferEndNow(r.p, r.prog));
    EXPECT_EQ(P::NotKilledReason(r.p, r.prog),
              "not killed: garr (2 wipes), majordomo (not tried), ragnaros (not tried)");
    EXPECT_EQ(P::DispositionName(D::Blocked), std::string("blocked"));
}

TEST(DcMoltenCoreTest, SkippingABossSkipsWhatNeedsIt)
{
    RaidRun r;
    std::vector<std::size_t> idx;
    std::string err;
    std::string added;
    ASSERT_TRUE(P::ParseSkipList(r.p, "shazzrah", &idx, &err, &added)) << err;
    std::vector<std::size_t> const want{ r.Idx("shazzrah"), r.Idx("geddon"), r.Idx("majordomo"), r.Idx("ragnaros") };
    EXPECT_EQ(idx, want);
    EXPECT_EQ(added, "geddon,majordomo,ragnaros");

    added.clear();
    ASSERT_TRUE(P::ParseSkipList(r.p, "ragnaros", &idx, &err, &added)) << err;
    EXPECT_EQ(idx, std::vector<std::size_t>{ r.Idx("ragnaros") });
    EXPECT_EQ(added, "");

    // The first runs, one boss at a time: only he is left.
    ASSERT_TRUE(P::ParseSkipList(r.p, "magmadar,gehennas,garr,shazzrah,sulfuron,golemagg", &idx, &err)) << err;
    EXPECT_EQ(idx.size(), 9u);
    for (std::size_t const i : idx)
        r.prog[i].skipped = true;
    EXPECT_EQ(r.Of("lucifron"), D::Open);
    r.Kill("lucifron");
    EXPECT_TRUE(P::AllKilled(r.prog));
    EXPECT_FALSE(P::DeferEndNow(r.p, r.prog));

    // Everything left needs something skipped: nothing to fight.
    EXPECT_FALSE(P::ParseSkipList(r.p, "lucifron,magmadar,gehennas,garr,shazzrah,sulfuron,golemagg", &idx, &err));
}

TEST(DcMoltenCoreTest, FinaleScenariosWriteTheSlotsBeforeThem)
{
    P::Profile const& p = Mc();
    std::uint32_t const obj = 0x4F000000u;
    auto write = [](std::uint32_t slot) { return (slot << 8) | P::STATE_DONE; };

    std::vector<std::uint32_t> eight;
    for (std::uint32_t s = 8; s-- > 0;)
        eight.push_back(write(s));
    EXPECT_EQ(P::ScenarioSlotWrites(p, { obj | M::OBJ_MAJORDOMO_MUSTER, M::NPC_MAJORDOMO }), eight);
    // Slot 8 before the eight that summon him: he then appears by the pool, with his gossip.
    std::vector<std::uint32_t> nine{ write(8) };
    nine.insert(nine.end(), eight.begin(), eight.end());
    EXPECT_EQ(P::ScenarioSlotWrites(p, { obj | M::OBJ_SUMMON_RAGNAROS, M::NPC_RAGNAROS }), nine);
    // mc-geddon fights Shazzrah itself; a boss without needs writes nothing.
    EXPECT_TRUE(P::ScenarioSlotWrites(p, { M::NPC_SHAZZRAH, M::NPC_GEDDON }).empty());
    EXPECT_TRUE(P::ScenarioSlotWrites(p, { M::NPC_GOLEMAGG }).empty());

    // With the rest out of the run, the focus is open from the start.
    RaidRun r;
    for (std::size_t i = 0; i < p.encounterCount; ++i)
        r.prog[i].skipped = !P::InFocus(p.encounters[i], { obj | M::OBJ_SUMMON_RAGNAROS, M::NPC_RAGNAROS });
    EXPECT_EQ(r.Of("ragnaros"), D::Open);
    EXPECT_EQ(r.Of("majordomo"), D::Skipped);
}

// ---- The runes -----------------------------------------------------------------------------------------------------
TEST(DcMoltenCoreTest, BrandsOptionPicksTheRunesToDouse)
{
    P::Runes const& r = Mc().runes;
    EXPECT_EQ(r.heldDataId, M::DATA_HELD_BRANDS);
    EXPECT_EQ(r.douseDataId, M::DATA_DOUSE_RUNE);
    EXPECT_EQ(r.verdictDataId, M::DATA_LAST_DOUSE);
    EXPECT_EQ(r.count, 7u);
    // Bit 0 is Magmadar's rune, bit 6 Golemagg's. Lucifron, Majordomo and Ragnaros have none.
    EXPECT_EQ(r.firstSlot + M::BRAND_KRESS, M::SLOT_MAGMADAR);
    EXPECT_EQ(r.firstSlot + M::BRAND_THERI, M::SLOT_GOLEMAGG);

    for (std::uint32_t held = 0; held <= M::BRAND_MASK_ALL; ++held)
    {
        EXPECT_EQ(P::RunesToDouse(r, P::Brands::Douse, held), held);
        EXPECT_EQ(P::RunesToDouse(r, P::Brands::All, held), 0u);
        // keep: only Mohn and Blaz go, so what stays is never all seven.
        std::uint32_t const doused = P::RunesToDouse(r, P::Brands::Keep, held);
        EXPECT_EQ(doused, held & ((1u << M::BRAND_MOHN) | (1u << M::BRAND_BLAZ)));
        EXPECT_NE(held & ~doused, M::BRAND_MASK_ALL);
    }
    EXPECT_EQ(P::RunesToDouse(r, P::Brands::Douse, 0xFF80u), 0u);   // bits that are no rune
    EXPECT_EQ(P::RunesToDouse(P::Runes{}, P::Brands::Douse, 0x7F), 0u);   // a map without runes
}

TEST(DcMoltenCoreTest, BrandsOptionParses)
{
    P::Brands b = P::Brands::Douse;
    EXPECT_TRUE(P::ParseBrands("keep", &b));
    EXPECT_EQ(b, P::Brands::Keep);
    EXPECT_TRUE(P::ParseBrands("ALL", &b));
    EXPECT_EQ(b, P::Brands::All);
    EXPECT_TRUE(P::ParseBrands("douse", &b));
    EXPECT_EQ(b, P::Brands::Douse);
    EXPECT_FALSE(P::ParseBrands("", &b));
    EXPECT_FALSE(P::ParseBrands("none", &b));
    EXPECT_EQ(b, P::Brands::Douse);   // untouched by a word it does not know
}
