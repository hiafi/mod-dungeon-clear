/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "gtest/gtest.h"

#include <cmath>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "Ai/Dungeon/DungeonClear/Data/DungeonWingRegistry.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DireMaulData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonEventTables.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/MaraudonData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/MoltenCoreData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/SunkenTempleData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/StockadeData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/RazorfenKraulData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/WailingCavernsData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/ZulGurubData.h"
#include "Ai/Dungeon/DungeonClear/Overrides/BossRosterRegistry.h"
#include "TestRun/DcTestDungeonRegistry.h"

using DcTestDungeonRegistry::All;
using DcTestDungeonRegistry::Find;
using DcTestDungeonRegistry::RaidSizeMax;
using DcTestDungeonRegistry::RaidSizePresets;
using DcTestDungeonRegistry::Row;
using DcTestDungeonRegistry::SizeFits;

TEST(DcTestDungeonRegistryTest, TokensAreUnique)
{
    std::set<std::string> seen;
    for (Row const& row : All())
        EXPECT_TRUE(seen.insert(row.token).second) << "duplicate token: " << row.token;
}

TEST(DcTestDungeonRegistryTest, EveryRowIsPlausible)
{
    for (Row const& row : All())
    {
        EXPECT_NE(row.mapId, 0u) << row.token;
        EXPECT_GT(row.recommendedLevel, 0u) << row.token;
        EXPECT_LE(row.recommendedLevel, 80u) << row.token;
        EXPECT_STRNE(row.name, "") << row.token;
        // Entrance must be a real point, not a zero-initialized placeholder.
        EXPECT_TRUE(row.x != 0.f || row.y != 0.f) << row.token;
    }
}

TEST(DcTestDungeonRegistryTest, HeroicLevelMatchesTheExpansionCap)
{
    // heroicLevel is both the heroic default level AND the "heroic offered"
    // gate, and a heroic run is run at its expansion's cap: TBC rows carry 70,
    // WotLK rows 80. Classic dungeons have no stock heroic difficulty, so 0,
    // except a rework whose heroic is offered to the bots: the classic cap, 60.
    // Ragefire Chasm, Zul'Farrak, Gnomeregan, Uldaman, Scarlet Monastery, The Stockade,
    // Dire Maul, Wailing Caverns, Razorfen Kraul, Blackfathom Deeps, Razorfen Downs, Maraudon, Sunken Temple
    std::set<std::uint32_t> const classicHeroicMaps = {389, 209, 90, 70, 189, 34, 429, 43, 47, 48, 129, 349, 109};
    std::set<std::uint32_t> const tbcMaps =
        {543, 542, 547, 546, 557, 558, 556, 560, 555, 545, 540, 269, 553, 554, 552, 585};
    std::set<std::uint32_t> const wotlkMaps =
        {574, 575, 576, 578, 595, 599, 600, 601, 602, 604, 608, 619, 632, 650, 658, 668};
    for (Row const& row : All())
    {
        if (DcTestDungeonRegistry::IsScenario(row))
        {
            // A scenario inherits no heroic mode (zf-pool), except the slices of a
            // raid heroic, at the parent's level (the zg-<boss> and mc-<boss> rows).
            Row const* parent = Find(row.scenarioOf);
            ASSERT_NE(parent, nullptr) << row.token;
            if (row.mapId == 309u || row.mapId == 409u)
                EXPECT_EQ(row.heroicLevel, parent->heroicLevel) << row.token;
            else
                EXPECT_EQ(row.heroicLevel, 0u) << row.token;
        }
        else if (tbcMaps.count(row.mapId))
            EXPECT_EQ(row.heroicLevel, 70u) << row.token;
        else if (wotlkMaps.count(row.mapId))
            EXPECT_EQ(row.heroicLevel, 80u) << row.token;
        else if (classicHeroicMaps.count(row.mapId) || row.mapId == 309u || row.mapId == 409u)   // the raid heroics
            EXPECT_EQ(row.heroicLevel, 60u) << row.token;
        else
            EXPECT_EQ(row.heroicLevel, 0u) << row.token;
    }
}

TEST(DcTestDungeonRegistryTest, FindByToken)
{
    Row const* row = Find("deadmines");
    ASSERT_NE(row, nullptr);
    EXPECT_EQ(row->mapId, 36u);
    EXPECT_STREQ(row->wing, "");
}

TEST(DcTestDungeonRegistryTest, RagefireChasmRunsAtSeventeenAndHeroicAtSixty)
{
    // The bosses are level 16 (heroic 60). One section: the whole map, entering
    // where the Finder does (areatrigger 2230; there is no lfg_dungeon_template row).
    Row const* row = Find("rfc");
    ASSERT_NE(row, nullptr);
    EXPECT_EQ(row->mapId, 389u);
    EXPECT_EQ(row->recommendedLevel, 17u);
    EXPECT_EQ(row->heroicLevel, 60u);
    EXPECT_STREQ(row->wing, "");
    EXPECT_NEAR(row->x, 3.81f, 0.01f);
    EXPECT_NEAR(row->y, -14.82f, 0.01f);
    // The global 600s: the 800yd trash leg to Jergosh re-arms the clock pull by pull.
    EXPECT_EQ(row->noProgressS, 0u);
    EXPECT_EQ(row->overallTimeoutS, 0u);
    EXPECT_EQ(Find("389"), row);
    EXPECT_EQ(DungeonWingRegistry::Get(389), nullptr);
}

TEST(DcTestDungeonRegistryTest, StockadeRunsAtTwentyFourAndHeroicAtSixty)
{
    // The rework's bosses are level 24-25 (heroic 60). One Finder section (12,
    // heroic 328): the whole map, entering where the Finder does (areatrigger 101's
    // target; there is no lfg_dungeon_template row). The global no-progress net
    // stays (600s): the required path is pull after pull.
    namespace S = DcStockade;
    Row const* row = Find("stockade");
    ASSERT_NE(row, nullptr);
    EXPECT_EQ(row->mapId, S::MAP_ID);
    EXPECT_EQ(row->recommendedLevel, 24u);
    EXPECT_EQ(row->heroicLevel, 60u);
    EXPECT_STREQ(row->wing, "");
    EXPECT_FALSE(DcTestDungeonRegistry::IsScenario(*row));
    EXPECT_NEAR(row->x, S::FINDER_X, 0.01f);
    EXPECT_NEAR(row->y, S::FINDER_Y, 0.01f);
    EXPECT_NEAR(row->z, S::FINDER_Z, 0.01f);
    EXPECT_NEAR(row->o, S::FINDER_O, 0.001f);
    EXPECT_EQ(row->noProgressS, 0u);
    EXPECT_EQ(row->overallTimeoutS, 0u);
    EXPECT_EQ(Find("34"), row);
    EXPECT_EQ(DungeonWingRegistry::Get(S::MAP_ID), nullptr);
}

