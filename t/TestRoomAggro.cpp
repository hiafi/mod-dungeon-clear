/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include <algorithm>
#include <cmath>
#include <vector>

#include "gtest/gtest.h"
#include "Ai/Dungeon/DungeonClear/Data/RoomAggroRegistry.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DireMaulData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonEventTables.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/MaraudonData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/StockadeData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/RazorfenDownsData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/RazorfenKraulData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/SunkenTempleData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/WailingCavernsData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/ZulGurubData.h"
#include "Ai/Dungeon/DungeonClear/Util/DcEngageGeometry.h"

// --- Find -----------------------------------------------------------------

TEST(RoomAggroRegistryTest, FindsFlaggedBoss)
{
    RoomAggroBoss const* b = RoomAggroRegistry::Find(557, 18341);  // Pandemonius
    ASSERT_NE(b, nullptr);
    EXPECT_EQ(b->bossEntry, 18341u);
    EXPECT_FLOAT_EQ(b->radius, 70.0f);
}

// Pandemonius mirrors boss_pandemonius::PullRoom(): the three room-add entries
// AND the ROOM_EXIT(-145) < Y < ROOM_ENTERANCE(-50) corridor. The Y band keeps
// the room-clear off the adds standing behind him toward Tavarok (Y <= -145),
// which the script never force-pulls.
TEST(RoomAggroRegistryTest, PandemoniusHasRoomAddWhitelistAndYBand)
{
    RoomAggroBoss const* b = RoomAggroRegistry::Find(557, 18341);
    ASSERT_NE(b, nullptr);
    EXPECT_EQ(b->memberEntries,
              (std::vector<uint32>{18309, 18311, 18313}));
    ASSERT_TRUE(b->hasYBand);
    EXPECT_FLOAT_EQ(b->minY, -145.0f);
    EXPECT_FLOAT_EQ(b->maxY, -50.0f);

    // An add in the corridor is room trash; the same add behind the boss
    // (Y <= -145) or in front of the entrance (Y >= -50) is outside the pull.
    EXPECT_TRUE(RoomAggroRegistry::InRoomBand(*b, -97.0f));   // mid-room
    EXPECT_FALSE(RoomAggroRegistry::InRoomBand(*b, -160.0f)); // behind, toward Tavarok
    EXPECT_FALSE(RoomAggroRegistry::InRoomBand(*b, -30.0f));  // in front of the room
    // Strict bounds, matching the script's < / > guards.
    EXPECT_FALSE(RoomAggroRegistry::InRoomBand(*b, -145.0f));
    EXPECT_FALSE(RoomAggroRegistry::InRoomBand(*b, -50.0f));
}

// A boss with no Y band (every row but Pandemonius) admits any world Y.
TEST(RoomAggroRegistryTest, NoYBandAdmitsAnyWorldY)
{
    RoomAggroBoss boss{555, 18667, 100.0f, {}};  // Blackheart — no band
    ASSERT_FALSE(boss.hasYBand);
    EXPECT_TRUE(RoomAggroRegistry::InRoomBand(boss, 0.0f));
    EXPECT_TRUE(RoomAggroRegistry::InRoomBand(boss, -9999.0f));
    EXPECT_TRUE(RoomAggroRegistry::InRoomBand(boss, 9999.0f));
}

TEST(RoomAggroRegistryTest, UnflaggedBossReturnsNull)
{
    // Right map, wrong entry.
    EXPECT_EQ(RoomAggroRegistry::Find(557, 99999), nullptr);
    // Right entry, wrong map (registry is keyed by both).
    EXPECT_EQ(RoomAggroRegistry::Find(0, 18341), nullptr);
}

TEST(RoomAggroRegistryTest, MultiWingMapIsKeyedByEntry)
{
    // SM's four wings share map 189; a row names its boss, not the map.
    EXPECT_NE(RoomAggroRegistry::Find(189, 6489), nullptr);    // Ironspine (Graveyard)
    EXPECT_NE(RoomAggroRegistry::Find(189, 300940), nullptr);  // Crell (Armory)
    EXPECT_EQ(RoomAggroRegistry::Find(189, 6487), nullptr);    // Doan (sealed, no room)
}

// The rework's wave 1 rooms (DcScarletMonastery::*_ROOM_*). Distances are the
// live-DB spawns (2026-11-20) measured from each boss's rework spot. The value
// counts a unit as room trash when it is within the radius, inside the Y band
// and outside the pull-out ring (the ring that comes with the boss); every row
// with a pull-out radius also forces the advanced pull-to-camp.
namespace
{
    // A unit `d` yd from the boss, as DungeonClearRoomTrashValue judges it.
    bool ScarletKept(RoomAggroBoss const& row, float d, float y)
    {
        return RoomAggroRegistry::InRoomBand(row, y) &&
               RoomAggroRegistry::IsRoomTrash(row, /*any hostile*/ 4540, d, row.pullOutRadius);
    }
}

TEST(RoomAggroRegistryTest, ScarletIronspineClearsHisLawnButThePhantasm)
{
    namespace S = DcScarletMonastery;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(S::MAP_ID, S::NPC_IRONSPINE);
    ASSERT_NE(r, nullptr);
    EXPECT_FLOAT_EQ(r->radius, S::IRONSPINE_ROOM_RADIUS);
    EXPECT_FLOAT_EQ(r->pullOutRadius, S::IRONSPINE_PULL_OUT_RADIUS);
    EXPECT_FALSE(r->hasYBand);
    // STAGE-D2: the Phantasm 39873 2.5yd off his home (wander 3) comes with him.
    EXPECT_FALSE(ScarletKept(*r, 2.5f + 3.0f, 1283.1f));
    // Everything else within 30yd dies first: the Unfettered Spirit packs
    // 22.8-30yd (wander 3-5) and the Anguished Dead 39880 at 30.8yd.
    for (float d : { 22.8f - 3.0f, 24.4f, 25.1f - 5.0f, 27.5f, 30.0f, 30.8f })
        EXPECT_TRUE(ScarletKept(*r, d, 1300.0f)) << d;
}

TEST(RoomAggroRegistryTest, ScarletCouncilClearsItsLawnSpot)
{
    namespace S = DcScarletMonastery;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(S::MAP_ID, S::NPC_FALLEN_CHAMPION);
    ASSERT_NE(r, nullptr);
    EXPECT_FLOAT_EQ(r->radius, S::COUNCIL_ROOM_RADIUS);
    EXPECT_FLOAT_EQ(r->pullOutRadius, S::COUNCIL_PULL_OUT_RADIUS);
    // Azshir is the second council anchor and a roster boss, never a room-aggro
    // boss of his own: one pre-clear per pull.
    EXPECT_EQ(RoomAggroRegistry::Find(S::MAP_ID, S::NPC_AZSHIR), nullptr);
    // The Anguished Dead 39899 14.6yd out comes with them; 39891 (18yd, wander 3),
    // the Unfettered Spirits 24.2-29yd and the Anguished Dead 39900 (29.8yd) die
    // first.
    EXPECT_FALSE(ScarletKept(*r, 14.6f, 1362.8f));
    for (float d : { 18.0f, 24.2f, 25.8f, 29.0f, 29.8f })
        EXPECT_TRUE(ScarletKept(*r, d, 1340.0f)) << d;
}

TEST(RoomAggroRegistryTest, ScarletLokseyClearsTheKennelHall)
{
    namespace S = DcScarletMonastery;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(S::MAP_ID, S::NPC_LOKSEY);
    ASSERT_NE(r, nullptr);
    EXPECT_FLOAT_EQ(r->radius, S::LOKSEY_ROOM_RADIUS);
    // The hall starts 35yd from his alcove: the computed sphere excludes only his
    // own hounds, so no pull-out ring and no forced advanced pull.
    EXPECT_FLOAT_EQ(r->pullOutRadius, 0.0f);
    // The computed sphere at an even level: detection 20 + both reaches 1.5 +
    // AggroRangeMargin 2 + RoomAggroPathPadding 3 (DcEngageGeometry::AggroReachYards).
    float const sphere = 20.0f + 1.5f + 1.5f + 2.0f + 3.0f;
    // The hall's packs (R-1-LIB m3): Gallant 40081 (34.9), Beastmaster 40078
    // (47.4), the NE pack 40068 / 40058 / 40070 by the pups' entry (86-86.6), the
    // SE Gallants 40075 / 40076 (87.4 / 90.5).
    for (float d : { 34.9f, 47.4f, 62.8f, 69.3f, 80.7f, 86.6f, 87.4f, 90.5f })
        EXPECT_TRUE(RoomAggroRegistry::IsRoomTrash(*r, 4288, d, sphere)) << d;
    // Outside the hall: the Gallant 40061 north of the NE entry (98.5yd) and Kell's
    // long hall (105yd and on).
    EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(*r, 4287, 98.5f, sphere));
    EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(*r, 4287, 105.0f, sphere));
}

TEST(RoomAggroRegistryTest, ScarletKellClearsTheCaseSpotsNotTheReadingHall)
{
    namespace S = DcScarletMonastery;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(S::MAP_ID, S::NPC_KELL);
    ASSERT_NE(r, nullptr);
    EXPECT_FLOAT_EQ(r->radius, S::KELL_ROOM_RADIUS);
    EXPECT_FLOAT_EQ(r->pullOutRadius, S::KELL_PULL_OUT_RADIUS);
    ASSERT_TRUE(r->hasYBand);
    EXPECT_FLOAT_EQ(r->minY, S::KELL_ROOM_MIN_Y);
    EXPECT_FLOAT_EQ(r->maxY, S::KELL_ROOM_MAX_Y);
    // His three Diviners in the aisle (7.9 / 11.2 / 11.6yd) come with him.
    EXPECT_FALSE(ScarletKept(*r, 7.9f, -335.2f));
    EXPECT_FALSE(ScarletKept(*r, 11.6f, -332.6f));
    // The case-spot trash dies first: the Monk 40084 1.4yd from the north skull
    // case (27.9yd), the Diviner 40085 by the east skull case (23.5), the
    // Gallant 40074 (23.8), the Chaplain 40055 (25.2), and the bay rows out to
    // the Diviner 40056 (36.3yd, y -303).
    EXPECT_TRUE(ScarletKept(*r, 27.9f, -312.4f));
    EXPECT_TRUE(ScarletKept(*r, 23.5f, -336.3f));
    EXPECT_TRUE(ScarletKept(*r, 23.8f, -310.1f));
    EXPECT_TRUE(ScarletKept(*r, 25.2f, -304.4f));
    EXPECT_TRUE(ScarletKept(*r, 36.3f, -303.0f));
    // The reading hall's Monk 40094 (35.6yd, y -363.6) is Hollis Grey's room, and
    // the Adepts beyond the north door (y -286) are nobody's.
    EXPECT_FALSE(ScarletKept(*r, 35.6f, -363.6f));
    EXPECT_FALSE(ScarletKept(*r, 36.0f, -286.0f));
}

TEST(RoomAggroRegistryTest, ScarletHollisGreyClearsTheReadingHall)
{
    namespace S = DcScarletMonastery;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(S::MAP_ID, S::NPC_HOLLIS_GREY);
    ASSERT_NE(r, nullptr);
    EXPECT_FLOAT_EQ(r->radius, S::HOLLIS_GREY_ROOM_RADIUS);
    EXPECT_FLOAT_EQ(r->pullOutRadius, S::HOLLIS_GREY_PULL_OUT_RADIUS);
    // STAGE-D7: the Diviner 40103 (8.7yd) and the Monk 40102 (11.5yd) come with him.
    EXPECT_FALSE(ScarletKept(*r, 8.7f, -386.9f));
    EXPECT_FALSE(ScarletKept(*r, 11.5f, -386.5f));
    // The other ten die first, 14.4-31.7yd (the computed ~28yd sphere would have
    // kept only the far four).
    for (float d : { 14.4f, 15.8f, 20.0f, 20.1f, 22.2f, 25.7f, 27.8f, 29.8f, 30.8f, 31.7f })
        EXPECT_TRUE(ScarletKept(*r, d, -390.0f)) << d;
}

TEST(RoomAggroRegistryTest, ScarletVishasThalnosAndDoanPullNoRoom)
{
    namespace S = DcScarletMonastery;
    for (uint32 entry : { S::NPC_VISHAS, S::NPC_THALNOS, S::NPC_DOAN })
        EXPECT_EQ(RoomAggroRegistry::Find(S::MAP_ID, entry), nullptr) << entry;
}

// Wave 2 (DC-2). Live-DB spawns 2026-11-20 measured from the rev spawns.
TEST(RoomAggroRegistryTest, ScarletCrellClearsTheWholeStoreroom)
{
    namespace S = DcScarletMonastery;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(S::MAP_ID, S::NPC_CRELL);
    ASSERT_NE(r, nullptr);
    EXPECT_FLOAT_EQ(r->radius, S::CRELL_ROOM_RADIUS);
    EXPECT_FLOAT_EQ(r->pullOutRadius, S::CRELL_PULL_OUT_RADIUS);
    EXPECT_FALSE(r->hasYBand);
    // STAGE-D9: clear the storeroom first. The Guardsman 40149 (10.4yd) and the
    // Protector 89059 (11.0yd) by the anvil die first, and so does the patrol
    // 40151 at its south end (18.3yd). At its north end, past the anvil (7.9yd),
    // it is inside the ring for a moment and would come with him.
    for (float d : { 10.4f, 11.0f, 18.3f, 21.0f, 21.2f, 25.4f, 28.2f, 28.9f, 29.7f, 31.9f, 32.5f, 33.4f,
                     33.5f, 36.5f })
        EXPECT_TRUE(ScarletKept(*r, d, -390.0f)) << d;
    EXPECT_FALSE(ScarletKept(*r, 7.9f, -382.8f));
    // R-2-FW MN-1: his detection range is 9 (crell.py CRELL_DETECTION_RANGE, F-2c). The pull-out ring stays inside
    // it, so the two by the anvil are kept, and a non-zero ring forces the advanced pull: the tank tags them from
    // outside his live aggro sphere and drags them to a camp, never fighting them beside him.
    EXPECT_LE(S::CRELL_PULL_OUT_RADIUS, 9.0f);
    EXPECT_GT(r->pullOutRadius, 0.0f);
    // The Protector 89062 past the east strip's south end (43.3yd) is route trash.
    EXPECT_FALSE(ScarletKept(*r, 43.3f, -427.4f));
}

TEST(RoomAggroRegistryTest, ScarletHaldenIsPulledAlone)
{
    namespace S = DcScarletMonastery;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(S::MAP_ID, S::NPC_HALDEN);
    ASSERT_NE(r, nullptr);
    EXPECT_FLOAT_EQ(r->radius, S::HALDEN_ROOM_RADIUS);
    EXPECT_FLOAT_EQ(r->pullOutRadius, S::HALDEN_PULL_OUT_RADIUS);
    // STAGE-D10: his five chamber soldiers (Protector 89075, Defenders 89074 /
    // 89077 / 89076, Myrmidon 89078) and the six in the necks and side rooms die
    // first. His detection range is 10: the pull-out ring stays inside it.
    EXPECT_LT(S::HALDEN_PULL_OUT_RADIUS, 10.0f);
    for (float d : { 11.3f, 11.4f, 12.9f, 17.5f, 17.9f, 19.6f, 25.5f, 26.2f, 27.3f, 27.6f, 27.7f })
        EXPECT_TRUE(ScarletKept(*r, d, -400.0f)) << d;
    // The far ends of the south band and the north room (29-35yd) are route trash.
    EXPECT_FALSE(ScarletKept(*r, 29.0f, -378.8f));
}

TEST(RoomAggroRegistryTest, ScarletThorneClearsTheGarden)
{
    namespace S = DcScarletMonastery;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(S::MAP_ID, S::NPC_THORNE);
    ASSERT_NE(r, nullptr);
    EXPECT_FLOAT_EQ(r->radius, S::THORNE_ROOM_RADIUS);
    EXPECT_FLOAT_EQ(r->pullOutRadius, S::THORNE_PULL_OUT_RADIUS);
    // STAGE-D12: the Centurion 39958 (20.7yd, random movement 3) and the Defender
    // 39962 (22.7yd) would drag him in; they die first even wandered 3yd closer.
    EXPECT_TRUE(ScarletKept(*r, 20.7f - 3.0f, 1378.6f));
    EXPECT_TRUE(ScarletKept(*r, 22.7f - 3.0f, 1421.9f));
    // The rest of the garden: Centurion 39959 (27.8), the west entry's Myrmidons
    // 39954 / 39965 (27.9 / 28.2) and Sorcerer 39951 (30.9), the Myrmidon 39948
    // (35.6), the moved Centurion 39953 (39.0) and the Sorcerer 39966 (39.7).
    for (float d : { 27.8f, 27.9f, 28.2f, 30.9f, 35.6f, 39.0f, 39.7f })
        EXPECT_TRUE(ScarletKept(*r, d, 1400.0f)) << d;
}

TEST(RoomAggroRegistryTest, ScarletCathedralLostItsStockRoomPull)
{
    namespace S = DcScarletMonastery;
    // The stock CATHEDRAL_PULL_RANGE rows are gone (D13: never pull Mograine; the
    // nave is empty), and nothing stands within 37yd of Herod's pit.
    EXPECT_EQ(RoomAggroRegistry::Find(S::MAP_ID, S::NPC_MOGRAINE), nullptr);
    EXPECT_EQ(RoomAggroRegistry::Find(S::MAP_ID, S::NPC_WHITEMANE), nullptr);
    EXPECT_EQ(RoomAggroRegistry::Find(S::MAP_ID, S::NPC_HEROD), nullptr);
}

// Scholomance has NO room-aggro row any more. The Marduk / Vectus students
// (10475) are unattackable props in the reworked dungeon, so there is no room to
// pre-clear; the linked pair is a plain merged roster boss (see
// ScholomanceEvents.cpp). Assert it so a re-add is a deliberate choice.
TEST(RoomAggroRegistryTest, ScholomanceHasNoRoomAggroEntry)
{
    EXPECT_EQ(RoomAggroRegistry::Find(289, 10432), nullptr);  // Vectus
    EXPECT_EQ(RoomAggroRegistry::Find(289, 10433), nullptr);  // Marduk Blackpool
    EXPECT_EQ(RoomAggroRegistry::Find(289, 10475), nullptr);  // Scholomance Student
}

// Mechano-Lord Capacitus (Mechanar, 554) no longer has a room-aggro entry: the
// boss order was changed to Gyro-Kill -> Capacitus -> Iron-Hand, so the tank
// approaches his pit from the NW and the SE Driller pack falls on the post-boss
// walk down to Iron-Hand (plain trash-clear), removing the reason for the
// pre-clear. Assert the entry is gone so a re-add is a deliberate choice.
TEST(RoomAggroRegistryTest, MechanarCapacitusHasNoRoomAggroEntry)
{
    EXPECT_EQ(RoomAggroRegistry::Find(554, 19219), nullptr);
}

// Gilnid (Deadmines, 36) is flagged NOT because he force-pulls his room — his whole
// script is a Molten Metal cast, a yell and a door — but because the goblin foundry
// cannot be decomposed into packs: 19 level-18 ELITES standing 7.1-57.6yd from him,
// 17 of which chain together at a same-level elite's ~20yd aggro radius. The pull
// governor's 6yd-spread / 10yd-assist windows read that as "estimated 2" and Leeroy
// the room, then Gilnid joins the pile (tp-20260815-171416-1: 5 of 20 runs wiped
// there, status alternating boss/trash every 1-2s). radius 60 covers all 19; 50
// would strand the three western-most at 52.0 / 55.3 / 57.6yd.
TEST(RoomAggroRegistryTest, DeadminesGilnidPreClearsTheFoundry)
{
    RoomAggroBoss const* gilnid = RoomAggroRegistry::Find(36, 1763);
    ASSERT_NE(gilnid, nullptr);
    EXPECT_FLOAT_EQ(gilnid->radius, 60.0f);
    // Any hostile in the room — the foundry is a mixed Craftsman/Engineer floor and
    // the safe over-approximation is the documented default for a row like this.
    EXPECT_TRUE(gilnid->memberEntries.empty());
    EXPECT_FALSE(gilnid->hasYBand);
    // No overrides: the computed boss sphere already excludes the two Craftsmen at
    // 7.1/9.2yd (they come with the boss) and admits everything past it as trash.
    EXPECT_FLOAT_EQ(gilnid->pullOutRadius, 0.0f);
    EXPECT_FLOAT_EQ(gilnid->skirtRadius, 0.0f);
    EXPECT_FLOAT_EQ(RoomAggroRegistry::SkirtOverride(36, 1763), 0.0f);
    // The room members are room, not bosses.
    EXPECT_EQ(RoomAggroRegistry::Find(36, 1731), nullptr);  // Goblin Craftsman
    EXPECT_EQ(RoomAggroRegistry::Find(36, 622), nullptr);   // Goblin Engineer
}

