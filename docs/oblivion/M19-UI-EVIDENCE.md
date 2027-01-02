# Oblivion UI evidence archive

The [current handoff](M19-UI-HANDOFF.md) tracks outstanding acceptance
work. These checks were collected across several builds. Reuse a result
only for the behavior, executable and input state it exercised.

## Frozen M19 integration

The UI revision under test is `d2a5d4bec9` (pc68). The executable SHA-256
is `94a0398bf1f050edb440f414e81b603f806cecee90df8d6edf91fe62d8a4f601`.
The following paths are relative to the private `build/uiwork` directory.
The game files, saves and captures stay out of version control.

### Regression checks

* `broad1705`, `saneng1709`, `sanct1709` and `pysuite1705` recorded
  the same revision and source fingerprint (`e03f30c076ad` prefix)
  before and after each run. Both regular and ASan/UBSan builds matched
  the entire inventories of 3,583 component and 2,633 engine tests.
  No tests failed or skipped. The engine sanitizer run enabled leak
  detection. The component sanitizer workflow disables it. Both used
  the installed Oblivion data.
* The initial sanitizer rebuild stopped when the cached MyGUI
  headers disappeared. The retry used the local 3.4.3 archive after
  checking its SHA-512 and applying the project's patch. Both loaded
  MyGUI libraries retained the SHA-256 hashes in `gui1709.before`.
  The Python suite passed 1,170 tests. The separate boundary check
  in `boundary1705` passed 13.
* The 960×720 base replay initially stopped after quickload in
  `hotkeys`. The bow moved behind the translucent corners of the spell
  frame. The correct power still appeared on the HUD and wheel, and
  the saved KEYS record identified 047adf. In `4e3b2ac950` the
  screenshot test compares the emblem inside the ring. Its difference
  on the same captures fell from 6.60 to 0.91 at the unchanged limit
  of 5. Substituting the earlier healing icon scored 70.21. The check
  accepted the correct icon and rejected the substitution on each of
  seven recordings. The add-on run, already running the original
  driver, stopped at the same check. Its difference fell from 6.77
  to 0.93. All 104 menu regression tests and the full 1,170 Python
  tests passed again (`py1711unit` and `pysuite1711`).
* `mwtests1708` passed all 79 actions in five Morrowind recordings on
  pc68 with Tribunal and Bloodmoon. All five logs selected Morrowind
  and none reported TES4 UI. Checked the title, HUD after quickload,
  casting, rest dialog and waiting in the captured frames.

### Menu and title replays

* Both `--all-actions` runs used pc68 and its matching resources.
  The initial reports (`initial1711.json`, `initialdlc1715.json`)
  retain the two screenshot test failures. On resuming,
  `replay1711` and `dlc1715` compared the manifests byte for byte,
  verified each successful process report and repeated the inspections
  on the existing screenshots and saves.
  This reused 43 base and 45 add-on visits. The remaining visits
  ran normally. No input steps or save checks were removed.
* `replay1705` passed 114 visits with 17,976 actions and 2,393
  screenshots using Oblivion.esm. `dlc1705` passed 120 visits
  with 18,465 actions and 2,456 screenshots using all ten installed
  add-ons from `DLCList.txt`. Each profile covered 38 base scenarios.
  The add-on run also checked spell tomes and missing plugins.
* The audits in `replay1705-audit.json` and `dlc1705-audit.json`
  used only the respective process logs. Each list showed all 51
  installed layouts at 1280×720, 960×720 and 1024×640 (1280×800 at
  1.25 scale) without reported overflow, overlap or missing images.
  The inventory includes the reticle. The temporary half-size windows
  used for resize checks are outside these totals. The compared
  regions of Stats, Inventory, Magic and Journal recorded zero
  difference across reloads for all six combinations.
* In `dlc1705/wide/harvest`, check `picked`, `current`, `active` and
  `restored`. The Nirnroot notice led to Seeking Your Roots at the top
  of Current Quests, followed by Tutorial. The first row used to be
  blank with Knights enabled. The selection opened Active Quest and
  survived F9. The missing-plugin test compared the copied list with
  the ten saved filenames in order and verified the quicksave hash
  after cancellation.
* The sound-enabled title course used keyboard, mouse and a process-local
  SDL controller. A read-only observer guided the inputs. The course did
  not use console commands. Audio ran through OpenAL's null device.
  The manifest hash starts with `39c83f2f6a98` in all three attempts.
* `escape1705` stopped in segment 16. The player remained in one
  position, attacks were rejected as airborne and the player died.
  In `escape1712` the zombie moved out of melee range in segment 11
  and the attack loop reached its limit. Keep both as intermittent
  movement and combat failures. Neither run reached the exterior.
* `escape1713` passed all 67 segments from New through save and quit
  with 7,237 actions. A fresh process passed 225 actions from Continue.
  The two processes produced 192 and 40 screenshots. The first log
  recorded 167 voice playback events. Both sessions quit in-game with zero
  text or image diagnostics. Reviewed the Emperor's dialogue, birthsign,
  class confirmation, subtitles, Deliver the Amulet notices, sewer exit
  choices, tutorial completion, exterior HUD and return to the title.
* Continue loaded the exterior quicksave exactly once. The saved and
  restored character, appearance, cell and three quest stages matched.
  The only load adjustments were 270 consumed deferred door lock flags.
  Lock values and levels matched. The local map had 4,298 outline
  pixels and the blue waypoint count went from 0 to 139 and back to 0.
  Checked the Sewers door label, Anvil Castle Gate, pause over the
  travel prompt and cancellation.

### Visual comparison

* Reviewed the same 66 representative views for each of the three
  base profiles in `visual1705/replay1705`. Each `index.json` maps the
  pc68 screenshots to all 51 layouts in the installed master. The
  original 1280×720 reference set was reused across profiles. In each
  set of 62 paired views covering 47 layouts, 17 use the original
  capture cropped to remove the 24-pixel bands above and below it.
  Another 45 use 640×360 copies of the original frames retained in
  earlier comparisons after the full-size files were removed. The index marks
  these with `retained_reference`. The separate resolution list,
  controller mappings, downloads list and optional safe-zone guide
  have OpenMW frames only.
* Compare the empty and populated titles in `native736/fresh` and
  `native1529/title` with `replay1705/wide/new/title` and
  `replay1705/wide/continue/title-continue`. The logo, borders and
  command row follow the original composition. New leads the empty
  menu. Continue appears with a save. The moving atlas advances
  independently. The original executable's version is absent from
  the data and omitted. The OpenMW Options page adds Downloaded
  Content for installed add-ons. The list distinguishes enabled and
  disabled plugins.
* `native1706` used a disposable prefix, a copy of the save, an
  isolated display and loopback only. The game and wrapper both exited
  with status zero and all four baseline checks passed. Click and
  Return kept the resolution row selected on Video with the widescreen
  legend (`enterresolution`). OpenMW also opens the installed resolution
  list. In `wheel`, holding 1 displayed eight slots and releasing it
  closed the wheel. At 1280×720 its center was near x=755. The OpenMW
  controller wheel is near x=1070 (`replay1705/wide/controller/wheel`).
  The two captures use different input devices.
* The first tutorial message shows the same quest icon, date, movement
  instructions and Continue action. The jail example shows Quest added
  in the original and Quest updated in the replay, where the tutorial
  had already started. Controls show Keys in place of Keyboard. The
  illustrated controller perk panel differs from the original PC
  text prompt in `native675/apprentice`. Lighting, faces, focus marks,
  selected entries and item lists also vary between the two games.
* In the 4:3 and scaled frames the selected staff value stayed visible
  alongside the recharge tooltip. The controller wheel, skill popup,
  spell editor, lock instructions and quantity selector stayed on
  screen. The three loading captures came from the New runs in
  `slides1705/replay1705`. Their backgrounds and tips vary by load.
  The comparisons check the displayed composition. Different scenes,
  inputs and selected records limit the conclusions about parity.

### Equipment and notice checks

* At `37ce1c7d89` (pc67), `broad1650` matched 3,582 component tests
  and 2,633 engine tests without failures or skips. The new test for
  external morph playback and clone isolation passed alongside the
  existing sequence coordinate test in `morph1684`.
* Compare the original `native1685/firstdraw` with
  `r1686/standard/gear/25231-level-draw` and the corresponding
  `-shot` frame. The equipped bow follows the installed KF weights
  through draw and recoil. Changing weapons removed the string and
  arrow. The same test fired five shots at several pitches and in
  both views, leaving twelve arrows from seventeen.
* In `r1690`, the held arrow started behind the surface under the
  crosshair and hit the bed (01c76a). In `r1698`, the first-person
  shot from the eye hit Angalmo (023508). Damage rose from 2.12087 to
  4.24175. The pc68 wide base replay recorded 2.09425 before the
  bonus and 4.18851 on impact. The outlined notice appeared after
  impact. The driver also checks the fists, blade and ready bow in
  the crouched pose and clearance around the eye at full draw.

### Outside this pass

The isolated observations in `native1685` also cover enchantment
charge. Frostwyrm began at 500 and 21 uses, showed 477 and 20 uses
after a shot, then retained 17 and zero uses. Firing the depleted
bow gave no warning. A depleted axe warned on the first contact and
stayed quiet on the following swing. Separate development probes
exposed limitations in elemental bow and area strike delivery. Leave
those effects, enchanted ammunition and the melee warning to the
combat and magic work. Experiments in the private build directory are
excluded from pc68. The independently tested staff warning and recharge
remain part of the UI course.

## Weapon HUD and equipment

* In `native1622` three loads of the same original game save at
  Chorrol Mages Guild tested an attack on sleeping Angalmo (023508).
  At Sneak 5 the dagger and bare hands showed 4× damage and the bow
  showed 2×. The English master lacks the start setting for this
  message. The fallback combines the installed sneak attack phrase,
  the menu preposition and the damage suffix. In `r1644` the arrow
  hit changed damage from 2.12087 to 4.24175 before the bounty of 40.
  Outlined notice coverage went from zero to 0.077 (wide bow), 0.090
  (`r1647`, 4:3 bow), 0.063 (`r1648`, scaled dagger) and 0.071
  (`r1646`, wide fists with ten add-ons). The previous color-only
  check included candlelight on the wall.
* In `native1649` setting the victim's ResistNormalWeapons to 100
  produced the no-effect notice, 76 remaining health and a 40 bounty.
  `r1653` and `r1654` checked the notice on arrow and melee hits with
  zero damage. `focused1652` passed 507 engine tests.
* `r1639` lost the weapon on crouch. In `r1641` the hand and dagger
  stayed visible. `r1656` checked the staff and hammer in both stances.
  Compare `native1649` standing and crouched bow shots with `r1667`
  wide and `r1669` at 4:3. The grip now stays in the left hand,
  vertical at standing draw and horizontal at crouching draw. The
  reticle stays clear even at high and low aim. Switching back to a
  dagger removed the bow. These shots still show a straight string.
* `native1658` used the Staff of Flame (01cecc). The eighth attempt
  warned about insufficient charge. A Petty Soul Gem (0382d1) added
  150, changing the tooltip from 59/500 and zero uses to 209/500
  and three uses. No gem removal banner appeared. An empty bow in
  the same comparison had no warning. In the development run `r1663`
  the warning cleared while Attack stayed down and the saved staff
  had 209 charge. The first shot after F9 left 146. The scaled run
  `r1668` also passed the seven-shot sequence. Both showed a second
  removal notice before the inventory fix.
* `r1672` wide, `r1673` at 4:3 and `r1675` scaled each reached 146
  after F9 with zero notice ink on return from recharge. The initial
  4:3 run missed the fourth cast with a 320 ms press. Replays now
  hold through the wind-up. Before moving the popup, selecting the
  only row obscured 59/500 at 4:3. The column difference between
  `soul` and `selected` dropped from 20.89 in `r1673` to 0 in
  `r1678`. The popup itself still gave 74.58.

## Quest selection, horse travel and lock controls

* `replay1480` on pc65 passed 12,939 actions. In the 69 logs
  `check1620.json` counted all 51 layouts at each of 1280×720,
  960×720 and 1024×640 with zero layout diagnostics. This is the
  base content list, before the additions to riding and stealth.
* On pc66 `escape1530b` passed 7,237 actions with sound from New
  through the 67th segment and the exterior save. Continue passed
  225 actions on a fresh launch, including marker and travel prompts.
  The initial run stopped during memory pressure on segment 13.
  In the add-on menu run `dlc1530b`, Knights started Pilgrimage
  without a journal note. Its future targets created a blank first
  row. After excluding such stages, `r1631` used a private copy of
  that run's wide prison save to harvest Nirnroot. Seeking Your Roots
  was the first row, opened Active Quest, survived Back and remained
  active after F9. `focused1632` passed 506 engine tests.
* The first scaled mounted replay `r1595` captured a loading tip on
  F9. The driver now waits for the mane. In `r1597` at 960×720
  the mean difference from the saddle region was 6.49 after reload
  and 46.52 on foot. `r1601` and `r1604` used the scaled mounted
  save from `r1595` with all ten add-ons. Castle Skingrad placed the
  player at 098352 and the horse at 0545d4. Grateful Pass Stables
  kept the player mounted at 09de88. In `r1636` the Gameplay switch
  enabled Save on Travel alone and the trip wrote both an autosave
  and a reloadable quicksave. The notice covered both text regions
  at the castle (0.106 and 0.104) and only the first at the stables
  (0.110 and 0). The data supplies “Your horse is outside the city
  gate.” The original sentence also contains “stabled”.
* In `native1622`, dismount at a heading of 25.67° moved the player
  69 units left of the horse. The earlier implementation left the
  horse directly in the crosshair. In `r1633`, the saved difference
  projected to 68.999 units left and 0.001 forward. Both subjects
  remained separate after F9.
* `r1612` checked that the request behind the first quest caused
  only one autosave notice. The ink fractions on the quest, Pause,
  resumed quest and HUD frames were 0.110, 0, 0 and 0. `r1607`
  checked Pause over lethal Greenmote against `native1241`. Return
  was unavailable and Load selected Yes without a second warning.
* Compare `r1614/wide/gear/lock` with `native536/lock`. With the
  keeper over the bolt and the pick inside the slot, moving the
  ordinary pick and switching to the Skeleton Key changed the tip
  region by 25.38 and 13.31. The same replay measured the air bar
  at 170 and 164 pixels underwater and zero after surfacing.

## Crime, vampire choices and mounted views

* The pc66 executable was built from `1e54ba3fe3`. After the test-only
  update in `3bd9a34721`, `broad1530b`, `saneng1530` and `sanct1530`
  matched all 2,627 engine and 3,581 component tests, with zero
  skips and zero failures in both regular and ASan/UBSan runs.
  `py1530` passed 1,153 tests, the boundary check passed 13 and
  `mwtests1530` passed all five Morrowind recordings. The first
  sanitizer build ran out of memory. The successful run isolated the
  large engine test compilation. These totals precede the work below.
* Compare the empty title in `native736/fresh` with
  `replay1530/wide/new/title` and the populated title in
  `native1529/title` with `replay1530/wide/continue/title-continue`.
  New leads the empty menu and Continue leads the populated one.
  The moving atlas differs by frame. The original version number
  is absent from the game data. The first pc66 add-on run saw the
  quest lesson before the bow was selected. In the revised base replay
  the lesson appeared before inventory and the hotkeys course passed.
* In the original `native1547` run, the same sleeping guild member
  offered Feed with either Talk or Pickpocket. Escape opened Pause.
  `native1560` showed the tinted pocket, a refusal for an ordinary
  apple and no separate item banner for the successful placement.
  Development run `r1569` checked the warning, Pause and reload of
  the Poisoned Apple in the recipient's pocket at 1280×720. On the
  same 1567 build `r1568` passed the two choices with all ten add-ons
  at 1.25 scaling. In `r1581` on build 1578 the installed bed-right
  track bound 73 controllers, the quest displayed one response, the
  player returned to first person and the save contained one feeding.
  The player approached from the foot of the bed in that capture.
* In `r1580` the 1578 development build opened the door in an
  independent copy of `r1504`'s admission save. The first two pin
  regions changed by 30.69 and 31.37 at 960×720. The third set opened
  the lock. After quickload the gate was unlocked, the bounty was 50
  and one pick remained. The sentence and confiscated property remained
  separate from the release course.
* `native1547/ownedride` and `native1560/orientationride` face along
  the mount. In `r1561` a side approach turned from 270° to the
  horse's 45° heading. The saved rider was 48 units above the horse.
  `native1560` stayed mounted at Grateful Pass Stables and at Kvatch.
  Anvil Lighthouse sent the horse to Anvil's horse marker. In the
  development run `r1585`, travel to Castle Skingrad left the horse
  at the installed Skingrad horse marker and the player at the castle.
  Two mid-load captures failed the image entropy check. The F9 frame
  also revealed a lingering autosave notice. The 505 focused tests in
  `focused1586b` include nearest enabled marker and atlas selection.

## Guard dialogue, quest markers and saves

* On pc65 (`f85a9c79ab`) the ASan and UBSan suites `sanct1480` and
  `saneng1480` matched all 3,581 component and 2,624 engine tests.
  There were no failures or skips. On pc64 the base run `replay1370`
  passed 51 launches and 9,600 actions. Its layout audit
  `check1517.json` found the same 37 of 51 layouts as the add-on
  run on all three canvases, with zero layout diagnostics. Both
  runs predate the specialist courses in the expanded suite.
* In the isolated original game `native736/fresh` and in
  `dlc1480/wide/new/title`, New is the first of five commands
  when the profile has no saves. The second page of the local
  map covers part of the character in both `native480/local480`
  and `dlc1480/wide/continue/map`.
* In the scaled development run `r1507` on the 1506 build with all
  ten add-ons, the prison tutorial was followed by Repairing the
  Orrery. Selecting the second reply opened the way to the dated
  journal entry and Map showed the green pointer above Camp Ales.
  The admission save included Bothiel's letter, both journal dates,
  the active quest and five enabled bandits in five Tamriel cells.
  On the same build `r1518` restored the five locations and the
  active quest on release after 48.08 hours, returned all property
  and displayed the losses of Armorer and Alteration together.
  The earlier cell loader warned about dropping 24 movement tags
  across both loads before the native state restored the positions.