TEST(DcTestDungeonRegistryTest, DireMaulSectionsRunAtSixtyNormalAndHeroic)
{
    // The rework's three Finder sections (East 34 / 329, West 36 / 330, North 38 /
    // 331), each its own row entering at its Finder start, all at 60 normal and
    // heroic. The global no-progress net stays (600s): every leg is boss to boss.
    namespace D = DcDireMaul;
    struct Section { char const* token; char const* wing; D::Start start; };
    for (Section const& s : { Section{ "dm-east", "East", D::EAST_START },
                              Section{ "dm-west", "West", D::WEST_START },
                              Section{ "dm-north", "North", D::NORTH_START } })
    {
        Row const* row = Find(s.token);
        ASSERT_NE(row, nullptr) << s.token;
        EXPECT_EQ(row->mapId, D::MAP_ID);
        EXPECT_EQ(row->recommendedLevel, 60u) << s.token;
        EXPECT_EQ(row->heroicLevel, 60u) << s.token;
        EXPECT_STREQ(row->wing, s.wing);
        EXPECT_FALSE(DcTestDungeonRegistry::IsScenario(*row)) << s.token;
        EXPECT_NEAR(row->x, s.start.x, 0.01f) << s.token;
        EXPECT_NEAR(row->y, s.start.y, 0.01f) << s.token;
        EXPECT_NEAR(row->z, s.start.z, 0.01f) << s.token;
        EXPECT_NEAR(row->o, s.start.o, 0.001f) << s.token;
        EXPECT_EQ(row->noProgressS, 0u) << s.token;
        EXPECT_EQ(row->overallTimeoutS, 0u) << s.token;
    }
}

TEST(DcTestDungeonRegistryTest, ZulFarrakRunsAtFortySixAndHeroicAtSixty)
{
    // Normal bosses 44-46 (heroic 60). One section, entering where the Finder does
    // (areatrigger 924's target). The global no-progress net stays (600s): the
    // Pyramid's waves and the crew re-arm the clock fight by fight.
    Row const* row = Find("zf");
    ASSERT_NE(row, nullptr);
    EXPECT_EQ(row->mapId, 209u);
    EXPECT_EQ(row->recommendedLevel, 46u);
    EXPECT_EQ(row->heroicLevel, 60u);
    EXPECT_STREQ(row->wing, "");
    EXPECT_NEAR(row->x, 1213.52f, 0.01f);
    EXPECT_NEAR(row->y, 841.59f, 0.01f);
    EXPECT_EQ(row->noProgressS, 0u);
    EXPECT_EQ(row->overallTimeoutS, 0u);
    EXPECT_EQ(Find("209"), row);
    EXPECT_EQ(DungeonWingRegistry::Get(209), nullptr);
}

// Gnomeregan: the bosses are level 28 (heroic 60). Two Finder sections and the
// whole dungeon, each its own row on map 90 whose token is the run wing (the
// Maraudon shape): section 1 and the full clear from area trigger 324's landing,
// section 2 from the Train Depot. A bare map id names no row (three rows).
TEST(DcTestDungeonRegistryTest, GnomereganRunsAtTwentyEightInTwoSectionsAndWhole)
{
    namespace G = DcGnomeregan;
    for (char const* token : { "gnomer", "gnomer-s1", "gnomer-s2" })
    {
        Row const* row = Find(token);
        ASSERT_NE(row, nullptr) << token;
        EXPECT_EQ(row->mapId, 90u) << token;
        EXPECT_EQ(row->recommendedLevel, 28u) << token;   // was 32: four levels over the bosses
        EXPECT_EQ(row->heroicLevel, 60u) << token;
        EXPECT_EQ(row->noProgressS, 0u) << token;
        EXPECT_EQ(row->overallTimeoutS, 0u) << token;
        EXPECT_FALSE(DcTestDungeonRegistry::IsScenario(*row)) << token;
        ASSERT_NE(DungeonWingRegistry::Get(90), nullptr);
        DungeonWing const* wing = DungeonWingRegistry::FindWing(*DungeonWingRegistry::Get(90), token);
        ASSERT_NE(wing, nullptr) << token;
        EXPECT_EQ(wing->token, token);
    }
    Row const* whole = Find("gnomer");
    Row const* s1 = Find("gnomer-s1");
    Row const* s2 = Find("gnomer-s2");
    EXPECT_STREQ(whole->wing, "");
    // Area trigger 324's landing (on the floor), not Finder 14's start 2yd above it.
    EXPECT_NEAR(whole->x, -329.10f, 0.01f);
    EXPECT_NEAR(whole->y, -3.21f, 0.01f);
    EXPECT_NEAR(whole->z, -152.85f, 0.01f);
    EXPECT_NEAR(s1->x, whole->x, 0.01f);
    EXPECT_NEAR(s1->y, whole->y, 0.01f);
    // The Train Depot: area trigger 523's target, Finder 320's start.
    EXPECT_NEAR(s2->x, -736.51f, 0.01f);
    EXPECT_NEAR(s2->y, 2.71f, 0.01f);
    EXPECT_NEAR(s2->z, -249.99f, 0.01f);
    EXPECT_NEAR(s2->o, G::DEPOT_O, 0.001f);
    EXPECT_EQ(Find("90"), nullptr);   // a section split map: a token is required
}

// Wailing Caverns: the bosses are level 20 (the rare 19), heroic 60. Two Finder
// sections and the whole dungeon, each its own row on map 43 whose token is the
// run wing: the full clear and section 1 (The Pit of Fangs) from the stock
// entrance, section 2 (The Winding Chasm) from its own start. The bar runs at
// level 20 (HANDOFF s7 #35; the row was 22). A bare map id names no row.
TEST(DcTestDungeonRegistryTest, WailingCavernsRunsAtTwentyInTwoSectionsAndWhole)
{
    namespace W = DcWailingCaverns;
    for (char const* token : { "wc", "wc-s1", "wc-s2" })
    {
        Row const* row = Find(token);
        ASSERT_NE(row, nullptr) << token;
        EXPECT_EQ(row->mapId, 43u) << token;
        EXPECT_EQ(row->recommendedLevel, 20u) << token;
        EXPECT_EQ(row->heroicLevel, 60u) << token;
        EXPECT_EQ(row->noProgressS, 0u) << token;
        EXPECT_EQ(row->overallTimeoutS, 0u) << token;
        EXPECT_FALSE(DcTestDungeonRegistry::IsScenario(*row)) << token;
        ASSERT_NE(DungeonWingRegistry::Get(43), nullptr);
        DungeonWing const* wing = DungeonWingRegistry::FindWing(*DungeonWingRegistry::Get(43), token);
        ASSERT_NE(wing, nullptr) << token;
        EXPECT_EQ(wing->token, token);
    }
    Row const* whole = Find("wc");
    Row const* s1 = Find("wc-s1");
    Row const* s2 = Find("wc-s2");
    EXPECT_STREQ(whole->wing, "");
    EXPECT_STREQ(s1->wing, "The Pit of Fangs");
    EXPECT_STREQ(s2->wing, "The Winding Chasm");
    // The stock entrance (area trigger 228's target), Finder 1's start.
    EXPECT_NEAR(whole->x, -163.49f, 0.01f);
    EXPECT_NEAR(whole->y, 132.90f, 0.01f);
    EXPECT_NEAR(whole->z, -73.66f, 0.01f);
    EXPECT_NEAR(s1->x, whole->x, 0.01f);
    EXPECT_NEAR(s1->y, whole->y, 0.01f);
    // Section 2's start (ruling 24), Finder 332's.
    EXPECT_NEAR(s2->x, -118.1f, 0.01f);
    EXPECT_NEAR(s2->y, -73.1f, 0.01f);
    EXPECT_NEAR(s2->z, -68.1f, 0.01f);
    EXPECT_NEAR(s2->o, W::S2_START.o, 0.001f);
    EXPECT_EQ(Find("43"), nullptr);   // a section split map: a token is required
}

