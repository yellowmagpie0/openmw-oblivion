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
- `beb0afe62d` moves script phase ordering to the ObScript manager.
- `5f1dc0a514` separates the staged load plan from the default state manager.
  A temporary detached checkout allowed syntax checking while the preceding
  build ran. Confirm both load paths and rollback in the linked build.
- `ce10d3974d` checks direct includes, link declarations and extracted entry
  points. These checks do not prove the whole base is independent.

## Next

Integrate and verify the state changes. Continue from the remaining native
save operations on `MWBase::World` and runtime ownership in `worldimp`.
The script manager itself, actor loops, scene, controls, audio, dialogue,
Lua and component rules still contain fork-specific dependencies. Keep each
extraction paired with removal of its base caller. The standalone build,
full suites, performance and gameplay gates remain open.
