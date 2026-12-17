# Numeric literals in the Oblivion implementation

> Historical audit. See the [implementation follow-up and verification gaps](MAGIC-NUMBERS-FOLLOWUP.md) for the changes made since this snapshot.

**Start with actor values.** One integer currently travels through effect definitions, combat, scripts, and saved modifiers without saying which stat it changes. A typed actor value and one shared elemental resistance lookup would remove eleven uses of `68` and make the corresponding fire and frost paths readable. A global replacement would break unrelated code.

[Searchable source inventory](NUMERIC-LITERALS.tsv) · Snapshot `5b77fb6eb9` · **7,220 literal occurrences on 5,608 lines in 371 files**. These are review candidates, including named definitions and data tables. This is a static report. No implementation was changed.

## Every occurrence of 68

The inventory contains 22 decimal `68` tokens. The locations below are relative to `games/oblivion/` unless prefixed with `components/`. Proposed names are illustrative.

| Meaning | Locations | Recommendation |
|---|---|---|
| Resist Shock, compiled defaults for weakness, lightning shield and resistance | `components/esm4/ability.cpp:97,111,116` | Store `ActorValueId::ResistShock` in the typed definitions for WKSH, LISH and RSSH. Convert only when filling the raw field. |
| Resist Shock, checking a passive effect and a staff's weakness effect and definition | `mechanics/effects.cpp:375,1102,1122` | Obtain the expected stat from the effect definition table. Keep rejecting mismatched records. |
| Resist Shock, resistance checked for SHDG damage | `mechanics/melee.cpp:1719`, `mechanics/oblivioncombatmagic.cpp:648` | Share `elementalResistance(effect)`. Keep DGHE → Resist Magic specific to callers that support it. |
| Resist Shock, negative timed modifier applied after impact | `mechanics/spellcasting.cpp:1607` | Carry the validated weakness stat through resolution. Preserve damage-before-weakness ordering. |
| Resist Shock, allowed timed modifier and sign constraint | `state/runtimestate.cpp:90,91` | Use a typed modifier policy for allowed stat and delta combinations. Keep the separate Turn Undead tag out of array indexing. |
| GetIsClass, condition function ID | `rules/aiconditions.cpp:396`, `components/esm4/formidfields.cpp:58` | Reuse existing `ESM4::FUN_GetIsClass` in `components/esm4/script.hpp:112`. Generate the display name and first-parameter FormID mask from shared metadata. |
| First save schema carrying combat controllers | `state/codec.cpp:2217,3877,5939`, `state/runtimestate.cpp:1344` | One `hasCombatControllers(version)` predicate for binary write, read, canonical JSON and validation. Preserve the inclusive lower bound. |
| Maximum accepted MGEF DATA length, bytes | `components/esm4/loadmgef.cpp:47`, `components/esm4/formidfields.cpp:219` | Share `validMagicEffectDataSize(size)` for lengths 24 through 68 in steps of four. Derive optional field presence from the same layout. |
| Offset in advanced combat style data | `components/esm4/loadcsty.cpp:105` | Byte 68 starts float index 17, `mAttackNotUnderAttack` in `components/esm4/loadcsty.hpp`. Decode the 21 floats sequentially into named fields using checked reads. |
| Resting pin Y coordinate, pixels | `ui/oblivionlockpick.cpp:16` | Already named `sBottom`. Derive it from button height minus pin height and inset if layout becomes dynamic. |
| Tumbler button width, pixels | `ui/oblivionlockpick.cpp:37` | Derive from column pitch and insets, currently 76 − 2 × 4. The matching pin coordinate is incidental. |

The condition table comment at `rules/native_condition_functions.inc:71` and the original OpenMW enum declaration are useful references. Neither is a new executable use.

## Recommended work, in order

### 1. Give actor values, skill indices and effect targets distinct types

`rules/actorvalues.cpp:56–70` already gives the canonical script names in index order. `rules/actorvalues.hpp:148` names only the dynamic subset. Define the full ID list in a dependency both the TES4 data code and the game can use. Generate the name table and count from it, pin the external values explicitly and check for gaps. Keep raw integers at file, script and save boundaries. Reject unknown IDs before indexing. Preserve sparse NPC modifiers, creature aliases and player-owned counters.