// Emperor Dagran Thaurissan (BRD, 230), reworked: no CallForHelp, so the room
// clear only takes the floor packs flanking the throne (<= 29.9yd from him) and
// leaves the balconies (>= 39.6yd), which no longer answer his pull. A plain
// sphere: no balcony detour, no boss-side ordering, no overrides.
TEST(RoomAggroRegistryTest, BrdEmperorClearsOnlyTheThroneFloor)
{
    RoomAggroBoss const* emperor = RoomAggroRegistry::Find(230, 9019);
    ASSERT_NE(emperor, nullptr);
    EXPECT_GT(emperor->radius, 29.9f);
    EXPECT_LT(emperor->radius, 39.6f);
    EXPECT_TRUE(emperor->memberEntries.empty());
    EXPECT_FALSE(emperor->detourReachable) << "the balconies are not his room any more";
    EXPECT_FLOAT_EQ(emperor->bossSideLastRadius, 0.0f);
    EXPECT_FLOAT_EQ(emperor->pullOutRadius, 0.0f);
    EXPECT_FLOAT_EQ(emperor->skirtRadius, 0.0f);
    EXPECT_FALSE(emperor->hasCampBox);
    EXPECT_FALSE(emperor->hasYBand);
    // Moira (4.4yd, inside his aggro sphere) comes with his pull; no row of her own.
    EXPECT_EQ(RoomAggroRegistry::Find(230, 8929), nullptr);

    RoomAggroBoss const* gilnid = RoomAggroRegistry::Find(36, 1763);
    ASSERT_NE(gilnid, nullptr);
    EXPECT_FALSE(gilnid->detourReachable);
    EXPECT_FLOAT_EQ(gilnid->bossSideLastRadius, 0.0f);
}

// Nethermancer Sepethrea (Mechanar, 554) IS a room-aggro boss: her chamber holds
// three elite trash groups pre-cleared and dragged back toward the entrance before
// the pull. radius 70 covers the farthest (Pack A ~67yd); pullOutRadius 14 shrinks
// the room-trash exclusion so Pack B — parked ~17yd out, inside her ~28yd real
// aggro sphere — is KEPT as clearable trash instead of coming with the boss.
// Gundrak Slad'ran. Every entry in this room reads hostile, so the whitelist is
// not about the neutral-member bypass here -- it exists to keep two non-threats
// OUT: the 86 level-1 Fanged Pit Vipers (neutral faction 7, they never aggro on
// proximity, and sweeping them went badly live) and the Drakkari Frenzy that sit
// inside the radius but ~20yd DOWN in the moat, which the party cannot walk to.
TEST(RoomAggroRegistryTest, GundrakSladranClearsTheSnakePit)
{
    RoomAggroBoss const* sladran = RoomAggroRegistry::Find(604, 29304);
    ASSERT_NE(sladran, nullptr);
    EXPECT_FLOAT_EQ(sladran->radius, 75.0f);

    // The room is the nine elites, and nothing else.
    EXPECT_EQ(sladran->memberEntries, (std::vector<uint32>{29774, 29768}));
    EXPECT_TRUE(RoomAggroRegistry::IsMemberEntry(*sladran, 29774));   // Spitting Cobra
    EXPECT_TRUE(RoomAggroRegistry::IsMemberEntry(*sladran, 29768));   // Unyielding Constrictor
    EXPECT_FALSE(RoomAggroRegistry::IsMemberEntry(*sladran, 29630));  // Fanged Pit Viper — ignored
    EXPECT_FALSE(RoomAggroRegistry::IsMemberEntry(*sladran, 29834));  // Drakkari Frenzy — in the moat
    EXPECT_FALSE(RoomAggroRegistry::IsMemberEntry(*sladran, 29682));  // Slad'ran Summon Target
    EXPECT_FALSE(RoomAggroRegistry::IsMemberEntry(*sladran, 13321));  // Frog

    // No Y band and no overrides — the room is a plain radius sphere.
    EXPECT_FALSE(sladran->hasYBand);
    EXPECT_FLOAT_EQ(sladran->pullOutRadius, 0.0f);
    EXPECT_FLOAT_EQ(sladran->skirtRadius, 0.0f);
    EXPECT_FLOAT_EQ(RoomAggroRegistry::SkirtOverride(604, 29304), 0.0f);

    float const sphere = 28.0f;  // ~aggro + reaches + margin + padding

    // The radius is sized off the PATROL envelope, not the spawn rows: constrictor
    // guid 127014 walks path 1270140 out to 69.9yd. A radius cut to the 62.0yd
    // farthest SPAWN would drop it at the far end of its path and call the room
    // clear while it was still walking back.
    EXPECT_TRUE(RoomAggroRegistry::IsRoomTrash(*sladran, 29768, 69.9f, sphere));

    // ...and still stops short of the next room's mobs of the same two entries.
    EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(*sladran, 29774, 79.5f, sphere));
    EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(*sladran, 29768, 88.9f, sphere));

    // A pit viper is not room trash at any distance, even well inside the radius.
    EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(*sladran, 29630, 40.0f, sphere));

    // The closest Spitting Cobra (26.9yd) falls inside the boss sphere and comes
    // with the pull; the closest Constrictor (29.9yd) is clearable room trash.
    EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(*sladran, 29774, 26.9f, sphere));
    EXPECT_TRUE(RoomAggroRegistry::IsRoomTrash(*sladran, 29768, 29.9f, sphere));

    // Only Slad'ran is flagged on 604; the room entries are room, not bosses.
    EXPECT_EQ(RoomAggroRegistry::Find(604, 29630), nullptr);
    EXPECT_EQ(RoomAggroRegistry::Find(604, 29774), nullptr);
}

TEST(RoomAggroRegistryTest, MechanarSepethreaHasPullOutRoom)
{
    RoomAggroBoss const* sep = RoomAggroRegistry::Find(554, 19221);
    ASSERT_NE(sep, nullptr);
    EXPECT_FLOAT_EQ(sep->radius, 70.0f);
    EXPECT_TRUE(sep->memberEntries.empty());   // any hostile in the chamber
    EXPECT_FALSE(sep->hasYBand);
    EXPECT_GT(sep->pullOutRadius, 0.0f);        // the coupled shrink is set
    EXPECT_LT(sep->pullOutRadius, 17.0f);       // below Pack B's nearest member (17.3yd)
    // The fight-standoff skirt is WIDENED past her raw ~28yd sphere so the dragged
    // pack is fought clear of her aggro/CallForHelp (and the open floor her Raging
    // Flames roam), yet stays DECOUPLED from the exclusion (pullOutRadius).
    EXPECT_GT(sep->skirtRadius, 28.0f);
    EXPECT_GT(sep->skirtRadius, sep->pullOutRadius);
}

// SkirtOverride returns the row's widened skirt for a flagged boss and 0 elsewhere,
// so RoomAggroSphereRadius (which maxes the computed sphere against it) widens ONLY
// for the flagged boss. Pandemonius carries no override -> 0 (computed sphere alone).
TEST(RoomAggroRegistryTest, SkirtOverrideOnlyForFlaggedRow)
{
    EXPECT_FLOAT_EQ(RoomAggroRegistry::SkirtOverride(554, 19221),
                    RoomAggroRegistry::Find(554, 19221)->skirtRadius);
    EXPECT_FLOAT_EQ(RoomAggroRegistry::SkirtOverride(557, 18341), 0.0f);  // Pandemonius: none
    EXPECT_FLOAT_EQ(RoomAggroRegistry::SkirtOverride(554, 12345), 0.0f);  // not a room boss
}

// The widened skirt must NOT change Pack B's room-trash membership: that reads
// pullOutRadius (14yd), never the skirt. Pack B at 17.3yd is still KEPT even though
// it now sits well inside the 40yd skirt.
TEST(RoomAggroRegistryTest, MechanarSepethreaSkirtDoesNotReclassifyPackB)
{
    RoomAggroBoss const* sep = RoomAggroRegistry::Find(554, 19221);
    ASSERT_NE(sep, nullptr);
    ASSERT_GT(sep->skirtRadius, 17.3f);   // Pack B is inside the skirt
    EXPECT_TRUE(RoomAggroRegistry::IsRoomTrash(*sep, 19510, 17.3f, sep->pullOutRadius));
}

// The pullOutRadius is what KEEPS Pack B as room trash. Pack B's nearest member
// sits ~17.3yd from Sepethrea: inside her computed ~28yd exclusion sphere (would be
// dropped as "comes with the boss") but OUTSIDE the 14yd pull-out radius the value
// passes as bossSafeRadius when the row carries one — so it stays clearable and the
// advanced pull drags it out. This mirrors what DungeonClearRoomTrashValue does with
// room->pullOutRadius; IsRoomTrash itself just takes the effective radius.
TEST(RoomAggroRegistryTest, MechanarSepethreaPullOutKeepsFrontPack)
{
    RoomAggroBoss const* sep = RoomAggroRegistry::Find(554, 19221);
    ASSERT_NE(sep, nullptr);
    // With the shrunk pull-out radius: Pack B (17.3yd) is KEPT.
    EXPECT_TRUE(RoomAggroRegistry::IsRoomTrash(*sep, 19510, 17.3f, sep->pullOutRadius));
    // With the real ~28yd exclusion sphere it would be dropped (the old behaviour
    // the shrink exists to override).
    EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(*sep, 19510, 17.3f, 28.0f));
    // Something genuinely glued to her (inside 14yd) still comes with the boss.
    EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(*sep, 19510, 10.0f, sep->pullOutRadius));
    // Pack A far out (67yd) is still inside the 70yd room radius.
    EXPECT_TRUE(RoomAggroRegistry::IsRoomTrash(*sep, 19168, 67.0f, sep->pullOutRadius));
}

// --- IsMemberEntry --------------------------------------------------------

TEST(RoomAggroRegistryTest, EmptyWhitelistMatchesAnyEntry)
{
    RoomAggroBoss boss{557, 18341, 70.0f, {}};
    EXPECT_TRUE(RoomAggroRegistry::IsMemberEntry(boss, 18309));
    EXPECT_TRUE(RoomAggroRegistry::IsMemberEntry(boss, 12345));
}

TEST(RoomAggroRegistryTest, NonEmptyWhitelistMatchesOnlyListed)
{
    RoomAggroBoss boss{557, 18341, 70.0f, {18309, 18311, 18313}};
    EXPECT_TRUE(RoomAggroRegistry::IsMemberEntry(boss, 18311));
    EXPECT_FALSE(RoomAggroRegistry::IsMemberEntry(boss, 99999));
}

// --- IsRoomTrash (radius + boss-aggro-sphere exclusion) -------------------

TEST(RoomAggroRegistryTest, RoomTrashInsideRadiusOutsideBossSphere)
{
    RoomAggroBoss boss{557, 18341, 70.0f, {}};
    // 30yd from the boss, boss aggro sphere 12yd -> clearable room trash.
    EXPECT_TRUE(RoomAggroRegistry::IsRoomTrash(boss, 18309, 30.0f, 12.0f));
}

TEST(RoomAggroRegistryTest, RoomTrashBeyondRadiusExcluded)
{
    RoomAggroBoss boss{557, 18341, 70.0f, {}};
    EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(boss, 18309, 80.0f, 12.0f));
}

TEST(RoomAggroRegistryTest, RoomTrashInsideBossSphereExcluded)
{
    RoomAggroBoss boss{557, 18341, 70.0f, {}};
    // Glued to the boss (8yd, sphere 12yd) -> comes with the boss, not counted.
    EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(boss, 18309, 8.0f, 12.0f));
}

TEST(RoomAggroRegistryTest, RoomTrashNonMemberExcluded)
{
    RoomAggroBoss boss{557, 18341, 70.0f, {18309}};
    // In range and outside the sphere, but not on the whitelist.
    EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(boss, 99999, 30.0f, 12.0f));
}

// --- NeedsRoomAggroSkirt (the skirt chooser) ------------------------------
//
// Boss centred at the origin, aggro sphere radius 10. The bot approaches a
// target and we ask whether the straight 2D chord clips the sphere.

TEST(RoomAggroSkirtTest, ChordCrossingSphereNeedsSkirt)
{
    // Bot at (-30, 5), target at (30, 5): the chord runs left-to-right just 5yd
    // above the boss at the origin — well inside the 10yd sphere.
    EXPECT_TRUE(DcEngageGeometry::NeedsRoomAggroSkirt(
        -30.0f, 5.0f, 30.0f, 5.0f, 0.0f, 0.0f, 10.0f));
}

TEST(RoomAggroSkirtTest, ChordClearOfSphereGoesDirect)
{
    // Same span but 20yd above the boss: the chord never enters the 10yd sphere.
    EXPECT_FALSE(DcEngageGeometry::NeedsRoomAggroSkirt(
        -30.0f, 20.0f, 30.0f, 20.0f, 0.0f, 0.0f, 10.0f));
}

TEST(RoomAggroSkirtTest, TargetOnNearSideGoesDirect)
{
    // Bot and target both well to one side of the boss; the segment's closest
    // approach to the origin is the target endpoint at 25yd, outside the sphere.
    EXPECT_FALSE(DcEngageGeometry::NeedsRoomAggroSkirt(
        -40.0f, 0.0f, -25.0f, 0.0f, 0.0f, 0.0f, 10.0f));
}

TEST(RoomAggroSkirtTest, BotInsidePaddedSphereStillSkirts)
{
    // Recovery case: the bot is standing 4yd from the boss centre, inside the
    // 10yd sphere. The chord's closest point (the bot endpoint) is within the
    // radius, so a skirt/exit waypoint is still demanded — never "go direct".
    EXPECT_TRUE(DcEngageGeometry::NeedsRoomAggroSkirt(
        4.0f, 0.0f, 30.0f, 0.0f, 0.0f, 0.0f, 10.0f));
}

TEST(RoomAggroSkirtTest, DegenerateZeroLengthChord)
{
    // Bot and target coincide far from the boss -> the (point) chord is 50yd out,
    // outside the sphere -> no skirt. (Exercises the A==B segment path.)
    EXPECT_FALSE(DcEngageGeometry::NeedsRoomAggroSkirt(
        50.0f, 0.0f, 50.0f, 0.0f, 0.0f, 0.0f, 10.0f));
    // And the same coincident point sitting ON the boss -> inside -> skirt.
    EXPECT_TRUE(DcEngageGeometry::NeedsRoomAggroSkirt(
        1.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 10.0f));
}

TEST(RoomAggroSkirtTest, NonPositiveRadiusNeverSkirts)
{
    EXPECT_FALSE(DcEngageGeometry::NeedsRoomAggroSkirt(
        -30.0f, 0.0f, 30.0f, 0.0f, 0.0f, 0.0f, 0.0f));
    EXPECT_FALSE(DcEngageGeometry::NeedsRoomAggroSkirt(
        -30.0f, 0.0f, 30.0f, 0.0f, 0.0f, 0.0f, -5.0f));
}

// --- FirstViolatedSphere (the en-route avoidance chooser) -----------------
//
// Same chord test, now over a SET of bystander packs. The contract is
// "nearest violated sphere to the bot", because the tank rounds obstacles one
// at a time and the proven single-sphere orbit does the actual walking.

namespace
{
    using Sphere = DcEngageGeometry::AvoidSphere;

    Sphere At(float x, float y, float r)
    {
        Sphere s;
        s.x = x;
        s.y = y;
        s.r = r;
        return s;
    }
}

TEST(DcEnRouteAvoidTest, NoSpheresMeansNoDetour)
{
    EXPECT_EQ(DcEngageGeometry::FirstViolatedSphere(0.f, 0.f, 50.f, 0.f, {}), -1);
}

TEST(DcEnRouteAvoidTest, ClearCorridorMeansNoDetour)
{
    // Two packs well off the line: the walk passes nothing.
    std::vector<Sphere> const s{At(25.f, 40.f, 10.f), At(25.f, -40.f, 10.f)};
    EXPECT_EQ(DcEngageGeometry::FirstViolatedSphere(0.f, 0.f, 50.f, 0.f, s), -1);
}

TEST(DcEnRouteAvoidTest, PicksTheViolatorNearestTheBot)
{
    // Three packs sitting ON the line at 10, 25 and 40 yards out. The tank must
    // round the FIRST one it would reach — rounding the far one first would walk
    // it straight through the near one.
    std::vector<Sphere> const s{At(40.f, 0.f, 8.f), At(10.f, 0.f, 8.f), At(25.f, 0.f, 8.f)};
    EXPECT_EQ(DcEngageGeometry::FirstViolatedSphere(0.f, 0.f, 50.f, 0.f, s), 1);
}

TEST(DcEnRouteAvoidTest, IgnoresClearSpheresWhenPickingTheNearest)
{
    // The nearest pack (index 0) is off the line; the violator further out is the
    // one to round. "Nearest" is nearest VIOLATOR, not nearest pack.
    std::vector<Sphere> const s{At(5.f, 30.f, 8.f), At(30.f, 0.f, 8.f)};
    EXPECT_EQ(DcEngageGeometry::FirstViolatedSphere(0.f, 0.f, 50.f, 0.f, s), 1);
}

TEST(DcEnRouteAvoidTest, DegenerateRadiiAreSkipped)
{
    // A zero/negative radius is "no sphere" (a mob whose aggro range resolved to
    // nothing), not "a sphere at the origin the tank must orbit".
    std::vector<Sphere> const s{At(25.f, 0.f, 0.f), At(25.f, 0.f, -5.f)};
    EXPECT_EQ(DcEngageGeometry::FirstViolatedSphere(0.f, 0.f, 50.f, 0.f, s), -1);
}

TEST(DcEnRouteAvoidTest, PackTheTankIsStandingInIsStillRounded)
{
    // Recovery case, inherited from NeedsRoomAggroSkirt: the tank has drifted
    // inside a bystander's aggro sphere. It must be told to leave, not to read
    // "already inside, nothing to avoid" and carry on through.
    std::vector<Sphere> const s{At(3.f, 0.f, 10.f)};
    EXPECT_EQ(DcEngageGeometry::FirstViolatedSphere(0.f, 0.f, 50.f, 0.f, s), 0);
}

// --- Karazhan (532) — Moroes' Banquet Hall ---------------------------------

TEST(RoomAggroRegistryTest, KarazhanMoroesClearsTheBanquetHall)
{
    RoomAggroBoss const* m = RoomAggroRegistry::Find(532, 15687);
    ASSERT_NE(m, nullptr);
    EXPECT_GE(m->radius, 56.4f);  // the far south formation
    EXPECT_FLOAT_EQ(RoomAggroRegistry::SkirtOverride(532, 15687), 32.0f);

    // A Phantom Guest in the closest (east) formation, 21.1yd out, is trash:
    // the pull-out radius keeps it clearable instead of "comes with the boss".
    EXPECT_TRUE(RoomAggroRegistry::IsRoomTrash(*m, 16409, 21.1f, m->pullOutRadius));
    // Stewards and Waiters are trash too.
    EXPECT_TRUE(RoomAggroRegistry::IsRoomTrash(*m, 16414, 45.5f, m->pullOutRadius));
    EXPECT_TRUE(RoomAggroRegistry::IsRoomTrash(*m, 16415, 36.5f, m->pullOutRadius));
    // Moroes' own summoned guests are never trash, wherever they stand.
    for (uint32 guest : {17007u, 19872u, 19873u, 19874u, 19875u, 19876u})
    {
        EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(*m, guest, 5.0f, m->pullOutRadius)) << guest;
        EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(*m, guest, 30.0f, m->pullOutRadius)) << guest;
    }
    // A Phantom Guest glued to the dais comes with the boss.
    EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(*m, 16409, 5.0f, m->pullOutRadius));
    // Other entries in range (16459, Wanton Hostess) are not the room's.
    EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(*m, 16459, 30.0f, m->pullOutRadius));
    // The summoned guests stand 4-7yd off him, inside the pull-out radius.
    EXPECT_GT(m->pullOutRadius, 7.0f);
    EXPECT_LT(m->pullOutRadius, 21.1f);
}

// A row without a camp box never bounds the camp.
TEST(RoomAggroRegistryTest, NoCampBoxAdmitsAnyPoint)
{
    RoomAggroBoss const* b = RoomAggroRegistry::Find(557, 18341);  // Pandemonius
    ASSERT_NE(b, nullptr);
    EXPECT_FALSE(b->hasCampBox);
    EXPECT_TRUE(RoomAggroRegistry::InCampBox(*b, -1.0e6f, 1.0e6f));
}

// Moroes' camp box keeps the pull camp inside the Banquet Hall. Without it the
// skirt-widened drag walked camps back onto the south door line, next to the
// Phantom Attendants' corridor (tr-20260926-174359-2).
TEST(RoomAggroRegistryTest, KarazhanMoroesCampStaysInTheHall)
{
    RoomAggroBoss const* m = RoomAggroRegistry::Find(532, 15687);
    ASSERT_NE(m, nullptr);
    ASSERT_TRUE(m->hasCampBox);

    // Inside his script's evade box (x >= -11028, y >= -1955) with room to
    // spare for the fanned-out camp.
    EXPECT_GE(m->campMinX, -11028.0f + 15.0f);
    EXPECT_GE(m->campMinY, -1955.0f + 15.0f);

    // The camps that run placed: planned on the door line, and the fresh camp
    // the Moroes fight was dragged to.
    EXPECT_FALSE(RoomAggroRegistry::InCampBox(*m, -10973.3f, -1955.1f));
    EXPECT_FALSE(RoomAggroRegistry::InCampBox(*m, -10975.2f, -1954.1f));
    EXPECT_FALSE(RoomAggroRegistry::InCampBox(*m, -10973.1f, -1957.2f));
    EXPECT_FALSE(RoomAggroRegistry::InCampBox(*m, -10971.2f, -1943.3f));
    // The Phantom Attendants' spawn south of the door is outside too.
    EXPECT_FALSE(RoomAggroRegistry::InCampBox(*m, -10956.9f, -1971.5f));

    // The dais and a south-hall spot 32yd+ off Moroes (the skirt) are inside, so
    // the camp search still has ground that clears his skirt.
    float const mx = -10982.7f, my = -1877.9f;
    EXPECT_TRUE(RoomAggroRegistry::InCampBox(*m, mx, my));
    float const cx = -10975.0f, cy = -1935.0f;
    EXPECT_TRUE(RoomAggroRegistry::InCampBox(*m, cx, cy));
    EXPECT_GE(std::hypot(cx - mx, cy - my), RoomAggroRegistry::SkirtOverride(532, 15687));
}

