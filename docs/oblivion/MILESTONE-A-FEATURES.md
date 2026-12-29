# Official feature inventory

Run from the checkout, using the [quest handoff](MILESTONE-A.md) for DATA and OUT.
Pick a fresh output path. Local reports are TSV with machine-readable totals and
fingerprints in `summary.json`. The [review tables](../../scripts/data/oblivion_compat/coverage/)
are editable. Source locations refer to the tested files. Revisit source matches
after renames or dispatch refactors. All evidence here is historical unless marked
as a fresh audit check. P1 identifies likely progression or lasting state impact,
P2 bounded behavior or verification, P3 low-impact or potentially out of scope.
No priority excludes a feature. H9 owns residual coverage checks without a narrower
route. A site is a static candidate unless tied to an observation. Counts of uses
weight features by official occurrences, never by frame frequency or number of
players affected. A cited sample cannot verify every use.

```sh
export TMPDIR=/mnt/work/openmw
python3 scripts/oblivion_script_coverage.py --data "$DATA" --output "$OUT/commands-check"
python3 -m unittest discover -s scripts/tests -p 'test_oblivion*coverage.py'
```

## Commands

`a4-01/commands.tsv` and `missing-calls.tsv` join the C++ frontend's static calls
to `OblivionScriptManager::call`. Count a name once even if called both in script
predicates and elsewhere. M6 roles include every revision and classify statements
and assignment expressions as commands. Binary record conditions are separate.
Each use carries a compiled unit address, not player-entered console input.
Runtime source matching checks explicit name comparisons and the faction-flag
suffix table, stopping at OBSV100. A missing name can fault when reached with a
valid receiver. Even a dispatch branch can reject arguments, short-circuit a
missing receiver to zero, or lack downstream behavior. Partial denotes a reviewed
limitation, not a count of all possible failure paths.

