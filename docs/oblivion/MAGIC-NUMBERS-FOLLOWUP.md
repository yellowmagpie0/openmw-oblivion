# Oblivion numeric constants follow-up

The [audit](MAGIC-NUMBERS.md) and [inventory](NUMERIC-LITERALS.tsv) describe the pre-change checkout at `5b77fb6eb9`. Use their line numbers with that revision. A row in the TSV can be an existing setting, a named limit, table data, a component index or a literal requiring work. Counts in that file are historical.

## Where to change a rule

| Domain | Owner and decision |
|---|---|
| Actor values | [Stable AV IDs and conversions](../../components/esm4/actorvalueids.hpp) use the same ordered list as script lookup. Keep the stored bytes. Use `skillId` for a zero-based skill slot and `skillIndex` for the inverse. The magic-effect, combat, inventory and save paths use `AV::ResistShock` for 68. |
| Conditions, packages and scripts | [Condition signatures](../../components/esm4/oblivioncondition.hpp) drive FormID traversal. Use `FUN_GetIsClass` for function 68. The package interpreter validates the recorded procedure counts at compile time. Leave the native procedure table intact. Script-facing procedure numbers differ from internal state IDs. |
| Saves | [Save feature versions](../../games/oblivion/state/saveversion.hpp) name each historical gate, including combat controllers at 68. Transitions that apply to a single version still use equality. Keep absent charge, condition, usage time and unassigned hotkeys distinct from depleted values. |
| Record layouts | [TES4 layouts](../../components/esm4/tes4layout.hpp) and [magic layouts](../../components/esm4/oblivionmagiclayout.hpp) describe the wire format. MGEF has a maximum length of 68 bytes. CSTY advanced data reaches the field at offset 68 by sequential reads. Projectile speed is read through the same checked decoder for utility and damage spells. |
| Effects and defaults | [Effect profiles](../../components/esm4/effectprofiles.hpp) preserve the exact combinations currently supported. Shared defaults apply only when the winning record supplies no override. The tutorial alchemy profile retains its measured inputs. |
| Actions and movement | [Process codes](../../games/oblivion/rules/processcodes.hpp) distinguish a missing field from an explicit state. [Sequence groups](../../games/oblivion/rules/sequencegroup.hpp) map file stems to native IDs. Playback checks the key array extent. Melee blend frames are signed. AI, movement and physics retain their separate timing rules. |
| Physics | [Unit conversions](../../components/esm4/physicsunits.hpp) retain both measured factors. [Collision fields](../../components/nif/tes4collision.hpp) separate packed filters, controller flags and node flags. The initial layer and bone masks are reference data. |
| Inventory and UI | [Hotkey limits](../../games/oblivion/ui/hotkeys.hpp) distinguish inventory and quick-key capacity. [Pin geometry and timing](../../games/oblivion/ui/lockpickrules.hpp) derive both the 68-pixel button width and resting position. Centering on the measured 402-pixel client moved the pins one pixel right in the 1280×720 run. Picking excludes level 100. Open admits it at sufficient magnitude. |

## Test evidence

Each row groups checks for one commit. Counts are executed tests from the local build helper. A dash means this suite was not run for that group. The runs used private game configurations, copies of saves and isolated displays. The local logs and fixtures are under `build/numbers` and `build/mq-dec16`. They include game data and are excluded from Git.