// Uldaman: the bosses are level 39 (section 1) and 40 (sections 2 and 3); heroic
// 60. Three Finder sections and the whole dungeon, each its own row on map 70
// whose token is the run wing: section 1 and the full clear from area trigger
// 286's landing, section 2 from the back door (area trigger 902), section 3 from
// the West Temple Door. A bare map id names no row (four rows).
TEST(DcTestDungeonRegistryTest, UldamanRunsAtFortyInThreeSectionsAndWhole)
{
    namespace U = DcUldaman;
    struct Want
    {
        char const* token;
        std::uint32_t level;
        float x, y, z;
    };
    Want const wants[] = {
        { "uldaman",    40, U::ENTRANCE_X, U::ENTRANCE_Y, U::ENTRANCE_Z },
        { "uldaman-s1", 39, U::ENTRANCE_X, U::ENTRANCE_Y, U::ENTRANCE_Z },
        { "uldaman-s2", 40, U::S2_START_X, U::S2_START_Y, U::S2_START_Z },
        { "uldaman-s3", 40, U::S3_START_X, U::S3_START_Y, U::S3_START_Z },
    };
    ASSERT_NE(DungeonWingRegistry::Get(70), nullptr);
    for (Want const& w : wants)
    {
        Row const* row = Find(w.token);
        ASSERT_NE(row, nullptr) << w.token;
        EXPECT_EQ(row->mapId, 70u) << w.token;
        EXPECT_EQ(row->recommendedLevel, w.level) << w.token;   // was 44 for the stock dungeon
        EXPECT_EQ(row->heroicLevel, 60u) << w.token;            // heroic test runs stay possible
        EXPECT_EQ(row->noProgressS, 0u) << w.token;
        EXPECT_EQ(row->overallTimeoutS, 0u) << w.token;
        EXPECT_FALSE(DcTestDungeonRegistry::IsScenario(*row)) << w.token;
        EXPECT_NEAR(row->x, w.x, 0.01f) << w.token;
        EXPECT_NEAR(row->y, w.y, 0.01f) << w.token;
        EXPECT_NEAR(row->z, w.z, 0.01f) << w.token;
        DungeonWing const* wing = DungeonWingRegistry::FindWing(*DungeonWingRegistry::Get(70), w.token);
        ASSERT_NE(wing, nullptr) << w.token;
        EXPECT_EQ(wing->token, w.token);
    }
    EXPECT_STREQ(Find("uldaman")->wing, "");
    // Area trigger 286's landing (Finder 22), 902's (Finder 323), the West Temple Door (Finder 324).
    EXPECT_NEAR(Find("uldaman")->x, -226.80f, 0.01f);
    EXPECT_NEAR(Find("uldaman-s2")->x, -214.02f, 0.01f);
    EXPECT_NEAR(Find("uldaman-s2")->y, 383.61f, 0.01f);
    EXPECT_NEAR(Find("uldaman-s3")->x, 50.04f, 0.01f);
    EXPECT_NEAR(Find("uldaman-s3")->y, 247.25f, 0.01f);
    EXPECT_EQ(Find("70"), nullptr);   // a section split map: a token is required
}

// The pool is the bar's second run (HANDOFF section 3.12): a scenario of `zf`
// from the same entrance whose only focus is the optional pool objective. The
// numeric lookup still means the whole dungeon.
TEST(DcTestDungeonRegistryTest, ZulFarrakPoolIsAScenarioOfZf)
{
    Row const* row = Find("zf-pool");
    ASSERT_NE(row, nullptr);
    EXPECT_TRUE(DcTestDungeonRegistry::IsScenario(*row));
    EXPECT_STREQ(row->scenarioOf, "zf");
    EXPECT_EQ(row->mapId, 209u);
    EXPECT_EQ(row->recommendedLevel, 46u);
    ASSERT_EQ(row->focusEntries.size(), 1u);
    EXPECT_EQ(row->focusEntries[0], BossRosterRegistry::ObjectiveEntry(DcZulFarrak::OBJ_POOL));
    EXPECT_FALSE(row->success.IsSet());
    EXPECT_NEAR(row->x, 1213.52f, 0.01f);
    EXPECT_EQ(DcTestDungeonRegistry::ValidateScenario(*row, DcTestDungeonRegistry::All()), "");
    EXPECT_STREQ(Find("209")->token, "zf");
}

TEST(DcTestDungeonRegistryTest, ZulGurubOffersTheRaidHeroicAndOneRowPerEncounter)
{
    // The rework (HANDOFF section 3.12): `zg` is the full clear, normal or the raid
    // heroic (difficulty 2) at 60, three hours; one scenario per encounter, landing
    // on its staging spot (ZulGurubData.h, `.dbtest zg go <boss>`).
    Row const* zg = Find("zg");
    ASSERT_NE(zg, nullptr);
    EXPECT_EQ(zg->mapId, 309u);
    EXPECT_EQ(zg->recommendedLevel, 60u);
    EXPECT_EQ(zg->heroicLevel, 60u);
    EXPECT_EQ(zg->overallTimeoutS, 10800u);
    EXPECT_FALSE(DcTestDungeonRegistry::IsScenario(*zg));
    EXPECT_EQ(Find("309"), zg);   // the numeric lookup ignores the scenarios

    namespace Z = DcZulGurub;
    struct Want
    {
        char const* token;
        std::uint32_t focus;
        Z::Spot spot;
    };
    Want const wants[] = {
        { "zg-jeklik", Z::NPC_JEKLIK, Z::JEKLIK_GROUND },
        { "zg-venoxis", Z::NPC_VENOXIS, Z::STAGE_VENOXIS },
        { "zg-marli", Z::NPC_MARLI, Z::STAGE_MARLI },
        { "zg-thekal", Z::NPC_THEKAL, Z::STAGE_THEKAL },
        { "zg-arlokk", Z::NPC_ARLOKK, Z::STAGE_ARLOKK },
        { "zg-mandokir", Z::NPC_MANDOKIR, Z::MANDOKIR_FIGHT },
        { "zg-gahzranka", 0x4F000000u | Z::OBJ_GAHZRANKA, Z::GAHZ_BANK },
        { "zg-edge", 0x4F000000u | Z::OBJ_EDGE, Z::EDGE_BRAZIER },
        { "zg-jindo", Z::NPC_JINDO, Z::STAGE_JINDO },
        { "zg-hakkar", Z::NPC_HAKKAR, Z::STAGE_HAKKAR },
    };
    std::size_t zgScenarios = 0;
    for (Row const& row : All())
        if (DcTestDungeonRegistry::IsScenario(row) && row.mapId == 309u)
            ++zgScenarios;
    EXPECT_EQ(zgScenarios, std::size(wants));
    for (Want const& w : wants)
    {
        Row const* row = Find(w.token);
        ASSERT_NE(row, nullptr) << w.token;
        EXPECT_STREQ(row->scenarioOf, "zg") << w.token;
        EXPECT_EQ(row->mapId, 309u) << w.token;
        EXPECT_EQ(row->recommendedLevel, 60u) << w.token;
        EXPECT_EQ(row->heroicLevel, 60u) << w.token;
        ASSERT_EQ(row->focusEntries.size(), 1u) << w.token;
        EXPECT_EQ(row->focusEntries[0], w.focus) << w.token;
        EXPECT_FLOAT_EQ(row->x, w.spot.x) << w.token;
        EXPECT_FLOAT_EQ(row->y, w.spot.y) << w.token;
        EXPECT_FLOAT_EQ(row->z, w.spot.z) << w.token;
        EXPECT_FALSE(row->success.IsSet()) << w.token;   // all-cleared on the focus = the kill
        EXPECT_EQ(row->overallTimeoutS, 2700u) << w.token;
        EXPECT_EQ(DcTestDungeonRegistry::ValidateScenario(*row, All()), "") << w.token;
    }
}

