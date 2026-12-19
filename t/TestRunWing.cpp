/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "gtest/gtest.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Ai/Dungeon/DungeonClear/Data/DcNavPenaltyRegistry.h"
#include "Ai/Dungeon/DungeonClear/Data/DungeonWingRegistry.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DireMaulData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonEventTables.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonRosterBuilders.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/MaraudonData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/RazorfenKraulData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/SunkenTempleData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/WailingCavernsData.h"
#include "Ai/Dungeon/DungeonClear/Overrides/BossRosterRegistry.h"
#include "Ai/Dungeon/DungeonClear/Util/DcBossOrdering.h"
#include "Ai/Dungeon/DungeonClear/Util/DcRunWing.h"
#include "TestRun/DcTestDungeonRegistry.h"

// The run wing (Blackrock Spire LBRS / UBRS, Blackrock Depths' and Scarlet
// Monastery's four Finder sections): the wing layout data, the resolver's order and latch rules, the
// fallback at the shared portal, the wing filter and the terminal-boss rule. All
// pure — no world, no bots.

namespace
{
    constexpr uint32 BRS = 229;

    DungeonBossInfo Boss(uint32 entry, uint32 bit, float x, float y, float z, uint32 mapId = BRS)
    {
        DungeonBossInfo b;
        b.entry = entry;
        b.encounterIndex = bit;
        b.name = std::to_string(entry);
        b.mapId = mapId;
        b.x = x;
        b.y = y;
        b.z = z;
        return b;
    }

    // What BossSpawnIndex yields for 229: the eleven encounters with a static
    // spawn (Urok, Gizrul and Solakar are summoned), in DBC order.
    std::vector<DungeonBossInfo> BrsRoster()
    {
        return {
            Boss(9196,  0,  -22.8f, -300.7f,  31.8f),   // Omokk
            Boss(9236,  1, -121.2f, -482.2f,  24.7f),   // Vosh'gajin
            Boss(9237,  2,  -17.0f, -459.1f, -18.6f),   // Voone
            Boss(10596, 3, -135.5f, -565.8f,  10.2f),   // Smolderweb
            Boss(9736,  5, -190.5f, -475.6f,  87.4f),   // Zigris
            Boss(10220, 7, -193.9f, -338.1f,  64.5f),   // Halycon
            Boss(9568,  8,  -22.6f, -486.2f,  90.8f),   // Wyrmthalak
            Boss(9816,  9,  144.4f, -258.0f,  96.4f),   // Emberseer
            Boss(10429, 11, 159.3f, -443.6f, 122.1f),   // Rend
            Boss(10430, 12, 124.2f, -563.8f, 107.4f),   // The Beast
            Boss(10363, 13,  36.5f, -286.0f, 111.0f),   // Drakkisath
        };
    }

    DungeonWingLayout const& Brs()
    {
        DungeonWingLayout const* layout = DungeonWingRegistry::Get(BRS);
        EXPECT_NE(layout, nullptr);
        return *layout;
    }
}

// ---- layout data -------------------------------------------------------------

TEST(DcRunWingTest, BlackrockSpireIsAnExplicitTwoWingLayout)
{
    DungeonWingLayout const& layout = Brs();
    EXPECT_TRUE(layout.isolated);
    EXPECT_EQ(layout.select, WingSelect::Explicit);
    EXPECT_EQ(layout.defaultWing, "lbrs");
    ASSERT_EQ(layout.wings.size(), 2u);

    DungeonWing const* lbrs = DungeonWingRegistry::FindWing(layout, "lbrs");
    DungeonWing const* ubrs = DungeonWingRegistry::FindWing(layout, "ubrs");
    ASSERT_NE(lbrs, nullptr);
    ASSERT_NE(ubrs, nullptr);
    EXPECT_EQ(lbrs->lfgDungeonId, 32u);
    EXPECT_EQ(ubrs->lfgDungeonId, 44u);
    EXPECT_EQ(lbrs->terminalBossEntry, 9568u);    // Overlord Wyrmthalak
    EXPECT_EQ(ubrs->terminalBossEntry, 10363u);   // General Drakkisath
    EXPECT_EQ(lbrs->bossEntries.size(), 9u);      // incl. Urok, Gizrul
    EXPECT_EQ(ubrs->bossEntries.size(), 9u);      // incl. Solakar, + the door, hall, altar and stadium objectives

    // The DBC bits split cleanly: 0-8 LBRS, 9-13 UBRS.
    EXPECT_EQ(lbrs->encounterMask & ubrs->encounterMask, 0u);
    EXPECT_EQ(lbrs->encounterMask | ubrs->encounterMask, 0x3FFFu);
    EXPECT_TRUE(lbrs->encounterMask & (1u << 8));
    EXPECT_TRUE(ubrs->encounterMask & (1u << 9));
}

TEST(DcRunWingTest, EveryWingEntryIsInExactlyOneWing)
{
    DungeonWingLayout const& layout = Brs();
    for (DungeonWing const& wing : layout.wings)
        for (uint32 entry : wing.bossEntries)
        {
            DungeonWing const* owner = DungeonWingRegistry::WingOf(BRS, entry);
            ASSERT_NE(owner, nullptr) << entry;
            EXPECT_EQ(owner->token, wing.token) << entry;
        }
}

TEST(DcRunWingTest, FindWingMatchesTokenOrNameIgnoringCase)
{
    DungeonWingLayout const& layout = Brs();
    ASSERT_NE(DungeonWingRegistry::FindWing(layout, "UBRS"), nullptr);
    EXPECT_EQ(DungeonWingRegistry::FindWing(layout, "UBRS")->token, "ubrs");
    ASSERT_NE(DungeonWingRegistry::FindWing(layout, "blackrock spire (lower)"), nullptr);
    EXPECT_EQ(DungeonWingRegistry::FindWing(layout, "blackrock spire (lower)")->token, "lbrs");
    EXPECT_EQ(DungeonWingRegistry::FindWing(layout, "brs"), nullptr);
    EXPECT_EQ(DungeonWingRegistry::FindWing(layout, ""), nullptr);
}

TEST(DcRunWingTest, LfgDungeonPicksTheWing)
{
    ASSERT_NE(DungeonWingRegistry::WingForLfgDungeon(BRS, 32), nullptr);
    EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(BRS, 32)->token, "lbrs");
    ASSERT_NE(DungeonWingRegistry::WingForLfgDungeon(BRS, 44), nullptr);
    EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(BRS, 44)->token, "ubrs");
    EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(BRS, 0), nullptr);
    EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(BRS, 99), nullptr);
    EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(36, 32), nullptr);   // not a split map
}

TEST(DcRunWingTest, DireMaulStaysProximity)
{
    // Scarlet Monastery left Proximity with the rework's Finder sections (an
    // Explicit layout like Blackrock Depths: see the Scarlet Monastery block).
    DungeonWingLayout const* layout = DungeonWingRegistry::Get(429);
    ASSERT_NE(layout, nullptr);
    EXPECT_TRUE(layout->isolated);
    EXPECT_EQ(layout->select, WingSelect::Proximity);
}

TEST(DcRunWingTest, MaraudonLfgWingsAndWholeDungeonDefault)
{
    // The dungeon finder queues Maraudon's three sections separately (normal 26,
    // 272, 273; heroic 338-340); a Pristine Waters group lands in the inner waters,
    // so its run must start at Rotgrip rather than walk back out to Noxxion (bit 0).
    namespace M = DcMaraudon;
    DungeonWingLayout const* layout = DungeonWingRegistry::Get(M::MAP_ID);
    ASSERT_NE(layout, nullptr);
    EXPECT_TRUE(layout->isolated);
    EXPECT_EQ(layout->select, WingSelect::Explicit);
    ASSERT_EQ(layout->wings.size(), 4u);

    struct Want
    {
        char const* token;
        uint32 lfg;
        uint32 lfgHeroic;
        uint32 terminal;
        uint32 mask;
    };
    Want const sections[] = {
        { "mara-orange", M::LFG_ORANGE, M::LFG_ORANGE_HEROIC, M::NPC_RAZORLASH, 0x03u },
        { "mara-purple", M::LFG_PURPLE, M::LFG_PURPLE_HEROIC, M::NPC_CELEBRAS, 0x0Cu },
        { "mara-pw", M::LFG_PRISTINE, M::LFG_PRISTINE_HEROIC, M::NPC_THERADRAS, 0xF0u },
    };
    for (Want const& w : sections)
    {
        DungeonWing const* wing = DungeonWingRegistry::FindWing(*layout, w.token);
        ASSERT_NE(wing, nullptr) << w.token;
        EXPECT_EQ(wing->lfgDungeonId, w.lfg) << w.token;
        EXPECT_EQ(wing->lfgHeroicDungeonId, w.lfgHeroic) << w.token;
        EXPECT_EQ(wing->terminalBossEntry, w.terminal) << w.token;
        EXPECT_EQ(wing->encounterMask, w.mask) << w.token;
        ASSERT_NE(DungeonWingRegistry::WingForLfgDungeon(M::MAP_ID, w.lfg), nullptr) << w.token;
        EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(M::MAP_ID, w.lfg)->token, w.token);
        ASSERT_NE(DungeonWingRegistry::WingForLfgDungeon(M::MAP_ID, w.lfgHeroic), nullptr) << w.token;
        EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(M::MAP_ID, w.lfgHeroic)->token, w.token);
    }
    // The three section masks split the eight bits with no overlap.
    EXPECT_EQ(M::ENCOUNTER_MASK_ORANGE | M::ENCOUNTER_MASK_PURPLE | M::ENCOUNTER_MASK_PRISTINE, 0xFFu);
    EXPECT_EQ(M::ENCOUNTER_MASK_ORANGE & M::ENCOUNTER_MASK_PURPLE, 0u);
    EXPECT_EQ(M::ENCOUNTER_MASK_PURPLE & M::ENCOUNTER_MASK_PRISTINE, 0u);

    // The roster after the patch (MaraudonEvents), in route order.
    std::vector<DungeonBossInfo> base = {
        Boss(M::NPC_NOXXION, 0, 0, 0, 0, M::MAP_ID),   Boss(M::NPC_RAZORLASH, 1, 0, 0, 0, M::MAP_ID),
        Boss(M::NPC_VYLETONGUE, 2, 0, 0, 0, M::MAP_ID), Boss(M::NPC_CELEBRAS, 3, 0, 0, 0, M::MAP_ID),
        Boss(M::NPC_LANDSLIDE, 4, 0, 0, 0, M::MAP_ID), Boss(M::NPC_GIZLOCK, 5, 0, 0, 0, M::MAP_ID),
        Boss(M::NPC_ROTGRIP, 6, 0, 0, 0, M::MAP_ID),   Boss(M::NPC_THERADRAS, 7, 0, 0, 0, M::MAP_ID),
    };
    std::vector<DungeonBossInfo> const roster =
        BossRosterRegistry::Apply(M::MAP_ID, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);
    ASSERT_EQ(roster.size(), 9u);

    auto entries = [](std::vector<DungeonBossInfo> const& v)
    {
        std::vector<uint32> out;
        for (DungeonBossInfo const& b : v)
            out.push_back(b.entry);
        return out;
    };
    // Pristine: Rotgrip first, then back along the trunk to Landslide, Gizlock and
    // Theradras (s7 #10 A).
    EXPECT_EQ(entries(DcRunWing::FilterToWing(roster, *DungeonWingRegistry::FindWing(*layout, "mara-pw"))),
              (std::vector<uint32>{ M::NPC_ROTGRIP, M::NPC_LANDSLIDE, M::NPC_GIZLOCK, M::NPC_THERADRAS }));
    // Purple: Meshlok rides between Vyletongue and Celebras, who ends it (#11 A).
    EXPECT_EQ(entries(DcRunWing::FilterToWing(roster, *DungeonWingRegistry::FindWing(*layout, "mara-purple"))),
              (std::vector<uint32>{ M::NPC_VYLETONGUE, M::NPC_MESHLOK, M::NPC_CELEBRAS }));
    EXPECT_EQ(entries(DcRunWing::FilterToWing(roster, *DungeonWingRegistry::FindWing(*layout, "mara-orange"))),
              (std::vector<uint32>{ M::NPC_NOXXION, M::NPC_RAZORLASH }));

    // No choice made: the default wing is the whole dungeon, every anchor kept in
    // route order.
    EXPECT_EQ(DcRunWing::ResolveFallback(*layout, nullptr), "maraudon");
    DungeonWing const* whole = DungeonWingRegistry::FindWing(*layout, "maraudon");
    ASSERT_NE(whole, nullptr);
    EXPECT_EQ(whole->terminalBossEntry, 0u);
    EXPECT_EQ(entries(DcRunWing::FilterToWing(roster, *whole)), entries(roster));

    // Status labels still name each boss's section, not the whole-dungeon wing.
    EXPECT_EQ(DungeonWingRegistry::WingOf(M::MAP_ID, M::NPC_ROTGRIP)->token, "mara-pw");
    EXPECT_EQ(DungeonWingRegistry::WingOf(M::MAP_ID, M::NPC_LANDSLIDE)->token, "mara-pw");
    EXPECT_EQ(DungeonWingRegistry::WingOf(M::MAP_ID, M::NPC_NOXXION)->token, "mara-orange");
    EXPECT_EQ(DungeonWingRegistry::WingOf(M::MAP_ID, M::NPC_MESHLOK)->token, "mara-purple");
    EXPECT_EQ(DungeonWingRegistry::WingOf(M::MAP_ID, M::NPC_CELEBRAS)->token, "mara-purple");
}

TEST(DcRunWingTest, SunkenTempleRingMainLevelWingAndWholeDungeonDefault)
{
    // The dungeon finder queues the ring (341, heroic 343) and the main level (28,
    // heroic 342) separately; the wing (Atal'alarion) is optional, in no Finder
    // section, and run by its own token. Bots never jump, so the ring and the
    // main level are separate runs (s7 #7 A).
    namespace S = DcSunkenTemple;
    using DcRoster::OBJ;
    DungeonWingLayout const* layout = DungeonWingRegistry::Get(S::MAP_ID);
    ASSERT_NE(layout, nullptr);
    EXPECT_TRUE(layout->isolated);
    EXPECT_EQ(layout->select, WingSelect::Explicit);
    ASSERT_EQ(layout->wings.size(), 4u);

    struct Want
    {
        char const* token;
        uint32 lfg;
        uint32 lfgHeroic;
        uint32 terminal;
        uint32 mask;
    };
    Want const sections[] = {
        { "sunk-ring", S::LFG_RING, S::LFG_RING_HEROIC, S::NPC_WEAVER, 0x066u },
        { "sunk-main", S::LFG_MAIN, S::LFG_MAIN_HEROIC, S::NPC_SHADE_OF_ERANIKUS, 0x188u },
        { "sunk-wing", 0, 0, S::NPC_ATALALARION, 0x001u },
    };
    for (Want const& w : sections)
    {
        DungeonWing const* wing = DungeonWingRegistry::FindWing(*layout, w.token);
        ASSERT_NE(wing, nullptr) << w.token;
        EXPECT_EQ(wing->lfgDungeonId, w.lfg) << w.token;
        EXPECT_EQ(wing->lfgHeroicDungeonId, w.lfgHeroic) << w.token;
        EXPECT_EQ(wing->terminalBossEntry, w.terminal) << w.token;
        EXPECT_EQ(wing->encounterMask, w.mask) << w.token;
        if (!w.lfg)
            continue;
        ASSERT_NE(DungeonWingRegistry::WingForLfgDungeon(S::MAP_ID, w.lfg), nullptr) << w.token;
        EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(S::MAP_ID, w.lfg)->token, w.token);
        ASSERT_NE(DungeonWingRegistry::WingForLfgDungeon(S::MAP_ID, w.lfgHeroic), nullptr) << w.token;
        EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(S::MAP_ID, w.lfgHeroic)->token, w.token);
    }
    // The three masks split the eight encounter bits (bit 4 has no row) with no overlap.
    EXPECT_EQ(S::ENCOUNTER_MASK_RING | S::ENCOUNTER_MASK_MAIN | S::ENCOUNTER_MASK_WING, 0x1EFu);
    EXPECT_EQ(S::ENCOUNTER_MASK_RING & S::ENCOUNTER_MASK_MAIN, 0u);
    EXPECT_EQ((S::ENCOUNTER_MASK_RING | S::ENCOUNTER_MASK_MAIN) & S::ENCOUNTER_MASK_WING, 0u);

    // The roster after the patch (SunkenTempleEvents), in route order, from the
    // deployed derivation (Jammal'an is a spell credit, the Avatar a summon).
    std::vector<DungeonBossInfo> base = {
        Boss(S::NPC_ATALALARION, 0, 0, 0, 0, S::MAP_ID), Boss(S::NPC_DREAMSCYTHE, 1, 0, 0, 0, S::MAP_ID),
        Boss(S::NPC_WEAVER, 2, 0, 0, 0, S::MAP_ID),      Boss(S::NPC_MORPHAZ, 5, 0, 0, 0, S::MAP_ID),
        Boss(S::NPC_HAZZAS, 6, 0, 0, 0, S::MAP_ID),      Boss(S::NPC_SHADE_OF_ERANIKUS, 8, 0, 0, 0, S::MAP_ID),
    };
    std::vector<DungeonBossInfo> const roster =
        BossRosterRegistry::Apply(S::MAP_ID, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), base);
    ASSERT_EQ(roster.size(), 8u);

    auto entries = [](std::vector<DungeonBossInfo> const& v)
    {
        std::vector<uint32> out;
        for (DungeonBossInfo const& b : v)
            out.push_back(b.entry);
        return out;
    };
    // The ring: Dreamscythe, the pair (Hazzas), Weaver, who ends it (s7 #6).
    EXPECT_EQ(entries(DcRunWing::FilterToWing(roster, *DungeonWingRegistry::FindWing(*layout, "sunk-ring"))),
              (std::vector<uint32>{ S::NPC_DREAMSCYTHE, S::NPC_HAZZAS, S::NPC_WEAVER }));
    // The main level: Jammal'an, the start object, the Avatar, the Shade.
    EXPECT_EQ(entries(DcRunWing::FilterToWing(roster, *DungeonWingRegistry::FindWing(*layout, "sunk-main"))),
              (std::vector<uint32>{ S::NPC_JAMMALAN, OBJ(S::OBJ_AVATAR), S::NPC_AVATAR_OF_HAKKAR,
                                    S::NPC_SHADE_OF_ERANIKUS }));
    // The wing: Atal'alarion alone (the ramp; never a statue or a Defender).
    EXPECT_EQ(entries(DcRunWing::FilterToWing(roster, *DungeonWingRegistry::FindWing(*layout, "sunk-wing"))),
              (std::vector<uint32>{ S::NPC_ATALALARION }));

    // No choice made: the default wing is the whole dungeon, every anchor kept in
    // route order (the ring, the main level, the wing).
    EXPECT_EQ(DcRunWing::ResolveFallback(*layout, nullptr), "sunk");
    DungeonWing const* whole = DungeonWingRegistry::FindWing(*layout, "sunk");
    ASSERT_NE(whole, nullptr);
    EXPECT_EQ(whole->terminalBossEntry, 0u);
    EXPECT_EQ(entries(DcRunWing::FilterToWing(roster, *whole)), entries(roster));

    // Status labels still name each boss's section, not the whole-dungeon wing.
    EXPECT_EQ(DungeonWingRegistry::WingOf(S::MAP_ID, S::NPC_HAZZAS)->token, "sunk-ring");
    EXPECT_EQ(DungeonWingRegistry::WingOf(S::MAP_ID, S::NPC_JAMMALAN)->token, "sunk-main");
    EXPECT_EQ(DungeonWingRegistry::WingOf(S::MAP_ID, S::NPC_AVATAR_OF_HAKKAR)->token, "sunk-main");
    EXPECT_EQ(DungeonWingRegistry::WingOf(S::MAP_ID, S::NPC_ATALALARION)->token, "sunk-wing");
}

