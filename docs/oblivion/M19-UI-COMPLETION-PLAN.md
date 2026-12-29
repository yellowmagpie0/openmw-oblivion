# M19 plan for finishing the Oblivion UI

**Start with [the assignment wheel](#1-match-the-assignment-wheel).** The last
integration pass reached all 51 installed layouts. The strongest unresolved
visual difference is the position of the wheel on a wide screen. First get
the same **keyboard** interaction on both games. The old comparison mixes
input devices.

This is a plan for the next implementation session. It records **no new
acceptance results**. Finish one numbered task at a time. The review tables
later in this file tell you what to preserve and how to decide whether
another fix is needed.

- [What already works](#starting-point)
- [Tasks in order](#tasks-in-order)
- [All 51 layouts](#layout-and-interaction-checklist) and [playstyle routes](#playstyle-and-uncommon-routes)
- [Setup](#setup), [focused tests](#focused-checks) and [original-game comparisons](#original-game-comparisons)
- [Integration checks](#integration-checks) and [Morrowind regression](#morrowind-regression)
- [How to finish and hand off](#closing-the-work)

## Starting point

Read [AGENTS.md](../../AGENTS.md), the [M19 requirement](../OBLIVION-COMPATIBILITY-ROADMAP.md#m19---complete-oblivion-ui-and-new-game-experience),
the [controls and course handoff](M19-UI-HANDOFF.md) and the
[frozen evidence](M19-UI-EVIDENCE.md#frozen-m19-integration). Compare the
current branch with these revisions before assuming a finding still applies.

| Revision | What to reuse |
| --- | --- |
| `d2a5d4bec9` | Runtime candidate called pc68 in the archive. Same executable and resources for both menu sweeps, the voiced course and the Morrowind checks. |
| `4e3b2ac950` | Screenshot test correction. It compares the spell emblem inside its ring so the moving bow behind it does not trigger a false failure. |
| `be0d15fb0a` | Results and known differences. These are historical results. Quote this revision when reusing them. |

| Existing evidence | What it establishes | What it leaves open |
| --- | --- | --- |
| 114 base and 120 add-on visits, 36,441 actions and 4,849 screenshots | All 51 layouts appeared for each content list at each of three sizes. Zero reported text overflow, text overlap or missing images. | The log counts visible labels and images. It cannot tell whether a displayed value is true, a button works, or a popup hides another panel. |
| 66 reviewed views per size | Original PC references for 47 layouts. The same original 1280×720 views were used across sizes. | Four layouts have only OpenMW captures. Of 62 pairs, 45 use a reduced original retained from a prior comparison. Some input devices, characters and quest states differ. |
| Third voiced attempt, `escape1713` | 67 segments, 7,237 actions from New through exterior save and quit, then 225 on fresh Continue. Appearance, character, cell and quest stages survived. | Two earlier attempts stopped in combat. Audio events were checked using a null output device. This does not establish subjective mix quality. |
| 3,583 component and 2,633 engine tests in regular and ASan/UBSan builds, 1,170 Python tests, 13 boundary checks, five Morrowind recordings | A regression baseline. The engine sanitizer run enabled leak detection. The component run disabled it. | Use the next build's discovered inventories. Future counts can legitimately change. |

All short evidence paths such as `native1706/wheel` refer to the private
`build/uiwork/` tree. A screenshot name omits `.png`. If the directory is
gone, use the linked evidence for history and the commands below for new
runs. Git contains the drivers and manifests. Supply the game files locally
and generate the saves through the drivers.
A **layout** is one named menu or HUD definition. A **visit** runs one
scenario on one display profile. One visit can exercise many states of
several layouts. A **receipt** is a log line showing a layout was processed.
It is useful for counting layouts, but the visible frame and the effect of
the action still need checking.

### Scope and rules

1. Implement and verify the Oblivion profile with installed Oblivion content.
   Keep Morrowind's menus, fonts, bindings, saves and profile independent.
   Preserve unrelated edits. Use local commits for discrete chunks. Do not push.
2. Use the winning records, menu XML, prefabs, images, fonts, models, video
   and other resources supplied by the user's installed Oblivion data.
   Read through the existing VFS at runtime. No downloaded images, invented
   captions, custom artwork, recreated textures, traced screenshots or game
   data in Git. Never replace files in the installation to make a test pass.
   Diagnostic messages and test inputs are separate from in-game content.
3. Prefer a shipped string or GMST. If the original executable alone supplies
   a value, identify what the files actually contain. Use an existing
   data-derived alternative with the right meaning or document the omission.
   Do not lift text or art from the executable. The retail version number is
   the clearest example. A generic XML version label is not the number.
4. Work on the UI, the state it consumes and the input needed to use it.
   Change a gameplay dependency only for a reproducible blocker to a required
   interaction. Record other discoveries for later. Do not pursue exact
   combat arithmetic, animation work or every combination of playstyles.
5. Trust a working path until evidence shows a defect. Reuse previous proof
   for unchanged paths. Review by **interaction** as well as by layout.
   A single journal layout serves five tabs. A single message layout can be
   a script question, refusal, choice, confirmation or keyboard perk notice.

### Where to work

Paths in the task descriptions are relative to
[`games/oblivion/ui/`](../../games/oblivion/ui/) unless stated otherwise.
`mwgui/` below means [`apps/openmw/mwgui/`](../../apps/openmw/mwgui/).
Use symbol names for navigation because line numbers move.

| Question | First code to inspect |
| --- | --- |
| Which profile supplies this screen? | [`games/oblivion/boot/session.cpp`](../../games/oblivion/boot/session.cpp) `menuAssets()`, `connect()`, `openMenu()`. Follow `mwgui/menuassets.hpp`, `windows.cpp::connectWindows` and `mwgui/windowmanagerimp.cpp`. |
| Which window answers this mode? | `dialogs.cpp::createDialog`, `modewindow.cpp::createWindow`, `playermenu.cpp`, `mwgui/mode.hpp`. A shared controller can own state while an Oblivion panel draws it. Trace what becomes visible before changing shared code. |
| Which value is wrong? | Start at the winning TES4 record or runtime owner. Follow `presentation.cpp`, `windows.cpp`, `recordlabels.hpp`, the page's row builder, then its tile assignment. Never fix a stale value by inventing a second UI copy of gameplay state. |
| Is a tile positioned or styled incorrectly? | `tilemenu.cpp` evaluates XML, expressions, templates and traits. `tileview.cpp` measures, renders, clips, binds buttons and audits. `panel.cpp` manages rows, selection and focus. `menumodel.cpp` resolves installed model layers. `oblivionui.cpp` contains scoped resource aliases. |
| Is an action lost, repeated or leaking to the world? | `games/oblivion/input/{controls,playeractions}.cpp`, `gamepad.hpp` there, `playermenu.cpp`, `panel.cpp`, `modewindow.cpp`, `mwgui/windowmanagerimp.cpp` and the recipient's key, release and controller handlers. Check the active modal first. |
| How is it tested? | [Menu driver](../../scripts/oblivion_ui_regression.py), [layout audit](../../scripts/oblivion_ui_coverage.py), [title course](../../scripts/oblivion_ui_course.py), [input route](../../scripts/oblivion_ui_route.py), [observer](../../scripts/oblivion_ui_observer.py) and the corresponding tests under `scripts/tests/`. |

## Tasks in order

| Order | Starting status | Deliverable |
| --- | --- | --- |
| [1](#1-match-the-assignment-wheel) | Open visual difference | Same-device wheel comparison, correction if reproduced, location and interaction regression. |
| [2](#2-compare-like-input-and-like-state) | Open comparison | Comparable PC title, focus, controls and keyboard perk captures. Preserve working controller behavior. |
| [3](#3-resolve-the-four-missing-original-references) | Four missing PC references | Evidence or an explicit platform-specific disposition for each. |
| [4](#4-check-the-shared-paths-most-likely-to-leak-the-wrong-ui) | Verification needed | Check asset origin, fallback routes, fonts and resize behavior where the visible result is uncertain. |
| [5](#5-close-the-notification-hud-and-journal-transitions) | Verification needed | Close message, HUD and journal state transitions that a layout receipt cannot prove. |
| [6](#6-review-the-remaining-menu-families) | Review against existing proof | Resolve any remaining defects found in the grouped menu and playstyle checklist. |
| [7](#7-integrate-the-candidate) | Integration | Recheck the changed build, Morrowind separation and the New-to-Continue course. Record exceptions and stop. |

If a later task has a directly observed functional blocker, finish the
current bounded fix, then prioritize that blocker over visual polish.
On a clean comparison, record the evidence and move on without a runtime edit.
At each break, leave the task number, tested commit, private run path,
result and next concrete action in the [handoff](M19-UI-HANDOFF.md#current-checkpoint).
Start there on resumption so a resolved difference stays resolved.

### 1. Match the assignment wheel

**Observation.** At 1280×720 the original `native1706/wheel` showed the
eight-slot selector near x=755 while holding 1 in inventory. The OpenMW
`controller/wheel` capture showed it near x=1070 after controller Y. The
controller caption and button hints can legitimately differ. Do this work
before changing any global scale, camera or input settings.

**Reproduce before editing.**

1. Follow [setup](#setup) and [focused checks](#focused-checks). Use the
   same size, open tab and similar items on both games. Keep the mouse away
   from rows. Capture the inventory before holding 1, during the hold and
   after release. Record whether a row was focused. Release can bind it.
   Repeat for controller Y on OpenMW. Include magic on the corrected build.
2. The existing `build_hotkey_scenario` captures the controller wheel, then
   taps numbers. It does not give the needed held-number frame. In a private
   copy of that setup, or a focused addition to it, find the bow row after
   the archery lesson. Use separate `key_down` and `key_up` actions with
   `value` equal to `"1"`. Wait for `quickkeysmenu`, capture the visible
   selection, release and capture the closed state. Use the format already
   accepted by `oblivion_compat.validate_scenario_manifest`. Avoid assigning
   the bow twice or silently changing the later coating and saved-key checks.

   The existing `capture("bow", "inventorymenu")` is the insertion point.
   In a **separate copy** replace the first Y → A → B sequence with the
   following actions. Keep the main controller test intact.

   ```python
   actions.append({"type": "key_down", "value": "1"})
   capture("keyboard-wheel", "quickkeysmenu")
   actions.append({"type": "key_up", "value": "1"})
   capture("keyboard-released")
   ```

   Use the existing `visit` helper with a distinct folder, the same fresh
   profile quicksave and an inspector for these frames. The original
   `inspect_hotkeys` expects controller-only `wheel` and `bound` frames.
   Preserve that inspector on the original visit. The new branch must
   check the visible wheel and its disappearance. If replaying the rest
   of the sequence, use `check_hotkey_save` to verify the resulting slots.

3. Measure the center from the outer ring in the **game viewport**. Record
   left, right, top and bottom of the rim, selected sector, caption and
   nearest obstruction. Compare with a second size, especially 960×720,
   where two different anchoring formulas can agree. Check 1280×800 with
   1.25 UI scaling before closing. Keep native and OpenMW sizes separate.

**Why the position is suspect.** Inspect the XML locally using the setup
below. The checked PC `menus/main/quickkeys_menu.xml` sets
`Quick_key_selector` to x=800, y=275. The center offset is about 200
design units on each axis. OpenMW's `HotkeyWheel::redraw` in
[`hotkeywheel.cpp`](../../games/oblivion/ui/hotkeywheel.cpp) overwrites x
with `hostWidth / scale - 480`. The y position uses the host center.

| 1280×720 example | Approximate center in physical pixels |
| --- | --- |
| `menuScale = min(1280/1280, 720/960) = 0.75` applied to the installed selector | `(800 + 200) × 0.75 = 750`, `(275 + 200) × 0.75 ≈ 356` |
| Existing right-edge calculation | `1280 - (480 - 200) × 0.75 = 1070`, y=360 |
| Original PC keyboard observation | x≈755 |

This is a hypothesis to test. The visible rim, mesh origin and XML rectangle
may have slightly different centers. On a scaled window MyGUI reports a
logical canvas. Convert to physical pixels once. Avoid baking x=755, a
fixed screenshot offset or a global widescreen change into the code.

**Fix only a reproduced mismatch.**

- Trace `PlayerMenu::showWheel`, `keyPress`, `keyRelease`, `onResChange`
  and controller events in `playermenu.cpp`. Inspect `HotkeyWheel::choose`,
  `refresh` and `redraw`. Check installed selector traits before the first
  override. Verify that repeated redraws do not read last frame's overridden
  coordinate as the stock value.
- Prefer the installed anchor if matched captures support it. Preserve the
  necessary mesh-to-image adjustment, label centering, click targets, slot
  rotation, visible bounds, player page and hints. In particular, the code
  sets layer sizes for rendering, so simply deleting all overrides can move
  the caption or hit boxes. Introduce separate device behavior only with
  evidence. Never move all player menus to correct this one.
- Update the existing Python inspections when the expected location changes.
  `inspect_controller` has `wheel-selection` and `stick-wheel` crops relative
  to the right edge. `inspect_hotkeys` has a right-relative title crop.
  Test **position independently** as well as selection changes. A crop
  that tracks the actual wheel without checking its location misses this bug.
  Keep the spell emblem, poison badge and saved `KEYS` checks.
- Add a regression to [`testtilemenu.cpp`](../../apps/components_tests/resource/testtilemenu.cpp)
  or the relevant pure layout helper and [the driver tests](../../scripts/tests/test_oblivion_ui_regression.py).
  The existing `HotkeyWheelBindsAllEightNamedSelectorPosesInSlotOrder`
  checks model poses. Cover screen position separately. Show that the new check rejects
  the old offset using retained frames or synthetic numeric bounds. Define
  a small tolerance based on measured rim and rounding uncertainty first.

**Done when** the location agrees with the supported reference, the caption
and all eight targets remain usable, keyboard release and controller
selection each assign once, Delete/X removes, Back cancels, and releasing
behind Pause never assigns a hidden row. Check the mixed-input bow,
dagger and power sequence across F5/F9. Run `--item-actions` on the
affected profiles. The controller and focus runs are included by default.
Commit the focused change and its tests together.

### 2. Compare like input and like state

Use [the comparison procedure](#original-game-comparisons). A different
camera, moving map, selected item or active quest is a poor reason to edit
a shared renderer.

| Case | Exact comparison | Decision and completion check |
| --- | --- | --- |
| Title and Pause | Empty private profile, saved profile, then Pause in the same cell. Compare settled frames before input, hover, directional focus, first activation, modal Cancel and return. Capture the initial logo separately from the moving map. | Inspect `mwgui/mainmenu.cpp` (`updateGameMenu`, video resize, click handling), `menubackground.hpp`, `tileview.cpp` and `dialogs.cpp`. Verify border and logo proportions, focus, command order, disabled actions and no click-through. New leads when empty. Load remains usable with no saves. Continue leads only with a suitable save. Leave the retail version omitted unless supplied by installed data. |
| Controls wording | Compare PC keyboard mapping with keyboard mapping. Open the same page from the same parent. Check the device heading, direction arrows, column contents and remapped keys. | `deviceName` in `controloptions.cpp` already tries `sKeyboard` then `_keys`. Confirm winning data before changing it. If only Keys exists, document that choice. Check Mouse, Joystick and controller separately. Avoid replacing localized device names with English literals. |
| Skill mastery | Read the same skill book just below the same threshold. Duplicate only the necessary setup from `build_progression_scenario` in a fresh profile copy. It sets Speechcraft to 24 and uses book 02454b. Close once with keyboard or mouse, once with B on a separate copy. Never use a second read of the same consumed skill grant as proof. | `windows.cpp::notifySkillChange` queues a perk. `mwgui/messagebox.cpp` already uses `menus/message_menu.xml` on PC input and `menus/generic/skill_perk.xml` when `joystickLastUsed()` is true. Compare the PC result to `native675/apprentice`. Keep the controller illustration and existing `--progression-actions` proof. Check one gain and one dismissal, correct returned focus and no script response stolen. |
| Focus and device switch | Compare a stationary cursor, first movement, keyboard navigation, pointer takeover, controller input and return to keyboard. Include modal over book or player page, then resume. | Inspect `tileview.cpp` quiet default focus and input changes, `panel.cpp`, `paneldialog.hpp` and `mwgui/mainmenu.cpp`. Ensure Enter can operate the intended default even with no visible highlight. No stale controller glyph, double action or focus on an obscured control. Check existing `focus`, `controller` and `naming` recordings. |

**Done when** each difference is either fixed and retested, verified as
device or content dependent, or recorded as a specific unresolved
difference. Capture the PC mastery case separately from the illustrated
layout. Counting the two pictures as a same-device match would be misleading.

### 3. Resolve the four missing original references

These four shipped layouts already render in OpenMW. A missing original
capture alone does not justify removing a reachable feature. First check the
installed XML and existing PC evidence. Make a bounded attempt in the same
platform and input context if it could change a decision. If the original
PC game has no demonstrated route, record **unpaired** and why. Keep an
OpenMW screenshot, input result and data source. Do not force a hidden menu
open or count an OpenMW picture as original-game evidence.

| Layout and entry point | What to do next | Required result |
| --- | --- | --- |
| `videodisplaymenu` • Options → Video → Resolution | `native1706/enterresolution` stayed on the row after click and Return and showed the widescreen legend. Check the original arrows versus the value separately. Inspect `videooptions.cpp` (`ResolutionList`, `displayModes`, `acceptResolution`). Use an isolated display with two real SDL modes if available. | Verify list scroll, current mode, Cancel, acceptance, return focus, resize and persistence. A single-mode Xvfb run covers opening and closing only. Document a separate list as an OpenMW extension if that is the observed distinction. |
| `xcontrolsmenu` • Options → Controls with controller | Inspect `controloptions.cpp` (`Controls`, `Bindings`, `controllerFooter`), `controllericon.hpp`, `games/oblivion/input/` and the installed `xcontrols_menu.xml`. Determine whether the original PC build exposes that input page. | In the isolated virtual-controller run open mapping, scroll, rebind, check a conflict, cancel reset, confirm reset and reopen. Verify keyboard and mouse bindings survive and the correct button glyph follows the action. |
| `downloadsmenu` • Options → Downloaded Content | Inspect `options.cpp` and `contentoptions.cpp`. Check a base-only load with add-on files present and a load with `--dlc-list`. Distinguish installed from active plugins. | Check the first and last rows, details, scrolling, Return and enabled indicators against the actual content list. This is a local catalogue. Do not implement or use an online store. Check that the extra Options row fits over the title and Pause. |
| `hudsafezone` • opt-in HUD guide | `tileview.cpp::HudView` checks **presence** of `OPENMW_OBLIVION_UI_SAFE_ZONE`. `build_progression_scenario` already opts in. `oblivionui.cpp` resolves a missing white mask to an installed focus texture. | Compare `progression/safe` and a normal HUD, resize and return from Pause. Verify screen insets, no input capture and no guide in ordinary play. **Unset** the variable for the off case. Setting it to 0 still enables it. Keep it diagnostic. |

### 4. Check the shared paths most likely to leak the wrong UI

This is a code and evidence review first. Each item describes a risk.
Open a fix only for a reachable bad result.

1. **Profile selection and ownership.** Trace boot → menu assets → window
   creation → actual visible window for title, Pause, player menus, waiting,
   level-up, character generation, books, loot, merchant services and scripted
   prompts. Compare `mwgui/mode.hpp` with `createWindow` and the registration
   loop in `mwgui/windowmanagerimp.cpp`. Trace `createDialog` separately.
   Some inherited modes are Morrowind-only. Some shared windows are hidden
   controllers. Verify a TES4 caller before adding handlers. Do not remove
   a shared controller just because it has a TES3 layout path.
2. **Exceptions to the new menu path.** Inspect the fallback to
   `SaveGameDialog` in `MainMenu::showSaveGameDialog`, the
   `buttons.size() <= 10` branch in `mwgui/messagebox.cpp`, confirmation
   dialogs, the console and loading/error paths. Establish whether any
   *installed* record or reachable engine flow can hit a legacy presentation.
   For a reproduced case, route it through the Oblivion factory with the
   original callback and selected index. Do not truncate choices, acknowledge
   prompts automatically or rewrite a generic engine error as game content.
   Preserve TES3 behavior when the Oblivion factory is absent.
3. **Asset provenance.** For a wrong image, follow the record path, case
   normalization, XML template, archive order, icon size and VFS alias.
   For a wrong caption, check the winning localized record, then XML
   strings and existing record-derived alternatives. Inspect
   `games/oblivion/boot/{archives,resourcepaths}.cpp`, `oblivionui.cpp`,
   `recordlabels.hpp`, `questtext.hpp` and the label loader in `windows.cpp`.
   A valid texture at a fallback path can still be the wrong picture.
   Test base files separately from an enabled add-on. Verify the actual
   asset origin before adding any alias. Avoid global search-path changes.
4. **Fonts, text and layout.** Check the font registrations in the session,
   `fontmetrics.hpp`, `TileMenu::layout`, `View::render`, `auditText`,
   `messagelayout.hpp`, `booklayout.cpp` and `bookmarkup.hpp`. Exercise
   a long installed name, multiple effects or quest paragraphs, a wrapped
   button, a scrolling row and a scaled tooltip. Inspect the final line,
   focus rectangle and pointer bounds, including after resize. Verify the
   actual text fits without hiding part of an adjacent value. Do not make
   tests green by dropping text, reducing all fonts or silencing the audit.
5. **Input and lifecycle.** Check Enter/Space, arrows, Tab, F1–F4, J,
   Backspace, Escape, mouse wheel/drag, A/B, Start, shoulders, D-pad and
   sticks where the current handoff assigns a function. On holding, releasing
   behind Pause, closing a child, changing devices or reloading, verify focus
   belongs to the visible parent and modal input is consumed exactly once.
   Check `sticknavigation.hpp`, `controllertext.hpp`, `textentry.cpp` and
   the input bindings. The controller alphabet currently cycles Latin A–Z.
   Check keyboard text, deletion and field limits separately. Do not claim
   localization coverage beyond available data and tested glyphs.

**Done when** every observed wrong route, missing asset or layout failure
has a source, a reproducible interaction, a focused regression and a
verified correction, or is listed as an explicit remaining gap. Shared
changes also require the Morrowind checks below.

### 5. Close the notification, HUD and journal transitions

**Follow the data.** For a quest, trace the winning QUST note and selected
entry ordinals → `windows.cpp::notifyQuest` → `questtext.hpp` and
`QuestJournal` → `WindowManager::queueGameNotification` →
`mwgui/messagebox.cpp` → `quest_added.xml` → `mappage.cpp` and
`questguidance.cpp`. A missing source event, a hidden dialog and a stale
journal selection are three different bugs.

- Reuse `new/quest`, `arrest/learn`, `harvest/{picked,current,active,back,restored}`,
  `escape1713/course/deliver*` and `outdoors`. Match the previous journal
  state before comparing Quest added with Quest updated. Check first note,
  follow-up, completion, multiple notes on one stage and a stage with no
  printable note. MQ02:20 and MQ01:100 are existing examples in
  `notifyQuest`. Every real note should appear once in order. Never create
  a blank quest row to display future targets.
- Check icon, heading, date, body, expanded action names after remapping,
  Continue and the optional second action. Dismiss without tracking, then
  test choosing the other quest when available. Verify which quest owns the
  active page and compass, including after Back, F9 and completion. A selected
  completed quest must not silently pick an unrelated open quest on load.
- Review `mwgui/messagebox.cpp` queue, paused prompt, selected button and
  script-result handling. Put Pause over an existing choice and resume it.
  Verify a queued quest or perk dismissal never supplies an answer to a
  script. Check the first and last button of a long shipped question and
  a one-button refusal. For stateful actions, Cancel must have no side effect.
- Review `mwgui/hud.cpp`, `tileview.cpp::HudView`, `hudbrackets.cpp`,
  `hudmeter.hpp`, `compass.cpp`, `liveeffects.hpp` and `windows.cpp`.
  Inspect world activation, ownership, reticle/eye, bars, weapon/ammo,
  poison, selected spell, timer icons, breath, area name, subtitle and
  top-left feedback. Check an existing transition with simultaneous
  elements. Verify a message is absent before the event, visible after,
  clears naturally and does not reappear on reload. Distinguish subtitle
  speech from a notice drawn using the same layout.
- Reuse `sneak-fists`, `sneak-dagger`, `sneak-bow`, `staff`, `powers`,
  `exploration` and dialogue clips. Check a real hit receipt before the
  bonus, a clear reticle, a single dry-staff warning per held attack and
  charge after recharge and F9. A bright region of the scene is not proof
  of text. Compare against the before frame and an unrelated control.

**Done when** the relevant visual result and underlying event, saved state
or script answer agree. If one does not, record the first point where they
diverge. Keep a regression at that boundary.

### 6. Review the remaining menu families

Use the two checklists below. For each row, find the retained evidence first.
If the only evidence is a receipt for the layout, inspect a captured state
and the corresponding `inspect_*`, `check_*` or `verify_*` assertion.
Prefer one representative path with a meaningful decision, cancellation
and result. Add a bounded check only for missing evidence or a reproduced
problem. Commit unrelated fixes separately.

### 7. Integrate the candidate

Run the [integration checks](#integration-checks) after the focused fixes
stabilize. Keep the same executable, matching resources and content lists
throughout a comparison. Perform the [Morrowind regression](#morrowind-regression)
and the [final review](#closing-the-work). Do not restart the entire campaign
or grow this into a combat or physics milestone.

## Layout and interaction checklist

Use this as an index into **existing work**. The first column is the exact
lowercase name reported by the audit. Each example is a baseline screenshot
stem under `build/uiwork/replay1705/<profile>/`, with `.png` omitted.
For new runs substitute the new output root. The loading frame lives in
`build/uiwork/slides1705/replay1705/<profile>/` and is special. The
third column gives source filenames under `games/oblivion/ui/` or a
shared `mwgui/` entry. The last column lists the behavior to verify.
All 51 layouts have already appeared in the recorded runs.

### Startup, settings and saves

| Layout | Example | Start reading | Result to preserve or verify |
| --- | --- | --- | --- |
| `mainmenu` | `new/title`, `continue/title-continue` | `mwgui/mainmenu.cpp`, `menubackground.hpp` | Logo, map movie, framing and command order fit. Cancel New, Continue and Exit without unintended actions. |
| `pausemenu` | `new/pause` | `mwgui/mainmenu.cpp`, `menubackground.hpp` | Return, Save, Load, Options and Quit reflect the real state. Resume the exact underlying page or prompt. |
| `loadingmenu` | `loading2-0` | `loading.cpp`, `mwgui/loadingscreen.cpp`, `tileview.cpp` | Inspect initial and in-game loading variants, tip wrapping, framed image and progress. Check the first world frame after loading. |
| `creditsmenu` | `continue/credits` | `credits.cpp`, `creditlist.cpp` | Logo, names and font changes scroll. Leaving returns to the title with input restored. |
| `optionsmenu` | `continue/title-options` | `options.cpp`, `optionpanel.cpp` | Both entry points return to the right parent. Lower rows are reachable with optional content installed. |
| `gameplaymenu` | `new/gameplay` | `options.cpp`, `preferences.hpp` | Difficulty, crosshair, two subtitle settings and three autosave switches affect the intended consumers. Check persistence and Defaults. |
| `audiomenu` | `new/audio` | `options.cpp`, `optionpanel.cpp` | Master, voice, effects, footsteps and music sliders change the corresponding settings. Check endpoints and return after reopen. |
| `videomenu` | `new/video`, `new/resolution-focused` | `videooptions.cpp`, `videopreferences.hpp` | Verify scrolling to final rows, legend and focus, value changes, reset and apply behavior. Distinguish settings saved for restart from live effects. |
| `videodisplaymenu` | `new/resolutions` | `videooptions.cpp` | Current mode, switching confirmation, cancel and focus after a resize. See task 3. |
| `controlsmenu` | `new/controls`, `new/bindings` | `controloptions.cpp` | Mouse, keyboard and joystick pages show the correct device and current bindings. Check cancel, swap and reset. |
| `xcontrolsmenu` | `controller/buttons` | `controloptions.cpp`, `controllericon.hpp` | Controller labels, remap capture, device-specific reset, paging and Back. See task 3. |
| `downloadsmenu` | `continue/downloads` | `contentoptions.cpp` | Correct plugin status and details, final entry reachable, no load-order mutation. |
| `loadmenu` | `new/empty-load`, `continue/load` | `savepage.cpp`, `mwgui/mainmenu.cpp` | Empty list, populated preview, cancel, select, delete, load and post-death tint. Test missing plugin refusal on a disposable save. |
| `savemenu` | `continue/save` | `savepage.cpp`, `apps/openmw/mwstate/` | Create, overwrite and delete only intended slots. Re-read list after mutation. Preserve unrelated quicksaves and other characters. |

### Character, player pages and progression

| Layout | Example | Start reading | Result to preserve or verify |
| --- | --- | --- | --- |
| `racesexmenu` | `new/inline-name`, `new/khajiit`, `editor/face-options` | `racepage.cpp`, `racedata.cpp`, `faceoptions.hpp` | Ten playable races and both sexes in the stock editor, legal hair/eye choices, sliders, undo, preview and name acceptance. Restore appearance after load. |
| `classmenu` | `progression/class` | `classpage.cpp` | Preset list, description, recommended choice, Custom Class and cancellation return to the intended step. |
| `skillsmenu` | `progression/skills` | `choices.cpp`, `classpage.cpp`, `birthpage.cpp` | Shared choices for specialization, attributes, major skills and birthsign. Check counts, duplicate prevention, Back, confirmation and selected art. |
| `texteditmenu` | `progression/name` | `textentry.cpp`, `controllertext.hpp` | Edit and confirm a class, item or spell name. Keyboard and controller honor field limits and cancel without committing a draft. |
| `statsmenu` | `new/stats`, `focus/stats-3` | `statspage.cpp`, `characterdata.cpp`, `playerstatistics.cpp` | Summary, attributes, skills, factions/rank and miscellaneous statistics reflect the character. Check a populated faction list and skill tooltip. |
| `inventorymenu` | `new/inventory` | `inventorypage.cpp`, `presentation.cpp` | All five categories, sorting and scrolling, selected item, model, weight/value/condition, ownership, equipping, dropping and quest-item refusal. |
| `magicmenu` | `new/magic` | `magicpage.cpp`, `activeeffects.hpp`, `liveeffects.hpp` | All five tabs, cast readiness, cost, powers, scrolls and active sources. Follow a timed source through reload and expiry. |
| `magicpopupmenu` | `staff/low`, `focus/skill-info` | `effectpopup.cpp`, `effecttext.hpp`, `statspage.cpp` | Correct icon and values, readable last line, multiple effect contributions and source-page navigation. Verify the owning menu in the log. |
| `mapmenu` | `focus/map-2`, `focus/map-4`, `harvest/restored` | `mappage.cpp`, `questjournal.cpp`, `questguidance.cpp`, `mwgui/mapwindow.cpp` | Local, world, active, current and completed pages. Check Map and Back, selection persistence, waypoint, travel/refusal, zoom, recenter and door focus. |
| `quickkeysmenu` | `controller/wheel`, `hotkeys/rewheel` | `hotkeywheel.cpp`, `playermenu.cpp`, `hotkeys.cpp` | See task 1. Verify empty, assigned, replaced and removed slots and persistence of the item/spell distinction. |
| `skillperkmenu` | `progression/perk` | `windows.cpp`, `mwgui/messagebox.cpp` | Correct threshold, illustration and text with controller. Independently verify the keyboard message route. |
| `sleepwaitmenu` | `new/wait-max` | `waitpage.cpp`, `windows.cpp`, `mwgui/waitdialog.cpp` | Waiting versus sleeping, slider bounds, cancellation, interrupted focus, blocked locations and clock after F9. |
| `levelupmenu` | `progression/level` | `levelpage.cpp`, `windows.cpp` | Sleep when ready. Check bonuses, choice count, deselection, confirm once, stat changes and reload. |

### HUD and messages

| Layout | Example | Start reading | Result to preserve or verify |
| --- | --- | --- | --- |
| `hudmainmenu` | `new/hud`, `hotkeys/loaded` | `mwgui/hud.cpp`, `tileview.cpp`, `compass.cpp` | Bars, compass, quest directions, weapon, magic, ammo, poison, timer rows and menu brackets have correct content and visibility. |
| `hudinfomenu` | `vampire/sleeper` | `mwgui/hud.cpp`, `presentation.cpp` | Target name, activation verb, ownership/crime indication and controller hint clear or change with the target. |
| `hudreticle` | `sneak-bow/draw` | `mwgui/hud.cpp`, `tileview.cpp` | Center, crosshair setting, sneak eye and interaction feedback remain visible as appropriate. This is an independent rect in the master. |
| `hudsubtitlemenu` | `sneak-bow/strike`, `staff/dry` | `mwgui/messagebox.cpp`, `windows.cpp`, `conversation.cpp` | Inspect both feedback and a voiced line, e.g. the course's `segment62-after-class-choice`. Check timing, subtitle preferences and overlap. |
| `hudsafezone` | `progression/safe` | `tileview.cpp`, `oblivionui.cpp` | Diagnostic guide respects the insets and is absent by default. |
| `breathmenu` | `exploration/dive` | `mwgui/hud.cpp`, `windows.cpp` | Meter appears underwater, reflects breath and clears on surfacing. |
| `questaddedmenu` | `new/quest`, `arrest/learn`, `harvest/picked` | `windows.cpp`, `questtext.hpp`, `mwgui/messagebox.cpp` | First, updated and completed states, conditional tracking action, Pause, focus, multiple notes and restored history. |
| `messagemenu` | `continue/continue`, `naming/empty-name`, `release/losses` | `mwgui/messagebox.cpp`, `messagelayout.hpp` | One-button notices, yes/no, multi-choice scripts, long text and defaults. Check the selected index and the resulting state, including cancellation. |

### Dialogue, items and services

| Layout | Example | Start reading | Result to preserve or verify |
| --- | --- | --- | --- |
| `dialogmenu` | `arrest/choices`, `services/speaker` | `conversation.cpp`, `dialogue.cpp`, `speaker.cpp` | Greeting, topic list, response, service buttons, forced question, subtitle and return. No skipped or double replies. |
| `bookmenu` | `items/book` | `reading.cpp`, `booklayout.cpp`, `bookmarkup.hpp` | Inventory versus world books, scrolls, page turns, illustrations, Take, close, skill gain and spell tome choice. |
| `containermenu` | `pockets/place`, `services/shop` | `exchange.cpp`, `containers.cpp`, `barter.cpp` | Loot, trade and pickpocket share a layout. Check both directions, refusal, Take All, close without taking and saved counts. |
| `quantitymenu` | `services/quantity` | `quantity.cpp`, `numberpanel.cpp` | Minimum, maximum, typed digits, erase, slider, cancel and transfer exactly the selected count. |
| `negotiatemenu` | `services/haggle` | `barter.cpp`, `haggle.hpp`, `trade.cpp` | Displayed rates match the applied quote. Test cancel, accepted offer, refusal and return to the same vendor. |
| `repairmenu` | `services/repair` | `equipmentservice.cpp` | Compare merchant repair with a carried hammer. Eligibility, disabled state, repair cost/uses, corrected condition and return to parent. |
| `rechargemenu` | `staff/soul`, `staff/selected` | `equipmentservice.cpp`, `effectpopup.cpp` | Compare paid and gem recharge where available. Cost, remaining charge, tooltip clearance and consumed gem count agree. |
| `trainingmenu` | `services/lesson` | `trainingpage.cpp` | Skill, rank, maximum, gold, remaining lessons and refusal text. Purchase changes the correct skill exactly once. |
| `persuasionmenu` | `spell-shop/round` | `persuasion.cpp`, `persuasionrules.hpp`, `menumodel.cpp` | Choose sectors, inspect selected wedge and disposition, finish round, test available bribe/exit and return to dialogue. |
| `spellpurchasemenu` | `spell-shop/shop` | `spellshop.cpp` | Cost, known and unavailable spells, decline or buy. Verify payment and learned spell after loading. |
| `lockpickmenu` | `exploration/lock`, `jail-lock/pin2` | `oblivionlockpick.cpp`, `lockpickrules.hpp`, `locktext.hpp` | Cancel without attempt, automatic and manual selection, picks remaining, success and post-load lock. Include the existing Skeleton Key route. |

### Crafting

| Layout | Example | Start reading | Result to preserve or verify |
| --- | --- | --- | --- |
| `alchemymenu` | `workshop/mix` | `alchemypage.cpp`, `itemselector.cpp` | Select and remove ingredients, inspect preview, name and create. Verify ingredient consumption and resulting potion or poison. |
| `enchantmentmenu` | `workshop/altar` | `enchantingpage.cpp`, `altarpage.cpp` | Select item and soul, check cost and valid effects, cancel a draft, create and verify resulting item and inventory. |
| `sigilstonemenu` | `altar/stone` | `enchantingpage.cpp`, `itemselector.cpp` | Worn target, applicable effect, cancel versus commit, consumed stone and equipped result. |
| `spellmakingmenu` | `altar/spell` | `altarpage.cpp` | Choose known effects, edit/remove, validate name and cost, create once and reopen the spell in Magic. |
| `effectsettingmenu` | `altar/effect` | `effecteditor.cpp`, `effectterms.hpp` | Allowed range, magnitude, area and duration. Check disabled controls, price, Back without accepting and return to the correct draft. |

### Playstyle and uncommon routes

Use this table to choose the **smallest relevant run**. Names in the last
column are the current scenario directories written by the menu driver.
For example, a change to the jail tutorial calls for `--crime-actions`.
It does not require a new playthrough of every faction.

| Interaction | Driver option | Existing paths and state to inspect |
| --- | --- | --- |
| General navigation and controller | No optional flag | `new`, `continue`, `focus`, `controller`, `naming`, `wait`. Check the twenty tabs, empty and populated title, remap and reset, transitions, resize, airborne wait refusal and cancelled clock. |
| Character creator | `--character-editor` | `editor`. Inspect body/face preview and Undo. Use the title course for birthsign, class and final sewer review. |
| Saves and recovery | `--save-actions` | `slots`. Check preview, overwrite/delete confirmations, files left on disk, return to Load and intact quicksave. |
| Warrior and archer | `--item-actions` | `items`, `hotkeys`, `quest-items`. Compare before, declined, successful and repeated poison use, blocked quest item actions, repaired gear and wheel after reload. |
| Magic user and consumables | `--magic-actions` | `staff`, `powers`, `consumption`, `wortcraft`, `scripted-food`, `quest-drinks`, `potion-limit`, `ability-food`. Check named sources, quantities, time remaining, rejection, expiry and the lethal prompt. |
| Merchant, trainer and social character | `--service-actions` | `services`, `spell-shop`. Compare item and spell haggling, a declined transaction, price, gold, equipment, skill limit, persuasion and saved purchase. |
| Leveling | `--progression-actions` | `progression`. Custom class, skill book, controller perk, sleep and level-up. The guide is intentionally active here. |
| Alchemist, spellmaker and enchanter | `--craft-actions` | `altar`, `workshop`. Check editable effects, worn target, generated record, transaction costs, cancellation, created result and reload. |
| Thief, assassin and vampire | `--stealth-actions` | `vampire`, `pockets`, `sneak-fists`, `sneak-dagger`, `sneak-bow`. Sleeping actor choices with and without sneaking, feed, successful and refused item placement, eye and hit notice. |
| Crime and imprisonment | `--crime-actions` | `fine`, `arrest`, `release`, `jail-lock`. Pay or resist, confiscation, bed choice, sentence, penalties, belongings, manual escape. Preserve the common admission save. |
| Exploration and mounted travel | `--exploration-actions` | `exploration`, `harvest`, `riding`, `castle`, `stables`. Check lock and breath, Nirnroot, both maps, mount, dismount, reload and travel autosave. |
| Official add-ons | Add `--dlc-list` to the relevant flags | `missing` tests refusal, clipboard order and unchanged save. `tomes` needs the installed Spell Tomes plugin plus `--item-actions`. Check the Orrery journal after release with `--crime-actions` and the Knights journal row with `--exploration-actions`. |

The following share layouts or use other parts of the runtime. Their presence
is easy to overstate. Refer to the archive by heading before repeating anything.

- **Death and recovery.** See [Alchemy, reference selection and death](M19-UI-EVIDENCE.md#alchemy-reference-selection-and-death).
  Verify automatic Load over the scene, Cancel to tinted Pause, manual Load,
  return alive and a new save if this path changes. Trace
  `apps/openmw/mwstate/statemanagerimp.cpp` and `mwgui/mainmenu.cpp`.
- **Console and scripted UI.** Trace the shared console in `mwgui/console.cpp`
  and the TES4 rules in `console.cpp`. Verify the profile, selection, scroll,
  invalid-target clearing and return to play. A console used to seed a
  transaction is not proof of its visible styling or normal gameplay access.
  Include script questions, forced dialogue, quest-item messages and
  return after a scripted menu in the affected check.
- **Less common saved states.** Reuse evidence for faction ranks, the
  fence and investment topics, bound equipment, grab/Telekinesis and the
  Shivering Isles map. Search `M19-UI-EVIDENCE.md` for `Ongar`, `Invest`,
  `Bound items`, `Grab` or `Shivering Isles`. Verify the displayed value
  against the saved fact if the owner changes. Do not require a new guild
  campaign just to exercise a panel already demonstrated.
- **Failure prompts.** Use the disposable missing-content case, unavailable
  action, blank name, insufficient resources or blocked save appropriate to
  the touched screen. Verify Escape, Back and cancel preserve the previous
  selection, inventory and save. Never damage a real save to test an error.

## Build and test commands

### Setup

Read [openmw-build-test](../../.codex/skills/openmw-build-test/SKILL.md)
and the [local build notes](../../.codex/skills/openmw-build-test/references/build-config.md)
before using the helpers. Use a Bash shell from **this checkout**. These
commands assume the normal `build` and separate `build/m15-sanitize`
configurations already exist. If they are absent, use those notes and
the [repository build instructions](../../README.md#build-and-test).
Enable `BUILD_BSATOOL` and `BUILD_ESMTOOL` alongside the two test targets.
Do not reuse an old cache's path to a missing local dependency.
Preserve local options. The tested builds use fetched double-precision
Bullet and patched MyGUI 3.4.3.
Ordinary system MyGUI can lack the runtime retention support used here.

```bash
set -euo pipefail
repo=$(git rev-parse --show-toplevel)
cd "$repo"
git status --short
git log -3 --oneline
git diff --stat be0d15fb0a..HEAD -- games/oblivion/ui apps/openmw/mwgui scripts/oblivion_ui_regression.py

checks="$repo/.codex/skills/openmw-build-test/scripts/run_checks.py"
export OBLIVION_UI_DATA="${OBLIVION_UI_DATA:-$HOME/.local/share/Steam/steamapps/common/Oblivion/Data}"
export OBLIVION_DATA="$OBLIVION_UI_DATA"
data="$OBLIVION_DATA"
mwdata="${MORROWIND_DATA:-$HOME/.local/share/Steam/steamapps/common/Morrowind/Data Files}"
exe="$repo/build/openmw"
res="$repo/build/resources"
for file in Oblivion.esm 'Oblivion - Misc.bsa' 'Oblivion - Meshes.bsa'
do
    test -r "$data/$file" || { printf 'Missing %s\n' "$data/$file" >&2; exit 1; }
done
test -r build/CMakeCache.txt
rg 'BUILD_(COMPONENTS_TESTS|OPENMW_TESTS|OPENMW|BSATOOL|ESMTOOL):|OPENMW_USE_SYSTEM_(BULLET|MYGUI):|FETCHCONTENT_SOURCE_DIR_(BULLET|MYGUI):' build/CMakeCache.txt
git check-ignore -q build/m19-ui-finish/private
mkdir -p build/m19-ui-finish
run=$(mktemp -d "$repo/build/m19-ui-finish/$(git rev-parse --short HEAD)-XXXXXX")
printf 'Private output %s\n' "$run"
git rev-parse HEAD > "$run/revision"
sha256sum "$data/Oblivion.esm" "$data/Oblivion - Misc.bsa" > "$run/data.sha256"
```

Keep this shell for the following commands. Each invocation of a driver or
test helper needs a **new** output path. Allocate another `run` directory
or a new child for a retry. The helper creates its own output directory.
Never clear old evidence. Check disk and RAM before long runs. Run the
broad jobs one at a time on this workstation, especially sanitizer builds.

For the first wheel task, inspect the shipped selector and its label privately.
Repeat extraction into a new directory for any other XML you need.

```bash
cmake --build build --target bsatool --parallel 2
mkdir "$run/xml"
build/bsatool extract "$data/Oblivion - Misc.bsa" 'menus\main\quickkeys_menu.xml' "$run/xml"
rg -in 'quick_key_selector|quick_key_text|<x>|<y>|<width>|<height>' "$run/xml/quickkeys_menu.xml"
```

The menu driver needs Python 3 with Pillow, Xvfb, xdotool, ImageMagick,
SDL build dependencies and the game data. Tk is used for the missing-plugin
clipboard check. Use the private X11 setup that worked here. These settings
are local to the test shell. Do not export them into the user's session.

```bash
for tool in Xvfb xvfb-run xdotool magick
do
    command -v "$tool"
done
python3 -c 'import PIL, tkinter'
unset WAYLAND_DISPLAY OPENMW_OBLIVION_UI_SAFE_ZONE UI_PROBE
export SDL_VIDEODRIVER=x11 SDL_VIDEO_DRIVER=x11 ALSOFT_DRIVERS=null
export __GLX_VENDOR_LIBRARY_NAME=mesa LIBGL_ALWAYS_SOFTWARE=1 LP_NUM_THREADS=3
```

### Focused checks

Choose checks for the changed code. These examples start with the wheel.
Keep the source tree stable during each `run_checks.py` invocation.
Its fingerprint includes HEAD, tracked changes, documentation and untracked
files outside ignored outputs. Do not edit or commit during the check.

```bash
python3 -m unittest discover -s scripts/tests -p 'test_oblivion_ui*.py'
python3 -m unittest discover -s scripts/tests -p test_game_boundary.py

xvfb-run -a python3 "$checks" --repo "$repo" --output "$run/component-focus" \
    --mode components --jobs 2 --timeout 16100 \
    --filter 'OblivionUi.*:OblivionTiles.*:Stock/InstalledOblivionMenus.*'
xvfb-run -a python3 "$checks" --repo "$repo" --output "$run/engine-focus" \
    --mode engine --with-runtime --jobs 2 --timeout 16100 \
    --filter 'InventoryHotkeys.*:InputRuntime.*:InputRuntimeFacade.*'
```

Check both `verification.json` files. Confirm the installed tests actually
ran, especially `Stock/InstalledOblivionMenus`. They can be absent from the
inventory when `OBLIVION_UI_DATA` is missing. For other changes choose
relevant suites from the build's unfiltered inventory, for example
`OblivionBooks.*`, `OblivionCredits.*`, `QuestBearing.*`,
`OblivionDialogueMenu.*`, `OblivionMapTravel.*` or
`Stock/InstalledOblivionMagic.*`. A filtered pass covers that selection only.
`--with-runtime` on an engine run builds the game and tools. An engine test
binary alone is insufficient for a menu replay.

```bash
"$exe" --version
sha256sum "$exe" "$res/version" > "$run/focused-binary.sha256"
python3 scripts/oblivion_ui_regression.py --data "$data" --openmw "$exe" \
    --resources "$res" --profile wide --item-actions --output "$run/wheel-wide"
```

Use `--profile standard` and `--profile scaled` with distinct outputs for
the other sizes. Repeating `--profile` in one command also works. Replace
`--item-actions` with the option in the playstyle table for a different
task. Even with one optional flag, the driver runs New, Continue, focus,
controller, naming and wait. Do not assume a flag launches only one page.

| Profile | Frame size | UI scale | Audit canvas |
| --- | --- | --- | --- |
| `wide` | 1280×720 | 1.0 | 1280×720 |
| `standard` | 960×720 | 1.0 | 960×720 |
| `scaled` | 1280×800 | 1.25 | 1024×640 |

When extending a check, change both the action builder and the inspector
in `scripts/oblivion_ui_regression.py`. Add an assertion to
`scripts/tests/test_oblivion_ui_regression.py`. Use a before frame, an
expected change and an unchanged or negative control. Prefer a log event
plus visible state to a long delay. The renderer can present after a layout
receipt. Inspect the delivered input sequence before retrying a toggle.
For saved effects, read the save using the existing `tes4_runtime_state`
helpers. Keep setup commands out of the recorded normal-input title course.

### Original-game comparisons

Read [oblivion-native-oracle](../../.codex/skills/oblivion-native-oracle/SKILL.md)
and its [isolated live probe procedure](../../.codex/skills/oblivion-native-oracle/references/live-probes.md).
Do not assume that the old private prefix, display, saves or helper files
exist. Use a verified private copy and the user's installed game. Do not
operate on the user's live profile, replace their plugin list, overwrite a
pristine save, interact with their desktop or terminate an unrelated process.

1. Write down the screen, action, expected difference and decision it would
   change. Check `build/uiwork/visual1705/replay1705/{wide,standard,scaled}/index.json`
   if still available. The fields `layout`, `target`, `reference` and optional
   `retained_reference` identify historical frames. A reduced original from a
   montage supports a coarse review. Use a full-size capture for small offsets.
2. Match game version, content list, relevant quest or save state, input
   device, language, resolution and menu entry route. Use equivalent
   independently created saves for the two games. Do not interchange
   `.ess` and `.omwsave`. Record the executable, master and plugin hashes,
   display and commands. Back up the isolated inputs and verify them after
   shutdown. Keep the original and wrapper exit results.
3. Record before, focused/hovered, activated and returned frames as needed.
   Check the game viewport. An old 1280×768 X display had a 1280×720
   viewport with 24-pixel bands at top and bottom. Crop those only when
   measured on the new capture. Keep original files untouched. For the
   title, wait for the logo to settle and compare fixed artwork separately
   from the moving atlas. For dialogue, compare the foreground controls
   independently of the NPC and lighting.
4. Build a private side-by-side image from the matched viewports. For
   example, after placing the two viewport captures in the new evidence
   directory, use the following command. Keep scale and aspect ratio.
   Record coordinates in the originals, before any downscaling.

```bash
magick montage "$run/original-viewport.png" "$run/openmw-viewport.png" \
    -tile 2x1 -geometry +2+0 -background black "$run/paired.jpg"
```

5. Record what matched, what differed, the uncertainty and which code
   change follows. If a native route is unavailable, retain the evidence
   of the attempted entry and mark it unpaired. Never download substitutes.
   Prioritize the wheel, PC perk, title focus, four unpaired pages and
   any screen visibly changed by a fix. Reuse other comparisons as applicable.

### Integration checks

Run on a stable candidate. Do not change sources while a build or replay
relies on them. Keep the script revision as well as the runtime revision.
If the checkout is dirty, record the actual fingerprint and paths that
differ. Never reset unrelated user changes to obtain a clean report.

**Regular and instrumented suites.** Verify the sanitizer cache really uses
ASan and UBSan first. Include all component suites by passing the literal
star. The helper's default sanitizer filter is narrower.

```bash
xvfb-run -a python3 "$checks" --repo "$repo" --output "$run/regular" \
    --mode components --mode engine --with-runtime --jobs 2 --timeout 16100
xvfb-run -a python3 "$checks" --repo "$repo" --output "$run/python" --mode python
python3 -m unittest discover -s scripts/tests -p test_game_boundary.py
test -r build/m15-sanitize/CMakeCache.txt
rg 'CMAKE_(CXX|EXE_LINKER)_FLAGS:|BUILD_OPENMW_TESTS:' build/m15-sanitize/CMakeCache.txt

(
    export SDL_AUDIODRIVER=dummy SDL_SHUTDOWN_DBUS_ON_QUIT=1
    export DBUS_SESSION_BUS_ADDRESS=disabled: DBUS_SYSTEM_BUS_ADDRESS=disabled:
    export ASAN_OPTIONS=detect_leaks=1:halt_on_error=1
    export UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1
    xvfb-run -a python3 "$checks" --repo "$repo" --output "$run/san-engine" \
        --mode engine --build-dir build/m15-sanitize --jobs 1 --timeout 16200
    xvfb-run -a python3 "$checks" --repo "$repo" --output "$run/san-components" \
        --mode sanitize --filter '*' --jobs 1 --timeout 16200
)
```

Check `passed`, matching source before and after, exact selected inventories,
zero failures and zero skips. The separate component sanitizer mode sets
`detect_leaks=0`. Never call this game-session leak coverage. Record the
loaded MyGUI paths and their hashes. The test executable hash in the
engine report is for `openmw-tests`. Hash the actual game separately.

**Two menu sweeps and audits.** Use an untouched private output for each.
The driver uses the installed data, a private X display, private saves and
console setup for some branches. Its action scripts and inspectors are
part of the evidence. Do not combine two partial runs just to reach 51.

```bash
test -x "$repo/build/bsatool"
test -r "$data/DLCList.txt"
sha256sum "$exe" "$res/version" > "$run/runtime.sha256"
ldd "$exe" > "$run/runtime-libraries.txt"
ldd build/m15-sanitize/openmw-tests > "$run/san-libraries.txt"
awk '/MyGUI/ && $2 == "=>" && $3 ~ /^\// {print $3}' \
    "$run/runtime-libraries.txt" "$run/san-libraries.txt" |
    sort -u | xargs -r sha256sum > "$run/mygui.sha256"
cat "$run/mygui.sha256"

python3 scripts/oblivion_ui_regression.py --data "$data" --openmw "$exe" \
    --resources "$res" --all-actions --output "$run/base"
python3 scripts/oblivion_ui_regression.py --data "$data" --openmw "$exe" \
    --resources "$res" --all-actions --dlc-list --output "$run/addons"

for list in base addons
do
    python3 scripts/oblivion_ui_coverage.py --data "$data" --bsatool "$repo/build/bsatool" \
        --canvas 1280x720 --canvas 960x720 --canvas 1024x640 \
        --output "$run/$list-audit.json" "$run/$list"/*/*/process.log
done
```

- Expect 38 base visits and 40 with add-ons per profile for the recorded
  drivers and installation. A new held-key visit or a missing optional
  plugin changes those numbers. Reconcile the scenario names against
  [the route table](#playstyle-and-uncommon-routes) and explain changes.
- Verify the loaded libraries resolved, the reports identify the expected
  executable and the base list has no enabled plugins beyond the master.
  The checked installation had ten add-ons. Compare the enabled set and
  load order against the **actual** `DLCList.txt`. A missing or different
  installation changes the scope of the evidence. Record that explicitly.
- Inspect `verification.json` for each sweep, plus `<profile>/<scenario>/scenario.json`,
  `process.log`, screenshots and the relevant saves. The main driver can
  fail an inspection **after** the scenario itself reports success.
- Each audit needs `passed=true`, `diagnostics=0`, no required missing
  layouts, and the full installed inventory on each requested canvas.
  Extra half-size canvases are transient resize states. The reference
  installation has 50 menus plus the reticle. `--progression-actions`
  supplies the safe-zone receipt. A focused run alone is not expected
  to cover all 51. A changed master must be re-inventoried.
- Review the corrected screens and representative title, loading, HUD,
  quest, settings and service frames. A loading receipt may precede the
  first present. Capture the transient frame on the run's own private
  display while it is visible. If needed add a targeted capture to the
  driver. Do not depend on ignored capture helpers from the previous build.

This cross-check ties both completed reports to the candidate, the actual
plugin list and the layout names in this document. A mismatch needs review.
If the installed master differs, identify the added or removed layouts
before updating the checklist. Keep the original report.

```bash
python3 - "$run" "$data" <<'PY'
from pathlib import Path
import json, sys
run, data = map(Path, sys.argv[1:])
plan = Path("docs/oblivion/M19-UI-COMPLETION-PLAN.md").read_text()
tables = plan.split("## Layout and interaction checklist\n", 1)[1].split("### Playstyle", 1)[0]
names = [line.split("`")[1] for line in tables.splitlines() if line.startswith("| `")]
assert names and len(names) == len(set(names))
lines = (data / "DLCList.txt").read_text(encoding="utf-8-sig").splitlines()
plugins = [s.strip() for s in lines if s.strip() and not s.strip().startswith("#")]
for label, expected in (("base", []), ("addons", plugins)):
    result = json.loads((run / label / "verification.json").read_text())
    audit = json.loads((run / f"{label}-audit.json").read_text())
    assert result["passed"] and result["plugins"] == expected, label
    assert result["executable"] == (run / "runtime.sha256").read_text().split()[0]
    assert result["master"] == (run / "data.sha256").read_text().split()[0]
    assert set(result["runs"]) == {"wide", "standard", "scaled"}
    assert audit["passed"] and not audit["diagnostics"] and not any(audit["missing"].values())
    assert set(names) == set(audit["inventory"]), set(names) ^ set(audit["inventory"])
    for size in ("1280x720", "960x720", "1024x640"):
        assert audit["by_canvas"][size] == len(names), (label, size)
    print(label, len(audit["logs"]), "logs,", len(names), "layouts per canvas")
PY
```

**Normal-input acceptance.** This is the separate no-console course.
`--prepare-only` can validate assembly in another fresh output directory,
but it does not exercise the game.

```bash
python3 scripts/oblivion_ui_course.py --data "$data" --openmw "$exe" \
    --resources "$res" --with-sound --output "$run/course"
sha256sum --check "$run/runtime.sha256"
sha256sum --check "$run/data.sha256"
```

Check the title, intro start, character creation, prison, Emperor dialogue,
tutorial notices, birthsign, class, sewer review, completion message, exterior
save, in-game quit, fresh title, Continue, restored player, map labels, marker
add/remove, travel prompt and cancellation. Inspect `course/verification.json`
under `$run`. Require `passed`, `with_sound`, matching executable, saved
identity, appearance, exterior cell and quest stages. Inspect any
`load_adjustments` against the existing verifier. The previous run consumed
270 deferred door flags with lock values preserved. That number is not a
target. Do not weaken save comparisons to get past a mismatch.

If the course stops, inspect `assembly/course-actions.txt` or
`continue-actions.txt`, the failing child action in `scenario.json`,
the last observer messages, input delivery and last screenshots. A passing
in-process F9 is insufficient for fresh-process Continue. Keep the failed
run. If evidence indicates an intermittent movement issue, repeat the
unchanged recording in a fresh directory and report the retries. Do not
splice a later checkpoint into a successful title course. If the same
non-UI blocker persists, report the exact unreachable UI step and complete
the independent checks.

### Morrowind regression

Use private copied manifests under the new evidence directory. The boot
scenario produces the quicksave for the two rest checks. The previous
five recordings used Morrowind, Tribunal and Bloodmoon together. If the
expansions are unavailable, use a consistent base-only profile for the
whole set and label the difference. Never borrow an unrelated user's save.

The following reproduces the three-master configuration from the tracked
scenario sources. Both TES4 audit logging and rejection of TES4 layout
receipts are intentional here. These changes apply to the private copies only.

```bash
for master in Morrowind Tribunal Bloodmoon
do
    test -r "$mwdata/$master.esm"
    test -r "$mwdata/$master.bsa"
done
python3 - "$run" <<'PY'
from pathlib import Path
import json, sys
dest = Path(sys.argv[1]) / "mw-manifests"
dest.mkdir()
names = ("boot_campaign", "m10_menu_regression", "m15_magic_regression",
         "m15_rest_dialog", "m15_wait_hour")
for name in names:
    source = Path("scripts/data/oblivion_compat") / f"morrowind_{name}.json"
    manifest = json.loads(source.read_text())
    cfg, = (f for f in manifest["files"] if f["path"] == "config/openmw.cfg")
    for field, ext in (("fallback-archive", "bsa"), ("content", "esm")):
        line = f"{field}=Morrowind.{ext}\n"
        assert cfg["content"].count(line) == 1
        extra = "".join(f"{field}={x}.{ext}\n" for x in ("Tribunal", "Bloodmoon"))
        assert f"{field}=Tribunal." not in cfg["content"]
        assert f"{field}=Bloodmoon." not in cfg["content"]
        cfg["content"] = cfg["content"].replace(line, line + extra)
    manifest.setdefault("environment", {})["OPENMW_OBLIVION_UI_AUDIT"] = "1"
    manifest.setdefault("forbidden_log", []).append("TES4 UI text check:")
    (dest / f"{name}.json").write_text(json.dumps(manifest, indent=2) + "\n")
PY

for name in boot_campaign m10_menu_regression m15_magic_regression m15_rest_dialog m15_wait_hour
do
    out="$run/mw-$name"
    if [[ "$name" == m15_rest_dialog || "$name" == m15_wait_hour ]]
    then
        mkdir -p "$out/userdata/saves/player"
        cp "$run/mw-boot_campaign/userdata/saves/player/Quicksave.omwsave" \
            "$out/userdata/saves/player/"
    fi
    python3 scripts/oblivion_compat.py scenario "$run/mw-manifests/$name.json" \
        --output "$out" --variable "source=$repo" --variable "resources=$res" \
        --variable "openmw=$exe" --variable "morrowind_data=$mwdata" > "$run/mw-$name.log" 2>&1
    grep -F 'Selected game profile: morrowind' "$out/process.log"
    if grep -F 'TES4 UI ' "$out/process.log"
    then
        echo "Unexpected TES4 UI in $name" >&2
        exit 1
    fi
done
```

Require all five `scenario.json` reports to pass. Review Morrowind title,
inventory or HUD, spell casting, rest and wait screenshots. Check the
Oblivion profile's `input_oblivion_v3.xml` stays separate from Morrowind's
`input_v3.xml` and legacy `input_v2.xml`. A TES4 menu, cursor, title movie,
binding or visible styling leaking into Morrowind is a regression even if
there is no process error.

## Closing the work

### If something fails

| Symptom | First inspection | Avoid |
| --- | --- | --- |
| No installed tests in the inventory | Check `OBLIVION_UI_DATA`, archive filenames and test binary. Re-list the tests with the variable set. | Accepting a green synthetic-only run as archive coverage. |
| Menu receipt but screenshot still shows a previous page or loading tip | Compare time of log event, first visible paint, focus and delivered input. Wait for the intended visual change and use an explicit timeout. | Sending the toggle twice, raising every timeout or removing the assertion. |
| Image comparison disagrees with a valid save | Inspect crops at original resolution, background, animation, focus, input device and cell. Test that a known wrong frame is still rejected after any correction. | Widening a threshold until a wrong spell, stale frame or missing prompt would pass. |
| Missing, duplicated or stale message | Follow the event through producer, queue, modal, callback and owner. Examine the first divergence and save/reload boundary. | Printing a second message to hide a delivery bug. |
| An action changed the wrong state | Compare before/after actor, form key, inventory count, gold, quest entry and selection as relevant. Separate setup from the tested action. | Accepting a success-looking image without verifying the operation. |
| Whole sweep stopped | Keep the output. Reproduce with the failed profile and closest flags in a new directory. Reinspect earlier captures only with matching build, input and content provenance. | Overwriting reports, merging unrelated logs or calling a partial run complete. |
| Build failed near completion | Check memory, compiler activity, cached source directories and library identity against the build notes. Use fewer jobs on retry. | Replacing dependencies with arbitrary headers, discarding a user's build or running a stale game. |

### Explicitly deferred

Keep these with later milestones unless one directly blocks a required UI
interaction. Record the triggering state and owner when handing over.

- `escape1705` segment 16 treated a stationary player as airborne and
  repeatedly refused melee attacks. `escape1712` segment 11 lost reach of
  the zombie. The unchanged `escape1713` course passed. Do not describe
  either underlying issue as fixed by that retry.
- [Adjacent weapon observations](M19-UI-EVIDENCE.md#outside-this-pass)
  cover elemental bow and area strike delivery, enchanted ammunition and
  the initial depleted melee weapon warning. Keep the already verified
  staff warning and recharge regression intact. Do not infer a new bow
  warning from the staff case.
- Lighting, face appearance, broad collision and attack behavior, exact
  animation timing, translation work without installed source data, and
  add-on quest completion belong outside these UI fixes. UI readability,
  deformed framing, misdirected input and incorrect displayed values
  still belong here when reproduced.

### Completion criteria

- [ ] Each open difference from tasks 1–3 has a matched result, a justified
  data or platform distinction, or an explicit outstanding issue.
  Do not call an unpaired layout visually identical to the original.
- [ ] Every required interaction in the affected rows has usable input,
  a visible result and correct state. All 51 layout names are accounted for.
  The six list/size audits pass with zero reported diagnostics.
- [ ] The voiced New → sewer exit → save → quit → fresh Continue path passes
  on the candidate. Intermittent failures remain visible in the report.
- [ ] Regular, sanitizer, Python and boundary results have the appropriate
  scope and provenance. The Morrowind profile passes its separate checks.
- [ ] No custom game content, extracted files, captures, saves, local
  configuration or unrelated changes are staged. Any unresolved required
  interaction is listed as a blocker. Do not claim full completion over it.

### Commit and leave a short handoff

For each discrete change run `git diff --check`, inspect the intended
diff and test results, stage only the relevant paths, inspect
`git diff --cached -- <paths>`, and use `git commit --only -m "<specific change>" -- <paths>`
with real filenames. Keep unrelated staged and unstaged edits intact. Do not
push. Commit a test-only correction separately when it explains a false
failure without changing the runtime.

Update [the current checkpoint](M19-UI-HANDOFF.md#current-checkpoint) with
the next bounded action and link the detailed entry in
[the evidence archive](M19-UI-EVIDENCE.md). Keep the handoff short. Use a
record like this for each meaningful result.

```text
Task number and affected layout
Observed problem and expected interaction
Runtime revision, test revision, source fingerprint and executable hash
Content list or hash, profile, physical size, logical canvas, input device
Original reference or reason unavailable, game state and viewport
Before and after captures, measured result, tolerance and negative control
Actions and resulting saved or live state, including Cancel and reload
Commands, fresh output directories, inventories, failures and retries
Disposition, commit, unresolved blocker or exact next action
```

Finish with what changed, what was observed, what remains unverified and
what is deferred. Do not turn an optional diagnostic, a missing reference
or another possible gameplay combination into an endless acceptance loop.
