/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "RoomAggroRegistry.h"

#include <algorithm>
#include <cmath>

#include "Ai/Dungeon/DungeonClear/Data/Events/DireMaulData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonEventTables.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/MaraudonData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/MoltenCoreData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/RazorfenDownsData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/RazorfenKraulData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/StockadeData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/SunkenTempleData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/WailingCavernsData.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/ZulGurubData.h"

namespace
{
    // Molten Core's rooms clear trash entries only (MoltenCoreData.h).
    std::vector<uint32> const kMoltenCoreTrash(DcMoltenCore::TRASH.begin(), DcMoltenCore::TRASH.end());

    // Tier-1 MVP scope (deployment-files/docs/mod-dungeon-clear_room-aggro-bosses
    // _plan.md). Radii are read straight from the script that force-pulls the
    // room, verified against the live source: Pandemonius ROOM_PULL_RANGE 70,
    // Blackheart/Grand-Champions
    // CallForHelp(100), Dagran CallForHelp(VISIBLE_RANGE==166), and the SmartAI
    // CALL_FOR_HELP radii for Jammal'an (90), Pusillin (50), Krik'thir (40).
    //
    // memberEntries is left EMPTY (any hostile in radius) on purpose: the plan
    // endorses this over-approximation as the safe side (CallForHelp only wakes
    // assist-capable, non-evading friendlies, so clearing every hostile in the
    // radius is a strict superset), and it avoids hard-coding member entry IDs
    // we cannot verify per realm. The boss itself and any other encounter boss
    // are excluded at the use site (DcTargeting::IsDungeonBossEntry), and the
    // boss-aggro-sphere exclusion (IsRoomTrash) keeps the gate from livelocking
    // on a mob glued to the boss. A precise whitelist can be added later as a
    // pure optimisation without changing behaviour.
    RoomAggroBoss const kRoomAggroBosses[] =
    {
        // SM (189), the rework. The stock Cathedral rows (Mograine 3976 and
        // Whitemane 3977, CATHEDRAL_PULL_RANGE 80) are gone: the rework deletes
        // the nave's spawns and Mograine never pulls the room (the Last Stand,
        // ScarletMonasteryEvents). NOT script radii: none of these bosses pulls
        // a room; the rows clear what the fight would run into. The numbers and
        // the reasoning per room are DcScarletMonastery::*_ROOM_*
        // (DungeonEventTables.h, pinned in t/TestRoomAggro with the live-DB
        // distances). Every row but Loksey's has a
        // pull-out radius: the computed exclusion (~28yd, the boss's aggro + both
        // reaches + margin + padding) would leave most of each room up as "comes
        // with the boss", so the pull-out ring keeps only the units glued to him
        // and forces the advanced pull-to-camp for the rest (Moroes / Sepethrea).
        //   Ironspine (6489): his parts land 15-20yd out and the group chases
        //     them: the 30yd round his lawn home (STAGE-D2); the Haunting
        //     Phantasm 2.5yd off him comes with him.
        //   The council (the Fallen Champion 6488; Azshir 3yd behind him is a
        //     roster boss, never room trash): the 30yd round the lawn spot; the
        //     Anguished Dead 14.6yd out (wander 5) comes with them.
        // SM Library (the Graveyard's two rows are above):
        //   Loksey (3974): the kennel hall round the mouth of his alcove (R-1-LIB
        //     m3: the pups' NE / SE entries and the 22yd Scent walk run through
        //     it). The room radius is centered on the live boss in the alcove, so it
        //     takes 92yd to reach the hall's far packs (the Beastmaster pack 40068
        //     at 86yd, the Gallants 40076 at 90.5yd); the nearest hostile else
        //     outside the hall is a Gallant at 98.5yd. No pull-out: the hall starts
        //     35yd from him.
        //   Kell (300910): the long hall's case-spot trash (a Monk 1.4yd from the
        //     north skull case, Diviners and Chaplains 4-7yd from others; R-1-LIB
        //     m3), 37yd and the Y band of the long hall (y -298 to -350) so the
        //     reading hall south of it stays Hollis Grey's. His three Diviners
        //     7.9-11.6yd out come with him.
        //   Lector Hollis Grey (300913): the reading hall's twelve spawns
        //     8.7-31.7yd round his pocket (STAGE-D7; a Chaplain patrols the
        //     aisle); the Diviner 8.7yd and the Monk 11.5yd come with him.
        // SM Armory and Cathedral:
        //   Crell (300940): the storeroom's fourteen Protectors, Guardsmen and
        //     Soldiers 10.4-36.5yd round the anvil, the patrol across it
        //     included (STAGE-D9: clear before the pull); none comes with him.
        //     His detection range is 9 (R-2-FW MN-1): the 9yd pull-out keeps
        //     the 10.4 / 11yd pair as trash and forces the advanced pull, so
        //     they are dragged to a camp outside his aggro sphere.
        //   Halden (300942): the five chamber soldiers 11.3-17.9yd and six more
        //     19.6-27.7yd (STAGE-D10: clear first, pull him alone; detection 10).
        //   Thorne (300946): the lower garden's Centurion and Defender 20.7 /
        //     22.7yd (they would drag him in, STAGE-D12), the west entry's
        //     Myrmidons and Sorcerers and the moved Centurion at its west edge,
        //     out to 40yd.
        // Herod and Whitemane have no row: nothing stands within 37yd of the pit,
        // and the rework empties the nave and crossing.
        { 189, 6489, 32.0f, {}, false, 0.0f, 0.0f, /*pullOutRadius*/ 14.0f },     // Ironspine
        { 189, 6488, 30.0f, {}, false, 0.0f, 0.0f, /*pullOutRadius*/ 16.0f },     // the Fallen Champion
        { 189, 3974, 92.0f, {} },                                                 // Houndmaster Loksey
        { 189, 300910, 37.0f, {}, /*hasYBand*/ true, /*minY*/ -350.0f, /*maxY*/ -298.0f,
          /*pullOutRadius*/ 14.0f },                                              // Ambrose Kell
        { 189, 300913, 33.0f, {}, false, 0.0f, 0.0f, /*pullOutRadius*/ 14.0f },   // Lector Hollis Grey
        { 189, 300940, 37.0f, {}, false, 0.0f, 0.0f, /*pullOutRadius*/ 9.0f },    // Forgemaster Crell
        { 189, 300942, 28.0f, {}, false, 0.0f, 0.0f, /*pullOutRadius*/ 9.0f },    // Drillmaster Halden
        { 189, 300946, 40.0f, {}, false, 0.0f, 0.0f, /*pullOutRadius*/ 12.0f },   // Brother Aldous Thorne

        // Ragefire Chasm (389), the rework. Not script radii either: the bosses call
        // and answer no assistance, and these rows keep the fight off the rooms'
        // trash (Oggleflint's den, Jergosh's hall with the neck and the offering
        // spot, Bazzalan's ridge, and before Taragaman the Enforcer patrol that
        // crosses his hub). The numbers are DcRagefireChasm::*_ROOM_*. Each
        // pull-out is under the closest its room's units ever come to the boss, so
        // none "comes with him" and all are dragged out (the advanced pull it forces).
        { DcRagefireChasm::MAP_ID, DcRagefireChasm::NPC_OGGLEFLINT, DcRagefireChasm::DEN_ROOM_RADIUS, {}, false, 0.0f,
          0.0f, DcRagefireChasm::DEN_ROOM_PULLOUT },
        { DcRagefireChasm::MAP_ID, DcRagefireChasm::NPC_JERGOSH, DcRagefireChasm::HALL_ROOM_RADIUS, {},
          /*hasYBand*/ true, DcRagefireChasm::HALL_ROOM_MIN_Y, DcRagefireChasm::HALL_ROOM_MAX_Y,
          DcRagefireChasm::HALL_ROOM_PULLOUT },
        { DcRagefireChasm::MAP_ID, DcRagefireChasm::NPC_BAZZALAN, DcRagefireChasm::RIDGE_ROOM_RADIUS, {}, false, 0.0f,
          0.0f, DcRagefireChasm::RIDGE_ROOM_PULLOUT },
        { DcRagefireChasm::MAP_ID, DcRagefireChasm::NPC_TARAGAMAN, DcRagefireChasm::PLATEAU_ROOM_RADIUS, {},
          /*hasYBand*/ true, DcRagefireChasm::PLATEAU_ROOM_MIN_Y, DcRagefireChasm::PLATEAU_ROOM_MAX_Y,
          DcRagefireChasm::PLATEAU_ROOM_PULLOUT },

        // The Stockade (34), the rework. Not script radii: no boss calls or answers
        // assistance (12yd detection); the rows clear each room before its pull
        // (Targorr's pair and door, Bruegal's cell, Dextren's chamber and the west
        // hall, Kam's room, then Hamhock's hall with its doors and arms, and before
        // Bazil his two companions). The numbers and the units are
        // DcStockade::*_ROOM_* (StockadeData.h). Each pull-out sits under the closest
        // its room's units ever come to the boss, so all are dragged out. Hamhock's
        // and Bazil's rows measure the room from the hall's center (both fight there).
        { DcStockade::MAP_ID, DcStockade::NPC_TARGORR, DcStockade::TARGORR_ROOM_RADIUS, {}, false, 0.0f, 0.0f,
          DcStockade::TARGORR_ROOM_PULLOUT },
        { DcStockade::MAP_ID, DcStockade::NPC_BRUEGAL, DcStockade::BRUEGAL_ROOM_RADIUS, {}, /*hasYBand*/ true,
          DcStockade::BRUEGAL_ROOM_MIN_Y, DcStockade::BRUEGAL_ROOM_MAX_Y, DcStockade::BRUEGAL_ROOM_PULLOUT },
        { DcStockade::MAP_ID, DcStockade::NPC_DEXTREN, DcStockade::DEXTREN_ROOM_RADIUS, {}, false, 0.0f, 0.0f,
          DcStockade::DEXTREN_ROOM_PULLOUT, /*skirtRadius*/ 0.0f,
          /*hasCampBox*/ false, 0.0f, 0.0f, 0.0f, 0.0f,
          /*detourReachable*/ false, /*bossSideLastRadius*/ 0.0f,
          /*hasRoomCenter*/ true, DcStockade::DEXTREN_ROOM_CENTER.x, DcStockade::DEXTREN_ROOM_CENTER.y,
          DcStockade::DEXTREN_ROOM_CENTER.z },
        { DcStockade::MAP_ID, DcStockade::NPC_KAM, DcStockade::KAM_ROOM_RADIUS, {}, /*hasYBand*/ true,
          DcStockade::KAM_ROOM_MIN_Y, DcStockade::KAM_ROOM_MAX_Y, DcStockade::KAM_ROOM_PULLOUT },
        { DcStockade::MAP_ID, DcStockade::NPC_HAMHOCK, DcStockade::HALL_ROOM_RADIUS, {}, false, 0.0f, 0.0f,
          DcStockade::HAMHOCK_ROOM_PULLOUT, /*skirtRadius*/ 0.0f,
          /*hasCampBox*/ false, 0.0f, 0.0f, 0.0f, 0.0f,
          /*detourReachable*/ false, /*bossSideLastRadius*/ 0.0f,
          /*hasRoomCenter*/ true, DcStockade::HALL_CENTER.x, DcStockade::HALL_CENTER.y, DcStockade::HALL_CENTER.z },
        { DcStockade::MAP_ID, DcStockade::NPC_BAZIL, DcStockade::HALL_ROOM_RADIUS, {}, false, 0.0f, 0.0f,
          DcStockade::BAZIL_ROOM_PULLOUT, /*skirtRadius*/ 0.0f,
          /*hasCampBox*/ false, 0.0f, 0.0f, 0.0f, 0.0f,
          /*detourReachable*/ false, /*bossSideLastRadius*/ 0.0f,
          /*hasRoomCenter*/ true, DcStockade::HALL_CENTER.x, DcStockade::HALL_CENTER.y, DcStockade::HALL_CENTER.z },

        // Wailing Caverns (43), the rework. Not script radii: no boss calls or
        // answers assistance (12yd detection); the rows clear the units each boss
        // report names before its pull (Anacondra's Guardians, Cobrahn's Pythons and
        // Druid, Pythas's room, Skum's two Druids, the rare's Druids and Shambler,
        // Serpentis's Venomwing and Druid). Kresh (neutral, patrolling), Verdan and
        // Mutanus have none. The numbers and the units are DcWailingCaverns::*_ROOM_*
        // (WailingCavernsData.h); each pull-out sits under the closest its room's
        // units ever come to the boss, so all are dragged out.
        { DcWailingCaverns::MAP_ID, DcWailingCaverns::NPC_ANACONDRA, DcWailingCaverns::ANACONDRA_ROOM_RADIUS, {},
          false, 0.0f, 0.0f, DcWailingCaverns::ANACONDRA_ROOM_PULLOUT },
        { DcWailingCaverns::MAP_ID, DcWailingCaverns::NPC_COBRAHN, DcWailingCaverns::COBRAHN_ROOM_RADIUS, {},
          false, 0.0f, 0.0f, DcWailingCaverns::COBRAHN_ROOM_PULLOUT },
        { DcWailingCaverns::MAP_ID, DcWailingCaverns::NPC_FAERIE_DRAGON, DcWailingCaverns::FAERIE_DRAGON_ROOM_RADIUS,
          {}, false, 0.0f, 0.0f, DcWailingCaverns::FAERIE_DRAGON_ROOM_PULLOUT },
        { DcWailingCaverns::MAP_ID, DcWailingCaverns::NPC_PYTHAS, DcWailingCaverns::PYTHAS_ROOM_RADIUS, {},
          false, 0.0f, 0.0f, DcWailingCaverns::PYTHAS_ROOM_PULLOUT },
        { DcWailingCaverns::MAP_ID, DcWailingCaverns::NPC_SKUM, DcWailingCaverns::SKUM_ROOM_RADIUS, {},
          false, 0.0f, 0.0f, DcWailingCaverns::SKUM_ROOM_PULLOUT },
        { DcWailingCaverns::MAP_ID, DcWailingCaverns::NPC_SERPENTIS, DcWailingCaverns::SERPENTIS_ROOM_RADIUS, {},
          false, 0.0f, 0.0f, DcWailingCaverns::SERPENTIS_ROOM_PULLOUT },

        // Razorfen Kraul (47), the rework. Not script radii: no boss calls or answers
        // assistance (NoAssist every tick; 20yd detection at level 27); the rows clear
        // the units each boss report names before its pull (Roogug's trunk pack,
        // Jargba's room, the pack before Aggem, the room below Ramtusk's dais,
        // Halmgar's arena, the Blind Hunter's bat, Charlga's approach measured from
        // her ramp foot, the Tainted Blood's approach). Agathelos has none: the ward
        // door event clears his hall before his walk. The numbers and the units are
        // DcRazorfenKraul::*_ROOM_* (RazorfenKraulData.h); each pull-out sits under
        // the closest its room's units come to the boss, so all are dragged out.
        { DcRazorfenKraul::MAP_ID, DcRazorfenKraul::NPC_ROOGUG, DcRazorfenKraul::ROOGUG_ROOM_RADIUS, {}, false, 0.0f,
          0.0f, DcRazorfenKraul::ROOGUG_ROOM_PULLOUT },
        { DcRazorfenKraul::MAP_ID, DcRazorfenKraul::NPC_JARGBA, DcRazorfenKraul::JARGBA_ROOM_RADIUS, {}, false, 0.0f,
          0.0f, DcRazorfenKraul::JARGBA_ROOM_PULLOUT },
        { DcRazorfenKraul::MAP_ID, DcRazorfenKraul::NPC_AGGEM, DcRazorfenKraul::AGGEM_ROOM_RADIUS, {}, false, 0.0f,
          0.0f, DcRazorfenKraul::AGGEM_ROOM_PULLOUT },
        { DcRazorfenKraul::MAP_ID, DcRazorfenKraul::NPC_RAMTUSK, DcRazorfenKraul::RAMTUSK_ROOM_RADIUS, {}, false,
          0.0f, 0.0f, DcRazorfenKraul::RAMTUSK_ROOM_PULLOUT },
        { DcRazorfenKraul::MAP_ID, DcRazorfenKraul::NPC_HALMGAR, DcRazorfenKraul::HALMGAR_ROOM_RADIUS, {}, false,
          0.0f, 0.0f, DcRazorfenKraul::HALMGAR_ROOM_PULLOUT },
        { DcRazorfenKraul::MAP_ID, DcRazorfenKraul::NPC_BLIND_HUNTER, DcRazorfenKraul::BLIND_HUNTER_ROOM_RADIUS, {},
          false, 0.0f, 0.0f, DcRazorfenKraul::BLIND_HUNTER_ROOM_PULLOUT },
        { DcRazorfenKraul::MAP_ID, DcRazorfenKraul::NPC_CHARLGA, DcRazorfenKraul::CHARLGA_ROOM_RADIUS, {},
          /*hasYBand*/ true, DcRazorfenKraul::CHARLGA_ROOM_MIN_Y, DcRazorfenKraul::CHARLGA_ROOM_MAX_Y,
          /*pullOutRadius*/ 0.0f, /*skirtRadius*/ 0.0f,
          /*hasCampBox*/ false, 0.0f, 0.0f, 0.0f, 0.0f,
          /*detourReachable*/ false, /*bossSideLastRadius*/ 0.0f,
          /*hasRoomCenter*/ true, DcRazorfenKraul::CHARLGA_RAMP_FOOT.x, DcRazorfenKraul::CHARLGA_RAMP_FOOT.y,
          DcRazorfenKraul::CHARLGA_RAMP_FOOT.z },
        { DcRazorfenKraul::MAP_ID, DcRazorfenKraul::NPC_TAINTED_BLOOD, DcRazorfenKraul::TAINTED_BLOOD_ROOM_RADIUS, {},
          false, 0.0f, 0.0f, DcRazorfenKraul::TAINTED_BLOOD_ROOM_PULLOUT },

        // Razorfen Downs (129), the rework. Not script radii: no boss calls or answers
        // assistance (NoAssist every tick). Mordresh's row is Ambassador Malcin alone
        // (moved to the mound's foot by S0, normal only; the flock is Mordresh's own
        // summons and his stock skeletons are hidden); Glutton's is his hall's floor
        // by entry (D4), so the ledge above is never chased. Tuten'kash, Ragglesnout
        // and Amnennar have none. The numbers and the units are
        // DcRazorfenDowns::*_ROOM_* (RazorfenDownsData.h); each pull-out sits under
        // the closest its room's units come to the boss, so all are dragged out.
        { DcRazorfenDowns::MAP_ID, DcRazorfenDowns::NPC_MORDRESH, DcRazorfenDowns::MORDRESH_ROOM_RADIUS,
          { DcRazorfenDowns::NPC_MALCIN }, false, 0.0f, 0.0f, DcRazorfenDowns::MORDRESH_ROOM_PULLOUT },
        { DcRazorfenDowns::MAP_ID, DcRazorfenDowns::NPC_GLUTTON, DcRazorfenDowns::GLUTTON_ROOM_RADIUS,
          { DcRazorfenDowns::NPC_SKELETAL_FROSTWEAVER, DcRazorfenDowns::NPC_SPLINTERBONE_WARRIOR,
            DcRazorfenDowns::NPC_THORN_EATER_GHOUL, DcRazorfenDowns::NPC_FROZEN_SOUL },
          false, 0.0f, 0.0f, DcRazorfenDowns::GLUTTON_ROOM_PULLOUT },

        // Maraudon (349), the rework. Not script radii: no boss calls or answers
        // assistance (NoAssist every tick, S0). Each row is the stock trash its boss
        // report names, by entry: Noxxion's Vile Larvae on the pond rim (D1),
        // Razorlash's Constrictor Vines in the east arm (D2), Vyletongue's four
        // Shadowstalkers and the Deeprots at his cave's edges (D3, CLEAR5),
        // Meshlok's Cavern Lurkers and Shambler plus the Sprite,
        // Corruptor and Trickster pack on his floor (D4, R-1-BOT; only while the rare
        // is up), the Behemoths at Landslide's cave mouth and the Guardian patrol
        // up his ramp (D7, RF-1), and Gizlock's Guardian patrol and approach Borers
        // (D8). Celebras (his treants come with
        // him), Rotgrip and Theradras have none. The numbers and the units are
        // DcMaraudon::*_ROOM_* (MaraudonData.h); each pull-out sits under the closest
        // its room's units come to the boss, so all are dragged out.
        { DcMaraudon::MAP_ID, DcMaraudon::NPC_NOXXION, DcMaraudon::NOXXION_ROOM_RADIUS,
          { DcMaraudon::NPC_VILE_LARVA }, false, 0.0f, 0.0f, DcMaraudon::NOXXION_ROOM_PULLOUT },
        { DcMaraudon::MAP_ID, DcMaraudon::NPC_RAZORLASH, DcMaraudon::RAZORLASH_ROOM_RADIUS,
          { DcMaraudon::NPC_CONSTRICTOR_VINE }, false, 0.0f, 0.0f, DcMaraudon::RAZORLASH_ROOM_PULLOUT },
        { DcMaraudon::MAP_ID, DcMaraudon::NPC_VYLETONGUE, DcMaraudon::VYLETONGUE_ROOM_RADIUS,
          { DcMaraudon::NPC_PUTRIDUS_SHADOWSTALKER, DcMaraudon::NPC_DEEPROT_STOMPER, DcMaraudon::NPC_DEEPROT_TANGLER },
          false, 0.0f, 0.0f, DcMaraudon::VYLETONGUE_ROOM_PULLOUT },
        { DcMaraudon::MAP_ID, DcMaraudon::NPC_MESHLOK, DcMaraudon::MESHLOK_ROOM_RADIUS,
          { DcMaraudon::NPC_CAVERN_LURKER, DcMaraudon::NPC_CAVERN_SHAMBLER, DcMaraudon::NPC_POISON_SPRITE,
            DcMaraudon::NPC_CORRUPTOR, DcMaraudon::NPC_PUTRIDUS_TRICKSTER },
          false, 0.0f, 0.0f, DcMaraudon::MESHLOK_ROOM_PULLOUT },
        { DcMaraudon::MAP_ID, DcMaraudon::NPC_LANDSLIDE, DcMaraudon::LANDSLIDE_ROOM_RADIUS,
          { DcMaraudon::NPC_PRIMORDIAL_BEHEMOTH, DcMaraudon::NPC_THERADRIM_GUARDIAN }, false, 0.0f, 0.0f,
          DcMaraudon::LANDSLIDE_ROOM_PULLOUT },
        { DcMaraudon::MAP_ID, DcMaraudon::NPC_GIZLOCK, DcMaraudon::GIZLOCK_ROOM_RADIUS,
          { DcMaraudon::NPC_THERADRIM_GUARDIAN, DcMaraudon::NPC_DEEP_BORER }, false, 0.0f, 0.0f,
          DcMaraudon::GIZLOCK_ROOM_PULLOUT },

        // Sunken Temple (109), the rework. Not script radii: no boss calls or
        // answers assistance. Jammal'an's row is his lair's five packs (D4: P028,
        // P030, P032, P037, P038; the stock 90yd any-hostile row retired with the
        // forcefield); Dreamscythe's is the R1 re-home pack on his runway (D1),
        // measured from its own point, because a radius round him would reach the
        // drakes on the main level 37yd below. The pair, Weaver, the Avatar
        // (summoned: his event clears his room), the Shade and Atal'alarion have
        // none. The numbers and the units are DcSunkenTemple::*_ROOM_*
        // (SunkenTempleData.h); each pull-out sits under the closest its room's
        // units come to the boss, so all are dragged out.
        { DcSunkenTemple::MAP_ID, DcSunkenTemple::NPC_JAMMALAN, DcSunkenTemple::JAMMALAN_ROOM_RADIUS,
          { DcSunkenTemple::NPC_MUMMIFIED_ATALAI, DcSunkenTemple::NPC_ATALAI_PRIEST,
            DcSunkenTemple::NPC_ATALAI_DEATHWALKER, DcSunkenTemple::NPC_MUMMIFIED_ATALAI_SUNK,
            DcSunkenTemple::NPC_ATALAI_PRIEST_SUNK },
          false, 0.0f, 0.0f, DcSunkenTemple::JAMMALAN_ROOM_PULLOUT },
        { DcSunkenTemple::MAP_ID, DcSunkenTemple::NPC_DREAMSCYTHE, DcSunkenTemple::DREAMSCYTHE_ROOM_RADIUS,
          { DcSunkenTemple::NPC_NIGHTMARE_SCALEBANE, DcSunkenTemple::NPC_NIGHTMARE_WYRMKIN }, false, 0.0f, 0.0f,
          DcSunkenTemple::DREAMSCYTHE_ROOM_PULLOUT, /*skirtRadius*/ 0.0f,
          /*hasCampBox*/ false, 0.0f, 0.0f, 0.0f, 0.0f,
          /*detourReachable*/ false, /*bossSideLastRadius*/ 0.0f,
          /*hasRoomCenter*/ true, DcSunkenTemple::DREAMSCYTHE_ROOM_CENTER.x,
          DcSunkenTemple::DREAMSCYTHE_ROOM_CENTER.y, DcSunkenTemple::DREAMSCYTHE_ROOM_CENTER.z },

        // Zul'Farrak (209), the rework. Not script radii: no boss calls or
        // answers assistance; the rows clear Theka's escorts, Zum'rah's bowl
        // patrols and Ukorz's mesa guards before each pull (HANDOFF section 3.12).
        // Antu'sul's chamber and the plaza are point clears in the events instead
        // (the room is not round the boss). The numbers are DcZulFarrak::*_ROOM_*.
        //   Theka: pull-out 2.5yd, under his nearest escort's path (3yd), so all
        //     three are dragged out (the advanced pull it forces).
        //   Zum'rah: no pull-out; the nearest patrol point is 32.4yd out, past
        //     the computed exclusion sphere. He is friendly until his wake, which
        //     waits for this room (ZulFarrakEvents.cpp).
        //   Ukorz: pull-out 20yd keeps Ruuzlu (3.6yd) with him and drags the
        //     Guardians (35.4yd and out) and the Abominations.
        { DcZulFarrak::MAP_ID, DcZulFarrak::NPC_THEKA, DcZulFarrak::THEKA_ROOM_RADIUS, {}, false, 0.0f, 0.0f,
          DcZulFarrak::THEKA_ROOM_PULLOUT },
        { DcZulFarrak::MAP_ID, DcZulFarrak::NPC_ZUMRAH, DcZulFarrak::ZUMRAH_ROOM_RADIUS, {} },
        { DcZulFarrak::MAP_ID, DcZulFarrak::NPC_UKORZ, DcZulFarrak::UKORZ_ROOM_RADIUS, {}, false, 0.0f, 0.0f,
          DcZulFarrak::UKORZ_ROOM_PULLOUT },

        // Gnomeregan (90), the rework. Not script radii: no boss calls or answers
        // assistance; the rows clear what two fights would run into (HANDOFF
        // section 3.12). The numbers are DcGnomeregan::*_ROOM_*.
        //   Viscous Fallout at area C: the whole cave floor (125yd, the cave's
        //     three entries only, 19 units; STAGE-HEROIC-2 F: his heroic fight
        //     walks the cave). Pull-out 15yd (STAGE-HEROIC-3 fix 4): the Horror
        //     8.9yd out (wander 5), and a Slime wandered within 15yd, come with
        //     him; a lane to one pulled him mid-clear. Skirt 25yd keeps the room
        //     clear's paths (and the party's pets) about 20yd off him.
        //   Thermaplugg: the console pack on the way in (59.9-63.4yd); far past
        //     the computed exclusion sphere, so no pull-out.
        // The rest of the dungeon needs none: Techbot's dish and Electrocutioner's
        // platform hold no trash; the Alert hall's packs are deleted (S0) and pack
        // C's patrol never comes within 65yd of him; Pummeler's pocket is empty
        // and the three stopped patrols stand on the routes to it.
        { DcGnomeregan::MAP_ID, DcGnomeregan::NPC_FALLOUT, DcGnomeregan::FALLOUT_ROOM_RADIUS,
          { DcGnomeregan::NPC_IRRADIATED_SLIME, DcGnomeregan::NPC_CORROSIVE_LURKER,
            DcGnomeregan::NPC_IRRADIATED_HORROR },
          false, 0.0f, 0.0f, DcGnomeregan::FALLOUT_ROOM_PULLOUT, DcGnomeregan::FALLOUT_ROOM_SKIRT },
        { DcGnomeregan::MAP_ID, DcGnomeregan::NPC_THERMAPLUGG, DcGnomeregan::THERMAPLUGG_ROOM_RADIUS, {} },

        // Uldaman (70), the rework. Not script radii: no boss calls or answers
        // assistance; the rows clear what five fights would run into (HANDOFF
        // section 3.12, the boss WPs' DC contracts). The numbers and the units
        // are DcUldaman::*_ROOM_*. Each pull-out sits under its room's nearest
        // unit (spawn less wander), so none "comes with the boss" and all are
        // dragged out (the advanced pull it forces); Grimlok's pull-out keeps his
        // basilisk (3.5yd, part of his pull) and drags the rest.
        //   Revelosh: his hall's Oracles and Rockchewers and the two Cave
        //     Lurkers at the north end of his arena.
        //   The Obsidian Sentinel: his dig camp (five Relic Hunters, a Geologist).
        //   The Ancient Stone Keeper: his hall's Rocksmashers and Sculptors and
        //     the south corridor's, round a fixed hall point (he patrols 17yd;
        //     R-2-S2A m2: the live boss left the far west corner and the
        //     corridor up beside the lees).
        //   Galgann Firehammer: his two Geologists 3.8 / 4.1yd and the camp.
        //   Grimlok: his Geomancer and Brawler, then the warren to its mouth.
        // The rest need none: the Lost Dwarves are friendly until the gossip event
        // (its stack spot has nothing on its floor within 21yd), Ironaya's chamber
        // is empty (the Keystone hall is event 1's clear), and the Keepers' hall
        // and Archaedas's pocket are their altar events' clears.
        { DcUldaman::MAP_ID, DcUldaman::NPC_REVELOSH, DcUldaman::REVELOSH_ROOM_RADIUS, {}, false, 0.0f, 0.0f,
          DcUldaman::REVELOSH_ROOM_PULLOUT },
        { DcUldaman::MAP_ID, DcUldaman::NPC_SENTINEL, DcUldaman::SENTINEL_ROOM_RADIUS, {}, false, 0.0f, 0.0f,
          DcUldaman::SENTINEL_ROOM_PULLOUT },
        { DcUldaman::MAP_ID, DcUldaman::NPC_STONE_KEEPER, DcUldaman::STONE_KEEPER_ROOM_RADIUS, {}, false, 0.0f, 0.0f,
          DcUldaman::STONE_KEEPER_ROOM_PULLOUT, /*skirtRadius*/ 0.0f,
          /*hasCampBox*/ false, 0.0f, 0.0f, 0.0f, 0.0f,
          /*detourReachable*/ false, /*bossSideLastRadius*/ 0.0f,
          /*hasRoomCenter*/ true, DcUldaman::STONE_KEEPER_ROOM_X, DcUldaman::STONE_KEEPER_ROOM_Y,
          DcUldaman::STONE_KEEPER_ROOM_Z },
        { DcUldaman::MAP_ID, DcUldaman::NPC_GALGANN, DcUldaman::GALGANN_ROOM_RADIUS, {}, false, 0.0f, 0.0f,
          DcUldaman::GALGANN_ROOM_PULLOUT },
        { DcUldaman::MAP_ID, DcUldaman::NPC_GRIMLOK, DcUldaman::GRIMLOK_ROOM_RADIUS, {}, false, 0.0f, 0.0f,
          DcUldaman::GRIMLOK_ROOM_PULLOUT },

        // Zul'Gurub (309), the rework (DC-12, the boss WPs' DC contracts). Not script
        // radii: no boss calls or answers assistance; the rows clear what five fights
        // would run into. The numbers and the units are DcZulGurub::*_ROOM_*. Each
        // pull-out sits under the room's nearest unit the contract lists, so those are
        // dragged out (the advanced pull it forces); Thekal's keeps his formation
        // (two tigers and the zealots, part of his pull).
        //   Venoxis: the north foot below his shelf, the shelf's west and south rises.
        //   Mar'li: the Witherbark Speaker beside her, the Venombrood packs, the
        //     Skitterer patrols and the route pack.
        //   Thekal: the route's tiger packs and Axe Throwers.
        //   Jin'do: his ten guards, then the hall's packs and formations.
        //   Hakkar: the deck pack and the deck's two Blood Priest patrols, never
        //     the stock trash 15-40 yd below the deck (D10, section 7 #22 A).
        // The other five bosses stand nowhere on the mesh before their pulls (Jeklik's
        // ledge, Mandokir's ledge, Arlokk's gong, the two summons): their pre-clears
        // are point clears in ZulGurubEvents.cpp.
        { DcZulGurub::MAP_ID, DcZulGurub::NPC_VENOXIS, DcZulGurub::VENOXIS_ROOM_RADIUS, {}, false, 0.0f, 0.0f,
          DcZulGurub::VENOXIS_ROOM_PULLOUT },
        { DcZulGurub::MAP_ID, DcZulGurub::NPC_MARLI, DcZulGurub::MARLI_ROOM_RADIUS, {}, false, 0.0f, 0.0f,
          DcZulGurub::MARLI_ROOM_PULLOUT },
        { DcZulGurub::MAP_ID, DcZulGurub::NPC_THEKAL, DcZulGurub::THEKAL_ROOM_RADIUS, {}, false, 0.0f, 0.0f,
          DcZulGurub::THEKAL_ROOM_PULLOUT },
        { DcZulGurub::MAP_ID, DcZulGurub::NPC_JINDO, DcZulGurub::JINDO_ROOM_RADIUS, {}, false, 0.0f, 0.0f,
          DcZulGurub::JINDO_ROOM_PULLOUT },
        { DcZulGurub::MAP_ID, DcZulGurub::NPC_HAKKAR, DcZulGurub::HAKKAR_ROOM_RADIUS, {}, false, 0.0f, 0.0f,
          DcZulGurub::HAKKAR_ROOM_PULLOUT },

        // Molten Core (409), the rework (MoltenCoreData.h has the numbers and the pulls each row covers). Not script
        // radii: no boss calls the room; the rows clear what the fights would run into, patrols included. Trash
        // entries only: a boss's own adds come with his pull. Lucifron's room is measured round the way into
        // his pocket (packs of other levels stand behind its rock), and Geddon's round the spot he settles
        // on, because he is still walking when he becomes the next boss. Majordomo and Ragnaros have no row: what
        // stands near their fights is dead by then or patrols past on the walk, which the trash pull handles.
        { DcMoltenCore::MAP_ID, DcMoltenCore::NPC_LUCIFRON, DcMoltenCore::LUCIFRON_ROOM_RADIUS, kMoltenCoreTrash,
          false, 0.0f, 0.0f, DcMoltenCore::LUCIFRON_ROOM_PULLOUT, /*skirtRadius*/ 0.0f,
          /*hasCampBox*/ false, 0.0f, 0.0f, 0.0f, 0.0f,
          /*detourReachable*/ false, /*bossSideLastRadius*/ 0.0f,
          /*hasRoomCenter*/ true, DcMoltenCore::LUCIFRON_ROOM_CENTER.x, DcMoltenCore::LUCIFRON_ROOM_CENTER.y,
          DcMoltenCore::LUCIFRON_ROOM_CENTER.z },
        { DcMoltenCore::MAP_ID, DcMoltenCore::NPC_MAGMADAR, DcMoltenCore::MAGMADAR_ROOM_RADIUS, kMoltenCoreTrash,
          false, 0.0f, 0.0f, DcMoltenCore::MAGMADAR_ROOM_PULLOUT },
        { DcMoltenCore::MAP_ID, DcMoltenCore::NPC_GEHENNAS, DcMoltenCore::GEHENNAS_ROOM_RADIUS, kMoltenCoreTrash,
          false, 0.0f, 0.0f, DcMoltenCore::GEHENNAS_ROOM_PULLOUT },
        { DcMoltenCore::MAP_ID, DcMoltenCore::NPC_GARR, DcMoltenCore::GARR_ROOM_RADIUS, kMoltenCoreTrash,
          false, 0.0f, 0.0f, DcMoltenCore::GARR_ROOM_PULLOUT },
        { DcMoltenCore::MAP_ID, DcMoltenCore::NPC_SHAZZRAH, DcMoltenCore::SHAZZRAH_ROOM_RADIUS, kMoltenCoreTrash,
          false, 0.0f, 0.0f, DcMoltenCore::SHAZZRAH_ROOM_PULLOUT },
        { DcMoltenCore::MAP_ID, DcMoltenCore::NPC_GEDDON, DcMoltenCore::GEDDON_ROOM_RADIUS, kMoltenCoreTrash,
          false, 0.0f, 0.0f, DcMoltenCore::GEDDON_ROOM_PULLOUT, /*skirtRadius*/ 0.0f,
          /*hasCampBox*/ false, 0.0f, 0.0f, 0.0f, 0.0f,
          /*detourReachable*/ false, /*bossSideLastRadius*/ 0.0f,
          /*hasRoomCenter*/ true, DcMoltenCore::GEDDON_SETTLED.x, DcMoltenCore::GEDDON_SETTLED.y,
          DcMoltenCore::GEDDON_SETTLED.z },
        { DcMoltenCore::MAP_ID, DcMoltenCore::NPC_SULFURON, DcMoltenCore::SULFURON_ROOM_RADIUS, kMoltenCoreTrash,
          false, 0.0f, 0.0f, DcMoltenCore::SULFURON_ROOM_PULLOUT },
        { DcMoltenCore::MAP_ID, DcMoltenCore::NPC_GOLEMAGG, DcMoltenCore::GOLEMAGG_ROOM_RADIUS, kMoltenCoreTrash,
          false, 0.0f, 0.0f, DcMoltenCore::GOLEMAGG_ROOM_PULLOUT },

        // Scholomance (289) has no row: the Marduk / Vectus students are
        // unattackable props now, so there is no room to clear (see
        // ScholomanceEvents.cpp).

        { 555, 18667, 100.0f, {} }, // Shadow Labyrinth — Blackheart the Inciter
        // Mana-Tombs — Pandemonius. boss_pandemonius::PullRoom() gathers the three
        // room adds within ROOM_PULL_RANGE(70) but force-pulls ONLY those with
        // ROOM_EXIT(-145) < Y < ROOM_ENTERANCE(-50): the Scavengers/Crypt
        // Raiders/Sorcerers BEHIND him (toward Tavarok, Y <= -145) never join the
        // fight. Mirror that exactly — entry whitelist + the Y corridor — or the
        // room-clear fixates on the unreachable behind-the-boss adds, orbits him,
        // and burns the full RoomClearTimeout before giving up (live: kept=2..7
        // flickering on 18309/18311/18313, far=108+, never 0).
        { 557, 18341, 70.0f, { 18309, 18311, 18313 }, true, -145.0f, -50.0f },
        { 601, 28684,  40.0f, {} }, // Azjol-Nerub — Krik'thir the Gatewatcher
        // Blackrock Depths — Emperor Dagran Thaurissan. NOT a script radius any
        // more: the stock CallForHelp(VISIBLE_RANGE), which woke the whole throne
        // room and both balconies, is gone with the rework — his pull is Dagran
        // and Moira, and his Imperial Guards march in from the wings. What is
        // left is the Drakkisath shape: the floor packs flanking the throne
        // (18.5-29.9yd from him: three Ambassadors, four Senators, the planted
        // Dragoon) stand where his fight is held, and a fight among them pulls
        // them in. 36yd takes them all and stops short of the balconies' nearest
        // mob (39.6yd, 7yd up), which no longer answer him.
        { 230, 9019,  36.0f, {} }, // Blackrock Depths — Emperor Dagran Thaurissan
        { 429, 14354,  50.0f, {} }, // Dire Maul East — Pusillin

        // Dire Maul (429), the rework. Not script radii: no boss here calls for
        // help by script. Each row is the pack a fight at the boss would wake,
        // measured from the live spawns (3D, wander included); the reasoning per
        // row is in DcDireMaul::*_ROOM_* (DireMaulData.h). Units on another floor
        // inside a 3D sphere (Zevrim's, Slip'kik's) are dropped by the level
        // filter. The map's room gate is DireMaulEvents 429/18. No row for
        // Lethtendris, Tendris, the Prince, Immol'thar or Kromcrush: nothing
        // stands in their fights that the walk in does not already kill.
        { DcDireMaul::MAP_ID, DcDireMaul::NPC_HYDROSPAWN, DcDireMaul::HYDROSPAWN_ROOM_RADIUS, {},
          /*hasYBand*/ true, DcDireMaul::HYDROSPAWN_ROOM_MIN_Y, DcDireMaul::HYDROSPAWN_ROOM_MAX_Y,
          DcDireMaul::HYDROSPAWN_ROOM_PULLOUT },
        { DcDireMaul::MAP_ID, DcDireMaul::NPC_ZEVRIM, DcDireMaul::ZEVRIM_ROOM_RADIUS, {} },
        { DcDireMaul::MAP_ID, DcDireMaul::NPC_ALZZIN, DcDireMaul::ALZZIN_ROOM_RADIUS, {} },
        { DcDireMaul::MAP_ID, DcDireMaul::NPC_ILLYANNA, DcDireMaul::ILLYANNA_ROOM_RADIUS, {}, false, 0.0f, 0.0f,
          DcDireMaul::ILLYANNA_ROOM_PULLOUT },
        { DcDireMaul::MAP_ID, DcDireMaul::NPC_KALENDRIS, DcDireMaul::KALENDRIS_ROOM_RADIUS, {}, false, 0.0f, 0.0f,
          DcDireMaul::KALENDRIS_ROOM_PULLOUT },
        { DcDireMaul::MAP_ID, DcDireMaul::NPC_MOLDAR, DcDireMaul::MOLDAR_ROOM_RADIUS, {}, false, 0.0f, 0.0f,
          DcDireMaul::MOLDAR_ROOM_PULLOUT },
        { DcDireMaul::MAP_ID, DcDireMaul::NPC_KREEG, DcDireMaul::KREEG_ROOM_RADIUS, {} },
        { DcDireMaul::MAP_ID, DcDireMaul::NPC_FENGUS, DcDireMaul::FENGUS_ROOM_RADIUS, {}, false, 0.0f, 0.0f,
          DcDireMaul::FENGUS_ROOM_PULLOUT, /*skirtRadius*/ 0.0f,
          /*hasCampBox*/ false, 0.0f, 0.0f, 0.0f, 0.0f,
          /*detourReachable*/ false, /*bossSideLastRadius*/ 0.0f,
          /*hasRoomCenter*/ true, DcDireMaul::FENGUS_ROOM_CENTER.x, DcDireMaul::FENGUS_ROOM_CENTER.y,
          DcDireMaul::FENGUS_ROOM_CENTER.z },
        { DcDireMaul::MAP_ID, DcDireMaul::NPC_SLIPKIK, DcDireMaul::SLIPKIK_ROOM_RADIUS, {}, false, 0.0f, 0.0f,
          DcDireMaul::SLIPKIK_ROOM_PULLOUT, /*skirtRadius*/ 0.0f,
          /*hasCampBox*/ false, 0.0f, 0.0f, 0.0f, 0.0f,
          /*detourReachable*/ false, /*bossSideLastRadius*/ 0.0f,
          /*hasRoomCenter*/ true, DcDireMaul::SLIPKIK_ROOM_CENTER.x, DcDireMaul::SLIPKIK_ROOM_CENTER.y,
          DcDireMaul::SLIPKIK_ROOM_CENTER.z },
        { DcDireMaul::MAP_ID, DcDireMaul::NPC_GORDOK, DcDireMaul::GORDOK_ROOM_RADIUS, {} },

        // Upper Blackrock Spire (229) — General Drakkisath. NOT a script radius:
        // his own engage only DoZoneInCombats his two Chromatic Elite Guards (his
        // formation, fought with him). The room around him is the problem — 14
        // Blackhand / Rage Talon mobs stand within 57yd of him at the north pair,
        // the south archway the party walks in by, and the western group, and a
        // boss fight among them pulls them in. 60yd is the measured gap: the next
        // spawn out is 71.5yd off, in the corridors. Single level (z 111).
        { 229, 10363,  60.0f, {} }, // Upper Blackrock Spire — General Drakkisath

        // Deadmines (36) — Gilnid, the goblin foundry.
        //
        // THE RADIUS IS NOT READ FROM A SCRIPT HERE, because there is no script to
        // read: Gilnid's whole SmartAI is a Molten Metal cast, an out-of-combat
        // yell, and a door open on death. He force-pulls nothing. This row rests on
        // the same reasoning Scholomance's Marduk & Vectus row used to carry (before
        // its students became props) — "does not pre-aggro, but the room and the
        // boss cannot be separated by ordinary means" — and 60yd is the measured
        // spawn envelope of the foundry, not a script constant.
        //
        // What makes the room undecomposable: 19 ELITES at level 18, against a
        // level-18 party, standing 7.1-57.6yd from Gilnid. At a same-level elite's
        // ~20yd aggro radius, 17 of the 19 form ONE connected chain — single-linkage
        // clustering finds no pack boundary anywhere in the room, so waking any of
        // them can cascade through the lot. The dynamic pull governor cannot see
        // this: it sizes a pack with 6yd spread / 10yd assist windows, so on a room
        // whose mobs sit 15-20yd apart it reports "estimated 2 aggro" and returns
        // LEEROY every time (424 LEEROY vs 4 ADVANCED across tp-20260815-171416-1).
        // The party then walks in, collects the room, and Gilnid — who is simply the
        // next roster target — joins on top of it.
        //
        // Live (tp-20260815-171416-1): 5 of 20 runs wiped "on Gilnid" with the
        // status line alternating fighting_boss / fighting_trash every 1-2 seconds
        // (tr-...-10: Gilnid, Craftsman, Engineer, Remote-Controlled Golem, Craftsman
        // in fourteen seconds). Four of those five logged EVERY death as ON BOSS
        // with no trash on the sheet at all — Gilnid lands the killing blows, so the
        // record reads like a boss-difficulty problem when it is a room problem.
        //
        // 60 sweeps all 19 (50 would leave the three western-most at 52.0/55.3/57.6).
        // It also takes in the adjacent mine trash — 2 Defias Taskmaster, 7 Strip
        // Miner, 1 Overseer, 1 Miner — which costs nothing in practice: the clear
        // approaches the foundry from the west THROUGH that tunnel, so those are
        // already dead when the gate is evaluated, and RoomClearTimeout is the valve
        // for any straggler that is not.
        //
        // No skirtRadius / pullOutRadius override. The computed boss sphere already
        // does the right thing at both ends: the two Craftsmen at 7.1 and 9.2yd fall
        // INSIDE it and are excluded from room trash, so they come with the boss as
        // a normal 1-boss + 2-adds pull, and everything past it is ordinary
        // clearable room trash.
        { 36, 1763, 60.0f, {} }, // Deadmines — Gilnid (goblin foundry)

        // NOTE: Tendris Warpwood (11489) is deliberately NOT a room-aggro boss.
        // The radius-around-the-boss model is the wrong tool for him: live runs
        // showed it clearing the Eldreth ghosts standing behind him (which don't
        // assist the pull) while the mobs that actually matter — the Warpwood
        // treants in the entrance room ~200yd south, on a higher floor — sit far
        // outside any sane boss radius. That room is cleared instead by the
        // Warpwood sweep's anchored ClearRadius objectives (DireMaulEvents
        // 429/11-17 / OBJ(8)-OBJ(14)), ordered first.

        // Trial of the Champion (650) — Grand Champions, CallForHelp(100) on
        // unmount. Both faction rosters flagged; the other live champions are
        // themselves encounter bosses, so they fall out via the boss exclusion
        // and only genuine arena trash (if any) counts as the room.
        { 650, 34701, 100.0f, {} }, // Colosos
        { 650, 34702, 100.0f, {} }, // Jaelyne Evensong / Ambrose Boltspark
        { 650, 34703, 100.0f, {} }, // Lana Stouthammer / Mokra
        { 650, 34705, 100.0f, {} }, // Marshal Jacob Alerius
        { 650, 35569, 100.0f, {} }, // Eressea Dawnsinger
        { 650, 35570, 100.0f, {} }, // Zul'tore
        { 650, 35571, 100.0f, {} }, // Runok Wildmane
        { 650, 35572, 100.0f, {} }, // Mokra the Skullcrusher
        { 650, 35617, 100.0f, {} }, // Visceri

        // Gundrak (604) — Slad'ran, the snake pit.
        //
        // Like Gilnid above, there is NO script force-pull to read a radius from:
        // boss_slad_ran's Reset()/JustEngagedWith schedule only Poison Nova, Powerful
        // Bite, Venom Bolt and the two summon waves. The row exists because the ROOM
        // joins the fight anyway, by geometry rather than by CallForHelp — the boss
        // spawns at the NORTH end of a ~70yd pit (1775.13, 674.98, 129.3) while his
        // five Slad'ran Summon Targets (29682) sit 29-73yd SOUTH at y 606-646, i.e.
        // right on top of the trash. The two Vipers at 90% and three Constrictors at
        // 50% (75% heroic) therefore SPAWN inside the trash packs and run north
        // through them, and Poison Nova (55081, 15yd) pushes the whole party 17yd
        // outward into them every 16-53s.
        //
        // THE ROOM IS THE NINE ELITES, and only those:
        //   * 29774 Spitting Cobra          x5, spawns 26.9-62.0yd — level 77, hp x4
        //   * 29768 Unyielding Constrictor  x4, spawns 29.9-48.0yd — level 77, hp x4
        //
        // radius 75 is measured, not read from a script, and it is sized off the
        // PATROL envelope rather than the spawn points. Two of the four constrictors
        // are MovementType 2: guid 127014 runs path 1270140 (28 points, 24.9-69.9yd
        // from the boss) and guid 127017 runs path 1270170 (26 points, 33.2-64.1yd).
        // So the real far edge of the room is 69.9, not the 62.0 the spawn rows
        // suggest — a radius sized to the spawns would drop a patrolling constrictor
        // out of the set at the far end of its path and call the room clear while it
        // was still walking back. 75 covers 69.9 and still stops short of the NEXT
        // room's mobs of the same entries: the nearest non-room Spitting Cobra is
        // 79.5yd out and the nearest non-room Unyielding Constrictor 88.9yd. (Of the
        // 12 cobras and 12 constrictors on map 604 only these 9 are Slad'ran's; the
        // rest reach 153 and 209yd.)
        //
        // WHY THE WHITELIST, given every entry on it reads hostile anyway. It is here
        // to keep two NON-threats out of the room set:
        //
        // (1) 29630 Fanged Pit Viper, x86 at 21.1-71.3yd — the snakes carpeting the
        //     pit floor. These were briefly whitelisted so the clear would sweep them;
        //     a live run showed that going badly, and they should not have been in
        //     scope to begin with. They are faction template 7 — FriendGroup 0,
        //     EnemyGroup 0, no Enemies_* — so they stand NEUTRAL and never aggro on
        //     proximity; nothing but a stray AoE brings them into the fight, and at
        //     level 1 with HealthModifier 1 that same AoE kills them outright. They
        //     were never part of the room-joins-the-fight problem, and clearing them
        //     meant 86 individual engage cycles strung across a 70yd room against a
        //     180s RoomClearTimeout. Leaving them alone is free.
        // (2) 29834 Drakkari Frenzy, x8 within 73yd but at z 104-110 — down in the
        //     MOAT, ~20yd below the boss platform (the column under the Slad'ran
        //     altar has water at 110.14 and ground at 103.22, no 129 surface). These
        //     DO read hostile, so an empty "any hostile" row would count them and
        //     send the clear after mobs it cannot walk to: the Pandemonius failure
        //     above, orbiting the boss until the timeout expires.
        //
        // The 13321 Frogs and 29637 Crafty Snake are critters and the 29682 Summon
        // Targets carry UNIT_FLAG_NOT_SELECTABLE, so IsPossibleTarget already drops
        // those three without help from the whitelist.
        //
        // No pullOutRadius / skirtRadius override. The computed sphere is ~26-28yd
        // here (Slad'ran's aggro range + his 2.0 combat reach + the bot's + margin 2
        // + padding 3), so at most the single closest Spitting Cobra (26.9yd) falls
        // inside it and comes with the boss as a normal 1-boss + 1-add pull — the
        // same call the Gilnid row makes for its two Craftsmen. Shrinking the
        // exclusion to claw that one cobra back would force advanced pull-to-camp
        // for the whole room (see pullOutRadius), which is not worth it for one add.
        { 604, 29304, 75.0f, { 29774, 29768 } }, // Gundrak — Slad'ran

        // NOTE: The Mechanar (554) Mechano-Lord Capacitus had a room-aggro entry
        // here to pre-clear his SE Driller pack, back when the clear reached him
        // LAST on floor 1 (up the corridor from the dead Iron-Hand), which put that
        // pack right on the pull approach. The boss order now runs Gyro-Kill ->
        // Capacitus -> Iron-Hand, so the tank approaches the pit from the NW and the
        // SE pack falls on the post-Capacitus walk down to Iron-Hand — plain trash-
        // clear handles it once the boss is dead. Entry removed (see MechanarEvents).

        // The Mechanar (554) Nethermancer Sepethrea (floor 2). Her chamber holds
        // THREE elite trash groups the party must clear before the pull, and all
        // three should be dragged back WEST toward the entrance (the elevator
        // landing / Nethermancer door at ~x268) — NOT fought in place, because she
        // summons roaming Raging Flames and the fight wants the open floor. From the
        // world-DB spawns + a navmesh probe (TestMechanarElevatorProbe,
        // MechanarSepethreaRoomProbe):
        //   * Pack A  — 2 Astromage + 2 Centurion, ~(273,-23), 60-67yd from her.
        //   * Robots  — 2 Tempest-Forge Destroyers (one stationary, one roaming),
        //               ~(291,29) & (294,-15), 39-43yd out.
        //   * Pack B  — 2 Centurion + 2 Astromage, ~(309,13), only 17-19yd out —
        //               right on her ~18yd aggro line.
        // radius 70 covers the farthest (Pack A at 67yd); the whole set reads hostile
        // so no whitelist is needed. The catch is Pack B: it sits INSIDE her ~28yd
        // exclusion sphere, so the ordinary room-clear would treat it as "comes with
        // the boss" and leave it up. pullOutRadius 14 shrinks the room-trash exclusion
        // to 14yd (below Pack B's 17yd), KEEPING Pack B as clearable room trash, and
        // — because a non-zero pullOutRadius also forces advanced pull-to-camp — the
        // tank drags Pack B out from ~35yd west instead of meleeing it in place. See
        // RoomAggroBoss::pullOutRadius for the coupling that makes this safe.
        //
        // skirtRadius 40 WIDENS the fight standoff (her raw ~28yd sphere is too tight):
        // Pack B sits only 17yd out, so a camp cleared to the generic ~25yd from her
        // still landed the kill on top of her aggro/CallForHelp and woke her while the
        // party was still on the trash. The wider skirt drags Pack B's camp out toward
        // the ~x268 entrance landing before the fight, clear of her and of the open
        // floor her Raging Flames roam. It does NOT reclassify Pack B (membership uses
        // pullOutRadius 14, not the skirt).
        { 554, 19221, 70.0f, {}, false, 0.0f, 0.0f, /*pullOutRadius*/ 14.0f,
          /*skirtRadius*/ 40.0f },

        // Karazhan (532) — Moroes. The Banquet Hall is cleared before he is
        // touched. He stands on a dais 3yd above the hall floor (-10982.7,
        // -1877.9, 81.8), aggressive, and on engage does CallForHelp(20) +
        // DoZoneInCombat. His Reset() summons four of six guests 4-7yd around
        // him, and each guest's SmartAI does CallForHelp 15 +
        // SetInCombatWithZone on aggro. So coming within ~20yd of the dais, or
        // pulling anything a guest can reach, starts the fight with every
        // nearby pack.
        //
        // The hall (world DB, distance from Moroes): Phantom Guest formations
        // of 8-9 elites led by 135233 (west, 21.8-38.6yd) and 135206 (east,
        // 21.1-37.9yd), 135217 (south row, 41.6-45.3yd) and 135229 (far
        // south, 54.4-56.4yd); four Ghostly Stewards (45.5-53.7yd) and three
        // pathing Skeletal Waiters (36.5-41.4yd). Four more guests stand on the
        // upper gallery at z 93.8; the reach filter drops them.
        //
        // radius 60 covers the far formation. The whitelist (Phantom Guest,
        // Steward, Waiter) is what keeps his summoned guests (17007,
        // 19872-19876) out of the room-trash set.
        //
        // pullOutRadius 12. The computed exclusion sphere would swallow both
        // 21yd formations as "comes with the boss": Moroes plus 17 elites.
        // Twelve keeps the summoned guests (<=7yd) excluded and makes every
        // formation clearable, and it forces the advanced pull, so the tank
        // tags a formation from outside and drags it south instead of meleeing
        // it next to the dais.
        //
        // skirtRadius 32: his 20yd CallForHelp, plus a guest's 15yd call
        // anchored ~6yd off him, minus overlap, plus margin. The approach
        // orbit, the boss standoff and the pull camp all stay 32yd off the
        // dais, which puts the camp at the south end of the hall.
        //
        // Camp box: his evade box (x >= -11028, y >= -1955), pulled 15yd in
        // so the fanned-out camp, a step-out and the pack around the tank all
        // stay inside it. Without it the drag walked camps back to the south
        // door (y -1955..-1957), and a fresh camp at y -1943 put the fight
        // against the Phantom Attendants' corridor (tr-20260926-174359-2).
        // The max bounds are past the dais and the east wall, so they never
        // bind.
        { 532, 15687, 60.0f, { 16409, 16414, 16415 }, false, 0.0f, 0.0f,
          /*pullOutRadius*/ 12.0f, /*skirtRadius*/ 32.0f,
          /*hasCampBox*/ true, /*campMinX*/ -11013.0f, /*campMaxX*/ -10900.0f,
          /*campMinY*/ -1940.0f, /*campMaxY*/ -1800.0f },
    };
}