TEST(DcRunWingTest, EveryIsolatedWingTokenHasACatalogueRowOnItsMap)
{
    // Rez recovery regroups a wiped party at the row whose token is the run's
    // wing token, and the test harness picks the run wing by the row's token —
    // so the two vocabularies must be one.
    for (uint32 map : { 229u, 230u, 349u, 429u, 189u, 90u, 70u, 109u })
    {
        DungeonWingLayout const* layout = DungeonWingRegistry::Get(map);
        ASSERT_NE(layout, nullptr);
        for (DungeonWing const& wing : layout->wings)
        {
            ASSERT_FALSE(wing.token.empty()) << wing.name;
            DcTestDungeonRegistry::Row const* row = DcTestDungeonRegistry::Find(wing.token);
            ASSERT_NE(row, nullptr) << wing.token;
            EXPECT_EQ(row->mapId, map) << wing.token;
        }
    }
}

// ---- resolver order + latch ------------------------------------------------------

TEST(DcRunWingTest, HigherSourcesWinAndLowerOnesNeverFlipALatch)
{
    using DcRunWing::Latch;
    using DcRunWing::ShouldReplace;
    using DcRunWing::Source;

    Latch empty;
    EXPECT_FALSE(DcRunWing::Holds(empty, 7));
    EXPECT_TRUE(ShouldReplace(empty, 7, Source::Fallback));
    EXPECT_FALSE(ShouldReplace(empty, 7, Source::None));

    Latch const fallback{7, "lbrs", Source::Fallback};
    EXPECT_TRUE(DcRunWing::Holds(fallback, 7));
    EXPECT_TRUE(ShouldReplace(fallback, 7, Source::Fallback));   // same source may refresh
    EXPECT_TRUE(ShouldReplace(fallback, 7, Source::Lfg));
    EXPECT_TRUE(ShouldReplace(fallback, 7, Source::Explicit));

    Latch const lfg{7, "ubrs", Source::Lfg};
    EXPECT_FALSE(ShouldReplace(lfg, 7, Source::Fallback));        // walking can't flip it
    EXPECT_TRUE(ShouldReplace(lfg, 7, Source::Explicit));

    Latch const chosen{7, "ubrs", Source::Explicit};
    EXPECT_FALSE(ShouldReplace(chosen, 7, Source::Fallback));
    EXPECT_FALSE(ShouldReplace(chosen, 7, Source::Lfg));
    EXPECT_TRUE(ShouldReplace(chosen, 7, Source::Explicit));      // `.dc wing` changes it

    // A new instance starts clean: the old latch no longer holds.
    EXPECT_FALSE(DcRunWing::Holds(chosen, 8));
    EXPECT_TRUE(ShouldReplace(chosen, 8, Source::Fallback));
}

TEST(DcRunWingTest, FallbackAtThePortalIsLbrs)
{
    // The portal lies in no wing region, so a bare `.dc on` there clears LBRS —
    // though the nearest bosses to it are UBRS's (the whole reason for Explicit).
    char const* region = DcNavPenaltyRegistry::WingRegionAt(BRS, 78.51f, -225.04f, 49.84f);
    EXPECT_EQ(region, nullptr);
    EXPECT_EQ(DcRunWing::ResolveFallback(Brs(), region), "lbrs");

    std::vector<DungeonBossInfo> const roster = BrsRoster();
    std::size_t const nearest = DcRunWing::PickByProximity(Brs(), roster, 78.51f, -225.04f, 49.84f);
    ASSERT_LT(nearest, Brs().wings.size());
    EXPECT_EQ(Brs().wings[nearest].token, "ubrs") << "proximity would pick UBRS at the portal";
}

TEST(DcRunWingTest, FallbackInsideUbrsIsUbrs)
{
    char const* region = DcNavPenaltyRegistry::WingRegionAt(BRS, 144.4f, -258.0f, 96.4f);
    ASSERT_NE(region, nullptr);
    EXPECT_EQ(DcRunWing::ResolveFallback(Brs(), region), "ubrs");
    // At the Dragonspine Door (shared hall) it is still the default.
    EXPECT_EQ(DcRunWing::ResolveFallback(
                  Brs(), DcNavPenaltyRegistry::WingRegionAt(BRS, 109.1f, -320.4f, 65.5f)),
              "lbrs");
    // A region tag that names no wing falls back to the default too.
    EXPECT_EQ(DcRunWing::ResolveFallback(Brs(), "bogus"), "lbrs");
}

// ---- the filter ------------------------------------------------------------------

TEST(DcRunWingTest, WingFilterKeepsOnlyTheWingsBosses)
{
    std::vector<DungeonBossInfo> const roster = BrsRoster();
    std::vector<DungeonBossInfo> const lower =
        DcRunWing::FilterToWing(roster, *DungeonWingRegistry::FindWing(Brs(), "lbrs"));
    std::vector<DungeonBossInfo> const upper =
        DcRunWing::FilterToWing(roster, *DungeonWingRegistry::FindWing(Brs(), "ubrs"));
    ASSERT_EQ(lower.size(), 7u);
    ASSERT_EQ(upper.size(), 4u);
    EXPECT_EQ(lower.front().entry, 9196u);   // Omokk, order kept
    EXPECT_EQ(lower.back().entry, 9568u);    // Wyrmthalak last
    EXPECT_EQ(upper.front().entry, 9816u);   // Emberseer next for a UBRS run
    EXPECT_EQ(upper.back().entry, 10363u);

    // An Explicit wing is never widened back to the whole map.
    std::vector<DungeonBossInfo> const onlyUpper(roster.begin() + 7, roster.end());
    EXPECT_TRUE(DcRunWing::FilterToWing(onlyUpper, *DungeonWingRegistry::FindWing(Brs(), "lbrs")).empty());
}

TEST(DcRunWingTest, DireMaulProximityPickIsUnchanged)
{
    DungeonWingLayout const* dm = DungeonWingRegistry::Get(429);
    ASSERT_NE(dm, nullptr);
    std::vector<DungeonBossInfo> const roster = {
        Boss(11490, 0,   60.0f, -200.0f, -2.0f, 429),   // Zevrim (East)
        Boss(11489, 5,  -60.0f,  500.0f, -3.0f, 429),   // Tendris (West)
        Boss(14326, 9,  400.0f,   20.0f, -2.0f, 429),   // Mol'dar (North)
    };
    std::size_t const east = DcRunWing::PickByProximity(*dm, roster, 44.45f, -154.82f, -2.71f);
    ASSERT_LT(east, dm->wings.size());
    EXPECT_EQ(dm->wings[east].token, "dm-east");
    std::size_t const north = DcRunWing::PickByProximity(*dm, roster, 380.0f, 0.0f, -2.0f);
    ASSERT_LT(north, dm->wings.size());
    EXPECT_EQ(dm->wings[north].token, "dm-north");
    // No registered boss in the list -> no pick.
    EXPECT_EQ(DcRunWing::PickByProximity(*dm, { Boss(1, 0, 0, 0, 0, 429) }, 0, 0, 0), dm->wings.size());
}

// Dire Maul, the rework: each section is a Finder entry (normal and heroic), ends
// on its own last boss, and owns its own encounter bits; the three masks split the
// map's sixteen bits with no overlap (no section reads another's state). From each
// section's Finder start, the real spawns pick that section.
TEST(DcRunWingTest, DireMaulSectionsAreFinderEntriesWithTheirOwnEnds)
{
    namespace D = DcDireMaul;
    DungeonWingLayout const* dm = DungeonWingRegistry::Get(D::MAP_ID);
    ASSERT_NE(dm, nullptr);
    ASSERT_EQ(dm->wings.size(), 3u);

    struct Section
    {
        char const* token;
        uint32 lfg;
        uint32 lfgHeroic;
        uint32 terminal;
        uint32 mask;
        D::Start start;
    };
    Section const sections[] = {
        { "dm-east", D::LFG_EAST, D::LFG_EAST_HEROIC, D::NPC_ALZZIN, D::EAST_ENCOUNTER_MASK, D::EAST_START },
        { "dm-west", D::LFG_WEST, D::LFG_WEST_HEROIC, D::NPC_IMMOLTHAR, D::WEST_ENCOUNTER_MASK, D::WEST_START },
        { "dm-north", D::LFG_NORTH, D::LFG_NORTH_HEROIC, D::NPC_GORDOK, D::NORTH_ENCOUNTER_MASK,
          D::NORTH_START },
    };

    std::vector<DungeonBossInfo> const roster = {
        Boss(D::NPC_LETHTENDRIS, D::BIT_LETHTENDRIS, D::LETHTENDRIS_SPAWN.x, D::LETHTENDRIS_SPAWN.y,
             D::LETHTENDRIS_SPAWN.z, D::MAP_ID),
        Boss(D::NPC_ZEVRIM, D::BIT_ZEVRIM, D::ZEVRIM_SPAWN.x, D::ZEVRIM_SPAWN.y, D::ZEVRIM_SPAWN.z, D::MAP_ID),
        Boss(D::NPC_ALZZIN, D::BIT_ALZZIN, D::ALZZIN_SPAWN.x, D::ALZZIN_SPAWN.y, D::ALZZIN_SPAWN.z, D::MAP_ID),
        Boss(D::NPC_TENDRIS, D::BIT_TENDRIS, D::TENDRIS_SPAWN.x, D::TENDRIS_SPAWN.y, D::TENDRIS_SPAWN.z,
             D::MAP_ID),
        Boss(D::NPC_IMMOLTHAR, D::BIT_IMMOLTHAR, D::IMMOLTHAR_SPAWN.x, D::IMMOLTHAR_SPAWN.y,
             D::IMMOLTHAR_SPAWN.z, D::MAP_ID),
        Boss(D::NPC_MOLDAR, D::BIT_MOLDAR, D::MOLDAR_SPAWN.x, D::MOLDAR_SPAWN.y, D::MOLDAR_SPAWN.z, D::MAP_ID),
        Boss(D::NPC_GORDOK, D::BIT_GORDOK, D::GORDOK_SPAWN.x, D::GORDOK_SPAWN.y, D::GORDOK_SPAWN.z, D::MAP_ID),
    };

    uint32 seen = 0;
    for (Section const& s : sections)
    {
        DungeonWing const* wing = DungeonWingRegistry::FindWing(*dm, s.token);
        ASSERT_NE(wing, nullptr) << s.token;
        EXPECT_EQ(wing->lfgDungeonId, s.lfg) << s.token;
        EXPECT_EQ(wing->lfgHeroicDungeonId, s.lfgHeroic) << s.token;
        EXPECT_EQ(wing->terminalBossEntry, s.terminal) << s.token;
        EXPECT_EQ(wing->encounterMask, s.mask) << s.token;
        EXPECT_EQ(seen & s.mask, 0u) << s.token << ": masks overlap";
        seen |= s.mask;

        ASSERT_NE(DungeonWingRegistry::WingForLfgDungeon(D::MAP_ID, s.lfg), nullptr) << s.token;
        EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(D::MAP_ID, s.lfg)->token, s.token);
        ASSERT_NE(DungeonWingRegistry::WingForLfgDungeon(D::MAP_ID, s.lfgHeroic), nullptr) << s.token;
        EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(D::MAP_ID, s.lfgHeroic)->token, s.token);

        std::size_t const pick = DcRunWing::PickByProximity(*dm, roster, s.start.x, s.start.y, s.start.z);
        ASSERT_LT(pick, dm->wings.size()) << s.token;
        EXPECT_EQ(dm->wings[pick].token, s.token);
    }
    EXPECT_EQ(seen, 0xFFFFu) << "the sixteen DBC bits, each in one section";

    // The North run ends on the King's bit (Cho'Rush's 14 is credited with it).
    DungeonWing const* north = DungeonWingRegistry::FindWing(*dm, "dm-north");
    ASSERT_NE(north, nullptr);
    EXPECT_FALSE(DcRunWing::TerminalDone(*north, roster, 0x3E00u, false)) << "every henchman done, King alive";
    EXPECT_TRUE(DcRunWing::TerminalDone(*north, roster, 1u << D::BIT_GORDOK, false));
    // The West run ends on Immol'thar, not on the Prince who dies before him.
    DungeonWing const* west = DungeonWingRegistry::FindWing(*dm, "dm-west");
    ASSERT_NE(west, nullptr);
    EXPECT_FALSE(DcRunWing::TerminalDone(*west, roster, 1u << D::BIT_PRINCE, false));
    EXPECT_TRUE(DcRunWing::TerminalDone(*west, roster, 1u << D::BIT_IMMOLTHAR, false));
}

// ---- terminal boss ---------------------------------------------------------------

TEST(DcRunWingTest, WyrmthalakDownCompletesLbrs)
{
    DungeonWing const& lbrs = *DungeonWingRegistry::FindWing(Brs(), "lbrs");
    std::vector<DungeonBossInfo> const lower = DcRunWing::FilterToWing(BrsRoster(), lbrs);

    EXPECT_FALSE(DcRunWing::TerminalDone(lbrs, lower, 0u, false));
    // Everything but Wyrmthalak down: not complete.
    EXPECT_FALSE(DcRunWing::TerminalDone(lbrs, lower, 0x0FFu, false));
    // His bit alone completes the wing, even with Omokk skipped/unreached.
    EXPECT_TRUE(DcRunWing::TerminalDone(lbrs, lower, 1u << 8, false));
    // A fresh corpse whose bit hasn't flipped yet counts too.
    EXPECT_TRUE(DcRunWing::TerminalDone(lbrs, lower, 0u, true));
    // UBRS bits never complete LBRS.
    EXPECT_FALSE(DcRunWing::TerminalDone(lbrs, lower, 0x3E00u, false));
}

TEST(DcRunWingTest, TerminalRuleNeedsATerminalInTheList)
{
    DungeonWing const& ubrs = *DungeonWingRegistry::FindWing(Brs(), "ubrs");
    std::vector<DungeonBossInfo> const lower =
        DcRunWing::FilterToWing(BrsRoster(), *DungeonWingRegistry::FindWing(Brs(), "lbrs"));
    // Drakkisath is not in an LBRS list -> never "done" from it.
    EXPECT_FALSE(DcRunWing::TerminalDone(ubrs, lower, 1u << 13, true));

    DungeonWing none;
    none.bossEntries = { 9568 };
    EXPECT_FALSE(DcRunWing::TerminalDone(none, lower, 1u << 8, true));
}

// ---- Blackrock Depths: the four Finder sections (map 230) ----------------------

namespace
{
    constexpr uint32 BRD = 230;
    namespace B = DcBlackrockDepths;