* On the 1506 build `r1511` paid 250 of 900 gold and retained
  five lockpicks. The next demand for 1,200 offered two responses.
  Resist Arrest began combat and Escape opened Pause. The guard
  had turned sideways for the first demand. In `r1515` on the 1513
  build both guards faced the player. The second guard on patrol
  reached the player first and attacked after resistance. The original
  replay timed out waiting for the first guard's ID.
* On the same 1513 build, `r1525` returned to the Great Hall before
  incurring the second fine. Three responses became two. Guard
  028c83 issued the demand and began combat. The replay now checks
  that the attacker made the demand, allowing a change of patrol.
* On the 1521 build the scaled `r1523` run restored the add-on
  admission save from `r1507`. Hand to Hand and Heavy Armor lost
  one point each in the 48.08 hours between saves. After F9, Map
  showed the pointer above Camp Ales (85 qualifying pixels and
  none on the journal page). Neither load dropped a movement tag.
  The focused engine suite `focused1522` passed 462 tests including
  an unvisited original cell and shifted content indices.
* The pc65 `dlc1480` sweep stopped in the wide spell shop replay.
  The persuasion lesson triggered an additional quest. Its letter
  occupied the screen when the replay tried to save. On the 1521
  build with the same ten add-ons, `r1532` read the letter, saved,
  reloaded and checked the spell list after a 311-gold purchase.
  `r1533` received the letter after brewing three potions and
  continued through enchanting. The weapon row was unchanged after
  reload. In both runs all five PositionWorld commands ran.
* The six-command title and Continue confirmation in the original
  game (`native1529/title`, `confirm`) and pc65 (`dlc1480/wide/continue`)
  have the same command order, logo placement and map borders.
  The video is at different times and keyboard focus outlines the
  selected button in the replay. The executable's version in the
  lower left is absent in the data-driven menu.

## Quest offers, assignment wheel and crime prompts

* On pc65 (`f85a9c79ab`), `broad1480` verified the full list of
  3,581 component and 2,624 engine tests with no failures or skips.
  `mwtests1480` passed five Morrowind recordings. `py1480` passed
  1,138 script tests and `boundary1480` passed 13 boundary checks.
  The following development runs used separate binaries.
* `r1485` on the 1471 build matched the dated Seeking Your Roots entry
  across F9. The saved Nirnroot, harvested plant, active selection
  and statistic all agreed. On that build `r1486` and `r1487` checked
  the poison question and tutorial, both weapons, a power and the saved
  assignments. With scaling and all ten add-ons the bow's HUD badge
  had 132 matching pixels before and after reload and the dagger had zero.
* In isolated original-game runs `native1488` and `native1498`, a
  guard in Castle Chorrol offered jail, resistance and payment. Without
  enough gold the third option disappeared. In `native1498` paying
  250 left 650 gold and zero bounty. On the jail route, Escape showed
  Pause above the bed question and above the penalty notice. A single
  OK dismissed losses to one, two or four skills. The originals
  exited normally and all four baseline hashes matched after each run.
* In `r1491` the bounty expired during speech. In `r1495` on the
  1492 build it reached the choices but remained visible too long.
  `native1498/bounty7` and `bounty8` show the text after speech.
  Skipping the reply gave a shorter wait to reach the choices. Samples
  from `short2` to `short7` retained it from 0.49 to 2.98 seconds
  after skipping and `short8` at 3.47 seconds had none. Tests with
  the installed Message commands for the lever, bounty, door and
  Arrow of Extrication showed similar times despite the different
  trailing numbers in the scripts.
* In `r1497` on the 1490 build, No left the sentence pending. Yes
  advanced the clock by two days. One message listed Blunt and Hand to
  Hand. Each base value fell by one. The evidence chest emptied, five
  picks and 900 gold returned and the save was outside Castle Chorrol.
  The first capture caught loading. The resumed frame showed both
  lines. Escape over the bed question still cancelled at this point.
* `r1502` on the 1501 build resumed both dialogs, cancelled and
  reactivated the bed, then showed both losses on the first capture.
  Block and Hand to Hand each fell by one. The stats page showed
  two days jailed and a largest bounty of 250. Admission and release
  saves were 48.094 game hours apart. The inventory matched after
  F9. In `r1504` on the 1503 build, the guard's choices kept the
  message for both early captures and cleared it by the deadline.
  The bounty region differed by 28.32 in both comparisons against
  the later frame.
* The pc64 add-on sweep `dlc1370` passed all 57 launches and 9,948
  actions. `check1510.json` counted 37 of 51 layouts at each size
  with zero layout diagnostics. This run predates the additional
  character progression, crafting, persuasion and exploration tests.

## Title Options, confirmation size and menu transactions

* On pc64 (`4edb75d9a6`), `sanct1370` and `saneng1370` matched all
  3,580 component and 2,620 engine tests with no failures or skips.
  The following development runs used separate incremental binaries
  and the installed data in private profiles.
* In `native441/options443` and `native471/options471` the logo and
  title buttons remain visible behind Options. Load and Credits use
  the moving map alone. On the 1469 build, `r1470` checked the
  restored title, a click through to the area behind Options that
  must leave it open, Gameplay, Credits and Continue. The Continue
  frame measured 178 pixels vertically versus 201 in `native441/cont443`.
  On the 1471 build, `r1473` at 960×720 measured 200 pixels and
  `r1474` at 1280×800 checked the title again, including Exit and
  Cancel. All 18 installed menu tests passed in `tile1472`.
* On the 1439 build, `r1455` restored the class and the level-two
  character with identical stats regions. `r1454` bought 120 arrows
  and trained five times, leaving 4,410 gold. `r1453` attempted to
  walk too close to Edgar across his counter. After adjusting the
  observer, `r1468` completed all four persuasion actions, cancelled
  the first offer and bought one spell for 311 gold. The saved
  balance, ownership and remaining offers matched on the return visit.
  `r1465` and `r1459` checked the worn Fire Shield item, a 21-gold
  spell, Pause and the spellbook after reload, the latter with all
  ten add-ons and UI scaling.
* On the 1471 build, `r1477` compared different inventory tabs
  before and after reload. After accounting for the remembered
  Potions tab and the fresh All tab, `r1482` matched the weapon
  row across reload. Three brews, the ingredient debits, the
  enchanted dagger, charge 150, use cost 3 and price 30 all
  matched the saved records and the transaction log.
* `r1467` harvested a Nirnroot and saved Seeking Your Roots at
  stage 10 as the active quest. The save recorded the date,
  harvested plant, one ingredient and one statistics increment.
  Several captures preceded the expected visible frame. In `r1457`
  the original dive point was below the terrain. `r1476` on the
  1469 build opened the guild chest after cancelling an initial
  attempt and checked the saved picks and chest. In open water off
  Weye the rimmed gauge measured 170, 164 and zero filled columns
  on entry, underwater and after surfacing.

## Voiced course, quest equipment and simultaneous effects

* `escape1358/verification.json` passed on pc63 (`21863c5c09`, executable
  SHA-256 beginning `61a0c33e7b49200a`). The input route with shorter
  strides completed 7,237 actions in 67 segments with sound. Continue
  completed 182 actions in a new process with the same appearance digest.
  Earlier attempts and the separate exterior checks are recorded below.
* The same binary passed `replay1290` (45 scenarios, 8,955 actions)
  and `dlc1290` (51 scenarios, 9,303 actions, ten plugins). Each
  exercised 37 layouts. `check1407.json` and `check1419.json` also
  include three earlier runs each from `r1111` and `r1112`. Both
  combined sets show all 51 layouts at every size with no diagnostics.
* On pc64 (`4edb75d9a6`), `broad1370` matched the full inventories of
  3,580 component and 2,620 engine tests with no failures or skips.
  All 1,123 Python tests, the 13 boundary checks and the five Morrowind
  recordings in `mwtests1370` passed.
* The isolated original run `native1364` compared the title with
  `replay1290/wide/continue/title`. The map moves and the executable
  version is absent in OpenMW. The first quest offered Continue.
  A subsequent quest also offered to change the active quest.
  The original refused both a click and EquipItem on the protected
  Arrow of Extrication, leaving Iron Arrows selected. Clearing the
  flag enabled selection. Restoring it kept the arrow equipped until
  the next click. Tab left the Amulet of Kings prompt open. The HUD
  showed the unequip notice above it. The game exited normally and
  the four protected files matched their pre-run hashes.
* Development runs `r1427` and `r1434` checked the warning, GetEquipped,
  removal, the flag change, the amulet prompt and its HUD notice.
  `r1426` continued the class save from `r1416` and reached level 2
  through a skill book, ten Alchemy gains and sleep in Chorrol.
  `r1432` cancelled a lock with Backspace. Its subsequent underwater
  sequence sent input during loading and failed.
* In `native1364` wine put two drains to the right of Night-Eye.
  Adding another drink extended the shared clock in place. Effects
  within each source followed the school and name order of the magic
  list. In `r1428`, after drinking Mead before wine and reloading, the
  four clocks from right to left were three drains and Night-Eye.

## Drinks after resuming play and shared item labels

* The pc63 sanitizer runs in `sanct1290` and `saneng1290` matched
  the regular inventories. All 3,578 and 2,612 tests ran without
  failures or skips.
* Private runs `r1338`, `r1341` and `r1343` covered both choices in
  A Venerable Vintage across the three sizes. In `r1365` the clock
  positions held for eight consecutive frames. The order from the
  right was three drains interrupted by Night-Eye in slot three.
  It was fourth in `native1299` after the same two drinks.
* On the prison view, the mean green channel in the center of a
  320×180 reduction was 80.5 in `native1299/hudwine`, 142.7 in
  `r1365` and 82.3 in `r1372` after adjusting ambient light.
  `r1377` repeated the Fort Irony check after reload. `r1379`
  passed the prison light and hue checks across reload and expiry.
* `r1361`, `r1375` and `r1376` passed the scaled, standard and
  wide potion limits. The scaled run included ten plugins. The
  second warning needs a visible dialog edge. Paper alone also
  matched the inventory behind it in an earlier run. Save checks
  distinguish four single-effect potions from four Meads followed
  by a health potion after resuming play.
* In `r1382` neither Tab, F2 nor Delete dismissed the equip prompt.
  After acknowledging it, Delete left both the Amulet of Kings
  and Arrow of Extrication in the save. `r1385` resolved all 17
  shared tooltip labels and the refusal from installed data. The
  eight focused console tests passed in `mini1388a`.

## Stolen drinks and Everything In Its Place

* The private `r1344` run set SE39 to stage 50 and moved to Cindanwe's
  House. Continue left the Tutorial selected. Activating two placed
  Meads (7FC09 and 7FC10) showed the pickup notice and saved two
  stolen entries, each with its own script. The quest counter was 2.
* In a fresh process `r1368` loaded that save, opened Potions and
  drank the first Mead. Its row disappeared and the other remained.
  The probe activated five more Meads and nine household objects.
  The sixteenth pickup triggered stage 60 through the installed
  scripts. The player selected the second action in the quest
  update. Active Quest showed the new objective and the earlier
  request. Save reinspection found both stages, two notes, SE39
  selected, a counter of 16, and six separate stolen Meads with
  owners 2 through 7. The first bottle's script was gone.
  These probes used direct activations, without testing the approach
  to the house or the quest giver's dialogue.

## Night-Eye, potion limits and upper tunnel alignment

* The original `native1299` limit discrepancy below has a separate
  instruction check. `probe1350.py` verified the 1.2.0416 executable
  (SHA-256 `a8f313845c1545e9a60e1e995961eef4c033115da9443f6d756341df3c2b7dc6`)
  and ran the original count at 0x6623D0 including the skill and
  limit routines. Boundary inputs were the player's Alchemy value,
  list heads, item types, installed EFIT counts and the five installed
  potion limits. The consumer at 0x666615 rejects a count at or above
  the limit. `slots1351.tsv` covered five skill ranks, 45 surviving
  effect combinations and seven pending batches. `cmp1355` matched
  all 1,575 allow/block decisions and the counts below the limit.
  `cmp1354` passed all 21 focused component tests. These cases isolate
  the counting rule from the inventory and script callbacks.
* While inventory stays open, the original counts each new dose
  and excludes its source from the list of surviving effects. Once
  play resumes, eight drains from four Meads fill three slots because
  each Mead has three effects. Four health bonuses from single-effect
  potions still fill four slots.
* In `r1332` and `r1333` the saved quest choice, item counts, modifiers
  and timers passed reinspection. The original screenshot checks failed
  during the last frames of Cure for Vampirism. `797c9f6c6c` waits for
  the four surviving clocks on the post-load HUD.
* `readnight1323` read the same Night-Eye color from all 19 installed
  shader packages. The private builds used disposable copies of the
  Fort Irony and prison saves. `r1330` and `r1331` had ambient light
  without the blue tint. `r1336` and `r1337` tinted the world but left
  the fort too dark. In `r1337` the Active Effects page showed
  Willpower, Intelligence, Agility and Night-Eye in the order of
  `native1299/immediatewine`. The HUD showed four, three, one and zero
  clocks in turn. The final save had no timed magic and zero modifiers
  for the three attributes and Night-Eye. Across earlier frames the
  eye icon sometimes shifted slots. In `r1347` the same fort view had
  visible masonry, a blue world and untinted status icons. Drinking
  the remaining wine and reopening Magic worked.
* `escape1257` reached the upper tunnel but kept running while turning
  around waypoint five. The revised driver in `6b77c5786e` stops to turn
  and takes shorter steps on approach. The original targets, radii and
  exit checks are unchanged. All 32 course tests passed.

## Scripted drinks, quest pickups and the vampire cure

* On pc61, `replay1180` passed 33 scenarios and 7,515 actions.
  `dlc1180` passed 39 scenarios and 7,863 actions. Including the
  separate `srv1111` and `srv1112` service probes, each audit covered
  all 51 installed layouts at 960×720, 1280×720 and scaled 1024×640
  with zero layout diagnostics (`check1298.json`, `check1323.json`).
* The pc63 regular inventories in `broad1290` matched exactly.
  All 3,578 component and 2,612 engine tests passed with no skips.
  `mwtests1290` passed the five Morrowind recordings. `py1290`
  passed 1,118 tests and `boundary1290` passed 13. The earlier private
  `r1294`, `r1295` and `r1296` runs covered Heart of Order, expiration,
  all seven Greenmote clocks, the third dose and Pause at the lethal
  prompt. The wide run had ten add-ons enabled.
* The isolated original run `native1299` used console-supplied items.
  The wide title comparison used `replay1180/wide/continue/title`.
  All four input hashes matched after exit. The original inventory
  showed values of 4,130 for Cure for Vampirism, 1 for Hist Sap, 2 for
  Mead, 55 for Shadowbanish Wine and 125 for Strong Potion of Health.
  The named cure effect showed one second on Self. Both vampire and
  non-vampire characters could use it. In one inventory visit, a fifth
  Mead or fifth health potion triggered the limit dialog. After closing
  and reopening inventory, the original allowed an extra drink after
  four Meads but blocked it after four health potions. The earlier build
  counted applications and missed that difference.
* The remaining checks used private development builds and staged
  characters. `r1300` left three cures untouched. `r1302` consumed one
  and saved a controller with 0.60 s left. A fresh process in `r1305`
  saved two cures and no controller after expiry. `r1310` and `r1318`
  used older saves with 25 and 50 Vampirism respectively. Both cleared
  Vampirism and fire weakness, set PCVampire to −1 and restored Strength
  to 40. The first two input attempts opened the Tutorial quest popup
  and Alchemy in place of selecting the cure. The corrected run used
  Continue and moved past four pieces of apparatus.
* `r1309` matched the five original values but neither quest drink
  changed count. In `r1317` each stack went from three to two. Saved
  Intelligence, Willpower and Agility modifiers were −11, −1 and −10.
  The popup grouped both Intelligence sources. `mini1321a` passed 58
  magic tests including the subsequent equal-magnitude ordering fix.
* `r1313` transferred both bottles from the placed Fort Irony chest
  using the quantity menu but missed the quest. In `r1316` taking the
  same pair opened A Venerable Vintage. Choosing the second action
  changed the tracked quest from the Tutorial. Drinking one bottle
  applied Night-Eye and two drains. `r1319` reloaded at a different
  scale, reopened the empty chest and saved one remaining bottle, one
  journal entry at stage 10 and 8.4 s elapsed on the 240 s timer.
  `mini1315c` passed all six potion and ingredient tests. These probes
  used direct placement and activation before the menu inputs.

## Exterior reload, timed abilities and lethal prompts

* `escape1221` on pc61 passed the first process from New through
  7,237 actions, the second grate, exterior save and quit. Its pinned
  Continue replay stopped after action 147 with Pause over the travel
  question. The independent `outside1271` replay passed all 182 actions
  on a private copy of the exterior save. Do not combine the two
  processes into a passing same-driver result.
* `mwtests1257` passed all five Morrowind recordings on pc62.
  `saneng1230` passed 2,609 of 2,610 tests with the same potion
  fixture failure as the regular run. The component sanitizer suite
  did not run at this checkpoint.
* The following checks used private development builds. `r1263`
  loaded the pending Poisoned Apple from `r1258`, applied one damage
  ability and saved three remaining apples. `r1261` kept the tooltip
  on the selected partial stack. `r1273` (wide with ten add-ons),
  `r1274` (scaled) and `r1275` (standard) passed the scripted food
  replay. Reinspection found no change to the focused popup on
  consumption. Two saved script timers became one Damage Health
  ability after quickload. `r1269` had matched the grant before
  quickload, so the check now starts at the save receipt.