RoomAggroBoss const* RoomAggroRegistry::Find(uint32 mapId, uint32 bossEntry)
{
    for (RoomAggroBoss const& b : kRoomAggroBosses)
        if (b.mapId == mapId && b.bossEntry == bossEntry)
            return &b;
    return nullptr;
}

float RoomAggroRegistry::SkirtOverride(uint32 mapId, uint32 bossEntry)
{
    RoomAggroBoss const* b = Find(mapId, bossEntry);
    return b ? b->skirtRadius : 0.0f;
}

bool RoomAggroRegistry::IsMemberEntry(RoomAggroBoss const& boss, uint32 entry)
{
    if (boss.memberEntries.empty())
        return true;
    return std::find(boss.memberEntries.begin(), boss.memberEntries.end(), entry) !=
           boss.memberEntries.end();
}

bool RoomAggroRegistry::InRoomBand(RoomAggroBoss const& boss, float worldY)
{
    if (!boss.hasYBand)
        return true;
    return worldY > boss.minY && worldY < boss.maxY;
}

bool RoomAggroRegistry::InCampBox(RoomAggroBoss const& boss, float worldX, float worldY)
{
    if (!boss.hasCampBox)
        return true;
    return worldX >= boss.campMinX && worldX <= boss.campMaxX &&
           worldY >= boss.campMinY && worldY <= boss.campMaxY;
}

