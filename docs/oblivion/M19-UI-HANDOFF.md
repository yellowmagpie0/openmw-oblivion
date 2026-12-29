# Oblivion UI handoff

The [M19 course](../OBLIVION-COMPATIBILITY-ROADMAP.md#m19---complete-oblivion-ui-and-new-game-experience)
starts at a fresh launch. Use the movie and title menus, create a character,
play through the prison and sewers, save outside, quit, restart and reload.
The [sewer regression](SEWER-REGRESSION.md) has separate checkpoint evidence
and [known gaps](SEWER-ESCAPE-HANDOFF.md). The voiced New to Continue
course passed on pc68. See the [current checkpoint](#current-checkpoint)
for the menu results, visual differences and intermittent replay failures.

The [UI completion plan](M19-UI-COMPLETION-PLAN.md) lists the remaining
comparisons and tests by layout. Start by comparing the quick key wheel
with keyboard input in both games at 1280×720.

## Running and changing the menus

Launch OpenMW with the installed Oblivion Data directory and Oblivion.esm.
Leave the title enabled. The title's New action opens the race editor after
the intro. The command-line skip-menu path still supports the existing
scripted test starts. Tab opens the player menus. F1 through F4 select
stats, inventory, magic and map. J opens the journal. Hold a number from
1 to 8 in inventory or magic to assign a quick key. Shift-click either
map on open ground to place the saved blue waypoint. Shift-click again to
move it, leave it where it is or remove it. Escape opens Pause above
the question. Use Leave or the controller's B button to keep the pin.
Right-click is an additional shortcut. A destination on the province
map takes priority over Shift-click and opens the travel prompt. Choose
No to stay on the map. The question survives a trip to Pause.

Escape or controller Start opens Pause over the current player page,
shop, character choice or tutorial. Escape cancels an active text edit
first. Backspace or controller B backs out of a book, service or item
selector. Backspace also leaves a lock without an automatic attempt.
Delete removes an ingredient or effect. In a quantity selector
Backspace erases a typed digit first. Tab closes inventory and containers.

On the Active Effects tab, focus a row to inspect the contributions
to its total. If the popup shows a count at the bottom, click the
row or press Enter or controller A to read the next page. Activating
the last page returns to the beginning.

The console accepts a selected reference, a hexadecimal load-order ID
or an explicit subject. Try `prid 1fc43` in the first cell, then
`getav health`, `player.getav health` and `getstage MQ01`. Page Up and
Page Down scroll the output. A failed selection clears the target.
Use `getpcinfaction 24164` and `getamountsoldstolen` to check Thieves
Guild membership and gold fenced. The latter counts the price paid
for stolen goods, independently of how many items changed hands.

Oblivion saves its bindings in `input_oblivion_v3.xml`. Keys, Mouse and
Joystick mappings can be changed and reset separately. Existing
`input_v3.xml` and legacy `input_v2.xml` files belong to Morrowind. On
a controller, B opens the player menu. Use shoulders to cycle pages,
the D-pad to move between tabs and rows, and Y for hotkey assignment.
Use the right stick to pan a map and X to mark its center. Hold the
right stick button and move vertically to zoom. The keyboard equivalents
are minus and equals. Use the D-pad or Page Up and Page Down to browse
world destinations or local doors. Home recenters the view. On the other
three pages, drag or turn the right stick to rotate the character. Use
the wheel or vertical right stick to zoom. In the world,
use the D-pad for the eight hotkeys, both triggers for block and attack,
Y to jump, right shoulder to cast, and Back to wait.

In a naming dialog, press up or down to cycle the selected character.
Left and right select a character or move to the end to add another.
Y switches case. The left shoulder adds a space and the right shoulder
cycles through digits, punctuation and letters. X deletes the selection
or the previous character. A accepts, B cancels where allowed. The same
field accepts keyboard input. The controller alphabet is Latin A–Z.

Selecting a current quest opens Active Quest. Choose Map to show its
destination. Backspace or controller B returns to the selected row.
Select a completed quest to browse its history and use Back to return.
When the selected quest ends, Active Quest stays empty across a reload
until a new note arrives for an open quest or you select one yourself.

The expanded Oblivion.esm references resources in the installed Shivering
Isles archives. When the loader plugin is absent, these stock archives
supply missing resources at lower priority than the base archives. To
check this case, load the master alone and open A Door in Niben Bay.

The selected game session installs the menu factory, fonts and input
rules. Keep game-specific code in [the UI directory](../../games/oblivion/ui/).
The player menu owns the quest history for its GUI runtime. Its map page
renders the journal using the installed book. Test F9 after changing the
selected quest to verify that the restored runtime supplies both selection
and note dates. Morrowind uses its own journal window.
The game supplies the XML, prefab programs, strings, fonts, images, models,
movies and records through its VFS. Where a label exists only in the
original executable, use wording available in the data. The second quest
action combines book text and the tutorial's "active quest" phrase.
The title omits the executable's version. Keep extracted assets,
captures and private saves out of version control.

Hold Z or the left shoulder to grab a loose item. With Telekinesis active,
press Grab to acquire or release an object. Block pulls and Attack pushes.
Press both to let go. Saved position and spell duration survive a reload.
The held state is transient. Placement uses a floor ray and model bounds,
so settling and collisions can differ from the original rigid-body simulation.

Tap the sneak binding or click the left stick to enter and leave sneak.
The eye surrounds the crosshair. Approach an unaware person from behind
to pick a pocket. After detection the same person remembers the attempt
across saves. In a container, Tab or Space closes without taking the
contents. Shift+A or controller X takes everything.
You can put a weightless item such as a Poisoned Apple in a pocket.
Trying the same with an ordinary apple leaves the item selected after
the warning. As a vampire, activate a sleeping person to choose Feed
or Talk. Sneaking replaces Talk with Pickpocket. When a sneak attack
earns a bonus, look for the damage multiplier at the top left on impact.

Activate a horse to mount it. Use the view switch to see the rider or
the saddle. Normal dismount places the player to the horse's left when
space permits. Fast travel to a city can leave the horse at the city's
horse marker. Outdoor travel keeps both together. Save on Travel in
Gameplay controls this autosave separately.

An arrest greeting shows the bounty when the guard finishes speaking.
If you choose jail, activate the bed and choose Yes to serve the time.
Escape opens Pause without answering. After release the game lists
the lost points by skill in a single message.
To pick a lock manually, move between pins with Left and Right, press
Up and set the pin with Return at the click.

## Checking a build

Use the [build workflow](../../.codex/skills/openmw-build-test/SKILL.md).
Pair the executable with its built resources and set `OBLIVION_UI_DATA`
to the installed Data directory for archive-backed component tests.

* [Menu regression](../../scripts/oblivion_ui_regression.py) exercises New,
  title Options, Exit cancellation, Continue, all 20 tabs, resize,
  pointer focus, remapping, controller input
  and airborne refusal followed by cancelling a running wait. It checks
  the saved clock, HUD and page regions at 1280×720, 960×720 and
  1280×800 with 1.25 UI scaling. Use `--all-actions` for every optional
  interaction below. Choose the installed content separately. Add
  `--character-editor` to exercise both sexes of the ten playable races,
  descriptions, sliders, previews and undo at each size. Add
  `--save-actions` to create, overwrite, delete and load numbered slots
  in a disposable profile, checking the feedback and previews. Add
  `--item-actions` to check long apparel names, read a carried book,
  open repair and recharge, check protected quest items and the scripted
  Amulet of Kings prompt, and verify Pause and return to inventory.
  It also equips a bow and dagger with hotkeys, selects a power, checks
  the poison badge and opens the assignment wheel after quickload.
  With `--dlc-list` and Spell Tomes installed, it also declines a spell,
  learns it on the second attempt and checks the book after reload.
  Use `--magic-actions` to grant two powers and the Warrior ability to
  the prison character through the console. The replay casts both,
  quickloads with all seven effects live, opens the source popups,
  and waits for each set of HUD icons to disappear. A second run
  equips a ring, drinks two potions, eats an ingredient and casts a
  scroll. It checks stack counts, the shared HUD timer, the popup
  after each change and the separate saved applications. A third run
  eats five raw ingredients, uses the same stack twice, lowers Alchemy
  and checks the source popup and six saved timers after reloading.
  The two scripted food runs compare a blank effect, an immediate
  effect and a delayed ability, then follow Heart of Order through
  expiry and open Pause above a fatal Greenmote overdose. The drink
  scenarios also exercise both choices in A Venerable Vintage, check
  the Night-Eye tint through a reload and expiry, and compare potion
  limits in one visit with those after resuming play. The staff test
  depletes a Staff of Flame, holds Attack through the warning, uses a
  filled gem, checks the updated tooltip and fires again after F9.
* These optional runs start from private copies of the prison save.
  They use the console for setup and normal input for the transactions.
  `--service-actions` visits Rasheda for barter, repairs and training,
  then plays a persuasion round at Edgar's and buys a spell. Both
  stores are visited again after quickload. `--progression-actions`
  creates a custom class, reads a skill book, opens the controller
  perk panel and sleeps to level up. `--craft-actions` uses a Sigil
  Stone on worn clothing, edits a spell, mixes potions and enchants
  a weapon. `--exploration-actions` cancels a lock attempt, uses
  the Skeleton Key and checks the underwater meter off Weye. It also
  harvests Nirnroot, follows the quest notice to the journal and checks
  the active entry after quickload. The mounted runs open inventory
  and both maps, dismount after quickload, then reload the saddle save
  for city travel and a separate outdoor trip with Save on Travel.
* `--crime-actions` checks payment and resistance before following
  a separate arrest in Chorrol through the timed bounty, confiscation
  tutorial, bed choice and penalties. It reads the evidence chest and
  actor values in the admission and release saves and checks the
  equipment list after F9. With the Orrery installed, read Bothiel's
  letter, choose the second reply, press J and use Map. The saved
  locations of the five quest actors must survive release and reload.
  A separate copy of the admission save tests the cell door, including
  the tutorial and three manually set pins. Check the bounty, retained
  pick and lock state, then F9 and inspect the gate again.
* `--stealth-actions` uses the Chorrol guild at night. It follows two
  vampire dreams, pauses over the choice of action, opens a pocket,
  feeds and checks the restored powers. The second visit checks
  refused and successful placements and the contents after F9. Three
  fresh visits compare unarmed, dagger and bow attacks on the same
  sleeper, including the hit receipt and the bonus notice.
* Use `--dlc-list` to load the installed plugins listed in Data/DLCList.txt.
  The replay checks the saved file fingerprints. With add-ons, it also
  opens the save without them, compares the Xvfb clipboard to the saved
  file list in order and checks that cancellation preserves the save.
  This extra check needs Python's Tk bindings.
* [Layout coverage](../../scripts/oblivion_ui_coverage.py) reads the installed
  master list and checks visible menu receipts. Set
  `OPENMW_OBLIVION_UI_AUDIT=1` in manual runs. Look for clipped or overlapping
  text and missing images. Use `OPENMW_OBLIVION_UI_SAFE_ZONE=1` for the
  optional guide. The scaled logical canvas is 1024×640.
* [Title course](../../scripts/oblivion_ui_course.py) uses a read-only
  observer, keyboard, mouse and a process-local SDL controller. It starts
  from New, skips videos after playback starts and lowers difficulty
  through Gameplay. Add `--with-sound` to exercise voice and sound timing
  with the isolated OpenAL null device. It must quit in-game and restore
  the resulting exterior save from a fresh title. The driver checks
  delivered inputs, native save receipts and loaded state. Use
  `--prepare-only` to validate the recording without launching the game.
* [Earlier evidence](M19-UI-EVIDENCE.md) records the original comparisons,
  targeted service, character, combat and quest runs, Morrowind regression
  results and verified inventories. `audit436.json` observed all 51 installed
  names at each size. This counts distinct visible layouts. Test the
  individual states and actions separately.

Run from the repository root with a fresh output path for each invocation.
Both commands accept `--data`, `--openmw` and `--resources`.

```sh
python3 scripts/oblivion_ui_regression.py --all-actions --output build/ui-sweep
python3 scripts/oblivion_ui_regression.py --all-actions --dlc-list --output build/ui-addon-sweep
python3 scripts/oblivion_ui_course.py --with-sound --output build/ui-course
```

## Current checkpoint

The [frozen integration results](M19-UI-EVIDENCE.md#frozen-m19-integration)
cover pc68 (`d2a5d4bec9`) and the screenshot check in `4e3b2ac950`.
The voiced course passed on the third attempt with 7,237 actions from
New and 225 after a fresh launch. The first two attempts stopped in
combat. In one run the game kept treating the player as airborne.
In the other the zombie moved out of reach. Retain both failures for
the movement and combat work.

All 114 base visits and 120 visits with ten installed add-ons passed.
All 51 installed layouts appeared on each of the three canvases for
both lists. The audit reported no text overflow, overlap or missing
images. All five Morrowind recordings passed. Both C++ inventories
passed on the regular and sanitizer builds. The full Python suite
passed again after the screenshot check changed.

The visual comparison has original PC frames for 47 layouts. The
separate resolution list, controller mapping page, local downloads
list and safe-zone guide have OpenMW captures only. The wheel is
farther right in the controller capture. The illustrated controller
perk panel, focus styling, some controls wording and the extra Options
entry differ from the PC captures. The title omits the executable-only
version. Leave elemental weapon effects, enchanted ammunition and the
melee charge warning to the combat and magic milestones.

The merchant probes in the archive cover package transitions, visitor
access on older saves and Mercantile ranks 25, 50, 75 and 100. The
confirmed haggle position carries between item and spell shops across
reload within one session. Angalmo bought and resold the player's brew,
damaged enchanted weapon and constant-effect apparel across saves.
For fencing, meet Ongar in Olav's Tap and Tack at 19:00. His chest
is in a separate exterior cell. The development probes verified sale,
buyback on a fresh launch and the saved stack and gold totals. Long
apparel names fit the XML line limits at all three sizes. A staged
Shivering Isles visit verified the parent atlas, a saved waypoint and
travel to Bliss.