TEST(DcTestDungeonRegistryTest, MoltenCoreOffersTheRaidHeroicAndOneRowPerBoss)
{
    Row const* mc = Find("mc");
    ASSERT_NE(mc, nullptr);
    EXPECT_EQ(mc->mapId, 409u);
    EXPECT_EQ(mc->recommendedLevel, 60u);
    EXPECT_EQ(mc->heroicLevel, 60u);
    EXPECT_EQ(mc->overallTimeoutS, 10800u);
    EXPECT_FALSE(DcTestDungeonRegistry::IsScenario(*mc));
    EXPECT_EQ(Find("409"), mc);

    namespace M = DcMoltenCore;
    struct Want
    {
        char const* token;
        std::vector<std::uint32_t> focus;
        M::Spot spot;
    };
    Want const wants[] = {
        { "mc-lucifron", { M::NPC_LUCIFRON }, M::GATHER_LUCIFRON },
        { "mc-magmadar", { M::NPC_MAGMADAR }, M::DROP_MAGMADAR },
        { "mc-gehennas", { M::NPC_GEHENNAS }, M::GATHER_GEHENNAS },
        { "mc-garr", { M::NPC_GARR }, M::DROP_GARR },
        { "mc-shazzrah", { M::NPC_SHAZZRAH }, M::GATHER_SHAZZRAH },
        { "mc-geddon", { M::NPC_SHAZZRAH, M::NPC_GEDDON }, M::GATHER_SHAZZRAH },
        { "mc-sulfuron", { M::NPC_SULFURON }, M::GATHER_SULFURON },
        { "mc-golemagg", { M::NPC_GOLEMAGG }, M::DROP_GOLEMAGG },
        { "mc-majordomo", { 0x4F000000u | M::OBJ_MAJORDOMO_MUSTER, M::NPC_MAJORDOMO }, M::GATHER_MAJORDOMO },
        { "mc-ragnaros", { 0x4F000000u | M::OBJ_SUMMON_RAGNAROS, M::NPC_RAGNAROS }, M::DROP_RAGNAROS },
    };
    std::size_t scenarios = 0;
    for (Row const& row : All())
        if (DcTestDungeonRegistry::IsScenario(row) && row.mapId == 409u)
            ++scenarios;
    EXPECT_EQ(scenarios, std::size(wants));
    for (Want const& w : wants)
    {
        Row const* row = Find(w.token);
        ASSERT_NE(row, nullptr) << w.token;
        EXPECT_STREQ(row->scenarioOf, "mc") << w.token;
        EXPECT_EQ(row->mapId, 409u) << w.token;
        EXPECT_EQ(row->recommendedLevel, 60u) << w.token;
        EXPECT_EQ(row->heroicLevel, 60u) << w.token;
        EXPECT_EQ(row->focusEntries, w.focus) << w.token;
        EXPECT_FLOAT_EQ(row->x, w.spot.x) << w.token;
        EXPECT_FLOAT_EQ(row->y, w.spot.y) << w.token;
        EXPECT_FLOAT_EQ(row->z, w.spot.z) << w.token;
        EXPECT_FALSE(row->success.IsSet()) << w.token;
        EXPECT_EQ(row->overallTimeoutS, 2700u) << w.token;
        EXPECT_EQ(DcTestDungeonRegistry::ValidateScenario(*row, All()), "") << w.token;
    }
}

TEST(DcTestDungeonRegistryTest, RunDifficultyNamesTheRaidHeroic)
{
    // F57: a raid row run `heroic` forms its group at RAID_DIFFICULTY_10MAN_HEROIC (2),
    // a dungeon at DUNGEON_DIFFICULTY_HEROIC (1); normal is 0 for both.
    EXPECT_EQ(DcTestDungeonRegistry::RunDifficulty(/*isRaid*/ true, /*heroic*/ true), 2u);
    EXPECT_EQ(DcTestDungeonRegistry::RunDifficulty(true, false), 0u);
    EXPECT_EQ(DcTestDungeonRegistry::RunDifficulty(false, true), 1u);
    EXPECT_EQ(DcTestDungeonRegistry::RunDifficulty(false, false), 0u);
}

TEST(DcTestDungeonRegistryTest, ScenarioHeroicMustMatchItsParent)
{
    // A scenario may carry heroic only at its parent's level; a parent with none
    // refuses it.
    std::vector<Row> rows = {
        { "p", "Parent", 309, 1.f, 1.f, 1.f, 0.f, 60, "", 60 },
        { "q", "No heroic", 309, 1.f, 1.f, 1.f, 0.f, 60, "" },
    };
    Row ok{ "p-a", "Slice", 309, 2.f, 2.f, 2.f, 0.f, 60, "", 60, "p", { 14517 } };
    Row wrongLevel{ "p-b", "Slice", 309, 2.f, 2.f, 2.f, 0.f, 60, "", 70, "p", { 14517 } };
    Row noParentHeroic{ "q-a", "Slice", 309, 2.f, 2.f, 2.f, 0.f, 60, "", 60, "q", { 14517 } };
    Row normalOnly{ "q-b", "Slice", 309, 2.f, 2.f, 2.f, 0.f, 60, "", 0, "q", { 14517 } };
    EXPECT_EQ(DcTestDungeonRegistry::ValidateScenario(ok, rows), "");
    EXPECT_NE(DcTestDungeonRegistry::ValidateScenario(wrongLevel, rows), "");
    EXPECT_NE(DcTestDungeonRegistry::ValidateScenario(noParentHeroic, rows), "");
    EXPECT_EQ(DcTestDungeonRegistry::ValidateScenario(normalOnly, rows), "");
}

TEST(DcTestDungeonRegistryTest, FindByNumericMapId)
{
    Row const* row = Find("36");
    ASSERT_NE(row, nullptr);
    EXPECT_STREQ(row->token, "deadmines");
}

TEST(DcTestDungeonRegistryTest, GruulsLairIsATbcRaidRow)
{
    // The first non-classic raid: runs at the TBC cap with no heroic mode
    // (a raid's size is its difficulty), reachable by token and by map id.
    Row const* row = Find("gruul");
    ASSERT_NE(row, nullptr);
    EXPECT_EQ(row->mapId, 565u);
    EXPECT_EQ(row->recommendedLevel, 70u);
    EXPECT_EQ(row->heroicLevel, 0u);
    EXPECT_STREQ(row->wing, "");
    EXPECT_EQ(Find("565"), row);
}