* `r1278` and `r1279` loaded the Greenmote and Heart of Order
  saves from `r1266` and `r1268` in new processes. Both after-expiry
  saves had no remaining controller, timed magic or bonus to Strength
  or Health. In `r1281` a second heart replaced the first while the
  menu was open. The heal began once on closing the menu. Compare
  the original `native1241` captures. `mini1264b` passed 79 combat
  magic checks. `mini1292a` passed 11 script and potion checks.
* `r1266` dismissed the lethal message on Escape. `r1277` showed
  Pause above the message with Return and Save disabled, then opened
  Load, but lacked a final observer receipt. The corrected scaled
  probe `r1287` passed. The wide ten-plugin scenario in `r1284`
  passed in the engine. The first inspector expected death before the
  consumption receipt. The corrected inspector passed the saved trace
  with the message during the third dose and the death callback after it.

## Raw ingredients and scripted food

* `dlc1140` on pc60 passed 36 scenarios and 7,530 actions, including
  Spell Tomes and the missing-plugin check. With the six supplemental
  service runs from `srv1111` and `srv1112`, both the base and DLC
  inventories recorded 51 distinct layouts at each full size and
  zero layout diagnostics (`check1236.json` and `check1245.json`).
* `broad1230` on pc62 at `862e5805cc` passed 3,578 component tests
  and 2,609 of 2,610 engine tests. The scripted potion fixture failed
  the new active-potion limit check without player values. `ref1252`
  reproduced the failure independently. `fix1256.log` passed both
  affected cases with `fa86e2ac34`. `py1230` passed 1,112 tests,
  including the 13 repeated in `boundary1230`.
* The development clients used private copies of the prison save.
  `r1234` and `r1239` exercised low-skill doses against `native1215`.
  Wisp Core showed Restore Intelligence 0 with a source row. The
  ten-plugin data probe `r1238` checked food and raw doses at six
  skill settings. It validated 548 live applications. Scripted,
  quest and special-purpose records need separate checks.
  `r1235` and the fresh process `r1243` retained eight applications
  behind seven icons after a skill change. The regular input scenario
  in `f8b2001bf7` passed on base data at 960×720 and 1024×640
  (`r1242`, `r1248`) and with ten plugins at 1280×720 (`r1247`).
  It checked five icons, two contributions from Bergamot Seeds,
  the reduced stacks and six timers after quickload.
* In `r1240`, 24 applications put a popup above the 960×720 canvas.
  After pagination, `r1244` and `r1249` kept the Resist Disease total
  at 192 and cycled 13 and 11 complete rows twice with Enter and
  SDL controller A. `mini1244b` passed all 79 focused magic tests.
* `native1241` ran the original executable offline from the copied
  prison save. The game and save hashes matched after exit. Crab
  Meat showed Restore Endurance 5. Rat Poison used one without a
  timer. Felldew showed its named script effect until play resumed.
  Heart of Order gave Strength 25, Health 50 and Force of Order,
  followed by a short healing effect. A third Greenmote opened the
  overdose message over inventory. Escape opened Pause over both.
  With Alchemy 5 and 100, the Poisoned Apple first showed Deadly
  Poison, then an ability notice and Damage Health 10.
* `r1254` used Rat Poison and Felldew through inventory and saved
  0.671 seconds of the latter. `r1258` saved with 0.551 seconds left
  on the apple and recorded its finish callback and change of source.
  `mini1253x` passed the five selected fixture cases and `mini1255x`
  passed six, including the delayed health ability after reload.

## Player book prompts, item effects and quest notices

* The pc61 build at `3701332627` passed the regular `broad1180` and
  sanitizer `saneng1180` and `sanct1180` inventories of 2,603 engine
  and 3,574 component tests without skips. Both sanitizer suites used
  address and undefined behavior checks, with leak detection enabled
  for the engine suite. `py1180` passed 1,110 script tests, including
  the 13 repeated in `boundary1180`. The five isolated Morrowind
  recordings passed in `mwtests1180`. `replay1140` on pc60 passed
  30 base scenarios with 7,182 actions over all three profiles.
* `escape1175` used pc60 with the observer from `6658bf6678`. It reached
  the exterior after 7,237 actions and one extra jump at the second
  grate. The run failed with eleven AI errors in the ambush. The
  strike ownership case failed in `world1223` and all 30 focused
  engine tests passed after the fix in `world1223b`. The new observer
  checks for a stalled stride before jumping at the second grate.
* `outside1222` used a copy of that exterior save. Its attempted
  cancellation left Pause over the travel prompt. In the isolated
  original game `native1224`, clicking Imperial City Prison or
  Shift-clicking the same icon opened the question. Escape opened
  Pause and returning preserved the question. Choosing No stayed on
  the map. Both setting and changing the pin behaved the same way.
  `outside1225` passed all 182 actions from Continue including
  pointer and keyboard travel, prompt restoration, two refusals,
  resaving and player identity checks. In `r1227a` both controller
  questions matched their original regions after Start and return.
  The blue marker covered 131 pixels after placement, Leave and
  cancellation, and zero after removal.
* The original ring, drink, food and scroll comparison is `native1184`.
  In `r1189` overlapping sources had the correct order and a total
  of 205. `r1191` retained two distinct Mead applications after the
  restoration expired. `r1194` and `r1197` exercised Water Breathing,
  Light and Invisibility across a fresh launch. In `r1196` Mutton
  raised Health from 165 to 170, spent one of three and expired.
  The combined sequence with the shared icon and saved source rows
  passed at 960×720 in `r1198` and with the ten add-ons at 1280×720
  in `r1211`. `r1202` allowed four drinks. `r1219` refused another,
  showed the installed limit message, accepted Return and kept the
  stack and timers. Keyboard focus is outlined.
* The isolated original game `native1215` showed Resist Disease 2,
  Chameleon 2, Fire Damage 1, Fortify Personality 2 and Light 6 at
  the low end of Alchemy, starting at 5 with Luck 50. A second dose
  of Bergamot Seeds gave two rows and one symbol. Daedroth Teeth
  were used without an active Night-Eye timer. Wisp Core showed
  Restore Intelligence 0. At skill 100 the corresponding values
  were 8, 7, 2, 7, 21 and 1, with Night-Eye active. Lowering the
  skill to 25 preserved the live doses. The calculation tests are
  in `comp1217` and the 17 timer tests in `comp1226b`.
* The short and long quest prompts in `r1204` and `r1207` compare
  spacing before and after the change against `native556`. The
  development layout probe in `r1209` checked 2,338 notes at six
  sizes (14,028 layouts). `r1208` with add-ons checked 2,475 notes
  (14,850 layouts). Both reported zero errors. These are layout
  checks, separate from playing each quest. The X cursor in
  `r1214` was 32 pixels with hotspot (7, 0). In `r1213` it measured
  48, 40, 43 and 48 pixels over the resize sequence with (0, 0).

## Illustrated books, stacked powers and expiring timers

* `replay1085` (pc59, Oblivion.esm) passed the 30 scenarios and
  7,182 actions across all three profiles. The 30 logs plus six
  service probes from the development builds in `srv1111` and
  `srv1112` gave 51 visible menu names at each size in
  `check1185.json`, without layout diagnostics. The wide New and
  Continue captures were compared with `native1145`. The executable
  version is absent in OpenMW. The cursor also differs.
* The pc60 sanitizer runs in `saneng1140` and `sanct1140` matched the
  regular inventories below with zero failures and skips. Both ran
  address and undefined behavior checks. Leak detection was enabled
  for the engine tests only.
* The original captures in `native1145` and the development replay
  `r1169` cover Hunter's Sight, Adrenaline Rush and Warrior.
  `short1166a` passed 48 focused tests and `short1173a` passed 49.
  The stacked powers give seven timed HUD symbols. Warrior adds 10
  each to Strength and Endurance, with separate source lines and
  combined totals of 60. The scaled fresh-process load in `r1174`
  showed seven, then five, then zero timers. The ability remained.
  In `r1179` the actions completed but the image assertion caught
  loading artwork. With a wait for the restored view, `r1181`
  (960×720, base) and `r1182` (1280×720, ten plugins) passed the
  console and keyboard replay. All 45 checks in `reg1186` passed.
* The illustrated paragraph and scroll changes in `3701332627`
  passed both focused book tests in `comp1177`. A storage failure
  interrupted `r1178`. The clean run `r1183` laid out 1,249 records
  at six sizes with 930 image placements, zero blank results and
  zero layout failures. The test book `testqabook` still references
  `Book/Vehk_201x325.dds`, absent from the archives. No substitute
  was added. The three spreads of Commentaries volume 2 break on
  the same words as in `native1145`. Some later illustrated lines
  are up to five pixels higher. The Praise of Gyub scroll is within
  two pixels. The centers of six Firmament spreads match `r699`.
* `native1184` used the same private original save as `native1145`.
  The source save and executable digests matched after clean exit.
  Ring 080578 and two doses of 0092EF gave one timer and three
  sources totaling 105. Eating 033686 added 5, including at Alchemy
  100. After that expired, casting 0888DC raised the total to 165.
  Its popup used the unnamed enchantment. Two 0B1201 gave two
  attribute drains of 2 with two sources apiece. Adding 0092EE then
  098474 to the ring and a strong dose ordered the sources 10, 30,
  5, 50. `r1187` on the development build matched the first two
  potion and scroll totals but showed duplicate clocks, the wrong
  scroll label and no ingredient consumption.

## Spell Tomes, spell icons and the northern patrol

* `native1117` used an isolated copy of the original executable,
  Oblivion.esm and DLCSpellTomes.esp. From the `native983` save the
  console supplied 010012AE and 0100127C. The captures cover declining,
  learning and reopening, and the 3+2 split of the five effects in
  Quarra's Aura. `native1145` used the same base save with just the
  master for the Commentaries, a scroll, seven spell grants and two
  casts. Both original processes exited with status zero. The offline
  runs retained their input digests in the private test directories.
* The development replay `r1109` caught the tutorial instead of the
  offer. In `r1115` the spell was saved but the grant lacked its notice.
  The tome pages in `r1122` still split 2+3. `r1126` showed 3+2 and
  `r1127` the corrected prompt. At 960×720, `r1128` exercised grants,
  duplicates, removal, powers, abilities, disease and a long name.
  With ten add-ons the new console and keyboard regression passed on
  widescreen in `r1133`. The scaled captures in `r1137` ran ahead of
  the book. Waiting on the individual book and spell records fixed
  that in `r1147`. The save checks require one spell grant and the
  learned answer on the carried book's own script after reloading.
* One grant in `r1128` still had the wrong icon. With effect costs
  in `79c90f65dc`, the focused engine tests in `short1156b` passed
  47 cases, including a winning setting that changes the icon without
  changing effect order. `r1159` saved the five effects of Adrenaline
  Rush with one HUD icon and failed to log the final probe receipt.
  After `f0eb96ac34`, `r1163` completed 72 probe steps. The Hunter's
  Sight, Wizard's Fury, Snow Flare, Serpent Spell, Gloom Wraith's Curse,
  Gates of Aetherius and Lover's Kiss notices had the same symbols as
  the original captures. Casting Adrenaline Rush showed five clocks.
* At `7ea4f2c61f` (pc60), `broad1140` matched all 3,573 component and
  2,600 engine tests, with no skips. The 1,108 Python and 13 boundary
  tests passed. `mwtests1140` passed the five Morrowind recordings.
* `escape1116` (pc59) stopped at action 1,136 of the continuous run.
  The player was attacking 038176 while 159838 had reached the upper
  pillar. `corr1142before` failed and all 32 cases passed after the
  change. From the preceding save, `escape1143` cleared the patrol
  and segment 17 but hit the pillar from the south in segment 18.
  `corr1151before` reproduced that failure. After the change the
  32 cases passed, and the 46 actions of `escape1151` reached 20.
* The next voiced run, `escape1152` (pc60), reached segment 14.
  At action 1,008 the player ran in place near (−19, 3990) against
  the corner beside the magicka chest. The rat stayed at (116, 4056).
  The route test failed in `corr1170before` and passed all 32 cases
  in `corr1170after`. From the prior quicksave `escape1170` rounded
  the chest, killed the rat, cleared the west approach and reached
  segment 16 in 47 actions. These are checkpoint replays.

## Shivering Isles maps and the prison patrol

* `replay1041` and `dlc1041` passed 30 base and 33 expansion scenarios
  on pc58, totaling 14,280 actions. In `check1120.json`, the 30 base
  logs and six additional development logs from `r1049` and `r1050`
  covered all 51 layouts on each canvas without layout diagnostics.
* At `6e74fb1633` (pc59), `broad1085`, `saneng1085` and `sanct1085`
  matched 2,600 engine and 3,573 component tests with no failures or
  skips. The engine sanitizer checks included leak detection. All
  1,106 Python and 13 boundary tests passed. `mwtests1085` passed the
  Morrowind boot, menu, magic, rest and wait runs.
* In `r1113`, a staged visit with a development executable at
  1280×720 showed the city and its parent realm map in Bliss, the
  local exit and the New Sheoth Graveyard marker. The first attempt
  (`r1104`) still had a tutorial open. In the second, dismissing it
  before relocating let the tester place the blue marker with X and
  confirm with Enter. `r1119` loaded that save at 960×720 in a new
  process. The world and local captures retained the marker. The
  travel confirmation led to Bliss in cell 0122F7, within one unit of
  reference 019AB2. This exercises the maps and travel from a staged
  save. It skips the expansion's introductory quest.
* `escape1084` stopped at the east door in segment 25 with a rat
  attacking the player. The regression failed in `corr1114before`
  and passed all 32 cases in `corr1114final`. With the observer
  change in `10d29bd877`, `escape1114` replayed 96 actions from
  the preceding pc58 quicksave, requiring both rats dead, both east
  waypoints and the onward route to segment 27.

## Buying from a fence and fitting long names

* `r1105` used a new process to load the `r1088` quicksave, verified
  the guild, fenced amount and player inventory, added 200 gold and
  opened Ongar's shop. Normal key input bought the two Iron Longswords
  for 66 gold. `check1086.py` read the new save. The player held three
  unowned swords, 148 gold and 14 credit for fencing. Chest 00C3EB no
  longer held either sword. The earlier `r1093` selected the dagger
  and cancelled. `r1099` bought the swords but the driver expected
  `messageboxmenu` where Oblivion uses `messagemenu`.
* The `r1094` captures showed the names of 045DF7 and 04898B crossing
  the row boundary. With line diagnostics enabled, `r1096` logged
  three lines against a limit of two in both the shop and inventory.
  `r1101`, `r1102` and `r1103` repeated the same staged cases at
  960×720, 1280×800 at 1.25 scale and 1280×720. Both names fit with
  no layout diagnostics. The captures include Ongar's name, a six-digit
  gold total, the guild rank and the greater power 050C7C.
* The updated carried-item replay passed in `r1107` on a 960×720
  development build using the `replay1041` prison save. The apparel
  and misc crop difference was 29.21. The return to inventory and
  each resume after Pause measured 0.00 difference in the tested
  regions. All 41 regression script tests passed in `py1107`.

## Torch greeting and fencing

* `escape1035` reached segment 49 from New. The old Escape input
  opened Pause. In `escape1070` the observer confirmed the dialogue
  was still open when Escape was pressed. `escape1075` used Backspace
  in dialogue, required unpaused play and completed the quicksave.
  This was a pc58 replay of 1,835 actions from the earlier save,
  starting at segment 47 and ending on entry into 53. All 32 tests
  in `path1075` passed.
* `check1089.json` combines 33 logs from the earlier pc57 menu sweep
  and the development runs `r1049` and `r1050`. Each canvas showed
  all 51 installed layouts with no text or image diagnostics. Widescreen
  pc58 plus the same service runs passed in `check1090.json`.
  These checks alone cannot detect text extending over artwork.
* Development probes used a guild save, staged goods, time and player
  skills. `r1071` showed only the player's own sword at Angalmo's.
  Ongar played ServiceRefusal 03D7FE for a nonmember. After joining
  in `r1072`, the barter page was empty. These forced conversations
  reached an actor in a different cell, invalidating the portrait
  captures. `r1077` also encountered trespassing. The new console
  commands passed 54 dialogue and console cases in `mini1074b`.
* With the chest's cell unvisited the new assertion failed in
  `mini1076a`. All 27 ownership tests passed in `mini1078c` after
  resolving the chest in its physical cell. In `r1080` the staged
  barter menu sold two stolen Iron Longswords for 14, and console
  output showed fenced gold rising from 0 to 14. The name ran over
  the tab strip. In `r1088`, after staging the visit and positioning
  the player at the inn, Space opened dialogue. The portrait, service
  buttons, shop, quantity, confirmation, sale response and return to the
  HUD were captured at 4:3. The name fit on one line. `check1086.py`
  read both saves. Each retained one unowned sword and 14 gold on the
  player, 14 in the fenced amount counter and two swords owned by
  035ECA in chest 00C3EB in cell 00452B.

## Condition and merchant prices

* At `b69d81b32f` (pc58), `broad1041`, `saneng1041` and `sanct1041`
  matched the complete inventories of 2,598 engine and 3,573 component
  tests with zero failures or skips. Leak checks ran on the engine
  sanitizer suite. The 1,105 Python and 13 boundary tests passed.
  `mwtests1041` passed Morrowind boot, menus, magic, rest and waiting.
* In `native1061` a private copy of the original save used console
  commands for travel, equipment, spell damage and skill changes.
  At Mercantile 100, Angalmo paid 20 for an Iron Longsword at 14%
  condition and listed it for 20. At 50 his list and purchase prompt
  showed 31. At 24 Rasheda paid 4 for a 57% sword. The fresh and worn
  rows both cost 39 in `down24`. The prompt and gold deduction agreed.
  The shop continued to list the worn sword after purchase, so this
  checks the price only. At 25 she offered 7 each for the 71% and
  100% swords in `comparison`. Both processes exited normally. Original
  saves and the game executable passed their checksum checks.
