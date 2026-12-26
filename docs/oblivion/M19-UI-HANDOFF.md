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
1 to 8 in inventory or magic to assign a quick key. Right-click either
map to place, move or remove the saved blue waypoint.

Oblivion saves its bindings in `input_oblivion_v3.xml`. Existing
`input_v3.xml` and legacy `input_v2.xml` files belong to Morrowind. On
a controller, B opens the player menu. Use shoulders to cycle pages,
the D-pad to move between tabs and rows, and Y for hotkey assignment.
Use the right stick to pan a map and X to mark its center. On the other
three pages, drag or turn the right stick to rotate the character. Use
the wheel or vertical right stick to zoom. In the world,
use the D-pad for the eight hotkeys, both triggers for block and attack,
Y to jump, right shoulder to cast, and Back to wait.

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
| Interaction | `speech22rumor2`, `pers2max`, `train5`, `merch3sold`, `trade37reject`, `trade37accept`, `paidall`, `lockopened`, `loot3caught`, `illustration4` | Subtitles, persuasion, training, trading including voiced refusal, services, lockpicking, pickpocket detection and reading |
| Controllers and maps | `pad30.log`, `map41reopen`, `map43rsa`, `lua44bgame.log`, `controls46lt`, `controls46rel` | Eight directions, saved waypoint, right-stick pan, Lua page visibility, tutorial prompt and both trigger releases during notifications |
| Recovery | `prompt27.log`, `defeat28.log`, `defeat28restored` | Instrumented defeat, save list, cancel to title and Continue |
| Crafting | `alchbrew1.omwsave`, `spellnamed1`, `ember4.log`, `torchreturn3`, `sgremovedstats6`, `gear2final.log` | Brewing, spellmaking, altar and sigil enchantment, equip and attack effects across saves |
| Saving and loading | `seq52b/bars.jpg`, `load53quick3`, `load53continue`, `seq56/after.jpg` | Save ribbon, installed loading art during validation, first destination frame and HUD |
| Magic and interaction | `key49used`, `cast51low`, `cast51restored3`, `ready64low`, `ready64up`, `ready64cost` | Key, Welkynd Stone, readied spell and displayed magicka requirement |
| Scrolls | `hot71b`, `flash71castb`, `scroll73saved4`, `flash75`, `chronicle75` | Inventory seeded with six real scrolls, quick key and reload, release without spending magicka, BOOK icons, ENIT costs and nine visible effects. Release still depends on gameplay support for the enchantment. |
| Sneaking | `proof75game.log`, `sneak75tip`, `sneak75dim`, `sneak75hit`, `sneak75exit` | Stage 82, hidden behind the cavern goblin, detected on attack, standing reticle |
| Menu presentation | `flash77`, `nohdr78flash`, `cal80pick`, `cal80after`, `z84far`, `z84stats`, `z84padnear`, `z84reopen` | Scene tint with postprocessing on and off, 23-hour wait past midnight, live equipment, wheel and stick zoom, rotation across pages and reset |
| Magic descriptions | `terms87flash`, `terms87stdlong`, `units88cham`, `units88chronicle`, `units88storm`, `units88game.log` | Installed units and effectiveness label, long nine-effect popup at 16:9 and 4:3, subsequent percent and area order checks at 16:9 |

Run `scripts/oblivion_ui_regression.py` with a matched executable and
resources. The `replay82` run with the incremental `inc82` build covered
New, Continue and focus in nine
fresh processes at 1280×720, 960×720 and 1280×800 with 1.25 UI scale.
It verified the saved character, tutorial, Wait, cancellation, scene
tint and the four player pages before preview zoom was added.
The subsequent screenshot comparison on those captures had zero mean
difference on all 12 sampled page regions. This ends in the prison. A
third launch visits all 20 player tabs on that save and exits with
the mouse and keyboard focused on a spell. The incremental `trace70` run
checked visible text bounds for the scaled profile. The `focus74` runs
passed the tab, tooltip, half-size window, restored window and exit checks
at all three settings. The earlier `crash62.log` records the teardown failure
that prompted this check.

Set `OBLIVION_UI_DATA` to the local Data directory to include BSA-backed
layout checks in `components-tests`. The `sanui45` ASan/UBSan component
run passed 3,465 tests with leak detection off, including the 63 nonempty
installed menu programs at three aspect ratios. Four more files contain
only comments. The `profile21tests` regular inventories passed 3,468
component and 2,525 engine tests without skips, before the latest
casting hints and teardown changes. Morrowind title, Balmora boot, save
and reload, magic, seeded rest and wait passed with `pc25` at `mw25*`.
That base-master-only fixture logged missing snow and blizzard meshes.

For an isolated SDL replay on a host with no physical gamepads, use
`"virtual_gamepad": "sdl"` with offscreen or private Xvfb input. It
attaches a process-local SDL game controller and records input receipts
after the native events drain. Boolean true still uses Linux uinput.

### Magic unit evidence

The local `magic87pe.json`, `units88.py` and `units88.log` cover 16 cases
from the 1.2.0416 formatter at 0x413d41 through 0x413f90. The EXE SHA-256
was `a8f313845c1545e9a60e1e995961eef4c033115da9443f6d756341df3c2b7dc6`
and the ESM SHA-256 was `a26e21ea8c3041f8737ffb3a266129dedb7f8a88590625ecfecd5eb7f66b4a70`.
The probe supplied raw MGEF flags, magnitude 25, target area 15 and
duration 3. It intercepted the setting pointer, area and duration reads,
format arguments and string append. It skipped range formatting. The
observed precedence was percent, level (default multiplier 0.25), distance,
then points. Area preceded duration. See the
[editable unit cases](../../apps/components_tests/resource/testoblivionui.cpp).
This checks branch selection on supplied flags. The installed menus supply
the wording. Casting eligibility and effect application have separate checks.

## Remaining acceptance work

Continue through the sewers. The `escape52` title start and the resumed
`escape55`, `escape60`, `escape62`, `escape63`, `escape66`, `escape79` and
`escape85` runs reached the Imperial Subterrane. These used normal
controls, extra live inputs and copied quicksaves between attempts.
Reuse `ready49.omwsave` just inside the door.
The runs include death and Continue, looting, equipping, potion use,
low health, fatigue and magicka prompts and refused and successful waits.
Track overflow and focus at
different resolutions and UI scales. Compare the rendered results against
the original game captures. Include the infrequent dialogs, gameplay
branches and Morrowind gameplay. Repeat both inventories at integration.
No individual page check certifies every class, race, plugin, locale or input device.
