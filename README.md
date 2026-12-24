# mod-dungeon-clear

Autonomous dungeon-clearing mode for **mod-playerbots** tank bots, packaged as a
drop-in AzerothCore module. A tank bot drives the party from boss to boss,
clearing trash, pathing the layout, pausing for loot, resting between fights, and
handling doors and scripted events along the way. You deal damage and let the
tank run the dungeon.

Routes are generated on the fly from the live navigation mesh, with no waypoints
or hardcoded paths, so the clear works in any instance — the hand-built data the
module does carry is for scripted events and known navmesh breaks, not for
routing. It runs against a **stock, unmodified mod-playerbots** checkout with no
playerbots source edits.

> ## Use the companion addon
>
> [**mod-dungeon-clear-addon**](https://github.com/jrad7/mod-dungeon-clear-addon)
> is the recommended way to drive a clear: a movable in-game panel with On, Off,
> Skip, and Pause buttons, a live status readout, a per-boss list, and a settings
> panel for live tuning. The `dc` chat keywords and `.dc` commands still work, but
> the addon is easier to use.

## What it does

While enabled, the tank bot handles a run end to end:

- **Routing** from boss to boss over the live navmesh, including long corridors,
  doors, and multi-wing maps.
- **Pulling trash** on the way to each boss, with selectable pull styles (see
  [Pull modes](#pull-modes)).
- **Scripted events** that gate progress in many classic and Burning Crusade
  dungeons: levers, altars, gongs, freed prisoners, escorts, wave set-pieces,
  and off-mesh drops (see [Scripted dungeon events](#scripted-dungeon-events)).
- **Looting** finished corpses, with a quality floor and skip logic so the party
  does not camp on corpses with nothing worth taking.
- **Resting** between fights, tracking playerbots' own eat and drink thresholds.
- **Party support**: followers stay with the tank, healers reposition to keep the
  tank in line of sight, and the group regroups after a fight pulls it apart.
- **Death recovery**: when a member dies and a living Priest, Paladin, Shaman, or
  Druid remains, the run holds while they resurrect the fallen and resumes once
  everyone is back up, instead of ending on the first death (`DungeonClear.PostCombatRez`).
  The run still ends on a full wipe, with no living resurrector, or on timeout.
  In `.dc test` runs a bot nobody raised for 30 seconds releases at the instance's
  checkpoint and walks back instead (`DungeonClear.ReleaseWalkBack`).

**Heroic difficulty** is supported: the tank pulls more carefully, several
settings carry their own heroic values, and a few events fire only on heroic.
See [Configuration](#configuration).

## Requirements

- **mod-playerbots** installed and enabled. This module is an extension of the
  playerbots AI engine. It subclasses playerbots' strategy, action, trigger, and
  value classes and links against them. It is not standalone.

## Install

1. Clone into `modules/mod-dungeon-clear/`.
2. Re-run CMake and rebuild the worldserver (`-DMODULES=static`).
3. Optionally copy `conf/mod_dungeon_clear.conf.dist` to
   `mod_dungeon_clear.conf`.

## Usage

Both input methods control the same behaviour and act on the group's **tank**
bot. They must come from a real player in the bot's group, and `.dc on` requires
being inside a dungeon. (`.dc spectate` is the exception — it acts on your own
session, so it needs no group.)

| Slash command | In-party chat keyword | What it does |
|---|---|---|
| `.dc on` | `dc on` / `dungeon clear on` | Start the clear. |
| `.dc off` | `dc off` / `dungeon clear off` | Stop and return bots to the player. |
| `.dc pause` | `dc pause` / `dungeon clear pause` | Soft-stop in place; resume with the same command. |
| `.dc skip` | `dc skip` | Skip the current objective if the tank is stalled. |
| `.dc pull` | `dc pull` / `dungeon clear pull` | Cycle the pull mode. |
| `.dc status` | `dc status` | Print the current run status. |
| `.dc bosses` | `dc bosses` | List the dungeon's bosses and kill state. |
| `.dc go <boss>` | | Route directly to a named boss. |
| `.dc config` | | Print the effective `DungeonClear.*` values for the current run, marking addon overrides and heroic defaults. |
| `.dc spectate` | | Toggle the free-fly spectator camera. `.dc spectate follow [name]` rides a bot instead. |

There is also `.dc test`, a GM-only automated test harness — see
[Automated test runs](#automated-test-runs), below.

Non-tank party bots follow the tank only while it has dungeon clear enabled, then
revert to the player automatically.

## Pull modes

How the tank takes trash packs on the way to each boss. Choose from the addon's
pull control or the `dc pull` toggle.

| Mode | Behaviour | Speed | Risk |
|---|---|---|---|
| **Dynamic** *(recommended)* | Decide per pack: Leeroy a lone pack, camp-pull a clustered or oversized one. | Middle | Middle |
| **Leeroy** | Walk straight into each pack and fight in place. | Fastest | Highest |
| **Advanced** | Pull every pack back to a held camp before fighting. | Slowest | Lowest |

**Dynamic suits most content.** It Leeroys easy packs at full speed and only pays
the careful camp-pull cost on dangerous ones, estimating how many mobs would
actually aggro and comparing that to a tunable ceiling
(`DungeonClear.PullDynamicMaxLeeroyMobs`). Use **Leeroy** in content you can
out-gear, or **Advanced** in harder content where every pull matters.

See the [Pull modes](https://github.com/jrad7/mod-dungeon-clear/wiki/Pull-Modes)
wiki page for how each mode works in detail and how to tune Dynamic.

## Scripted dungeon events

Many instances gate progress behind a scripted step the party must perform: pull
a lever, click a panel, ring a gong, free a prisoner, escort an NPC, survive a
wave set-piece, or cross a break in the navmesh. mod-dungeon-clear performs
these automatically as part of the normal boss route, with no player input.

Event support currently covers, in classic: Deadmines, Shadowfang Keep, Wailing
Caverns, Blackfathom Deeps, Uldaman, Sunken Temple, Razorfen Downs, Scarlet Monastery, Zul'Farrak,
Blackrock Depths, Upper Blackrock Spire, Scholomance, Stratholme, and Dire
Maul; and in Burning
Crusade: Hellfire Ramparts, Blood Furnace, Shattered Halls, Slave Pens,
Underbog, Steamvault, Sethekk Halls, Mechanar, Arcatraz, Black Morass, Old
Hillsbrad, and Magisters' Terrace; and in Wrath of the Lich King: Utgarde Keep,
the Nexus, Azjol-Nerub, Ahn'kahet, Drak'Tharon Keep, the Violet Hold, Gundrak,
Halls of Stone, Halls of Lightning, Utgarde Pinnacle, the Culling of Stratholme,
Trial of the Champion, Pit of Saron, and Halls of Reflection. Coverage continues
to expand. (Trial of the Champion's joust itself is fought by mod-playerbots'
`wotlk-toc` strategy; mod-dungeon-clear musters the mounted party and starts
each phase.)

Faction-specific events run only for the relevant side, and heroic-only events
never fire on a normal run. If an event cannot complete (for example, a scripted
NPC the party let die), the run either stalls for the player or skips the step,
depending on whether the step is required.

The full per-dungeon list is on the
[Scripted Dungeon Events](https://github.com/jrad7/mod-dungeon-clear/wiki/Scripted-Dungeon-Events)
wiki page.

## You cannot play *as* the tank with dungeon clear on

Dungeon clear drives the **tank bot's** AI, so the tank must be a bot. If you
personally control the tank, the AI and you fight over the same character. The
exception is **self-bot mode**: turn your own character into a self-bot
(`.playerbots bot self`) and let the AI drive. If you want hands on the keyboard,
play a follower instead.

## Configuration

All `DungeonClear.*` options live in `conf/mod_dungeon_clear.conf.dist`, and most
are overridable live, per run, from the companion addon's Settings panel. Common
ones: loot quality floor, rest health and mana targets, and the Dynamic pull
tuning. See the
[Configuration reference](https://github.com/jrad7/mod-dungeon-clear/wiki/Configuration)
wiki page.

Any setting can be given a **heroic-difficulty value** by appending `.Heroic` to
its name (`DungeonClear.PullDynamicMaxLeeroyMobs.Heroic = 2`), which applies
while the run is inside a dungeon at heroic difficulty. Several options ship
with a heroic default that differs from the normal one; the conf lists them, and
`.dc config` marks them with an `H`. Resolution order is per-run override →
`<key>.Heroic` → `<key>` → built-in default.

A few mod-playerbots ranges also affect runs (`LootDistance`, `ReactDistance`,
`SightDistance`, `FollowDistance`). The rest gate tracks playerbots' own eat and
drink thresholds automatically, so no playerbots config change is required.

## How it integrates

mod-playerbots exposes no extension API, so this module appends its context
factories into the engine's shared registries on the first world tick, and
registers a `.dc` command plus a login hook for the `dungeon clear` strategy. It
touches **no** playerbots file. Details:
[How it integrates](https://github.com/jrad7/mod-dungeon-clear/wiki/How-It-Integrates).

## Automated test runs

`.dc test` is a **GM-only** harness, not part of normal play. One command rolls
a random 5-bot party (tank, healer, three DPS on five different classes), levels
and gears it, sends it to a dungeon entrance and lets it clear the place on its
own. You stay out of the party and watch, or `.dc test watch` the camera along.
Every run records its seed, so a run that hits a bug can be replayed with the
exact same party, and `.dc test plan` runs the same dungeon N times to give you
a success *rate* rather than an anecdote. `.dc test plan start pool=a,b:heroic,…
total=0` runs a whole pool of dungeons until stopped — the Test Deck's
Continuous mode, which keeps every failure and its logs across restarts.

**[Test Runs](https://github.com/jrad7/mod-dungeon-clear/wiki/Test-Runs)** —
the full command reference, gear and party options, plans, watching, the
headless test-driver character, and where the results are written.

**[Test Deck](https://github.com/jrad7/mod-dungeon-clear/wiki/Test-Deck)** — the
web frontend for those runs, shipped in `testdeck/`. Log in with a game GM
account, pick a dungeon from a grid, and watch the party live; built to be
handed to testers without shell access.

### Zul'Gurub (the raid rework's acceptance runs)

Map 309 carries a raid test profile (`src/TestRun/DcRaidTestProfile.h`):

- `.dc test start zg [heroic] [size=N] [testhealth=N]` is the full clear (three hours);
  `zg-jeklik`, `zg-venoxis`, `zg-marli`, `zg-thekal`, `zg-arlokk`, `zg-mandokir`,
  `zg-gahzranka`, `zg-edge`, `zg-jindo` and `zg-hakkar` run one encounter each from its
  staging spot (45 minutes).
- `heroic` runs the raid heroic (raid difficulty 2), set on the group before entry.
- A run with no `size=` fields 20 bots: 2 tanks, 4 healers, 14 DPS (a healer per 5,
  2 tanks from 10 players, 3 from 30). Bots are geared to item level 66 (normal) or 76
  (heroic), epic, unless the run names its own `ilvl=` / `quality=`.
- Before each boss pull, the retry after a wipe included, the run arms the boss's test
  health scale through the instance: `testhealth=N` for every boss, else the
  `DungeonClear.TestRun.ZulGurub.TestHealth` table (`jeklik=45 venoxis=50 ...`), else
  full health.
- Gahz'ranka and the Edge of Madness are optional objectives: a run that focuses or
  reaches them summons them through the instance's summon path, flagged as a test, once
  their staging ground is cleared (Gahz'ranka's on the north bank of Hakkar's lake).
- Each boss's surroundings are cleared before its pull: Venoxis, Mar'li, Thekal,
  Jin'do and Hakkar (his deck only) through room-aggro rows that drag the nearest packs out; Jeklik's bowl, Arlokk's
  plaza (before the gong), Mandokir's plaza (before the Speaker, its north arc first so no
  walk between packs passes him) and the two summon spots through point clears in their
  start events.
- After the gong the raid holds on it until Arlokk has walked home (or pulls on arrival):
  her walk is not under evade, so DC never pulls her on the way.
- The run fails at the second wipe and passes 3 s after the last kill.
- A run whose budget would cross the daily 04:00 UTC reset (Saturday's is the weekly
  one) is refused.
- The run never touches the altars, so it never arms a hard mode.

### Molten Core (the raid rework's acceptance runs)

Map 409 carries the same raid test profile: size, comp, gear, test health, deferral, reset
rule and `skip=` work as in Zul'Gurub. What differs:

- `.dc test start mc [heroic] [size=N] [testhealth=N] [skip=boss,...] [brands=douse|keep|all]`
  is the full clear (three hours). `mc-lucifron`, `mc-magmadar`, `mc-gehennas`, `mc-garr`,
  `mc-shazzrah`, `mc-geddon`, `mc-sulfuron`, `mc-golemagg`, `mc-majordomo` and `mc-ragnaros`
  run one boss each (45 minutes); a wiped raid regroups where the row dropped it.
- The raid must be open to players (mod-content-gate): a closed map refuses the bots.
- Baron Geddon walks into Shazzrah's room after Shazzrah dies. The raid holds there until he
  has settled, then pulls him; `mc-geddon` runs both bosses.
- Majordomo exists only once the eight bosses before him are dead, and Ragnaros only after
  Majordomo. Until then they are held; if one of those bosses is given up they are blocked,
  and skipping one skips them too. `mc-majordomo` and `mc-ragnaros` write the earlier boss
  slots DONE instead of fighting them.
- Majordomo is never killed: the raid pulls one of his guards, and his slot ends the fight.
  The raid then walks to Ragnaros's pool, rests, and starts Ragnaros through his gossip.
- On heroic a dead boss's rune keeps burning. `brands=douse` (the default) douses every rune
  as soon as its boss is dead. `brands=keep` leaves five and douses Mohn and Blaz.
  `brands=all` douses none, which starts Ragnaros's hard mode (`mc-ragnaros heroic
  brands=all` is that fight alone). No bot walks to a rune: the run writes the instance, and
  only a test run does.
- `DungeonClear.TestRun.MoltenCore.TestHealth` is the health table. The next pull of any kind
  takes the scale, so trash is scaled too.

## License

AGPL-3.0-or-later (inherited from mod-playerbots). See `LICENSE`.
