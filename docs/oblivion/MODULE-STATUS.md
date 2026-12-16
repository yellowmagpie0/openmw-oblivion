# Game module migration

[Design and extraction map](MODULE-BOUNDARY.html) · fork point `f38591bc73`

## Acceptance

Build OpenMW with the game module absent and build the combined executable.
Keep both game paths, native save ownership and rollback, content validation,
and frame ordering. Compare the complete component, engine, editor and Python
test inventories, sanitizer checks and both games' playthroughs. Exercise
Balmora quicksave/load, Morrowind integration scripts, an Oblivion interaction
and cold restart, and rejection of incompatible content or corrupted saves
without losing a running game. Check a busy scene for frame regressions.

## Current boundary

- `482c0fba9a` selects startup and frame phases once before settings. Nine
  session and clock tests passed locally. Synthetic mixed headers and both
  explicit mismatches were rejected in `build/profile-check-AUrp`.
- `d218d75faa` separates archive discovery and UI resources. Ten profile,
  archive and UI tests passed in `build/session-resources-tests.log`.
- `beb0afe62d` and `cc7c32be35` move script phase ordering, the concrete
  update loop and death handling into the Oblivion session library.
- `5f1dc0a514` through `b3ec2bb3dd`, `8a7e24bd80` and `74aebeb8ca`
  separate save admission, record ordering, retention and application from
  the default state manager. The concrete world still owns the snapshots.
  `2ccc308e4f` exchanges them together and hides prepared service definitions.
- `ce10d3974d` checks source dependencies. `1821f47644` and `5fff099e24`
  add a standalone link and CI check. Configure with
  `-DOPENMW_WITH_OBLIVION=OFF -DBUILD_OPENMW_TESTS=OFF -DBUILD_COMPONENTS_TESTS=OFF`
  to omit the optional libraries entirely. Both full test targets still
  exercise the combined game paths when enabled.
- The session connects the game journal and lock dialog before UI creation.
  The window manager supplies modal rendering and retains each runtime's
  journal. The module handles tracked quest records, objective routing,
  incoming hotkey resources and inventory reconciliation. Shared windows,
  item frames and shortcut menus are covered by the dependency test.

- Actor batches compile twice. The manager binds the batch at startup.
  Perception, AI, collision avoidance and resources use the chosen game’s
  implementation. The Balmora crowd test reproduced a null AI service
  access in the previous shared loop before the fix in `d3e8916e0c`.
- The session supplies input bindings, music and region selection, level-up
  rules and the dialogue manager. The shared dialogue manager owns topics
  and retained choices. Its game subclass selects responses, runs scripts
  and handles linked choices.
- Content setup preserves the order of record loading, global initialization
  and validation. The module binds services, resolves reference starts and
  stages the pathgrid reset before teardown. Session callbacks must refer
  to the current world after reload.

- Scene construction and staged replacements now receive the same immutable
  rules. They preserve per-scene pathgrid registration, physical state,
  reference insertion and NPC rotation.
- The game supplies the local Lua save codec, script owner checks, skill
  progression and stat bindings. Lua cache reads can run without a world.
  Deferred writes use the active world. A shared check rejects trailing
  save data when no companion format is selected.
- Through `6ecfa29899`, the optional libraries own the ObScript compiler,
  VM and host. The base uses a smaller interface for remaining event sources.
- Through `0bd882b2ee`, the session creates a runtime for the loaded world
  and owns AI implementation, character playback, save encoding, capture,
  recovery, arrow flight and the frame callbacks. World holds the runtime
  by a pointer with a module-supplied deleter. Its layout was still shared at this point.
- Through `2b632b31ad`, game mechanics owns spell execution, melee, bow
  actions, contact transactions and character skill tracking. The host
  handles equipment event ordering and script commands for actors and
  factions. The shared script and package APIs lost 15 virtual operations.

- Through `3ddadca5d1`, the module owns runtime storage, player input and
  character history. World binds references to the slots that stay valid
  when live and retained states swap. A pass over physics actors looks up
  knockback storage once and rejects stale results on publication.