// --- Ragefire Chasm (389), the rework --------------------------------------
// Live spawns (acore_world.creature, 2026-11-24): position and wander distance.
namespace
{
    struct RagefireSpawn { uint32 guid; float x, y, z, wander; };
    struct RagefirePos { float x, y, z; };

    constexpr RagefirePos RFC_OGGLEFLINT = { -147.55f, 38.71f, -38.80f };
    constexpr RagefirePos RFC_JERGOSH    = { -376.81f, 209.22f, -21.80f };
    constexpr RagefirePos RFC_BAZZALAN   = { -384.87f, 146.04f, 7.82f };
    constexpr RagefirePos RFC_TARAGAMAN  = { -244.74f, 150.09f, -18.75f };

    float RagefireDist(RagefirePos const& a, RagefirePos const& b)
    {
        return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
    }

    // Kept as room trash everywhere its wander takes it (both ends of it).
    bool RagefireAlwaysKept(RoomAggroBoss const& r, RagefirePos const& boss, RagefireSpawn const& s)
    {
        float const d = RagefireDist(boss, { s.x, s.y, s.z });
        return RoomAggroRegistry::InRoomBand(r, s.y) &&
               RoomAggroRegistry::IsRoomTrash(r, 11322, d - s.wander, r.pullOutRadius) &&
               RoomAggroRegistry::IsRoomTrash(r, 11322, d + s.wander, r.pullOutRadius);
    }

    bool RagefireKept(RoomAggroBoss const& r, RagefirePos const& boss, RagefirePos const& p)
    {
        return RoomAggroRegistry::InRoomBand(r, p.y) &&
               RoomAggroRegistry::IsRoomTrash(r, 11322, RagefireDist(boss, p), r.pullOutRadius);
    }

    // Every pull-out is under the bosses' 12yd detection (so the kept units near
    // them are dragged out, never fought inside it) and forces the advanced pull.
    void RagefireRowIsSane(RoomAggroBoss const* r, float radius, float pullOut)
    {
        ASSERT_NE(r, nullptr);
        EXPECT_FLOAT_EQ(r->radius, radius);
        EXPECT_FLOAT_EQ(r->pullOutRadius, pullOut);
        EXPECT_GT(r->pullOutRadius, 0.0f);
        EXPECT_LT(r->pullOutRadius, 12.0f);
        EXPECT_FLOAT_EQ(r->skirtRadius, 0.0f);
        EXPECT_TRUE(r->memberEntries.empty());
    }
}

TEST(RoomAggroRegistryTest, RagefireOggleflintClearsTheDen)
{
    namespace R = DcRagefireChasm;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(R::MAP_ID, R::NPC_OGGLEFLINT);
    RagefireRowIsSane(r, R::DEN_ROOM_RADIUS, R::DEN_ROOM_PULLOUT);
    for (RagefireSpawn const& s : { RagefireSpawn{ 48643, -148.04f, 27.19f, -38.85f, 2.0f },
                                    RagefireSpawn{ 48645, -154.04f, 27.97f, -38.57f, 0.0f } })
        EXPECT_TRUE(RagefireAlwaysKept(*r, RFC_OGGLEFLINT, s)) << s.guid;
    // The up leg's Earthborer in the tunnel overhead and the neck's pair are not.
    EXPECT_FALSE(RagefireKept(*r, RFC_OGGLEFLINT, { -168.54f, 13.33f, -29.62f }));
    EXPECT_FALSE(RagefireKept(*r, RFC_OGGLEFLINT, { -152.45f, 3.91f, -40.59f }));
}

TEST(RoomAggroRegistryTest, RagefireJergoshClearsTheHall)
{
    namespace R = DcRagefireChasm;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(R::MAP_ID, R::NPC_JERGOSH);
    RagefireRowIsSane(r, R::HALL_ROOM_RADIUS, R::HALL_ROOM_PULLOUT);
    for (RagefireSpawn const& s : { RagefireSpawn{ 48737, -369.36f, 211.17f, -21.80f, 2.0f },    // 7.7
                                    RagefireSpawn{ 48741, -374.13f, 201.24f, -21.80f, 2.0f },    // 8.4
                                    RagefireSpawn{ 48744, -367.19f, 180.43f, -22.16f, 2.0f },    // the neck
                                    RagefireSpawn{ 48739, -360.93f, 179.06f, -22.19f, 2.0f },
                                    RagefireSpawn{ 48745, -367.06f, 173.70f, -22.01f, 2.0f },
                                    RagefireSpawn{ 48732, -346.64f, 213.99f, -21.39f, 2.0f },    // the east half
                                    RagefireSpawn{ 48728, -340.18f, 207.47f, -21.49f, 2.0f },
                                    // the offering spot's Enforcers (a bot that catches a wisp late runs there)
                                    RagefireSpawn{ 48731, -336.36f, 224.26f, -20.27f, 0.0f },
                                    RagefireSpawn{ 48725, -329.78f, 210.64f, -19.92f, 0.0f } })
        EXPECT_TRUE(RagefireAlwaysKept(*r, RFC_JERGOSH, s)) << s.guid;
    // The north shelf, 17yd up, is the walk to Bazzalan.
    for (RagefirePos const& p : { RagefirePos{ -385.12f, 239.62f, -4.85f }, RagefirePos{ -392.02f, 244.26f, -4.85f },
                                  RagefirePos{ -367.59f, 254.25f, -5.05f } })
        EXPECT_FALSE(RagefireKept(*r, RFC_JERGOSH, p)) << p.y;
    // The strip's Warlock (61.7) is on the way in.
    EXPECT_FALSE(RagefireKept(*r, RFC_JERGOSH, { -316.56f, 222.63f, -22.17f }));
}

TEST(RoomAggroRegistryTest, RagefireBazzalanClearsTheRidge)
{
    namespace R = DcRagefireChasm;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(R::MAP_ID, R::NPC_BAZZALAN);
    RagefireRowIsSane(r, R::RIDGE_ROOM_RADIUS, R::RIDGE_ROOM_PULLOUT);
    EXPECT_FALSE(r->hasYBand);
    for (RagefireSpawn const& s : { RagefireSpawn{ 48749, -385.16f, 156.60f, 7.74f, 2.0f },
                                    RagefireSpawn{ 48751, -396.31f, 150.83f, 7.82f, 2.0f },
                                    RagefireSpawn{ 48747, -404.93f, 181.38f, 6.58f, 0.0f },
                                    RagefireSpawn{ 48748, -412.36f, 177.34f, 6.71f, 0.0f } })
        EXPECT_TRUE(RagefireAlwaysKept(*r, RFC_BAZZALAN, s)) << s.guid;
    // The hall neck 30yd below.
    EXPECT_FALSE(RagefireKept(*r, RFC_BAZZALAN, { -367.06f, 173.70f, -22.01f }));
    EXPECT_FALSE(RagefireKept(*r, RFC_BAZZALAN, { -367.19f, 180.43f, -22.16f }));
}

TEST(RoomAggroRegistryTest, RagefireTaragamanTakesThePatrolAndTheWestArmFoot)
{
    namespace R = DcRagefireChasm;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(R::MAP_ID, R::NPC_TARAGAMAN);
    RagefireRowIsSane(r, R::PLATEAU_ROOM_RADIUS, R::PLATEAU_ROOM_PULLOUT);

    // The Enforcer patrol (waypoint path 487070, a closed ping-pong): room trash at
    // every point of every leg, so the pull never opens while it is alive.
    std::vector<RagefirePos> const path = {
        { -263.52f, 150.47f, -19.00f }, { -275.88f, 149.00f, -22.23f }, { -283.07f, 148.15f, -25.43f },
        { -275.88f, 149.00f, -22.23f }, { -263.52f, 150.47f, -19.00f }, { -247.89f, 140.20f, -18.57f },
        { -225.04f, 153.12f, -19.04f }, { -212.73f, 154.86f, -21.48f }, { -199.50f, 155.41f, -25.24f },
        { -212.73f, 154.86f, -21.48f }, { -225.04f, 153.12f, -19.04f }, { -240.89f, 165.03f, -18.55f },
    };
    float nearest = 100.0f;
    for (std::size_t i = 0; i < path.size(); ++i)
    {
        RagefirePos const& a = path[i];
        RagefirePos const& b = path[(i + 1) % path.size()];
        for (int k = 0; k <= 40; ++k)
        {
            float const t = k / 40.0f;
            RagefirePos const p = { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t };
            nearest = std::min(nearest, RagefireDist(RFC_TARAGAMAN, p));
            EXPECT_TRUE(RagefireKept(*r, RFC_TARAGAMAN, p)) << "leg " << i << " at " << p.x << ", " << p.y;
        }
    }
    EXPECT_NEAR(nearest, 7.06f, 0.1f);   // it walks inside his 12yd detection
    EXPECT_GT(nearest, r->pullOutRadius + 0.5f);

    // The -x arm's foot, where the party arrives.
    EXPECT_TRUE(RagefireKept(*r, RFC_TARAGAMAN, { -283.76f, 152.50f, -25.32f }));   // 48711
    EXPECT_TRUE(RagefireKept(*r, RFC_TARAGAMAN, { -283.59f, 143.86f, -25.30f }));   // 48708
    // The other arms' guards: past his hub, 6yd below it, never a reason to cross it.
    for (RagefirePos const& p : { RagefirePos{ -237.42f, 192.85f, -24.36f }, RagefirePos{ -230.13f, 191.09f, -24.92f },
                                  RagefirePos{ -267.37f, 110.76f, -24.94f }, RagefirePos{ -257.46f, 106.18f, -24.94f },
                                  RagefirePos{ -198.96f, 151.23f, -25.14f },
                                  RagefirePos{ -199.19f, 159.01f, -25.14f } })
        EXPECT_FALSE(RagefireKept(*r, RFC_TARAGAMAN, p)) << p.x << ", " << p.y;
}

// --- Zul'Farrak (209), the rework ------------------------------------------
// Live spawns (acore_world.creature and waypoint_data, 2026-11-25).
namespace
{
    struct ZfPos { float x, y, z; };

    constexpr ZfPos ZF_THEKA  = { 1778.01f, 859.67f, 8.88f };
    constexpr ZfPos ZF_ZUMRAH = { 1912.17f, 1016.11f, 11.60f };
    constexpr ZfPos ZF_UKORZ  = { 1727.48f, 1017.35f, 54.91f };

    float ZfDist(ZfPos const& a, ZfPos const& b)
    {
        return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
    }

    bool ZfKept(RoomAggroBoss const& r, ZfPos const& boss, ZfPos const& p, float safeRadius)
    {
        return RoomAggroRegistry::InRoomBand(r, p.y) &&
               RoomAggroRegistry::IsRoomTrash(r, 5649, ZfDist(boss, p), safeRadius);
    }
}

TEST(RoomAggroRegistryTest, ZulFarrakThekaDragsOutHisEscorts)
{
    namespace Z = DcZulFarrak;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(Z::MAP_ID, Z::NPC_THEKA);
    ASSERT_NE(r, nullptr);
    EXPECT_FLOAT_EQ(r->radius, Z::THEKA_ROOM_RADIUS);
    EXPECT_FLOAT_EQ(r->pullOutRadius, Z::THEKA_ROOM_PULLOUT);
    EXPECT_TRUE(r->memberEntries.empty());
    // The three escorts at their spawns, and the nearest point of the Blood
    // Drinker's patrol (814570 point 1, 3.0yd), are all dragged out.
    for (ZfPos const& p : { ZfPos{ 1777.2f, 863.0f, 8.9f }, ZfPos{ 1777.1f, 865.3f, 8.9f },
                            ZfPos{ 1767.0f, 855.0f, 8.9f } })
        EXPECT_TRUE(ZfKept(*r, ZF_THEKA, p, r->pullOutRadius)) << p.x << ", " << p.y;
    EXPECT_LT(r->pullOutRadius, 3.0f);
    // The ledge Witch Doctor 81468 (46yd, wander 5) stays out.
    EXPECT_GT(ZfDist(ZF_THEKA, { 1776.9f, 813.7f, 23.2f }) - 5.0f, r->radius);
}

TEST(RoomAggroRegistryTest, ZulFarrakZumrahClearsTheBowlPatrols)
{
    namespace Z = DcZulFarrak;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(Z::MAP_ID, Z::NPC_ZUMRAH);
    ASSERT_NE(r, nullptr);
    EXPECT_FLOAT_EQ(r->radius, Z::ZUMRAH_ROOM_RADIUS);
    EXPECT_FLOAT_EQ(r->pullOutRadius, 0.0f);   // the computed sphere (~28yd) is short of them
    // The two patrols at their closest (815260 32.4yd, 815050 49.6yd).
    EXPECT_TRUE(ZfKept(*r, ZF_ZUMRAH, { 1884.1f, 1000.0f, 8.9f }, 28.0f));
    EXPECT_TRUE(ZfKept(*r, ZF_ZUMRAH, { 1874.0f, 984.4f, 8.9f }, 28.0f));
}

TEST(RoomAggroRegistryTest, ZulFarrakUkorzClearsTheMesaAndKeepsRuuzlu)
{
    namespace Z = DcZulFarrak;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(Z::MAP_ID, Z::NPC_UKORZ);
    ASSERT_NE(r, nullptr);
    EXPECT_FLOAT_EQ(r->radius, Z::UKORZ_ROOM_RADIUS);
    EXPECT_FLOAT_EQ(r->pullOutRadius, Z::UKORZ_ROOM_PULLOUT);
    // Ruuzlu comes with him (he is no roster boss, so only the pull-out keeps him).
    EXPECT_FALSE(ZfKept(*r, ZF_UKORZ, { 1730.28f, 1015.17f, 54.91f }, r->pullOutRadius));
    // The four Guardians (one formation, wander 1) and the two Abominations
    // (wander 5), at both ends of their wander.
    struct S { ZfPos p; float wander; };
    for (S const& s : { S{ { 1718.6f, 1056.3f, 53.5f }, 1.0f }, S{ { 1725.0f, 1058.7f, 54.1f }, 1.0f },
                        S{ { 1762.9f, 1014.2f, 53.5f }, 1.0f }, S{ { 1767.9f, 1024.0f, 53.8f }, 1.0f },
                        S{ { 1769.0f, 1043.2f, 50.6f }, 5.0f }, S{ { 1744.9f, 1066.6f, 51.2f }, 5.0f } })
    {
        float const d = ZfDist(ZF_UKORZ, s.p);
        EXPECT_TRUE(RoomAggroRegistry::IsRoomTrash(*r, 7268, d - s.wander, r->pullOutRadius)) << s.p.x;
        EXPECT_TRUE(RoomAggroRegistry::IsRoomTrash(*r, 7268, d + s.wander, r->pullOutRadius)) << s.p.x;
    }
}

// --- Gnomeregan (90), the rework -------------------------------------------
// Live spawns (acore_world.creature, 2026-11-26); Fallout at area C (the S0 rev).
namespace
{
    struct GnPos { float x, y, z; };

    float GnDist(GnPos const& a, GnPos const& b)
    {
        return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
    }
}

TEST(RoomAggroRegistryTest, GnomereganFalloutClearsTheWholeCave)
{
    namespace G = DcGnomeregan;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(G::MAP_ID, G::NPC_FALLOUT);
    ASSERT_NE(r, nullptr);
    EXPECT_FLOAT_EQ(r->radius, G::FALLOUT_ROOM_RADIUS);
    EXPECT_FLOAT_EQ(r->pullOutRadius, G::FALLOUT_ROOM_PULLOUT);
    // STAGE-HEROIC-2 F: the paths keep 25yd off him (pets pulled him at 11yd).
    EXPECT_FLOAT_EQ(r->skirtRadius, G::FALLOUT_ROOM_SKIRT);
    EXPECT_FLOAT_EQ(RoomAggroRegistry::SkirtOverride(G::MAP_ID, G::NPC_FALLOUT), 25.0f);
    EXPECT_GT(r->skirtRadius, r->pullOutRadius);
    // The cave's own three entries, nothing else.
    EXPECT_EQ(r->memberEntries.size(), 3u);
    EXPECT_TRUE(RoomAggroRegistry::IsMemberEntry(*r, G::NPC_IRRADIATED_SLIME));
    EXPECT_TRUE(RoomAggroRegistry::IsMemberEntry(*r, G::NPC_CORROSIVE_LURKER));
    EXPECT_TRUE(RoomAggroRegistry::IsMemberEntry(*r, G::NPC_IRRADIATED_HORROR));
    for (uint32 other : { 6206u, 6207u, 6329u, 6233u, 6391u, 6392u, 6407u, G::NPC_STOCK_ALERT })
        EXPECT_FALSE(RoomAggroRegistry::IsMemberEntry(*r, other)) << other;
    GnPos const c{ G::FALLOUT_X, G::FALLOUT_Y, G::FALLOUT_Z };
    // The 17 cave units beyond the pull-out (spawn, entry, wander), each at its
    // spawn, at its wander's nearest and at its farthest from C (the other two,
    // within reach of 15yd, are below).
    struct S { GnPos p; uint32 entry; float wander; };
    for (S const& s : { S{ { -409.0f, 107.9f, -210.3f }, 6218u, 5.0f },    // Slime 30259 30.1
                        S{ { -407.5f, 159.1f, -209.5f }, 6218u, 5.0f },    // Slime 30263 31.7
                        S{ { -380.7f, 97.9f, -210.4f }, 6220u, 5.0f },     // Horror 30151 35.7
                        S{ { -429.9f, 138.0f, -211.7f }, 6218u, 5.0f },    // Slime 30267 39.4
                        S{ { -430.1f, 94.2f, -209.4f }, 6219u, 5.0f },     // Lurker 30264 54.4
                        S{ { -409.4f, 73.8f, -211.0f }, 6219u, 5.0f },     // Lurker 30150 61.1
                        S{ { -452.9f, 118.5f, -210.3f }, 6220u, 5.0f },    // Horror 30154 63.3
                        S{ { -392.8f, 66.1f, -209.8f }, 6219u, 5.0f },     // Lurker 30145 66.0
                        S{ { -445.0f, 174.4f, -208.7f }, 6220u, 5.0f },    // Horror 30149 68.6
                        S{ { -456.8f, 92.3f, -210.0f }, 6218u, 5.0f },     // Slime 30148 76.9
                        S{ { -401.6f, 51.4f, -209.1f }, 6218u, 3.0f },     // Slime 30266 81.3
                        S{ { -475.9f, 108.4f, -210.5f }, 6218u, 5.0f },    // Slime 30261 88.1
                        S{ { -477.5f, 165.4f, -208.4f }, 6220u, 5.0f },    // Horror 30262 92.8
                        S{ { -472.2f, 67.7f, -208.5f }, 6220u, 5.0f },     // Horror 30147 103.6
                        S{ { -497.7f, 130.6f, -209.2f }, 6218u, 5.0f },    // Slime 30152 106.7
                        S{ { -491.2f, 82.4f, -206.4f }, 6219u, 5.0f },     // Lurker 30265 111.9
                        S{ { -472.9f, 49.6f, -207.9f }, 6219u, 3.0f } })   // Lurker 30153 116.2
    {
        float const d = GnDist(c, s.p);
        EXPECT_TRUE(RoomAggroRegistry::IsRoomTrash(*r, s.entry, d, r->pullOutRadius)) << s.p.x << ", " << s.p.y;
        EXPECT_TRUE(RoomAggroRegistry::IsRoomTrash(*r, s.entry, d + s.wander, r->pullOutRadius))
            << s.p.x << ", " << s.p.y;
        EXPECT_TRUE(RoomAggroRegistry::IsRoomTrash(*r, s.entry, d - s.wander, r->pullOutRadius))
            << s.p.x << ", " << s.p.y;
    }
    // STAGE-HEROIC-3 fix 4: within 15yd of him a unit is his add, never a
    // lane. Horror 30260 (8.9yd, wander 5) always comes with him; Slime 30146
    // (17.5yd, wander 5) is room trash at its spawn and his add when it has
    // wandered inside 15yd. Every other cave unit stays outside 15yd.
    EXPECT_FLOAT_EQ(r->pullOutRadius, 15.0f);
    GnPos const horror{ -398.1f, 137.2f, -210.6f };
    GnPos const slime{ -373.5f, 131.9f, -208.9f };
    EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(*r, 6220, GnDist(c, horror), r->pullOutRadius));
    EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(*r, 6220, GnDist(c, horror) + 5.0f, r->pullOutRadius));
    EXPECT_TRUE(RoomAggroRegistry::IsRoomTrash(*r, 6218, GnDist(c, slime), r->pullOutRadius));
    EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(*r, 6218, GnDist(c, slime) - 5.0f, r->pullOutRadius));
    EXPECT_GT(GnDist(c, { -409.0f, 107.9f, -210.3f }) - 5.0f, r->pullOutRadius);    // the next one in, 30.1yd
    EXPECT_LT(r->pullOutRadius, r->skirtRadius);
    // In the radius but not the cave's: the second room's Pillager 30227
    // overhead (14yd off horizontally, 55yd up) and the north mouth's stock
    // Alert System 30142 (99.1yd) are other entries.
    EXPECT_LT(GnDist(c, { -367.3f, 126.7f, -154.7f }), r->radius);
    EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(*r, 6329, GnDist(c, { -367.3f, 126.7f, -154.7f }),
                                                r->pullOutRadius));
    EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(*r, G::NPC_STOCK_ALERT, GnDist(c, { -428.1f, 223.9f, -211.5f }),
                                                r->pullOutRadius));
}

