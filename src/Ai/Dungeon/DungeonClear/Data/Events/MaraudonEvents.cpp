/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonEventTables.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/DungeonRosterBuilders.h"
#include "Ai/Dungeon/DungeonClear/Data/Events/MaraudonData.h"
#include "Ai/Dungeon/DungeonClear/Data/DungeonWingRegistry.h"
#include "Ai/Dungeon/DungeonClear/Overrides/BossRosterRegistry.h"

#include <unordered_map>

// --- Maraudon (map 349), the rework ---------------------------------------------
//
// Nine encounters (mod-dungeon-bosses src/Maraudon; MaraudonRework.h holds the
// instance contract this file reads, mirrored in MaraudonData.h). Three Finder
// sections on one connected map, each its own run wing, plus the whole dungeon
// (HANDOFF s3.12, s7 #10-#13 A):
//
//   Orange Crystals (mara-orange; LFG 26, heroic 338), from the Orange portal:
//     1. Noxxion          his pond; the Vile Larvae on the rim first (room row).
//     2. Razorlash        the Constrictor Vines in the east arm first (room row).
//                         The section ends here.
//   Purple Crystals (mara-purple; LFG 272, heroic 339), from the Purple portal:
//     3. Lord Vyletongue  his four Shadowstalkers first (room row).
//     4. Meshlok          the 15% rare (S0 rolls him once per instance and saves
//                         it): no slot and no encounter row, so his anchor finishes
//                         on the roll reading absent or on his kill flag. Absent is
//                         a finished anchor, never a stall; present, the cavern's
//                         Lurkers and the Shambler and the Sprite, Corruptor and
//                         Trickster pack on his floor go first (room row).
//     5. Celebras         on his island with his three treants (they come with
//                         him, no pre-clear). The section ends here (s7 #11 A: the
//                         Purple credit moved to him).
//   Pristine Waters (mara-pw; LFG 273, heroic 340), from the inner waters:
//     6. Rotgrip          in the shallows at the head of Pristine Waters (S0,
//                         ruling 3): back in the clear (s7 #12 A). His room is a
//                         94 yd spur off the trunk, so the run walks back along the
//                         trunk after him (NM 8.2: the route is a tree, not a loop).
//     7. Landslide        the Behemoths at his cave's south-west mouth first (room
//                         row; D7: 54658 stands on his lane frame's south edge).
//     8. Gizlock          the Guardian's patrol and the Borer pack on his approach
//                         first (room row).
//     9. Theradras        her platform; the route's trash is the way in. The
//                         section ends here.
//   The whole dungeon (maraudon, the default wing) runs all nine in this order,
//   from the Orange portal (Celebras to the Pristine start is a 259 yd walk).
//
// Heroic keeps the normal entries and bits (1185-1192 copy them; Rotgrip keeps bit
// 6), so the patch's gate is Any. The fights' own jobs are the boss mechanics
// registry's (BM descriptors): no step here touches one. Every hold the run takes
// is the room pre-clear's, which stands down when the room is empty; no boss has a
// hold, a seal or a door (map 349 has none), so nothing waits on a boss's end.
//
// What the clear must NOT do here (the hard mode is a human's or a GM's, rule 127):
//   * show the Amulet of Union to Zaetar's Bound Spirit (302107; it refuses bots),
//     talk to the five ghosts (12242, 12243, 302108-302110; they refuse bot
//     gossip and bot Manifest Spirit casts) or use the Scepter portal;
//   * send the GM arm (data 191) or read the armed flag to act on it;
//   * talk to Celebras the Redeemed or Zaetar's Spirit (the instance's death
//     summons).
// No event step names any of those, and no roster anchor sits on them.

void RegisterMaraudonEvents(std::vector<DungeonEvent>& out)
{
    namespace M = DcMaraudon;

    // --- 1. The room pre-clears (RoomAggroRegistry rows) ------------------------
    // The Stockade shape: one Conditional gate, never latched, that holds each
    // room-aggro boss's pull until its room is empty (Noxxion, Razorlash,
    // Vyletongue, Meshlok, Landslide, Gizlock). It stands down the moment the room
    // reads empty.
    out.push_back(EventBuilder(M::MAP_ID, M::EVENT_ROOM_AGGRO, "Clear the room (room-aggro pre-clear)")
                      .Conditional(&DcRoomAggroPreClearCondition)
                      .KillCreature(/*room trash*/ 0)
                      .Build());
}