TEST(DcTestDungeonRegistryTest, KarazhanIsATbcRaidRow)
{
    // The first 10-man-only raid: TBC cap, no heroic mode, reachable by token
    // and by map id, entering at the main gate (areatrigger 4131).
    Row const* row = Find("kara");
    ASSERT_NE(row, nullptr);
    EXPECT_EQ(row->mapId, 532u);
    EXPECT_EQ(row->recommendedLevel, 70u);
    EXPECT_EQ(row->heroicLevel, 0u);
    EXPECT_STREQ(row->wing, "");
    EXPECT_NEAR(row->x, -11100.0f, 0.01f);
    EXPECT_EQ(Find("532"), row);
}

TEST(DcTestDungeonRegistryTest, SizeFitsHonoursTheMapCap)
{
    // 0 = the stores do not know the map: no cap.
    EXPECT_TRUE(SizeFits(40, 0));
    EXPECT_TRUE(SizeFits(10, 10));
    EXPECT_FALSE(SizeFits(11, 10));  // Karazhan refuses the 11th
    EXPECT_TRUE(SizeFits(25, 25));
    EXPECT_FALSE(SizeFits(26, 25));
}

TEST(DcTestDungeonRegistryTest, RaidSizeBoundsFollowTheMapCap)
{
    // Karazhan (10): the form offers no 25 preset and tops out at 10.
    EXPECT_EQ(RaidSizePresets(10), (std::vector<std::uint32_t>{10}));
    EXPECT_EQ(RaidSizeMax(10), 10u);
    // Gruul (25) and Molten Core (40) keep both presets.
    EXPECT_EQ(RaidSizePresets(25), (std::vector<std::uint32_t>{10, 25}));
    EXPECT_EQ(RaidSizeMax(25), 25u);
    EXPECT_EQ(RaidSizePresets(40), (std::vector<std::uint32_t>{10, 25}));
    EXPECT_EQ(RaidSizeMax(40), 40u);
    // Unknown map: the module's own 40 ceiling, both presets.
    EXPECT_EQ(RaidSizePresets(0), (std::vector<std::uint32_t>{10, 25}));
    EXPECT_EQ(RaidSizeMax(0), 40u);
}

TEST(DcTestDungeonRegistryTest, NumericLookupOnWingSplitMapIsRefused)
{
    // 429 = Dire Maul, three isolated wings; a bare mapId cannot pick one.
    EXPECT_EQ(Find("429"), nullptr);
    // 189 = Scarlet Monastery, four wings.
    EXPECT_EQ(Find("189"), nullptr);
    // 229 = Blackrock Spire, LBRS + UBRS.
    EXPECT_EQ(Find("229"), nullptr);
    // 230 = Blackrock Depths, its four Finder sections.
    EXPECT_EQ(Find("230"), nullptr);
}

TEST(DcTestDungeonRegistryTest, BlackrockDepthsRowsAreItsWings)
{
    // Section 1 enters at the portal and runs at its boss level (52).
    Row const* s1 = Find("brd-s1");
    ASSERT_NE(s1, nullptr);
    EXPECT_EQ(s1->mapId, 230u);
    EXPECT_STREQ(s1->wing, "Detention Block");
    EXPECT_EQ(s1->recommendedLevel, 52u);

    // Section 2 enters at its Finder start S2g, up in the Ring of Law's
    // gallery and well clear of its area trigger, at its boss level (53).
    Row const* s2 = Find("brd-s2");
    ASSERT_NE(s2, nullptr);
    EXPECT_EQ(s2->mapId, 230u);
    EXPECT_STREQ(s2->wing, "Shadowforge City");
    EXPECT_EQ(s2->recommendedLevel, 53u);
    EXPECT_NEAR(s2->x, 544.0f, 0.01f);
    EXPECT_NEAR(s2->y, -181.3f, 0.01f);
    EXPECT_NEAR(s2->z, -36.0f, 0.01f);
    EXPECT_GT(std::hypot(s2->x - 596.432f, s2->y - -188.498f), 40.0f) << "S2g must be well clear of AT 1526";
    EXPECT_GT(s2->z, -50.0f + 10.0f) << "S2g is up in the gallery, not on the Ring's floor";
    // The Vault is key-gated; a test run of section 2 is handed ONE Dark Keeper
    // Key so the smoke run exercises it (user ruling 2026-11-17). No other BRD
    // row hands anything out.
    EXPECT_EQ(s2->runItemId, 11197u);
    EXPECT_EQ(s1->runItemId, 0u);

    // Section 3 enters in the East Garrison by the Shadowforge Lock (8yd from
    // the lever 161460), at its boss level (55).
    Row const* s3 = Find("brd-s3");
    ASSERT_NE(s3, nullptr);
    EXPECT_EQ(s3->mapId, 230u);
    EXPECT_STREQ(s3->wing, "Manufactory");
    EXPECT_EQ(s3->recommendedLevel, 55u);
    EXPECT_NEAR(std::hypot(s3->x - 615.61f, s3->y - -49.78f), 8.6f, 1.0f);
    EXPECT_EQ(s3->runItemId, 0u);

    // Section 4 enters at S4b on the lower Grim Guzzler floor, at its boss level
    // (56), with the Lyceum's wider no-progress net.
    Row const* s4 = Find("brd-s4");
    ASSERT_NE(s4, nullptr);
    EXPECT_EQ(s4->mapId, 230u);
    EXPECT_STREQ(s4->wing, "Imperial Seat");
    EXPECT_EQ(s4->recommendedLevel, 56u);
    EXPECT_NEAR(s4->x, 843.8f, 0.01f);
    EXPECT_NEAR(s4->y, -167.8f, 0.01f);
    EXPECT_EQ(s4->noProgressS, 900u);
    EXPECT_EQ(s4->runItemId, 0u);

    // Every row's wing label names a real wing of the layout.
    for (char const* token : { "brd-s1", "brd-s2", "brd-s3", "brd-s4" })
        EXPECT_NE(DungeonWingRegistry::FindWing(*DungeonWingRegistry::Get(230), token), nullptr) << token;

    EXPECT_EQ(Find("brd-db") ? std::string(Find("brd-db")->token) : std::string(), "brd-s1")
        << "the retired stock wing token resolves to section 1";
}

TEST(DcTestDungeonRegistryTest, RetiredBrdTokensAliasToTheirSections)
{
    EXPECT_STREQ(DcTestDungeonRegistry::AliasTarget("brd"), "brd-s1");
    EXPECT_STREQ(DcTestDungeonRegistry::AliasTarget("brd-db"), "brd-s1");
    // The stock Upper City (LFG 276, the Lock -> the Emperor) is section 4's
    // Finder row now; its token follows it.
    EXPECT_STREQ(DcTestDungeonRegistry::AliasTarget("brd-uc"), "brd-s4");
    Row const* row = Find("brd");
    ASSERT_NE(row, nullptr);
    EXPECT_STREQ(row->token, "brd-s1");
    row = Find("brd-uc");
    ASSERT_NE(row, nullptr);
    EXPECT_STREQ(row->token, "brd-s4");
}

