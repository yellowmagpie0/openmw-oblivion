# Game module implementation and checks

[Visual design and merge map](MODULE-BOUNDARY.html) · fork point `f38591bc73` · pre-migration `9af2040337`

## What to keep when merging

- Keep the standalone factory in `apps/openmw/defaultsession.cpp`. Only
  `apps/combined/session.cpp` selects between the two implementations.
  `OPENMW_WITH_OBLIVION=OFF` removes the optional libraries from the game
  executable. Tests and the separate ObScript inspector can still build them.
- Preserve existing ESM4 readers, record provenance, NIF decoding, Bullet
  integration and engine ownership. Review changes in these areas separately
  from the game rules. The shared libraries still contain format-specific
  logic, save metadata, settings and shader bindings.
- Extend the game under `games/oblivion/`. Publish prepared state and services
  together. A failed load must leave the outgoing references, AI, scripts,
  inventory and physics usable. Pathgrid definitions live with the content,
  and the save transaction retains their mutable overlays.
- Keep profile selection out of the actor loop. `mwmechanics/actorupdate.hpp`
  compiles the loop twice. Bind the member pointer once. Inside a batch,
  use concrete frame methods and precomputed stat views. Recheck busy scenes
  if adding a per-controller call or changing physics synchronization.

The non-public dependency to watch is `games/oblivion/world/game.hpp`.
The nested game adapter has access to private world state. The default
engine can link without it, but edits to those internals can still break
the combined build. Avoid adding access for unrelated managers.

## Verification

Use `python3 -m unittest scripts.tests.test_game_boundary` to check source
and CMake dependencies. Build the standalone target in a separate directory.

```sh
cmake -S . -B build/standalone -DOPENMW_WITH_OBLIVION=OFF \
  -DBUILD_OPENMW_TESTS=OFF -DBUILD_COMPONENTS_TESTS=OFF -DBUILD_ESMTOOL=OFF
cmake --build build/standalone --target openmw
```

Re-enable the module and tests for the combined build. Compare XML cases by
suite and name with the earlier `snap-01` and `editor-02` runs. Relative to
`9af2040337`, the source diff adds 17 GoogleTest and 13 Python test
declarations and removes none. See the [test workflow](../../.codex/skills/openmw-build-test/SKILL.md)
for inventory, environment and binary checks.

### Checkpoints

Evidence paths are relative to `build/oblivion-compat/module-boundary/`.
The local logs, commercial data and player saves stay outside Git.

| Revision | Result | Evidence |
| --- | --- | --- |
| `6de37fa6e1` | 3,373 components, 2,488 engine and 154 editor tests passed with no loss against the earlier XML inventories. | `frame-evidence/frame-10/{combined-02,editor}` |
| `4a45421067` | ASan and UBSan passed 3,373 component and 2,485 engine tests. | `sanitize-frame-08`, `asan-frame-08b` |
| `049a124268` | 664 Python tests passed, including 13 boundary tests. | `python-frame-11b` |

### Runtime checks

The previous full course at `e40fb9b173` passed the 32 example Lua tests
and 14 Steam Morrowind tests, Balmora save/load under normal and crowded
conditions, truncated-save recovery, healing and waiting. Oblivion covered
the sewer start, character menus, jumping, activation, a Dar-Ma dialogue
choice, a one-hour wait, public and exterior audio and the two save checks
below. These runs cover selected scenarios.

Use the CI example suite at `a1ba6fc9d7315c2158ef4c60349fc4e71b7ca343`.
For [Shivering Isles](SHIVERING-ISLES-PLAYTHROUGH.md), use copies of checkpoint
623 for tracking Deliver the Amulet and restarting from the new quicksave.
Use doorstep 337 to cancel a level 99 lock with ten picks remaining.
`scripts/verify_isles_roundtrip.py` checks process identity, input hashes
and decoded saves against observations from the running game.

### Regressions found along the way

- `d3e8916e0c` fixed the Balmora crowd crash. `2f883d0d0b` fixed intermittent
  COLLADA reads. The isolated reader went from six failures in 40 reads to
  160 consecutive passes.
- `2d05eb0f95` fixed Bullet thread-index exhaustion in the debug test process.
  `906f2f1855` restored independent inspector linking. Its Steam Oblivion.esm
  audit parsed 9,992 units without frontend failures.
- The M15 synthetic wait fixture lacks required action state. Its save was
  rejected before and after extraction. The course uses a Shivering Isles
  wait instead and keeps admission checks intact.