    // What BossSpawnIndex yields for 230 on the reworked server: the encounters
    // with a static spawn AND a kill-creature credit row, in DBC order. The
    // Ring of Law's Grimstone is summoned, and the credit rows of Fineous
    // Darkvire (234), Ribbly Screwspigot (240) and Plugger Spazzring (241) are
    // deleted (they give no credit), so none of them is here. `withFineous` /
    // `withBarCredit` is a world database that still has row 234 / rows 240 and
    // 241; `withStilgiss` false is one where the warders' credit (233) is no
    // longer a creature kill.
    std::vector<DungeonBossInfo> BrdSpawnIndex(bool withFineous = false, bool withStilgiss = true,
                                               bool withBarCredit = false)
    {
        std::vector<DungeonBossInfo> v = {
            Boss(9018,  0,  310.6f, -146.3f, -70.3f, BRD),   // Gerstahn
            Boss(9025,  1,  615.5f, -267.4f, -83.6f, BRD),   // Roccor
            Boss(9319,  2,  607.7f, -174.8f, -84.5f, BRD),   // Grebmar
            Boss(9024,  4,  530.2f, -243.9f, -43.0f, BRD),   // Loregrain
            Boss(9017,  5,  893.5f, -267.1f, -71.9f, BRD),   // Incendius
        };
        if (withStilgiss)
            v.push_back(Boss(9041, 6, 823.4f, -342.3f, -50.1f, BRD));   // Stilgiss
        if (withFineous)
            v.push_back(Boss(9056, 7, 963.3f, -343.7f, -71.7f, BRD));   // Darkvire
        for (DungeonBossInfo const& b : {
                 Boss(9016,  8,  702.4f,  184.5f, -72.0f, BRD),   // Bael'Gar
                 Boss(9033,  9,  652.4f,   21.4f, -60.0f, BRD),   // Angerforge
                 Boss(8983, 10,  846.8f,   16.3f, -53.6f, BRD),   // Argelmach
                 Boss(9537, 11,  878.1f, -153.1f, -49.8f, BRD),   // Hurley
                 Boss(9502, 12,  869.0f, -225.0f, -43.7f, BRD),   // Phalanx
             })
            v.push_back(b);
        if (withBarCredit)
        {
            v.push_back(Boss(9543, 13, 878.5f, -167.7f, -49.7f, BRD));   // Ribbly
            v.push_back(Boss(9499, 14, 888.5f, -177.9f, -43.0f, BRD));   // Plugger
        }
        for (DungeonBossInfo const& b : {
                 Boss(9156, 15, 1009.8f, -239.0f, -61.3f, BRD),   // Flamelash
                 Boss(9035, 16, 1215.1f, -220.7f, -85.6f, BRD),   // Anger'rel (The Seven)
                 Boss(9938, 17, 1380.7f, -659.3f, -92.0f, BRD),   // Magmus
                 Boss(9019, 18, 1380.2f, -831.6f, -87.6f, BRD),   // Thaurissan
             })
            v.push_back(b);
        return v;
    }

    // The live list: the spawn index through the map-230 roster patch, which adds
    // the objectives (the Ring of Law, the Vault, the Shadowforge Lock, the bar's
    // three gates, the Tomb, the Lyceum's two braziers) and re-adds Stilgiss,
    // Fineous, Ribbly and Plugger on their own keys.
    std::vector<DungeonBossInfo> BrdRoster(bool withFineous = false, bool withStilgiss = true,
                                           bool withBarCredit = false)
    {
        return BossRosterRegistry::Apply(BRD, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL),
                                         BrdSpawnIndex(withFineous, withStilgiss, withBarCredit));
    }

    DungeonWingLayout const& Brd()
    {
        DungeonWingLayout const* layout = DungeonWingRegistry::Get(BRD);
        EXPECT_NE(layout, nullptr);
        return *layout;
    }

    std::vector<DungeonBossInfo> BrdWing(char const* token, std::vector<DungeonBossInfo> const& roster)
    {
        DungeonWing const* wing = DungeonWingRegistry::FindWing(Brd(), token);
        EXPECT_NE(wing, nullptr) << token;
        return wing ? DcRunWing::FilterToWing(roster, *wing) : std::vector<DungeonBossInfo>{};
    }

    constexpr float BRD_PORTAL_X = 456.93f;
    constexpr float BRD_PORTAL_Y = 34.09f;
    constexpr float BRD_PORTAL_Z = -68.09f;
}

TEST(DcRunWingTest, BlackrockDepthsIsAnExplicitSectionLayout)
{
    DungeonWingLayout const& layout = Brd();
    EXPECT_TRUE(layout.isolated);
    EXPECT_EQ(layout.select, WingSelect::Explicit);
    EXPECT_EQ(layout.defaultWing, "brd-s1");
    ASSERT_EQ(layout.wings.size(), 4u);

    DungeonWing const* s1 = DungeonWingRegistry::FindWing(layout, "brd-s1");
    DungeonWing const* s2 = DungeonWingRegistry::FindWing(layout, "brd-s2");
    DungeonWing const* s3 = DungeonWingRegistry::FindWing(layout, "brd-s3");
    DungeonWing const* s4 = DungeonWingRegistry::FindWing(layout, "brd-s4");
    ASSERT_NE(s1, nullptr);
    ASSERT_NE(s2, nullptr);
    ASSERT_NE(s3, nullptr);
    ASSERT_NE(s4, nullptr);
    EXPECT_EQ(DungeonWingRegistry::FindWing(layout, "brd-db"), nullptr) << "the stock wing is retired";
    EXPECT_EQ(DungeonWingRegistry::FindWing(layout, "brd-uc"), nullptr) << "the stock Upper City is retired";

    // Section 1 ends at the Ring of Law: an objective, so no terminal boss (the
    // terminal rule reads Boss anchors only) — the wing ends when its list is
    // cleared, and the Ring is last in it. Section 2 ends at Bael'Gar.
    EXPECT_EQ(s1->terminalBossEntry, 0u);
    EXPECT_EQ(s2->terminalBossEntry, 9016u);   // Bael'Gar
    EXPECT_EQ(s3->terminalBossEntry, 8983u);   // Golem Lord Argelmach
    EXPECT_EQ(s4->terminalBossEntry, 9019u);   // Emperor Dagran Thaurissan

    // The DBC bits: section 1 is 0-3 (the Ring is bit 3); section 2 is 4, 5, 6
    // and 8 — NOT Fineous's 7, which no longer sets (no credit row).
    EXPECT_EQ(s1->encounterMask, 0x0000Fu);
    EXPECT_EQ(s2->encounterMask, 0x00170u);
    EXPECT_FALSE(s2->encounterMask & (1u << 7)) << "Fineous gives no credit";
    EXPECT_TRUE(s1->encounterMask & (1u << 3));    // the Ring
    EXPECT_TRUE(s2->encounterMask & (1u << 8));    // Bael'Gar
    // Section 3 is 9-10; section 4 is 11, 12 and 15-18 — NOT Ribbly's 13 or
    // Plugger's 14, which no longer set either.
    EXPECT_EQ(s3->encounterMask, 0x00600u);
    EXPECT_EQ(s4->encounterMask, 0x79800u);
    EXPECT_FALSE(s4->encounterMask & (1u << 13)) << "Ribbly gives no credit";
    EXPECT_FALSE(s4->encounterMask & (1u << 14)) << "Plugger gives no credit";
    EXPECT_TRUE(s3->encounterMask & (1u << 10));   // Argelmach
    EXPECT_TRUE(s4->encounterMask & (1u << 18));   // the Emperor
    uint32 seen = 0;
    for (DungeonWing const* w : { s1, s2, s3, s4 })
    {
        EXPECT_EQ(seen & w->encounterMask, 0u) << w->token << " shares a bit";
        seen |= w->encounterMask;
    }
    EXPECT_EQ(seen, 0x7FFFFu & ~((1u << 7) | (1u << 13) | (1u << 14)));

    // Every wing entry has one owner.
    for (DungeonWing const& wing : layout.wings)
        for (uint32 entry : wing.bossEntries)
        {
            DungeonWing const* owner = DungeonWingRegistry::WingOf(BRD, entry);
            ASSERT_NE(owner, nullptr) << entry;
            EXPECT_EQ(owner->token, wing.token) << entry;
        }

    // The panel tags a row with the part in parentheses.
    EXPECT_EQ(DungeonWingRegistry::WingName(BRD, 9033), "Blackrock Depths (Manufactory)");
    EXPECT_EQ(DungeonWingRegistry::WingName(BRD, 9019), "Blackrock Depths (Imperial Seat)");
    EXPECT_EQ(DungeonWingRegistry::WingName(BRD, 9018), "Blackrock Depths (Detention Block)");
    EXPECT_EQ(DungeonWingRegistry::WingName(BRD, 9016), "Blackrock Depths (Shadowforge City)");
    ASSERT_NE(DungeonWingRegistry::FindWing(layout, "blackrock depths (shadowforge city)"), nullptr);
}

TEST(DcRunWingTest, BlackrockDepthsLfgDungeonPicksTheSection)
{
    // Normal and heroic Finder entries of the same section pick the same wing.
    for (uint32 lfg : { 30u, 310u })
    {
        ASSERT_NE(DungeonWingRegistry::WingForLfgDungeon(BRD, lfg), nullptr) << lfg;
        EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(BRD, lfg)->token, "brd-s1") << lfg;
    }
    for (uint32 lfg : { 308u, 311u })
    {
        ASSERT_NE(DungeonWingRegistry::WingForLfgDungeon(BRD, lfg), nullptr) << lfg;
        EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(BRD, lfg)->token, "brd-s2") << lfg;
    }
    for (uint32 lfg : { 309u, 312u })
    {
        ASSERT_NE(DungeonWingRegistry::WingForLfgDungeon(BRD, lfg), nullptr) << lfg;
        EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(BRD, lfg)->token, "brd-s3") << lfg;
    }
    // 276 is the stock "Upper City" row, its start moved to S4b.
    for (uint32 lfg : { 276u, 313u })
    {
        ASSERT_NE(DungeonWingRegistry::WingForLfgDungeon(BRD, lfg), nullptr) << lfg;
        EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(BRD, lfg)->token, "brd-s4") << lfg;
    }
    EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(BRD, 32), nullptr);    // LBRS's id
    EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(BRD, 0), nullptr);
    // A wing with no heroic entry never matches id 0 through its zero field.
    EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(229, 0), nullptr);
}

TEST(DcRunWingTest, EveryBlackrockDepthsRosterRowIsInExactlyOneWing)
{
    // The whole live list — bosses AND every objective — splits 4 / 6 / 3 / 14
    // with nothing dropped: a row in no wing would never be cleared by any run.
    // The same with the bar's credit rows (240 / 241) still in the world DB.
    for (bool barCredit : { false, true })
    {
        std::vector<DungeonBossInfo> const roster = BrdRoster(false, true, barCredit);
        ASSERT_EQ(roster.size(), 27u) << barCredit;
        std::size_t const s1 = BrdWing("brd-s1", roster).size();
        std::size_t const s2 = BrdWing("brd-s2", roster).size();
        std::size_t const s3 = BrdWing("brd-s3", roster).size();
        std::size_t const s4 = BrdWing("brd-s4", roster).size();
        EXPECT_EQ(s1, 4u);
        EXPECT_EQ(s2, 6u);
        EXPECT_EQ(s3, 3u);
        EXPECT_EQ(s4, 14u);
        EXPECT_EQ(s1 + s2 + s3 + s4, roster.size());
        for (DungeonBossInfo const& b : roster)
            EXPECT_NE(DungeonWingRegistry::WingOf(BRD, b.entry), nullptr) << b.name;
    }
}

TEST(DcRunWingTest, DetentionBlockRunsGerstahnToTheRingOfLaw)
{
    std::vector<DungeonBossInfo> const s1 = BrdWing("brd-s1", BrdRoster());
    std::vector<uint32> const want = { 9018, 9025, 9319, BossRosterRegistry::ObjectiveEntry(1) };
    ASSERT_EQ(s1.size(), want.size());
    for (std::size_t i = 0; i < want.size(); ++i)
        EXPECT_EQ(s1[i].entry, want[i]) << "slot " << i << " is " << s1[i].name;

    // The Ring is the section's end: last, carrying event 1, and done once the
    // instance reads TYPE_RING_OF_LAW DONE (a re-entered instance whose Ring is
    // saved as won never replays it).
    DungeonBossInfo const& ring = s1.back();
    EXPECT_EQ(ring.kind, DungeonAnchorKind::Objective);
    EXPECT_EQ(ring.eventId, 1u);
    EXPECT_EQ(ring.encounterIndex, 3u);
    EXPECT_EQ(ring.doneInstanceDataId, static_cast<int32>(B::TYPE_RING_OF_LAW));
    EXPECT_EQ(ring.doneInstanceDataValue, B::STATE_DONE);
    EXPECT_EQ(AnchorDoneByInstanceValues(ring, 0, B::STATE_DONE), DcAnchorDoneVia::InstanceData);
    EXPECT_EQ(AnchorDoneByInstanceValues(ring, 0, B::STATE_IN_PROGRESS), DcAnchorDoneVia::None);
    EXPECT_EQ(AnchorDoneByInstanceValues(ring, 0, B::STATE_NOT_STARTED), DcAnchorDoneVia::None);
}

TEST(DcRunWingTest, ShadowforgeCityRunsLoregrainToBaelGarThroughTheVault)
{
    // Loregrain, Stilgiss, the Vault, Fineous, Incendius, Bael'Gar: Stilgiss,
    // the Vault and Fineous before Incendius, not in DBC order.
    auto const check = [](std::vector<DungeonBossInfo> const& s2, char const* what)
    {
        std::vector<uint32> const want = { 9024, 9041, BossRosterRegistry::ObjectiveEntry(B::OBJ_VAULT),
                                           9056, 9017, 9016 };
        ASSERT_EQ(s2.size(), want.size()) << what;
        for (std::size_t i = 0; i < want.size(); ++i)
            EXPECT_EQ(s2[i].entry, want[i]) << what << ": slot " << i << " is " << s2[i].name;

        // The reorder moves the path, never the kill bits.
        EXPECT_EQ(s2[1].encounterIndex, 6u) << what << ": Stilgiss keeps bit 6";
        EXPECT_EQ(s2[1].kind, DungeonAnchorKind::Boss) << what;
        EXPECT_EQ(s2[4].encounterIndex, 5u) << what << ": Incendius keeps bit 5";
        EXPECT_EQ(s2[5].encounterIndex, 8u) << what << ": Bael'Gar keeps bit 8";

        // The Vault: an objective carrying event 9 on no real bit, done on
        // TYPE_VAULT DONE.
        DungeonBossInfo const& vault = s2[2];
        EXPECT_EQ(vault.kind, DungeonAnchorKind::Objective) << what;
        EXPECT_EQ(vault.eventId, B::EVENT_VAULT) << what;
        EXPECT_GE(vault.encounterIndex, 19u) << what << ": the Vault must not sit on a DBC bit";
        EXPECT_EQ(vault.doneInstanceDataId, static_cast<int32>(B::TYPE_VAULT)) << what;
        EXPECT_EQ(vault.doneInstanceDataValue, B::STATE_DONE) << what;

        // Fineous: a boss on the rework's slot 7, with no mask bit to clear him.
        DungeonBossInfo const& fineous = s2[3];
        EXPECT_EQ(fineous.kind, DungeonAnchorKind::Boss) << what;
        EXPECT_EQ(fineous.doneBossStateIndex, B::SLOT_FINEOUS) << what;
        EXPECT_GE(fineous.encounterIndex, 32u) << what << ": no completion bit for Fineous";
        EXPECT_EQ(AnchorDoneByInstanceValues(fineous, B::STATE_DONE, 0), DcAnchorDoneVia::BossState) << what;
        EXPECT_EQ(AnchorDoneByInstanceValues(fineous, B::STATE_IN_PROGRESS, 0), DcAnchorDoneVia::None) << what;

        for (DungeonBossInfo const& b : s2)
        {
            EXPECT_NE(b.eventId, 1u) << what << ": the Ring of Law belongs to section 1";
            EXPECT_NE(b.eventId, 2u) << what << ": the Shadowforge Lock belongs to section 3";
        }
    };

    check(BrdWing("brd-s2", BrdRoster()), "the reworked world");
    // The same route whether the world database still lists Fineous (row 234)
    // or no longer lists Stilgiss (233 no longer a creature kill).
    check(BrdWing("brd-s2", BrdRoster(/*withFineous*/ true)), "row 234 still present");
    check(BrdWing("brd-s2", BrdRoster(/*withFineous*/ false, /*withStilgiss*/ false)), "233 a spell credit");
}

TEST(DcRunWingTest, TheVaultIsTakenBeforeFineousAfterStilgiss)
{
    // The Vault shares Fineous's order key; the picker takes the objective
    // first, and on its completion finishes the same-key sibling (Fineous)
    // before advancing to Incendius.
    std::vector<DungeonBossInfo> const s2 = BrdWing("brd-s2", BrdRoster());
    ASSERT_EQ(s2.size(), 6u);
    DungeonBossInfo const& stilgiss = s2[1];
    DungeonBossInfo const& vault = s2[2];
    DungeonBossInfo const& fineous = s2[3];
    EXPECT_EQ(BossOrderKey(vault), BossOrderKey(fineous));
    EXPECT_LT(BossOrderKey(stilgiss), BossOrderKey(vault));

    // Stilgiss down: the next pick is the Vault.
    std::vector<DungeonBossInfo> cands(s2.begin() + 2, s2.end());
    std::optional<DungeonBossInfo> next =
        DcBossOrdering::PickTarget(cands, 0, BossOrderKey(stilgiss), /*haveStickyIndex*/ true);
    ASSERT_TRUE(next.has_value());
    EXPECT_EQ(next->entry, vault.entry);

    // The Vault done (or skipped): Fineous, not Incendius.
    cands.erase(cands.begin());
    next = DcBossOrdering::PickTarget(cands, 0, BossOrderKey(vault), /*haveStickyIndex*/ true);
    ASSERT_TRUE(next.has_value());
    EXPECT_EQ(next->entry, 9056u);
}