TEST(DcTestDungeonRegistryTest, ScarletMonasterySectionAliasesNameTheWingRows)
{
    // The rework's Finder sections 1-4 (sm-s1..sm-s4) are the Graveyard, Library,
    // Armory and Cathedral rows; the wing tokens stay (section 7 #12, BRD's alias
    // precedent).
    EXPECT_STREQ(DcTestDungeonRegistry::AliasTarget("sm-s1"), "sm-gy");
    EXPECT_STREQ(DcTestDungeonRegistry::AliasTarget("sm-s2"), "sm-lib");
    EXPECT_STREQ(DcTestDungeonRegistry::AliasTarget("sm-s3"), "sm-arm");
    EXPECT_STREQ(DcTestDungeonRegistry::AliasTarget("sm-s4"), "sm-cath");
    for (char const* token : { "sm-gy", "sm-lib", "sm-arm", "sm-cath" })
        EXPECT_EQ(DcTestDungeonRegistry::AliasTarget(token), nullptr) << token;

    Row const* gy = Find("sm-s1");
    ASSERT_NE(gy, nullptr);
    EXPECT_STREQ(gy->token, "sm-gy");
    EXPECT_EQ(gy->mapId, 189u);
    // The section start (areatrigger_teleport / lfg_dungeon_template 18) and the
    // Graveyard's boss level.
    EXPECT_NEAR(gy->x, 1688.99f, 0.01f);
    EXPECT_NEAR(gy->y, 1053.48f, 0.01f);
    EXPECT_EQ(gy->recommendedLevel, 32u);
    EXPECT_EQ(gy->heroicLevel, 60u);   // .dc test start sm-sN heroic

    Row const* lib = Find("sm-s2");
    ASSERT_NE(lib, nullptr);
    EXPECT_STREQ(lib->token, "sm-lib");
    EXPECT_NEAR(lib->x, 255.35f, 0.01f);
    EXPECT_NEAR(lib->y, -209.09f, 0.01f);
    EXPECT_EQ(lib->recommendedLevel, 35u);
    EXPECT_EQ(lib->heroicLevel, 60u);   // .dc test start sm-sN heroic

    // Sections 3 and 4: the Finder starts (lfg_dungeon_template 163 / 164) and
    // the hub's boss levels (Armory 37, Cathedral 40).
    Row const* arm = Find("sm-s3");
    ASSERT_NE(arm, nullptr);
    EXPECT_STREQ(arm->token, "sm-arm");
    EXPECT_NEAR(arm->x, 1610.83f, 0.01f);
    EXPECT_NEAR(arm->y, -323.43f, 0.01f);
    EXPECT_EQ(arm->recommendedLevel, 37u);
    EXPECT_EQ(arm->heroicLevel, 60u);   // .dc test start sm-sN heroic

    Row const* cath = Find("sm-s4");
    ASSERT_NE(cath, nullptr);
    EXPECT_STREQ(cath->token, "sm-cath");
    EXPECT_NEAR(cath->x, 855.68f, 0.01f);
    EXPECT_NEAR(cath->y, 1321.50f, 0.01f);
    EXPECT_EQ(cath->recommendedLevel, 40u);
    EXPECT_EQ(cath->heroicLevel, 60u);   // .dc test start sm-sN heroic

    // Every token resolves to a wing of the map's layout.
    DungeonWingLayout const* layout = DungeonWingRegistry::Get(189);
    ASSERT_NE(layout, nullptr);
    for (char const* token : { "sm-s1", "sm-s2", "sm-s3", "sm-s4", "sm-gy", "sm-lib", "sm-arm", "sm-cath" })
    {
        Row const* row = Find(token);
        ASSERT_NE(row, nullptr) << token;
        EXPECT_NE(DungeonWingRegistry::FindWing(*layout, row->token), nullptr) << token;
    }
}

TEST(DcTestDungeonRegistryTest, BlackrockSpireRowsAreItsWings)
{
    Row const* lbrs = Find("lbrs");
    ASSERT_NE(lbrs, nullptr);
    EXPECT_EQ(lbrs->mapId, 229u);
    EXPECT_STREQ(lbrs->wing, "LBRS");
    EXPECT_EQ(lbrs->recommendedLevel, 58u);

    Row const* ubrs = Find("ubrs");
    ASSERT_NE(ubrs, nullptr);
    EXPECT_EQ(ubrs->mapId, 229u);
    EXPECT_STREQ(ubrs->wing, "UBRS");
    EXPECT_EQ(ubrs->recommendedLevel, 60u);
    // UBRS drops in the shared hall at the Dragonspine Door, not at the portal.
    EXPECT_FALSE(ubrs->x == lbrs->x && ubrs->y == lbrs->y);
}

TEST(DcTestDungeonRegistryTest, RetiredBrsTokenAliasesToLbrs)
{
    EXPECT_STREQ(DcTestDungeonRegistry::AliasTarget("brs"), "lbrs");
    EXPECT_EQ(DcTestDungeonRegistry::AliasTarget("lbrs"), nullptr);
    Row const* row = Find("brs");
    ASSERT_NE(row, nullptr);
    EXPECT_STREQ(row->token, "lbrs");

    // An alias whose target is not in the table resolves to nothing.
    std::vector<Row> const noLbrs = {
        { "deadmines", "The Deadmines", 36, -16.40f, -383.07f, 61.78f, 1.860f, 24, "" },
    };
    EXPECT_EQ(Find("brs", noLbrs), nullptr);

    // Every alias points at a real row and never shadows a live token.
    for (DcTestDungeonRegistry::Alias const& a : DcTestDungeonRegistry::Aliases())
    {
        EXPECT_NE(Find(a.to), nullptr) << a.from << " -> " << a.to;
        for (Row const& r : All())
            EXPECT_STRNE(r.token, a.from) << "alias '" << a.from << "' shadows a live row";
    }
}

TEST(DcTestDungeonRegistryTest, WingSplitMapsHaveWingTokens)
{
    // Dire Maul: three wing rows, each labelled.
    int dmRows = 0;
    for (Row const& row : All())
        if (row.mapId == 429)
        {
            ++dmRows;
            EXPECT_STRNE(row.wing, "") << row.token;
        }
    EXPECT_EQ(dmRows, 3);

    // Scarlet Monastery: four wing rows.
    int smRows = 0;
    for (Row const& row : All())
        if (row.mapId == 189)
        {
            ++smRows;
            EXPECT_STRNE(row.wing, "") << row.token;
        }
    EXPECT_EQ(smRows, 4);

    // Blackrock Spire: two wing rows.
    int brsRows = 0;
    for (Row const& row : All())
        if (row.mapId == 229)
        {
            ++brsRows;
            EXPECT_STRNE(row.wing, "") << row.token;
        }
    EXPECT_EQ(brsRows, 2);

    // Maraudon: the unlabelled whole-dungeon row plus its three dungeon-finder
    // wings — so, like the other split maps, the bare mapId is ambiguous.
    ASSERT_NE(Find("maraudon"), nullptr);
    EXPECT_STREQ(Find("maraudon")->wing, "");
    EXPECT_EQ(Find("349"), nullptr);
    int maraRows = 0;
    for (Row const& row : All())
        if (row.mapId == 349 && *row.wing)
            ++maraRows;
    EXPECT_EQ(maraRows, 3);

    // Sunken Temple: the unlabelled whole-dungeon row plus the ring, the main
    // level and the wing.
    ASSERT_NE(Find("sunk"), nullptr);
    EXPECT_STREQ(Find("sunk")->wing, "");
    EXPECT_EQ(Find("109"), nullptr);
    int sunkRows = 0;
    for (Row const& row : All())
        if (row.mapId == 109 && *row.wing)
            ++sunkRows;
    EXPECT_EQ(sunkRows, 3);
}