* For the enchanted weapon check `r1053` used a guild save, extra
  gold and Mercantile 50. Angalmo paid 723 for Turn Undead. `r1059`
  loaded it in a fresh process and bought it back for 396. This could
  yield gold each time through the shop. After the correction `r1067`
  loaded the same sale, listed and charged 2,313 and then sold the
  apparel for 800. `record1079.py` checked the saves before and after.
  The merchant had generated weapon 5 before, only the player after.
  Condition 12 and charge 3,720 survived. Balances were 20,717 and
  19,204. These were private development runs. The 47 dialogue tests
  in `mini1066a` passed against the updated pricing code.

## Quest headings, reading and enchanted apparel

* The isolated original executable in `native1057` advanced Tutorial
  with console commands. The notices for stages 84, 110 and 120 all
  headed the page with the completed state, including the two later
  entries. A completed quest can still receive new journal text.
  The same run showed the parenthesized plural on transfers of 27 gold
  and 12 iron arrows. Transfers during a book and a scroll appeared
  over the open page. The patch that deferred these until closing the
  page was reverted. Game and original save checksums matched on exit.
* The development runs loaded a guild save and used staged items and
  Mercantile. In `r1059` Angalmo bought the player's enchanted Detect
  Life apparel for the full 800 gold available. In a new process
  `r1063` at 1.25 scale showed its constant 120-foot effect and bought
  it for 2,745 gold, leaving 18,376. A tutorial intercepted the first
  attempt to equip it. After acknowledging it, saving and reloading,
  `r1068` equipped it from the apparel page. The HUD capture shows
  Angalmo highlighted. The two saves contain the same generated item
  3, first unequipped and then with equipment mask 8.

## Payment notices and crafted sales

* The pc57 executable at `8831f5eca3` passed `replay982` and `dlc982`,
  nine and ten scenarios per size. These include the carried book,
  repair and recharge checks. The sweeps alone observed 31 layouts.
  The ASan and UBSan inventories at the same revision in `saneng982`
  and `sanct982` matched all 2,596 engine and 3,570 component cases
  without skips. Leak detection ran on the engine suite.
* The isolated original executable in `native1040` used an autosave
  copy, the console to visit the two merchants during the day, and mouse
  input in their menus. Rasheda's lesson showed the Armorer gain briefly
  in frames 2 and 3. Buying six daggers for 72 gold and selling them
  back for 18 changed the rows and balance with no transfer banners.
  Buying Bound Bow from Athragar for 924 also left the top clear. The
  spell purchase followed an accidental Wait refusal in the guild.
  The original save and executable checksums matched after exit.
* The following checks used private development builds. Rasheda's
  arrow row held 320 in wide `r1034`, 220 in standard `r1036` and 170
  in scaled `r1038` with ten add-ons. All three saved an empty stock of
  arrows, the purchased quantity, five Armorer lessons and the expected
  balances of 4,010, 4,210 and 4,310 gold. The first comparison in
  `r1036` included the selection frame. Checking the name and value
  inside it passed on the same captures. The two-line reply in
  `trained-2` cleared the command icons that it covered in `r1027`.
  Six Pause comparisons in each run matched on resume.
* The added notice check rejected the old `r1038` return to dialogue
  with an arrow banner. In `r1046` the same region matched the clean
  view and the five lesson banners matched each other. The training
  limit panel was clear. That 4:3 run also passed the stock, balance
  and reload checks. `test1051` passed 77 focused Python cases.
* The new test in `mini1043a` reproduced six rejected offers across
  brewed potions, poisons and player-enchanted weapons. In `mini1043c`
  all 27 ownership cases passed, including eligibility, generated IDs,
  12.5 condition, 37 charge and rejection of a scripted source. These
  targeted runs relinked the changed test and interaction files with
  the regular pc57 objects.
* `r1042` and `r1044` used a guild save and staged supplies. The UI
  mixed an apple and a carrot. Before the fix the sell list went
  straight from apparatus to ingredients. Afterwards it showed both
  Restore Fatigue brews. One restored 2 points for 10 seconds, the
  new one 3 for 13. Selling the second to Angalmo left the first in
  inventory, the second in chest 024A26 and 5,001 gold. In a fresh
  process `r1047` loaded that save, displayed the stronger effect and
  bought it for seven. The next save had both distinct items, 4,994
  gold and neither brew in the chest.

## Merchant visits and haggling

* In `native1007`, a fresh launch and load of the unchanged quicksave
  started Athragar at 162% to buy and 57% to sell. Bound Bow cost 924.
  After accepting a slider change it cost 781. Loading the same save
  from Pause kept the new 137% and 82% and the 781 price. The game
  exited normally and the four monitored hashes matched. Use the
  position for the running session. Each merchant still supplies
  their own rates.
* In `r1012` the item and spell windows shared the confirmed position
  until F9 rebuilt both windows. Moving the position to the window
  manager fixed this in `r1019`. The wide keyboard run changed the
  alembic from 84 to 64, cancelled a second change, then set four
  steps from the easy end in the spell shop. The alembic now cost 82.
  Bound Bow stayed at 1,022 through F9. The price list and slider
  crops each matched before and after load. The scaled keyboard run
  `r1020` matched on both crops.
  The earlier `r1011` used
  the controller at 4:3 to check changes between shops and cancelling,
  without reloading. All three runs restored the slider after Pause.
* In `r1015`, Return left the two-gold training refusal, then bought
  a Mysticism lesson on a fresh visit. Leaving another trainer with
  Exit selected through Pause spent nothing. Return bought the next
  lesson on revisiting Angalmo, leaving 4,790 of 5,000 gold.
* The prison save used in `r1017` reached Rasheda by ordinary movement
  after a console trip to Fire and Steel. Only Persuasion and Goodbye
  were available. Setting noon before entering in `r1021` gave five
  actions, but Barter failed because the save predated the stock cell.
  The 26 ownership cases in `mini1023b` used the regular pc57 objects
  with the changed interaction unit and test. They include first use
  of a chest after snapshot creation and rejection of a mismatched base.
* `r1024` resolved the installed stock but buying 269 of 270 arrows
  failed. In `r1027` rejecting the offer for two spent nothing. Buying
  two and then the other 268 succeeded because the first transaction
  merged the stock. `r1029` confirmed all 270 in one purchase after
  checking the combined stock at confirmation. Both quicksaves held
  270 arrows and 4,410 gold after spending 540 on arrows and 50 on
  an Armorer lesson. The chest had no arrows and the player had one
  paid lesson and one Armorer advance. These checks used incremental
  builds, console travel, gold and time setup and real shop interaction.

## Cavern patrol

* The pc57 voiced run `escape982` reached segment 33 from New.
  The patrol had taken the southern passage and the replay ran into
  the rock wall pursuing it. `escape1026` repeated from a copy of
  the quicksave and turned too late for the pillar. I stopped both
  runs. `escape1031` followed the patrol through the opening, killed
  it and returned to the corridor. The 590-action checkpoint run
  completed the 16 waypoints of segment 34 and reached the start
  of segment 35. The course tests in `test1026b` passed 31 cases.

## Offers, training and the sewer bank

* At `8831f5eca3`, pc57 passed the full regular inventories in
  `broad982` (3,570 component and 2,596 engine cases). The five
  Morrowind recordings in `mwtests982` passed. The service changes
  below used separate incremental binaries and private profiles.
* `escape916` reached the first return waypoint of segment 66 on
  pc56 below the ledge. After the rat pursuit the player stood at
  height 6433 against a bank at 6543. I stopped the stalled game.
  `escape997` replayed a copy of the last quicksave with the added
  jump, reached the upper path and finished all 126 remaining actions
  through stage 100, exterior save and Quit. The scenario still lacks
  the expected earlier events. This is a checkpoint replay only.
* `native983` covered item stacks, a single weapon, a player sale,
  spell purchase, Pause over a pending offer and both low-gold paths.
  The merchant asks for confirmation before reporting insufficient
  funds on the HUD. The spell vendor shows a single-button message.
  The original exited normally and all four input hashes matched.
  In `r996`, two gold remained after both refusals. The message
  survived Pause and closed on Return. In `r994` (keyboard) and
  `r1001` (controller), declining the stack kept 5,000 gold, buying
  two alembics left 4,832 and learning Bound Bow left 3,783. The
  quantity and both selected answers for both transactions resumed
  with zero measured difference in the center. `r995` activated
  another row before the controller route added explicit D-pad input.
* `r999` checked both shops and the two slider extremes. Cancelling
  restored the quote. Both high settings survived Pause. The original
  in `native1002` carried a confirmed position between Angalmo and
  Athragar. After taking a quicksave and changing the position the
  game exited during F9. All four original input hashes still matched.
* `native1002` returned to dialogue after each lesson and replaced
  Training with an explanation on the sixth visit. `r1003` checked
  the labels but returned to gameplay when reusing a direct service
  after a refusal. `r1005` used Angalmo's dialogue and bought five
  Mysticism lessons for a total of 600 gold. The last visit showed
  the five-lesson message and Exit. In `r1006` the scaled controller
  route checked two gold, Mysticism 40 with Angalmo, then a paid
  Alteration lesson with Athragar. Both disabled states, the first
  lesson and the lesson limit resumed with no change in the center.
  `mini992` passed 15 session tests and `utest1000` passed 22 UI tests.

## Pause, modal input, carried items and Wait

* The pc56 sanitizer inventories at `597535ab4b` matched all 2,588
  engine and 3,570 component tests in `saneng916` and `sanct916`, with
  zero skips and zero failures. The engine run enabled leak detection.
  The component run used ASan and UBSan with leak detection off.
  The pc57 source at `8831f5eca3` passed 1,102 Python tests and
  the 13 game-boundary checks. The following private runs used
  incrementally linked executables, before the pc57 integration gates.
* `native940` kept the active player page and bottom tabs visible behind
  Pause. `native942` showed the carried book over inventory, kept Wait's
  selected hour and retained the dialogue and services in colour. Both
  original runs ended unexpectedly during a map shortcut probe. The
  remaining captures predate that exit. All four input hashes matched
  again after each session. `native963` covered the face, birthsign and
  class pages, class confirmation, alchemy, spell and enchantment
  altars, the effect editor, item selector, soul gem and sigil stone.
  The latter two kept the inventory tint. The altars stayed in colour.
  The class question used sepia while the birthsign question stayed
  in colour. This session exited normally and rechecked all four hashes.
* In `r950b`, Escape and Return preserved the active player pages, the
  tab strip and the selected Wait duration. `r943` checked Start and
  the selected Blade row. The earlier pc56 sweeps `replay916`,
  `replay946` and `dlc916` reached the Wait slider while jumping.
  After synchronizing completed moves before the ground check, `r958`
  refused to wait in the air and restored the HUD on landing. F9
  recovered four completed hours after cancellation (4.09 including
  elapsed play). All six immediate attempts in `r961b` at 960×720
  with add-ons reported flags 10 and no solid ground. Every landing
  restored the blue and green HUD bars. The final grounded wait opened.
* `r964`, `r970` and `r971` used ordinary console commands in a private
  process to give the prisoner The Old Ways (02458E), a filled petty
  soul gem (0382D1) and two hammers (00000C). Inventory input opened
  the book, changed pages, resumed after Pause, ignored Tab and
  returned to the same row. Both maintenance menus covered the HUD
  and restored their contents after Pause. The last page, resumed
  dialogs and returned list had zero measured change in their regions
  at all three sizes. The original save was never overwritten.
* `r956` and `r957` exposed Return leaving a resumed tutorial open.
  `r965` waited for a deferred autosave before dismissing the notice.
  `r972` then captured the prison before the journal opened.
  `r976` passed the corrected scaled keyboard route, including the
  unchanged book under the blocked F9 warning. `r973` passed the
  controller route. `r974` and `r975` added the character choice to
  both routes. Pause left the choice and tutorial regions unchanged
  after resuming. In `r984`, cancelling Quit restored the question.
  Accepting Quit from the next Pause exited without advancing to
  tutorial stage 10 or writing an autosave.
* `r969` reached the level-up, training reset and underwater meter
  after exercising Pause over the class editor, trading, books,
  services, crafting and the lock tutorial. The second Pause held the
  lock in place after Return acknowledged that tutorial. In `r987`,
  the SDL controller resumed the modified Absorb Fatigue effect and
  added it at magnitude 4 on Touch. The effect offered no range switch.
  This first controller sequence left class selection underneath the
  crafting pages. `r989` used B to open the class question and exercised
  both answers. `mini968`, `utest968` and `utest977b` passed 15 session,
  19 UI and eight design tests respectively.

## Shop access, equipment condition and visitor saves

* The pc56 regular build at `597535ab4b` passed the exact 3,570 component
  and 2,588 engine inventories in `broad916`, the five `mwtests916`
  Morrowind recordings and 1,099 Python tests in `py916`. `again932`
  loaded the second pc55 exterior save in pc56, repeated 172 actions
  through Continue and reported zero load adjustments. The separate
  pc56 controller and service runs `r933` and `r934` passed on all three
  canvases. They predate the shop changes below.
* In the offline original `native936`, Fire and Steel in Chorrol
  admitted the player while Rasheda offered services. In `night` the
  doors were locked, services had stopped and the player was trespassing.
  In `morning` opening the door cleared trespass before services began.
  In the forced schedule reversal (`verified11`) a service package on
  its own did not clear trespass through a locked door. Unlocking the
  inside door did (`consoleunlock`). All four input hashes matched
  after exit. Keep this access separate from the script's public flag.
* `r930` refused the daytime customer and `r937` still refused that
  pre-change save with an already arrived shopkeeper. The private
  build in `r939` loaded the same character with 499 gold from `r924`.
  At staged hours 10, 22 and 10, IsTrespassing returned 0, 1 and 0.
  The interior and exterior doors (0231C4 and 0231AB) were unlocked,
  locked and unlocked. Rasheda offered five dialogue buttons during
  business hours and no services overnight. `mini937b`, `mini938`
  and `mini939b` passed 23, 24 and 25 focused tests respectively.
* In `r939` an Iron Longsword (000C0C) at 25% condition drew an offer
  of 1 gold at Mercantile 24. Cancel preserved the item and balance.
  At 25 the offer was 3. Accepting left 502 gold. The buy list showed
  the worn sword for 9 alongside a new one for 37. This purchase
  discount was corrected after the comparison above. `mini929` passed
  67 tests. These amounts describe that character and shop.

## Voiced escape, dialogue history and the Invest topic

* At `eafbe2266b`, the pc55 sanitizer inventories matched the regular
  ones. `saneng780` passed 2,575 engine tests with leak detection.
  `sanct780` passed 3,566 component tests with leak detection disabled.
  Both used ASan and UBSan.
* `escape888/verification.json` passed with pc55 and its matching
  resources, sound enabled and driver `bd7fd1b170`. New completed all
  67 segments and saved outside in 7,235 actions. Continue started a
  fresh process, loaded that save once, exercised both maps, the travel
  prompt and journal, saved again and quit in 172 actions. The two logs
  cover 192 and 32 screen captures with no UI text or image diagnostics.
  The exterior quicksave digest before Continue was
  `cb991d86149d1c3f680f01d58d734691978a8d65195a544b3a5dd231c40a70f5`.
  Identity, appearance, cell and quest stages (100, 20, 88) matched.
  All 264 load adjustments cleared deferred lock flags. The local map
  check counted 4,298 outline pixels inside the explored area and zero
  outside. The blue marker test measured 0, 139 and 0 pixels.
  `again931` used the second save for a third process on the same build.
  It passed all 172 actions with zero load adjustments.
* `r903` resumed the earlier pc54 exterior character after the two
  mud crabs had died. The wait refusal was still present. After eight
  hits killed slaughterfish 06C64F, travel to Anvil Castle Gate took
  23.403 game hours. The quest notice opened A Door in Niben Bay.
  The test runner missed the last save receipt by starting its wait
  after the log entry. `r909` reopened the actual file in a new process,
  saved and reloaded again. Both saves selected 0133BF, stage 10, with
  16 dated notes. The icon and body in (51,196)–(829,471) matched the
  original journal capture pixel for pixel.
* The network-isolated original sessions `native908` and `native922`
  exited normally. Each rechecked four original files. With Angalmo,
  the available buttons at 10, 12.5, 18.5 and 21.5 hours numbered
  4, 2, 2 and 4. Persuasion and Goodbye remained during both meals.
  `r915` matched the counts using staged hours. `r913` and `r919`
  checked the gray heard topic before and after quickload. `r902`
  played the installed Rumors reply. `r920` repeated the service, class
  and crafting screens with the new availability checks.
* In the original, Angalmo offered Invest (0AA285) at Mercantile 75
  with 999 gold. At 74 the topic was absent. In `r924` the installed
  reply 0AA28C played with its matching voice and lip file, took 500
  gold, added 10 disposition and incremented miscellaneous statistic 16.
  Both games showed 499 gold and a merchant limit of 1,300. The
  characters had different initial dispositions. F9 in `r924` restored
  the same amounts and kept the investment option hidden.
  `mini923` passed 63 focused tests. The new unloaded-reference case
  failed on that build in `mini925a`, then passed in the 64-test
  `mini925` run with the capture change.
* In `native922` and `r928`, the player could sell weapons to
  Angalmo at Mercantile 50 but not 49. In `r928` he bought Iron
  Longsword 000C0C for 10 gold and sold it back for 30. At 100 both
  builds showed a limit of 1,800. F5 and F9 in `r928` preserved that
  limit, the investment of 500, both swords and 479 gold. `mini926`
  and `mini927` passed 65 and 66 tests respectively.
* The other numbered runs here also used private builds and disposable
  profiles. `r905` opened both magic altars and the birthsign, class
  and race menus from the console. In `r910`, edited Health,
  Aggression and the Tutorial update survived F5 and F9. `r918`
  and `r921` added and equipped an Iron Longsword, learned Water
  Breathing, saved, reloaded and removed both. `r921` also selected
  the spell and checked the last row after reload. The console rejected
  a malformed count and a gold record in place of a spell. The final
  inventory held 108 gold and zero swords of that type. `mini917c`
  passed 62 focused tests.