TEST(RoomAggroRegistryTest, GnomereganThermapluggClearsTheConsolePack)
{
    namespace G = DcGnomeregan;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(G::MAP_ID, G::NPC_THERMAPLUGG);
    ASSERT_NE(r, nullptr);
    EXPECT_FLOAT_EQ(r->radius, G::THERMAPLUGG_ROOM_RADIUS);
    EXPECT_FLOAT_EQ(r->pullOutRadius, 0.0f);   // far past the computed exclusion sphere
    GnPos const t{ G::THERMAPLUGG_X, G::THERMAPLUGG_Y, G::THERMAPLUGG_Z };
    struct S { GnPos p; float wander; };
    for (S const& s : { S{ { -590.2f, 681.2f, -327.0f }, 2.0f }, S{ { -589.4f, 686.1f, -327.0f }, 2.0f },
                        S{ { -592.2f, 675.5f, -327.0f }, 2.0f }, S{ { -588.5f, 691.9f, -327.0f }, 2.0f },
                        S{ { -592.6f, 684.3f, -327.0f }, 2.0f }, S{ { -593.8f, 679.4f, -327.0f }, 5.0f },
                        S{ { -591.7f, 689.4f, -327.0f }, 5.0f } })
    {
        float const d = GnDist(t, s.p);
        EXPECT_TRUE(RoomAggroRegistry::IsRoomTrash(*r, 6224, d + s.wander, 28.0f)) << s.p.x;
        EXPECT_TRUE(RoomAggroRegistry::IsRoomTrash(*r, 6224, d - s.wander, 28.0f)) << s.p.x;
    }
    // The next unit out is the Mekgineer Trigger 30138 at 97.3yd.
    EXPECT_GT(GnDist(t, { -617.4f, 715.5f, -327.0f }), r->radius + 20.0f);
}

// No other Gnomeregan boss has a room row: Techbot's dish and Electrocutioner's
// platform hold no trash, the Alert hall's packs are deleted, and Pummeler's
// pocket is empty.
TEST(RoomAggroRegistryTest, GnomereganOnlyFalloutAndThermapluggHaveRooms)
{
    namespace G = DcGnomeregan;
    for (uint32 boss : { G::NPC_TECHBOT, G::NPC_ELECTRO, G::NPC_ALERT_SYSTEM, G::NPC_PUMMELER })
        EXPECT_EQ(RoomAggroRegistry::Find(G::MAP_ID, boss), nullptr) << boss;
}

// --- Uldaman (70), the rework ----------------------------------------------
// Live spawns (acore_world.creature, SELECT 2026-11-27). Each room: every unit at
// its spawn and at both ends of its wander is room trash (inside the radius, past
// the pull-out, so the advanced pull drags it out); the units past the radius
// stay out. No boss here calls or answers assistance.
namespace
{
    struct UlUnit
    {
        float x, y, z, wander;
        char const* what;
    };

    float UlDist(float ax, float ay, float az, UlUnit const& u)
    {
        return std::sqrt((ax - u.x) * (ax - u.x) + (ay - u.y) * (ay - u.y) + (az - u.z) * (az - u.z));
    }

    void ExpectRoom(RoomAggroBoss const& r, float bx, float by, float bz, std::vector<UlUnit> const& in)
    {
        for (UlUnit const& u : in)
        {
            float const d = UlDist(bx, by, bz, u);
            EXPECT_TRUE(RoomAggroRegistry::IsRoomTrash(r, 4850, d, r.pullOutRadius)) << u.what;
            EXPECT_TRUE(RoomAggroRegistry::IsRoomTrash(r, 4850, d - u.wander, r.pullOutRadius)) << u.what;
            EXPECT_TRUE(RoomAggroRegistry::IsRoomTrash(r, 4850, d + u.wander, r.pullOutRadius)) << u.what;
        }
    }
}

TEST(RoomAggroRegistryTest, UldamanReveloshClearsHisHall)
{
    namespace U = DcUldaman;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(U::MAP_ID, U::NPC_REVELOSH);
    ASSERT_NE(r, nullptr);
    EXPECT_FLOAT_EQ(r->radius, U::REVELOSH_ROOM_RADIUS);
    EXPECT_FLOAT_EQ(r->pullOutRadius, U::REVELOSH_ROOM_PULLOUT);
    EXPECT_TRUE(r->memberEntries.empty());
    ExpectRoom(*r, U::REVELOSH_X, U::REVELOSH_Y, U::REVELOSH_Z, {
        { -233.51f, 170.85f, -44.63f, 2.0f, "Oracle 27534 (12.5yd)" },
        { -228.12f, 177.46f, -44.63f, 2.0f, "Rockchewer 27533 (16.4yd)" },
        { -231.57f, 137.17f, -46.63f, 2.0f, "Rockchewer 30113 (24.8yd)" },
        { -224.21f, 134.80f, -46.63f, 2.0f, "Oracle 33533 (26.5yd)" },
        { -230.61f, 129.84f, -46.63f, 2.0f, "Rockchewer 33534 (31.8yd)" },
        { -223.60f, 197.96f, -44.53f, 0.0f, "Cave Lurker 29659 (36.8yd)" },
        { -232.01f, 198.06f, -44.53f, 0.0f, "Cave Lurker 30066 (37.4yd)" },
    });
}

TEST(RoomAggroRegistryTest, UldamanSentinelClearsHisDigCamp)
{
    namespace U = DcUldaman;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(U::MAP_ID, U::NPC_SENTINEL);
    ASSERT_NE(r, nullptr);
    EXPECT_FLOAT_EQ(r->radius, U::SENTINEL_ROOM_RADIUS);
    EXPECT_FLOAT_EQ(r->pullOutRadius, U::SENTINEL_ROOM_PULLOUT);
    ExpectRoom(*r, U::SENTINEL_X, U::SENTINEL_Y, U::SENTINEL_Z, {
        { -143.07f, 389.05f, -39.83f, 3.0f, "Relic Hunter 29651 (20.7yd)" },
        { -151.84f, 368.46f, -33.97f, 0.0f, "Relic Hunter 29649 (22.9yd)" },
        { -160.86f, 363.96f, -33.84f, 5.0f, "Relic Hunter 29591 (24.2yd)" },
        { -139.30f, 393.84f, -40.25f, 0.0f, "Geologist 29593 (25.1yd)" },
        { -137.29f, 386.39f, -40.20f, 2.0f, "Relic Hunter 29594 (26.5yd)" },
        { -139.42f, 370.12f, -41.69f, 0.0f, "Relic Hunter 29592 (30.2yd)" },
    });
}

// He patrols x -55 to -38 along y 221 (40s stops) and D5's Park drags him to
// (-55.0, 220.8). The room is 60yd round a fixed hall point (R-2-S2A m2), so
// the far west corner and the south corridor are room trash from both stops;
// the pull-out stays on the live boss.
TEST(RoomAggroRegistryTest, UldamanAncientStoneKeeperClearsHisHallFromAFixedPoint)
{
    namespace U = DcUldaman;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(U::MAP_ID, U::NPC_STONE_KEEPER);
    ASSERT_NE(r, nullptr);
    EXPECT_FLOAT_EQ(r->radius, U::STONE_KEEPER_ROOM_RADIUS);
    EXPECT_FLOAT_EQ(r->pullOutRadius, U::STONE_KEEPER_ROOM_PULLOUT);
    ASSERT_TRUE(r->hasRoomCenter);
    EXPECT_FLOAT_EQ(r->roomCenterX, U::STONE_KEEPER_ROOM_X);
    EXPECT_FLOAT_EQ(r->roomCenterY, U::STONE_KEEPER_ROOM_Y);
    EXPECT_FLOAT_EQ(r->roomCenterZ, U::STONE_KEEPER_ROOM_Z);
    std::vector<UlUnit> const hall = {
        { -43.56f, 237.27f, -48.33f, 2.0f, "Rocksmasher 28546" },
        { -43.18f, 203.80f, -48.33f, 2.0f, "Rocksmasher 28547" },
        { -49.64f, 201.98f, -48.33f, 2.0f, "Rocksmasher 28795" },
        { -72.98f, 219.84f, -49.71f, 2.0f, "Rocksmasher 28369" },
        { -70.30f, 239.65f, -49.71f, 5.0f, "Rocksmasher 28371" },
        { -81.02f, 225.44f, -49.71f, 3.0f, "Rocksmasher 28370" },
        { -80.21f, 237.24f, -49.63f, 2.0f, "Sculptor 28372" },
        { -42.31f, 263.88f, -48.94f, 2.0f, "Sculptor 28789" },
        { -42.70f, 255.20f, -48.90f, 2.0f, "Rocksmasher 28784" },
        { -89.13f, 232.45f, -49.63f, 3.0f, "Sculptor 28373" },
        { -87.66f, 240.59f, -49.63f, 3.0f, "Rocksmasher 28374" },
        { -85.06f, 214.66f, -46.06f, 0.0f, "Sculptor 29589" },
        { -99.40f, 220.30f, -43.70f, 0.0f, "Rocksmasher 29384" },
        { -101.70f, 213.40f, -41.90f, 0.0f, "Rocksmasher 29488" },
        // the south corridor (z -39 to -43), the lees' neighbours (R-2-S2A m2)
        { -100.30f, 197.00f, -39.40f, 0.0f, "Rocksmasher 29573" },
        { -107.50f, 197.50f, -40.30f, 0.0f, "Rocksmasher 29574" },
        { -107.20f, 202.20f, -41.00f, 0.0f, "Stone Steward 27471" },
    };
    float const stops[2][3] = {
        { U::STONE_KEEPER_X, U::STONE_KEEPER_Y, U::STONE_KEEPER_Z },
        { U::STONE_KEEPER_PARK_X, U::STONE_KEEPER_PARK_Y, U::STONE_KEEPER_Z },
    };
    for (auto const& b : stops)
    {
        for (UlUnit const& u : hall)
        {
            float const toRoom = RoomAggroRegistry::RoomDistance(*r, b[0], b[1], b[2], u.x, u.y, u.z);
            float const toBoss = UlDist(b[0], b[1], b[2], u);
            for (float w : { -u.wander, 0.0f, u.wander })
                EXPECT_TRUE(RoomAggroRegistry::IsRoomTrashAt(*r, 4850, toRoom + w, toBoss + w, r->pullOutRadius))
                    << u.what;
            // the room-clear window from the live boss reaches every unit
            EXPECT_LE(toBoss + u.wander, RoomAggroRegistry::ClearWindowRadius(*r, b[0], b[1], b[2])) << u.what;
        }
        // the next rooms stay out: the north room and the east ramp
        for (UlUnit const& u : std::vector<UlUnit>{
                 { -78.70f, 266.90f, -47.60f, 0.0f, "Rocksmasher 28535" },
                 { -88.30f, 262.80f, -47.60f, 0.0f, "Sculptor 28534" },
                 { 9.20f, 224.10f, -31.90f, 0.0f, "Stonevault Mauler 27507" } })
        {
            float const toRoom = RoomAggroRegistry::RoomDistance(*r, b[0], b[1], b[2], u.x, u.y, u.z);
            EXPECT_FALSE(RoomAggroRegistry::IsRoomTrashAt(*r, 4850, toRoom, UlDist(b[0], b[1], b[2], u),
                                                          r->pullOutRadius)) << u.what;
        }
    }
    // A row without a fixed center measures from the live boss, as before.
    RoomAggroBoss const* rev = RoomAggroRegistry::Find(U::MAP_ID, U::NPC_REVELOSH);
    ASSERT_NE(rev, nullptr);
    EXPECT_FALSE(rev->hasRoomCenter);
    EXPECT_FLOAT_EQ(RoomAggroRegistry::RoomDistance(*rev, 1.0f, 2.0f, 3.0f, 4.0f, 6.0f, 3.0f), 5.0f);
    EXPECT_FLOAT_EQ(RoomAggroRegistry::ClearWindowRadius(*rev, 1.0f, 2.0f, 3.0f), rev->radius);
}

// D6: the two Geologists 3.8 / 4.1yd from him (static, same faction, not linked)
// and the camp go first; the pull-out sits under the Geologists.
TEST(RoomAggroRegistryTest, UldamanGalgannClearsHisGeologistsAndTheCamp)
{
    namespace U = DcUldaman;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(U::MAP_ID, U::NPC_GALGANN);
    ASSERT_NE(r, nullptr);
    EXPECT_FLOAT_EQ(r->radius, U::GALGANN_ROOM_RADIUS);
    EXPECT_FLOAT_EQ(r->pullOutRadius, U::GALGANN_ROOM_PULLOUT);
    ExpectRoom(*r, U::GALGANN_X, U::GALGANN_Y, U::GALGANN_Z, {
        { -10.27f, 410.92f, -47.18f, 0.0f, "Geologist 27492 (3.8yd)" },
        { -8.37f, 418.29f, -46.92f, 0.0f, "Geologist 27494 (4.1yd)" },
        { 7.95f, 412.23f, -47.53f, 2.0f, "Archaeologist 27486" },
        { 12.75f, 413.54f, -47.72f, 2.0f, "Darkcaster 27485" },
        { -4.98f, 389.73f, -43.74f, 0.0f, "Sharpshooter 27490" },
        { 15.07f, 401.77f, -44.13f, 2.0f, "Archaeologist 27487" },
        { 14.22f, 397.79f, -44.08f, 2.0f, "Darkcaster 27489" },
        { 3.39f, 383.55f, -42.84f, 0.0f, "Sharpshooter 27488 (34.1yd)" },
    });
}

// D7: his basilisk (3.5yd, part of his pull) comes with him; the Geomancer and
// Brawler beside him and the warren down to its mouth are dragged out.
TEST(RoomAggroRegistryTest, UldamanGrimlokKeepsHisBasiliskAndClearsTheWarren)
{
    namespace U = DcUldaman;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(U::MAP_ID, U::NPC_GRIMLOK);
    ASSERT_NE(r, nullptr);
    EXPECT_FLOAT_EQ(r->radius, U::GRIMLOK_ROOM_RADIUS);
    EXPECT_FLOAT_EQ(r->pullOutRadius, U::GRIMLOK_ROOM_PULLOUT);
    UlUnit const basilisk{ 59.43f, 453.11f, -40.96f, 0.0f, "basilisk 27529 (3.5yd)" };
    EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(*r, 301244,
                                                UlDist(U::GRIMLOK_X, U::GRIMLOK_Y, U::GRIMLOK_Z, basilisk),
                                                r->pullOutRadius));
    ExpectRoom(*r, U::GRIMLOK_X, U::GRIMLOK_Y, U::GRIMLOK_Z, {
        { 50.88f, 452.71f, -40.97f, 0.0f, "Geomancer 27530 (6.4yd)" },
        { 57.46f, 447.31f, -40.96f, 0.0f, "Brawler 27531 (8.0yd)" },
        { 40.14f, 445.18f, -40.97f, 2.0f, "Brawler 30100 (19.4yd)" },
        { 37.60f, 438.76f, -40.96f, 3.0f, "Geomancer 30101 (25.3yd)" },
        { 49.47f, 425.58f, -40.96f, 3.0f, "Geomancer 30099 (30.6yd)" },
        { 49.79f, 418.47f, -40.95f, 2.0f, "Brawler 30098 (37.5yd)" },
        { 55.82f, 416.08f, -41.03f, 2.0f, "Brawler 30094 (39.2yd)" },
    });
}

// No other Uldaman boss has a room row: the Lost Dwarves are friendly until their
// gossip event, Ironaya's chamber is empty (event 1 clears the Keystone hall),
// and the Keepers' hall and Archaedas's pocket are their altar events' clears.
TEST(RoomAggroRegistryTest, UldamanOnlyFiveBossesHaveRooms)
{
    namespace U = DcUldaman;
    for (uint32 boss : { U::NPC_BAELOG, U::NPC_ERIC, U::NPC_OLAF, U::NPC_IRONAYA, U::NPC_ARCHAEDAS, U::NPC_KEEPER })
        EXPECT_EQ(RoomAggroRegistry::Find(U::MAP_ID, boss), nullptr) << boss;
}

// --- Zul'Gurub (309), the rework (DC-12) ----------------------------------------
// Live spawns (acore_world.creature, SELECT 2026-12-04), less the pending boss revs'
// removals and with S0's moved Axe Thrower 51582. Same shape as Uldaman's: each unit
// at its spawn and both ends of its wander is room trash; what stands inside the
// pull-out comes with the boss; the first unit past the radius stays out.
TEST(RoomAggroRegistryTest, ZulGurubVenoxisClearsBelowHisShelf)
{
    namespace Z = DcZulGurub;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(Z::MAP_ID, Z::NPC_VENOXIS);
    ASSERT_NE(r, nullptr);
    EXPECT_FLOAT_EQ(r->radius, Z::VENOXIS_ROOM_RADIUS);
    EXPECT_FLOAT_EQ(r->pullOutRadius, Z::VENOXIS_ROOM_PULLOUT);
    EXPECT_TRUE(r->memberEntries.empty());
    ExpectRoom(*r, Z::VENOXIS_X, Z::VENOXIS_Y, Z::VENOXIS_Z, {
        { -11995.3f, -1706.1f, 32.4f, 0.0f, "Serpent 49099 (35.3yd)" },
        { -12003.5f, -1680.2f, 32.4f, 0.0f, "Serpent 49112 (38.8yd)" },
        { -12068.8f, -1701.6f, 45.4f, 0.0f, "Serpent 49745 (40.0yd)" },
        { -11987.5f, -1705.4f, 32.4f, 0.0f, "Hakkari Priest 49737 (43.0yd)" },
        { -12004.5f, -1673.0f, 32.4f, 0.0f, "Adder 49107 (43.6yd)" },
        { -12021.3f, -1752.4f, 55.4f, 0.0f, "Serpent 49092 (48.1yd)" },
        { -11981.1f, -1705.5f, 32.4f, 0.0f, "Sandfury Speaker 49738 (49.3yd)" },
        { -12027.8f, -1766.0f, 57.1f, 0.0f, "Serpent 49094 (60.8yd, wander 5: taken while inside)" },
    });
    UlUnit const adder{ -11998.0f, -1650.2f, 34.3f, 0.0f, "Adder 200617 (66.1yd)" };
    EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(*r, 4850, UlDist(Z::VENOXIS_X, Z::VENOXIS_Y, Z::VENOXIS_Z, adder),
                                                r->pullOutRadius));
}

TEST(RoomAggroRegistryTest, ZulGurubMarliPullsHerSpeakerOut)
{
    namespace Z = DcZulGurub;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(Z::MAP_ID, Z::NPC_MARLI);
    ASSERT_NE(r, nullptr);
    EXPECT_FLOAT_EQ(r->radius, Z::MARLI_ROOM_RADIUS);
    EXPECT_FLOAT_EQ(r->pullOutRadius, Z::MARLI_ROOM_PULLOUT);
    ExpectRoom(*r, Z::MARLI_X, Z::MARLI_Y, Z::MARLI_Z, {
        { -12326.4f, -1586.3f, 132.4f, 0.0f, "Witherbark Speaker 49257 (9.3yd)" },
        { -12338.3f, -1594.0f, 133.1f, 5.0f, "Venombrood 49232 (20.6yd)" },
        { -12350.5f, -1609.6f, 131.7f, 0.0f, "Skitterer 49201 (40.5yd, patrol 492010)" },
        { -12359.0f, -1612.4f, 130.4f, 5.0f, "Broodwidow 49233 (48.1yd)" },
        { -12367.4f, -1612.8f, 130.8f, 0.0f, "Shadowcaster 49219 (54.3yd)" },
        { -12291.1f, -1618.2f, 130.8f, 5.0f, "Venombrood 49249 (54.3yd)" },
        { -12337.6f, -1641.7f, 131.4f, 0.0f, "Skitterer 49766 (65.5yd, patrol 497660)" },
        { -12286.3f, -1645.3f, 133.6f, 0.0f, "Broodwidow 49255 (79.2yd, the route pack's last)" },
    });
}

TEST(RoomAggroRegistryTest, ZulGurubThekalKeepsHisFormationAndClearsTheRoute)
{
    namespace Z = DcZulGurub;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(Z::MAP_ID, Z::NPC_THEKAL);
    ASSERT_NE(r, nullptr);
    EXPECT_FLOAT_EQ(r->radius, Z::THEKAL_ROOM_RADIUS);
    EXPECT_FLOAT_EQ(r->pullOutRadius, Z::THEKAL_ROOM_PULLOUT);
    // His formation tigers and the zealots come with him (D4 DQ7: pulling one pulls the encounter).
    for (UlUnit const& u : { UlUnit{ -11695.2f, -2001.5f, 62.4f, 0.0f, "Tiger 49311 (6.2yd)" },
                             UlUnit{ -11706.6f, -2001.4f, 62.4f, 0.0f, "Tiger 49312 (6.3yd)" },
                             UlUnit{ -11699.3f, -1992.6f, 62.0f, 0.0f, "Zealot Zath 49313 (6.5yd)" },
                             UlUnit{ -11702.6f, -1992.6f, 62.0f, 0.0f, "Zealot Lor'Khan 49314 (6.6yd)" } })
        EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(*r, 4850, UlDist(Z::THEKAL_X, Z::THEKAL_Y, Z::THEKAL_Z, u),
                                                    r->pullOutRadius)) << u.what;
    ExpectRoom(*r, Z::THEKAL_X, Z::THEKAL_Y, Z::THEKAL_Z, {
        { -11709.6f, -1941.15f, 56.3f, 0.0f, "Axe Thrower 51582, moved by S0 (58.8yd)" },
        { -11693.6f, -1940.7f, 56.9f, 0.0f, "Axe Thrower 49309 (58.9yd)" },
        { -11689.1f, -1936.6f, 56.9f, 0.0f, "Tiger 49296 (63.6yd)" },
        { -11727.6f, -1932.4f, 56.6f, 5.0f, "Axe Thrower 51584 (71.9yd)" },
        { -11733.1f, -1929.6f, 56.6f, 0.0f, "Tiger 49803 (76.7yd)" },
    });
    UlUnit const far{ -11675.5f, -1922.7f, 56.6f, 0.0f, "Tiger 49299 (80.5yd)" };
    EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(*r, 4850, UlDist(Z::THEKAL_X, Z::THEKAL_Y, Z::THEKAL_Z, far),
                                                r->pullOutRadius));
}