* First observed unsupported example — [Vanua relic altar](KNIGHTS-OF-THE-NINE-PLAYTHROUGH.md#vanua-and-the-first-relic)
  SetRigidBodyMass on load. The Helm remained obtainable. See also [probe 741](CONTENT-DEPENDENCY-RESULTS.md#additional-targeted-checks).
* High-impact candidates — Activate Malacath's statue (script 01ec30 line 16)
  with the race flag unset. Obtain the Battlehorn library receipt (00b0a3 line 8)
  for the first time. In each case the missing operation precedes a relevant
  branch or mutation. No new gameplay failure is claimed. ResetHealth in the
  first Arena opponent is guarded by disqualification, so it does not prove
  a blocker to a lawful first win.
* Preserve M6's historical 287-name lock. Re-emitting the same source with
  `e0cfaea948:scripts/obscript_reference.py` yields 18 names only in the old set
  (including HasGrace, WhichHead and Candles) and three only in the current set
  (CreateFullActorCopy, PosWorld, ScriptEffectElapsedSeconds). See the compiler
  changes in `e76e35a75f`, `a50850a6c2` and `4689f6e549`. The current Python
  reference also differs from C++. To reproduce, retain the local output of
  `build/esmtool obscript REPORT PLUGINS...` in M2 order and run
  `python3 scripts/obscript_reference.py REPORT --output DIFF`.
  REPORT includes proprietary source and must stay private. This comparison
  measures reference drift. It cannot decide which implementation is correct.

## Conditions

`python3 scripts/oblivion_condition_coverage.py --data "$DATA" --output "$OUT/conditions-check"`
produces `conditions.tsv`, `contexts.tsv` and `unmatched.tsv`. Count one use per
winning CTDA or legacy CTDT. The context table splits INFO, PACK, IDLE and QUST
(dialogue, journal entries and targets). A PACK use can take two paths, loaded and
offscreen. IDLE can run through the dialogue resolver (PickIdle) or the native
idle resolver (recovery). Neither doubles the authored count. Journal updates can
fall through to the latter. Projection, missing subjects, discarded targets,
unavailable inputs and ambiguous procedures may still fail despite a branch.
All 124 IDs have callbacks in the retained native table. Source matching follows
numeric branches and the actual lookup labels, including faction handling.
`unmatched.tsv` lists any use missing a branch on at least one path, with the
zero-based condition ordinal and INFO parent quest. OR and earlier tests can
prevent a missing predicate from being evaluated.

* Try the Malacath followers' race dialogue (INFO 0579ca, condition 0) and
  Boethia (09f9a4, condition 1). Ten and twenty replies respectively use
  GetPCIsRace. Sanguine 01c106 checks clothing on the target. Unsupported
  conditions can disqualify a response in `findDialogueInfo`. These are
  candidates for B5, separate from the commands on the shrine itself.
* Other responses may win. Do not infer that a
  campaign failed. Even MQEndgame has a quest-level IsActorEvil condition.
  Check a specific INFO after completion. For a first animation example see
  BaurusCheckEmperor 067194 (GetIdleDoneOnce). Prior tutorial progress
  survives this inventory.

## Event dispatch

`python3 scripts/oblivion_event_coverage.py --data "$DATA" --output "$OUT/events-check"`
compares source declarations (reference AST cross-checked against line starts)
with reviewed production senders in `events.tsv`. Count one block including
empty bodies, plus one implicit result for a unit's nonempty stray statements.
OnPackageEnd is the [same event](FIGHTERS-GUILD-PLAYTHROUGH.md#pinaruss-escort)
as OnPackageDone. The 337 winning blocks include 143 aliases. Filter counts
describe the reference parse. Recheck the M6 differences before relying on
specific argument shapes. Source anchors assert that a reviewed path exists.
They cannot prove payload, timing or delivery on every route.

* `unmatched.tsv` includes all 32 OnAlarm blocks. Trigger an alarm around
  Harrow (01fb19, stage mutation) or a Blind Monk (1778b2). Twenty-two parse
  with multiple arguments. The current generic dispatcher tests only the
  first. Six blocks belong to TestMessageBoxScript and remain counted.
* Sell a statue (02ab49) on the Collector route and check which state
  changes after the trade. Both OnSell entries lack a production sender.
  Test a magical projectile against a Garlas target (Knights 000d77) for
  OnTriggerMob. The normal trigger loop visits actors only.
* Seven object-style entries in effect units need a binding/reachability
  decision. Three are empty. The [Gate reuse replay](ALLIES-FOR-BRUMA-HANDOFF.md#when-a-second-gate-reuses-gore-steeple)
  covers OnReset for previously instantiated objects in a reused suite. F5
  still needs ordinary timed resets and stored-object persistence.

## Record fields

`python3 scripts/oblivion_field_coverage.py --data "$DATA" --output "$OUT/fields-check"`
streams the M1 census for each plugin and compares every record type with
the independent M14-based walk. `records.tsv` separates revisions, winners,
deleted winners and live definitions. Active here includes disabled and
unused content. `fields.tsv` counts logical subrecord pairs after decompression
and XXXX size decoding. GRUP containers and size wrappers are structural.
TES4 headers have no form keys. Their seven pairs and 52 uses are included in
the field total, separate from the 63 content families. All revisions and bytes
are used for the skip comparison because esmtool reads one file at a time.
See `skip-payload-sizes.tsv` for active counts by length.

* [M1](M1-TES4-PARSING.md) had 88 skipped pairs. The current allowlist has 73
  and 50 were observed. All 23 allowances without skips are listed in the
  summary. These include effect data, idle conditions and merchant containers.
  A reader label means the tool reported no skip and the runtime type is
  registered. It does not certify retention of every bit, interpretation by
  gameplay code, or correctness of defaults. See the separate condition,
  magic, encounter and media reports. The engine uses a typed LSCR loader
  even though the tool still reports RawRecord. ANIO and SBSP have decoders
  but no corresponding types in the runtime store tuple.
* First substantial candidate — FallenRockCave (CELL 02a576), REFR 014f19
  has XLCM −2 on LL2Tomb100 (LVLC 0340cf). All 272 live XLCM fields sit on
  LVLC placements. The reference loader skips them. Check actual encounter
  selection at two levels in E2 before chasing exact probabilities.
* XLOC is a partial skip. The tool skips 25 four-byte tails across revisions,
  leaving 23 affected live records (22 doors and a container) out of 2,892
  locks. Check 0539ca in the northeast Watch Tower captain's quarters. The
  other partial pair is RACE/DESC, five one-byte values out of 15. Other
  significant omissions include regional object data and tree metadata. The
  allowlist explains low-priority metadata deferrals. No skips were waived.