- The selected rules handle character creation, NPC movement, consumption,
  waiting, barter and theft. The default implementations stay in their
  original managers. Seven dependency checks passed, including the full
  `mwbase` header directory (`985495eaa9`).

- Through `bbb3c55686`, the module resolves calendar aliases and the
  exterior grid at load, restores lazy inventories, owns the physical pose
  and actor save transactions, and handles consumables, spell progression,
  resource ticks, drops, doors and interaction focus. The container opens
  one pickpocket model per interaction. The default model matches the fork
  point. Shared actor state access, spell descriptions and other inventory
  operations are still present.

- Through `b153236c43`, the game registers interactive classes at startup
  and supplies a renderer per scene. Shared NPC rendering for ESM4 matches
  the fork point. The game owns the player rig, dialogue presentation,
  furniture, idle sequences, body preparation and physical save codec.
  The inspector and the runtime share AI condition evaluation.

- Through `e40fb9b173`, the module owns combat services, actor values,
  levelled records, ownership, item rules, spell queries, interaction,
  training, travel and merchant transactions. Shared stores apply selected
  rules for stack identity, staged equipment events and restore projection.
  The default ESM4 NPC and light classes match the fork point. Visibility
  checks read one flag bound when the combat service is published or swapped.
  No game-specific source files remain in the engine class, mechanics or
  world directories. The concrete World header still declares game methods.

## Local evidence

Paths below are relative to `build/oblivion-compat/module-boundary/`.