TEST(RoomAggroRegistryTest, ZulGurubJindoPullsHisGuardsOut)
{
    namespace Z = DcZulGurub;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(Z::MAP_ID, Z::NPC_JINDO);
    ASSERT_NE(r, nullptr);
    EXPECT_FLOAT_EQ(r->radius, Z::JINDO_ROOM_RADIUS);
    EXPECT_FLOAT_EQ(r->pullOutRadius, Z::JINDO_ROOM_PULLOUT);
    ExpectRoom(*r, Z::JINDO_X, Z::JINDO_Y, Z::JINDO_Z, {
        { -11522.8f, -1271.6f, 79.6f, 0.0f, "Withered Mistress 49402 (8.0yd)" },
        { -11525.4f, -1281.2f, 79.6f, 0.0f, "Atal'ai Mistress 49577 (11.2yd)" },
        { -11534.8f, -1282.4f, 78.7f, 0.0f, "Voodoo Slave 49650 (20.3yd)" },
        { -11547.0f, -1250.6f, 78.4f, 0.0f, "Withered Mistress 49383 (39.9yd)" },
        { -11573.3f, -1292.3f, 77.6f, 0.0f, "Withered Mistress 49359, standing since D9 (59.9yd)" },
        { -11550.1f, -1223.9f, 80.2f, 0.0f, "Withered Mistress 49651 (61.9yd, patrol 496510)" },
        { -11571.5f, -1319.0f, 78.5f, 0.0f, "Voodoo Slave 49370 (70.7yd, the pack of ten's last)" },
    });
}

// D10: the deck only. The radius (3D) takes the deck pack and the Blood Priest and stops short of the stock trash
// below the deck (section 7 #22 A).
TEST(RoomAggroRegistryTest, ZulGurubHakkarClearsHisDeckOnly)
{
    namespace Z = DcZulGurub;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(Z::MAP_ID, Z::NPC_HAKKAR);
    ASSERT_NE(r, nullptr);
    EXPECT_FLOAT_EQ(r->radius, Z::HAKKAR_ROOM_RADIUS);
    EXPECT_FLOAT_EQ(r->pullOutRadius, Z::HAKKAR_ROOM_PULLOUT);
    ExpectRoom(*r, Z::HAKKAR_X, Z::HAKKAR_Y, Z::HAKKAR_Z, {
        { -11769.0f, -1674.9f, 53.0f, 0.0f, "the deck pack, Blood Priest 51403 (31.6yd)" },
        { -11805.7f, -1675.3f, 53.0f, 0.0f, "Blood Priest 51388 (31.8yd)" },
    });
    for (UlUnit const& u : { UlUnit{ -11789.1f, -1664.9f, 21.2f, 0.0f, "Priest 49661 below (36.4yd)" },
                             UlUnit{ -11790.3f, -1671.5f, 21.2f, 0.0f, "Skullsplitter Speaker 49657 below" },
                             UlUnit{ -11795.4f, -1670.9f, 21.2f, 0.0f, "Son of Hakkar 49660 below" } })
        EXPECT_FALSE(RoomAggroRegistry::IsRoomTrash(*r, 4850, UlDist(Z::HAKKAR_X, Z::HAKKAR_Y, Z::HAKKAR_Z, u),
                                                    r->pullOutRadius)) << u.what;
}

// The other five have no room row: their pre-clears are point clears in their start events
// (ZulGurubEvents.cpp).
TEST(RoomAggroRegistryTest, ZulGurubOnlyFiveBossesHaveRooms)
{
    namespace Z = DcZulGurub;
    for (uint32 boss : { Z::NPC_JEKLIK, Z::NPC_ARLOKK, Z::NPC_MANDOKIR, Z::NPC_GAHZRANKA, Z::NPC_GRILEK })
        EXPECT_EQ(RoomAggroRegistry::Find(Z::MAP_ID, boss), nullptr) << boss;
}

// --- The Stockade (34), the rework --------------------------------------------
// Live spawns (acore_world.creature, 2026-12-06), after the build's revs: position
// and wander distance. Bazil's companions are the instance's summons (no wander).
namespace
{
    struct StockadeUnit
    {
        float x, y, z, wander;
        char const* name;
    };

    float StockadeDist(DcStockade::Point const& a, StockadeUnit const& u)
    {
        return std::sqrt((a.x - u.x) * (a.x - u.x) + (a.y - u.y) * (a.y - u.y) + (a.z - u.z) * (a.z - u.z));
    }

    // Kept as room trash at the nearest and the farthest its wander takes it (both
    // toward the boss and the room's center: the boss sits inside every room here).
    bool StockadeKept(RoomAggroBoss const& r, DcStockade::Point const& boss, StockadeUnit const& u, float shift)
    {
        float const toBoss = StockadeDist(boss, u) + shift;
        float const toRoom = RoomAggroRegistry::RoomDistance(r, boss.x, boss.y, boss.z, u.x, u.y, u.z) + shift;
        return RoomAggroRegistry::InRoomBand(r, u.y) &&
               RoomAggroRegistry::IsRoomTrashAt(r, 1708, toRoom, toBoss, r.pullOutRadius);
    }

    bool StockadeAlwaysKept(RoomAggroBoss const& r, DcStockade::Point const& boss, StockadeUnit const& u)
    {
        return StockadeKept(r, boss, u, -u.wander) && StockadeKept(r, boss, u, u.wander);
    }

    bool StockadeNeverKept(RoomAggroBoss const& r, DcStockade::Point const& boss, StockadeUnit const& u)
    {
        return !StockadeKept(r, boss, u, -u.wander) && !StockadeKept(r, boss, u, 0.0f);
    }

    // Every pull-out is under the bosses' 12yd detection and above zero (it forces
    // the advanced pull), no whitelist (any hostile: the hostages and guards are not).
    void StockadeRowIsSane(RoomAggroBoss const* r, float radius, float pullOut)
    {
        ASSERT_NE(r, nullptr);
        EXPECT_FLOAT_EQ(r->radius, radius);
        EXPECT_FLOAT_EQ(r->pullOutRadius, pullOut);
        EXPECT_GT(r->pullOutRadius, 0.0f);
        EXPECT_LT(r->pullOutRadius, DcStockade::BOSS_DETECTION);
        EXPECT_FLOAT_EQ(r->skirtRadius, 0.0f);
        EXPECT_FALSE(r->hasCampBox);
        EXPECT_TRUE(r->memberEntries.empty());
    }
}

TEST(RoomAggroRegistryTest, StockadeTargorrClearsHisPairAndDoor)
{
    namespace S = DcStockade;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(S::MAP_ID, S::NPC_TARGORR);
    StockadeRowIsSane(r, S::TARGORR_ROOM_RADIUS, S::TARGORR_ROOM_PULLOUT);
    EXPECT_FALSE(r->hasYBand);
    EXPECT_FALSE(r->hasRoomCenter);
    for (StockadeUnit const& u : { StockadeUnit{ 165.9f, 1.1f, -25.6f, 5.0f, "Prisoner 79086" },
                                   StockadeUnit{ 153.7f, 3.7f, -25.6f, 5.0f, "Captive 79081" },
                                   StockadeUnit{ 140.3f, 3.1f, -25.5f, 5.0f, "Captive 79062 (the door)" } })
        EXPECT_TRUE(StockadeAlwaysKept(*r, S::TARGORR_SPAWN, u)) << u.name;
    // The corridor's Prisoner is the walk in.
    EXPECT_TRUE(StockadeNeverKept(*r, S::TARGORR_SPAWN, { 131.1f, 3.3f, -25.5f, 0.0f, "Prisoner 79056" }));
}

TEST(RoomAggroRegistryTest, StockadeBruegalClearsHisCell)
{
    namespace S = DcStockade;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(S::MAP_ID, S::NPC_BRUEGAL);
    StockadeRowIsSane(r, S::BRUEGAL_ROOM_RADIUS, S::BRUEGAL_ROOM_PULLOUT);
    EXPECT_TRUE(r->hasYBand);
    for (StockadeUnit const& u : { StockadeUnit{ 145.5f, 43.4f, -34.8f, 0.0f, "Inmate 79082" },
                                   StockadeUnit{ 151.0f, 39.1f, -34.8f, 5.0f, "Prisoner 79083" },
                                   StockadeUnit{ 159.9f, 40.0f, -34.9f, 0.0f, "Inmate 79091 (the old pocket)" },
                                   StockadeUnit{ 131.2f, 40.9f, -33.9f, 0.0f, "Captive 79060 (the cell door)" } })
        EXPECT_TRUE(StockadeAlwaysKept(*r, S::BRUEGAL_SPAWN, u)) << u.name;
    // The cells north of his wall and the corridor beyond his door.
    for (StockadeUnit const& u : { StockadeUnit{ 161.1f, 54.0f, -34.9f, 0.0f, "Inmate 79094" },
                                   StockadeUnit{ 151.6f, 60.1f, -34.8f, 0.0f, "Inmate 79092" },
                                   StockadeUnit{ 162.7f, 59.2f, -34.9f, 0.0f, "Prisoner 79096" },
                                   StockadeUnit{ 148.4f, 65.1f, -34.8f, 0.0f, "Captive 79093" },
                                   StockadeUnit{ 128.6f, 49.0f, -33.9f, 0.0f, "Inmate 79058" } })
        EXPECT_TRUE(StockadeNeverKept(*r, S::BRUEGAL_SPAWN, u)) << u.name;
}

TEST(RoomAggroRegistryTest, StockadeDextrenClearsTheChamberAndTheWestHall)
{
    namespace S = DcStockade;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(S::MAP_ID, S::NPC_DEXTREN);
    StockadeRowIsSane(r, S::DEXTREN_ROOM_RADIUS, S::DEXTREN_ROOM_PULLOUT);
    ASSERT_TRUE(r->hasRoomCenter);
    EXPECT_FLOAT_EQ(r->roomCenterX, S::DEXTREN_ROOM_CENTER.x);
    EXPECT_FLOAT_EQ(r->roomCenterY, S::DEXTREN_ROOM_CENTER.y);
    for (StockadeUnit const& u : { StockadeUnit{ 167.4f, 127.9f, -33.9f, 0.0f, "Prisoner 79115 (6.9yd)" },
                                   StockadeUnit{ 161.1f, 129.3f, -33.9f, 0.0f, "Inmate 79114" },
                                   StockadeUnit{ 171.1f, 142.0f, -33.9f, 0.0f, "Inmate 79117" },
                                   StockadeUnit{ 176.1f, 142.7f, -33.9f, 0.0f, "Inmate 79119" },
                                   StockadeUnit{ 169.0f, 147.9f, -33.9f, 0.0f, "Inmate 79118" },
                                   StockadeUnit{ 156.3f, 109.5f, -35.2f, 0.0f, "Inmate 79108 (the bodies)" },
                                   StockadeUnit{ 147.5f, 111.8f, -35.2f, 5.0f, "Captive 79107" },
                                   StockadeUnit{ 148.5f, 103.2f, -35.2f, 5.0f, "Captive 79102" },
                                   StockadeUnit{ 155.7f, 99.6f, -35.2f, 5.0f, "Inmate 79104" } })
        EXPECT_TRUE(StockadeAlwaysKept(*r, S::DEXTREN_SPAWN, u)) << u.name;
    // The cells off the west hall's other doors.
    for (StockadeUnit const& u : { StockadeUnit{ 130.0f, 122.4f, -33.9f, 0.0f, "Inmate 79106" },
                                   StockadeUnit{ 171.1f, 93.3f, -33.9f, 0.0f, "Inmate 79103" },
                                   StockadeUnit{ 182.7f, 95.3f, -33.9f, 0.0f, "Inmate 79110" },
                                   StockadeUnit{ 142.0f, 84.1f, -33.9f, 5.0f, "Inmate 79095" } })
        EXPECT_TRUE(StockadeNeverKept(*r, S::DEXTREN_SPAWN, u)) << u.name;
}

TEST(RoomAggroRegistryTest, StockadeKamClearsHisRoomAndDoor)
{
    namespace S = DcStockade;
    RoomAggroBoss const* r = RoomAggroRegistry::Find(S::MAP_ID, S::NPC_KAM);
    StockadeRowIsSane(r, S::KAM_ROOM_RADIUS, S::KAM_ROOM_PULLOUT);
    EXPECT_TRUE(r->hasYBand);
    for (StockadeUnit const& u : { StockadeUnit{ 140.2f, -64.5f, -34.8f, 5.0f, "Insurgent 79085 (trail 3)" },
                                   StockadeUnit{ 150.3f, -76.8f, -34.9f, 5.0f, "Inmate 79100" },
                                   StockadeUnit{ 152.8f, -69.5f, -34.8f, 5.0f, "Inmate 79097" },
                                   StockadeUnit{ 124.7f, -70.9f, -33.9f, 5.0f, "Convict 79075 (the door)" } })
        EXPECT_TRUE(StockadeAlwaysKept(*r, S::KAM_SPAWN, u)) << u.name;
    // The cells north of his room.
    for (StockadeUnit const& u : { StockadeUnit{ 155.1f, -52.0f, -34.9f, 0.0f, "Convict 79089" },
                                   StockadeUnit{ 138.6f, -48.1f, -34.8f, 0.0f, "Convict 79078" },
                                   StockadeUnit{ 129.7f, -47.4f, -33.9f, 0.0f, "Convict 79063" } })
        EXPECT_TRUE(StockadeNeverKept(*r, S::KAM_SPAWN, u)) << u.name;
}

// Hamhock's hall is both Hamhock's and Bazil's arena (user ruling #20): its doors
// and its two dead-end arms are cleared before Hamhock, and Bazil's row keeps the
// same hall and adds his two companions in the chamber.
TEST(RoomAggroRegistryTest, StockadeHamhockAndBazilClearTheHall)
{
    namespace S = DcStockade;
    RoomAggroBoss const* h = RoomAggroRegistry::Find(S::MAP_ID, S::NPC_HAMHOCK);
    RoomAggroBoss const* b = RoomAggroRegistry::Find(S::MAP_ID, S::NPC_BAZIL);
    StockadeRowIsSane(h, S::HALL_ROOM_RADIUS, S::HAMHOCK_ROOM_PULLOUT);
    StockadeRowIsSane(b, S::HALL_ROOM_RADIUS, S::BAZIL_ROOM_PULLOUT);
    for (RoomAggroBoss const* r : { h, b })
    {
        ASSERT_TRUE(r->hasRoomCenter);
        EXPECT_FLOAT_EQ(r->roomCenterX, S::HALL_CENTER.x);
        EXPECT_FLOAT_EQ(r->roomCenterY, S::HALL_CENTER.y);
        EXPECT_FALSE(r->hasYBand);
    }

    StockadeUnit const hall[] = {
        { 114.6f, -86.4f, -33.9f, 5.0f, "Inmate 79084 (the wing door)" },
        { 126.3f, -116.8f, -33.9f, 0.0f, "Convict 79120 (north-east arm)" },
        { 132.3f, -123.6f, -33.9f, 0.0f, "Insurgent 79121 (north-east arm)" },
        { 82.6f, -94.8f, -33.9f, 5.0f, "Inmate 79076 (south-west arm)" },
    };
    for (StockadeUnit const& u : hall)
    {
        EXPECT_TRUE(StockadeAlwaysKept(*h, S::HAMHOCK_SPAWN, u)) << u.name;
        EXPECT_TRUE(StockadeAlwaysKept(*b, S::BAZIL_SPAWN, u)) << u.name;
    }
    // The south-west arm's Insurgent wanders across the edge; at its spawn it is in.
    StockadeUnit const insurgent{ 77.8f, -88.8f, -33.9f, 5.0f, "Insurgent 79037" };
    EXPECT_TRUE(StockadeKept(*h, S::HAMHOCK_SPAWN, insurgent, 0.0f));
    // The arms' far ends and Kam's wing.
    for (StockadeUnit const& u : { StockadeUnit{ 141.4f, -120.3f, -33.9f, 0.0f, "Inmate 79122" },
                                   StockadeUnit{ 139.7f, -128.9f, -33.9f, 0.0f, "Inmate 79123" },
                                   StockadeUnit{ 70.6f, -83.9f, -33.9f, 0.0f, "Convict 79039" },
                                   StockadeUnit{ 67.0f, -90.3f, -33.9f, 0.0f, "Convict 79071" },
                                   StockadeUnit{ 124.7f, -70.9f, -33.9f, 0.0f, "Convict 79075" },
                                   StockadeUnit{ 110.8f, -66.0f, -34.8f, 0.0f, "Insurgent 79049" } })
    {
        EXPECT_TRUE(StockadeNeverKept(*h, S::HAMHOCK_SPAWN, u)) << u.name;
        EXPECT_TRUE(StockadeNeverKept(*b, S::BAZIL_SPAWN, u)) << u.name;
    }

    // Bazil's companions are dragged out before him: kept, and outside his pull-out.
    for (DcStockade::Point const& p : { S::INSURGENT_SPOT, S::CONVICT_SPOT })
    {
        StockadeUnit const u{ p.x, p.y, p.z, 0.0f, "companion" };
        EXPECT_TRUE(StockadeAlwaysKept(*b, S::BAZIL_SPAWN, u)) << p.x;
        EXPECT_GT(StockadeDist(S::BAZIL_SPAWN, u), b->pullOutRadius + 0.5f) << p.x;
        EXPECT_LT(StockadeDist(S::BAZIL_SPAWN, u), S::BOSS_DETECTION) << p.x;   // why they go first
    }
}

// --- Dire Maul (429), the rework ------------------------------------------------
// Live spawns (acore_world.creature, 2026-12-07): position and wander distance. The
// pull-out (or, with none, the computed boss sphere the room value applies live)
// decides what comes with the boss; these checks use the row's pull-out, so a row
// without one is checked only for its radius and band.
namespace
{
    struct DmUnit
    {
        float x, y, z, wander;
        char const* name;
    };

    bool DmKept(RoomAggroBoss const& r, DcDireMaul::Point const& boss, DmUnit const& u)
    {
        float const toBoss = std::sqrt((boss.x - u.x) * (boss.x - u.x) + (boss.y - u.y) * (boss.y - u.y) +
                                       (boss.z - u.z) * (boss.z - u.z));
        float const toRoom = RoomAggroRegistry::RoomDistance(r, boss.x, boss.y, boss.z, u.x, u.y, u.z);
        return RoomAggroRegistry::InRoomBand(r, u.y) &&
               RoomAggroRegistry::IsRoomTrashAt(r, 13036, toRoom, toBoss, r.pullOutRadius);
    }

    RoomAggroBoss const* DmRow(uint32 boss, float radius, float pullOut)
    {
        RoomAggroBoss const* r = RoomAggroRegistry::Find(DcDireMaul::MAP_ID, boss);
        EXPECT_NE(r, nullptr) << boss;
        if (!r)
            return nullptr;
        EXPECT_FLOAT_EQ(r->radius, radius) << boss;
        EXPECT_FLOAT_EQ(r->pullOutRadius, pullOut) << boss;
        EXPECT_FLOAT_EQ(r->skirtRadius, 0.0f) << boss;
        EXPECT_FALSE(r->hasCampBox) << boss;
        EXPECT_TRUE(r->memberEntries.empty()) << boss;
        return r;
    }
}

TEST(RoomAggroRegistryTest, DireMaulRowsAndTheBossesWithout)
{
    namespace D = DcDireMaul;
    // The bosses whose fights have no pack the walk in leaves standing.
    for (uint32 none : { D::NPC_LETHTENDRIS, D::NPC_TENDRIS, D::NPC_PRINCE, D::NPC_IMMOLTHAR, D::NPC_KROMCRUSH })
        EXPECT_EQ(RoomAggroRegistry::Find(D::MAP_ID, none), nullptr) << none;
    // Pusillin's stock row stays.
    EXPECT_NE(RoomAggroRegistry::Find(D::MAP_ID, D::NPC_PUSILLIN), nullptr);
}