| Values | Meaning and examples | Better representation |
|---|---|---|
| 3–7, 8–11 | Agility through Luck, then Health, Magicka, Fatigue and Encumbrance. See `mechanics/actions.cpp:417–422` and `rules/actorvalues.cpp:118–156`. | Typed stat accessors. An attribute count of 8 and Health ID 8 serve different purposes. |
| 12–32, 21, 20 | Armorer through Speechcraft, 21 skills. Book skill 20 is the last zero-based skill index. `world/oblivionskilltraining.cpp:40,94,180,203`, `components/esm4/loadskil.cpp:64–73`. | Checked `skillIndex(id)` and inverse. Derive bounds from the skill table. Keep creature remapping in `rules/actorvalues.cpp:265–266`. |
| 33–36, 37–39 | Aggression, Confidence, Energy, Responsibility, then Bounty, Fame and Infamy. `mechanics/combatselection.cpp:215–284`, `state/runtimestate.cpp:109–118`. | Named AI accessors and the existing dedicated counter owners. |
| 43, 46–49, 52–53, 55, 57, 59 | Defend Bonus, Chameleon, Invisibility, Paralysis, Silence, absorb and reflect chances, Water Breathing, Stunted Magicka, Reflect Damage. `mechanics/effects.cpp:369–382`, `mechanics/melee.cpp:1706`, `state/runtimestate.cpp:89–92`. | Use a typed effect target and stat-specific modifier rules. |
| 61–68, 72, 255 | Resist Fire, Frost, Disease, Magic, Normal Weapons, Paralysis, Poison and Shock. 72 is the storage extent. 255 is Turn Undead specifically in `state/runtimestate.hpp:471`. | Derive storage extent from the ID list. Represent non-stat effects separately and retain their legacy wire encoding. |

**First check** — exercise all script name round trips, skill boundaries, invalid 72, and a shock hit followed by a second hit and reload. Compare melee and projectile resistance for fire, frost and shock. Confirm melee still rejects unsupported effects.

### 2. Remove duplicated effect and settings assumptions

* **Effect signatures.** `mechanics/effects.cpp:126–170`, `mechanics/oblivioncombatmagic.cpp:149–167,456–517` and `mechanics/spellcasting.cpp:886–905` compare entire flag words such as `0x01000870` and `0x00101c72`, schools, costs and associated data. First name each supported profile and centralize the predicate. Factor out flag meanings already used in `components/esm4/ability.cpp:133–140,256–258` including static actor value, suppressed magnitude and suppressed duration. Keep exact admission checks until tests establish which bits can vary. Verify compiled defaults against [the existing provenance file](M15-PASSIVE-ABILITY-DEFAULTS.json).
* **Poison.** `rules/weaponpoison.hpp:79–82` checks DGHE magnitude 10 and returns 10 again. Return the validated magnitude and name the acceptance constraint. `components/esm4/alchemy.hpp:11–16` matches a specific tutorial setup with skill 5, Intelligence 40, Luck 50 and mortar quality 10. Isolate it as a documented profile. Generalizing it requires separate potency evidence. `rules/ingredientuse.hpp:11–38` already distinguishes observed ingestion values from approximate mastery tables. Reading the authored spell magnitude directly would change gameplay.
* **Winning settings.** `rules/combatsettings.cpp:18–55` already resolves typed GMST overrides. Keep the named defaults there. Consolidate the temporary class fallback 143590 for `iClassCharactergenClass` at `rules/combatsettings.cpp:216`, `mechanics/oblivioncharactergen.cpp:85` and `world/oblivionskilltraining.cpp:61–84`. Share the setting and default while preserving load-order resolution. Similarly move duplicated spell speed 1000 and distance 10000 at `mechanics/spellcasting.cpp:570,577,781,794` into one projectile settings builder. Check both absent and overridden settings.
* **Identity.** Keep the named master-qualified roles in `world/oblivionroles.hpp`. Player base 7 differs from player reference `0x14` in `rules/runtimereferences.hpp:10`. Do not match local IDs across plugins. For miscellaneous counters 17 and 18 in `world/oblivionskilltraining.cpp:194,279,283`, use `BooksRead` and `SkillBooksLearned` while preserving existing save keys.

### 3. Keep save and record contracts in one place