## Alchemy, reference selection and death

* On pc55, `replay855` passed all 24 base scenarios. With the installed
  add-ons, `dlc855` passed nine each at 1280×720 and 960×720. The scaled
  Save 2 capture preceded its notice. After `792b6f2c0b` waited for the
  notice, `dlc896` passed all nine scaled scenarios. `check896.json`
  combines the 24 base logs with six separate service and perk logs
  from `r811` and `r812`. All 51 installed layouts appeared on each of
  the three principal canvases without text or image diagnostics.
* The following probes used private development builds and disposable
  profiles. `mini876` and `mini877` passed 366 and 367 focused tests.
  `r886` opened the service and crafting menus. In `r894`, mixing
  Apple and Pear previewed Restore Fatigue for 5 points over 20 seconds.
  The created potion appeared in inventory after F5 and F9. Its second
  save held REFA, magnitude 5, duration 20, weight 0.2 and value 13.
* The isolated original in `native883` reported Valen Dreth at 16 health
  and the player at 80 with no gold, Tutorial stage 10. All four original
  inputs passed the final digest check. `r890` exercised console history,
  scrolling, deselection and inventory. In `r900` the live queries
  matched both health values, gold and stage. Selecting base 025200
  cleared the previous target. The next position query reported no
  selection. Selecting 14, querying Blunt and saving then succeeded.
  `mini885` and `mini899` passed one and two console tests respectively.
* In the original, automatic Load after death kept the world in color.
  Cancelling opened tinted Pause. In `r893` the female Khajiit hit a
  skeleton mismatch on death. After `e90f19d741`, `r895` reloaded and
  saved alive. With the automatic Load presentation in `4e005772f4`,
  `r898` repeated the death, cancellation, second Load and save. The
  world sample at (28,188)–(145,758) measured 0 tint on automatic Load
  and 1 on Pause, manual Load and confirmation.
* From the pc54 exterior checkpoint, `r892` defeated the second mud crab
  and saved. A slaughterfish (06C64F) remained in combat. Travel was
  still blocked. `r897` loaded that save and reproduced the refusal to
  wait. It exhausted the approach time before reaching the fish.

## Quest history, movement and prompt checks

* At `eafbe2266b`, `broad780` on pc55 matched both unfiltered inventories
  with 3,566 component and 2,575 engine passes and no skips.
  `mwtests780` passed the five Morrowind recordings. `py780` passed
  1,096 Python tests and `boundary780` passed 13 boundary checks.
  The [identity audit](M2-FORM-IDENTITY.md) documents the separate
  check of the worldspace arguments used by quest conditions.
* `native849` confirmed the guild basement sleep tint with normal
  activation. In `native854` the original single-button script message
  used Done. A nearby enemy blocked waiting. Under attack from a placed
  rat the player could open Guide to Bravil but could not use a repair
  hammer or mortar. At the surface of the water in Tamriel (19, −8)
  the original allowed waiting. Below the surface, it displayed the
  refusal with Ok and the breath meter. Both isolated sessions closed
  with the four original input hashes unchanged.
* Private runs `r859`, `r864` and `r867` checked submersion,
  dismissal and surface waiting on wide, standard and scaled canvases.
  The positions were staged. In `r862` and `r868`, a jump followed by
  Wait hid the lower HUD behind the refusal. The meter fractions before,
  during and after were 0.192, 0, 0.192 on scaled and 0.185, 0, 0.185 on
  wide with add-ons. Both cancelled a 24-hour wait at four hours and
  quickloaded. The saved clock deltas including gameplay were 4.086 and
  4.073 hours, respectively.
* `r863` resumed outside from the pc54 title course. Six axe hits
  defeated mud crab 06C927. The combat observer then found a second
  living mud crab (06E407) approaching from another cell. The previous
  travel refusal after killing the first crab was consistent with this
  combat state. `r866` timed out waiting for the second crab to arrive.
* For the changes in `47d200ba3f`, `mini873` passed 54 dialogue and
  quest tests. `r874` ran a private build with the retired layout removed.
  With a diagnostic command file, the test staged
  MG05A, MS39 and MG08MagesStaff in Anvil, changed inventory and inspected
  the notice, journal and map after each update. F5 saved A Mage's Staff.
  The probe switched to Fingers of the Mountain, Part II before F9.
  The restored quest body and icon matched the first page pixel for pixel
  in (51, 196)–(829, 471) at 1280×720. The second F5 retained 034E14 and
  19 dated entries in TQST, including the three new stage notes.
* The earlier controller checks in `replay780` and `dlc780` chose Leave
  and expected removal. The marker remained visible. The revised replay
  verifies Leave and Cancel before selecting Remove. `escape825` stopped
  at segment 25 because the observer directed the player east with the
  remaining rat still west of the tunnel. `1aa161171e` covers both paths
  and still requires both deaths. Its 71 Python UI checks passed.

## Quest contacts, expansion assets and rest

* At `14d6052177`, `saneng752` passed all 2,570 engine tests with
  leak detection. `sanct752` passed all 3,564 component tests without
  leak detection. Both used ASan and UBSan and matched their inventories
  with zero skips. `dlc760` passed 27 scenarios on pc54 with the ten
  installed add-ons, including the missing-file clipboard comparison.
* The following runs used private development binaries. `again810`
  continued from the second save of `escape760` with 172 actions, one
  deferred door lock applied, 4,298 nearby outline pixels and zero in
  unexplored paper. Marker placement and removal measured 0, 139 and 0
  blue pixels. The door and world destination kept 281 and 176 icon
  pixels next to the text. The earlier occluded markers failed this check.
* The installed master supplied 49 quest icons through the Shivering
  Isles texture archive. `r815` exposed the missing icon on arrival.
  `comp816` and `comp818` passed three tests each. In `r819` the Worn
  Dark Mace and Dark Mace had icons in the smaller installed sets.
  `r822` used a staged position near Bravil, declined and accepted travel
  to Anvil Castle Gate, autosaved and arrived after 22.54 game hours.
  The notice and journal for A Door in Niben Bay had the same icon.
  The map centered on the Strange Door, including after F5 and F9.
  `r825` switched to Deliver the Amulet and back on the 4:3 canvas.
* `comp823b` passed nine relocation tests. `mini830` passed 14 quest
  tests. `r829` used staged quest and inventory changes. At stage 150 of
  MG05A, taking and removing the book moved the marker from the Grey Mare
  to Teekeeus and back. MS39 showed Felen Relas and Selena Orania. With
  the unfinished staff in inventory, MG08MagesStaff selected the staff
  recovery text and directed the player to Raminus Polus.
* `native831` compared Angalmo's bed, the guild basement, jumping,
  combat, and the MG05A stage 150 notice with an isolated original save.
  The original session ended before the subsequent map capture. Both
  processes returned zero and the four input hashes matched.
  `r832` incorrectly allowed sleep in Angalmo's bed. `r837` tested
  separate trespass dialogs for waiting and sleeping. In `r840` and
  `r841`, membership allowed waiting and sleeping in the basement
  while the personal bed remained private. The bounty stayed at zero.
  HUD meters disappeared behind the dialogs and returned on dismissal.
  Only `r841` synchronized the air check with the actual jump. The wait
  request in `r840` reached the game before takeoff.

## Voiced playthrough and province map

* `escape760/verification.json` passed on pc54 at `14d6052177` with
  the paired resources, Oblivion.esm and the read-only course observer.
  The first process ran from New through all 67 segments without reloading,
  saved outside and quit through the menu. The second launched at the title,
  used Continue, checked the menus, saved again and quit. The driver recorded
  7,235 and 125 actions respectively, including waits and captures. The
  original quicksave SHA-256 was
  `a924f4772bc64c8abe4b5501ca3a4c0a71d75f7af3597578dd281648cfdb1d3c`.
  Both saves matched Aya's identity, appearance, exterior cell and stages
  100 (Tutorial), 20 (Deliver the Amulet) and 88 (Charactergen). All 264
  load adjustments consumed deferred door lock flags. The lock states and
  levels matched. Neither run emitted a UI overflow or missing image.
* `native803` compared the original province map at Bravil, Cheydinhal
  and Kvatch with the exit view in `native786`. Matching the installed
  Cyrodiil texture at 720p gave displacements of (121, 727), (437, −88)
  and (−1228, 696) pixels. Including the two corner cells of the WRLD
  rectangle fits all three within two pixels. `mini804` passed seven
  travel tests. The private `r804` exit view differed from the original
  by 3–4 horizontal and 5–6 vertical pixels in twelve sampled patches.
  The earlier local map check counted 4,298 outline pixels at the exit
  and zero beyond the explored area in that run.
* In `native803` Shift-click on Castle Anvil and a normal click both
  opened the travel question. No stayed on the map and Yes arrived at
  Anvil Castle Courtyard. The isolated game and launcher exited with
  status zero and the four source hashes matched. In `r805` Shift-click
  on Anvil Castle Gate and Return both offered Yes and No. Escape returned
  to the map. These probes used different destinations.

## Local maps and waypoint controls

* `dlc752` passed all 27 scenarios with ten add-ons on pc53. The
  pc54 replay `replay771` passed all 24 base scenarios. `check800.json`
  combines those 24 logs with the six service and perk probes `r765`
  and `r766`. The probe executable replaces the session object for
  setup and observation. All 51 installed names appeared on each of
  the 1280×720, 960×720 and 1024×640 canvases, with zero diagnostics.
  This measures visible layouts. It does not cover every possible
  action, item, state or add-on.
* In the original, `native763` and `native764` compared the local map
  at (47073, 82958) and (49000, 85000) near the sewer exit. Moving
  1,927 by 2,042 world units shifted the artwork by about 181 by 191
  pixels at 720p. The title changed from City Isle to Waterfront
  without crossing a cell boundary. The private builds below predate
  integration of the region reader, so still show Wilderness.
* `r778` exposed structures below ground. Keeping the depth texture
  from the colour camera restored occlusion. `r791` and `r792` showed
  matching outlines with reverse Z on and off. Discard the early
  `r789` captures, which still showed loading art. `short788` passed
  nine focused map tests. `r794` then removed the crowns of paged trees
  from the map, leaving the rocks, path and shoreline visible.
* With the original game paused on a map, `native786` checked the
  Sewers label, Shift-click on the province map, confirmation and
  Shift-click on the local map to move and remove the marker. The
  isolated session quit cleanly and all four source hashes matched.
  `r791` exercised creation, Escape, quicksave, quickload, movement
  and removal. The same flag occupied 139 blue pixels before and after
  quickload. `again795` used the save from `again759` with the private
  map build and the expanded Continue replay. It found 3,994 outline
  pixels near the exit, none outside the explored area and 0, 139,
  then 0 blue pixels at the click. The new save passed comparison with
  zero load adjustments. The 68 UI script tests passed in `test795`.
* `native633` showed the prison in full colour behind the birthsign,
  class and level-up screens. The earlier voiced run showed sepia behind
  the sign and class. `comp797` passed 18 focused UI component tests.
  The first private driver `gear797` failed before launching the game.
  Its corrected run `r799` checked the class tutorial, specialization,
  class creation, sign confirmation and level-up against the full-colour
  world. The installed master supplies nine level-specific descriptions.
  Level two uses its `sLevelDefault` text because `sLevelUp2` is absent.

## Saving and returning to the exterior

Both regular builds below matched their full test inventories with zero
skips. Each also passed the 13 game-boundary checks and the five Morrowind
recordings for boot, menus, magic, rest and wait. The component sanitizer
run `sanct694` at `ed6d48293c` passed 3,563 tests with ASan and UBSan.
Leak detection was disabled for that component run.

| Build | Revision | Components | Engine | Python | Evidence |
| --- | --- | ---: | ---: | ---: | --- |
| pc53 | `062118978d` | 3,564 | 2,568 | 1,093 | `broad752`, `py752`, `mwtests752` |
| pc54 | `14d6052177` | 3,564 | 2,570 | 1,094 | `broad760`, `py760`, `mwtests760` |

* `escape731` on pc52 used 7,199 inputs in a single voiced run from
  New through all 67 segments. It saved outside, quit in-game and loaded
  the same file from a fresh title. Strict comparison after Continue
  failed. Loading cells just to restore pending package locks expanded
  the reference count from 64,890 to 88,967. Four actors also saved
  stale last-valid positions. Keep this failure with its original build.
* `again757` restored the original count. `again759` on the private
  build with both fixes loaded the earlier save, exercised the exterior
  pages, saved and quit. Its input still had the old actor positions.
  `again760` started again from the newly written save and passed strict
  comparison with zero adjustments. The player was Aya, with Tutorial
  100, Deliver the Amulet 20 and Charactergen 88. This isolates the
  repair. It does not verify a full run created by the repaired build.
* In the original game, `native750` checked a fresh character, the first
  note, quicksave, quickload and attempts to use the shortcuts in menus.
  Private runs `r751` and `r755` exercised deletion feedback, the
  journal and Pause, then a real HUD save and reload. `r756`, `r756b`
  and `r756c` checked paused shortcuts at all three sizes. In `r761`
  the quicksave notice left the center of the screen unobstructed.
* `replay752` captured a focused spell before its effects appeared.
  `match769` repeated the keyboard, pointer and resize checks on the
  same save, waiting for each tooltip to appear before advancing.
  `replay760` captured a still-open reset dialog over the keyboard
  bindings. `replay771` passed the wide New check on that build with
  a bounded wait for the dialog to close. The placement and binding
  comparisons are unchanged.
* In the original executable, `native764` selected Tutorial while
  Deliver the Amulet was open. Completing Tutorial at stage 100 cleared
  Active Quest across a quickload. The current list retained Deliver
  the Amulet. Both stage 20 notices offered only Continue and the active
  page then contained all three notes. Private runs `r749e` and `r749f`
  exercised the controller and keyboard quest switch, Map and return
  to the list. After the completion fix, `r770b` repeated the selection,
  completion, F5, F9 and two notices. The objective count stayed at zero
  across the load and became one after stage 20. The initial `r770`
  inherited an unrelated wait-menu expectation. All 11 focused quest
  guidance engine tests passed in `short770`.

## Title, journal and message boxes

`dlc694` passed 27 scenarios on `pc52` with the ten installed add-ons.
`saneng694` passed the exact 2,567-test engine inventory at `963dab47bd`
with ASan, leak detection and UBSan. The following UI checks used
private development executables and isolated profiles.

* `native736` launched without saves. `native743` continued from a copy
  of its first autosave, later deleted that copy and returned to the
  five-button title. Both runs preserved the original inputs. `r740`,
  `r741b` and `r741s` checked the empty list at the three display sizes.
  `r748b` deleted the only slot, displayed the deletion receipt and
  empty row, returned to the title and opened New. The source quicksave
  digest was unchanged.
* The gold arrow measured 31 pixels across in `native480/local480`.
  `r738`, `r738b` and `r738c` measured 31, 31 and 34. Unexplored paper
  matched the local map texture. Checks rejected the earlier journal
  background and the earlier 20-pixel arrow. In `native743`, selecting
  a current quest opened Active Quest. Completed quests used Back.
  Its initial autosave reported Tutorial stage 10 with no journal row.
  After setting stage 15 it listed that note. Keep that specific
  autosave separate from testing the first live journal or a quicksave.
  In `r747`, `r747b` and `r747c`, Enter opened Active Quest from Current
  Quests and Backspace returned to the list. Both header crops matched
  the directly opened tabs at all three sizes.
* `r745` read 1,241 MessageBox calls (725 distinct prompt and choice
  combinations) from installed script sources including the add-ons.
  It created an interactive box for each, rendered it at the six sizes
  below, navigated the choices and checked the last button's return
  index. All 7,446 layouts fit the display with no text or image
  diagnostics. The tallest used 55% of the screen. Live prompts
  included the longest vampire dream and the nine-way Knights relic
  exchange. This uses literal script strings before variable expansion.
* `r732e` targeted a living rat in the prison. Its name was visible and
  neither normal nor direct activation opened dialogue. Activating the
  dead rat opened the loot window.

## Notifications, theft, equipment and options

`pc52` passed all 24 base scenarios in `replay694`. With service and
mastery screens from the corresponding instrumented build, `check726.json`
covered all 51 visible layouts at each of the three sizes, with no text
or image diagnostics in 30 logs. The following checks used private
development builds. Their numbers identify local runs in `build/uiwork`.

* `r735b` exercised the two-button quest notice for 2,338 nonempty notes
  in the master. `r735bd` exercised 2,475 with the ten add-ons. Each
  used 640×360, 960×720, 1024×640, 1280×720, 1280×960 and 1920×1080.
  All 28,878 layouts kept the page on screen and the title, date, body
  and actions separated. The tallest page occupied under 72% of the
  screen. This checks geometry independently of quest eligibility.
* `native693` and `r699` compared the first three spreads of The Firmament.
  `r727base` and `r727dlc` repeated the six-factor pagination check
  on all three canvases. Each passed 5,322 and 7,494 layouts respectively.
  The Shivering Isles archive supplied the missing Madness and Amber
  illustrations. The developer book 088935 requests
  `Book/Vehk_201x325.dds`, absent from the installed files.
* `r702` and `r706` covered tapping sneak, firing down to zero arrows,
  drawing again empty and separate item transfer notices. `ctrl709`,
  `ctrl709b` and `ctrl709c` checked the eye and crosshair with both
  controller clicks. `native718` and `r729c` checked Angalmo at full
  health, hostile after a hit, out of focus and targeted again.
  In `r729c` his health changed from 76 to 69.34 and bounty rose to 40.
* `r708c` and `r708` covered the theft hand and reloading while sneaking.
  `r711` declined and then served a two-day sentence, acknowledged two
  skill losses and reloaded. `escape720` closed and reopened the chest at
  segment 9 before taking its contents. `native718` retained a detected
  pickpocket attempt across four days and reload. A second reference of
  the same base could still be searched. `r721` and three focused engine
  tests in `world728e` checked the refusal and saved history.
