# Oblivion UI handoff

The [M19 course](../OBLIVION-COMPATIBILITY-ROADMAP.md#m19---complete-oblivion-ui-and-new-game-experience)
starts at a fresh launch. Use the movie and title menus, create a character,
play through the prison and sewers, save outside, quit, restart and reload.
The [sewer regression](SEWER-REGRESSION.md) has separate checkpoint evidence
and [known gaps](SEWER-ESCAPE-HANDOFF.md). The continuous course remains open.

## Running and changing the menus

Launch OpenMW with the installed Oblivion Data directory and Oblivion.esm.
Leave the title enabled. The title's New action opens the race editor after
the intro. The command-line skip-menu path still supports the existing
scripted test starts. Tab opens the player menus. F1 through F4 select
stats, inventory, magic and map. J opens the journal. Hold a number from
1 to 8 in inventory or magic to assign a quick key.

The selected game session installs the menu factory, fonts and input
rules. Keep game-specific code in [the UI directory](../../games/oblivion/ui/).
The game supplies the XML, prefab programs, strings, fonts, images, models,
movies and records through its VFS. Reuse installed labels when the original
wording only exists in the executable. For example, the second quest
notification action uses the map's Set Marker label. Never commit extracted
assets, screenshots of the game, or private saves.

## Runtime evidence

Local captures below are stems under the ignored `build/uiwork/` directory.
The desktop runs used SDL X11 and Mesa software rendering on a private
display. Inputs used the actual widgets. Some checks loaded copied saves
or used a local instrumented executable to reach a specific item, quest,
service or cell. Such checks establish individual UI behavior only.

| Course | Reusable evidence | Observations |
| --- | --- | --- |
| Startup and return | `title25second`, `title25intro`, `title25race`, `title25female`, `title25tutor43`, `rig26stats`, `leave23retb` | Title, New, intro skip, named female Khajiit, tutorial, reload, rotated preview with tail, pause to title |
| Secondary screens | `credits18end43`, `content20horse`, `resaccept`, `ctrlpad2`, `deletedslot1` | Credits, installed content, resolution, bindings, save deletion |
| Travel and journal | `lscr16mages`, `weye16discovb`, `weye16reloaded2`, `quest24.log`, `title25long43`, `title25long1610`, `title25long169` | Loading, discovery, queued updates, tracking after F5/F9 and live resizing |
| HUD and player pages | `sgrestored2`, `perks2.jpg`, `wheelbound3`, `magic-hover`, `mapdetail1`, `levelresume1` | Enchanted combat, 84 mastery notices, quick keys, spell details, journal and level-up |
| Interaction | `speech22rumor2`, `pers2max`, `train5`, `merch3sold`, `paidall`, `lockopened`, `loot3caught`, `illustration4` | Subtitles, persuasion, training, trading, services, lockpicking, pickpocket detection and reading |
| Crafting | `alchbrew1.omwsave`, `spellnamed1`, `ember4.log`, `torchreturn3`, `sgremovedstats6`, `gear2final.log` | Brewing, spellmaking, altar and sigil enchantment, equip and attack effects across saves |

The `profile16btests` inventory check passed 3,464 component and 2,518
engine tests without skips at the installed-content checkpoint. The
`mw23/morrowind-menu.png` regression used the Morrowind game profile.
These are earlier checkpoints. Repeat both inventories and the isolation
check at integration.

## Remaining acceptance work

Exercise the defeat and recovery paths, then repeat the player-facing
course with a clean profile and recorded normal inputs. Keep controller
coverage separate from keyboard simulation. Track overflow and focus at
different resolutions and UI scales. Compare the rendered results against
the original game captures. Include the infrequent dialogs, gameplay
branches and Morrowind gameplay when reporting coverage. No individual
page check certifies every class, race, plugin, locale or input device.