* **Schema and state.** The index groups 589 lines under Schema, including 377 in `state/codec.cpp`. Use feature predicates shared by validation, capture, binary IO and JSON. Examples in `state/runtimestate.cpp:1108,1114,1138,1145` are 64 for spoken dialogue, 114 for player scripted abilities, 127 for cell owners and 128 for pending interior resets. Version 132 covers several fields, including projectile targets and effect duration. Keep `CurrentRuntimeStateVersion` as the latest version only. Preserve equality checks for transitional formats. Use explicit value tags for double 3 and string 4 at `state/codec.cpp:551–578`. Test just below and at each migrated boundary with older saves.
* **Limits.** `components/esm4/runtimelimits.hpp:8–9` defines the collection and string limits used by the reader. Use the collection limit for persisted maps in `scripts/worldcommands.cpp:351,361,554,611`, `world/oblivionownership.cpp:54,154,184` and `world/oblivioninteraction.cpp:1493`. Allow replacement at capacity. Keep the VM instruction budget of one million separate. Give the recursion depth 32 and draw limit 100000 in `world/oblivionlevelled.cpp:80,109` independent names. Share the 4096 model path bound in `rules/projectilerules.cpp:13` and `state/runtimestate.cpp:335`.
* **Record formats.** Centralize the repeated no-FormVersion and 0.8/1.0 header test in a TES4-specific reader predicate. Reuse layouts for loader, FormID traversal and inspection output. Examples include EFSH sizes 96/224 in `components/esm4/loadefsh.cpp` and `apps/esmtool/tes4.cpp:224`, and MGEF above. Test truncated, allowed short, full and oversized variants. Keep offsets independent of host struct padding.
* **Negative values.** `world/oblivioninteraction.cpp:346–360,971` uses −1 for absent item fields or an unassigned key. Convert to optional or named states at the boundary. Negative debits, direction vectors and negative effect magnitudes remain arithmetic.

### 4. Consolidate dispatch, actions and masks

| Family | What the values select | Improvement |
|---|---|---|
| Condition | 53 script variable, 56 running quest, 58 stage, 59 completed stage, 67 current cell test, 74 global, 79 quest variable. See `mechanics/oblivionquestguidance.cpp:69–96`, `ui/questguidance.cpp:424–430,596,674`, `mechanics/oblivionai.cpp:2765–2781`. | Use existing TES4 `FUN_*` names. Share names and parameter metadata while keeping evaluator support explicit per context. Preserve unknown and later-game IDs. |
| Package | `rules/native_package_queries.inc` maps native types, public procedures and ordered procedure arrays. `rules/aiconditions.cpp:332–347` selects indices including 7 and 32. | Name the procedure sequences in the table source, derive lengths and validate indices. Keep native order and unmapped entries. |
| Script | `obscript/scda.cpp:25–50,82–90` counts Set 0x15, If 0x16, Else 0x17, ElseIf 0x18, EndIf 0x19, Return 0x1e and block markers 0x10/0x11. Prefix 0x1c changes operand interpretation. | Use an opcode enum and one operand description per opcode. Keep reference index handling explicit. |
| Action | `mechanics/actions.cpp:129,236,250,1684` uses 4 for drawing, 5 after attachment, 3 for release and 6 for blocking. `rules/physicalcombat.cpp:248–319` packs movement at bit 12, weapon family at 8 and base group below. Groups 27–31 are block idle, block hit, block attack, recoil and stagger. | Separate process actions, animation groups and knocked states. Share pack/unpack helpers and derive lookup names from one group table. Test interruption and reload mid-action. |
| Flags | `scene/oblivionfurniture.cpp:147–152` uses the high two bits to distinguish chair (0x40000000) and bed (0x80000000). `components/nifbullet/bulletnifloader.cpp:462` excludes layers 15/18 from solid geometry. `components/resource/bulletshape.hpp:53` and `apps/openmw/mwphysics/scheduledobject.cpp:83–84` recognize trap layers 14/16. | Decode furniture kind once. Provide TES4 layer names and reuse the trap predicate after extracting the low six bits. Keep the collision matrix as verified data. |

### 5. Name units and gameplay decisions, derive dimensions