TEST(DcTestDungeonRegistryTest, MaraudonSectionsRunAtTheirLevelsAndHeroicAtSixty)
{
    // Each section at its Finder start and its bosses' level (Orange 46, Purple 44
    // to 46, Pristine 48; the whole run 48 from the Orange portal), heroic (the
    // rework's own, Finder 338-340) at the classic cap. `mara-pristine` spells out
    // `mara-pw`.
    namespace M = DcMaraudon;
    struct Want
    {
        char const* token;
        M::Start start;
        std::uint32_t level;
        char const* wing;
    };
    Want const rows[] = {
        { "maraudon", M::START_ORANGE, M::RUN_LEVEL_WHOLE, "" },
        { "mara-orange", M::START_ORANGE, M::RUN_LEVEL_ORANGE, "Orange" },
        { "mara-purple", M::START_PURPLE, M::RUN_LEVEL_PURPLE, "Purple" },
        { "mara-pw", M::START_PRISTINE, M::RUN_LEVEL_PRISTINE, "Pristine Waters" },
    };
    for (Want const& w : rows)
    {
        Row const* row = Find(w.token);
        ASSERT_NE(row, nullptr) << w.token;
        EXPECT_EQ(row->mapId, M::MAP_ID) << w.token;
        EXPECT_FLOAT_EQ(row->x, w.start.x) << w.token;
        EXPECT_FLOAT_EQ(row->y, w.start.y) << w.token;
        EXPECT_FLOAT_EQ(row->z, w.start.z) << w.token;
        EXPECT_FLOAT_EQ(row->o, w.start.o) << w.token;
        EXPECT_EQ(row->recommendedLevel, w.level) << w.token;
        EXPECT_EQ(row->heroicLevel, M::HEROIC_LEVEL) << w.token;
        EXPECT_STREQ(row->wing, w.wing) << w.token;
    }
    EXPECT_STREQ(DcTestDungeonRegistry::AliasTarget("mara-pristine"), "mara-pw");
    EXPECT_EQ(DcTestDungeonRegistry::AliasTarget("mara-pw"), nullptr);
}

TEST(DcTestDungeonRegistryTest, SunkenTempleRowsStartAtTheZoneInAndHeroicAtSixty)
{
    // Every row from the zone-in (both Finder starts), at its section's top boss
    // level (the ring and the main level 50, Atal'alarion 49; the whole run 50),
    // heroic (the rework's own, Finder 342-343) at the classic cap. The tokens are
    // DC-ST's own (never Stratholme's `strat`); `st` spells out the whole dungeon.
    namespace S = DcSunkenTemple;
    struct Want
    {
        char const* token;
        std::uint32_t level;
        char const* wing;
    };
    Want const rows[] = {
        { "sunk", S::RUN_LEVEL_WHOLE, "" },
        { "sunk-ring", S::RUN_LEVEL_RING, "The Ring" },
        { "sunk-main", S::RUN_LEVEL_MAIN, "Main Level" },
        { "sunk-wing", S::RUN_LEVEL_WING, "Atal'alarion" },
    };
    for (Want const& w : rows)
    {
        Row const* row = Find(w.token);
        ASSERT_NE(row, nullptr) << w.token;
        EXPECT_EQ(row->mapId, S::MAP_ID) << w.token;
        EXPECT_FLOAT_EQ(row->x, S::ZONE_IN.x) << w.token;
        EXPECT_FLOAT_EQ(row->y, S::ZONE_IN.y) << w.token;
        EXPECT_FLOAT_EQ(row->z, S::ZONE_IN.z) << w.token;
        EXPECT_FLOAT_EQ(row->o, S::ZONE_IN.o) << w.token;
        EXPECT_EQ(row->recommendedLevel, w.level) << w.token;
        EXPECT_EQ(row->heroicLevel, S::HEROIC_LEVEL) << w.token;
        EXPECT_STREQ(row->wing, w.wing) << w.token;
    }
    EXPECT_EQ(S::RUN_LEVEL_RING, 50u);
    EXPECT_EQ(S::RUN_LEVEL_MAIN, 50u);
    EXPECT_EQ(S::RUN_LEVEL_WING, 49u);
    EXPECT_EQ(S::RUN_LEVEL_WHOLE, 50u);
    EXPECT_EQ(S::HEROIC_LEVEL, 60u);
    EXPECT_STREQ(DcTestDungeonRegistry::AliasTarget("st"), "sunk");
    EXPECT_EQ(DcTestDungeonRegistry::AliasTarget("sunk"), nullptr);
}

TEST(DcTestDungeonRegistryTest, UnknownLookupsReturnNull)
{
    EXPECT_EQ(Find(""), nullptr);
    EXPECT_EQ(Find("naxxramas"), nullptr);
    EXPECT_EQ(Find("0"), nullptr);
    EXPECT_EQ(Find("99999"), nullptr);
    EXPECT_EQ(Find("36x"), nullptr);
}

// ---- scenarios (Karazhan chess plan, T1) -----------------------------------------

namespace
{
    using DcTestDungeonRegistry::InstanceDataEquals;
    using DcTestDungeonRegistry::IsScenario;
    using DcTestDungeonRegistry::PredicateHolds;
    using DcTestDungeonRegistry::ScenarioSidecarFields;
    using DcTestDungeonRegistry::SuccessPredicate;
    using DcTestDungeonRegistry::ValidateScenario;

    // A test-only catalogue: one parent on map 532, a well-formed scenario of
    // it (the shape T2's kara-chess row will have), and a second map's row so
    // a cross-map parent can be refused. The scenario is spelled positionally
    // exactly as a real row in All() would be.
    std::vector<Row> ScenarioFixture()
    {
        return {
            { "kara", "Karazhan", 532, -11100.00f, -2003.98f, 49.89f, 0.577f, 70, "" },
            { "gruul", "Gruul's Lair", 565, 62.78f, 35.46f, -3.98f, 1.418f, 70, "" },
            { "kara-chess", "Karazhan: Chess", 532, -11109.8f, -1852.8f, 221.1f, 0.f, 70, "", 0,
              "kara", {22520}, InstanceDataEquals(8, 3), 60, 1800, 300 },
        };
    }

    Row ChessRow() { return ScenarioFixture()[2]; }
}

TEST(DcTestDungeonRegistryTest, EveryCatalogueScenarioValidates)
{
    // No live roster here (BossSpawnIndex needs the world DB), so this pins
    // the row shape; the harness re-validates against the live roster at start.
    for (Row const& row : All())
        EXPECT_EQ(ValidateScenario(row, All()), "") << row.token;
}