| Revision | Checks | Evidence |
| --- | --- | --- |
| `143556c476` | 2,474 engine tests, two cold ending loads | `manager-01/`, `si-manager-check.log` |
| `c29823cbc1` | 3,373 components, 2,474 engine tests with unchanged inventory, 654 Python tests, 1,163 ESM4 sanitizer tests | `snap-01/`, `python-01/`, `sanitize-01/` |
| `c29823cbc1` | 14 Morrowind integration tests, healing and casting cost, truncated save refusal followed by successful save and reload | `mw-snap-integration-01/`, `mw-snap-health-01.log`, `mw-recover-01/` |
| `c29823cbc1` | Track Deliver the Amulet at Niben Bay, restart, compare saved state to live, cancel the level 99 lock and keep ten picks | `snap-course-01-{quest,lock}-verification.log` |
| `ba3ebded28` | Standalone link, explicit Oblivion rejection, Balmora default and crowd F5/F9, 3,373 sanitized component tests | `actor-01/`, `sanitize-actor-01/` |
| `053aa29608` | All prior tests retained, 3,373 components, 2,477 engine, 154 editor, 14 Morrowind integration, both Balmora runs, recovery, healing, both music captures and both Isles checks | `combined-02/`, `editor-02/`, `game-01-*` |
| `de1bb08210` | Standalone link and content rejection, both Balmora save/load courses, 3,373 components, 2,482 engine, 154 editor and 656 Python tests | `script-03/`, `python-script-01/` |
| `de1bb08210` | 3,373 component tests with ASan and UBSan | `sanitize-script-01/` |
| `de1bb08210` | 32 Lua checks with zero COLLADA failures, 14 Morrowind integrations, Balmora, crowd, truncated save recovery, healing (25 → 73.6 health and 100 → 87 magicka) | `game-02-console.log`, `game-02-*` |
| `de1bb08210` | Isles quest persistence and lock cancellation, public and exterior audio, Dar-Ma greeting and reply, keyboard and controller jumps, new prison inventory and magic menu | `game-02-isles-*`, `game-02-public/`, `game-02-exterior/`, `extra-01-*` |
| `2d05eb0f95` | Same 2,482 engine tests under normal and ASan/UBSan builds, plus the relinked Balmora crowd and Dar-Ma choice runs | `normal-engine-05/`, `asan-engine-06/`, `final-crowd/`, `final-01-*` |
| `6ecfa29899` | Standalone link without VM or host symbols, rejection and both Balmora runs. Combined 3,373 components, 2,482 engine, 154 editor, 657 Python and 3,373 sanitized components | `host-01/`, `python-host-01/`, `sanitize-host-01/` |
| `6ecfa29899` | Lua, Morrowind integrations, healing and save recovery, Isles restart and lock checks, music, Dar-Ma and prison start. The gamepad jump did not register movement on two runs | `host-game-01-*`, `host-extra-01-*` |
| `6ecfa29899` | Both jumps and both 30-point fatigue debits on two runs with six seconds between jumps. Same binary and assertions, scenario change recorded in `2cb8b38d36` | `host-gap-0{1,2}-*` |
| `2b632b31ad` | Standalone rejection and both Balmora saves. Combined 3,373 components and 2,482 engine tests with the same inventories as `host-01` | `state-work/build/oblivion-compat/module-boundary/frame-02/combined-02/` |
| `e564717dfe` | Standalone rejection and both Balmora saves. Combined 3,373 component, 2,483 engine and 154 editor tests. All earlier cases retained, one added for player isolation. 658 Python tests and 3,373 ASan/UBSan component tests passed. | `state-work/build/oblivion-compat/module-boundary/frame-03/`, `python-frame-03/`, `sanitize-frame-03/` |
| `e564717dfe` | 32 example and 14 Morrowind integration checks, Balmora boot and crowd, truncated save recovery, healing (25 → 78.71 health, 100 → 87 magicka), Isles quest reload, lock cancellation and both audio captures. | `state-work/build/oblivion-compat/module-boundary/frame-03-game-console.log` |
| `e564717dfe` | Balmora wait moved saved GameHour from 9.18 at autosave to 10.22 at quicksave. Niben Bay logged one completed wait hour and saved. The older M15 fixture lacks Active state and failed on both this revision and `6ecfa29899`. Its minimal plugin also lacks the skills for starting a new character. | `state-work/build/oblivion-compat/module-boundary/frame-03-wait/`, `frame-03-isles-wait/`, `frame-03-native-wait/`, `frame-03-native-seed/`, `host-wait-legacy/` |
| `e564717dfe` | Steam activation with keyboard and gamepad. Character race, class and birthsign menus with the dispatch waits later committed in `21859d50e1`. Both scenarios passed with the same pinned binary. | `frame-03-controls-*`, `frame-03-menu-03-*` |
| `bbb3c55686` | Standalone rejection, two Balmora saves, 3,373 component, 2,484 engine and 154 editor cases. Added one content setup test with no lost cases. | `state-work/build/oblivion-compat/module-boundary/frame-04/{combined-02,editor}/` |
| `6f011c7ca5` | Standalone checks passed. Combined inspector link failed on the condition table. Fixed in `906f2f1855`. | `state-work/build/oblivion-compat/module-boundary/frame-05/combined/engine-build.log` |
| `906f2f1855` | With the game disabled, the inspector audited 9,992 units in Steam Oblivion.esm with zero frontend failures. | `state-work/build/oblivion-compat/module-boundary/frame-06/inspector-audit.json` |
| `906f2f1855` | Both standalone Balmora runs, profile rejection, 3,373 component, 2,484 engine and 154 editor cases passed. Inventories retained from `bbb3c55686`. | `state-work/build/oblivion-compat/module-boundary/frame-06/{combined,editor}/` |
| `e564717dfe` | ASan and UBSan passed all 3,373 component and 2,483 engine cases. Exact engine inventory matched the normal build. | `sanitize-frame-03/`, `asan-frame-03/` |
| `b153236c43` | Standalone profile rejection and two Balmora runs. Combined 3,373 component, 2,484 engine and 154 editor cases with unchanged inventories. | `state-work/build/oblivion-compat/module-boundary/frame-07/` |
| `b153236c43` | All 32 example and 14 Steam Lua cases, save recovery, Balmora crowd and magic (health 25 → 72.86, magicka 100 → 87), audio, quest restart and lock cancellation passed. Mechanics median/p95 in ms, standalone 0.653/0.852 and combined 0.634/0.814. Concurrent builds limit timing comparisons. | `state-work/build/oblivion-compat/module-boundary/frame-07-game-*` |
| `b153236c43` | Dar-Ma, jumping, sewer new game, character menus and activation passed. Balmora saved hour 9.19 → 10.23. Niben Bay completed one hour and saved. | `state-work/build/oblivion-compat/module-boundary/frame-07-{course.log,extra-*,wait,isles-wait}/` |
| `4a45421067` | Python passed 659 cases. ASan and UBSan passed all 3,373 component cases. | `python-frame-08/`, `sanitize-frame-08/` |

