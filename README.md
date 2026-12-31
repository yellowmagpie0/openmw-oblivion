# OpenMW Oblivion

**Play the original *The Elder Scrolls IV: Oblivion* in OpenMW.**

OpenMW Oblivion is a fork of OpenMW, the open-source engine for *Morrowind*, that adds
support for Oblivion content. It uses the files from your own *Oblivion* installation
to bring Cyrodiil's towns, dungeons, characters, and quests to life. The goal is to make
the entire game playable.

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

## Try a development build

You’ll need an installed copy of the original *Oblivion*. The main test setup
uses the English Game of the Year edition with the official add-ons.

- **Linux.** Build the engine from source, then run
  `./scripts/run-oblivion.sh "/path/to/Oblivion/Data"` from this repository.
  The script opens a prison scene for a quick hands-on look.
  [Linux build setup](.codex/skills/openmw-build-test/references/build-config.md)
- **Windows.** The build guide includes a `Play` command with a tutorial start
  and several places to explore. [Windows build and play guide](docs/WINDOWS-NATIVE-DEVELOPMENT.md)

## Is there a downloadable package I can just run without building myself?

No, but open a ticket if you're interested in that. However, since this is a project made by a random dude on the internet, it's probably not a good idea to download and run any binaries.

## Is this an Oblivion decomp?

No, all functionality is built on top of OpenMW's implementation and it tries to follow its patterns to implement functionality needed to run original Oblivion content. There is no guarantee or even attempt to fully and precisely recreate specific Oblivion functions. Some parts of the project, in particular combat mechanics, started by inspecting the original binary but have since diverged from that to improve cleanliness of the code.

## Will this be merged back into OpenMW?

Probably not? OpenMW is an elegant, well-architected engine, and this project focused on getting Oblivion playable without following OpenMW's policies, which would make contributing the changes back challenging.

## Acknowledgements

Thanks to the [OpenMW project](https://www.openmw.org/) and its contributors
for the engine this work builds on. OpenMW Oblivion is licensed under the
[GNU General Public License v3](LICENSE). This work would not be possible without
years of effort from the OpenMW team.

AI use: development of this project makes heavy use of various LLMs, and its development was used as a testbed for learning what these things can do. 
