/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "gtest/gtest.h"

#include "Ai/Dungeon/DungeonClear/Data/DcNeverTargetRegistry.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DireMaulData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/SunkenTempleData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/WailingCavernsData.h"

// The Nexus's Crystalline Frayer is the row this registry exists for. It cannot
// be killed while Ormorok lives (npc_crystalline_frayer::DamageTaken discards the
// lethal hit and parks the mob in a 90s seed pod, from which it returns at full
// health), and instance_nexus::KillAllFrayers kills every one of them the moment
// Ormorok dies — so no live frayer is ever worth the clear's attention, and one
// that IS killable is already a corpse.
TEST(DcNeverTargetRegistryTest, NexusCrystallineFrayerIsNeverAClearTarget)
{
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(576, 26793));
}

TEST(DcNeverTargetRegistryTest, TheRowIsScopedToItsOwnMapAndEntry)
{
    // Same entry on another map, and another entry on the same map, must both
    // pass — this table is a scalpel, not a species ban.
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(575, 26793));
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(576, 26794));  // Ormorok himself
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(576, 26723));  // Keristrasza
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(0, 0));
}

// The heroic twin (30528) must NOT be listed: Creature::InitEntry resolves
// difficulty_entry_1 into m_creatureInfo but calls SetEntry with the NORMAL
// entry, so a heroic frayer still answers to 26793. A row for 30528 would be
// dead data that reads as coverage.
TEST(DcNeverTargetRegistryTest, HeroicTwinIsNotListedBecauseGetEntryStaysNormal)
{
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(576, 30528));
}

// --- Ahn'kahet (619) — Jedoga Shadowseeker's ritual staging ----------------
//
// At 55% HP she goes REACT_PASSIVE + NOT_SELECTABLE | NON_ATTACKABLE with
// `damage = 0` and takes off to sacrifice a volunteer. With no boss to hit the
// clear's non-combat ladder takes over, and the corridor scan finds the ring of
// staging mobs the encounter has just placed around the arena. Live
// (tr-20260825-224456-8, tank Wieron): "pull target vetoed — Jedoga
// Shadowseeker" followed by 25 consecutive
// "blocking-trash: 3 candidate(s) in band -> Entry: 30111 at 52.6yd".
//
// Jedoga has combat movement off and is passive, so her threat list empties
// behind the departing party and she EnterEvadeMode(NO_HOSTILES)s —
// DespawnAll + Reset, which re-summons the fifteen Twilight Initiates. The
// clear cannot recover: map-619 event 3 latched Done and is not Repeatable, so
// nothing clears them again and the boss never comes down.
TEST(DcNeverTargetRegistryTest, AhnkahetRitualStagingIsNeverAClearTarget)
{
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(619, 30111))
        << "Twilight Worshipper — the kneeling congregation summoned around the "
           "arena on engage, up to 65yd out";
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(619, 30385))
        << "Twilight Volunteer — 24 of 25 are permanently NOT_SELECTABLE and "
           "immune; the 25th walks INTO the party on its own";
}

// The rows must not blunt the encounter the party actually has to fight, and
// must not leak onto the neighbouring map.
TEST(DcNeverTargetRegistryTest, AhnkahetRowsAreScopedToTheStagingMobs)
{
    // The FIFTEEN Twilight Initiates are the gate on Jedoga descending — map-619
    // event 3 sweeps them by entry. Listing 30114 here would make that sweep
    // permanently blind and wedge the run at an immune boss, which is the exact
    // failure the 30111/30385 rows exist to prevent.
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(619, 30114))
        << "the initiates ARE the objective — they must stay targetable";

    // The bosses themselves, and the approach trash that shares the chamber.
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(619, 29310));  // Jedoga
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(619, 30179));  // Twilight Apostle
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(619, 30319));  // Twilight Darkcaster

    // Azjol-Nerub is the other half of this instance pair and shares nothing.
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(601, 30111));
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(601, 30385));
}

