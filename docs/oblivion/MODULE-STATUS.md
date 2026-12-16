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

## Local evidence

Under `build/oblivion-compat/module-boundary/`, `phase-tests.log` records 64
script and clock tests at `beb0afe62d`. That build passed Balmora quickload
and a Shivering Isles ending load, save and live-state comparison in
`mw-before-state-02` and `si-before-state-02`. A provisional standalone
link using `143556c476` engine objects and the new default factory passed
`mw-default-02` and `mw-default-magic-01`. The latter saved health rising
from 25 to 86.4 and magicka falling from 100 to 87. These are intermediate
checks. Repeat after integration.

## Next

Rebuild both configurations and exercise the new snapshot exchange and
script batch. Migrate the remaining script host and runtime ownership,
actor loops, scene, controls, audio, dialogue, Lua and component rules.
Keep each extraction paired with removal of its base caller. The standalone
link alone cannot detect game logic still compiled into shared sources.
Full suites, performance and final gameplay gates remain open.