TEST(DcRunWingTest, ManufactoryRunsTheShadowforgeLockToArgelmach)
{
    // Section 3 lands 8yd from the lever and pulls it itself, then Angerforge,
    // then Argelmach — an ordinary boss row (no mass release in the rework).
    std::vector<DungeonBossInfo> const s3 = BrdWing("brd-s3", BrdRoster());
    ASSERT_EQ(s3.size(), 3u);
    EXPECT_EQ(s3[0].kind, DungeonAnchorKind::Objective);
    EXPECT_EQ(s3[0].eventId, 2u) << "a section 3 run opens at the Shadowforge Lock";
    EXPECT_EQ(s3[1].entry, 9033u) << "then General Angerforge";
    EXPECT_EQ(s3[2].entry, 8983u) << "then Golem Lord Argelmach";
    EXPECT_EQ(s3[2].kind, DungeonAnchorKind::Boss);
    EXPECT_EQ(s3[2].encounterIndex, 10u);
    EXPECT_LT(std::hypot(s3[0].x - B::S3_START_X, s3[0].y - B::S3_START_Y), 10.0f)
        << "the lever is the section's first stop, 8yd from its start";
}

// Section 4 in clear order. Each scripted gate is an objective just ahead of the
// boss it unlocks, and the Grim Guzzler is cleared keg -> Hurley -> Ribbly ->
// Phalanx's challenge -> Phalanx -> Plugger: Plugger's death turns the bar's 68
// patrons hostile, so he goes last, after Phalanx's death has opened the Bar
// Door the party leaves by.
TEST(DcRunWingTest, ImperialSeatClearsEachScriptedGateBeforeItsBoss)
{
    auto const ObjectiveEntry = [](uint32 seq) { return BossRosterRegistry::ObjectiveEntry(seq); };
    std::vector<uint32> const want = {
        ObjectiveEntry(B::OBJ_HURLEY_KEGS), 9537,
        ObjectiveEntry(B::OBJ_RIBBLY), 9543,
        ObjectiveEntry(B::OBJ_PHALANX_CHALLENGE), 9502,
        9499,                                                // Plugger, last in the bar
        9156,                                                // Flamelash
        ObjectiveEntry(B::OBJ_TOMB_OF_SEVEN), 9035,          // the Seven, then Anger'rel's row
        ObjectiveEntry(B::OBJ_LYCEUM_SOUTH),                 // the Lyceum, south brazier
        ObjectiveEntry(B::OBJ_LYCEUM_NORTH),                 // then north
        9938, 9019,                                          // Magmus, Thaurissan
    };
    // The same route whether or not the world DB still has the bar's credit rows.
    for (bool barCredit : { false, true })
    {
        std::vector<DungeonBossInfo> const s4 = BrdWing("brd-s4", BrdRoster(false, true, barCredit));
        ASSERT_EQ(s4.size(), want.size()) << barCredit;
        for (std::size_t i = 0; i < want.size(); ++i)
            EXPECT_EQ(s4[i].entry, want[i]) << barCredit << ": slot " << i << " is " << s4[i].name;

        // Each gate carries its event, and the reorder moves the path, never
        // the kill bits.
        for (DungeonBossInfo const& b : s4)
        {
            if (b.entry == ObjectiveEntry(B::OBJ_HURLEY_KEGS))
                EXPECT_EQ(b.eventId, B::EVENT_HURLEY_KEGS);
            if (b.entry == ObjectiveEntry(B::OBJ_RIBBLY))
                EXPECT_EQ(b.eventId, B::EVENT_RIBBLY);
            if (b.entry == ObjectiveEntry(B::OBJ_PHALANX_CHALLENGE))
                EXPECT_EQ(b.eventId, B::EVENT_PHALANX_CHALLENGE);
            if (b.entry == ObjectiveEntry(B::OBJ_TOMB_OF_SEVEN))
                EXPECT_EQ(b.eventId, B::EVENT_TOMB_OF_SEVEN);
            if (b.entry == 9502)
                EXPECT_EQ(b.encounterIndex, 12u) << "Phalanx keeps kill-bit 12";
            if (b.entry == 9537)
                EXPECT_EQ(b.encounterIndex, 11u) << "Hurley keeps kill-bit 11";
        }
    }
}

// Ribbly and Plugger give no credit on the reworked server: each is a boss row on
// the rework's tracking slot, with no mask bit — and NEVER on bit 0, Gerstahn's,
// which an inherit from a missing spawn-index row used to leave Plugger on (the
// picker then read him dead wherever Gerstahn was).
TEST(DcRunWingTest, RibblyAndPluggerAreDoneOnTheirTrackingSlots)
{
    for (bool barCredit : { false, true })
    {
        std::vector<DungeonBossInfo> const s4 = BrdWing("brd-s4", BrdRoster(false, true, barCredit));
        for (auto const& [entry, slot] : { std::pair<uint32, int32>{ 9543u, B::SLOT_RIBBLY },
                                           std::pair<uint32, int32>{ 9499u, B::SLOT_PLUGGER } })
        {
            auto const it = std::find_if(s4.begin(), s4.end(),
                                         [entry = entry](DungeonBossInfo const& b) { return b.entry == entry; });
            ASSERT_NE(it, s4.end()) << entry << " " << barCredit;
            EXPECT_EQ(it->kind, DungeonAnchorKind::Boss) << entry;
            EXPECT_EQ(it->doneBossStateIndex, slot) << entry;
            EXPECT_GE(it->encounterIndex, 32u) << entry << ": no completion bit (bit 0 is Gerstahn's)";
            EXPECT_EQ(AnchorDoneByInstanceValues(*it, B::STATE_DONE, 0), DcAnchorDoneVia::BossState) << entry;
            EXPECT_EQ(AnchorDoneByInstanceValues(*it, B::STATE_NOT_STARTED, 0), DcAnchorDoneVia::None) << entry;
        }
    }
    // Plugger is still fought past the Bar Door, out of the patrons' reach.
    std::vector<DungeonBossInfo> const s4 = BrdWing("brd-s4", BrdRoster());
    auto const plugger = std::find_if(s4.begin(), s4.end(), [](DungeonBossInfo const& b) { return b.entry == 9499; });
    ASSERT_NE(plugger, s4.end());
    EXPECT_FLOAT_EQ(plugger->x, B::PLUGGER_CAMP_X);
    EXPECT_FLOAT_EQ(plugger->y, B::PLUGGER_CAMP_Y);
}

TEST(DcRunWingTest, FallbackAtTheBrdPortalIsTheDetentionBlock)
{
    // BRD has no wing regions, so a bare `.dc on` anywhere clears the Detention
    // Block — though the nearest bosses to the portal are the Manufactory's.
    char const* region = DcNavPenaltyRegistry::WingRegionAt(BRD, BRD_PORTAL_X, BRD_PORTAL_Y, BRD_PORTAL_Z);
    EXPECT_EQ(region, nullptr);
    EXPECT_EQ(DcRunWing::ResolveFallback(Brd(), region), "brd-s1");

    std::size_t const nearest =
        DcRunWing::PickByProximity(Brd(), BrdRoster(), BRD_PORTAL_X, BRD_PORTAL_Y, BRD_PORTAL_Z);
    ASSERT_LT(nearest, Brd().wings.size());
    EXPECT_EQ(Brd().wings[nearest].token, "brd-s3") << "proximity would pick the Manufactory at the portal";
}

TEST(DcRunWingTest, EachSectionEndsOnItsOwnLastBoss)
{
    std::vector<DungeonBossInfo> const roster = BrdRoster();
    DungeonWing const& s1 = *DungeonWingRegistry::FindWing(Brd(), "brd-s1");
    DungeonWing const& s2 = *DungeonWingRegistry::FindWing(Brd(), "brd-s2");
    DungeonWing const& s3 = *DungeonWingRegistry::FindWing(Brd(), "brd-s3");
    DungeonWing const& s4 = *DungeonWingRegistry::FindWing(Brd(), "brd-s4");
    std::vector<DungeonBossInfo> const s1List = DcRunWing::FilterToWing(roster, s1);
    std::vector<DungeonBossInfo> const s2List = DcRunWing::FilterToWing(roster, s2);
    std::vector<DungeonBossInfo> const s3List = DcRunWing::FilterToWing(roster, s3);
    std::vector<DungeonBossInfo> const s4List = DcRunWing::FilterToWing(roster, s4);

    // Section 1 has no terminal boss: the list clearing (the Ring last) ends it.
    EXPECT_FALSE(DcRunWing::TerminalDone(s1, s1List, 0x7FFFFu, true));

    EXPECT_FALSE(DcRunWing::TerminalDone(s2, s2List, 0x0FFu & ~(1u << 8), false));
    EXPECT_TRUE(DcRunWing::TerminalDone(s2, s2List, 1u << 8, false));
    EXPECT_TRUE(DcRunWing::TerminalDone(s2, s2List, 0u, /*terminalCorpse*/ true));
    // Later sections' kills never complete section 2.
    EXPECT_FALSE(DcRunWing::TerminalDone(s2, s2List, 0x7FE00u, false));

    // Section 3 ends on Argelmach (bit 10), not on Angerforge.
    EXPECT_FALSE(DcRunWing::TerminalDone(s3, s3List, 1u << 9, false));
    EXPECT_TRUE(DcRunWing::TerminalDone(s3, s3List, 1u << 10, false));
    EXPECT_TRUE(DcRunWing::TerminalDone(s3, s3List, 0u, /*terminalCorpse*/ true));

    // Section 4 ends on the Emperor (bit 18).
    EXPECT_FALSE(DcRunWing::TerminalDone(s4, s4List, 0x3FFFFu, false));
    EXPECT_TRUE(DcRunWing::TerminalDone(s4, s4List, 1u << 18, false));
    // Argelmach is not in a section 4 list, nor the Emperor in a section 3 one.
    EXPECT_FALSE(DcRunWing::TerminalDone(s4, s3List, 1u << 10, true));
    EXPECT_FALSE(DcRunWing::TerminalDone(s3, s4List, 1u << 18, true));
}

// ---- Scarlet Monastery (map 189): the rework's four Finder sections ----------------

namespace
{
    namespace S = DcScarletMonastery;

    // What BossSpawnIndex yields for 189 on the reworked server: every encounter
    // with a kill-creature credit and a static spawn, in DBC-bit order. The
    // council (bit 8, credit spell 212300) and the Last Stand (bit 5, credit
    // spell 212301) are never here, and neither is Fairbanks (449 re-pointed).
    // Ironspine stands at his lawn home (rev_ironspine), Kell, Hollis Grey, Crell,
    // Halden and Thorne at their new spawns, Whitemane in her chamber.
    std::vector<DungeonBossInfo> SmSpawnIndex()
    {
        return {
            Boss(S::NPC_VISHAS,      S::BIT_VISHAS,      1786.55f, 1124.44f,   7.57f, S::MAP_ID),
            Boss(S::NPC_THALNOS,     S::BIT_THALNOS,     1820.34f, 1416.71f,  -7.92f, S::MAP_ID),
            Boss(S::NPC_LOKSEY,      S::BIT_LOKSEY,       119.94f, -260.87f,  18.63f, S::MAP_ID),
            Boss(S::NPC_DOAN,        S::BIT_DOAN,         148.32f, -428.69f,  18.49f, S::MAP_ID),
            Boss(S::NPC_HEROD,       S::BIT_HEROD,       1965.09f, -431.61f,   6.26f, S::MAP_ID),
            Boss(S::NPC_WHITEMANE,   S::BIT_WHITEMANE,   1202.13f, 1399.07f,  29.09f, S::MAP_ID),
            Boss(S::NPC_IRONSPINE,   S::BIT_IRONSPINE,   1796.5f,  1285.5f,   18.8f,  S::MAP_ID),
            Boss(S::NPC_KELL,        S::BIT_KELL,         242.8f,  -329.2f,   18.9f,  S::MAP_ID),
            Boss(S::NPC_HOLLIS_GREY, S::BIT_HOLLIS_GREY,  254.8f,  -389.2f,   20.49f, S::MAP_ID),
            Boss(S::NPC_CRELL,       S::BIT_CRELL,       1776.0f,  -390.5f,    8.0f,  S::MAP_ID),
            Boss(S::NPC_HALDEN,      S::BIT_HALDEN,      1875.0f,  -400.0f,   18.7f,  S::MAP_ID),
            Boss(S::NPC_THORNE,      S::BIT_THORNE,       908.2f,  1399.2f,   19.0f,  S::MAP_ID),
        };
    }

    std::vector<DungeonBossInfo> SmRoster(std::vector<DungeonBossInfo> base = SmSpawnIndex())
    {
        return BossRosterRegistry::Apply(S::MAP_ID, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL), std::move(base));
    }

    DungeonWingLayout const& Sm()
    {
        DungeonWingLayout const* layout = DungeonWingRegistry::Get(S::MAP_ID);
        EXPECT_NE(layout, nullptr);
        return *layout;
    }

    std::vector<DungeonBossInfo> SmWing(char const* token, std::vector<DungeonBossInfo> const& roster)
    {
        DungeonWing const* wing = DungeonWingRegistry::FindWing(Sm(), token);
        EXPECT_NE(wing, nullptr) << token;
        return wing ? DcRunWing::FilterToWing(roster, *wing) : std::vector<DungeonBossInfo>{};
    }

    std::vector<uint32> Entries(std::vector<DungeonBossInfo> const& list)
    {
        std::vector<uint32> out;
        for (DungeonBossInfo const& b : list)
            out.push_back(b.entry);
        return out;
    }

    // The order a run takes: the picker from a fresh start, then advancing past
    // each boss as it dies (its bit set), the way NextDungeonBossValue drives it.
    std::vector<uint32> PickOrder(std::vector<DungeonBossInfo> list)
    {
        std::vector<uint32> order;
        uint32 mask = 0;
        uint32 sticky = 0;
        uint32 stickyKey = 0;
        bool haveSticky = false;
        for (int guard = 0; guard < 16; ++guard)
        {
            std::vector<DungeonBossInfo> cands;
            for (DungeonBossInfo const& b : list)
                if (!(b.encounterIndex < 32 && (mask & (1u << b.encounterIndex))))
                    cands.push_back(b);
            std::optional<DungeonBossInfo> pick =
                DcBossOrdering::PickTarget(cands, sticky, stickyKey, haveSticky);
            if (!pick)
                break;
            order.push_back(pick->entry);
            mask |= 1u << pick->encounterIndex;
            sticky = pick->entry;
            stickyKey = BossOrderKey(*pick);
            haveSticky = true;
        }
        return order;
    }

    struct SmSpot
    {
        float x;
        float y;
        float z;
        char const* what;
    };
}

TEST(DcRunWingTest, ScarletMonasteryIsAnExplicitSectionLayout)
{
    DungeonWingLayout const& layout = Sm();
    EXPECT_TRUE(layout.isolated);
    EXPECT_EQ(layout.select, WingSelect::Explicit);
    EXPECT_EQ(layout.defaultWing, "sm-gy");
    ASSERT_EQ(layout.wings.size(), 4u);

    DungeonWing const* gy = DungeonWingRegistry::FindWing(layout, "sm-gy");
    DungeonWing const* lib = DungeonWingRegistry::FindWing(layout, "sm-lib");
    ASSERT_NE(gy, nullptr);
    ASSERT_NE(lib, nullptr);
    EXPECT_EQ(gy->lfgDungeonId, 18u);
    EXPECT_EQ(gy->lfgHeroicDungeonId, 314u);
    EXPECT_EQ(gy->terminalBossEntry, 4543u);      // Bloodmage Thalnos
    EXPECT_EQ(gy->encounterMask, 0x183u);         // bits 0, 1, 7, 8
    EXPECT_EQ(lib->lfgDungeonId, 165u);
    EXPECT_EQ(lib->lfgHeroicDungeonId, 315u);
    EXPECT_EQ(lib->terminalBossEntry, 6487u);     // Arcanist Doan
    EXPECT_EQ(lib->encounterMask, 0x60Cu);        // bits 2, 3, 9, 10
    EXPECT_EQ(gy->encounterMask & lib->encounterMask, 0u);

    DungeonWing const* arm = DungeonWingRegistry::FindWing(layout, "sm-arm");
    DungeonWing const* cath = DungeonWingRegistry::FindWing(layout, "sm-cath");
    ASSERT_NE(arm, nullptr);
    ASSERT_NE(cath, nullptr);
    EXPECT_EQ(arm->lfgDungeonId, 163u);
    EXPECT_EQ(arm->lfgHeroicDungeonId, 316u);
    EXPECT_EQ(arm->terminalBossEntry, 3975u);     // Herod
    EXPECT_EQ(arm->encounterMask, 0x1810u);       // bits 4, 11, 12
    EXPECT_EQ(cath->lfgDungeonId, 164u);
    EXPECT_EQ(cath->lfgHeroicDungeonId, 317u);
    EXPECT_EQ(cath->terminalBossEntry, 3977u);    // High Inquisitor Whitemane
    EXPECT_EQ(cath->encounterMask, 0x2060u);      // bits 5, 6, 13

    // The four masks split the 14 encounters (bit = slot 0-13) with no overlap.
    uint32 seen = 0;
    for (DungeonWing const* wing : { gy, lib, arm, cath })
    {
        EXPECT_EQ(seen & wing->encounterMask, 0u) << wing->token;
        seen |= wing->encounterMask;
    }
    EXPECT_EQ(seen, 0x3FFFu);
    EXPECT_EQ(DungeonWingRegistry::WingOf(S::MAP_ID, S::NPC_HEROD)->token, "sm-arm");
    EXPECT_EQ(DungeonWingRegistry::WingOf(S::MAP_ID, S::NPC_WHITEMANE)->token, "sm-cath");
    EXPECT_EQ(DungeonWingRegistry::WingOf(S::MAP_ID, DcRoster::OBJ(S::OBJ_LAST_STAND))->token, "sm-cath");
    // Mograine is no wing's boss any more (D13: never pulled).
    EXPECT_EQ(DungeonWingRegistry::WingOf(S::MAP_ID, S::NPC_MOGRAINE), nullptr);
}

