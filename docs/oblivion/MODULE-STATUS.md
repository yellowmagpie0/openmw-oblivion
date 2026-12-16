# Game module implementation and checks

[Visual design and merge map](MODULE-BOUNDARY.html) · fork point `f38591bc73` · pre-migration `9af2040337`

## RC3 integration rehearsal

The tested engine revision is `954652ee22`. The subsequent changes cover
scenario manifests, the review tool and documentation. Both local trials use
`openmw-52-rc3` at `e1f80dc736`. Neither merge was committed to the fork.

| Trial | Conflicted files | Blocks | Files needing review | Blocks needing review | Lines on both sides |
| --- | ---: | ---: | ---: | ---: | ---: |
| `a38a26a8ef` | 99 | 244 | 39 | 100 | 5,060 |
| `954652ee22` | 87 | 197 | 28 | 61 | 1,782 |

The source in every conflict matched the corresponding trial checkout.
Review labels in [review.tsv](rc3-review/review.tsv) follow file order.
M covers mechanical edits and R covers decisions affecting behavior, ownership,
ordering or formats. These are judgments. Several blocks share one decision.
Run from the repository root with Python 3.10+ and Git supporting `merge-tree --write-tree`.

```sh
python3 docs/oblivion/rc3-review/review.py build/rc3-review.html
python3 docs/oblivion/rc3-review/test_review.py
```

Use `--revision 954652ee22` for the measured snapshot. The default compares
HEAD with the same RC3 commit. Any change in a file's conflict sides invalidates
the labels for that file. Clean merges and unchanged conflict text still need
integration tests. The next port decision is how RC3's weather store will own
records while scripts and saves retain stable identities. See the
[visual review](MODULE-BOUNDARY.html#rc3) for the other decisions.

### Test evidence for the rehearsal

Local evidence lives under `build/oblivion-compat/rc3-merge/`. These results
cover the fork before importing RC3. The unrelated local edit to
`scripts/verify_azuras_star.py` remained in the combined checkout.

- `normal3`, `editor3`, `sanitize2` and `asan2` passed 3,375 component,
  2,491 engine and 154 editor tests. ASan/UBSan covered the component and
  engine inventories. Every previously recorded case ran. The 80 failures
  from an intermediate build disappeared after rebuilding objects compiled
  during a cell layout change, then rerunning the complete suite.
- `python2` passed 664 tests. The report has four separate checks.
  The combined executable passed 32 example and 14 Morrowind Lua checks.
  `off2` linked without the game module, rejected the Oblivion profile and
  passed both Balmora runs.
- `verified-scenarios.json` lists 26 accepted targeted runs, including
  retries and alternate configurations. Morrowind covered guild movement,
  cross-cell reload, a truncated save, waiting and healing. Oblivion covered
  the sewer, character menus, dialogue, audio, activation, jumps, waiting,
  quest tracking across processes and cancelling a lock attempt.
- `playback/rc3-weather2` used a private save with two diagnostic regional
  distributions. The A/B → B/A → A/B restart preserved rain, chance order,
  probabilities and fallback identities across 39 records. Both the Lua
  sequence and repaired console scenario activated seven weather types.
- Base-only runs logged missing expansion resources, including snow models
  in Morrowind and meshes and a hair texture in Oblivion. The guild and
  seven-weather runs with expansions loaded had no error-level messages.
  The muted sewer scenario allows the existing decoder warning. These
  checks do not cover full campaigns or a compiled RC3 integration.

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

## Earlier module verification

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

### Verified revision `049a124268`

Evidence paths are relative to `build/oblivion-compat/module-boundary/`.
Only documentation changed after the tested revision. The main checkout
retained an unrelated local change in `scripts/verify_azuras_star.py`.
The isolated build and playthrough checkout was clean.

| Check | Passed | Local evidence |
| --- | --- | --- |
| Standalone | Separate link and symbol check, profile rejection, Balmora and crowd save/load | `frame-evidence/frame-11/` |
| Combined | 3,373 components, 2,488 engine and 154 editor tests, no skips or missing cases in either build | `frame-main-11/`, `frame-main-editor-11/`, `frame-evidence/frame-11/{combined,editor}/` |
| ASan and UBSan | Same 3,373 component and 2,488 engine cases | `sanitize-frame-12/`, `asan-frame-12/` |
| Python | 664 tests including 13 boundary checks | `python-frame-11b/` |
| Lua | 32 example and 14 Steam Morrowind tests | `frame-evidence/frame-11-game-*` |
| Inspector | 9,992 Oblivion.esm units, zero frontend failures | `frame-evidence/frame-11/inspector-audit.json` |

### Playthroughs

All 18 scenario reports passed, including the two standalone runs. See
`frame-evidence/frame-11-{course.log,game-*,extra-*,wait,isles-wait}`.
These runs cover selected gameplay and recovery paths.

- Morrowind loaded Balmora, saved and reloaded with nearby actors, and
  recovered from a truncated save. After healing, saved health rose from
  25 to 83.8 and magicka fell from 100 to 87. A one-hour wait advanced
  the saved hour from 9.18 to 10.21.
- Oblivion covered the sewer start, character menus, activation, Dar-Ma's
  dialogue, public and exterior audio, and a Shivering Isles wait and save.
  Keyboard and gamepad jumps each reduced fatigue from 140 to 110.
  Quest tracking survived a new process. Cancelling the lock kept ten picks.

Use the CI example suite at `a1ba6fc9d7315c2158ef4c60349fc4e71b7ca343`.
For [Shivering Isles](SHIVERING-ISLES-PLAYTHROUGH.md), use copies of checkpoint
623 for tracking Deliver the Amulet and restarting from the new quicksave.
Use doorstep 337 to cancel a level 99 lock with ten picks remaining.
`scripts/verify_isles_roundtrip.py` checks process identity, input hashes
and decoded saves against observations from the running game.

### Busy-scene check

In the first pair, the 95th percentile varied during compilation. Both
binaries showed similar spikes when interleaved under load. After compilation
and testing stopped, six interleaved Balmora runs used the same 60 FPS cap,
collision avoidance, F5 and F9. The table pools `mechanics_time_taken` samples
from three runs per binary in `frame-evidence/frame-11-perf-idle-*.stats`.

| Morrowind executable | Frames | Median ms | 95th percentile ms |
| --- | ---: | ---: | ---: |
| Standalone | 2,642 | 0.652 | 0.854 |
| Combined | 2,671 | 0.650 | 0.832 |

This compares the cost of linking both paths in one scene. It does not
measure total frame time or establish parity with a pre-fork executable.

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