* The options comparison against `native718` in `r722b` placed the seven
  gameplay rows within four pixels of their original vertical positions.
  `r723` checked the resolution legend. `r726` checked the three detail
  cycles and the resulting settings, including migration from the two
  previous shadow and blood choices. `r727v` and `r727s` exercised the
  revised replay, allowing for the video page to finish repainting.

`escape714` reached Baurus at segment 62. Sending an extra controller
cancel during the change of speaker opened Pause. On `pc52`, `escape730`
resumed before the conversation and reached the sewer bridge. The second
goblin blocked the crossing. After fighting both, `escape733` was stopped
by the low-health notice. `escape734` handled that notice, defeated the rat,
saved outdoors and quit normally after all 147 remaining inputs. Its full
course result was false because the earlier title, voice and character
creation expectations precede its starting save. `test734` passed all
26 course tests.

In a fresh process `continued734` passed 119 actions including Continue,
the save digest and live-state comparison, journal and player pages,
another quicksave and Quit. Only 164 deferred door-lock markers were
consumed at registration. The locks, appearance, cell, identity and stages
100, 20 and 88 matched. These runs cover the end of the route from saves.

## Books, character choices and the return through the sewers

The `pc52` build started at `6b539a1e29`. Its resources report
`3336ca87dc` after a HUD comment and two test route changes. The
unfiltered `broad694` inventories matched all 3,563 component and 2,567
engine cases, with no failures or skips. `py695` ran 1,086 Python tests,
`boundary695` passed 13 checks and `mwtests694` passed the five Morrowind
recordings. The earlier `pc51` add-on run `dlc607` passed nine scenarios
on each canvas. The sanitizer job `san607` passed 2,566 engine cases
at `469b81bc8b` with leak detection and 3,558 component cases at
`568781952e` without it. Both ASan and UBSan inventories matched.

The following focused checks used development links with a private
in-process driver. The corresponding original-game captures, saves,
screens and logs remain local in `build/uiwork`.

* `r608`, `r608c` and `r609` exercised inline names for player-made
  spells, enchanted items and potions through quickload. `mage610`
  and `r610` checked the effect rank gate against `native592`.
  `r621b` rejected enchanted repairs at 49, allowed them at 50 and
  charged one weapon per gem from 67 to 217 to 300. `native617`
  charged one per gem from 2066 to 2216 to 2366. `r646b` tried these
  menus during rat combat. The sigil stone and gem stayed available
  while alchemy and repair were blocked. `r628c` checked the Welkynd
  and Varla Stone prompts, magicka recovery, multiple depleted weapons,
  inventory debits and quickload.
* `sign613` checked all 13 birthsigns on each canvas. `native633` and
  `r642` covered sign order and confirmation. `r644` attempted an eighth
  major skill, then cancelled and returned to the draft. `r647` accepted
  the custom class, saved, checked its name, attributes and seven majors
  in the save and reloaded. `r645` checked the scaled level screen,
  attempting a fourth choice and replacing a previous selection.
* `native648` and `native658` varied the player's level with Angalmo.
  With Speechcraft 15 the observed quotes were 14, 17, 30, 57, 123,
  205 and 300 at levels 1, 2, 5, 10, 20, 30 and 40. The estimate in
  `pers661` and `r661` is approximate. `r673` and `r676` exercised
  controller input including two bribes costing 28 total, starting
  a round, disabled rotation and an early attempt to leave.
  `native675` showed a one-button PC notice for all four promotions.
  `r677` and `r679` checked that notice and the illustrated controller
  variant respectively.
* `r684` found 18 blank layouts and 235 failures. After the book changes,
  the wide and standard `r690` and `r690b` checks ran 5,322 layouts
  for 887 base books apiece. The scaled `r689c` check ran 7,494 layouts
  for 1,249 books with ten add-ons. All three finished with zero blank
  layouts or failures. Three base image references and one add-on
  test-book image could not be resolved from the loaded files. No
  substitute art was introduced. `r687` exercised Take on a placed
  poster and `r683` used a controller. After `r689` exposed stale AI
  for four placed actors deleted by Thieves Den, `ref692` and `r692b`
  checked the override, save and reload.
* `escape672` lost sight of a rat behind the wall at segment 8.
  `escape680` passed that checkpoint. `escape681` drifted off the rolling
  logs at segment 39. The voiced `escape703` from `e39_681` reached the
  chest and was interrupted by the low-health notice at 46.
  `escape707` from `e46_703` collected the staff, handled stages 72
  and 73, healed, defeated the shaman and reached 49. `escape704`
  exposed two closely spaced turns at segment 20. `escape713` from
  `e20_704` passed those turns and the next segment. `test713` passed
  24 course checks. These retries used `pc51/play659` and saved
  checkpoints. They do not establish a continuous pass.

## Ledge combat, dialogue and layout checks

* `replay607/verification.json` passed the eight base scenarios on
  `pc51` in wide, standard and scaled profiles. `check655.json` combines
  those 24 process logs with `r631` wide and standard and `r640` scaled.
  Each canvas reached 51 of 51 visible layouts, with zero reported
  image or text issues. The service runs use private drivers linked to
  the regular build. After a single-item offer disrupted the quantity
  test, the scaled driver gave the merchant a stack in a single slot.
  Layout coverage measures presence and diagnostics, not visual fidelity.
* `escape651` reached the segment 17 iteration limit with the player on
  the lower floor and the rat above the wall. `escape660` landed two
  melee hits before knockback put it out of reach. `escape663` selected
  Flare correctly but struck the wall. `escape667` used a jumping cast.
  The voiced `escape671` checkpoint repeated it on `pc51/play659` from
  `e17_651.omwsave`. Both released 0a97df, hit the actor for 5.28, saw
  the death, selected Heal Minor Wounds and quicksaved. The alternate
  `escape664` from `e17_546` used melee on level ground. `test671`
  passed all 21 course tests. The checkpoints were stopped after the
  encounter and are not full-course passes.
* In the voiced `escape629` recording the audience with the Emperor
  stalled. `e49_629` contains 017708 alive at height -7896.3. On
  `pc51`, `escape655` reloaded it and observed a further fall to -8194.8
  without reaching the conversation. In `escape659`, `pc51/play659`
  replaced the scene and world objects in the regular link. It recovered
  the actor once at -990.045, then observed combat death, three dialogue
  topics, the birthsign menu and stage 50. The observer reads position
  and health. Neither test modifies actors or sets quest stages.

## Equipment, services and voiced checkpoints

`pc51` pairs the executable and resources marked `469b81bc8b`. The
regular build began at `5437a70f0a`. The intervening changes concern
the test route. `broad607` matched 3,558 component and 2,566 engine
tests to their respective inventories with no failures or skips.
`py607` passed 1,084 Python tests. `mwtests607` passed the five
Morrowind runs for boot, menus, magic, rest and waiting.

* The voiced `pc50` replay `escape611` crossed the eastern pillar
  from the failed segment 19 checkpoint. `escape614` resumed at
  segment 67, cleared the bend, reviewed the character, reached the
  exterior, saved and quit. The checkpoint lacks log events from the
  beginning of the course. `out614` ran 119 actions in a fresh process.
  Continue restored Aya, the Warrior class, the same birthsign and
  stages 100, 20 and 88 for MQ01, MQ02 and Charactergen.
* `escape612` started from New and followed the second patrol rat
  south of the level floor. `escape623` traced the obstruction near
  (-4401, 1869). `escape625` replayed that save, passed both waypoints
  and both rats and entered the Natural Caverns. The focused observer
  suite failed the new case before the correction and passed all
  20 tests afterwards. These runs do not establish a continuous exit.
* `r631/standard` used a private driver linked against the regular
  build. The recording acknowledged the first-use notices, selected
  custom skills, opened the book and equipment tools, negotiated,
  bought one alembic for 84 gold and trained five times. It paused and
  resumed the lock, closed it with the mouse, visited both altars,
  chose three attributes and reached the underwater meter.
  `r630/wide` encountered a single item first and missed level-up
  after the input sequence diverged. `r622/wide` used extra input
  at the lock on an incremental build.
* In the isolated original game, `native617` showed the disabled
  enchanted repair row, Journeyman notice and successful repair at
  skill 50. A 150-point gem raised a staff from 2,066 to 2,216
  and returned to inventory. While a rat was attacking, waiting,
  hammer repair and alchemy were blocked. Recharging from a filled
  gem, using a Varla Stone and creating a sigil weapon succeeded.
  The game exited normally and all four source hashes matched.

## Crafting, equipment and journal prompts

`pc50` passed eight recordings at each of the three sizes in
`replay581`. The focus comparison now follows the centered page after
the safe-zone adjustment. The original crop included changing scenery.
The threshold is unchanged. `saneng558` passed all 2,566 tests with
ASan, UBSan and leak detection. `sanct558` passed all 3,550 with ASan
and UBSan. The sanitizer configuration and component build marked
`315ddd421e` and `a5363736ca`. Both inventories matched without skips.

The following local recordings used incremental development binaries
and a private fixture driver. Original-game observations used isolated
profiles and installed data. These checks cover specific transactions.
The integrated build has separate acceptance gates.

* `native556` covered the tutorial, Amulet and Whodunit? prompts.
  `r568` showed separate entries, switched to Whodunit? and retained
  the selected quest after a quicksave and reload. The later note
  offered Continue once the quest was already active.
* The mortar checks compared both novice and master equipment across
  five skill values. At skill 5, Apple and Pear yielded Restore Fatigue
  5 points for 20 seconds with the master mortar in `r563`. At skill
  100, `r564b` with all four tools showed 27 points for 86 seconds and
  a 1-point, 1-second negative effect. Both mixtures survived reload.
  Intermediate apparatus bonuses are approximations. `r569` showed
  3 seconds of paralysis and 8 points of damage for 30 seconds.
  `r570` covered a missing mortar and reopening with one.
* `native570` and `r572` covered the unarmed, dagger, bow, staff and
  already-poisoned cases, including cancellation. `r575` covered empty,
  partially filled and full soul gems. `r585b`, `r588` and `r591b` checked
  enchanted weapons, arrows, armor, clothing, jewelry, automatic potion
  values and poison effects against `native570` and `native584`.
  The two-button poison prompts in `r591` were within two pixels of the
  original heights at 1280×720.
* `native592` covered all five captured soul tiers. The original Fire
  Damage strike at 3 points for 6 seconds cost 18 charge and 180 gold.
  A petty soul rejected it. A lesser soul allowed 16 uses. Chameleon,
  Feather and Fire Shield matched the observed apparel magnitudes
  across all five tiers in the focused calculation tests. `r604` checked
  missing item, soul, effect, funds and name, removal of a constant
  effect and creation of a 20% Chameleon cuirass for 1,300 gold.
  The altar closed with one success message. `py607` passed 1,084 tests.

`escape566` and `escape573` exposed tutorial timing and greeting errors.
The player menu and bow stage checks now account for the numbered
menu events, and the observer reacquires Baurus for his final greeting.
`escape598` resumed before that conversation and passed the class and
Amulet choices. Separately, `escape577` from segment 65 executed all
151 actions through the exit review and outdoor save. Its full-course
expectations for earlier stages were unsatisfied. `out577` used 119
actions in a fresh process to verify Continue, the save fingerprint,
Warrior class, birthsign and stages 100, 20 and 88.

## Compass, notifications and menu scripts

The `pc50` executable and resources report `315ddd421e`. Configuration
started at `9d7885e7e3`, before two replay changes. In `broad558` all
3,550 component and 2,566 engine cases matched the inventories with zero
failures or skips. `py558` passed 1,080 Python tests. `mwtests558` passed
the Morrowind boot, menu, magic, rest and wait recordings.

* The previous `pc49` build passed eight scenarios per size with
  Oblivion.esm. `replay506` covered wide and standard. Scaled Continue
  timed out during that run, then `replay547` passed the scaled suite
  with the same binary hash. `dlc506` passed nine per size with the
  installed ten plugins, including the missing-files prompt.
  The earlier sanitizer inventories in `saneng506` and `sanct506` passed
  2,564 and 3,548 cases respectively with ASan and UBSan. Leak detection
  ran for the engine only. The configuration and component start markers
  were `623fdbcb00` and `ec37dad5f8`.
* `hh518cmp.png` and `n516.jpg` compare the prison compass and local map
  with the installed game. Its NorthMarker rotates the interior by −45°.
  The old orientation failed two focused cases. `unit517b` passed three,
  including fog from a save with different north. `north516` and
  `north517` exercised the map at wide and scaled sizes. `r520` and
  `r520old` checked the default spell on New and the older unselected
  state after loading. `new521`, `new521a` and `new521s` used the PC
  margins with the title and HUD. `r522` captured the autosave notice.
* The isolated original sessions `native523` and `native536` quit and
  each rechecked four source hashes. `rating523b` passed 18 cases.
  `r527` compared the displayed equipment ratings at two skill sets.
  `r530c` checked the bow, sword, hammer and arrow icons in sequence.
  `r538` checked the stacked item and skill messages against the original.
  `r541` and `r551` exercised filtering, disabled ingredients, unknown
  effects and creating the selected recipe.
* The following runs used isolated builds and private fixtures.
  `r537` captured Tutorial 75 in the world and 78 over the player menu.
  `r544` reached 70 by activating the lock. `r552` opened pause and
  Options while picking the lock, checked the disabled Save action,
  cancelled Quit, resumed, closed, reopened and loaded the earlier save.
  `r557` exercised both SDL controller paths after an earlier attempt
  sent input during loading. `r555` reached persuasion stages 110, 120
  and 130, then reopened the minigame. `unit552` passed six focused
  input, map and menu cases.
* `escape532` stopped on a delayed input in the voiced opening.
  `escape546` reached the west patrol from New. `escape560` replayed
  its save with the nearer attacker handled first and reached segment 20.
  After an earlier missed greeting in `escape554`, the private
  `escape561` checkpoint reached Baurus and the class notice, selected
  Warrior and resumed dialogue. `class561.omwsave` retained class
  0x23787 and creation flags 15. The two Amulet dialogs in this build
  included three journal entries. These were separate runs.

## Character sheet and sewer checkpoints

* The `pc49` executable reports `39664f452d`. Its configuration marker
  `revision506` is `623fdbcb00`. An inventory test still expected the
  earlier alias count after the unarmed icon was added. `9b88dcfe81`
  checked both icon aliases against the supplied texture. The corrected
  `broad526` inventories passed 3,548 component and 2,564 engine cases
  with zero skips. `py506` ran 1,076 Python tests. `mwtests526` passed the
  Morrowind boot, menu, magic, rest and wait recordings.
* The sound-enabled `escape512` and `escape519` title courses stopped in
  the northern room. From the corresponding saved games, `escape518`
  and `escape524` passed the fight and reached the next wait. In
  `escape525` the stairs deflected a straight walk past the chest.
  `escape529b` started at the preceding checkpoint with `pc49`. It
  reached the chest, transferred eight item types, equipped both pieces
  of armor and the axe, drank the potion and saved. These were separate
  checkpoint runs.

## Saves, controls, maps and character sheet

The regular `broad472` inventories matched all 3,548 component and 2,564
engine cases with no failures or skips. The configuration marker
`revision472` is `5d82724c58`. The `pc48` executable and resources report
`d5f8334543`, including the intervening replay change. `saneng472` at
`5d82724c58` passed 2,564 engine tests with ASan, UBSan and leak detection.
`sanct472` passed all 3,548 component cases with ASan and UBSan, with
leak detection disabled. `py472` passed 1,069 tests. `mwtests472` passed the Morrowind boot, menu,
magic, rest and wait recordings.

* `dlc472/verification.json` passed eight scenarios at each of the three
  display settings with the ten installed plugins. `replay472` passed
  seven per size with the master alone at 1280×720 and 960×720. The
  1280×800 run captured a stale frame while typing the name. After
  `7cdfaa0961` waited for a visible change in that region, `replay498`
  passed all seven scaled scenarios on the same executable.
* `r485b/wide/slots` checked two new slots, overwrite, delete, load,
  the pause receipt and untinted scene previews in a disposable profile.
  `r495/wide` and `r500/scaled` ran Continue, controller and keyboard
  navigation with the input and map changes. The prison atlas showed the
  three expected district markers. `unit501` passed eleven focused engine
  cases covering quest guidance and profile bindings. These runs used
  incrementally linked candidates after `pc48`.
* `native502` recorded the installed game's character sheet, hovered Blade
  row and statistics pages in an isolated offline profile. The game quit
  normally and the four source hashes in `rechecked` matched. The focused
  tests in `r503`, `r504` and `r505` checked the square skill artwork, the
  two details below the illustration, grouped statistics and scrolling.
  `r509` supplied five faction ranks through a private probe and exercised
  the first, last and intervening guild rows.
* `escape479` reached the descent before a patrol displaced the player.
  `escape497` started at the preceding save and reached Natural Caverns.
  The sound-enabled run `escape499` stopped at the east tunnel because the
  first waypoint was already reached when the observer became ready.
  With `e1fd52260e`, `escape510` replayed the same starting position,
  reached the second waypoint, confirmed both patrol deaths, entered
  Natural Caverns and saved. It was stopped at the next encounter.

## Title and character editor checkpoint

The `pc46` executable and resources identify `3025b2e688`. The
configuration marker `revision435` is its parent, which differs only in
these two handoff files. All four XML inventories below matched exactly
with no failures or skips. The sanitizer rows have different revisions.

| Local evidence under `build/uiwork` | Build | Passed |
| --- | --- | ---: |
| `broad435/components-tests.xml` | Regular | 3,545 |
| `broad435/openmw-tests.xml` | Regular | 2,564 |
| `saneng435` | ASan and UBSan, leaks on, `3025b2e688` | 2,564 |
| `sanct435` | ASan and UBSan, leaks off, `ee25ce414b` | 3,547 |

`py435` passed 1,064 Python tests. `mwtests435` passed boot, menus, magic,
rest and wait with Morrowind. `replay435/verification.json` passed six
scenarios at each size with Oblivion.esm. The earlier `audit436.json`
combines the `39a955e341` replays and service probes across 38 logs.
It counted 51 of 51 installed layouts at each size without a reported
text or image fault. This measures visible layout names only.