TEST(DcRunWingTest, ScarletMonasteryLfgDungeonPicksTheSection)
{
    for (uint32 lfg : { 18u, 314u })
    {
        DungeonWing const* wing = DungeonWingRegistry::WingForLfgDungeon(S::MAP_ID, lfg);
        ASSERT_NE(wing, nullptr) << lfg;
        EXPECT_EQ(wing->token, "sm-gy") << lfg;
    }
    for (uint32 lfg : { 165u, 315u })
    {
        DungeonWing const* wing = DungeonWingRegistry::WingForLfgDungeon(S::MAP_ID, lfg);
        ASSERT_NE(wing, nullptr) << lfg;
        EXPECT_EQ(wing->token, "sm-lib") << lfg;
    }
    for (uint32 lfg : { 163u, 316u })
    {
        DungeonWing const* wing = DungeonWingRegistry::WingForLfgDungeon(S::MAP_ID, lfg);
        ASSERT_NE(wing, nullptr) << lfg;
        EXPECT_EQ(wing->token, "sm-arm") << lfg;
    }
    for (uint32 lfg : { 164u, 317u })
    {
        DungeonWing const* wing = DungeonWingRegistry::WingForLfgDungeon(S::MAP_ID, lfg);
        ASSERT_NE(wing, nullptr) << lfg;
        EXPECT_EQ(wing->token, "sm-cath") << lfg;
    }
}

TEST(DcRunWingTest, EveryScarletMonasteryEntryIsInExactlyOneWing)
{
    for (DungeonWing const& wing : Sm().wings)
        for (uint32 entry : wing.bossEntries)
        {
            DungeonWing const* owner = DungeonWingRegistry::WingOf(S::MAP_ID, entry);
            ASSERT_NE(owner, nullptr) << entry;
            EXPECT_EQ(owner->token, wing.token) << entry;
        }

    // Every roster row lands in a wing (none silently filtered out of every run).
    for (DungeonBossInfo const& b : SmRoster())
        EXPECT_NE(DungeonWingRegistry::WingOf(S::MAP_ID, b.entry), nullptr) << b.entry << " " << b.name;
}

TEST(DcRunWingTest, GraveyardRunsVishasIronspineTheCouncilThalnos)
{
    std::vector<DungeonBossInfo> const gy = SmWing("sm-gy", SmRoster());
    std::vector<uint32> const want = { S::NPC_VISHAS, S::NPC_IRONSPINE, S::NPC_FALLEN_CHAMPION, S::NPC_AZSHIR,
                                       S::NPC_THALNOS };
    EXPECT_EQ(Entries(gy), want);

    // The council: both units on its spell-credit bit 8 at the lawn spot, the
    // Champion first; the bits stay the real ones for every boss.
    ASSERT_EQ(gy.size(), 5u);
    EXPECT_EQ(gy[0].encounterIndex, S::BIT_VISHAS);
    EXPECT_EQ(gy[1].encounterIndex, S::BIT_IRONSPINE);
    EXPECT_EQ(gy[2].encounterIndex, S::BIT_COUNCIL);
    EXPECT_EQ(gy[3].encounterIndex, S::BIT_COUNCIL);
    EXPECT_EQ(gy[4].encounterIndex, S::BIT_THALNOS);
    EXPECT_EQ(gy[2].kind, DungeonAnchorKind::Boss);
    EXPECT_EQ(gy[3].kind, DungeonAnchorKind::Boss);
    EXPECT_EQ(gy[2].doneBossStateIndex, -1);
    EXPECT_NEAR(gy[2].x, 1798.5f, 0.01f);
    EXPECT_NEAR(gy[2].y, 1348.5f, 0.01f);
    EXPECT_NEAR(std::hypot(gy[3].x - gy[2].x, gy[3].y - gy[2].y), 3.0f, 0.01f);   // Azshir 3yd behind

    // The run order the picker takes: the council's two anchors share one kill,
    // so one pull clears both and the run goes on to Thalnos.
    std::vector<uint32> const order = PickOrder(gy);
    std::vector<uint32> const wantOrder = { S::NPC_VISHAS, S::NPC_IRONSPINE, S::NPC_FALLEN_CHAMPION,
                                            S::NPC_THALNOS };
    EXPECT_EQ(order, wantOrder);
}

// R-1-GY MN-3: Ironspine and the council share the lawn, 63yd apart, and each
// fight's 40yd disc reaches within 23yd of the other. The run kills Ironspine
// first (his home is on the walk up from Vishas), and a fight held at his home
// (parts land within 20yd of him) stays outside the council's aggro reach
// (detection 20 + both reaches 1.5 + margin 2 + padding 3, the DC sphere). The
// council dies before Thalnos, so a lit Desecration lockout (its stones refuse
// while the council lives) never meets a live council (D4H).
TEST(DcRunWingTest, GraveyardKillsIronspineBeforeTheCouncilAndTheCouncilBeforeThalnos)
{
    EXPECT_LT(S::ORDER_VISHAS, S::ORDER_IRONSPINE);
    EXPECT_LT(S::ORDER_IRONSPINE, S::ORDER_COUNCIL);
    EXPECT_LT(S::ORDER_COUNCIL, S::ORDER_THALNOS);

    float const apart = std::hypot(S::CHAMPION_X - S::IRONSPINE_X, S::CHAMPION_Y - S::IRONSPINE_Y);
    EXPECT_NEAR(apart, 63.0f, 0.1f);
    float const councilAggroReach = 20.0f + 1.5f + 1.5f + 2.0f + 3.0f;
    EXPECT_GT(apart - S::IRONSPINE_PART_LAND_MAX, councilAggroReach + 10.0f);

    // Neither room's pre-clear reaches the other boss's spot.
    EXPECT_LT(S::IRONSPINE_ROOM_RADIUS, apart);
    EXPECT_LT(S::COUNCIL_ROOM_RADIUS, apart);
}

TEST(DcRunWingTest, CouncilAnchorsHandOverWhenTheChampionFallsFirst)
{
    // The Champion's corpse (his normal-mode raises spent) while Azshir stands:
    // the picker leaves the dead anchor and finishes the same-key sibling before
    // advancing to Thalnos.
    std::vector<DungeonBossInfo> const gy = SmWing("sm-gy", SmRoster());
    std::vector<DungeonBossInfo> cands;
    for (DungeonBossInfo const& b : gy)
        if (b.entry != S::NPC_VISHAS && b.entry != S::NPC_IRONSPINE && b.entry != S::NPC_FALLEN_CHAMPION)
            cands.push_back(b);
    std::optional<DungeonBossInfo> next =
        DcBossOrdering::PickTarget(cands, S::NPC_FALLEN_CHAMPION, S::ORDER_COUNCIL, true);
    ASSERT_TRUE(next.has_value());
    EXPECT_EQ(next->entry, S::NPC_AZSHIR);
}

TEST(DcRunWingTest, CouncilIsListedOnceEvenWithACreatureCredit)
{
    // A database whose council still had a creature credit would derive the
    // Champion on bit 8 itself: the patch removes it first, so there is still one
    // anchor per unit.
    std::vector<DungeonBossInfo> base = SmSpawnIndex();
    base.push_back(Boss(S::NPC_FALLEN_CHAMPION, S::BIT_COUNCIL, 1756.17f, 1345.45f, 19.37f, S::MAP_ID));
    std::vector<DungeonBossInfo> const gy = SmWing("sm-gy", SmRoster(base));
    EXPECT_EQ(std::count_if(gy.begin(), gy.end(),
                            [](DungeonBossInfo const& b) { return b.entry == S::NPC_FALLEN_CHAMPION; }),
              1);
    for (DungeonBossInfo const& b : gy)
        if (b.entry == S::NPC_FALLEN_CHAMPION)
            EXPECT_NEAR(b.x, S::CHAMPION_X, 0.01f) << "the lawn spot, not the stock grave spawn";
}

TEST(DcRunWingTest, LibraryRunsLokseyKellHollisGreyDoan)
{
    std::vector<DungeonBossInfo> const lib = SmWing("sm-lib", SmRoster());
    std::vector<uint32> const want = { S::NPC_LOKSEY, S::NPC_KELL, S::NPC_HOLLIS_GREY, S::NPC_DOAN };
    EXPECT_EQ(Entries(lib), want);
    EXPECT_EQ(PickOrder(lib), want);
    // Reordered, never re-bitted: completion keys on the real bits.
    ASSERT_EQ(lib.size(), 4u);
    EXPECT_EQ(lib[0].encounterIndex, S::BIT_LOKSEY);
    EXPECT_EQ(lib[1].encounterIndex, S::BIT_KELL);
    EXPECT_EQ(lib[2].encounterIndex, S::BIT_HOLLIS_GREY);
    EXPECT_EQ(lib[3].encounterIndex, S::BIT_DOAN);
}

TEST(DcRunWingTest, ArmoryRunsCrellHaldenHerod)
{
    std::vector<DungeonBossInfo> const arm = SmWing("sm-arm", SmRoster());
    std::vector<uint32> const want = { S::NPC_CRELL, S::NPC_HALDEN, S::NPC_HEROD };
    EXPECT_EQ(Entries(arm), want);
    EXPECT_EQ(PickOrder(arm), want);
    // Reordered, never re-bitted: the DBC bits alone would take Herod (4) first.
    ASSERT_EQ(arm.size(), 3u);
    EXPECT_EQ(arm[0].encounterIndex, S::BIT_CRELL);
    EXPECT_EQ(arm[1].encounterIndex, S::BIT_HALDEN);
    EXPECT_EQ(arm[2].encounterIndex, S::BIT_HEROD);
    EXPECT_LT(S::BIT_HEROD, S::BIT_CRELL);
}

// Thorne -> the Last Stand (the Chapel Door objective) -> Whitemane at her vigil.
// The DBC bits alone would take Whitemane (6, the terminal) before Thorne (13):
// the run would end with Thorne alive. Mograine is never on the list (D13).
TEST(DcRunWingTest, CathedralRunsThorneTheLastStandWhitemane)
{
    std::vector<DungeonBossInfo> const cath = SmWing("sm-cath", SmRoster());
    std::vector<uint32> const want = { S::NPC_THORNE, DcRoster::OBJ(S::OBJ_LAST_STAND), S::NPC_WHITEMANE };
    EXPECT_EQ(Entries(cath), want);
    EXPECT_EQ(PickOrder(cath), want);
    ASSERT_EQ(cath.size(), 3u);

    EXPECT_EQ(cath[0].encounterIndex, S::BIT_THORNE);
    EXPECT_EQ(cath[0].kind, DungeonAnchorKind::Boss);

    // The Last Stand: an objective on the landing outside the Chapel Door, carrying
    // event 2, done when slot 5 reads DONE (its credit is a spell, so no bit of its
    // own completes it; a reload with the stand won skips it).
    DungeonBossInfo const& stand = cath[1];
    EXPECT_EQ(stand.kind, DungeonAnchorKind::Objective);
    EXPECT_EQ(stand.eventId, S::EVENT_LAST_STAND);
    EXPECT_EQ(stand.doneBossStateIndex, S::SLOT_LAST_STAND);
    EXPECT_EQ(stand.orderOverride, S::ORDER_LAST_STAND);
    EXPECT_NEAR(stand.x, S::LANDING_X, 0.01f);
    EXPECT_EQ(AnchorDoneByInstanceValues(stand, S::STATE_DONE, 0u), DcAnchorDoneVia::BossState);
    EXPECT_EQ(AnchorDoneByInstanceValues(stand, /*IN_PROGRESS*/ 1u, 0u), DcAnchorDoneVia::None);

    // Whitemane: on her own bit at the vigil on the crossing, not her chamber.
    DungeonBossInfo const& whitemane = cath[2];
    EXPECT_EQ(whitemane.entry, S::NPC_WHITEMANE);
    EXPECT_EQ(whitemane.encounterIndex, S::BIT_WHITEMANE);
    EXPECT_EQ(whitemane.kind, DungeonAnchorKind::Boss);
    EXPECT_NEAR(whitemane.x, S::VIGIL_X, 0.01f);
    EXPECT_NEAR(whitemane.y, S::VIGIL_Y, 0.01f);
    EXPECT_LT(whitemane.x, 1172.0f) << "west of the High Inquisitor's Door";

    for (DungeonBossInfo const& b : SmRoster())
    {
        EXPECT_NE(b.entry, S::NPC_MOGRAINE) << "never pull Mograine";
        EXPECT_NE(b.entry, S::NPC_FAIRBANKS);
    }
}

TEST(DcRunWingTest, CathedralRosterSurvivesAStockFairbanksCredit)
{
    // A database whose encounter 449 still credits Fairbanks would derive him on
    // bit 5: the patch removes him, so the Last Stand objective is the only slot 5
    // anchor and nobody walks to his room.
    std::vector<DungeonBossInfo> base = SmSpawnIndex();
    base.push_back(Boss(S::NPC_FAIRBANKS, S::BIT_LAST_STAND, 1158.86f, 1354.27f, 30.39f, S::MAP_ID));
    std::vector<DungeonBossInfo> const roster = SmRoster(base);
    for (DungeonBossInfo const& b : roster)
        EXPECT_NE(b.entry, S::NPC_FAIRBANKS);
    std::vector<uint32> const want = { S::NPC_THORNE, DcRoster::OBJ(S::OBJ_LAST_STAND), S::NPC_WHITEMANE };
    EXPECT_EQ(Entries(SmWing("sm-cath", roster)), want);
}

TEST(DcRunWingTest, EachScarletSectionEndsOnItsOwnLastBoss)
{
    std::vector<DungeonBossInfo> const roster = SmRoster();
    DungeonWing const& gy = *DungeonWingRegistry::FindWing(Sm(), "sm-gy");
    DungeonWing const& lib = *DungeonWingRegistry::FindWing(Sm(), "sm-lib");
    std::vector<DungeonBossInfo> const gyList = DcRunWing::FilterToWing(roster, gy);
    std::vector<DungeonBossInfo> const libList = DcRunWing::FilterToWing(roster, lib);

    // Thalnos (bit 1) ends section 1; the off-route bosses never do.
    EXPECT_TRUE(DcRunWing::TerminalDone(gy, gyList, 1u << S::BIT_THALNOS, false));
    EXPECT_TRUE(DcRunWing::TerminalDone(gy, gyList, 0u, /*terminalCorpse*/ true));
    EXPECT_FALSE(DcRunWing::TerminalDone(gy, gyList, gy.encounterMask & ~(1u << S::BIT_THALNOS), false));
    // Doan (bit 3) ends section 2.
    EXPECT_TRUE(DcRunWing::TerminalDone(lib, libList, 1u << S::BIT_DOAN, false));
    EXPECT_FALSE(DcRunWing::TerminalDone(lib, libList, lib.encounterMask & ~(1u << S::BIT_DOAN), false));
    // Herod (bit 4) ends section 3; Whitemane (bit 6) section 4. The Last Stand's
    // bit 5 and the off-route Thorne never end the Cathedral.
    DungeonWing const& arm = *DungeonWingRegistry::FindWing(Sm(), "sm-arm");
    DungeonWing const& cath = *DungeonWingRegistry::FindWing(Sm(), "sm-cath");
    std::vector<DungeonBossInfo> const armList = DcRunWing::FilterToWing(roster, arm);
    std::vector<DungeonBossInfo> const cathList = DcRunWing::FilterToWing(roster, cath);
    EXPECT_TRUE(DcRunWing::TerminalDone(arm, armList, 1u << S::BIT_HEROD, false));
    EXPECT_TRUE(DcRunWing::TerminalDone(arm, armList, 0u, /*terminalCorpse*/ true));
    EXPECT_FALSE(DcRunWing::TerminalDone(arm, armList, arm.encounterMask & ~(1u << S::BIT_HEROD), false));
    EXPECT_TRUE(DcRunWing::TerminalDone(cath, cathList, 1u << S::BIT_WHITEMANE, false));
    EXPECT_FALSE(DcRunWing::TerminalDone(cath, cathList, cath.encounterMask & ~(1u << S::BIT_WHITEMANE),
                                         false));
    EXPECT_FALSE(DcRunWing::TerminalDone(arm, armList, 1u << S::BIT_WHITEMANE, false));
    EXPECT_FALSE(DcRunWing::TerminalDone(cath, cathList, 1u << S::BIT_HEROD, false));
    // The other section's end never completes this one.
    EXPECT_FALSE(DcRunWing::TerminalDone(gy, gyList, 1u << S::BIT_DOAN, false));
    EXPECT_FALSE(DcRunWing::TerminalDone(lib, libList, 1u << S::BIT_THALNOS, false));
}