// --- Drak'Tharon Keep (600) — the Novos gate's softlock -------------------
//
// Novos Summon Target (27583) is a "trigger" by convention only: unit_flags 0,
// flags_extra 128, faction 14, rank 1 elite, level 74 — fully selectable and
// fully attackable, and nothing in mod-playerbots or mod-dungeon-clear tests
// IsTrigger(). Two are summoned into the chamber's opposite corners at the pull.
//
// The four Crystal Handlers are spawned by `target->CastSpell(target,
// SPELL_SUMMON_CRYSTAL_HANDLER, ...)` on these two, alternating, at 16s / 32s /
// 48s / 64s. A dead unit cannot cast, and a Crystal Handler's death is the ONLY
// thing that removes a Beam Channel (52106) from Novos — whose 70s gate task
// tests `me->HasAura(SPELL_BEAM_CHANNEL)` and repeats every 2s FOREVER while it
// holds. So killing one of these permanently prevents Novos ever becoming
// attackable: the encounter is unwinnable until the instance resets.
TEST(DcNeverTargetRegistryTest, DrakTharonNovosSummonTargetIsNeverAClearTarget)
{
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(600, 27583))
        << "killing a Novos Summon Target stops a Crystal Handler spawning, which "
           "leaves a Beam Channel that is never silenced, which softlocks the gate";
}

TEST(DcNeverTargetRegistryTest, DrakTharonRowDoesNotBanTheRestOfTheMap)
{
    // The things the clear MUST still fight on map 600.
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(600, 26627))
        << "Crystal Handler — killing all four IS the gate";
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(600, 27598))
        << "Fetid Troll Corpse — the phase-1 add stream that walks into the camp";
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(600, 26631))  // Novos
        << "the boss";
    // Deliberately unlisted: Darkweb Victim (27909). Killing one hands the party a
    // free level-76 elite (49960 rolls 49958/49959 at the corpse), but five of the
    // six are 20yd+ off the Trollgore -> Novos route. Add the row only if run data
    // shows the clear detouring to them; see the note in the registry.
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(600, 27909));
    // Scoping, same as the Nexus row above.
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(601, 27583));
}

// --- Blackwing Lair (469) — the Suppression Rooms' Corrupted Whelps -------
//
// The registry's third admissible class, and the only content so far that meets
// it: the pack is INFINITE BY CONSTRUCTION. 160 whelps across the two rooms on a
// 30s respawn is a spawn rate of 5.3/s (~3.3/s within 20yd of the route line the
// clear has to walk), so "clear the corridor" is unreachable at any DPS — the
// clear's pickers select the nearest one, kill it, and select its replacement,
// walking the tank BACK into the room it just crossed every time.
//
// The four entries are one mob wearing four colours; a row for three of them
// would leave the pickers a fourth of the room to chase.
TEST(DcNeverTargetRegistryTest, BlackwingLairWhelpsAreNeverAClearTarget)
{
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(469, 14022)) << "Corrupted Red Whelp";
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(469, 14023)) << "Corrupted Green Whelp";
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(469, 14024)) << "Corrupted Blue Whelp";
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(469, 14025)) << "Corrupted Bronze Whelp";
}

TEST(DcNeverTargetRegistryTest, BlackwingLairRowsDoNotBanTheRestOfTheRaid)
{
    // THE ELITES ARE STILL TARGETS, and that is the whole distinction class 3
    // draws. Both respawn on a TEN-MINUTE timer, thirteen of the twenty are
    // within 25yd of the route, and six Taskmasters hold the only ramp between
    // the two rooms — killing them is progress that stays bought, and the transit
    // driver holds the raid to fight them on purpose.
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(469, 12458))
        << "Blackwing Taskmaster — the six-strong ramp stack the transit must kill";
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(469, 12468))
        << "Death Talon Hatcher — 600s respawn, killing it is progress";

    // The bosses on either side of the gauntlet.
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(469, 13020));  // Vaelastrasz
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(469, 12017));  // Broodlord Lashlayer
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(469, 12435));  // Razorgore

    // Scoping: whelp entries are Blackwing Lair's alone.
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(509, 14022));
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(469, 14021));
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(469, 14026));
}