The original executable ran in a private offline copy under `native441`.
Its menu captures include the title and pause prompts, credits, options,
load, character creation and the first tutorial notice. The private
process quit normally. The input game profile and its saves stayed
outside the copy. The comparison media are local only.

The continuous runs `escape416`, `escape432` (voice enabled) and
`escape452` stopped at the raised grate, the escort corner and the
southern patrol, respectively. From preceding saves, `escape450`
climbed the grate and quit outside, `escape455` passed the corner and
stage 54, and `escape462` passed the timber post, killed the patrol
and entered the west room. The last two checks were stopped after
the affected sections. None certifies the continuous course.

## Quest, controller, dialogue and service checks

The local evidence below is under `build/uiwork`. Screens from private
probes use `audit117/{standard,wide,scaled}`. The probes can supply a
location, items, stages, skills or a menu entry. They exercise the live
widgets and saves separately from the continuous input course.

| Check | Evidence | Result and boundary |
| --- | --- | --- |
| Quest lifecycle | `quest395run.log`, `finished396.omwsave`, `stages399.json`, `journal399run.log`, `paged399`, `stage400` | Whodunit? ran through stages 10, 15, 20, 30, 50 and 100 with the key supplied. The notices distinguished updates from completion. The stopped quest appeared in the completed list. Paging and returning from details kept the selected row visible. A second quest exercised long text. |
| Timed icons | `meters401`, `spells401`, `light401`, `shield401`, `gills401`, `combined401` | Three scroll effects, simultaneous wedges, player pages, quicksave and quickload. |
| Names | `craft409run/game/process.log`, `named409run.log`, `named409`, `replay411` | A controller named a potion made with apple and carrot. One named potion was present after reload. The separate controller-only character scenario checked cancelling a draft, case changes and the autosaved male Imperial. |
| Speaker camera and merchant | `orrin417b.jpg`, `sixty420run.log`, `baurus423run.log`, `sleeper425run.log` | Compared the installed game's barter backdrop. Checked standing and sleeping Angalmo, and Baurus beside a seated player. At the boarding house the third choice led from INFO 022B13 to 022B16, a stage 25 notice, both actors standing and a stage 30 save. `state423.console` verifies the save only. This run staged entry to the house. |
| Missing files | `dlc407`, `missing431/*/proof.json` | The earlier ten-plugin sweep passed 15 scenarios. A private build with the admission fix opened the resulting saves with only Oblivion.esm at all three sizes. Copy returned the ten names in saved order and spelling. Escape returned to the title, with unchanged save hashes. |
| Menus and progression | `suite433run.log`, `scaled434run.log`, `saved433.console`, `saved434.console`, `traded434.json`, `advanced434.json` | A probe linked against the regular `39a955e341` libraries selected Magic and all seven magic majors. It exercised reading, repairing, mixing, Sigil Stone, recharge, persuasion, barter, quantity, training, spell sales, a chest, a lock, both altars, an effect editor and the underwater meter. Opening a panel alone does not verify its transactions. |

The merchant's first stack differed between the two runs. Selecting one
item bought an alembic for 84 gold or a mortar and pestle for 42. From
5,000 starting gold, five lessons costing 300 through 340 left 3,316
and 3,358 respectively. The level-one saves had Mysticism 35, five
lessons and five progress points. A probe then advanced Alchemy six
times. Resting opened Level Up. Selecting Intelligence, Willpower and
Endurance resulted in 50, 31 and 41. Both level-two saves retained
Mysticism 35 and one point of progress. The lesson count reset and
Training was enabled again.

At `2bb613d6b4`, `broad411`, `saneng411` and `sanct411` matched
3,545 component and 2,561 engine tests without failures or skips.
`replay411` passed all 18 scenarios. The `39a955e341` regular
inventories in `broad426` passed 3,545 and 2,562 respectively.
`mwtests411` and `mwtests426` passed Morrowind boot, menus, magic,
rest and wait. `preview436.json` combines the 18 earlier replay logs
with the two later probe runs. All 51 installed layout names were
visible at all three sizes with zero reported text or image problems.

## Player menus, dialogue and markers

The private runs here use an isolated profile with the installed master.
Probes supplied spells, items, quests or a starting location. The test buttons,
turns, menu responses and save/load requests went through the running game.
The early meter and bracket trials used a private binary with a resource
version warning. Repeat them on the paired build before accepting those visuals.

| Feature | Evidence | What the checks covered |
| --- | --- | --- |
| Startup | `mouse360`, `pad363`, `scale363`, `titleproof363` | No highlighted command at rest. Keyboard, mouse and D-pad selected the expected buttons. The test rejected the old highlighted Continue image. |
| Effects and player tabs | `meters348.xml`, `meter349run.log`, `brackets351.xml`, `brackets351.png` | Timed spell sectors shrank after F5 and F9. All twelve installed HUD bracket tracks loaded. F1 through F4 moved the brackets between player pages. |
| Waiting | `index356.xml`, `basetime356`, `trial356`, `saves358.console` | 66 focused tests. A five-hour wait took 18.11 s before and 4.39 s after in the private build. Player and quest state matched. Different input timing changes the clock and AI state. |
| Lockpicking | `picks368run.log`, `verifylock368.console`, `keyproof368.console`, `persistlock368` | Two broken picks, one opened lock, and an unlock with the Skeleton Key. The opener and the retained key survived a reload. |
| Wheel and speechcraft | `eight368.png`, `portrait369run.log`, `turn369grid.png`, `settled369`, `models369.xml` | All eight quick keys. Four persuasion choices returned to Start with disposition changing from 45 to 43. The installed mesh/controller suite passed 27 tests. |
| Multi-target maps | `atlas374.log`, `allflags380`, `inside380`, `home380`, `label383`, `up383` | Seven Mages Guild flags on the atlas at midday. In Chorrol, six routes shared one exit and Teekeeus had a separate marker. At minimum zoom the view fit the canvas. The correction in the next run restored the player center when zooming in. Page Down and Page Up identified the basement and the town. |
| Quest updates | `places383run.log`, `tracer385run.log`, `guestcheck385.console` | Entering stage 20 directly left the guests disabled. Starting with 10 and 15 enabled the guests. Matilde's reply advanced stage 20. A tracked quest offered Continue only. The alternate run also offered tracking. Five actors were enabled with five local objectives. The first staged save omitted the key. The repeat supplied the installed key and passed the stage, life, item and reward checks. |
| Door labels and zoom | `doors380run.log`, `doorhover380`, `far387`, `near387`, `door387` | A pointer over the prison door showed its destination. Page Down selected the manor living quarters. Home cleared selection. Zoom in after reaching the minimum in the manor brought the player back to the center. |
| Moving speaker | `follow387run.log`, `entry387`, `choice387`, `afterdialogue387`, `guestcheck387.console` | During the opening greeting Matilde moved into position. The camera followed her, the first reply advanced the contract, and the stage 20 save passed the independent visitor check. |

The PC build reporting `69a7b0acd5` used the C++ changes through
`67efbb5987`. The regular `broad334` and sanitizer `sanct334` and
`saneng334` inventories matched 3,536 component and 2,555 engine
tests with no failures or skips. Leak detection ran on the engine tests.
The paired `replay347` sweep covered five
scenarios at each of the three display settings. `mwtests347` passed
the Morrowind boot, menu, magic, rest and wait recordings. The last two
used a copy of the boot save. The focused UI builds above also include
later changes.

The first dungeon replays covered different routes. `escape372` needed a
health notice dismissed and a sidestep at the west patrol. The one-use
scroll struck scenery in the caverns. `escape391` reloaded before that
fight, lined up the shot and inflicted 20 damage with the scroll. Flare
finished the fight, Heal Minor Wounds restored health to 80, and F5
succeeded. `escape382` needed a sidestep behind the column in segment 15.
`escape390` replayed that encounter from the preceding save, passed all
five waypoints and saved unaided. Each checkpoint proves only its own
route. `verification379` checked 84 Continue inputs and compared 88,841
reference rows. Rebuilding the pending door-lock list cleared the transient
marker on 100 doors. Their identities, lock state and level matched.

## Input, spells and effects

The focused runs below used the installed English master, an isolated
profile and private desktop builds. Test instrumentation positioned the
player and supplied items, spell access, actor values or quest prerequisites.
Inputs after setup used the actual menus, bindings, combat and save system.
Evidence names refer to local files in `build/uiwork`. No saves or assets
are required in the checkout.

| Feature | Local evidence | Result |
| --- | --- | --- |
| Charm | `absorb309run.log`, `proof307.console`, `proofarea307.console` | Touch added 12 disposition. Reload showed 57. A second area scroll added 24 for a total of 81 with two separately saved timers. |
| Bound items | `bound305`, `keys308run.log`, `compare308.console`, `testoff308`, `teston308` | Sword and cuirass survived F9 and expired independently. Saving after both expired preserved the original equipment and slot 3. Pressing 3 restored the Detect Life apparel. |
| Absorb | `paired309`, `proof309.console`, `speech309`, `ended309` | The same five-point effect appeared on both actors. Speechcraft was 20 across a reload and returned to 15 on expiry. Assault incurred 40 bounty. |
| AI effects | `timed310.xml`, `timed311.xml`, `scroll311.xml` | Focused rules tests cover Calm, Frenzy, Rally and command ownership. |
| Scripted scroll | `script312run.log`, `outside312`, `finished312`, `checkring312.console` | Zero Visibility reached stage 40 outside Aleswell. Wearing the ring inside protected Luck. The inn and conversation advanced stages 50, 60 and 100. The family was visible and the journal complete on reload. |
| Grab | `grab313run.log`, `dropped313`, `independent313.console`, `padgrab313` | Z lifted a helmet, release moved it and F9 restored the saved position. Keyboard rebinding went from Z to K and back. |
| Telekinesis | `tele314run.log`, `teleproof314.console`, `teleloaded314`, `pushed314` | Cast on a shield beyond manual reach. Pull brought it closer, the 40-foot effect had 52 seconds left on reload, and a second grab pushed the shield away. |
| Conversation | `portrait319run.log`, `face319`, `wheel319`, `completed319`, `glow319` | Angalmo's face stayed visible through all four persuasion choices. Disposition went from 45 to 42. Detect Life returned on leaving dialogue. |
| Open | `census323run.log`, `start326run.log`, `check326.console` | Both a projectile and a touch scroll opened the target. The Unwelcome Guest failed at Alteration 5 and opened the level 12 chest at 26. The saved lock state was unlocked. |
| Powers | `tower327run.log`, `check327.console`, `summonproof327.console`, `next330run.log` | The Tower Key opened a level 40 lock, stayed spent after F9, and Ancestor Guardian summoned a ghost. The remaining 58 seconds were legible after reload. A full day's wait renewed the power. |
| Installed magic | `installed314.xml`, `timed325.xml`, `installed327.xml` | Resolution covered 307 scrolls (112 self, 91 touch, 104 target), 311 offered spells, racial and birthsign powers, stone and vampire abilities. Resolution alone does not establish each gameplay outcome. |
| Inventory | `owner329.console`, `replay329/wide`, `replay331/standard` | The original comparison found red hands on all four starter items only before Continue. The corrected first load and reload passed the image check. |
| Riding | `horserun332.log`, `ride332.xml`, `seated332`, `dismounted332`, `eye332` | The mounted player loaded the horse's idle, forward and reverse rider tracks. Reload restored the mount. Activate dismounted and walking resumed with normal first- and third-person tracks. |
| Wait | `trial333`, `trialcancel333`, `proof333.console`, `crosscheck337` | The 24-hour wait advanced the date. Cancel after four ticks preserved four hours. The independent clock check corrected a stale output path in the first check. The three prison replays clicked Cancel, used F5/F9 and reopened the clock. |

## Integration checkpoints

The regular `broad306` and sanitizer `sanct306` and `saneng306`
inventories matched 3,531 component tests and 2,552 engine tests with
zero skips on the C++ code at `ba1f55a9e7`. ASan and UBSan ran with leak
checking on for the engine tests and off for components. The paired
`pc41` release build reports `ae8792f152` after a script-only change.
`mwtests322` passed the Morrowind boot, menu, magic, rest and wait scripts.
`replay322` passed 12 runs across three display profiles. Its starter-item
images exposed the later ownership correction above.

`audit323.json` matches the installed menu list and HUD reticle against
17 selected logs at logical sizes 1280×720, 960×720 and 1024×640.
All 51 names were visible at each size. This is cumulative evidence from
different saves, builds and focused runs. It predates the sibling overlap
check. The scaled captures in `scale316run.log` include custom class,
sleep, level-up, underwater breath, perk, book navigation, item selection,
recharge, haggle, stack quantity, training, spell purchase, lockpicking
and both altars. `pairs329` contains 28 comparisons to local original
captures. Its inventory images still show the old ownership issue.

## Earlier runtime evidence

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
| Locks | `lock100cases/{labels,modals}.jpg`, `lock99pick`, `lock99needs` | Instrumented lock ratings, keys, picks, ordinary and inaccessible doors |
| Controller options | `pad101game.log`, `pad104restored`, `pad104sticks`, `ctrl111/controller` | Virtual SDL rumble callback, per-game saved bindings, stick swap and reset. This checks the commands sent to the driver. |
| Prison to exterior | `escape94`, `escape95`, `escape99`, `escape101`, `escape130`, `restart130/compare.json` | Emperor, birthsign, Baurus, class, dated quest notices, review at the grate, tutorial exit, outdoor compass, save, fresh title Continue and resave |
| Combat enchantments | `turn130.log`, `dmgfirst131.log`, `dmgbroken132.log`, `armorhit133.log` | Sigil weapons on an undead soldier and a guard. Observed retreat, sword wear to breakage across reload, armor wear and charge use. |
| Paired service screens | `audit117/{standard,wide}/` | Inventory and container transfers, quantities, reading, brews, soul gem details, repair, recharge, sigil stones, both altars, skill notices, persuasion, haggling, barter, training and spell purchases at 960×720 and 1280×720. |

Run `scripts/oblivion_ui_regression.py` with a matched executable and
resources. `replay96` passed the nine fresh processes for New, Continue
and focus at 1280×720, 960×720 and 1280×800 with 1.25 UI scale. All 12
page regions matched on reload. These runs end in the prison. The focus
course visits all 20 tabs, resizes the window and exits with focus on a
spell. The later `replay125/verification.json` covered New, Continue,
focus and controller at 1280×720 and 960×720. All eight runs passed.
The entry date survives a change of day and reload. For in-game checks
use `OPENMW_OBLIVION_UI_AUDIT=1` to log visible menu text and image
counts, canvas dimensions and overflow diagnostics.

Set `OBLIVION_UI_DATA` to the local Data directory to include BSA-backed
layout checks in `components-tests`. The `sanct90` ASan/UBSan component
run passed 3,475 tests with leak detection off. The installed archive
checks include 63 nonempty programs at three aspect ratios. Four more
files contain only comments. The `profile27tests` regular inventories
passed 3,477 component and 2,528 engine tests without skips, before the
latest lock, controls and quest work. `mw28*` covered Morrowind title,
Balmora boot, save/reload, magic, rest and wait with both expansions.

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

### Additional installed-menu checks

The `inventory180.console` scan matched layout receipts for all 50 menu
names in the installed master list across different builds and saves.
It includes the optional safe-zone guide. Each menu may have more states
than the scan exercised. Set `OPENMW_OBLIVION_UI_SAFE_ZONE=1` to display
that guide. With the UI audit enabled, visible tiles with unresolved image
paths now produce a separate diagnostic. The replay rejects these as well
as text overflows.

