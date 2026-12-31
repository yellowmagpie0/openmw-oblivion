# OpenMW Oblivion

**Play the original *The Elder Scrolls IV: Oblivion* in OpenMW.**

OpenMW Oblivion is an open-source project that builds on OpenMW, the open-source
engine for *Morrowind*. It uses the files from your own *Oblivion* installation
to bring Cyrodiil's towns, dungeons, characters, and quests to life. The goal is
to make the original adventure feel at home in an open-source engine.

## What’s playable

Development builds have been played from the Imperial Prison through the end
of the main quest. The project is still in active development, and the
playthrough notes show which routes have been tested so far.

- **The main quest.** Escape the Imperial Sewers, close the gate at Kvatch,
  and fight alongside the defenders of Bruma. [Main quest playthrough](docs/oblivion/MAIN-QUEST-PLAYTHROUGH.md)
- **Guilds and the Arena.** Take contracts for the Dark Brotherhood, sneak
  through Thieves Guild jobs, rise through the Fighters and Mages Guilds, or
  fight your way to Arena Champion.
  [Dark Brotherhood](docs/oblivion/DARK-BROTHERHOOD-PLAYTHROUGH.md) ·
  [Thieves Guild](docs/oblivion/THIEVES-GUILD-PLAYTHROUGH.md) ·
  [Fighters Guild](docs/oblivion/FIGHTERS-GUILD-PLAYTHROUGH.md) ·
  [Mages Guild](docs/oblivion/MAGES-GUILD-PLAYTHROUGH.md) ·
  [Arena](docs/oblivion/ARENA-PLAYTHROUGH.md)
- **Expansions.** Step through the Strange Door into the Shivering Isles or
  seek out the Crusader’s relics in Knights of the Nine.
  [Shivering Isles](docs/oblivion/SHIVERING-ISLES-PLAYTHROUGH.md) ·
  [Knights of the Nine](docs/oblivion/KNIGHTS-OF-THE-NINE-PLAYTHROUGH.md)
- **Life between quests.** Make a spell at Frostcrag Spire, furnish a castle,
  or buy a home on the Imperial City Waterfront.
  [Frostcrag Spire](docs/oblivion/FROSTCRAG.md) ·
  [Battlehorn Castle](docs/oblivion/BATTLEHORN-CASTLE.md) ·
  [Waterfront home](docs/oblivion/WATERFRONT-HOUSE.md)

The linked playthroughs contain story spoilers.

## Try a development build

You’ll need an installed copy of the original *Oblivion*. The main test setup
uses the English Game of the Year edition with the official add-ons.

- **Linux.** Build the engine from source, then run
  `./scripts/run-oblivion.sh "/path/to/Oblivion/Data"` from this repository.
  The script opens a prison scene for a quick hands-on look.
  [Linux build setup](.codex/skills/openmw-build-test/references/build-config.md)
- **Windows.** The build guide includes a `Play` command with a tutorial start
  and several places to explore. [Windows build and play guide](docs/WINDOWS-NATIVE-DEVELOPMENT.md)

## Follow the project

You can follow work in progress in the
[development notes](docs/oblivion/POST-CAMPAIGN-HANDOFF.md) or browse the
[technical roadmap](docs/OBLIVION-COMPATIBILITY-ROADMAP.md). If you try a build
and run into trouble, include the quest or location and what you did just
before it happened in your [issue report](https://github.com/yellowmagpie0/openmw-oblivion/issues).

Thanks to the [OpenMW project](https://www.openmw.org/) and its contributors
for the engine this work builds on. OpenMW Oblivion is licensed under the
[GNU General Public License v3](LICENSE).