| Commit | Run | Component | Engine | Python | ASan + UBSan | Runtime or compatibility checks |
|---|---|---:|---:|---:|---:|---|
| `7214162b94` | av01, av02 | 3,377 | 2,508 | — | — | Staff of Thunderbolts hit, charge debit, timed weakness and damage through a cold reload. The follow-up ran 270 component checks. |
| `4b6b4b9ba9` | save01 | 3,378 | 2,508 | 664 | — | All 132 schema fixtures had identical pre/post binary saves and canonical JSON. Replayed shock damage across a save. |
| `0821b27ef2` | records02, recpy02 | 3,380 | 2,508 | 664 | — | Script and FormID graph reports matched the baseline byte for byte. Replayed the staff hit. |
| `1be98f5561` | ui01 | 3,382 | 2,508 | — | — | Level 99 lock, set a pin, break a pick, cancel and save. Ten picks became nine. |
| `7e292bb3c2` | stats03, stats03py | 3,392 | 2,508 | 664 | — | Saved while drawing a bow. After restart, the arrow attached, released and hit the player. Also replayed the shock hit and tutorial brewing. |
| `c5f8723cb5` | physical01, physical01py, san01 | 3,403 | 2,508 | 664 | 1,187 | Bow, staff, Baurus conversation while seated, reload and stand, outdoor walking, dart trap, lockpicking and tutorial goblin combat. |
| `669c586e4d` | final01, final01py, san02 | 3,410 | 2,509 | 664 | 1,193 | Repeated those routes and checked creature and player spells. The player hit dealt 6 damage and recorded Destruction use. The creature hit dealt 10. |
| `1ea0c8a871` | gameplay01, gameplay01py, san03 | 3,414 | 2,509 | 664 | 1,665 | Repeated combat, casting, furniture, outdoor and trap routes. Saved after the first staff hit, reloaded, received another hit and saved again. |

The second staff hit left 2,912 charge after 3,200 and 3,056. The saved modifiers contained one Health entry and one Resist Shock entry from the same caster. The second impact recorded damage at 30 per second and renewed weakness of 100. This run did not demonstrate overlapping weakness doubling the damage rate.

The alchemy run used the tutorial save with the Bruma driver dependency restored and the mortar selected at its displayed position. Only the local copy of the verifier used the current schema number 132 in place of 103. Acquisition, brewing and a reload at full Magicka passed. During an earlier reload the player regenerated Magicka before resaving, so the strict whole-actor comparison failed. The successful full-Magicka run used the same equality check. A final instrumented brewing replay (c3brew01) also passed the save audit.

`esmtool obscript` and `graph` on Oblivion.esm preserved the original 9,992-script and 1,167,016-key reports, including 3,665 pre-existing unresolved references. A separate dump of CREA, EFSH, MGEF and CSTY matched across the last three groups. The compatibility check compares output, without certifying that every pre-existing interpretation is correct.

## Coverage and scope

The component and engine binaries were also linked with GCC coverage instrumentation on changed translation units. The playthroughs checked game logs, saved state or both. Line counts include only executable changed production lines with counters, relative to the audit commit. They omit declarations without counters and are sensitive to inlining and which objects were rebuilt. They do not measure branch coverage.


The [per-file results](MAGIC-NUMBERS-COVERAGE.tsv) cover the production C++ diff from `dc08f62241` to `1ea0c8a871`. GCC recorded execution of **3,145 of 3,659 changed lines with counters (86.0%)**. The remaining 514 lines have zero hits. The figures combine unit tests, tool runs and instrumented playthroughs. Rebuilt objects started with fresh counters. Unchanged objects retained earlier counts. A zero denominator means there was no measurement for that file. This includes some header-only defaults.

Three files account for 200 missed lines. These are the first cases to exercise in further playthroughs.

| File under `games/oblivion/` | Unhit | Next checks |
|---|---:|---|
| `mechanics/oblivionai.cpp` | 80 | Evaluate package conditions on attributes, skills and current Health. Check the chosen procedure and inactive actor updates. |
| `mechanics/spellcasting.cpp` | 80 | Test touch range and Magicka damage against resistant targets, including caster cost and the target value after reload. |
| `scripts/oblivionscriptmanager.cpp` | 40 | Reveal a map marker twice, reload and verify discovery persists. Exercise scripted effect filters for attributes and skills. |

Consumables, pickpocketing and item drops also need direct coverage. Passing the routes above does not establish that every changed path ran.

The work addresses the audit's specific examples, including the 22 original uses of `68`. Existing named settings, compatibility tables, palettes, math coefficients and natural dimensions remain where they convey the intended data. The inventory has not been individually certified free of other unnamed rules.