// --- Blackrock Depths (230) — the Grim Guzzler's patrons -------------------
//
// Plugger Spazzring's ON_DEATH SmartAI turns all 68 patrons hostile, and he is
// deliberately the bar's last kill: the clear must walk out of the bar, not table
// to table through it.
TEST(DcNeverTargetRegistryTest, BlackrockDepthsPatronsAreNeverAClearTarget)
{
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(230, 9545)) << "Grim Patron";
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(230, 9547)) << "Guzzling Patron";
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(230, 9554)) << "Hammered Patron";

    // Every boss in the bar is still a target, Plugger included.
    for (uint32 boss : { 9537u, 9543u, 9502u, 9499u })
        EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(230, boss)) << "entry " << boss;
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(229, 9545)) << "map-230 rows only";
}

// --- Blackrock Depths (230) — the Lyceum's Anvilrage Reservists -------------
//
// 232 Reservists on a ~60s respawn: a room that refills faster than any party
// can empty it. The row is BOXED to the Lyceum, so the same entry elsewhere on
// the map (the four by the Shadowforge Lock, Angerforge's summons) stays trash.
TEST(DcNeverTargetRegistryTest, BlackrockDepthsReservistsAreNeverATargetInTheLyceumOnly)
{
    // Inside the room, at both of its extremes.
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(230, 8901, 1380.0f, -440.0f));
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(230, 8901, 1280.16f, -436.09f));   // westmost spawn
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(230, 8901, 1477.09f, -433.06f));   // eastmost spawn
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(230, 8901, 1372.49f, -314.39f));   // northmost spawn
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(230, 8901, 1394.0f, -543.97f));    // southmost spawn

    // The East Garrison's four, by the Shadowforge Lock.
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(230, 8901, 654.28f, 17.60f));
    // The Summoner's Tomb, just north of the box, and the Iron Hall south of it.
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(230, 8901, 1268.0f, -272.0f));
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(230, 8901, 1380.0f, -600.0f));

    // The whole-map overload never matches a region row.
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(230, 8901));
    // The torch carriers and the brazier guards are the room's real targets.
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(230, 9956, 1382.6f, -397.7f));  // Flame Keeper
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(230, 8911, 1330.3f, -499.3f));  // Fireguard Destroyer
    // A whole-map row still matches through the positional overload.
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(230, 9545, 0.0f, 0.0f));
}

// --- Scarlet Monastery (189) — the Last Stand's Mograine and the stock Fairbanks --
//
// Mograine waits passive on the altar steps while the Last Stand's companies march
// in and clamps at 1% until he falls (STAGE-D13): never a clear target, map-wide.
// The stock Fairbanks waits in his room behind the Secret Door for Whitemane's
// hard mode (D14H): never a target in that room.
TEST(DcNeverTargetRegistryTest, ScarletMonasteryNeverGoesLookingForMograineOrFairbanks)
{
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(189, 3976));
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(189, 3976, 1153.87f, 1398.39f));   // the altar steps
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(189, 4542, 1158.86f, 1354.27f));   // his spawn
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(189, 4542));
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(189, 4542, 1140.0f, 1398.0f));    // the crossing

    // Whitemane, Herod and the vigil Fairbanks of the hard mode stay targets.
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(189, 3977));
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(189, 3975));
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(189, 300956));
}