bool RoomAggroRegistry::IsRoomTrash(RoomAggroBoss const& boss, uint32 entry,
                                    float distToBoss, float bossSafeRadius)
{
    return IsRoomTrashAt(boss, entry, distToBoss, distToBoss, bossSafeRadius);
}

bool RoomAggroRegistry::IsRoomTrashAt(RoomAggroBoss const& boss, uint32 entry,
                                      float distToRoom, float distToBoss, float bossSafeRadius)
{
    if (!IsMemberEntry(boss, entry))
        return false;
    if (distToRoom > boss.radius)
        return false;
    if (distToBoss <= bossSafeRadius)
        return false;
    return true;
}

float RoomAggroRegistry::RoomDistance(RoomAggroBoss const& boss, float bossX, float bossY, float bossZ,
                                      float x, float y, float z)
{
    float const cx = boss.hasRoomCenter ? boss.roomCenterX : bossX;
    float const cy = boss.hasRoomCenter ? boss.roomCenterY : bossY;
    float const cz = boss.hasRoomCenter ? boss.roomCenterZ : bossZ;
    return std::sqrt((x - cx) * (x - cx) + (y - cy) * (y - cy) + (z - cz) * (z - cz));
}

float RoomAggroRegistry::ClearWindowRadius(RoomAggroBoss const& boss, float bossX, float bossY, float bossZ)
{
    if (!boss.hasRoomCenter)
        return boss.radius;
    return boss.radius + RoomDistance(boss, bossX, bossY, bossZ, bossX, bossY, bossZ);
}