TEST(DcRunWingTest, ScarletMonasteryRegionsNameTheWingThePartyStandsIn)
{
    // DcRunWing's fallback (a bare `.dc on`, a section 3/4 Finder group) reads the
    // map-189 wing regions: every start, boss spot and portal landing is inside its
    // own wing's box.
    struct Case
    {
        SmSpot spot;
        char const* wing;
    };
    Case const cases[] = {
        { { 1688.99f, 1053.48f,  18.68f, "Graveyard start (LFG 18)" }, "sm-gy" },
        { { 1687.57f, 1040.09f,  20.98f, "Graveyard exit trigger" }, "sm-gy" },
        { { 1786.55f, 1124.44f,   7.57f, "Vishas" }, "sm-gy" },
        { { 1796.5f,  1285.5f,   18.8f,  "Ironspine's lawn home" }, "sm-gy" },
        { { 1798.5f,  1348.5f,   18.6f,  "the council's lawn (P1h)" }, "sm-gy" },
        { { 1820.34f, 1416.71f,  -7.92f, "Thalnos's crypt" }, "sm-gy" },
        { { 1807.2f,  1417.8f,   -8.9f,  "portal P1" }, "sm-gy" },
        { {  255.35f, -209.09f,  18.68f, "Library start (LFG 165, P1's landing)" }, "sm-lib" },
        { {  253.6f,  -196.8f,   21.04f, "Library exit trigger" }, "sm-lib" },
        { {  119.94f, -260.87f,  18.63f, "Loksey's alcove" }, "sm-lib" },
        { {  242.8f,  -329.2f,   18.9f,  "Kell" }, "sm-lib" },
        { {  254.8f,  -389.2f,   20.49f, "Hollis Grey" }, "sm-lib" },
        { {  148.32f, -428.69f,  18.49f, "Doan" }, "sm-lib" },
        { {  138.0f,  -429.2f,   18.6f,  "portal P2" }, "sm-lib" },
        { { 1610.83f, -323.43f,  18.67f, "Armory start (P2's landing)" }, "sm-arm" },
        { { 1776.0f,  -390.5f,    8.0f,  "Crell's anvil" }, "sm-arm" },
        { { 1875.0f,  -400.0f,   18.7f,  "Halden" }, "sm-arm" },
        { { 1965.09f, -431.61f,   6.26f, "Herod" }, "sm-arm" },
        { { 1955.0f,  -431.8f,    6.4f,  "portal P3" }, "sm-arm" },
        { {  855.68f, 1321.5f,   18.67f, "Cathedral start (P3's landing)" }, "sm-cath" },
        { {  908.2f,  1399.2f,   19.0f,  "Thorne" }, "sm-cath" },
        { { 1062.0f,  1399.1f,   30.85f, "the Last Stand's landing" }, "sm-cath" },
        { { 1104.8f,  1399.2f,   31.0f,  "the nave hold" }, "sm-cath" },
        { { 1153.87f, 1398.39f,  32.61f, "Mograine" }, "sm-cath" },
        { { 1146.0f,  1398.0f,   32.1f,  "Whitemane's vigil" }, "sm-cath" },
        { { 1202.13f, 1399.07f,  29.09f, "Whitemane's chamber" }, "sm-cath" },
    };
    for (Case const& c : cases)
    {
        char const* region = DcNavPenaltyRegistry::WingRegionAt(S::MAP_ID, c.spot.x, c.spot.y, c.spot.z);
        ASSERT_NE(region, nullptr) << c.spot.what;
        EXPECT_STREQ(region, c.wing) << c.spot.what;
        EXPECT_EQ(DcRunWing::ResolveFallback(Sm(), region), c.wing) << c.spot.what;
    }

    // Regions only: they never tax a route nor read as "inside a fence", for a run
    // in any wing (the wings are disconnected, so there is nothing to fence).
    for (char const* run : { "sm-gy", "sm-lib", "sm-arm", "sm-cath" })
        for (Case const& c : cases)
        {
            EXPECT_FLOAT_EQ(DcNavPenaltyRegistry::PenaltyAt(S::MAP_ID, c.spot.x, c.spot.y, c.spot.z, run), 1.0f)
                << run << " at " << c.spot.what;
            EXPECT_FALSE(DcNavPenaltyRegistry::IsInsideRegion(S::MAP_ID, c.spot.x, c.spot.y, c.spot.z, run))
                << run << " at " << c.spot.what;
        }
    // Outside every wing (no such floor): the default wing.
    EXPECT_EQ(DcNavPenaltyRegistry::WingRegionAt(S::MAP_ID, 0.0f, 0.0f, 0.0f), nullptr);
    EXPECT_EQ(DcRunWing::ResolveFallback(Sm(), nullptr), "sm-gy");
}

// ---- Gnomeregan (map 90): two Finder sections and the full clear --------------

namespace
{
    namespace G = DcGnomeregan;

    // What BossSpawnIndex yields for 90 on the reworked server (WP-H's credits:
    // 379 -> Techbot 301105, 1107 -> the Alert System 301110), in DBC-bit order,
    // at the S0 spawns: Fallout at area C, Pummeler in the glass window.
    std::vector<DungeonBossInfo> GnomerSpawnIndex()
    {
        return {
            Boss(G::NPC_ALERT_SYSTEM, G::SLOT_ALERT_SYSTEM, -756.67f, 224.55f, -273.08f, G::MAP_ID),
            Boss(G::NPC_FALLOUT,      G::SLOT_FALLOUT,      -391.0f,  132.0f,  -209.1f,  G::MAP_ID),
            Boss(G::NPC_TECHBOT,      G::SLOT_TECHBOT,      -519.92f, -107.67f, -155.87f, G::MAP_ID),
            Boss(G::NPC_ELECTRO,      G::SLOT_ELECTRO,      -552.05f, 502.90f, -216.73f, G::MAP_ID),
            Boss(G::NPC_PUMMELER,     G::SLOT_PUMMELER,     G::PUMMELER_X, G::PUMMELER_Y, G::PUMMELER_Z, G::MAP_ID),
            Boss(G::NPC_THERMAPLUGG,  G::SLOT_THERMAPLUGG,  -531.32f, 670.16f, -325.18f, G::MAP_ID),
        };
    }

    std::vector<DungeonBossInfo> GnomerRoster()
    {
        return BossRosterRegistry::Apply(G::MAP_ID, DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL),
                                         GnomerSpawnIndex());
    }

    DungeonWingLayout const& Gnomer()
    {
        DungeonWingLayout const* layout = DungeonWingRegistry::Get(G::MAP_ID);
        EXPECT_NE(layout, nullptr);
        return *layout;
    }

    std::vector<DungeonBossInfo> GnomerWing(char const* token)
    {
        DungeonWing const* wing = DungeonWingRegistry::FindWing(Gnomer(), token);
        EXPECT_NE(wing, nullptr) << token;
        return wing ? DcRunWing::FilterToWing(GnomerRoster(), *wing) : std::vector<DungeonBossInfo>{};
    }

    // The run order: the picker from a fresh start, each anchor finished as it
    // is taken (a boss's bit set; an objective struck off, as its instance data
    // would read done).
    std::vector<uint32> GnomerOrder(std::vector<DungeonBossInfo> list)
    {
        std::vector<uint32> order;
        uint32 sticky = 0;
        uint32 stickyKey = 0;
        bool haveSticky = false;
        for (int guard = 0; guard < 16 && !list.empty(); ++guard)
        {
            std::optional<DungeonBossInfo> pick = DcBossOrdering::PickTarget(list, sticky, stickyKey, haveSticky);
            if (!pick)
                break;
            order.push_back(pick->entry);
            sticky = pick->entry;
            stickyKey = BossOrderKey(*pick);
            haveSticky = true;
            list.erase(std::remove_if(list.begin(), list.end(),
                                      [&](DungeonBossInfo const& b) { return b.entry == pick->entry; }),
                       list.end());
        }
        return order;
    }
}

TEST(DcRunWingTest, GnomereganIsAnExplicitSectionLayoutWithAWholeDungeonDefault)
{
    DungeonWingLayout const& layout = Gnomer();
    EXPECT_TRUE(layout.isolated);
    EXPECT_EQ(layout.select, WingSelect::Explicit);
    EXPECT_EQ(layout.defaultWing, "gnomer");
    ASSERT_EQ(layout.wings.size(), 3u);
    EXPECT_EQ(layout.wings.back().token, "gnomer");   // last, so WingOf names the section

    DungeonWing const* s1 = DungeonWingRegistry::FindWing(layout, "gnomer-s1");
    DungeonWing const* s2 = DungeonWingRegistry::FindWing(layout, "gnomer-s2");
    DungeonWing const* whole = DungeonWingRegistry::FindWing(layout, "gnomer");
    ASSERT_NE(s1, nullptr);
    ASSERT_NE(s2, nullptr);
    ASSERT_NE(whole, nullptr);
    EXPECT_EQ(s1->lfgDungeonId, 14u);
    EXPECT_EQ(s1->lfgHeroicDungeonId, 321u);
    EXPECT_EQ(s1->terminalBossEntry, G::NPC_ELECTRO);
    EXPECT_EQ(s1->encounterMask, 0x0Eu);              // bits 1, 2, 3
    EXPECT_EQ(s2->lfgDungeonId, 320u);
    EXPECT_EQ(s2->lfgHeroicDungeonId, 322u);
    EXPECT_EQ(s2->terminalBossEntry, G::NPC_THERMAPLUGG);
    EXPECT_EQ(s2->encounterMask, 0x31u);              // bits 0, 4, 5
    EXPECT_EQ(s1->encounterMask & s2->encounterMask, 0u);
    EXPECT_EQ(s1->encounterMask | s2->encounterMask, 0x3Fu);   // the six encounters; slot 6 has no bit
    EXPECT_EQ(whole->lfgDungeonId, 0u);
    EXPECT_EQ(whole->terminalBossEntry, 0u);
    EXPECT_EQ(whole->encounterMask, 0u);

    // Labels name the section; the door objective is the full clear's alone.
    EXPECT_EQ(DungeonWingRegistry::WingOf(G::MAP_ID, G::NPC_TECHBOT)->token, "gnomer-s1");
    EXPECT_EQ(DungeonWingRegistry::WingOf(G::MAP_ID, G::NPC_ALERT_SYSTEM)->token, "gnomer-s2");
    EXPECT_EQ(DungeonWingRegistry::WingOf(G::MAP_ID, DcRoster::OBJ(G::OBJ_WORKSHOP_DOOR))->token, "gnomer");
    // The cut and the stock units are no wing's boss.
    EXPECT_EQ(DungeonWingRegistry::WingOf(G::MAP_ID, G::NPC_GRUBBIS), nullptr);
    EXPECT_EQ(DungeonWingRegistry::WingOf(G::MAP_ID, G::NPC_STOCK_ALERT), nullptr);
}

// The queue-fill latches the LFG dungeon's section, the same rule the instance
// uses for DATA_SECTION (GnomereganRework.h SectionOfLfgDungeon).
TEST(DcRunWingTest, GnomereganLfgDungeonPicksTheSection)
{
    for (uint32 lfg : { 14u, 321u, 320u, 322u })
    {
        DungeonWing const* wing = DungeonWingRegistry::WingForLfgDungeon(G::MAP_ID, lfg);
        ASSERT_NE(wing, nullptr) << lfg;
        EXPECT_EQ(wing->token, G::SectionOfLfgDungeon(lfg) == 1 ? "gnomer-s1" : "gnomer-s2") << lfg;
    }
    EXPECT_EQ(G::SectionOfLfgDungeon(14), 1u);
    EXPECT_EQ(G::SectionOfLfgDungeon(321), 1u);
    EXPECT_EQ(G::SectionOfLfgDungeon(320), 2u);
    EXPECT_EQ(G::SectionOfLfgDungeon(322), 2u);
    EXPECT_EQ(G::SectionOfLfgDungeon(0), 0u);
    EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(G::MAP_ID, 0), nullptr);
    EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(G::MAP_ID, 26), nullptr);   // Maraudon's
}

TEST(DcRunWingTest, GnomereganSectionOneRunsTechbotFalloutElectrocutioner)
{
    std::vector<uint32> const want = { G::NPC_TECHBOT, G::NPC_FALLOUT, G::NPC_ELECTRO };
    EXPECT_EQ(GnomerOrder(GnomerWing("gnomer-s1")), want);
}

TEST(DcRunWingTest, GnomereganSectionTwoRunsTheAlertSystemPummelerThermaplugg)
{
    std::vector<DungeonBossInfo> const s2 = GnomerWing("gnomer-s2");
    std::vector<uint32> const want = { G::NPC_ALERT_SYSTEM, G::NPC_PUMMELER, G::NPC_THERMAPLUGG };
    EXPECT_EQ(GnomerOrder(s2), want);
    // Section 2 never clicks the Workshop Door: the Alert System's death opens it.
    for (DungeonBossInfo const& b : s2)
        EXPECT_NE(b.kind, DungeonAnchorKind::Objective) << b.name;
}

// The full clear: section 1, then the Workshop Door from the inside (the detour
// objective shares the Alert System's key and goes first), the Alert System,
// Pummeler, Thermaplugg.
TEST(DcRunWingTest, GnomereganFullClearTakesTheAlertDetourThroughTheDoor)
{
    std::vector<uint32> const want = { G::NPC_TECHBOT, G::NPC_FALLOUT, G::NPC_ELECTRO,
                                       DcRoster::OBJ(G::OBJ_WORKSHOP_DOOR), G::NPC_ALERT_SYSTEM,
                                       G::NPC_PUMMELER, G::NPC_THERMAPLUGG };
    EXPECT_EQ(GnomerOrder(GnomerWing("gnomer")), want);
    // Nothing the roster holds is left out of the whole dungeon.
    EXPECT_EQ(GnomerWing("gnomer").size(), GnomerRoster().size());
}

TEST(DcRunWingTest, EachGnomereganSectionEndsOnItsOwnLastBoss)
{
    DungeonWing const& s1 = *DungeonWingRegistry::FindWing(Gnomer(), "gnomer-s1");
    DungeonWing const& s2 = *DungeonWingRegistry::FindWing(Gnomer(), "gnomer-s2");
    DungeonWing const& whole = *DungeonWingRegistry::FindWing(Gnomer(), "gnomer");
    std::vector<DungeonBossInfo> const l1 = GnomerWing("gnomer-s1");
    std::vector<DungeonBossInfo> const l2 = GnomerWing("gnomer-s2");
    std::vector<DungeonBossInfo> const all = GnomerWing("gnomer");
    EXPECT_TRUE(DcRunWing::TerminalDone(s1, l1, 1u << G::SLOT_ELECTRO, false));
    EXPECT_FALSE(DcRunWing::TerminalDone(s1, l1, s1.encounterMask & ~(1u << G::SLOT_ELECTRO), false));
    EXPECT_TRUE(DcRunWing::TerminalDone(s2, l2, 1u << G::SLOT_THERMAPLUGG, false));
    EXPECT_FALSE(DcRunWing::TerminalDone(s2, l2, s2.encounterMask & ~(1u << G::SLOT_THERMAPLUGG), false));
    // The other section's end never completes this one; the whole dungeon has no
    // terminal boss (it ends when its list is clear, Thermaplugg last).
    EXPECT_FALSE(DcRunWing::TerminalDone(s1, l1, 1u << G::SLOT_THERMAPLUGG, false));
    EXPECT_FALSE(DcRunWing::TerminalDone(s2, l2, 1u << G::SLOT_ELECTRO, false));
    EXPECT_FALSE(DcRunWing::TerminalDone(whole, all, 1u << G::SLOT_ELECTRO, false));
}

// DcRunWing's fallback (no test row, no LFG latch): a party on the Train Depot
// side runs section 2 (the door behind it is sealed); anywhere else, the whole
// dungeon. The region never taxes a route or reads as a fence for any run.
TEST(DcRunWingTest, GnomereganDepotSideFallsBackToSectionTwo)
{
    struct Spot
    {
        float x, y, z;
        char const* what;
        char const* region;
    };
    Spot const spots[] = {
        { -736.51f, 2.71f, -249.99f, "the Depot landing (Finder 320)", "gnomer-s2" },
        { -753.0f, -4.04f, -252.22f, "the Workshop NPC", "gnomer-s2" },
        { -762.0f, 55.0f, -257.0f, "the Depot pack of four", "gnomer-s2" },
        { -810.8f, 141.2f, -268.6f, "the walk down to the hall (y 141)", "gnomer-s2" },
        { -329.10f, -3.21f, -152.85f, "the entrance (area trigger 324)", nullptr },
        { -519.92f, -107.67f, -155.87f, "Techbot", nullptr },
        { -391.0f, 132.0f, -209.1f, "Fallout at C", nullptr },
        { -552.05f, 502.90f, -216.73f, "Electrocutioner", nullptr },
        { G::DOOR_INSIDE_X, G::DOOR_INSIDE_Y, G::DOOR_INSIDE_Z, "the Workshop Door's inside", nullptr },
        { -756.67f, 224.55f, -273.08f, "the Alert System's hall", nullptr },
        { -814.7f, 172.7f, -273.0f, "pack C in the hall's far arm", nullptr },
        { G::PUMMELER_FIGHT_X, G::PUMMELER_FIGHT_Y, G::PUMMELER_FIGHT_Z, "Pummeler's pocket", nullptr },
        { -531.32f, 670.16f, -325.18f, "Thermaplugg", nullptr },
        { -761.0f, 406.0f, -272.3f, "the junction", nullptr },
    };
    for (Spot const& s : spots)
    {
        char const* region = DcNavPenaltyRegistry::WingRegionAt(G::MAP_ID, s.x, s.y, s.z);
        if (s.region)
        {
            ASSERT_NE(region, nullptr) << s.what;
            EXPECT_STREQ(region, s.region) << s.what;
        }
        else
            EXPECT_EQ(region, nullptr) << s.what;
        EXPECT_EQ(DcRunWing::ResolveFallback(Gnomer(), region), s.region ? s.region : "gnomer") << s.what;
        for (char const* run : { "", "gnomer", "gnomer-s1", "gnomer-s2" })
        {
            EXPECT_FLOAT_EQ(DcNavPenaltyRegistry::PenaltyAt(G::MAP_ID, s.x, s.y, s.z, run), 1.0f)
                << run << " at " << s.what;
            EXPECT_FALSE(DcNavPenaltyRegistry::IsInsideRegion(G::MAP_ID, s.x, s.y, s.z, run))
                << run << " at " << s.what;
        }
    }
}