All cases in the earlier `snap-01` and `editor-02` XML inventories were
present in the final normal run. A diff against `9af2040337` adds eleven
GoogleTest and five Python test declarations without removing any.
Seven dialogue tests failed on `300d705722` because their fixture created
the default manager. Switching it to the production factory fixed all seven.
The greeting can be selected while navigation is still loading. With the
longer capture delay in `752e60a642`, the same binary showed both reply
options before the controller chose the friendly response (`extra-02-*`).

The Lua suite on `053aa29608` intermittently failed two to four navigation
checks. A standalone OSG reader failed 6 of 40 reads of the same barrel.
The XML terminator fix in `2f883d0d0b` passed 160 of 160 reads. Relinking
the previous executable with just that change passed both runs of all 32
Lua checks with zero COLLADA load failures (`dae-lua-01`, `dae-lua-02`).
Use the CI example suite at `a1ba6fc9d7315c2158ef4c60349fc4e71b7ca343`.

Use the Shivering Isles checkpoints ending 623 and doorstep 337 from
[the campaign](SHIVERING-ISLES-PLAYTHROUGH.md). Supply the original observer
scripts as `observer_data` and a private copy of each save as `input_save`.
Run `oblivion_isles_track_quest.json`, then `oblivion_isles_save_roundtrip.json`
with the resulting quicksave. Pass the original checkpoint and both run
directories to `scripts/verify_isles_roundtrip.py --tracked-quest content:oblivion.esm:01e724`.
For `oblivion_isles_lock_cancel.json` use `--lock-cancel` and the doorstep
checkpoint. The verifier checks process identity, input hashes and the
decoded output against the observed live state.

## Sanitizer environment

The first full debug run hit Bullet’s process-wide thread limit after 2,228
passes. The engine test runner now registers the main thread first. The
scheduler fixture releases Bullet’s thread indices after all local schedulers
join. No physics assertions or test cases were disabled.

On the desktop, all 2,482 engine tests passed but LeakSanitizer
reported 19,942 bytes in 372 allocations (`asan-engine-05/`). One stack
entered D-Bus through SDL. Other stacks ended in unloaded libraries and
remain unattributed. The clean run used a private X11 display and isolated
the desktop buses. It does not clear the desktop-specific report.

```sh
ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 \
UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
SDL_VIDEODRIVER=x11 SDL_VIDEO_DRIVER=x11 \
DBUS_SESSION_BUS_ADDRESS=disabled: DBUS_SYSTEM_BUS_ADDRESS=disabled: \
xvfb-run -a --server-args="-screen 0 1280x720x24" \
python3 .codex/skills/openmw-build-test/scripts/run_checks.py \
  --repo "$PWD" --build-dir build/m15-sanitize --mode engine --jobs 2 \
  --timeout 21600 --output build/oblivion-compat/module-boundary/asan-engine-06
```

Use a fresh output directory for a repeat. The earlier runs retain their
original revisions. After `de1bb08210` only documentation, a screenshot
delay and the engine test harness changed through this checkpoint.

## Remaining work

Verify both builds after the combat and inventory move, including full
inventories, both games and sanitizers. Close the remaining gaps in
projectile visuals, menus, renderer, physics and component rules. Narrow
the concrete World header as the remaining state moves. The
[map](MODULE-BOUNDARY.html) tracks the boundary. A standalone link only
detects dependencies on absent implementations.