| Family | Examples and action |
|---|---|
| Units | `rules/projectilerules.cpp:78,86` converts world to Havok units with 0.1428767293691635 and back with 6.999040126800537. See also `components/esm4/physicalmotion.cpp:82` and `components/nifbullet/actorragdollphysics.hpp:55`. Share direction-specific conversion functions. Preserve both stored factors initially. Check round trips and arrow trajectories before deriving a reciprocal. Share the gravity default −73.57500457763672 in `mechanics/oblivionbow.cpp:238` and `components/nifbullet/ragdollvelocity.hpp:12` if the same policy owns both. |
| AI | `rules/pathgriddata.cpp:868` weights grid hops by 4096. `apps/openmw/mwgui/worldmapprojection.hpp:27` names a cell width. Reuse `Constants::ESM4CellSizeInUnits` where one cell is intended. The five nearest-node calls in `mechanics/oblivionai.cpp:1310,1312,4746,5074,5321` use a search radius. Give that its own name. Use `defaultFollowDistance` for 128 at 3920, 3935 and 4472. Keep vertical separation, arrival tolerance and door clearance independent. |
| Time | `rules/actorclock.cpp:10` resets above 100000 seconds. Share that boundary with `mechanics/frameupdates.cpp:258,516` and `state/runtimestate.cpp:1364,1367` while keeping reset and rejection distinct. Use a seconds-per-hour conversion for 3600. Preserve the difference between AI 30 Hz, physics substeps and the 0.016 second controller default. |
| Chance and Scale | `rules/masteryrules.cpp:14–16,148,188–191` uses draws below 100 and raw draws through 32767. Give these separate validated domains, preserving strict versus inclusive comparisons. Keep stat caps, lock boundaries and percent conversion distinct even when all use 100. |
| Physics and Math | Use named tolerances with units and distinguish squared distances. Prefer standard angle constants where precision permits. Leave polynomial coefficients, deterministic hash parameters and format-specific floating point math in small documented algorithms. Avoid tuning arithmetic solely for exact parity. |
| Shape | Derive extents and loop bounds from containers, especially animation keys and equipment slots. For 3-vector and 4-quaternion operations use existing math types or named component access. Matrix arithmetic rarely benefits from a constant named after the number three. |
| UI | `ui/hotkeys.hpp:10` defines eight inventory slots. `ui/hotkeys.cpp:12` and `state/quickkeys.cpp:47` reconcile nine quick keys. Name both capacities and test the last slot. In `ui/oblivionlockpick.cpp` use panel width for centering, derive pin dimensions, and separate the 0.28 second fall and 0.15 + Security × 0.0014 window from widget geometry. |
| Visual | Keep HDR coefficients, sky gradients and palette entries with their shader or theme. Share luminance weights 0.2126, 0.7152 and 0.0722 across `mechanics/oblivionai.cpp:10442–10443` and the luminance shader only where input color spaces match. Name vertex bindings 5/6/7 for lighting, offsets and rotations in the Oblivion grass path. |
| Rule | For remaining local formulas, identify the owner from the inventory's symbol and source. Prefer the record, existing settings or a derived quantity. Otherwise use a domain name and unit. Keep an already named field default beside its field unless multiple consumers duplicate it. |

## Scope and how to use the inventory

The TSV has one row per source line. Filter **Literals** as space-separated tokens, **Family** for the sections above, or **Path** for a subsystem. The enclosing symbol and role are navigation aids inferred from syntax, nearby fields and local tables. A mixed line gets one primary family. The source excerpt is authoritative for which operand a clue describes. For example, to find exactly 68 from the repository root, run

```sh
awk -F '\t' '$3 ~ /(^| )68( |$)/ {print $1, $2, $6}' docs/oblivion/NUMERIC-LITERALS.tsv
```

The scan used added lines in the zero-context Git diff from the pre-fork OpenMW commit `f38591bc73` to `5b77fb6eb9`. It covered `games/oblivion`, TES4 components, and fork additions in engine integration, inspection, Lua and shader files. Shared-file candidates include supporting physics, animation, rendering and UI changes. They document the Oblivion dependency only. Any implementation work should stay in the fork-owned paths and adapters.

Excluded original unchanged OpenMW code, identified unrelated refactors, tests, probes, build tooling, layouts, configuration, comments, string contents, 0/1/2 in numeric forms and obvious machine-width operations. Kept negative sentinels and domain powers of two. The scan includes named constants and tables so reviewers can see existing owners. It is a lexical inventory, with selected cases traced manually. Moved code and shared helpers can produce false positives. Macro expansions, implicit enum values and numbers encoded in text can escape it. The counts do not establish that every row needs a change or that every meaning has independent runtime verification.