// ---- Uldaman (map 70): three Finder sections and the full clear ----------------

namespace
{
    namespace U = DcUldaman;

    // What BossSpawnIndex yields for 70 on the reworked server (WP-H: 1114 adds
    // the Sentinel at bit 3; the Keepers' 1115 is a spell credit, never listed),
    // in DBC-bit order, at the live spawns.
    std::vector<DungeonBossInfo> UldamanSpawnIndex()
    {
        return {
            Boss(U::NPC_REVELOSH,     U::SLOT_REVELOSH,     -225.60f, 161.22f, -44.55f, U::MAP_ID),
            Boss(U::NPC_BAELOG,       U::SLOT_LOST_DWARVES, -353.01f, 117.19f, -44.37f, U::MAP_ID),
            Boss(U::NPC_IRONAYA,      U::SLOT_IRONAYA,      U::IRONAYA_X, U::IRONAYA_Y, U::IRONAYA_Z, U::MAP_ID),
            Boss(U::NPC_SENTINEL,     U::SLOT_SENTINEL,     U::SENTINEL_X, U::SENTINEL_Y, U::SENTINEL_Z, U::MAP_ID),
            Boss(U::NPC_STONE_KEEPER, U::SLOT_STONE_KEEPER, U::STONE_KEEPER_X, U::STONE_KEEPER_Y, U::STONE_KEEPER_Z,
                 U::MAP_ID),
            Boss(U::NPC_GALGANN,      U::SLOT_GALGANN,      U::GALGANN_X, U::GALGANN_Y, U::GALGANN_Z, U::MAP_ID),
            Boss(U::NPC_GRIMLOK,      U::SLOT_GRIMLOK,      U::GRIMLOK_X, U::GRIMLOK_Y, U::GRIMLOK_Z, U::MAP_ID),
            Boss(U::NPC_ARCHAEDAS,    U::SLOT_ARCHAEDAS,    U::ARCHAEDAS_X, U::ARCHAEDAS_Y, U::ARCHAEDAS_Z, U::MAP_ID),
        };
    }

    std::vector<DungeonBossInfo> UldamanRoster(DcDiffKey key = DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL))
    {
        return BossRosterRegistry::Apply(U::MAP_ID, key, UldamanSpawnIndex());
    }

    DungeonWingLayout const& Uldaman()
    {
        DungeonWingLayout const* layout = DungeonWingRegistry::Get(U::MAP_ID);
        EXPECT_NE(layout, nullptr);
        return *layout;
    }

    std::vector<DungeonBossInfo> UldamanWing(char const* token,
                                             DcDiffKey key = DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL))
    {
        DungeonWing const* wing = DungeonWingRegistry::FindWing(Uldaman(), token);
        EXPECT_NE(wing, nullptr) << token;
        return wing ? DcRunWing::FilterToWing(UldamanRoster(key), *wing) : std::vector<DungeonBossInfo>{};
    }
}

TEST(DcRunWingTest, UldamanIsAnExplicitSectionLayoutWithAWholeDungeonDefault)
{
    DungeonWingLayout const& layout = Uldaman();
    EXPECT_TRUE(layout.isolated);
    EXPECT_EQ(layout.select, WingSelect::Explicit);
    EXPECT_EQ(layout.defaultWing, "uldaman");
    ASSERT_EQ(layout.wings.size(), 4u);
    EXPECT_EQ(layout.wings.back().token, "uldaman");   // last, so WingOf names the section

    DungeonWing const* s1 = DungeonWingRegistry::FindWing(layout, "uldaman-s1");
    DungeonWing const* s2 = DungeonWingRegistry::FindWing(layout, "uldaman-s2");
    DungeonWing const* s3 = DungeonWingRegistry::FindWing(layout, "uldaman-s3");
    DungeonWing const* whole = DungeonWingRegistry::FindWing(layout, "uldaman");
    ASSERT_NE(s1, nullptr);
    ASSERT_NE(s2, nullptr);
    ASSERT_NE(s3, nullptr);
    ASSERT_NE(whole, nullptr);
    EXPECT_EQ(s1->lfgDungeonId, 22u);
    EXPECT_EQ(s1->lfgHeroicDungeonId, 325u);
    EXPECT_EQ(s1->terminalBossEntry, U::NPC_IRONAYA);
    EXPECT_EQ(s1->encounterMask, 0x007u);              // bits 0, 1, 2
    EXPECT_EQ(s2->lfgDungeonId, 323u);
    EXPECT_EQ(s2->lfgHeroicDungeonId, 326u);
    EXPECT_EQ(s2->terminalBossEntry, U::NPC_GRIMLOK);
    EXPECT_EQ(s2->encounterMask, 0x078u);              // bits 3, 4, 5, 6
    EXPECT_EQ(s3->lfgDungeonId, 324u);
    EXPECT_EQ(s3->lfgHeroicDungeonId, 327u);
    EXPECT_EQ(s3->terminalBossEntry, U::NPC_ARCHAEDAS);
    EXPECT_EQ(s3->encounterMask, 0x180u);              // bits 7 (Archaedas), 8 (the Keepers' spell credit)
    EXPECT_EQ(s1->encounterMask & s2->encounterMask, 0u);
    EXPECT_EQ(s2->encounterMask & s3->encounterMask, 0u);
    EXPECT_EQ(s1->encounterMask & s3->encounterMask, 0u);
    EXPECT_EQ(s1->encounterMask | s2->encounterMask | s3->encounterMask, 0x1FFu);   // nine; slot 9 has no bit
    EXPECT_EQ(whole->lfgDungeonId, 0u);
    EXPECT_EQ(whole->terminalBossEntry, 0u);
    EXPECT_EQ(whole->encounterMask, 0u);

    // Labels name the section.
    EXPECT_EQ(DungeonWingRegistry::WingOf(U::MAP_ID, U::NPC_REVELOSH)->token, "uldaman-s1");
    EXPECT_EQ(DungeonWingRegistry::WingOf(U::MAP_ID, DcRoster::OBJ(U::OBJ_LOST_DWARVES))->token, "uldaman-s1");
    EXPECT_EQ(DungeonWingRegistry::WingOf(U::MAP_ID, U::NPC_SENTINEL)->token, "uldaman-s2");
    EXPECT_EQ(DungeonWingRegistry::WingOf(U::MAP_ID, U::NPC_GRIMLOK)->token, "uldaman-s2");
    EXPECT_EQ(DungeonWingRegistry::WingOf(U::MAP_ID, DcRoster::OBJ(U::OBJ_KEEPERS_ALTAR))->token, "uldaman-s3");
    EXPECT_EQ(DungeonWingRegistry::WingOf(U::MAP_ID, U::NPC_ARCHAEDAS)->token, "uldaman-s3");
    // Eric and Olaf share Baelog's credit: no wing's boss.
    EXPECT_EQ(DungeonWingRegistry::WingOf(U::MAP_ID, U::NPC_ERIC), nullptr);
    EXPECT_EQ(DungeonWingRegistry::WingOf(U::MAP_ID, U::NPC_OLAF), nullptr);
}

// The queue-fill latches the LFG dungeon's section, the same rule the instance
// uses for DATA_SECTION (UldamanRework.h SectionOfLfgDungeon).
TEST(DcRunWingTest, UldamanLfgDungeonPicksTheSection)
{
    char const* const tokens[] = { "", "uldaman-s1", "uldaman-s2", "uldaman-s3" };
    for (uint32 lfg : { 22u, 325u, 323u, 326u, 324u, 327u })
    {
        DungeonWing const* wing = DungeonWingRegistry::WingForLfgDungeon(U::MAP_ID, lfg);
        ASSERT_NE(wing, nullptr) << lfg;
        uint32 const section = U::SectionOfLfgDungeon(lfg);
        ASSERT_GE(section, 1u) << lfg;
        EXPECT_EQ(wing->token, tokens[section]) << lfg;
    }
    EXPECT_EQ(U::SectionOfLfgDungeon(22), 1u);
    EXPECT_EQ(U::SectionOfLfgDungeon(326), 2u);
    EXPECT_EQ(U::SectionOfLfgDungeon(327), 3u);
    EXPECT_EQ(U::SectionOfLfgDungeon(0), 0u);
    EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(U::MAP_ID, 0), nullptr);
    EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(U::MAP_ID, 14), nullptr);   // Gnomeregan's
}

TEST(DcRunWingTest, UldamanSectionOneRunsReveloshTheDwarvesIronaya)
{
    std::vector<uint32> const want = { U::NPC_REVELOSH, DcRoster::OBJ(U::OBJ_LOST_DWARVES), U::NPC_BAELOG,
                                       U::NPC_IRONAYA };
    EXPECT_EQ(GnomerOrder(UldamanWing("uldaman-s1")), want);
}

TEST(DcRunWingTest, UldamanSectionTwoRunsTheSentinelTheKeeperGalgannGrimlok)
{
    std::vector<uint32> const want = { U::NPC_SENTINEL, U::NPC_STONE_KEEPER, U::NPC_GALGANN, U::NPC_GRIMLOK };
    EXPECT_EQ(GnomerOrder(UldamanWing("uldaman-s2")), want);
    for (DungeonBossInfo const& b : UldamanWing("uldaman-s2"))
        EXPECT_NE(b.kind, DungeonAnchorKind::Objective) << b.name;
}

TEST(DcRunWingTest, UldamanSectionThreeRunsBothAltarsThenArchaedas)
{
    std::vector<uint32> const want = { DcRoster::OBJ(U::OBJ_KEEPERS_ALTAR), DcRoster::OBJ(U::OBJ_ARCH_ALTAR),
                                       U::NPC_ARCHAEDAS };
    EXPECT_EQ(GnomerOrder(UldamanWing("uldaman-s3")), want);
}

// The full clear: section 1, then the Sentinel by the front route (Ironaya ->
// Sentinel -> Ancient Stone Keeper), section 2, section 3. Heroic runs the same
// list (the patch is difficulty-agnostic).
TEST(DcRunWingTest, UldamanFullClearRunsAllNineWithTheSentinelAfterIronaya)
{
    std::vector<uint32> const want = {
        U::NPC_REVELOSH, DcRoster::OBJ(U::OBJ_LOST_DWARVES), U::NPC_BAELOG, U::NPC_IRONAYA, U::NPC_SENTINEL,
        U::NPC_STONE_KEEPER, U::NPC_GALGANN, U::NPC_GRIMLOK, DcRoster::OBJ(U::OBJ_KEEPERS_ALTAR),
        DcRoster::OBJ(U::OBJ_ARCH_ALTAR), U::NPC_ARCHAEDAS };
    EXPECT_EQ(GnomerOrder(UldamanWing("uldaman")), want);
    EXPECT_EQ(GnomerOrder(UldamanWing("uldaman", DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_HEROIC))), want);
    // Nothing the roster holds is left out of the whole dungeon.
    EXPECT_EQ(UldamanWing("uldaman").size(), UldamanRoster().size());
}

TEST(DcRunWingTest, EachUldamanSectionEndsOnItsOwnLastBoss)
{
    DungeonWing const& s1 = *DungeonWingRegistry::FindWing(Uldaman(), "uldaman-s1");
    DungeonWing const& s2 = *DungeonWingRegistry::FindWing(Uldaman(), "uldaman-s2");
    DungeonWing const& s3 = *DungeonWingRegistry::FindWing(Uldaman(), "uldaman-s3");
    DungeonWing const& whole = *DungeonWingRegistry::FindWing(Uldaman(), "uldaman");
    std::vector<DungeonBossInfo> const l1 = UldamanWing("uldaman-s1");
    std::vector<DungeonBossInfo> const l2 = UldamanWing("uldaman-s2");
    std::vector<DungeonBossInfo> const l3 = UldamanWing("uldaman-s3");
    std::vector<DungeonBossInfo> const all = UldamanWing("uldaman");
    EXPECT_TRUE(DcRunWing::TerminalDone(s1, l1, 1u << U::SLOT_IRONAYA, false));
    EXPECT_FALSE(DcRunWing::TerminalDone(s1, l1, s1.encounterMask & ~(1u << U::SLOT_IRONAYA), false));
    EXPECT_TRUE(DcRunWing::TerminalDone(s2, l2, 1u << U::SLOT_GRIMLOK, false));
    EXPECT_FALSE(DcRunWing::TerminalDone(s2, l2, s2.encounterMask & ~(1u << U::SLOT_GRIMLOK), false));
    EXPECT_TRUE(DcRunWing::TerminalDone(s3, l3, 1u << U::SLOT_ARCHAEDAS, false));
    EXPECT_FALSE(DcRunWing::TerminalDone(s3, l3, 1u << U::SLOT_KEEPERS, false));   // the trial alone
    // Another section's end never completes this one; the whole dungeon has no
    // terminal boss (it ends when its list is clear, Archaedas last).
    EXPECT_FALSE(DcRunWing::TerminalDone(s1, l1, 1u << U::SLOT_GRIMLOK, false));
    EXPECT_FALSE(DcRunWing::TerminalDone(s2, l2, 1u << U::SLOT_IRONAYA, false));
    EXPECT_FALSE(DcRunWing::TerminalDone(whole, all, 1u << U::SLOT_IRONAYA, false));
    EXPECT_FALSE(DcRunWing::TerminalDone(whole, all, 1u << U::SLOT_ARCHAEDAS, false));
}

// No wing region on this map: every start reaches every boss (the doors between
// the sections are open from the load on), so with no row and no LFG latch a run
// is the whole dungeon wherever the party stands.
TEST(DcRunWingTest, UldamanFallsBackToTheWholeDungeonEverywhere)
{
    struct Spot
    {
        float x, y, z;
    };
    for (Spot const& s : { Spot{ U::ENTRANCE_X, U::ENTRANCE_Y, U::ENTRANCE_Z },
                           Spot{ U::S2_START_X, U::S2_START_Y, U::S2_START_Z },
                           Spot{ U::S3_START_X, U::S3_START_Y, U::S3_START_Z },
                           Spot{ U::ARCHAEDAS_X, U::ARCHAEDAS_Y, U::ARCHAEDAS_Z } })
    {
        char const* region = DcNavPenaltyRegistry::WingRegionAt(U::MAP_ID, s.x, s.y, s.z);
        EXPECT_EQ(region, nullptr) << s.x;
        EXPECT_EQ(DcRunWing::ResolveFallback(Uldaman(), region), "uldaman") << s.x;
    }
}

// ---- Wailing Caverns (map 43): two Finder sections and the full clear ----------

namespace
{
    namespace W = DcWailingCaverns;

    // What BossSpawnIndex yields for 43: the seven spawned bosses on their DBC
    // bits, at their spawns (the rare and Mutanus are added by the patch).
    std::vector<DungeonBossInfo> WcSpawnIndex()
    {
        return {
            Boss(W::NPC_ANACONDRA, W::SLOT_ANACONDRA, W::ANACONDRA_SPAWN.x, W::ANACONDRA_SPAWN.y,
                 W::ANACONDRA_SPAWN.z, W::MAP_ID),
            Boss(W::NPC_COBRAHN, W::SLOT_COBRAHN, W::COBRAHN_SPAWN.x, W::COBRAHN_SPAWN.y, W::COBRAHN_SPAWN.z,
                 W::MAP_ID),
            Boss(W::NPC_KRESH, W::SLOT_KRESH, W::KRESH_SPAWN.x, W::KRESH_SPAWN.y, W::KRESH_SPAWN.z, W::MAP_ID),
            Boss(W::NPC_PYTHAS, W::SLOT_PYTHAS, W::PYTHAS_SPAWN.x, W::PYTHAS_SPAWN.y, W::PYTHAS_SPAWN.z, W::MAP_ID),
            Boss(W::NPC_SKUM, W::SLOT_SKUM, W::SKUM_SPAWN.x, W::SKUM_SPAWN.y, W::SKUM_SPAWN.z, W::MAP_ID),
            Boss(W::NPC_SERPENTIS, W::SLOT_SERPENTIS, W::SERPENTIS_SPAWN.x, W::SERPENTIS_SPAWN.y,
                 W::SERPENTIS_SPAWN.z, W::MAP_ID),
            Boss(W::NPC_VERDAN, W::SLOT_VERDAN, W::VERDAN_SPAWN.x, W::VERDAN_SPAWN.y, W::VERDAN_SPAWN.z, W::MAP_ID),
        };
    }

    std::vector<DungeonBossInfo> WcRoster(DcDiffKey key = DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL))
    {
        return BossRosterRegistry::Apply(W::MAP_ID, key, WcSpawnIndex());
    }

    DungeonWingLayout const& Wc()
    {
        DungeonWingLayout const* layout = DungeonWingRegistry::Get(W::MAP_ID);
        EXPECT_NE(layout, nullptr);
        return *layout;
    }

    std::vector<DungeonBossInfo> WcWing(char const* token,
                                        DcDiffKey key = DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL))
    {
        DungeonWing const* wing = DungeonWingRegistry::FindWing(Wc(), token);
        EXPECT_NE(wing, nullptr) << token;
        return wing ? DcRunWing::FilterToWing(WcRoster(key), *wing) : std::vector<DungeonBossInfo>{};
    }
}