TEST(DcTestDungeonRegistryTest, WellFormedScenarioValidates)
{
    std::vector<Row> const rows = ScenarioFixture();
    std::vector<std::uint32_t> const roster = {15550, 15687, 16457, 22520, 15690};
    EXPECT_TRUE(IsScenario(rows[2]));
    EXPECT_FALSE(IsScenario(rows[0]));
    EXPECT_EQ(ValidateScenario(rows[2], rows), "");
    EXPECT_EQ(ValidateScenario(rows[2], rows, &roster), "");
}

TEST(DcTestDungeonRegistryTest, ScenarioFocusMustBeOnTheParentRoster)
{
    std::vector<Row> const rows = ScenarioFixture();
    std::vector<std::uint32_t> const roster = {15550, 15687};
    EXPECT_NE(ValidateScenario(rows[2], rows, &roster).find("22520"), std::string::npos);
}

TEST(DcTestDungeonRegistryTest, MalformedScenariosAreRefused)
{
    std::vector<Row> rows = ScenarioFixture();

    Row r = ChessRow();
    r.scenarioOf = "naxx";
    EXPECT_NE(ValidateScenario(r, rows), "");  // unknown parent

    r = ChessRow();
    r.scenarioOf = "gruul";
    EXPECT_NE(ValidateScenario(r, rows), "");  // parent on another map

    r = ChessRow();
    r.scenarioOf = "kara-chess";
    EXPECT_NE(ValidateScenario(r, rows), "");  // its own parent

    r = ChessRow();
    r.focusEntries.clear();
    EXPECT_NE(ValidateScenario(r, rows), "");  // nothing to focus on

    r = ChessRow();
    r.focusEntries = {22520, 22520};
    EXPECT_NE(ValidateScenario(r, rows), "");  // duplicate focus

    r = ChessRow();
    r.focusEntries = {0};
    EXPECT_NE(ValidateScenario(r, rows), "");

    r = ChessRow();
    r.success = InstanceDataEquals(0, 3);
    EXPECT_NE(ValidateScenario(r, rows), "");  // predicate names no data id

    r = ChessRow();
    r.success = SuccessPredicate{};
    EXPECT_NE(ValidateScenario(r, rows), "");  // grace without a predicate
    r.successGraceS = 0;
    EXPECT_EQ(ValidateScenario(r, rows), "");  // focus-only scenario is fine

    r = ChessRow();
    r.heroicLevel = 70;
    EXPECT_NE(ValidateScenario(r, rows), "");  // no heroic: its parent (kara) offers none

    // A scenario of a scenario.
    rows.push_back(ChessRow());
    rows.back().token = "kara-chess-2";
    rows.back().scenarioOf = "kara-chess";
    EXPECT_NE(ValidateScenario(rows.back(), rows), "");

    // Scenario knobs on a full-dungeon row.
    Row plain = rows[0];
    plain.focusEntries = {22520};
    EXPECT_NE(ValidateScenario(plain, rows), "");
}

TEST(DcTestDungeonRegistryTest, NumericLookupIgnoresScenarios)
{
    std::vector<Row> const rows = ScenarioFixture();
    // 532 has the parent AND a scenario; the number still means the parent.
    Row const* hit = Find("532", rows);
    ASSERT_NE(hit, nullptr);
    EXPECT_STREQ(hit->token, "kara");
    // The scenario is reachable by its token.
    Row const* chess = Find("kara-chess", rows);
    ASSERT_NE(chess, nullptr);
    EXPECT_TRUE(IsScenario(*chess));

    // A map whose only row is a scenario has no numeric match at all.
    std::vector<Row> const orphan = {rows[2]};
    EXPECT_EQ(Find("532", orphan), nullptr);
    EXPECT_NE(Find("kara-chess", orphan), nullptr);
}

TEST(DcTestDungeonRegistryTest, InstanceDataPredicate)
{
    SuccessPredicate const p = InstanceDataEquals(8, 3);
    EXPECT_TRUE(p.IsSet());
    EXPECT_TRUE(PredicateHolds(p, 3));
    EXPECT_FALSE(PredicateHolds(p, 1));
    EXPECT_EQ(DcTestDungeonRegistry::DescribePredicate(p), "instanceData(8)==3");

    // An unset predicate never holds — it means "wait for all-cleared".
    SuccessPredicate const none;
    EXPECT_FALSE(none.IsSet());
    EXPECT_FALSE(PredicateHolds(none, 0));
    EXPECT_EQ(DcTestDungeonRegistry::DescribePredicate(none), "");
}

TEST(DcTestDungeonRegistryTest, ScenarioSidecarShape)
{
    // The fragment the Test Deck's catalogue parses (GET /api/testdungeons).
    EXPECT_EQ(ScenarioSidecarFields(ChessRow()),
              ",\"scenario\":true,\"scenarioOf\":\"kara\",\"focus\":[22520],"
              "\"success\":\"instanceData(8)==3\",\"successGraceS\":60,"
              "\"overallTimeoutS\":1800,\"noProgressS\":300");
    // A plain row adds nothing, so its sidecar object is byte-identical to
    // what it was before scenarios existed.
    EXPECT_EQ(ScenarioSidecarFields(ScenarioFixture()[0]), "");
}

// Razorfen Kraul: the bosses are level 27 (s7 #18 A; the row was 30), heroic 60.
// Two rows on map 47 whose token is the run wing: the main route ("rfk", Finder
// 16 / 335) and the lower caves ("rfk-lower", the Tainted Blood alone), both from
// the zone-in (area trigger 244's target). A bare map id names no row.
TEST(DcTestDungeonRegistryTest, RazorfenKraulRunsAtTwentySevenOnTheMainRouteAndTheLowerCaves)
{
    namespace K = DcRazorfenKraul;
    for (char const* token : { "rfk", "rfk-lower" })
    {
        Row const* row = Find(token);
        ASSERT_NE(row, nullptr) << token;
        EXPECT_EQ(row->mapId, K::MAP_ID) << token;
        EXPECT_EQ(row->recommendedLevel, K::RUN_LEVEL) << token;
        EXPECT_EQ(row->heroicLevel, K::HEROIC_LEVEL) << token;
        EXPECT_EQ(row->noProgressS, 0u) << token;
        EXPECT_EQ(row->overallTimeoutS, 0u) << token;
        EXPECT_FALSE(DcTestDungeonRegistry::IsScenario(*row)) << token;
        EXPECT_NEAR(row->x, K::ZONE_IN.x, 0.01f) << token;
        EXPECT_NEAR(row->y, K::ZONE_IN.y, 0.01f) << token;
        EXPECT_NEAR(row->z, K::ZONE_IN.z, 0.01f) << token;
        EXPECT_NEAR(row->o, K::ZONE_IN.o, 0.001f) << token;
        ASSERT_NE(DungeonWingRegistry::Get(K::MAP_ID), nullptr);
        DungeonWing const* wing = DungeonWingRegistry::FindWing(*DungeonWingRegistry::Get(K::MAP_ID), token);
        ASSERT_NE(wing, nullptr) << token;
        EXPECT_EQ(wing->token, token);
    }
    EXPECT_STREQ(Find("rfk")->wing, "");
    EXPECT_STREQ(Find("rfk-lower")->wing, "the lower caves");
    EXPECT_EQ(Find("47"), nullptr);   // two rows: a token is required
}