// --- roster patch ------------------------------------------------------------
// Every anchor on the route's key (M::ORDER_*), never by DBC bit. The derived
// roster holds the eight encounter bosses at their spawns; Meshlok has no
// encounter row, so he is added. Rotgrip and Gizlock are re-added at S0's spots
// (the same as their moved spawns once the rev is in; pinned here so the anchor
// never follows a stale spawn row). Final order:
//   1 Noxxion | 2 Razorlash | 3 Vyletongue | 4 Meshlok | 5 Celebras |
//   6 Rotgrip | 7 Landslide | 8 Gizlock | 9 Theradras.
void RegisterMaraudonRoster(std::vector<BossRosterPatch>& t)
{
    using namespace DcRoster;
    namespace M = DcMaraudon;

    // MESHLOK, the rare. No slot and no encounter row (s7 #13 A), so his
    // encounterIndex is parked past bit 31 (MakeBoss leaves it 0 without a slot,
    // which is Noxxion's bit). Finished by the saved roll reading absent (the main
    // pair: the record reads "instanceData", the rare untested) or by the
    // instance's kill flag (the alt pair: "instanceDataAlt"), so an absent rare is
    // a finished anchor, never a stall, and a corpse that despawns never makes him
    // a target again. Not optionalByDesign (an optional anchor starts skipped and
    // the run would pass him when he is up).
    DungeonBossInfo meshlok = MakeBoss(M::NPC_MESHLOK, M::MAP_ID, "Meshlok the Harvester", M::MESHLOK_SPOT.x,
                                       M::MESHLOK_SPOT.y, M::MESHLOK_SPOT.z, /*completionFrom*/ 0, M::ORDER_MESHLOK);
    meshlok.encounterIndex = 64;
    meshlok.doneInstanceDataId = static_cast<int32>(M::DATA_MESHLOK_ROLL);
    meshlok.doneInstanceDataValue = M::RARE_ABSENT;
    meshlok.doneInstanceDataAltId = static_cast<int32>(M::DATA_MESHLOK_KILLED);
    meshlok.doneInstanceDataAltValue = 1;

    // ROTGRIP. Back in the clear (s7 #12 A): S0 moved him from the deep pool to the
    // shallows at the head of Pristine Waters (0.45 yd of water, floor all round).
    // Re-added with his own kill-bit 6 at that spot, first of Pristine.
    DungeonBossInfo rotgrip = MakeBossWithBit(M::NPC_ROTGRIP, M::MAP_ID, "Rotgrip", M::ROTGRIP_SPOT.x,
                                              M::ROTGRIP_SPOT.y, M::ROTGRIP_SPOT.z, M::SLOT_ROTGRIP,
                                              M::ORDER_ROTGRIP);

    // TINKERER GIZLOCK. S0 moved him to the ledge (ruling 6); kill-bit 5.
    DungeonBossInfo gizlock = MakeBossWithBit(M::NPC_GIZLOCK, M::MAP_ID, "Tinkerer Gizlock", M::GIZLOCK_SPOT.x,
                                              M::GIZLOCK_SPOT.y, M::GIZLOCK_SPOT.z, M::SLOT_GIZLOCK,
                                              M::ORDER_GIZLOCK);

    BossRosterPatch p;
    p.mapId = M::MAP_ID;
    p.reorder = {
        { M::NPC_NOXXION, M::ORDER_NOXXION },
        { M::NPC_RAZORLASH, M::ORDER_RAZORLASH },
        { M::NPC_VYLETONGUE, M::ORDER_VYLETONGUE },
        { M::NPC_CELEBRAS, M::ORDER_CELEBRAS },
        { M::NPC_LANDSLIDE, M::ORDER_LANDSLIDE },
        { M::NPC_THERADRAS, M::ORDER_THERADRAS },
    };
    // The re-anchored and the never-derived: one anchor each, whatever the database
    // listed.
    p.remove = { M::NPC_MESHLOK, M::NPC_ROTGRIP, M::NPC_GIZLOCK };
    p.add = { meshlok, rotgrip, gizlock };
    t.push_back(std::move(p));
}

// --- wing layout -------------------------------------------------------------
void RegisterMaraudonWings(std::unordered_map<uint32, DungeonWingLayout>& store)
{
    namespace M = DcMaraudon;

    // One connected interior queued as three Finder sections (no door or gate on
    // the map). The wing is chosen per RUN (WingSelect::Explicit, see DcRunWing):
    // the queue-fill latches the LFG dungeon's section (its normal or heroic
    // entry), a test row or `dc on <wing>` picks one by hand. Anything else runs
    // the whole dungeon, the default wing, which sits last so WingOf / WingName
    // still label each boss with its section. No wing region: every start reaches
    // every boss.
    //
    // Each section ends on its last boss (Razorlash, Celebras, Theradras: the
    // Finder credits, MaraudonRework.h kSectionEnd). The full clear has no terminal
    // boss: it is complete when its list is. The masks are the sections'
    // DungeonEncounter bits; the rare has none.
    store[M::MAP_ID] = {true, {
        {"Maraudon (Orange)", {
            M::NPC_NOXXION,
            M::NPC_RAZORLASH,
        }, "mara-orange", M::LFG_ORANGE, /*terminalBossEntry*/ M::NPC_RAZORLASH, M::ENCOUNTER_MASK_ORANGE,
           M::LFG_ORANGE_HEROIC},
        {"Maraudon (Purple)", {
            M::NPC_VYLETONGUE,
            M::NPC_MESHLOK,     // the rare: finished on the roll when absent
            M::NPC_CELEBRAS,
        }, "mara-purple", M::LFG_PURPLE, /*terminalBossEntry*/ M::NPC_CELEBRAS, M::ENCOUNTER_MASK_PURPLE,
           M::LFG_PURPLE_HEROIC},
        {"Maraudon (Pristine Waters)", {
            M::NPC_ROTGRIP,
            M::NPC_LANDSLIDE,
            M::NPC_GIZLOCK,
            M::NPC_THERADRAS,
        }, "mara-pw", M::LFG_PRISTINE, /*terminalBossEntry*/ M::NPC_THERADRAS, M::ENCOUNTER_MASK_PRISTINE,
           M::LFG_PRISTINE_HEROIC},
        {"Maraudon", {
            M::NPC_NOXXION,
            M::NPC_RAZORLASH,
            M::NPC_VYLETONGUE,
            M::NPC_MESHLOK,
            M::NPC_CELEBRAS,
            M::NPC_ROTGRIP,
            M::NPC_LANDSLIDE,
            M::NPC_GIZLOCK,
            M::NPC_THERADRAS,
        }, "maraudon"},
    }, WingSelect::Explicit, /*defaultWing*/ "maraudon"};
}