| Course | Evidence | Observations |
| --- | --- | --- |
| Quest dates | `dated147`, `amuletdaylist`, `amuletrestored` | An entry earned on the 28th kept its date after reloading on the 29th. |
| Character and guild | `class158.log`, `level169.log`, `dive183.log`, `sleepgame180` | Custom class art, levels 3 and 4, wait to rest transition and a sleeping NPC's dialogue and persuasion portrait. |
| Timed equipment | `bound144`, `dual178`, `bound179.log` | Bought Bound Bow and Bound Cuirass. Cast both with instrumented Conjuration, saved with both equipped, reloaded and observed separate expiry and clothing restoration. |
| Breath | `dive182`, `dive183.log`, `underrestored`, `denywater`, `drownafter` | A level increase on land left the meter hidden. Underwater wait was refused, the partial supply survived F9, and surfacing restored 18.1 seconds. |
| Captured souls | `petty184`, `drops185.log`, `loose185`, `retrieved187` | A Longsword of Soul Embers kill filled one gem from a stack. Recharge restored five points. A second captured soul survived dropping, saving, reloading, picking up and resaving. |
| Recharge choices | `brews195.log`, `star191`, `star196run.log`, `blackservice199` | A rat filled Azura's Star. Recharging emptied it and a second rat filled it again. After reload a human soul filled a black gem instead. Recharge consumed only that gem. |
| World items | `spellstack`, `readscrawled`, `brew190`, `brewtaken190` | Picking up a blank spell scroll grew its stack. The readable note offered Take. A dropped custom mixture retained its effects after F9. |
| Vampirism | `three208run.log`, `natural207`, `hungry208`, `hunger200run.log`, `fed202` | Added the disease, waited three days, slept and saw the first dream. A later dream increased the penalties. Sun damage paused in menus. A separate seeded run on a sleeper offered Feed, Talk and Cancel. The quest consumed the feeding once across F5 and F9. |
| Ownership | `owner209run.log`, `owner209save`, `owned209f9` | The red hand followed the owned part of a split stack and an enchanted weapon after reload. |
| Arrest and prison | `fine216run.log`, `jail220run.log`, `served225run.log`, `chey225run.log`, `guard226run.log` | Automatic arrest, unaffordable fines, payment, resistance, jail, evidence, lockpicking out and serving time in two towns. |
| Statistics | `stats229run.log`, `sleep231run.log`, `gain237run.log`, `vamp240run.log`, `wait244run.log` | Scroll and reset the statistics tab. Save and reload after a sentence, a wait, a meal, brewing, capturing a soul and feeding. The counters share storage with GetPCMiscStat. |
| Vision | `hunters210`, `vision212run.log`, `renew212`, `expired212`, `timed212.xml` | Hunter's Sight cost five magicka. The room brightened and a sleeping NPC showed LifeDetected. The spell expired while an independent worn source remained. Removing that source cleared the effect. Recasting without it cleared both at expiry. Night Eye uses the renderer's ambient boost. |
| Theft and pickpocketing | `guild245run.log`, `pocket246`, `again246`, `panel251run.log` | Bought and stolen copies had separate rows. Taking the guild alembic produced a bounty of 25. Pickpocketing a key brought the totals to two thefts and one pickpocket after reload. The container name and player header fit at both ratios. |
| Closing a gate | `stone252run.log`, `sigilreturn252run.log`, `stoneverify252.console` | Activate at the Kvatch sigil stone advanced Breaking the Siege of Kvatch from stage 40 to 50, showed a dated update and changed the gate count from zero to one. A new process restored the exterior, stone, quest stage and count. |
| Assault | `hit267run.log`, `attack267`, `assault267` | Striking Angalmo produced a bounty of 40 in the HUD and one assault in statistics. |
| Horse | `horse266run.log`, `return269run.log`, `steer271run.log` | The red horseshoe preceded a bounty of 250. A fresh load of `riding266` restored the rider, one stolen horse and the bounty. Forward, steering, reverse and Activate to dismount all moved the expected references. The third-person rider still needs the riding pose. |
| Private interiors | `firstward275`, `wardcaption2751`, `final2761`, `trespass276`, `subtitle278run.log`, `location278` | In Hammer and Axe, F9 after the first warning led to the second warning. The call for guards displayed a bounty of 5. Statistics showed one trespass. Leaving early avoided the fine and re-entry restarted the warnings. A two-line subtitle cleared the shop name at both ratios. |
| Spell attacks | `bolt277`, `prebolt277run.log`, `flare277run.log`, `afterbolt277`, `crimebolt277` | Flare reduced Angalmo's health from 76 to 70. After the fix the reticle showed his remaining health, combat began and the bounty rose to 40. A second cast reduced health to 64 with no second bounty. `cast277.xml` includes the separate reflection, friendly hit and repeated attack checks. |

The first `broad273` inventory passed 3,520 component tests. Two of
2,542 engine tests failed when pickup tried to look up an unnamed permission
global by name. Both failures and the extra NPC and faction cases passed in
`reglob275.xml` (36 tests) after resolving the value by form. `visit275.xml`
passed 92 engine tests. `captions278.xml` passed 13 installed and synthetic
menu tests. These focused checks predate subsequent controller changes.

`replay229/verification.json` passed all 12 title, character, resume and
input runs on `pc36` (`38fb189bad`) at 960×720, 1280×720 and 1280×800
with 1.25 UI scale on the last. The controller and keyboard checks include
the expanded statistics tab. `pairs203` contains local comparisons with
original captures. `pc33` passed Morrowind boot, menu and magic in `mw190*`.
The first rest and wait runs lacked their starting save. Both passed in
`mw197*` with the boot quicksave. `broad212` verified 3,515 component tests
and 2,533 engine tests against their exact inventories, with no skips.
That build predates the new prison and statistics work.

The `sanct185` ASan/UBSan component inventory passed all 3,511 tests
with leak detection disabled. It includes the updated v135 wire checks
and bound-item hotkey rules. It predates the image diagnostic and
shared-reference pickup work. `check150` passed 11 bound-item engine
tests. Follow the [build workflow](../../.codex/skills/openmw-build-test/SKILL.md)
for the current inventories.
## Earlier input attempts

The segmented input runs from `escape52` through `escape130` reached
daylight. They used extra live input and copied quicksaves between
attempts. Resume near the Emperor with `ready49phase4.omwsave`, after
class selection with `class88.omwsave`, or at the grate with
`grate101.omwsave`. Include the matching read-only observer in the
content list. The 76-action grate run used `journal125`. After a separate title
launch and Continue, `restart130` matched identity, appearance and stages
100 (Tutorial), 88 (Charactergen) and 20 (Deliver the Amulet).

`escape236` started two segments before the exit on `pc34`, using
`western65_229` and the corresponding read-only observer. All 128 actions
passed. The scenario failed its extra expectation for Charactergen stage
30, which preceded that save. A new process restored the exterior save
through Continue. `restart236/compare.json` matched appearance, identity,
cell and all three quest stages. `escape240` exposed a separate test issue.
A character with full health consumed the potion in segment 10 and the
observer waited for health to rise above maximum. Check consumption and
unchanged full health separately from healing an injured player.

The through-door target used the red arrow outside the sewers. The nine
guidance tests in `guidance116.xml` also covered direct targets.
See `escape760` above for the subsequent continuous playthrough and
fresh Continue. No individual page check certifies every class, race,
plugin, locale or input device.

## G7 Quick-key wheel with matched input

Three isolated runs used the same Miriel prison quicksave from
`replay1705/wide` (`5a69732b90d0`) and the installed base game.
Each focused Sack Cloth Pants on the Apparel page, held 1, and
released it to bind slot 1. Controller Y then opened the wheel
on that item. Right and A reassigned the same item to slot 2,
X removed it, and B dismissed the wheel. Holding 2 and releasing
it behind Pause left the slot empty. In Magic, holding and releasing
3 bound Eye of Fear (047ADF). F5/F9 restored the spell's HUD icon
and the save contained only slot 3. The slot 1 item had been
moved and removed before this save.

| Viewport | UI scale | Outer rim bounds (left, top, right, bottom) | Center x |
| --- | ---: | --- | ---: |
| 1280×720 | 1.00 | 937, 226, 1202, 492 | 1069.5 |
| 960×720 | 1.00 | 617, 226, 882, 492 | 749.5 |
| 1280×800 | 1.25 | 898, 251, 1194, 548 | 1046.0 |

All eight targets and the caption were visible in each viewport.
At 960×720 the wheel obscures most of the player preview's face.
The archived `native1706/wheel.png` held 1 in Apparel on the
original PC executable at 1280×720, with a different character.
Its wheel center is approximately x=752. The current keyboard
wheel sits about 318 pixels farther right. This confirms the
wide placement difference with the same input method. The
original executable was not relaunched for this check.

The `quickkey-wheel-*-04` folders and
`quickkey-wheel-review.jsonl` in `build/evidence/b-01b1e0a2d8`
retain the captures, action results and save checks. The preceding
attempts retain a missing observer dependency, an unsupported
absolute SDL pointer command, and empty Weapons captures before
the replay settled on Apparel. All 104 UI driver tests passed.
The placement difference remains open in the M19 plan.
## Milestone G visual coverage review

| Required scene or state | Reviewed evidence | Remaining acceptance |
| --- | --- | --- |
| Interiors, ruins, caves, clutter, doors and traps | [M8 scene and asset audit](M8-STATIC-RENDERING.md#official-content-audit) and [M19 sewer opening and exit](M19-UI-EVIDENCE.md#frozen-m19-integration) | Current matched geometry-presence, depth and occlusion evidence for the whole gallery. |
| Exterior terrain, vegetation, water and transitions | [Weye exterior catalog](M9-EXTERIOR-WORLD.md#g8-weye-exterior-scene-catalog) with two fixed-build cold pairs | Original-game pairs, other biomes and conditions, and the full aerial depth sweep. |
| Time of day, weather, interiors and effects | [Anvil Chapel](M10-ENVIRONMENT-MEDIA.md#g3-anvil-chapel-daylight-to-night), [Hunter’s Sight](M10-ENVIRONMENT-MEDIA.md#g4-hunters-sight-onset-and-expiry) and [D4 weather power](SHIVERING-ISLES-PLAYTHROUGH.md#manipulate-weather-after-the-succession) | Full lighting and weather matrix, original exposure, other particle families and portal states. |
| Actor appearance, equipment, movement and lip motion | [Arena claymore](M11-ACTORS-ANIMATION.md#g1-arena-claymore-swing-in-both-camera-modes) and [Rohssan](M11-ACTORS-ANIMATION.md#g2-rohssans-shop-greeting) | Race/sex and armor matrices, representative creature transitions and matched original capture of the focused scenes. |
| Music, ambience, positional sound, voice and video | [Fort Nikel mix](M10-ENVIRONMENT-MEDIA.md#g6-fort-nikel-combat-music), Rohssan’s greeting, earlier title and loading visits | Full ambient and sound-class matrix, other playlist transitions and alternative speech conditions. |
| M19 menus, HUD and interaction | [M19 audit](M19-UI-EVIDENCE.md#frozen-m19-integration) covers 51 layouts at three sizes, with original pairs for 47. [G7](M19-UI-EVIDENCE.md#g7-quick-key-wheel-with-matched-input) adds a held-number and controller replay. | The [M19 completion plan](M19-UI-COMPLETION-PLAN.md) retains the wide placement difference, the four unpaired layouts and additional interaction and input comparisons. |

The candidate was `c270683446` with source fingerprint `395b8d4e8800`
and runtime SHA-256 `3024206cb56d`. The integration run passed all
3,592 component tests, 2,672 engine tests with installed Oblivion data,
1,235 ASan/UBSan ESM4 component tests with leak detection disabled,
and 1,218 Python tests. See
`build/evidence/b-01b1e0a2d8/milestone-g-integration-01/verification.json`.

The voiced normal-input replay started at New and reached the third
escort ambush. Its Gameplay menu set difficulty to −82. The archive pairs
for the title and race confirmation match pixel for pixel at 640×360.
The Emperor dialogue, inventory, Natural Caverns and rolling-log trigger
also show the expected choices or targets. Actor placement and camera
framing differed in some pairs. See `milestone-g-opening-pair-1.png`
through `milestone-g-opening-pair-6.png` in the evidence root.

In `milestone-g-new-continue-01`, automated movement stalled at
section 55 while a low-Health tutorial prompt was open. Return dismissed
it. Healing and jumping were additional ordinary inputs that cleared the
stair. Assassin 017752 killed the player in section 56 while the driver
waited for stage 52. The engine exited after the death, so the result
has exit code 0 and incomplete actions. The reproduced prompt and
ordinary interventions are in `milestone-g-segment55-observation-01.png`
and `milestone-g-interventions.log`.

The focused recovery `milestone-g-escort-recovery-02` cold-loaded
`milestone-g-new-continue-01/course/retained-saves/3-0093-Quicksave.omwsave`
(`4ebc3784b114`) before the stair. The separate profile used the engine's
default difficulty of 0. The escort killed assassin 01770C before
the stair, the player reached stage 54 with full Health, and later took
the Amulet and confirmed the class at stage 88. In section 65 the player
remained near (−807.7, 355.4, 6614.2) while rat 066A04 attacked at the
sewer step. Added ordinary healing and jumps did not clear it. The rat
killed the player. The smallest retained restart is
`milestone-g-escort-recovery-02/course/retained-saves/3-0021-Quicksave.omwsave`
(`60a167240c38`), at waypoint 11 with 102.04 Health before the stall.
Keep `milestone-g-segment65-observation.png` with that save.

### Section 65 bridge recovery

`milestone-g-sewer-step-recovery-01` loaded a private copy of waypoint 11
(`60a167240c38`) at difficulty 0 on executable `a5fcd898bbe7`. The bridge
observer included the approaching rat 066A04 when aiming ordinary melee
input. The rat hit the player, the player killed it, and the native death
callback credited the player. The route passed the former stall at waypoint
13 and reached waypoint 15 at (−615.17, 350.29, 6609.46) with 89.59 Health.
Keep the run's `process.log`, `waypoint-11-restored.png`, and
`resume65.json` with the original quicksave.

### Section 65 western-rat recovery

The same run reached the north landing and repeatedly changed direction
at x ≈ −905 while approaching rat 0666A7 on the floor below. An ordinary
F5 retained `milestone-g-sewer-step-recovery-01/west-landing/Quicksave.omwsave`
(`67c439f7709b`). From a cold load of that save,
`milestone-g-sewer-step-recovery-02` kept its approach toward the rat
while descending. Native melee credited the player's kill of 0666A7,
and the route entered section 66 at difficulty 0 with 89.59 Health.
Keep the second run's `course/process.log`, `course/west-landing-restored.png`,
and `resume65.json`. The first run was stopped after retaining the smaller save.

### Section 66 lower-bank recovery

The route after the western rat sent the player straight into a raised
bank at (−599.40, 1030.14, 6433.00). An ordinary F5 retained
`milestone-g-sewer-step-recovery-02/lower-bank/Quicksave.omwsave`
(`d220ceb2f2b8`). A fresh load in `milestone-g-sewer-step-recovery-03`
used the navigator's 11-node route to find the slope back onto the bank.
Ordinary input reached the recorded route near (−460, 244, 6526) with
89.59 Health. `course/process.log` records the nodes and movement.

### Recovered sewer exit and Continue

The same normal-difficulty replay completed MQ01 at stage 100, reached
the exterior with MQ02 at 20 and character generation at 88, and quit
through the menu. Keep `milestone-g-sewer-step-recovery-03/exterior-earned/Quicksave.omwsave`
(`a8d4805950d4`) and the before-exit quicksave (`ca34f934d4a9`).

A fresh process loaded the exterior quicksave exactly once through
Continue. Aya's appearance, class, birthsign, cell, and quest stages
matched. The restore applied 65 deferred door locks. The local map
showed the exit outlines and the placed waypoint appeared and cleared.
The native receipts, input logs, and map captures are in the run's
`course` and `continue` directories.

The current candidate still needs a completed title New through Continue replay.
The prior pc68 success remains historical evidence. The full visual
contract remains open.

The title run `milestone-g-new-continue-02` was stopped at section 1.
The inherited Gameplay menu inputs changed difficulty from 0 to −82.
The normal course still visits and captures the Gameplay menu. It now
leaves the slider at 0 and rejects a nonzero difficulty change in the log.

### Section 41 cavern patrol recovery

`milestone-g-new-continue-03` started at New, kept difficulty at 0,
and reached the cavern patrol with 80 Health. The first two healing casts
released. A modal then blocked further cast input, and the driver stopped
after eight attempts. Keep the preceding quicksave
`course/retained-saves/3-0073-Quicksave.omwsave` (`89887321548e`) and
`course/scenario.json`. The title replay retained 72 receipt-matched saves.
The Python integration run passed 1,217 tests in `g-normal-python-integration-01`.

The patrol driver now makes one cast attempt and samples the game again.
If a modal has paused play, the next action dismisses it with Return.
`milestone-g-cavern-patrol-recovery-02` loaded the retained save at difficulty 0,
credited Aya with killing patrol goblin 03B543, and reached section 42 at
60.00 Health. The modal did not recur on this replay. All 34 focused UI
tests passed, including the check for prompt dismissal. Keep the earned
`course/userdata/saves/Aya/Quicksave.omwsave` (`53cf17b76701`) from the
recovery.

### Section 42 cavern shot recovery

The cold continuation `milestone-g-cavern-patrol-recovery-03` aimed
through the north wall from the west side of the ledge and exhausted its
movement attempts. From the same save, `milestone-g-cavern-patrol-recovery-04`
followed the recorded approach around the wall, found a clear shot, and
cast scroll 0888BF. Native combat credited Aya with killing goblin 03B541.
The route entered section 43 at normal difficulty. Keep
`course/retained-saves/3-0003-Quicksave.omwsave` (`aa6b02b9d2e5`) and
`course/s42-bolt.png`. All 34 focused UI tests passed. The continuous
title replay remains open.

### Section 45 supplies after reload

The section 42 continuation restored full Health, then stopped at the
supplies check. Its cold profile started Inventory on All, while the
continuous route had selected Potions in section 40. Keep
`milestone-g-cavern-patrol-recovery-04/course/retained-saves/3-0005-Quicksave.omwsave`
(`97e8be9a4754`) before opening Inventory.

`milestone-g-cavern-patrol-recovery-05` loaded that save at difficulty 0,
selected Potions with three controller presses, and consumed Respite and
Sorcery. The observer verified both removals and Magicka restoration.
The player entered section 46 after recovering full Health and Magicka.
Keep `course/retained-saves/3-0004-Quicksave.omwsave` (`b36bc5bcb8a8`),
`resume41.json`, and `course/s45-hands.png` from the latter run. All
1,218 Python tests passed in `g-normal-python-integration-02`.

### Section 55 stair and the final escort gate

The normal-difficulty continuation advanced through the Warrior birthsign
and Charactergen stage 50. Aya killed assassin 01770C, then came to a stop
below waypoint 7 at (1749.19, 7363.74, −1244.76) with 53.49 Health.
An ordinary F5 retained `milestone-g-cavern-patrol-recovery-05/course/retained-saves/3-0041-Quicksave.omwsave`
(`e5a6dd2b30dd`). A forward jump cleared the lip. Both added inputs are
recorded in that run's `interventions.log`.

`milestone-g-escort-stair-recovery-01` cold-loaded the same save at
difficulty 0 and cleared waypoint 7 using the driver's new jump condition.
It entered section 56 with the same Health. Keep the focused
`resume55.json`, `verification.json`, and ending quicksave (`e76303383eb1`).
All 34 focused UI tests passed.

The longer continuation then waited 180 seconds for Charactergen stage 52.
Glenroy did not finish his escort package, and assassin 017752 was alive.
The installed Glenroy script advances stage 52 on completion of the escort
package to marker F. The earlier `milestone-g-escort-recovery-02` had both
assassins dead before the package callback and reached stage 54. Keep
`milestone-g-cavern-patrol-recovery-05/course/retained-saves/3-0043-Quicksave.omwsave`
(`92d077264cfe`) as the current escort reproduction. The earlier normal
sewer exit and fresh Continue remain available for the main campaign.