// --- Dire Maul (429), the rework ---------------------------------------------------
//
// Pimgib (Lethtendris's half) and Cho'Rush (the King's judge, never killed) are
// never clear targets, map-wide. Kromcrush's squad is boxed to its waiting ranks
// (30 to 60yd behind him on +x): once a rank marches in, it is fought wherever the
// fight is. Kromcrush, the King, Lethtendris and the stock Gordok trash stay targets.
TEST(DcNeverTargetRegistryTest, DireMaulNeverGoesLookingForTheHalvesOrTheWaitingSquad)
{
    namespace D = DcDireMaul;
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(D::MAP_ID, D::NPC_PIMGIB));
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(D::MAP_ID, D::NPC_PIMGIB, D::PIMGIB_WEB.x, D::PIMGIB_WEB.y));
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(D::MAP_ID, D::NPC_CHORUSH));
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(D::MAP_ID, D::NPC_CHORUSH, D::CHORUSH_SPAWN.x,
                                                     D::CHORUSH_SPAWN.y));

    // Every rank's every member: x = home + 30/40/50/60, y = home -7.5 to +7.5.
    for (uint32 entry = D::NPC_SQUAD_FIRST; entry <= D::NPC_SQUAD_LAST; ++entry)
    {
        for (float behind : { 30.0f, 40.0f, 50.0f, 60.0f })
            for (float dy : { -7.5f, 0.0f, 7.5f })
                EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(D::MAP_ID, entry, D::SQUAD_HOME_X + behind,
                                                                 D::SQUAD_HOME_Y + dy))
                    << entry << " at +" << behind;
        // Marched in to Kromcrush, or anywhere on the King's walk: a target.
        EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(D::MAP_ID, entry, D::KROMCRUSH_SPAWN.x,
                                                          D::KROMCRUSH_SPAWN.y)) << entry;
        EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(D::MAP_ID, entry, D::GORDOK_SPAWN.x,
                                                          D::GORDOK_SPAWN.y)) << entry;
        EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(D::MAP_ID, entry)) << entry;
        // Scoped to its own map.
        EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(34, entry, 670.0f, 480.0f)) << entry;
    }
    EXPECT_GT(D::SQUAD_MIN_X, D::KROMCRUSH_SPAWN.x + 15.0f) << "Kromcrush himself stays outside the box";
    EXPECT_LT(D::SQUAD_MIN_X, D::SQUAD_HOME_X + D::SQUAD_RANK_NEAR_YD);
    EXPECT_GT(D::SQUAD_MAX_X, D::SQUAD_HOME_X + D::SQUAD_RANK_FAR_YD);

    for (uint32 target : { D::NPC_KROMCRUSH, D::NPC_GORDOK, D::NPC_LETHTENDRIS, D::NPC_ILLYANNA, D::NPC_FERRA,
                           13036u /*Gordok Mastiff*/, 11441u /*Gordok Brute*/ })
        EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(D::MAP_ID, target)) << target;
}

// Wailing Caverns: the Fragment of Nightmare is the hard mode's, a human's choice
// (s7 #12 A); bots never touch one. The bosses, the rare and the awakening's NPCs
// are not never-targets (the friendly ones are dropped by the hostility gate).
TEST(DcNeverTargetRegistryTest, WailingCavernsNeverTouchesAFragment)
{
    namespace W = DcWailingCaverns;
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(W::MAP_ID, W::NPC_FRAGMENT));
    EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(W::MAP_ID, W::NPC_FRAGMENT, W::ANACONDRA_SPAWN.x,
                                                     W::ANACONDRA_SPAWN.y));
    for (uint32 target : { W::NPC_ANACONDRA, W::NPC_KRESH, W::NPC_COBRAHN, W::NPC_PYTHAS, W::NPC_SKUM,
                           W::NPC_SERPENTIS, W::NPC_VERDAN, W::NPC_MUTANUS, W::NPC_FAERIE_DRAGON })
        EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(W::MAP_ID, target)) << target;
    EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(0, W::NPC_FRAGMENT));
}

// Sunken Temple: the six statue Defenders guard Atal'alarion's hard mode, a human's
// choice (rule 160); bots never pick one. The bosses, the Shade and the Spawn of
// Hakkar are ordinary targets; the rows are scoped to map 109.
TEST(DcNeverTargetRegistryTest, SunkenTempleNeverTouchesADefender)
{
    namespace S = DcSunkenTemple;
    for (uint32 defender : S::NPC_DEFENDERS)
    {
        EXPECT_TRUE(DcNeverTargetRegistry::IsNeverTarget(S::MAP_ID, defender)) << defender;
        EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(0, defender)) << defender;
    }
    for (uint32 target : { S::NPC_ATALALARION, S::NPC_DREAMSCYTHE, S::NPC_WEAVER, S::NPC_JAMMALAN, S::NPC_OGOM,
                           S::NPC_HAZZAS, S::NPC_MORPHAZ, S::NPC_AVATAR_OF_HAKKAR, S::NPC_SHADE_OF_ERANIKUS,
                           S::NPC_SPAWN_OF_HAKKAR, S::NPC_HAKKARI_FROSTWING })
        EXPECT_FALSE(DcNeverTargetRegistry::IsNeverTarget(S::MAP_ID, target)) << target;
}