TEST(DcRunWingTest, WailingCavernsIsAnExplicitSectionLayoutWithAWholeDungeonDefault)
{
    DungeonWingLayout const& layout = Wc();
    EXPECT_TRUE(layout.isolated);
    EXPECT_EQ(layout.select, WingSelect::Explicit);
    EXPECT_EQ(layout.defaultWing, "wc");
    ASSERT_EQ(layout.wings.size(), 3u);
    EXPECT_EQ(layout.wings.back().token, "wc");   // last, so WingOf names the section

    DungeonWing const* s1 = DungeonWingRegistry::FindWing(layout, "wc-s1");
    DungeonWing const* s2 = DungeonWingRegistry::FindWing(layout, "wc-s2");
    DungeonWing const* whole = DungeonWingRegistry::FindWing(layout, "wc");
    ASSERT_NE(s1, nullptr);
    ASSERT_NE(s2, nullptr);
    ASSERT_NE(whole, nullptr);
    EXPECT_EQ(s1->lfgDungeonId, 1u);
    EXPECT_EQ(s1->lfgHeroicDungeonId, 333u);
    EXPECT_EQ(s1->terminalBossEntry, W::NPC_COBRAHN);
    EXPECT_EQ(s1->encounterMask, 0x07u);              // bits 0-2: Anacondra, Cobrahn, Kresh
    EXPECT_EQ(s2->lfgDungeonId, 332u);
    EXPECT_EQ(s2->lfgHeroicDungeonId, 334u);
    EXPECT_EQ(s2->terminalBossEntry, W::NPC_VERDAN);
    EXPECT_EQ(s2->encounterMask, 0x78u);              // bits 3-6: Pythas, Skum, Serpentis, Verdan
    EXPECT_EQ(s1->encounterMask & s2->encounterMask, 0u);
    EXPECT_EQ(whole->lfgDungeonId, 0u);
    EXPECT_EQ(whole->lfgHeroicDungeonId, 0u);
    EXPECT_EQ(whole->terminalBossEntry, W::NPC_MUTANUS);
    EXPECT_EQ(whole->encounterMask, 0xFFu);           // the two sections and Mutanus's bit 7
    EXPECT_EQ(whole->encounterMask, s1->encounterMask | s2->encounterMask | (1u << W::BIT_MUTANUS));

    // Labels name the section; the shaft and Mutanus are the full clear's alone.
    EXPECT_EQ(DungeonWingRegistry::WingOf(W::MAP_ID, W::NPC_KRESH)->token, "wc-s1");
    EXPECT_EQ(DungeonWingRegistry::WingOf(W::MAP_ID, W::NPC_FAERIE_DRAGON)->token, "wc-s2");
    EXPECT_EQ(DungeonWingRegistry::WingOf(W::MAP_ID, DcRoster::OBJ(W::OBJ_DROP))->token, "wc-s2");
    EXPECT_EQ(DungeonWingRegistry::WingOf(W::MAP_ID, DcRoster::OBJ(W::OBJ_SHAFT))->token, "wc");
    EXPECT_EQ(DungeonWingRegistry::WingOf(W::MAP_ID, W::NPC_MUTANUS)->token, "wc");
    // The awakening's NPCs and the Fragment are no wing's boss.
    for (uint32 entry : { W::NPC_DISCIPLE, W::NPC_NARALEX, W::NPC_FRAGMENT, DcRoster::OBJ(W::OBJ_ESCORT_RETIRED) })
        EXPECT_EQ(DungeonWingRegistry::WingOf(W::MAP_ID, entry), nullptr) << entry;
}

// The queue-fill latches the LFG dungeon's section, normal or heroic.
TEST(DcRunWingTest, WailingCavernsLfgDungeonPicksTheSection)
{
    for (uint32 lfg : { 1u, 333u, 332u, 334u })
    {
        DungeonWing const* wing = DungeonWingRegistry::WingForLfgDungeon(W::MAP_ID, lfg);
        ASSERT_NE(wing, nullptr) << lfg;
        EXPECT_EQ(wing->token, W::SectionOfLfgDungeon(lfg) == 1 ? "wc-s1" : "wc-s2") << lfg;
    }
    EXPECT_EQ(W::SectionOfLfgDungeon(0), 0u);
    EXPECT_EQ(W::SectionOfLfgDungeon(14), 0u);   // Gnomeregan's
    EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(W::MAP_ID, 0), nullptr);
    EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(W::MAP_ID, 14), nullptr);
}

TEST(DcRunWingTest, WailingCavernsSectionOneRunsAnacondraKreshCobrahn)
{
    std::vector<uint32> const want = { W::NPC_ANACONDRA, W::NPC_KRESH, W::NPC_COBRAHN };
    EXPECT_EQ(GnomerOrder(WcWing("wc-s1")), want);
    // Section 1 never walks to the Disciple: no objective, no Mutanus.
    for (DungeonBossInfo const& b : WcWing("wc-s1"))
        EXPECT_EQ(b.kind, DungeonAnchorKind::Boss) << b.name;
}

TEST(DcRunWingTest, WailingCavernsSectionTwoRunsTheRarePythasSkumTheDropSerpentisVerdan)
{
    std::vector<uint32> const want = { W::NPC_FAERIE_DRAGON, W::NPC_PYTHAS, W::NPC_SKUM, DcRoster::OBJ(W::OBJ_DROP),
                                       W::NPC_SERPENTIS, W::NPC_VERDAN };
    EXPECT_EQ(GnomerOrder(WcWing("wc-s2")), want);
    // Section 2 ends on Verdan: no shaft, no Mutanus.
    for (DungeonBossInfo const& b : WcWing("wc-s2"))
    {
        EXPECT_NE(b.entry, DcRoster::OBJ(W::OBJ_SHAFT)) << b.name;
        EXPECT_NE(b.entry, W::NPC_MUTANUS) << b.name;
    }
}

// The full clear: section 1, section 2, the shaft, Mutanus. Heroic keeps the
// normal entries and bits (1156-1163 copy them), so the order is the same.
TEST(DcRunWingTest, WailingCavernsFullClearEndsOnMutanusAfterTheShaft)
{
    std::vector<uint32> const want = { W::NPC_ANACONDRA, W::NPC_KRESH, W::NPC_COBRAHN, W::NPC_FAERIE_DRAGON,
                                       W::NPC_PYTHAS, W::NPC_SKUM, DcRoster::OBJ(W::OBJ_DROP), W::NPC_SERPENTIS,
                                       W::NPC_VERDAN, DcRoster::OBJ(W::OBJ_SHAFT), W::NPC_MUTANUS };
    EXPECT_EQ(GnomerOrder(WcWing("wc")), want);
    EXPECT_EQ(GnomerOrder(WcWing("wc", DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_HEROIC))), want);
    // Nothing the roster holds is left out of the whole dungeon.
    EXPECT_EQ(WcWing("wc").size(), WcRoster().size());
}

TEST(DcRunWingTest, EachWailingCavernsSectionEndsOnItsOwnLastBoss)
{
    DungeonWing const& s1 = *DungeonWingRegistry::FindWing(Wc(), "wc-s1");
    DungeonWing const& s2 = *DungeonWingRegistry::FindWing(Wc(), "wc-s2");
    DungeonWing const& whole = *DungeonWingRegistry::FindWing(Wc(), "wc");
    std::vector<DungeonBossInfo> const l1 = WcWing("wc-s1");
    std::vector<DungeonBossInfo> const l2 = WcWing("wc-s2");
    std::vector<DungeonBossInfo> const all = WcWing("wc");
    EXPECT_TRUE(DcRunWing::TerminalDone(s1, l1, 1u << W::SLOT_COBRAHN, false));
    EXPECT_FALSE(DcRunWing::TerminalDone(s1, l1, s1.encounterMask & ~(1u << W::SLOT_COBRAHN), false));
    EXPECT_TRUE(DcRunWing::TerminalDone(s2, l2, 1u << W::SLOT_VERDAN, false));
    EXPECT_FALSE(DcRunWing::TerminalDone(s2, l2, s2.encounterMask & ~(1u << W::SLOT_VERDAN), false));
    EXPECT_TRUE(DcRunWing::TerminalDone(whole, all, 1u << W::BIT_MUTANUS, false));
    EXPECT_FALSE(DcRunWing::TerminalDone(whole, all, 0x7Fu, false));   // every lord, no Mutanus yet
}

// ---- Razorfen Kraul (map 47): the main route and the lower caves -----------------

namespace
{
    namespace RK = DcRazorfenKraul;

    // What BossSpawnIndex yields for 47: the six encounter bosses on their DBC
    // bits at their stock spawns (Roogug and Aggem before D1 and D3's moves,
    // Agathelos in his pen, Charlga on her platform). The rares and the mini boss
    // have no encounter row; the patch adds them.
    std::vector<DungeonBossInfo> RfkSpawnIndex()
    {
        return {
            Boss(RK::NPC_ROOGUG, RK::SLOT_ROOGUG, RK::ROOGUG_STOCK_SPAWN.x, RK::ROOGUG_STOCK_SPAWN.y,
                 RK::ROOGUG_STOCK_SPAWN.z, RK::MAP_ID),
            Boss(RK::NPC_AGGEM, RK::SLOT_AGGEM, RK::AGGEM_STOCK_SPAWN.x, RK::AGGEM_STOCK_SPAWN.y,
                 RK::AGGEM_STOCK_SPAWN.z, RK::MAP_ID),
            Boss(RK::NPC_JARGBA, RK::SLOT_JARGBA, RK::JARGBA_SPOT.x, RK::JARGBA_SPOT.y, RK::JARGBA_SPOT.z,
                 RK::MAP_ID),
            Boss(RK::NPC_RAMTUSK, RK::SLOT_RAMTUSK, RK::RAMTUSK_SPOT.x, RK::RAMTUSK_SPOT.y, RK::RAMTUSK_SPOT.z,
                 RK::MAP_ID),
            Boss(RK::NPC_CHARLGA, RK::SLOT_CHARLGA, RK::CHARLGA_SPOT.x, RK::CHARLGA_SPOT.y, RK::CHARLGA_SPOT.z,
                 RK::MAP_ID),
            Boss(RK::NPC_AGATHELOS, RK::SLOT_AGATHELOS, RK::AGATHELOS_PEN.x, RK::AGATHELOS_PEN.y,
                 RK::AGATHELOS_PEN.z, RK::MAP_ID),
        };
    }

    std::vector<DungeonBossInfo> RfkRoster(DcDiffKey key = DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL))
    {
        return BossRosterRegistry::Apply(RK::MAP_ID, key, RfkSpawnIndex());
    }

    DungeonWingLayout const& Rfk()
    {
        DungeonWingLayout const* layout = DungeonWingRegistry::Get(RK::MAP_ID);
        EXPECT_NE(layout, nullptr);
        return *layout;
    }

    std::vector<DungeonBossInfo> RfkWing(char const* token,
                                         DcDiffKey key = DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_NORMAL))
    {
        DungeonWing const* wing = DungeonWingRegistry::FindWing(Rfk(), token);
        EXPECT_NE(wing, nullptr) << token;
        return wing ? DcRunWing::FilterToWing(RfkRoster(key), *wing) : std::vector<DungeonBossInfo>{};
    }
}

TEST(DcRunWingTest, RazorfenKraulIsAnExplicitLayoutWithTheMainRouteAsDefault)
{
    DungeonWingLayout const& layout = Rfk();
    EXPECT_TRUE(layout.isolated);
    EXPECT_EQ(layout.select, WingSelect::Explicit);
    EXPECT_EQ(layout.defaultWing, "rfk");
    ASSERT_EQ(layout.wings.size(), 2u);
    EXPECT_EQ(layout.wings.back().token, "rfk");

    DungeonWing const* main = DungeonWingRegistry::FindWing(layout, "rfk");
    DungeonWing const* lower = DungeonWingRegistry::FindWing(layout, "rfk-lower");
    ASSERT_NE(main, nullptr);
    ASSERT_NE(lower, nullptr);
    EXPECT_EQ(main->lfgDungeonId, RK::LFG_NORMAL);
    EXPECT_EQ(main->lfgHeroicDungeonId, RK::LFG_HEROIC);
    EXPECT_EQ(main->terminalBossEntry, RK::NPC_CHARLGA);
    EXPECT_EQ(main->encounterMask, 0x3Fu);   // the six DBC bits
    EXPECT_EQ(lower->lfgDungeonId, 0u);
    EXPECT_EQ(lower->lfgHeroicDungeonId, 0u);
    EXPECT_EQ(lower->terminalBossEntry, RK::NPC_TAINTED_BLOOD);
    EXPECT_EQ(lower->encounterMask, 0u);

    EXPECT_EQ(DungeonWingRegistry::WingOf(RK::MAP_ID, RK::NPC_TAINTED_BLOOD)->token, "rfk-lower");
    for (uint32 entry : { RK::NPC_ROOGUG, RK::NPC_HALMGAR, DcRoster::OBJ(RK::OBJ_WARD_DOOR), RK::NPC_AGATHELOS,
                          RK::NPC_BLIND_HUNTER, RK::NPC_CHARLGA })
        EXPECT_EQ(DungeonWingRegistry::WingOf(RK::MAP_ID, entry)->token, "rfk") << entry;
    // Willix, the keepers and the trash are no wing's boss.
    for (uint32 entry : { RK::NPC_WILLIX, RK::NPC_WARD_KEEPER, RK::NPC_WARD_GUARDIAN })
        EXPECT_EQ(DungeonWingRegistry::WingOf(RK::MAP_ID, entry), nullptr) << entry;
}

// The queue-fill latches the main route from Finder 16 or 335; nothing queues the
// lower caves (a test row or `dc on rfk-lower` picks them).
TEST(DcRunWingTest, RazorfenKraulLfgDungeonPicksTheMainRoute)
{
    for (uint32 lfg : { RK::LFG_NORMAL, RK::LFG_HEROIC })
    {
        DungeonWing const* wing = DungeonWingRegistry::WingForLfgDungeon(RK::MAP_ID, lfg);
        ASSERT_NE(wing, nullptr) << lfg;
        EXPECT_EQ(wing->token, "rfk") << lfg;
    }
    EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(RK::MAP_ID, 0), nullptr);
    EXPECT_EQ(DungeonWingRegistry::WingForLfgDungeon(RK::MAP_ID, 1), nullptr);   // Wailing Caverns'
}

// s3.12: Roogug, Jargba, Aggem, Ramtusk, Halmgar (when up), the ward door wait,
// Agathelos, the Blind Hunter (when up), Charlga. Heroic keeps the normal entries
// and bits, so the order is the same.
TEST(DcRunWingTest, RazorfenKraulMainRouteRunsTheRouteAndEndsOnCharlga)
{
    std::vector<uint32> const want = { RK::NPC_ROOGUG, RK::NPC_JARGBA, RK::NPC_AGGEM, RK::NPC_RAMTUSK,
                                       RK::NPC_HALMGAR, DcRoster::OBJ(RK::OBJ_WARD_DOOR), RK::NPC_AGATHELOS,
                                       RK::NPC_BLIND_HUNTER, RK::NPC_CHARLGA };
    EXPECT_EQ(GnomerOrder(RfkWing("rfk")), want);
    EXPECT_EQ(GnomerOrder(RfkWing("rfk", DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_HEROIC))), want);
    for (DungeonBossInfo const& b : RfkWing("rfk"))
        EXPECT_NE(b.entry, RK::NPC_TAINTED_BLOOD) << b.name;
    // Everything but the lower caves' mini boss is the main route's.
    EXPECT_EQ(RfkWing("rfk").size() + 1u, RfkRoster().size());
}

TEST(DcRunWingTest, RazorfenKraulLowerCavesRunTheTaintedBloodAlone)
{
    std::vector<uint32> const want = { RK::NPC_TAINTED_BLOOD };
    EXPECT_EQ(GnomerOrder(RfkWing("rfk-lower")), want);
    EXPECT_EQ(GnomerOrder(RfkWing("rfk-lower", DcDiffKey::Dungeon(DUNGEON_DIFFICULTY_HEROIC))), want);
}

// The main route ends on Charlga's bit 4; the lower caves on the Tainted Blood's
// corpse (no bit).
TEST(DcRunWingTest, EachRazorfenKraulWingEndsOnItsOwnLastBoss)
{
    DungeonWing const& main = *DungeonWingRegistry::FindWing(Rfk(), "rfk");
    DungeonWing const& lower = *DungeonWingRegistry::FindWing(Rfk(), "rfk-lower");
    std::vector<DungeonBossInfo> const lm = RfkWing("rfk");
    std::vector<DungeonBossInfo> const ll = RfkWing("rfk-lower");
    EXPECT_TRUE(DcRunWing::TerminalDone(main, lm, 1u << RK::SLOT_CHARLGA, false));
    EXPECT_FALSE(DcRunWing::TerminalDone(main, lm, 0x3Fu & ~(1u << RK::SLOT_CHARLGA), false));
    EXPECT_FALSE(DcRunWing::TerminalDone(lower, ll, 0x3Fu, false));
    EXPECT_TRUE(DcRunWing::TerminalDone(lower, ll, 0u, true));
}