TEST(RoomAggroRegistryTest, DireMaulEastRooms)
{
    namespace D = DcDireMaul;
    // Hydrospawn: the imp pack on his floor, dragged out; the band keeps Zevrim's
    // floor above (y -435 to -444) out.
    RoomAggroBoss const* hydro = DmRow(D::NPC_HYDROSPAWN, D::HYDROSPAWN_ROOM_RADIUS, D::HYDROSPAWN_ROOM_PULLOUT);
    ASSERT_NE(hydro, nullptr);
    EXPECT_TRUE(hydro->hasYBand);
    for (DmUnit const& u : { DmUnit{ -3.1f, -456.8f, -58.5f, 2.0f, "Imp 248395" },
                             DmUnit{ -6.9f, -459.4f, -58.5f, 2.0f, "Hellcaller 248391" },
                             DmUnit{ -14.2f, -460.9f, -58.6f, 2.0f, "Imp 248393" } })
        EXPECT_TRUE(DmKept(*hydro, D::HYDROSPAWN_SPAWN, u)) << u.name;
    for (DmUnit const& u : { DmUnit{ 4.6f, -437.2f, -37.9f, 2.0f, "Hellcaller 248423 (Zevrim's floor)" },
                             DmUnit{ 21.9f, -408.8f, -58.5f, 0.0f, "Spores 247565" } })
        EXPECT_FALSE(DmKept(*hydro, D::HYDROSPAWN_SPAWN, u)) << u.name;

    // Zevrim: his floor's imps at 36 to 43yd; Hydrospawn (46.3) is outside.
    RoomAggroBoss const* zevrim = DmRow(D::NPC_ZEVRIM, D::ZEVRIM_ROOM_RADIUS, 0.0f);
    ASSERT_NE(zevrim, nullptr);
    for (DmUnit const& u : { DmUnit{ -1.0f, -435.3f, -38.0f, 2.0f, "Imp 248428" },
                             DmUnit{ 7.7f, -443.7f, -37.9f, 2.0f, "Imp 248427" } })
        EXPECT_TRUE(DmKept(*zevrim, D::ZEVRIM_SPAWN, u)) << u.name;
    EXPECT_FALSE(DmKept(*zevrim, D::ZEVRIM_SPAWN, { D::HYDROSPAWN_SPAWN.x, D::HYDROSPAWN_SPAWN.y,
                                                    D::HYDROSPAWN_SPAWN.z, 0.0f, "Hydrospawn" }));

    // Alzzin: the Spores and the lasher pack.
    RoomAggroBoss const* alzzin = DmRow(D::NPC_ALZZIN, D::ALZZIN_ROOM_RADIUS, 0.0f);
    ASSERT_NE(alzzin, nullptr);
    for (DmUnit const& u : { DmUnit{ 242.9f, -420.1f, -119.9f, 0.0f, "Spores 247562" },
                             DmUnit{ 290.4f, -470.0f, -119.9f, 2.0f, "Death Lash 248543" },
                             DmUnit{ 292.8f, -482.1f, -119.0f, 2.0f, "Whip Lasher 248548" } })
        EXPECT_TRUE(DmKept(*alzzin, D::ALZZIN_SPAWN, u)) << u.name;
}

TEST(RoomAggroRegistryTest, DireMaulWestRooms)
{
    namespace D = DcDireMaul;
    // Illyanna: the undead around her balcony are dragged out; Ferra comes with her.
    RoomAggroBoss const* illyanna = DmRow(D::NPC_ILLYANNA, D::ILLYANNA_ROOM_RADIUS, D::ILLYANNA_ROOM_PULLOUT);
    ASSERT_NE(illyanna, nullptr);
    for (DmUnit const& u : { DmUnit{ -105.7f, 535.6f, 28.7f, 0.0f, "Rotting Highborne 247961" },
                             DmUnit{ -61.6f, 526.8f, 28.7f, 0.0f, "Sorcerer 247880" },
                             DmUnit{ -54.9f, 568.5f, 28.7f, 0.0f, "Darter 247588" } })
        EXPECT_TRUE(DmKept(*illyanna, D::ILLYANNA_SPAWN, u)) << u.name;
    EXPECT_FALSE(DmKept(*illyanna, D::ILLYANNA_SPAWN, { -87.3f, 543.8f, 28.6f, 0.0f, "Ferra" }));

    // Kalendris: everything in his hall is dragged out before him.
    RoomAggroBoss const* kalendris =
        DmRow(D::NPC_KALENDRIS, D::KALENDRIS_ROOM_RADIUS, D::KALENDRIS_ROOM_PULLOUT);
    ASSERT_NE(kalendris, nullptr);
    for (DmUnit const& u : { DmUnit{ 32.1f, 567.0f, -4.3f, 8.0f, "Apparition 247893" },
                             DmUnit{ 33.9f, 557.8f, -4.3f, 8.0f, "Spirit 247907" },
                             DmUnit{ 21.8f, 551.8f, -4.4f, 8.0f, "Phantasm 247934" },
                             DmUnit{ 54.1f, 542.7f, -4.4f, 8.0f, "Apparition 247889" } })
        EXPECT_TRUE(DmKept(*kalendris, D::KALENDRIS_SPAWN, u)) << u.name;
}

TEST(RoomAggroRegistryTest, DireMaulNorthRooms)
{
    namespace D = DcDireMaul;
    RoomAggroBoss const* moldar = DmRow(D::NPC_MOLDAR, D::MOLDAR_ROOM_RADIUS, D::MOLDAR_ROOM_PULLOUT);
    ASSERT_NE(moldar, nullptr);
    for (DmUnit const& u : { DmUnit{ 404.8f, 9.2f, -25.0f, 5.0f, "Mastiff 248176" },
                             DmUnit{ 415.3f, -37.1f, -23.9f, 0.0f, "Mastiff 248108" },
                             DmUnit{ 404.6f, 33.3f, -25.3f, 0.0f, "Mastiff 248180" } })
        EXPECT_TRUE(DmKept(*moldar, D::MOLDAR_SPAWN, u)) << u.name;

    RoomAggroBoss const* kreeg = DmRow(D::NPC_KREEG, D::KREEG_ROOM_RADIUS, 0.0f);
    ASSERT_NE(kreeg, nullptr);
    for (DmUnit const& u : { DmUnit{ 469.8f, 66.3f, -3.8f, 0.0f, "Brute 247719" },
                             DmUnit{ 479.5f, 59.2f, -3.8f, 0.0f, "Mage-Lord 247757" } })
        EXPECT_TRUE(DmKept(*kreeg, D::KREEG_SPAWN, u)) << u.name;

    // The two patrolling guards: a fixed room on their courtyard / hall.
    RoomAggroBoss const* fengus = DmRow(D::NPC_FENGUS, D::FENGUS_ROOM_RADIUS, D::FENGUS_ROOM_PULLOUT);
    ASSERT_NE(fengus, nullptr);
    EXPECT_TRUE(fengus->hasRoomCenter);
    EXPECT_FLOAT_EQ(fengus->roomCenterX, D::FENGUS_ROOM_CENTER.x);
    RoomAggroBoss const* slipkik = DmRow(D::NPC_SLIPKIK, D::SLIPKIK_ROOM_RADIUS, D::SLIPKIK_ROOM_PULLOUT);
    ASSERT_NE(slipkik, nullptr);
    EXPECT_TRUE(slipkik->hasRoomCenter);
    EXPECT_FLOAT_EQ(slipkik->roomCenterY, D::SLIPKIK_ROOM_CENTER.y);
    // Neither room reaches the other section's walk: Kreeg's spot and the King's
    // hall are outside both.
    EXPECT_GT(RoomAggroRegistry::RoomDistance(*fengus, D::FENGUS_SPAWN.x, D::FENGUS_SPAWN.y, D::FENGUS_SPAWN.z,
                                              D::KREEG_SPAWN.x, D::KREEG_SPAWN.y, D::KREEG_SPAWN.z),
              fengus->radius);
    EXPECT_GT(RoomAggroRegistry::RoomDistance(*slipkik, D::SLIPKIK_SPAWN.x, D::SLIPKIK_SPAWN.y,
                                              D::SLIPKIK_SPAWN.z, D::GORDOK_SPAWN.x, D::GORDOK_SPAWN.y,
                                              D::GORDOK_SPAWN.z),
              slipkik->radius);

    // The King: the three Mastiffs at his door. Cho'Rush (10.6yd) comes with him.
    RoomAggroBoss const* king = DmRow(D::NPC_GORDOK, D::GORDOK_ROOM_RADIUS, 0.0f);
    ASSERT_NE(king, nullptr);
    for (DmUnit const& u : { DmUnit{ 792.7f, 495.5f, 37.3f, 5.0f, "Mastiff 248146" },
                             DmUnit{ 780.9f, 483.8f, 36.0f, 0.0f, "Mastiff 248145" },
                             DmUnit{ 778.8f, 490.1f, 35.1f, 5.0f, "Mastiff 248147" } })
        EXPECT_TRUE(DmKept(*king, D::GORDOK_SPAWN, u)) << u.name;
}

// --- Wailing Caverns (43), the rework ----------------------------------------
// Live spawns (acore_world.creature, 2026-12-09): position and wander distance.
// The rows clear what each boss report names before the pull; every pull-out is
// under the closest a room's unit ever comes to its boss, so all are dragged out.
namespace
{
    namespace W = DcWailingCaverns;

    struct WcUnit
    {
        float x, y, z, wander;
        char const* name;
    };

    float WcDist(W::Point const& a, WcUnit const& u)
    {
        return std::sqrt((a.x - u.x) * (a.x - u.x) + (a.y - u.y) * (a.y - u.y) + (a.z - u.z) * (a.z - u.z));
    }

    bool WcKept(RoomAggroBoss const& r, W::Point const& boss, WcUnit const& u, float shift)
    {
        float const toBoss = WcDist(boss, u) + shift;
        float const toRoom = RoomAggroRegistry::RoomDistance(r, boss.x, boss.y, boss.z, u.x, u.y, u.z) + shift;
        return RoomAggroRegistry::InRoomBand(r, u.y) &&
               RoomAggroRegistry::IsRoomTrashAt(r, 3637, toRoom, toBoss, r.pullOutRadius);
    }

    bool WcAlwaysKept(RoomAggroBoss const& r, W::Point const& boss, WcUnit const& u)
    {
        return WcKept(r, boss, u, -u.wander) && WcKept(r, boss, u, u.wander);
    }

    bool WcNeverKept(RoomAggroBoss const& r, W::Point const& boss, WcUnit const& u)
    {
        return !WcKept(r, boss, u, -u.wander) && !WcKept(r, boss, u, 0.0f);
    }

    // Every pull-out is under the bosses' 12yd detection and above zero (it forces
    // the advanced pull); no whitelist, no band, no fixed center.
    void WcRowIsSane(RoomAggroBoss const* r, float radius, float pullOut)
    {
        ASSERT_NE(r, nullptr);
        EXPECT_FLOAT_EQ(r->radius, radius);
        EXPECT_FLOAT_EQ(r->pullOutRadius, pullOut);
        EXPECT_GT(r->pullOutRadius, 0.0f);
        EXPECT_LT(r->pullOutRadius, 22.0f);   // Skum's (his Druids stand 22yd off); the rest under 12
        EXPECT_FLOAT_EQ(r->skirtRadius, 0.0f);
        EXPECT_FALSE(r->hasCampBox);
        EXPECT_FALSE(r->hasYBand);
        EXPECT_FALSE(r->hasRoomCenter);
        EXPECT_TRUE(r->memberEntries.empty());
    }
}

TEST(RoomAggroRegistryTest, WailingCavernsAnacondraClearsHerGuardians)
{
    RoomAggroBoss const* r = RoomAggroRegistry::Find(W::MAP_ID, W::NPC_ANACONDRA);
    WcRowIsSane(r, W::ANACONDRA_ROOM_RADIUS, W::ANACONDRA_ROOM_PULLOUT);
    for (WcUnit const& u : { WcUnit{ 11.6f, 290.1f, -87.3f, 3.0f, "Guardian 27360 (8.0yd)" },
                             WcUnit{ 24.2f, 282.8f, -87.9f, 3.0f, "Guardian 27359" },
                             WcUnit{ 2.7f, 312.2f, -88.9f, 5.0f, "Guardian 27367" },
                             WcUnit{ -10.1f, 307.8f, -88.5f, 5.0f, "Guardian 27364" },
                             WcUnit{ 30.5f, 269.4f, -87.2f, 2.0f, "Guardian 27361" } })
        EXPECT_TRUE(WcAlwaysKept(*r, W::ANACONDRA_SPAWN, u)) << u.name;
}

TEST(RoomAggroRegistryTest, WailingCavernsCobrahnDragsHisPythonsAndTheDruidOut)
{
    RoomAggroBoss const* r = RoomAggroRegistry::Find(W::MAP_ID, W::NPC_COBRAHN);
    WcRowIsSane(r, W::COBRAHN_ROOM_RADIUS, W::COBRAHN_ROOM_PULLOUT);
    for (WcUnit const& u : { WcUnit{ -151.7f, 412.0f, -72.7f, 2.0f, "Python 27387 (2.4yd)" },
                             WcUnit{ -149.0f, 415.9f, -72.7f, 2.0f, "Python 27381 (2.6yd)" },
                             WcUnit{ -127.5f, 410.5f, -72.6f, 0.0f, "Druid 27376 (24.0yd)" } })
        EXPECT_TRUE(WcAlwaysKept(*r, W::COBRAHN_SPAWN, u)) << u.name;
    EXPECT_TRUE(WcNeverKept(*r, W::COBRAHN_SPAWN, { -123.7f, 412.6f, -72.7f, 2.0f, "Adder 27375 (27.5yd)" }));
}

TEST(RoomAggroRegistryTest, WailingCavernsRareClearsHisDruidsAndShambler)
{
    RoomAggroBoss const* r = RoomAggroRegistry::Find(W::MAP_ID, W::NPC_FAERIE_DRAGON);
    WcRowIsSane(r, W::FAERIE_DRAGON_ROOM_RADIUS, W::FAERIE_DRAGON_ROOM_PULLOUT);
    for (WcUnit const& u : { WcUnit{ 0.5f, -58.1f, -66.8f, 0.0f, "Druid 85958 (2.2yd)" },
                             WcUnit{ -6.1f, -60.8f, -67.2f, 5.0f, "Shambler 85954" },
                             WcUnit{ 2.3f, -47.7f, -65.9f, 0.0f, "Druid 85959" } })
        EXPECT_TRUE(WcAlwaysKept(*r, W::FAERIE_DRAGON_SPAWN, u)) << u.name;
    for (WcUnit const& u : { WcUnit{ -32.1f, -44.1f, -65.0f, 5.0f, "Druid 85948 (34.3yd)" },
                             WcUnit{ -37.4f, -48.2f, -65.3f, 5.0f, "Shambler 85953 (38.3yd)" } })
        EXPECT_TRUE(WcNeverKept(*r, W::FAERIE_DRAGON_SPAWN, u)) << u.name;
}

TEST(RoomAggroRegistryTest, WailingCavernsPythasClearsHisRoom)
{
    RoomAggroBoss const* r = RoomAggroRegistry::Find(W::MAP_ID, W::NPC_PYTHAS);
    WcRowIsSane(r, W::PYTHAS_ROOM_RADIUS, W::PYTHAS_ROOM_PULLOUT);
    for (WcUnit const& u : { WcUnit{ 30.9f, -242.4f, -78.9f, 0.0f, "Druid 87108 (6.1yd)" },
                             WcUnit{ 22.7f, -238.8f, -78.3f, 5.0f, "Shambler 87105" },
                             WcUnit{ 7.6f, -261.8f, -69.1f, 1.0f, "Lasher 87102 (the ledge)" },
                             WcUnit{ -4.8f, -255.5f, -69.2f, 1.0f, "Lasher 87098 (the ledge)" },
                             WcUnit{ 10.8f, -203.0f, -82.7f, 1.0f, "Lasher 87106" },
                             WcUnit{ 4.9f, -207.1f, -81.0f, 1.0f, "Lasher 87103" },
                             WcUnit{ 14.4f, -194.2f, -83.2f, 1.0f, "Lasher 87110" },
                             WcUnit{ -11.5f, -261.0f, -68.0f, 0.0f, "Druid 86136 (the ledge)" },
                             WcUnit{ 7.4f, -193.4f, -82.2f, 1.0f, "Lasher 87109" },
                             WcUnit{ 2.6f, -195.0f, -81.4f, 0.0f, "Druid 87100 (57.4yd)" } })
        EXPECT_TRUE(WcAlwaysKept(*r, W::PYTHAS_SPAWN, u)) << u.name;
    EXPECT_TRUE(WcNeverKept(*r, W::PYTHAS_SPAWN, { 30.4f, -170.8f, -83.2f, 1.0f, "Lasher 87111 (70.7yd)" }));
}

TEST(RoomAggroRegistryTest, WailingCavernsSkumClearsTheTwoDruids)
{
    RoomAggroBoss const* r = RoomAggroRegistry::Find(W::MAP_ID, W::NPC_SKUM);
    WcRowIsSane(r, W::SKUM_ROOM_RADIUS, W::SKUM_ROOM_PULLOUT);
    for (WcUnit const& u : { WcUnit{ -269.4f, -297.8f, -67.7f, 0.0f, "Druid 87128 (22.2yd)" },
                             WcUnit{ -264.5f, -301.8f, -68.4f, 0.0f, "Druid 87129 (23.8yd)" } })
        EXPECT_TRUE(WcAlwaysKept(*r, W::SKUM_SPAWN, u)) << u.name;
}

TEST(RoomAggroRegistryTest, WailingCavernsSerpentisClearsHisVenomwingAndDruid)
{
    RoomAggroBoss const* r = RoomAggroRegistry::Find(W::MAP_ID, W::NPC_SERPENTIS);
    WcRowIsSane(r, W::SERPENTIS_ROOM_RADIUS, W::SERPENTIS_ROOM_PULLOUT);
    for (WcUnit const& u : { WcUnit{ -111.0f, -16.1f, -28.5f, 5.0f, "Venomwing 38147 (12.5yd)" },
                             WcUnit{ -102.1f, -8.8f, -29.1f, 0.0f, "Druid 38146 (24.0yd)" } })
        EXPECT_TRUE(WcAlwaysKept(*r, W::SERPENTIS_SPAWN, u)) << u.name;
    EXPECT_TRUE(WcNeverKept(*r, W::SERPENTIS_SPAWN, { -145.7f, 2.4f, -28.6f, 5.0f, "Dreadfang 38121 (37.2yd)" }));
}

// Kresh (neutral, patrolling), Verdan and Mutanus have no row; the map's room gate
// is the conditional event that holds each pull until its room is empty.
TEST(RoomAggroRegistryTest, WailingCavernsKreshVerdanAndMutanusHaveNoRoom)
{
    for (uint32 entry : { W::NPC_KRESH, W::NPC_VERDAN, W::NPC_MUTANUS })
        EXPECT_EQ(RoomAggroRegistry::Find(W::MAP_ID, entry), nullptr) << entry;
    EXPECT_TRUE(DungeonEventRegistry::HasRoomAggroEvent(W::MAP_ID));
    DungeonEvent const* gate = DungeonEventRegistry::Find(W::MAP_ID, W::EVENT_ROOM_AGGRO);
    ASSERT_NE(gate, nullptr);
    EXPECT_TRUE(DungeonEventRegistry::IsRoomAggroPreClear(*gate));
}

// --- Razorfen Kraul (47), the rework -----------------------------------------
// Live spawns (acore_world.creature, 2026-12-10): position and wander distance.
// Roogug and Aggem's rows are seen from their moved spots (D1, D3); the units the
// boss revs hide are left out. Every pull-out sits under the closest a row's unit
// comes to its boss, so all are dragged out; Charlga's row is measured from her
// ramp foot (a fixed center) with no pull-out.
namespace
{
    namespace RK = DcRazorfenKraul;

    struct RfkUnit
    {
        float x, y, z, wander;
        char const* name;
    };

    float RfkDist(RK::Point const& a, RfkUnit const& u)
    {
        return std::sqrt((a.x - u.x) * (a.x - u.x) + (a.y - u.y) * (a.y - u.y) + (a.z - u.z) * (a.z - u.z));
    }

    bool RfkKept(RoomAggroBoss const& r, RK::Point const& boss, RfkUnit const& u, float shift)
    {
        float const toBoss = RfkDist(boss, u) + shift;
        float const toRoom = RoomAggroRegistry::RoomDistance(r, boss.x, boss.y, boss.z, u.x, u.y, u.z) + shift;
        return RoomAggroRegistry::InRoomBand(r, u.y) &&
               RoomAggroRegistry::IsRoomTrashAt(r, 4442, toRoom, toBoss, r.pullOutRadius);
    }

    bool RfkAlwaysKept(RoomAggroBoss const& r, RK::Point const& boss, RfkUnit const& u)
    {
        return RfkKept(r, boss, u, -u.wander) && RfkKept(r, boss, u, u.wander);
    }

    bool RfkNeverKept(RoomAggroBoss const& r, RK::Point const& boss, RfkUnit const& u)
    {
        return !RfkKept(r, boss, u, -u.wander) && !RfkKept(r, boss, u, 0.0f);
    }

    // Every row: no whitelist, no band, no camp box, no skirt.
    RoomAggroBoss const* RfkRow(uint32 entry, float radius, float pullOut)
    {
        RoomAggroBoss const* r = RoomAggroRegistry::Find(RK::MAP_ID, entry);
        EXPECT_NE(r, nullptr) << entry;
        if (!r)
            return nullptr;
        EXPECT_FLOAT_EQ(r->radius, radius) << entry;
        EXPECT_FLOAT_EQ(r->pullOutRadius, pullOut) << entry;
        EXPECT_LT(r->pullOutRadius, r->radius) << entry;
        EXPECT_FLOAT_EQ(r->skirtRadius, 0.0f) << entry;
        EXPECT_FALSE(r->hasCampBox) << entry;
        EXPECT_EQ(r->hasYBand, entry == RK::NPC_CHARLGA) << entry;
        EXPECT_TRUE(r->memberEntries.empty()) << entry;
        return r;
    }
}

TEST(RoomAggroRegistryTest, RazorfenKraulRoogugClearsTheTrunkPack)
{
    RoomAggroBoss const* r = RfkRow(RK::NPC_ROOGUG, RK::ROOGUG_ROOM_RADIUS, RK::ROOGUG_ROOM_PULLOUT);
    ASSERT_NE(r, nullptr);
    EXPECT_FALSE(r->hasRoomCenter);
    for (RfkUnit const& u : { RfkUnit{ 2004.8f, 1530.5f, 81.0f, 0.0f, "Warrior 87291 (25.8yd)" },
                              RfkUnit{ 2033.6f, 1530.4f, 80.7f, 0.0f, "Quilguard 87284" },
                              RfkUnit{ 2015.5f, 1537.2f, 80.9f, 3.0f, "Handler 87288" },
                              RfkUnit{ 2029.9f, 1538.7f, 81.1f, 0.0f, "Quilguard 87285 (32.0yd)" } })
        EXPECT_TRUE(RfkAlwaysKept(*r, RK::ROOGUG_SPOT, u)) << u.name;
    for (RfkUnit const& u : { RfkUnit{ 2036.8f, 1475.8f, 67.6f, 0.0f, "Defender 87359 (39.3yd)" },
                              RfkUnit{ 2016.1f, 1550.6f, 81.2f, 0.0f, "Warrior 87290 (41.9yd)" } })
        EXPECT_TRUE(RfkNeverKept(*r, RK::ROOGUG_SPOT, u)) << u.name;
}

TEST(RoomAggroRegistryTest, RazorfenKraulJargbaClearsHisLedgeAndTheDefendersBelow)
{
    RoomAggroBoss const* r = RfkRow(RK::NPC_JARGBA, RK::JARGBA_ROOM_RADIUS, RK::JARGBA_ROOM_PULLOUT);
    ASSERT_NE(r, nullptr);
    for (RfkUnit const& u : { RfkUnit{ 2140.5f, 1413.8f, 73.9f, 0.0f, "Acolyte 87401 (6.5yd)" },
                              RfkUnit{ 2154.7f, 1414.6f, 74.2f, 0.0f, "Groundshaker 87405" },
                              RfkUnit{ 2143.6f, 1430.9f, 75.9f, 0.0f, "Totemic 87399" },
                              RfkUnit{ 2155.1f, 1429.7f, 74.3f, 0.0f, "Groundshaker 87403" },
                              RfkUnit{ 2124.2f, 1434.8f, 64.4f, 0.0f, "Defender 87397" },
                              RfkUnit{ 2119.6f, 1430.0f, 64.2f, 0.0f, "Defender 87398" },
                              RfkUnit{ 2121.0f, 1435.0f, 64.3f, 0.0f, "Rotting Agam'ar 84369" },
                              RfkUnit{ 2143.3f, 1450.4f, 78.0f, 0.0f, "Groundshaker 87402" },
                              RfkUnit{ 2116.9f, 1439.5f, 64.0f, 0.0f, "Defender 87396 (42.1yd)" } })
        EXPECT_TRUE(RfkAlwaysKept(*r, RK::JARGBA_SPOT, u)) << u.name;
    EXPECT_TRUE(RfkNeverKept(*r, RK::JARGBA_SPOT, { 2163.2f, 1460.3f, 73.9f, 0.0f, "Dustweaver 87404 (51.9yd)" }));
}

TEST(RoomAggroRegistryTest, RazorfenKraulAggemClearsThePackBeforeHim)
{
    RoomAggroBoss const* r = RfkRow(RK::NPC_AGGEM, RK::AGGEM_ROOM_RADIUS, RK::AGGEM_ROOM_PULLOUT);
    ASSERT_NE(r, nullptr);
    for (RfkUnit const& u : { RfkUnit{ 2152.1f, 1525.3f, 72.9f, 2.0f, "Defender 87355 (26.2yd)" },
                              RfkUnit{ 2181.5f, 1569.1f, 74.9f, 0.0f, "Champion 87411" },
                              RfkUnit{ 2174.5f, 1571.7f, 75.0f, 0.0f, "Champion 87412 (28.7yd)" } })
        EXPECT_TRUE(RfkAlwaysKept(*r, RK::AGGEM_SPOT, u)) << u.name;
    for (RfkUnit const& u : { RfkUnit{ 2157.6f, 1508.8f, 67.5f, 0.0f, "Defender 87368 (37.4yd)" },
                              RfkUnit{ 2160.1f, 1507.1f, 67.1f, 0.0f, "Defender 87367 (38.2yd)" } })
        EXPECT_TRUE(RfkNeverKept(*r, RK::AGGEM_SPOT, u)) << u.name;
}

TEST(RoomAggroRegistryTest, RazorfenKraulRamtuskClearsTheFloorBelowHisDais)
{
    RoomAggroBoss const* r = RfkRow(RK::NPC_RAMTUSK, RK::RAMTUSK_ROOM_RADIUS, RK::RAMTUSK_ROOM_PULLOUT);
    ASSERT_NE(r, nullptr);
    for (RfkUnit const& u : { RfkUnit{ 2177.5f, 1638.8f, 81.1f, 0.0f, "Totemic 87382 (26.1yd)" },
                              RfkUnit{ 2182.2f, 1623.4f, 81.4f, 0.0f, "Earthbreaker 87385" },
                              RfkUnit{ 2207.6f, 1611.8f, 81.6f, 2.0f, "Sage 87381" },
                              RfkUnit{ 2189.8f, 1608.4f, 80.4f, 0.0f, "Earthbreaker 87384" },
                              RfkUnit{ 2213.5f, 1602.7f, 81.3f, 2.0f, "Sage 87389" },
                              RfkUnit{ 2161.2f, 1628.1f, 81.7f, 0.0f, "Champion 87356" },
                              RfkUnit{ 2159.3f, 1636.0f, 81.9f, 0.0f, "Champion 87383 (44.2yd)" } })
        EXPECT_TRUE(RfkAlwaysKept(*r, RK::RAMTUSK_SPOT, u)) << u.name;
    EXPECT_TRUE(RfkNeverKept(*r, RK::RAMTUSK_SPOT, { 2183.1f, 1596.4f, 79.9f, 2.0f, "Totemic 87378 (48.4yd)" }));
    // The Spearhides (5yd) are his band: inside the pull-out, they come with him.
    EXPECT_FALSE(RfkKept(*r, RK::RAMTUSK_SPOT, { 2198.4f, 1642.1f, 86.1f, 0.0f, "Spearhide 87388" }, 0.0f));
}

TEST(RoomAggroRegistryTest, RazorfenKraulRaresClearTheirArenas)
{
    RoomAggroBoss const* h = RfkRow(RK::NPC_HALMGAR, RK::HALMGAR_ROOM_RADIUS, RK::HALMGAR_ROOM_PULLOUT);
    ASSERT_NE(h, nullptr);
    for (RfkUnit const& u : { RfkUnit{ 2122.6f, 1707.9f, 80.5f, 0.0f, "Earthbreaker 87331 (13.3yd)" },
                              RfkUnit{ 2133.7f, 1699.0f, 80.8f, 0.0f, "Stalker 87421" },
                              RfkUnit{ 2129.7f, 1707.6f, 80.1f, 1.0f, "Sage 87414 (16.6yd)" } })
        EXPECT_TRUE(RfkAlwaysKept(*h, RK::HALMGAR_SPOT, u)) << u.name;
    EXPECT_FALSE(RfkKept(*h, RK::HALMGAR_SPOT, { 2117.2f, 1693.7f, 80.6f, 0.0f, "Earthbreaker 87327" }, 0.0f));
    EXPECT_TRUE(RfkNeverKept(*h, RK::HALMGAR_SPOT, { 2125.6f, 1658.2f, 82.4f, 0.0f, "Champion 87350 (37.8yd)" }));

    RoomAggroBoss const* b = RfkRow(RK::NPC_BLIND_HUNTER, RK::BLIND_HUNTER_ROOM_RADIUS,
                                    RK::BLIND_HUNTER_ROOM_PULLOUT);
    ASSERT_NE(b, nullptr);
    EXPECT_TRUE(RfkAlwaysKept(*b, RK::BLIND_HUNTER_SPOT, { 2188.9f, 1974.8f, 55.8f, 3.0f, "Bat 87470 (12.4yd)" }));
    EXPECT_TRUE(RfkNeverKept(*b, RK::BLIND_HUNTER_SPOT, { 2161.9f, 1961.0f, 58.6f, 3.0f, "Bat 87473 (42.5yd)" }));
}

// Charlga: measured from the ramp foot. Both approach Stalkers in; the lower
// cave's priest under the platform out (the Y band: wandered toward the foot he
// comes to 39.3yd of it through the floor); no pull-out.
TEST(RoomAggroRegistryTest, RazorfenKraulCharlgaClearsTheRampApproachFromTheFoot)
{
    RoomAggroBoss const* r = RfkRow(RK::NPC_CHARLGA, RK::CHARLGA_ROOM_RADIUS, 0.0f);
    ASSERT_NE(r, nullptr);
    EXPECT_TRUE(r->hasRoomCenter);
    EXPECT_NEAR(r->roomCenterX, RK::CHARLGA_RAMP_FOOT.x, 0.01f);
    EXPECT_NEAR(r->roomCenterY, RK::CHARLGA_RAMP_FOOT.y, 0.01f);
    EXPECT_NEAR(r->roomCenterZ, RK::CHARLGA_RAMP_FOOT.z, 0.01f);
    EXPECT_FLOAT_EQ(r->minY, RK::CHARLGA_ROOM_MIN_Y);
    EXPECT_FLOAT_EQ(r->maxY, RK::CHARLGA_ROOM_MAX_Y);
    EXPECT_FALSE(RoomAggroRegistry::InRoomBand(*r, 1862.4f + 2.0f));   // the priest at his near edge
    for (RfkUnit const& u : { RfkUnit{ 2161.9f, 1920.4f, 66.6f, 0.0f, "Stalker 87489 (32.9yd)" },
                              RfkUnit{ 2160.9f, 1929.8f, 65.8f, 0.0f, "Stalker 87488 (40.0yd)" } })
        EXPECT_TRUE(RfkKept(*r, RK::CHARLGA_SPOT, u, 0.0f)) << u.name;
    EXPECT_TRUE(RfkNeverKept(*r, RK::CHARLGA_SPOT, { 2190.8f, 1862.4f, 58.5f, 2.0f, "Priest 87457 (41.2yd)" }));
    EXPECT_TRUE(RfkNeverKept(*r, RK::CHARLGA_SPOT, { 2156.9f, 1934.3f, 65.8f, 0.0f, "Champion 87465 (45.9yd)" }));
}

// The Tainted Blood: the approach's Agam'ar in, the upper tier 16yd up out. The
// Raging Agam'ar 87320 (31.3yd, wander 3) is in at his spawn only: wandered to
// his far edge he is outside the row (a straggler the gate can miss).
TEST(RoomAggroRegistryTest, RazorfenKraulTaintedBloodClearsTheApproach)
{
    RoomAggroBoss const* r = RfkRow(RK::NPC_TAINTED_BLOOD, RK::TAINTED_BLOOD_ROOM_RADIUS,
                                    RK::TAINTED_BLOOD_ROOM_PULLOUT);
    ASSERT_NE(r, nullptr);
    for (RfkUnit const& u : { RfkUnit{ 2034.6f, 1761.8f, 60.3f, 3.0f, "Raging Agam'ar 87427 (21.5yd)" },
                              RfkUnit{ 2046.6f, 1765.3f, 59.5f, 3.0f, "Agam'ar 87423 (26.1yd)" } })
        EXPECT_TRUE(RfkAlwaysKept(*r, RK::TAINTED_BLOOD_SPOT, u)) << u.name;
    EXPECT_TRUE(RfkKept(*r, RK::TAINTED_BLOOD_SPOT, { 2044.2f, 1709.9f, 59.7f, 3.0f, "Raging Agam'ar 87320" }, 0.0f));
    for (RfkUnit const& u : { RfkUnit{ 2065.2f, 1734.0f, 76.6f, 0.0f, "Earthbreaker 87330 (32.2yd, up)" },
                              RfkUnit{ 2066.0f, 1742.9f, 76.7f, 0.0f, "Stalker 87329 (32.3yd, up)" } })
        EXPECT_TRUE(RfkNeverKept(*r, RK::TAINTED_BLOOD_SPOT, u)) << u.name;
}

// Agathelos has no row (the ward door event clears his hall); the map's room
// gate is the conditional event.
TEST(RoomAggroRegistryTest, RazorfenKraulAgathelosHasNoRoomAndTheMapHasTheGate)
{
    EXPECT_EQ(RoomAggroRegistry::Find(RK::MAP_ID, RK::NPC_AGATHELOS), nullptr);
    EXPECT_TRUE(DungeonEventRegistry::HasRoomAggroEvent(RK::MAP_ID));
    DungeonEvent const* gate = DungeonEventRegistry::Find(RK::MAP_ID, RK::EVENT_ROOM_AGGRO);
    ASSERT_NE(gate, nullptr);
    EXPECT_TRUE(DungeonEventRegistry::IsRoomAggroPreClear(*gate));
}

// ---- Razorfen Downs (map 129): the rework's two room rows ----------------------
// Spawns from the live world (2026-12-13) with the S0 rev's hides applied (the
// stock skeletons round Mordresh's mound and the hall patrols that cross
// Glutton's corpses are hidden). Neither boss calls assistance, so each row lists
// the units its boss report names, by entry; each pull-out sits under the closest
// kept unit, so all are dragged out.
namespace
{
    namespace RD = DcRazorfenDowns;

    struct RfdUnit
    {
        uint32 entry;
        float x, y, z;
        char const* name;
    };

    bool RfdKept(RoomAggroBoss const& r, RD::Point const& boss, RfdUnit const& u)
    {
        float const toBoss = std::sqrt((boss.x - u.x) * (boss.x - u.x) + (boss.y - u.y) * (boss.y - u.y) +
                                       (boss.z - u.z) * (boss.z - u.z));
        float const toRoom = RoomAggroRegistry::RoomDistance(r, boss.x, boss.y, boss.z, u.x, u.y, u.z);
        return RoomAggroRegistry::InRoomBand(r, u.y) &&
               RoomAggroRegistry::IsRoomTrashAt(r, u.entry, toRoom, toBoss, r.pullOutRadius);
    }

    RoomAggroBoss const* RfdRow(uint32 entry, float radius, float pullOut)
    {
        RoomAggroBoss const* r = RoomAggroRegistry::Find(RD::MAP_ID, entry);
        EXPECT_NE(r, nullptr) << entry;
        if (!r)
            return nullptr;
        EXPECT_FLOAT_EQ(r->radius, radius) << entry;
        EXPECT_FLOAT_EQ(r->pullOutRadius, pullOut) << entry;
        EXPECT_LT(r->pullOutRadius, r->radius) << entry;
        EXPECT_FLOAT_EQ(r->skirtRadius, 0.0f) << entry;
        EXPECT_FALSE(r->hasCampBox) << entry;
        EXPECT_FALSE(r->hasYBand) << entry;
        EXPECT_FALSE(r->hasRoomCenter) << entry;
        return r;
    }
}

// Mordresh (S0, D3): Ambassador Malcin alone, moved to the mound's foot; the
// flock is his own summons and his stock skeletons are hidden (and not on the
// list should a hide be missing).
TEST(RoomAggroRegistryTest, RazorfenDownsMordreshClearsMalcinOnly)
{
    RoomAggroBoss const* r = RfdRow(RD::NPC_MORDRESH, RD::MORDRESH_ROOM_RADIUS, RD::MORDRESH_ROOM_PULLOUT);
    ASSERT_NE(r, nullptr);
    ASSERT_EQ(r->memberEntries.size(), 1u);
    EXPECT_EQ(r->memberEntries[0], RD::NPC_MALCIN);
    EXPECT_TRUE(RfdKept(*r, RD::MORDRESH_SPAWN,
                        { RD::NPC_MALCIN, RD::MALCIN_SPOT.x, RD::MALCIN_SPOT.y, RD::MALCIN_SPOT.z, "Malcin" }));
    EXPECT_FALSE(RfdKept(*r, RD::MORDRESH_SPAWN, { 7343, 2473.98f, 664.48f, 56.1f, "Skeleton 87177 (hidden)" }));
}

// Glutton (D4): the hall's floor, by entry; the ledge above (z 35.7 to 38.1) is
// never chased, nor are the hall patrols S0 hides. The Warrior 87221 (2.8 yd from
// corpse cell 2) is hidden too (HANDOFF s10 #38 B), so it is not on the list.
TEST(RoomAggroRegistryTest, RazorfenDownsGluttonClearsTheHallNotTheLedge)
{
    RoomAggroBoss const* r = RfdRow(RD::NPC_GLUTTON, RD::GLUTTON_ROOM_RADIUS, RD::GLUTTON_ROOM_PULLOUT);
    ASSERT_NE(r, nullptr);
    EXPECT_EQ(r->memberEntries.size(), 4u);
    for (RfdUnit const& u : { RfdUnit{ 7348, 2473.36f, 993.73f, 23.37f, "Thorn Eater 42687 (13.9yd)" },
                              RfdUnit{ 7344, 2481.96f, 995.56f, 23.8f, "Warrior 31977" },
                              RfdUnit{ 7344, 2472.65f, 986.83f, 23.7f, "Warrior 42684" },
                              RfdUnit{ 7352, 2480.73f, 989.42f, 23.71f, "Frozen Soul 31976" },
                              RfdUnit{ 7341, 2446.91f, 1026.77f, 25.62f, "Frostweaver 87220" },
                              RfdUnit{ 7348, 2453.93f, 1036.68f, 24.72f, "Thorn Eater 87223" },
                              RfdUnit{ 7348, 2442.37f, 1031.18f, 25.33f, "Thorn Eater 87222 (35.9yd)" } })
        EXPECT_TRUE(RfdKept(*r, RD::GLUTTON_SPAWN, u)) << u.name;
    for (RfdUnit const& u : { RfdUnit{ 7343, 2450.35f, 987.24f, 36.53f, "Skeleton 87210 (ledge)" },
                              RfdUnit{ 7347, 2438.43f, 1011.83f, 38.14f, "Boneflayer 87212 (ledge)" },
                              RfdUnit{ 7347, 2454.7f, 977.55f, 35.72f, "Boneflayer 42693 (ledge)" },
                              RfdUnit{ 7346, 2457.98f, 971.79f, 36.53f, "Centurion 42682 (ledge)" },
                              RfdUnit{ 7343, 2463.37f, 1015.05f, 24.33f, "Skeleton 42709 (patrol, hidden)" } })
        EXPECT_FALSE(RfdKept(*r, RD::GLUTTON_SPAWN, u)) << u.name;
}

// Tuten'kash, Ragglesnout and Amnennar have no row; the map has the pre-clear gate.
TEST(RoomAggroRegistryTest, RazorfenDownsHasTwoRowsAndTheGate)
{
    EXPECT_EQ(RoomAggroRegistry::Find(RD::MAP_ID, RD::NPC_TUTENKASH), nullptr);
    EXPECT_EQ(RoomAggroRegistry::Find(RD::MAP_ID, RD::NPC_RAGGLESNOUT), nullptr);
    EXPECT_EQ(RoomAggroRegistry::Find(RD::MAP_ID, RD::NPC_AMNENNAR), nullptr);
    EXPECT_TRUE(DungeonEventRegistry::HasRoomAggroEvent(RD::MAP_ID));
    DungeonEvent const* gate = DungeonEventRegistry::Find(RD::MAP_ID, RD::EVENT_ROOM_AGGRO);
    ASSERT_NE(gate, nullptr);
    EXPECT_TRUE(DungeonEventRegistry::IsRoomAggroPreClear(*gate));
}

// ===== Maraudon (349), the rework =====
//
// Spawns from the live world (2026-12-17) with the S0 rev's moves and hides applied
// (Meshlok, Rotgrip and Gizlock at their new spots; the four Diemetradons at
// Gizlock's ledge hidden). No boss calls or answers assistance, so each row lists
// the units its boss report names, by entry; each pull-out sits under the closest
// kept unit (wander and patrol included), so all are dragged out.
namespace
{
    namespace MA = DcMaraudon;

    struct MaraUnit
    {
        uint32 entry;
        float x, y, z;
        char const* name;
    };

    bool MaraKept(RoomAggroBoss const& r, MA::Point const& boss, MaraUnit const& u)
    {
        float const toBoss = std::sqrt((boss.x - u.x) * (boss.x - u.x) + (boss.y - u.y) * (boss.y - u.y) +
                                       (boss.z - u.z) * (boss.z - u.z));
        float const toRoom = RoomAggroRegistry::RoomDistance(r, boss.x, boss.y, boss.z, u.x, u.y, u.z);
        return RoomAggroRegistry::InRoomBand(r, u.y) &&
               RoomAggroRegistry::IsRoomTrashAt(r, u.entry, toRoom, toBoss, r.pullOutRadius);
    }

    RoomAggroBoss const* MaraRow(uint32 entry, float radius, float pullOut)
    {
        RoomAggroBoss const* r = RoomAggroRegistry::Find(MA::MAP_ID, entry);
        EXPECT_NE(r, nullptr) << entry;
        if (!r)
            return nullptr;
        EXPECT_FLOAT_EQ(r->radius, radius) << entry;
        EXPECT_FLOAT_EQ(r->pullOutRadius, pullOut) << entry;
        EXPECT_GT(r->pullOutRadius, 0.0f) << entry;
        EXPECT_LT(r->pullOutRadius, r->radius) << entry;
        EXPECT_FLOAT_EQ(r->skirtRadius, 0.0f) << entry;
        EXPECT_FALSE(r->hasCampBox) << entry;
        EXPECT_FALSE(r->hasYBand) << entry;
        EXPECT_FALSE(r->hasRoomCenter) << entry;
        return r;
    }
}

// Noxxion (D1): the Vile Larvae on his pond's rim within 40 yd (29.8 to 39.7);
// the three beyond stay for the route's own pulls.
TEST(RoomAggroRegistryTest, MaraudonNoxxionClearsTheLarvaeOnTheRim)
{
    RoomAggroBoss const* r = MaraRow(MA::NPC_NOXXION, MA::NOXXION_ROOM_RADIUS, MA::NOXXION_ROOM_PULLOUT);
    ASSERT_NE(r, nullptr);
    ASSERT_EQ(r->memberEntries.size(), 1u);
    EXPECT_EQ(r->memberEntries[0], MA::NPC_VILE_LARVA);
    for (MaraUnit const& u : { MaraUnit{ 12218, 1102.86f, -201.505f, -74.7568f, "Larva 54447 (29.8yd)" },
                               MaraUnit{ 12218, 1097.1f, -212.174f, -74.5568f, "Larva 54444 (39.7yd)" } })
        EXPECT_TRUE(MaraKept(*r, MA::NOXXION_SPAWN, u)) << u.name;
    EXPECT_FALSE(MaraKept(*r, MA::NOXXION_SPAWN, { 12218, 1091.68f, -208.849f, -74.6908f, "Larva 54391 (42.8yd)" }));
}

// Razorlash (D2): the five Constrictor Vines in the east arm (guids 54468-54472),
// not the sixth at 65 yd nor the Barbed Lasher beside it.
TEST(RoomAggroRegistryTest, MaraudonRazorlashClearsTheFiveVines)
{
    RoomAggroBoss const* r = MaraRow(MA::NPC_RAZORLASH, MA::RAZORLASH_ROOM_RADIUS, MA::RAZORLASH_ROOM_PULLOUT);
    ASSERT_NE(r, nullptr);
    ASSERT_EQ(r->memberEntries.size(), 1u);
    EXPECT_EQ(r->memberEntries[0], MA::NPC_CONSTRICTOR_VINE);
    for (MaraUnit const& u : { MaraUnit{ 12220, 980.792f, -54.4659f, -61.8292f, "Vine 54469 (44.4yd)" },
                               MaraUnit{ 12220, 976.132f, -58.5746f, -61.828f, "Vine 54470" },
                               MaraUnit{ 12220, 982.695f, -62.1626f, -61.8266f, "Vine 54468" },
                               MaraUnit{ 12220, 954.335f, -61.6697f, -62.0561f, "Vine 54472" },
                               MaraUnit{ 12220, 958.615f, -64.748f, -62.0542f, "Vine 54471 (58.2yd)" } })
        EXPECT_TRUE(MaraKept(*r, MA::RAZORLASH_SPAWN, u)) << u.name;
    for (MaraUnit const& u : { MaraUnit{ 12220, 952.156f, -69.6218f, -61.8973f, "Vine 54462 (65.2yd)" },
                               MaraUnit{ 12219, 958.699f, -72.8189f, -61.8155f, "Lasher 54461" } })
        EXPECT_FALSE(MaraKept(*r, MA::RAZORLASH_SPAWN, u)) << u.name;
}

// Vyletongue (D3): his far two Shadowstalkers and the Deeprots at the cave's edges
// (CLEAR5); the Noxious Slimes on the level below and the Trickster pack beyond are
// not his room.
TEST(RoomAggroRegistryTest, MaraudonVyletongueClearsHisFourShadowstalkers)
{
    RoomAggroBoss const* r = MaraRow(MA::NPC_VYLETONGUE, MA::VYLETONGUE_ROOM_RADIUS, MA::VYLETONGUE_ROOM_PULLOUT);
    ASSERT_NE(r, nullptr);
    ASSERT_EQ(r->memberEntries.size(), 3u);
    EXPECT_EQ(r->memberEntries[0], MA::NPC_PUTRIDUS_SHADOWSTALKER);
    EXPECT_EQ(r->memberEntries[1], MA::NPC_DEEPROT_STOMPER);
    EXPECT_EQ(r->memberEntries[2], MA::NPC_DEEPROT_TANGLER);
    for (MaraUnit const& u : { MaraUnit{ 13142, 688.9f, -164.7f, -48.7f, "Tangler 54635 (81.3yd)" },
                               MaraUnit{ 13141, 669.3f, -153.0f, -50.1f, "Stomper 54660 (103.8yd)" } })
        EXPECT_TRUE(MaraKept(*r, MA::VYLETONGUE_SPAWN, u)) << u.name;
    for (MaraUnit const& u : { MaraUnit{ 11792, 721.642f, -227.507f, -47.166f, "Stalker 54586" },
                               MaraUnit{ 11792, 721.573f, -211.075f, -47.166f, "Stalker 54585 (28.6yd)" } })
        EXPECT_TRUE(MaraKept(*r, MA::VYLETONGUE_SPAWN, u)) << u.name;
    // His formation pair (CLEAR6): inside the pull-out, they come with him.
    for (MaraUnit const& u : { MaraUnit{ 11792, 740.936f, -204.986f, -47.6882f, "Stalker 54676 (16.7yd)" },
                               MaraUnit{ 11792, 740.682f, -234.436f, -47.7354f, "Stalker 54675 (16.9yd)" } })
        EXPECT_FALSE(MaraKept(*r, MA::VYLETONGUE_SPAWN, u)) << u.name;
    for (MaraUnit const& u : { MaraUnit{ 12221, 775.214f, -216.535f, -64.5187f, "Slime 54572 (below)" },
                               MaraUnit{ 11791, 710.02f, -201.638f, -47.166f, "Trickster 54627" } })
        EXPECT_FALSE(MaraKept(*r, MA::VYLETONGUE_SPAWN, u)) << u.name;
}

// Meshlok (D4), only while the rare is up: the Lurker 54641, the Shambler's whole
// patrol (15.6 to 38.2 yd), the Lurker 54645 and the patrolling Lurker 54652 at its
// first point (the only part of its loop inside 40 yd), and the Sprite, Corruptor
// and Trickster pack on his floor (R-1-BOT Minor 2); the units past 40 yd stay.
TEST(RoomAggroRegistryTest, MaraudonMeshlokClearsTheCavernLurkersAndTheShambler)
{
    RoomAggroBoss const* r = MaraRow(MA::NPC_MESHLOK, MA::MESHLOK_ROOM_RADIUS, MA::MESHLOK_ROOM_PULLOUT);
    ASSERT_NE(r, nullptr);
    EXPECT_EQ(r->memberEntries.size(), 5u);
    for (MaraUnit const& u : { MaraUnit{ 12223, 765.097f, -112.538f, -57.4167f, "Lurker 54641 (16.2yd)" },
                               MaraUnit{ 12224, 750.866f, -86.8807f, -57.4595f, "Shambler 160507 nearest (15.6yd)" },
                               MaraUnit{ 12224, 734.044f, -71.701f, -57.4977f, "Shambler 160507 farthest (38.2yd)" },
                               MaraUnit{ 12223, 740.259f, -82.077f, -57.4152f, "Lurker 54645" },
                               MaraUnit{ 12223, 731.105f, -76.9863f, -57.4987f, "Lurker 54652 (patrol point 1)" },
                               MaraUnit{ 12216, 747.838f, -121.34f, -56.4993f, "Poison Sprite 54643 (29.2yd)" },
                               MaraUnit{ 12216, 736.766f, -114.996f, -56.4388f, "Poison Sprite 54644 (32.2yd)" },
                               MaraUnit{ 11791, 739.91f, -122.194f, -56.5653f, "Trickster 54640 (34.6yd)" },
                               MaraUnit{ 12217, 750.224f, -129.533f, -56.3232f, "Corruptor 54642 (35.5yd)" },
                               MaraUnit{ 11791, 742.923f, -127.961f, -56.2506f, "Trickster 54636 (37.4yd)" } })
        EXPECT_TRUE(MaraKept(*r, MA::MESHLOK_SPOT, u)) << u.name;
    for (MaraUnit const& u : { MaraUnit{ 12224, 719.899f, -83.8715f, -57.2155f, "Shambler 160511 (45.0yd)" },
                               MaraUnit{ 12217, 755.625f, -53.8264f, -56.1086f, "Corruptor 54650 (43.3yd)" },
                               MaraUnit{ 12223, 648.496f, -87.5465f, -57.4999f, "Lurker 54652 point 3 (115yd)" } })
        EXPECT_FALSE(MaraKept(*r, MA::MESHLOK_SPOT, u)) << u.name;
}

// Landslide (D7, ORCH-NOTES): the Behemoths at the cave's south-west mouth,
// 54658 on the lane frame's south edge (the D7 note), 55098 at its patrol's head
// and 54664 beside them, and the Theradrim Guardian 55471 at its patrol 554710's
// point 5 (58.4 yd, RF-1 mi2), not at point 3 down the ramp.
TEST(RoomAggroRegistryTest, MaraudonLandslideClearsTheBehemothsAtTheMouth)
{
    RoomAggroBoss const* r = MaraRow(MA::NPC_LANDSLIDE, MA::LANDSLIDE_ROOM_RADIUS, MA::LANDSLIDE_ROOM_PULLOUT);
    ASSERT_NE(r, nullptr);
    ASSERT_EQ(r->memberEntries.size(), 2u);
    EXPECT_EQ(r->memberEntries[0], MA::NPC_PRIMORDIAL_BEHEMOTH);
    EXPECT_EQ(r->memberEntries[1], MA::NPC_THERADRIM_GUARDIAN);
    for (MaraUnit const& u : { MaraUnit{ 12206, 302.198f, -187.907f, -59.8158f, "Behemoth 54658 (frame edge)" },
                               MaraUnit{ 12206, 297.198f, -170.81f, -59.9956f, "Behemoth 55098 (patrol head)" },
                               MaraUnit{ 12206, 290.086f, -203.261f, -59.8158f, "Behemoth 54664 (68.9yd)" },
                               MaraUnit{ 11784, 298.76f, -178.312f, -59.8991f, "Guardian 55471 point 5 (58.4yd)" } })
        EXPECT_TRUE(MaraKept(*r, MA::LANDSLIDE_SPAWN, u)) << u.name;
    for (MaraUnit const& u : { MaraUnit{ 11784, 278.173f, -121.002f, -83.4807f, "Guardian 55471 point 3" },
                               MaraUnit{ 11784, 200.951f, -133.789f, -101.056f, "Guardian 55471 spawn" } })
        EXPECT_FALSE(MaraKept(*r, MA::LANDSLIDE_SPAWN, u)) << u.name;
}

// Gizlock (D8): the Guardian's patrol 565010 at its nearest pass (15.1 yd, the leg
// from point 2 to 3, kept with a margin under the 12 yd pull-out), its nearest vertex
// and farthest point, and the four Deep Borers on the approach; the hidden
// Diemetradons and the snake are not on the list.
TEST(RoomAggroRegistryTest, MaraudonGizlockClearsTheGuardianAndTheBorers)
{
    RoomAggroBoss const* r = MaraRow(MA::NPC_GIZLOCK, MA::GIZLOCK_ROOM_RADIUS, MA::GIZLOCK_ROOM_PULLOUT);
    ASSERT_NE(r, nullptr);
    EXPECT_EQ(r->memberEntries.size(), 2u);
    EXPECT_LE(r->pullOutRadius + 2.0f, 15.1f);
    for (MaraUnit const& u : { MaraUnit{ 11784, 152.269f, -364.361f, -174.919f, "Guardian nearest pass (15.1yd)" },
                               MaraUnit{ 11784, 153.733f, -376.576f, -175.003f, "Guardian nearest vertex (19.5yd)" },
                               MaraUnit{ 11784, 211.381f, -381.672f, -160.691f, "Guardian farthest (77.1yd)" },
                               MaraUnit{ 11789, 180.165f, -305.196f, -172.459f, "Borer 56495" },
                               MaraUnit{ 11789, 184.538f, -296.787f, -171.501f, "Borer 56500" },
                               MaraUnit{ 11789, 177.905f, -292.339f, -171.058f, "Borer 56494" },
                               MaraUnit{ 11789, 169.804f, -287.721f, -170.591f, "Borer 56496 (85.1yd)" } })
        EXPECT_TRUE(MaraKept(*r, MA::GIZLOCK_SPOT, u)) << u.name;
    for (MaraUnit const& u : { MaraUnit{ 13323, 138.62f, -370.588f, -175.406f, "Diemetradon 56542 (hidden)" },
                               MaraUnit{ 2914, 149.905f, -347.259f, -175.057f, "Snake 56537" } })
        EXPECT_FALSE(MaraKept(*r, MA::GIZLOCK_SPOT, u)) << u.name;
}

// Celebras (his treants come with him), Rotgrip (only frogs) and Theradras have no
// row; the map has the pre-clear gate.
TEST(RoomAggroRegistryTest, MaraudonHasSixRowsAndTheGate)
{
    EXPECT_EQ(RoomAggroRegistry::Find(MA::MAP_ID, MA::NPC_CELEBRAS), nullptr);
    EXPECT_EQ(RoomAggroRegistry::Find(MA::MAP_ID, MA::NPC_ROTGRIP), nullptr);
    EXPECT_EQ(RoomAggroRegistry::Find(MA::MAP_ID, MA::NPC_THERADRAS), nullptr);
    EXPECT_TRUE(DungeonEventRegistry::HasRoomAggroEvent(MA::MAP_ID));
    DungeonEvent const* gate = DungeonEventRegistry::Find(MA::MAP_ID, MA::EVENT_ROOM_AGGRO);
    ASSERT_NE(gate, nullptr);
    EXPECT_TRUE(DungeonEventRegistry::IsRoomAggroPreClear(*gate));
}

// ===== Sunken Temple (109), the rework =====
//
// Spawns from the live world (2026-12-19) with the build's revs applied (the ring's
// re-homes, the cut trash hidden). No boss calls or answers assistance, so each row
// lists the units its boss report names, by entry; each pull-out sits under the
// closest kept unit, so all are dragged out. The stock 90 yd any-hostile row on
// Jammal'an (the forcefield era) is retired.
namespace
{
    namespace SU = DcSunkenTemple;

    struct SunkUnit
    {
        uint32 entry;
        float x, y, z;
        char const* name;
    };

    bool SunkKept(RoomAggroBoss const& r, SU::Point const& boss, SunkUnit const& u)
    {
        float const toBoss = std::sqrt((boss.x - u.x) * (boss.x - u.x) + (boss.y - u.y) * (boss.y - u.y) +
                                       (boss.z - u.z) * (boss.z - u.z));
        float const toRoom = RoomAggroRegistry::RoomDistance(r, boss.x, boss.y, boss.z, u.x, u.y, u.z);
        return RoomAggroRegistry::InRoomBand(r, u.y) &&
               RoomAggroRegistry::IsRoomTrashAt(r, u.entry, toRoom, toBoss, r.pullOutRadius);
    }
}

// Jammal'an (D4): the lair's five packs (14 units, 23.2 to 73.9 yd), whitelisted by
// entry, all dragged out (the pull-out under the Priest's 23.2). Ogom, the second
// body, is not on the whitelist. Spawns 39745, 39828, 39833 and 39840 use the map-109
// copies 302225/302226 (core F-1a, R-1 ruling #3 C), so the row names both.
TEST(RoomAggroRegistryTest, SunkenTempleJammalanClearsTheLairPacks)
{
    RoomAggroBoss const* r = RoomAggroRegistry::Find(SU::MAP_ID, SU::NPC_JAMMALAN);
    ASSERT_NE(r, nullptr);
    EXPECT_FLOAT_EQ(r->radius, SU::JAMMALAN_ROOM_RADIUS);
    EXPECT_FLOAT_EQ(r->pullOutRadius, SU::JAMMALAN_ROOM_PULLOUT);
    EXPECT_FALSE(r->hasRoomCenter);
    EXPECT_FALSE(r->hasYBand);
    EXPECT_FALSE(r->hasCampBox);
    EXPECT_EQ(r->memberEntries,
              (std::vector<uint32>{ SU::NPC_MUMMIFIED_ATALAI, SU::NPC_ATALAI_PRIEST, SU::NPC_ATALAI_DEATHWALKER,
                                    SU::NPC_MUMMIFIED_ATALAI_SUNK, SU::NPC_ATALAI_PRIEST_SUNK }));
    for (SunkUnit const& u : { SunkUnit{ 302226, -448.423f, -91.5326f, -90.8275f, "Priest 39745 (23.2yd, P030)" },
                               SunkUnit{ 5271, -448.944f, -93.9112f, -90.8275f, "Deathwalker 39746 (24.3yd)" },
                               SunkUnit{ 302225, -447.073f, -52.2468f, -90.8275f, "Mummified 39840 (39.9yd, P038)" },
                               SunkUnit{ 5271, -487.119f, -54.2088f, -90.8281f, "Deathwalker 39829 (69.0yd)" },
                               SunkUnit{ 5271, -491.812f, -61.1224f, -90.8281f, "Deathwalker 39830 (70.5yd)" },
                               SunkUnit{ 302225, -492.77f, -54.5658f, -90.8275f, "Mummified 39828 (73.9yd, P037)" } })
        EXPECT_TRUE(SunkKept(*r, SU::JAMMALAN_SPAWN, u)) << u.name;
    EXPECT_FALSE(SunkKept(*r, SU::JAMMALAN_SPAWN, { 5711, -425.694f, -93.5241f, -88.224f, "Ogom 39827" }));
    EXPECT_LT(r->pullOutRadius, 23.2f);
    EXPECT_GT(r->radius, 74.0f);   // 39828 at 74.0 yd 3D
}

// Dreamscythe (D1): the R1 re-home pack on his runway (48.4 and 48.6 yd from him),
// measured from its own point; the Scalebanes and Wyrmkin on the main level 37 yd
// below (43.0 to 49.1 yd 3D from him) and R2's Wanderers behind him stay out.
TEST(RoomAggroRegistryTest, SunkenTempleDreamscytheClearsTheRunwayPackOnly)
{
    RoomAggroBoss const* r = RoomAggroRegistry::Find(SU::MAP_ID, SU::NPC_DREAMSCYTHE);
    ASSERT_NE(r, nullptr);
    EXPECT_FLOAT_EQ(r->radius, SU::DREAMSCYTHE_ROOM_RADIUS);
    EXPECT_FLOAT_EQ(r->pullOutRadius, SU::DREAMSCYTHE_ROOM_PULLOUT);
    EXPECT_TRUE(r->hasRoomCenter);
    EXPECT_NEAR(r->roomCenterX, SU::DREAMSCYTHE_ROOM_CENTER.x, 0.01f);
    EXPECT_NEAR(r->roomCenterY, SU::DREAMSCYTHE_ROOM_CENTER.y, 0.01f);
    EXPECT_NEAR(r->roomCenterZ, SU::DREAMSCYTHE_ROOM_CENTER.z, 0.01f);
    EXPECT_EQ(r->memberEntries, (std::vector<uint32>{ SU::NPC_NIGHTMARE_SCALEBANE, SU::NPC_NIGHTMARE_WYRMKIN }));
    for (SunkUnit const& u : { SunkUnit{ 5277, -457.1f, 6.3f, -53.73f, "Scalebane 33653 (R1)" },
                               SunkUnit{ 5280, -457.1f, 1.3f, -53.3f, "Wyrmkin 33654 (R1)" } })
        EXPECT_TRUE(SunkKept(*r, SU::DREAMSCYTHE_SPOT, u)) << u.name;
    for (SunkUnit const& u : { SunkUnit{ 5277, -529.762f, 10.1713f, -90.8782f, "Scalebane 33712 (below)" },
                               SunkUnit{ 5280, -524.726f, 16.4706f, -90.8805f, "Wyrmkin 33713 (below)" },
                               SunkUnit{ 5277, -498.945f, 37.5312f, -90.9851f, "Scalebane 39802 (below)" },
                               SunkUnit{ 5283, -547.6f, 55.9f, -53.4f, "Wanderer 33655 (R2)" } })
        EXPECT_FALSE(SunkKept(*r, SU::DREAMSCYTHE_SPOT, u)) << u.name;
    // The pull-out sits under R1's distance from him, so the pack is kept and dragged.
    EXPECT_LT(r->pullOutRadius, 48.4f);
}

// The pair, Weaver, the Avatar (summoned: his event clears his room), the Shade and
// Atal'alarion have no row; the map has the pre-clear gate.
TEST(RoomAggroRegistryTest, SunkenTempleHasTwoRowsAndTheGate)
{
    for (uint32 entry : { SU::NPC_HAZZAS, SU::NPC_MORPHAZ, SU::NPC_WEAVER, SU::NPC_AVATAR_OF_HAKKAR,
                          SU::NPC_SHADE_OF_ERANIKUS, SU::NPC_ATALALARION })
        EXPECT_EQ(RoomAggroRegistry::Find(SU::MAP_ID, entry), nullptr) << entry;
    EXPECT_TRUE(DungeonEventRegistry::HasRoomAggroEvent(SU::MAP_ID));
    DungeonEvent const* gate = DungeonEventRegistry::Find(SU::MAP_ID, SU::EVENT_ROOM_AGGRO);
    ASSERT_NE(gate, nullptr);
    EXPECT_TRUE(DungeonEventRegistry::IsRoomAggroPreClear(*gate));
}
