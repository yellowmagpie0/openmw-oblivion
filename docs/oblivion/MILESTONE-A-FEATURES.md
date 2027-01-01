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
mkdir -p build/evidence
export TMPDIR="$PWD/build/evidence"
python3 scripts/oblivion_script_coverage.py --data "$DATA" --output "$OUT/commands-check"
python3 -m unittest discover -s scripts/tests -p 'test_oblivion*coverage.py'
```

## Reproduce the combined audit

Use the checkout's built `esmtool` and `bsatool`. Create a **fresh** DEST for
each run. For a new install or changed data first [generate the resolver
probe](#magic-effects-and-delivery) and point PROBE at that directory.
This run reused the verified `placement-all-02` on unchanged inputs.
Without the private archives, remove the options `--campaigns`,
`--base-course`, `--uiwork` and `--playback-log` and their arguments.
The inventories remain available, with no new archive joins.

```sh
set -e
mkdir -p build/evidence
export TMPDIR="$PWD/build/evidence"
DATA="$HOME/.local/share/Steam/steamapps/common/Oblivion/Data"
OUT=build/oblivion-compat/milestone-a
DEST="$OUT/final"
PROBE="$OUT/placement-all-02"
CAMPAIGNS=build/evidence/campaigns
COURSE=build/uiwork/escape1713/course
mkdir "$DEST"
python3 scripts/oblivion_coverage.py --data "$DATA" --output "$DEST/base"
python3 scripts/oblivion_coverage.py --data "$DATA" --through Knights.esp --output "$DEST/official"

oblivion_report() {
    family=$1
    shift
    python3 "scripts/oblivion_${family}_coverage.py" --data "$DATA" --output "$DEST/$family" "$@"
}
for kind in script condition event; do
    oblivion_report "$kind" --campaigns "$CAMPAIGNS"
done
oblivion_report field
oblivion_report magic --evidence "$PROBE"
oblivion_report ai --base-course "$COURSE"
oblivion_report activation --evidence "$PROBE"
oblivion_report creature --evidence "$PROBE" --placements "$DEST/activation" --campaigns "$CAMPAIGNS"
oblivion_report menu --uiwork build/uiwork
oblivion_report media --campaigns "$CAMPAIGNS" --playback-log "$COURSE/config/openmw.log"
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

### Command review

Run the same script with `--campaigns build/evidence/campaigns` for
`a5-03b`. The optional input is the frozen [journal collection](CAMPAIGN-AUTOMATION.md).
`chapters.tsv` checks verified chapter name, input and ending save digests
and difficulty against the journal, recording journal and log hashes. No
new save comparison. 316 linked chapter logs (160 main, 139 Brotherhood,
17 Fighters), 92 at zero difficulty, one at −50 and 223 at −100. Keep the
45 recorded unsuccessful attempts separate. Only Brotherhood through
weekly reset has a documented full unattended pass. Fighters automation
stops after the two Anvil contracts. Main still needs H3.

`traces.tsv` counts M7 ObScript operation labels matching official names
plus the two Activate variants. 34,773 labels for 64 names. Repeats and
internal calls can log, many queries do not. A label isn't proof the
command completed. Of 272 names, 36 have a separate linked check (including
failures and related checks), 47 more only a log label, 189 neither. All
175 missing-dispatch sites remain. `missing-calls.tsv` shows the first
three calls on later lines in the same entry to help prioritize inspection.
Conditional branches can be unrelated. RefreshTopicList comes last
in each of 24 dialogue results (join the INFO key to `voice.tsv` QSTI).
23 are spread over **all 21 master training quests**. Verify redisplay
before inferring lost progression. SetCellFullName precedes ownership or
stat updates. SetItemValue precedes upgrade actions in Battlehorn but
is last in the six Thieves Den upgrade scripts.

`deferred.tsv` shows 26 explicit fallbacks in successful chapters, separate
from the 175 static missing sites. Replay one at a time from the preceding
journal save if needed. Diagnostic count alone does not prove the actor
was affected, or that another path failed to apply the effect.

| Owner | Log chapter and unit | What to check |
| --- | --- | --- |
| E3 | siege 06946e ×12, deadlands/ascent/feast 022c88 ×7 | Siege fire and Spiddal plant damage |
| E3 | sands 053f29 ×2 | Celedaen's skeleton summon before the theft |
| D6 | battlefield 01e72f stage 31 | Bruma cheer cast on marker |
| E3 | elder-council 03b661 | Dagon remove/add area attack, one each |
| D6 | promotion 0253c2 stage 30 | Two Lucien ability removals before Purification |

Also check non-player GetLevel (constant 1, 35 unqualified Isles calls
in seven units vs 357 explicit Player calls), TrapUpdate (22 calls rely
on collision damage instead), and Reset3DState (133 sites, ACTI-specific
path). These account for the three newly classified partial commands.
E2 can start at SE12GnarlScript line 118. F7 can start at OblivionLavaBlast
line 62. Keep H9 on PC-only, test and shared setting/roll checks.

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

### Condition review

Use `--campaigns build/evidence/campaigns` as for the command review.
In `a5-04`, `chapters.tsv` matches all 316 inputs. `traces.tsv` groups
423,105 diagnostic values for 57 functions by log and status. A zero value
can be valid. Five separate Unsupported results precede exactly five
logged rejections in `skipped.tsv`. All three distinct INFO are present
in the static unmatched list and have candidate audio. No causality
assigned to the audio, or to a particular outcome. These observations
cover response filtering, not play of the owning quest. Of 124 functions,
seven have linked checks, 53 more have dialogue value traces alone,
64 neither. The logs sample diagnostic paths only.

* D3 — Fighters associate log line 27125, rat-contract 2213 and shop-contract
  10703 skip FG00Expulsion 025e2a after function 197. Check a real theft
  and restitution from a pre-incident save. Murder uses a different flag.
* F1 — Brotherhood west lines 19553 and 19559 skip GenericKhajiit 0a343e
  and 0a348b on function 41. B5 owns the separate Sanguine checks.
* 200 unmatched INFO conditions span 154 records, 263 IDLE conditions span
  185 records and one belongs to MQEndgame. Do not add these to the
  381 uses of wholly missing functions. The difference of 83 comes
  from IDLE MenuMode and IsWaiting through the dialogue evaluator.
  ID 224 has an explicit birthsign branch despite its shared lookup name.
  The separate ObScript GetIsPlayerBirthsign command is still missing.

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

### Event review

`a5-05b` uses `--campaigns build/evidence/campaigns` with the same
316 chapter logs. The host prints dispatch **after** filter selection
and **before** execution. `traces.tsv` matches 30,764 entries to 868
distinct winning (unit, normalized event) pairs across 17 context/event
types. This includes 11 OnHit units and the MQ05 OnDrop at basement
022b1c followed by stage 35. The other 121 traces are accounted for.
Prior Maborel's horse (00cbca, 92) and Shadowmere (00cbc9, 29) ran their
master OnPackageEnd handlers. C3 must check the Horse Armor overrides
separately. No unrecognized dispatch in this sample.

Multiple blocks in a unit can share one name. 13,471 entries correspond
to 13,052 winning unit/event pairs. GameMode, MenuMode and ScriptEffectUpdate
are deliberately absent from the dispatch log, leaving 11,199 non-frame
pairs. Absence from three courses carries no verdict. Separate links cover
the Alval dinner and allergy after restart, Haskill's timed script, Lucien's
sleep interruption and the Watchman. Recheck alternative handlers and
filters even when the event type has a linked observation.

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

### Field review

`a5-06` compares 569 content and seven header pairs. 514 reader,
five header, 48 skipped, six without a typed store, three partial.
The 50 pairs with explicit skip telemetry include two partial ones.
`discarded.tsv` adds LVLC/LVLO to partial **separately**. The loader
consumes but discards one eight-byte entry out of 4,231 at unplaced
TesKvatchCreature 027812. LVLI has its own tested compact format.
A silent loss outside these inspected paths can still go undetected.
The two ROAD networks have a registered store but no direct typed
retrieval found in gameplay code. F1 should check long travel against
the active PGRD route before assuming a navigation defect.

Rechecked [M2](M2-FORM-IDENTITY.md#rechecking-the-graph-for-quest-markers)
with `python3 scripts/oblivion_compat.py form-graph --esmtool build/esmtool
--oblivion-data "$DATA" --output build/evidence/graph-check` (fresh
directory). `a5-m2/acceptance.json` records 2,952,906 edges, restart and
runtime index reorder stable, zero enable-parent cycles, no stale rules.
Of 4,367 reviewed unresolved edges, 4,339 name the engine-created player,
24 point to absent region 078856 (G3), two to missing sound 010b5f
(G6) and Knights spells 000e01 and 000e04 have absent script references
020ae4 and 020ae2 (D5). Check actual armor and Woodland Grace effects.
These are installed data exceptions. Do not manufacture missing forms.

`a5-06-components/verification.json` records the exact filter and XML
inventory for the loader, raw record, FormKey and form field tests.
Repeat with the repository's `run_checks.py`, `--mode components`, and
`--filter "$(cat "$OUT/a5-06-components.filter")"`. 153 tests in
34 suites passed. `fields.tsv` links focused cases for 89 pairs and
related graph checks for two others across 28 types. Tests of malformed
layouts and boundaries count only for that scope. All 576 have a
structural census. 485 still lack individual verification links.

## Magic effects and delivery

```sh
OBLIVION_UI_DATA="$DATA" OBLIVION_COVERAGE_DATA="$DATA" \
  python3 .codex/skills/openmw-build-test/scripts/run_checks.py --repo "$PWD" \
    --mode engine --filter 'Official/InstalledOblivionResolvers.*:Stock/InstalledOblivionMagic.*' \
    --output "$OUT/magic-probe"
python3 scripts/oblivion_magic_coverage.py --data "$DATA" --output "$OUT/effects-check" \
  --evidence "$OUT/magic-probe"
```

The opt-in [resolver test](../../apps/openmw_tests/mwworld/testoblivioninstalledmagic.cpp)
loads all 11 files in the engine store. The join checks the verified XML hash,
order, keys and entry counts. Run it with the same Data directory as the report.
`effects.tsv` covers the union of definition and used codes. `entries.tsv`
counts EFID/EFIT pairs once, even when a script is attached. `delivery.tsv`
splits by code, source class, range and checked operation. T means the shared
timed-magic operation accepts the effect (also used for some instant effects),
I means instant equipment damage and a dash means neither. Special paths such as
summons, charms, opening locks and scripted powers are outside those operations.
`sources.tsv` separates effect-bearing records from the equipment or books
that use them. Check the method column and enchantment link. Only the effect
record contributes to the 6,270. 161 entries have scripts and 325 have area.

| Input | Actual checks on winning records | Remaining risk and first check |
| --- | --- | --- |
| Spells and powers | Generic player delivery with projectile check accepted 636/690 ordinary spells, 75/82 powers and 151/185 lesser powers. All 326 named merchant candidates resolved (311 in the master and 15 from Thieves Den). | Some are NPC, test or scripted spells. Haskill and Z004 have separate paths. Seven of 60 ordinary Spell Tomes spells rejected, including Night Form 0011e0, Pride of Hirstaang 0011ea and Fenrik's Escape 00122d. Verify learned use in C2. |
| Scrolls and mixtures | All 308 enchanted scroll books resolved (307 master plus one Razor, 305 distinct enchantments). Of 269 ALCH, 178 matched drink and 79 poison. | 343 scroll enchantments exist. Check scripted alternatives for the 12 remaining ALCH. [Felldew](CONTENT-DEPENDENCY-RESULTS.md#coverage-by-case) illustrates a special path. |
| Staves | 30/228 resolved without a script host. Of 198 rejected, seven had no enchantment, 48 enchanted records have an attached script or a scripted effect, and 143 have neither. | Staff of Worms 04a24e uses REAN with no reanimation handler. Check the artifact on a corpse. Reuse [Xedilian's scripted Crystal Staff](SHIVERING-ISLES-PLAYTHROUGH.md#third-judgment-nexus-and-the-resonator). A scriptless probe misses that admission. |
| Archery | 34/71 enchanted bows matched `oblivionInstantBowEffects`. Playback rejects all 71 enchanted ammunition definitions (65 master, six Thieves Den). | E1, compare a normal shot with one using 008a4e. Try OBDaedricBowHatred1 014d65 separately. No combat replay here. |
| Charged melee | Static comparison with `prepareWeaponEnchantment` places 378/713 enchanted weapons outside the permitted code combinations. 335 candidates still face charge, target, duration, script and other checks. | E1, check a charged Volendrung 09db4f against a live target. All eight Mehrunes' Razor variants, seven Blade of Woe upgrades and the Vile Lair Eviscerators have unsupported combinations. Rejection can prevent contact resolution. |
| Worn items | All effects independently changed an actor value on 717/749 apparel enchantments, some on 16 and none on 16. Linked armor and clothing are tabulated separately. | No modifier can also mean a zero value, a script or a separate path like worn fire damage. Check actual equip, expiry and save state. |

All 323 ability, 34 disease, 176 ingredient and 150 sigil records have effect
operation checks. These do not exercise their host-specific application. Likewise,
readiness and delivery never certify impact, visuals, stacked modifiers, ownership
or reloading. Individual historical observations in the review table are additional
to these probes. Retain [M19's installed spell and item evidence](M19-UI-EVIDENCE.md#input-spells-and-effects).

### Magic review

`a5-07b` repeats A4 on the later `placement-all-02` probe. The 6,096
source rows and delivery breakdown agree byte for byte. 2,600 have
specific resolver results, 1,610 operation checks only, 1,102 link to
apparel results and 784 use source constraints. Of 95 ordinary delivery
rejections across spells and powers, 57 include a scripted effect.
[Timed application checks](../../apps/components_tests/esm4/timedmagic.cpp)
and the combat magic profile passed 25 filtered component tests in
`a5-07-components`. 35 codes have linked observations, 22 focused checks,
96 neither beyond the generic inventory. Some observations cover a menu
or timer only. Do not extrapolate to every attached weapon or spell.

* Of 161 SCIT in `entries.tsv`, 154 name 105 live SCPT records. Two
  target LAND and REFR on TestPoof and MS40TestSpell (H9). Three are
  null, including Sheogorath's rat poison 026b08 (B5), RitualofDeactivation
  025357 and DarkNightBless 0cbf18 (D1, establish actual use). Two are
  the unresolved M2 Knights links. NDGreetingsScript 000d0d adds/removes
  NDAbArmorCumulative and NDArmorBootsSCRIPT 000dba adds/removes
  NDAbWoodlandGrace. D5, verify the full set bonus and boot behavior.
  A missing link alone does not establish an expected effect.
* The seven object-style events in effect scripts map to five SCPT
  records. Three empty OnActivate entries, two apparent test cases
  (ErikTestSpell1 and SETestTimeStop, H9) and SE11DopplegangerSpell
  (D4, 016eb5) account for six. The other GameMode links through
  055754 to both a test spell and 055758, the enchantment on Ruin's
  Edge 055757. [Syl's reward](SHIVERING-ISLES-PLAYTHROUGH.md#syls-verdict)
  survives on the earned save. The bow resolver rejects it. E1 should
  check firing and hit effects on that save.

## AI packages and procedures

```sh
python3 scripts/oblivion_ai_coverage.py --data "$DATA" --output "$OUT/packages-check"
```

`packages.tsv` counts 7,668 PACKs by type. `definitions.tsv` retains each
schedule and the first direct and script users. All 13,106 PKID links resolve
on 3,456 of 3,636 actors. 6,593 distinct packages have direct users. 285
AddScriptPackage sites name 112 packages including 80 additional ones.
995 have neither link. Unlinked and the 180 actors with no direct list stay
in scope. The type and flag distributions and all 6,830 conditions match
[M14](M14-NAVIGATION-DETECTION-AI.md). Its 1,187,866 active records differ
from the A4-04 total by two. M14's raw master-slot key conflates local REFRs
0547a2, 00c713, 00c714 and 00c716 in Battlehorn and Knights. Records
00c713 and 00c716 are deleted in Battlehorn. A2/A3 identity rules
preserve the two additional active records. None are actor or package records.

* `aiphase.cpp` maps all 12 types to engine procedures. Pursue is dynamic.
  `oblivionai.cpp` has resident and unloaded paths. On arrival CastMagic
  defers at WaitingForM16Action without a corresponding cast found. F1,
  observe Tar-Meena at 0693fc, the only linked one of five. UseItemAt,
  Travel and Escort have successful campaign examples. Neither action
  coverage nor behavior across every unloaded schedule is established.
* `flags.tsv` compares the 24 used bits with named flag references in
  games/oblivion. 15 matched, three reserved bits retained on 0292a7.
  Six unmatched bits affect 2,266 definitions (1,967 linked). Check
  SkipFalloutBehaviour (1,766), DefensiveCombat (454), ContinueIfPlayerNear
  (203), AllowSwimming (160), UseHorse (81, Honmund 00c4db in F6) and
  NoIdleAnimations (7). A numeric mask or behavior independent of a flag
  can evade this check. Preserve M14's one reviewed Find object filter.
* `procedures.tsv` compares the [native query tables](M15-NATIVE-RULE-PROVENANCE.md#native-package-queries-and-combat-getup-admission)
  with potential authored callers. 45 raw codes, 43 in 40 arrays, 119 slots
  including 40 terminals. There is no PACK procedure cursor. Travel, Wander,
  Sleep, Follow with matching live target and Ambush have possible arrays
  (5,095 definitions). Combat has its own. Unknown progress can reject a
  query. Candidate counts overlap across codes. Execution per code is unknown.
* The public package mapping fixed Caminalda. Procedure queries remain a
  distinct F1 risk. The generic script host still uses a combat constant or
  the engine ordinal. Check MG17Script 015202 L178 first. Nine script calls
  plus nine PACK and 97 IDLE conditions use GetCurrentAIProcedure. The IDLE
  evaluator can return unsupported where the generic one yields a number.
  Do not infer native procedure execution from a passing package route.

### AI review

For `a5-08b`, add `--base-course build/uiwork/escape1713/course` to the
command above. This reuses [pc68](M19-UI-EVIDENCE.md#menu-and-title-replays),
master and observer only. `traces.tsv` aggregates by actor reference and
package, checking selection type and separating replaced definitions.
Of 16,632 selections, 114 have no package and 633 name 22 master
definitions since overridden by Battlehorn or Knights. C3 and D5 must
check those schedules with the plugins loaded. The other 15,885
(152 high, 15,733 low process) cover 1,532 actors and 2,845 winning
packages. 4,823 winners have no selection in this log. 781 have some
logged action, wait or dialogue completion. Several types normally stay
active. These are traces, without assertions on the intended result.

* Of the 2,845, 432 use unmatched flag bits, including 28 UseHorse.
  Glenroy 032a16 reached his destination on Accompany 00bf21 (line
  182982). F6 still needs separation and recovery. Tar-Meena 034ebc
  reached the deferred action at 12.015 game hours (55425, low process).
  F1, compare her resident cast and follow-through.
* Five exhausted route attempts affect three PACKs. Follow 1771fd
  stalled on both dogs at 8.60 (F6), Wander 0c47bf on swimmer 06e408
  (F1) and 037e45 on two prison rats. 30,515 preparation failures come
  from just 11 actor/package pairs, including 27,296 on rat 047b66.
  Inspect local pathing in F1 if movement is affected. Blocked diagnostics
  are throttled. The tutorial still finished.
* `a5-08-checks` passed 27 component and 66 engine tests selected for
  phases, conditions and package services. All 12 types have at least a
  mapping or gait check. FleeNotCombat has no linked gameplay example
  (F1, TG06FleePrisoners 00cd8c). The
  [query fixtures](../../apps/components_tests/esm4/aiconditions.cpp)
  check raw 6, 9, 13 and 44 with a supplied cursor. The
  [engine test](../../apps/openmw_tests/mwworld/testoblivionworld.cpp)
  expects Unsupported on an authored Wander procedure query. All 45
  raw codes still lack a per-code execution check. The A5-03 generic
  GetCurrentAIProcedure branch therefore moves to partial. The two
  corresponding A5-04 IDLE query names gain focused evidence.

## Creatures and animation groups

Use the same 11-file resolver run as magic, with creature properties enabled.

```sh
python3 scripts/oblivion_creature_coverage.py --data "$DATA" --evidence "$OUT/magic-probe" --output "$OUT/creatures-check"
```

`creatures.tsv` groups 992 CREA by skeleton. All 987 with models have a
skeleton and an idle. They use 42 of [M11's 43 directories](M11-ACTORS-ANIMATION.md#official-content-audit).
BoxTest has no winning CREA. The other five records are model-less LVLC
templates used six times, never as a direct ACRE or LVLO. 1,582 ACREs name
488 bases. `definitions.tsv` also counts list entries and placement examples.
A partial family has at least one rejection on contact or an unselected
direct touch/target spell, including test actors. Assembly alone covers
resource paths. It does not verify attacks, swimming, flight or poses.

* **E1 · physical contact.** The store probe with normal visual rules rejects
  60 passive and 76 contact inputs (60 overlap). These 76 definitions account
  for 39 placements and 301 leveled entries, including dead/test content.
  `melee.cpp` can return no transaction for either participant. All 992
  match the default weapon sound precondition. Prioritize ICArenaTroll
  03d792, reference 03c131 (B2/B4 as appropriate), Painted Troll 01c5a0,
  reference 01c5a1, and Nocturnal's leveled trolls (B5). Successful
  [Savage Troll contact](FIGHTERS-GUILD-PLAYTHROUGH.md#the-masters-son)
  covers a different setup. This audit did not trigger a swing.
* **E1 · caster selection.** `actor-spells.tsv` lists all NPC_ and CREA.
  275 creatures have direct spells or powers, 258 have touch or target
  effects. Only 11 ghosts resolve in `resolveOblivionCreatureCombatSpell`,
  using two lesser powers (014662 and 0cd3f9, frost plus fatigue). Reuse
  [Vahtacen](MAGES-GUILD-PLAYTHROUGH.md#vahtacens-secret). Wraith 098301
  has a cast animation but no selection. Of 2,644 NPCs, 433 have direct
  spells or powers, 208 have touch or target effects (578 links).
  `combatselection.cpp` and `playback.cpp` have no general NPC spell
  choice and release in that path. [Mannimarco](MAGES-GUILD-PLAYTHROUGH.md#confront-the-king)
  used melee while the original comparison showed a ghost summon. Staff
  and scripted effects are separate. Direct spells include noncombat uses.
  Keep 212 creature and 1,478 NPC leveled links separate from direct links.
* **G1/G2 · presentation.** All 2,327 KF paths match the installed M11
  inventory. `animation/groups.tsv` counts by stem. `animation/paths.tsv`
  retains actor and creature locations. Three nested paths lose to shorter
  names. Two Endgame files are outside skeleton directories. The catalog's
  death1 alias uses death for four active families, stagger for 18 and
  neither for 20. Ragdoll and saved poses are separate. Of 677 IDLEs,
  93 specify no KF, 579 have files, five KF paths are absent, including
  Gnarl Dementia GetUp 03ed76. Of 888 KFFZ names, 846 match by stem,
  42 do not. No per-actor mKf consumer found. Check Sheogorath's cane
  variants. `absent-parts.tsv` has 127/4,376 NIFZ references (13 paths,
  28 definitions). Only two direct placements use them, both Knights test
  actors. Registration and file presence do not establish track binding
  or visible motion. See `animation/idles.tsv` and `animation/kffz.tsv`.

### Creature and animation review

`a5-09b` adds `--placements "$OUT/a4-08" --campaigns build/evidence/campaigns`
using the same `placement-all-02` XML. Generate the placement report below
first when using both options. `contact-risk.tsv` follows all distinct
LVLC leaves, including nested choices, ignoring the discarded short form
and deduplicating paths. The result is **potential exposure** before
chance, player level, script gates, templates, actor state or actual
combat. Of 76 rejected definitions, 59 occur in this graph at 3,761
references in 1,548 cells. The other 17 still need a dynamic use check.

* 39 direct references to 24 creatures include six Painted Trolls
  (D1), four Arena Trolls and two consequential add-on locations.
  C2, check 0178bb in Dunbarrow Haven and 012e15 in Battlehorn Castle's
  Forgotten Passage. Both are skeletons, both fail passive admission.
  The other six directly placed Dunbarrow skeletons of type 011ad8
  resolve, so test the specific reference.
* 3,722 LVLC references to 136 lists split into 343 with an earlier
  spawn rejection (F8), 3,339 with mixed choices and 40 with **every**
  leaf rejected. The latter are 25 TrollLeveled (E1), 11 Felldew
  Elytra (D4), three in Tidewater Cave (B5) and one initially disabled
  Sunken One (D1). Nocturnal list 084a44 has four choices starting at
  levels 1, 4, 11 and 18. All four fail. Start at 0878db. Preserve
  [Dunroot's successful Flare route](SHIVERING-ISLES-PLAYTHROUGH.md#addiction-and-the-entrance-to-dunroot-burrow).
  The [earlier Baliwog failure](SHIVERING-ISLES-PLAYTHROUGH.md#leaving-brellach-and-fighting-the-young-baliwog)
  establishes why these inputs matter to **both** sides of melee.

In `animation/traces.tsv`, M11 logs the first successful lazy binding
and separately the first playing state for a request on an animation
instance. The 316 chapter logs yield 16,363 bindings on 163 files
(56 stems) and 16,362 play records under 46 request names. No zero
controller counts. 11,488 bindings report skipped tracks, 10,964 on
the male rig directory alone. Aliases such as walkback/WalkBackward
and death1/stagger prevent direct attribution of a play line to a file.
The seven separately reviewed stems are among the 56. 49 have only a
binding trace here, 721 neither. 2,164 files have no binding in this
sample. G1, check the relevant movement in both views before treating
a skipped track as a visible defect.

## Placement and activation

Run after [the same resolver test](#magic-effects-and-delivery) including placement inputs.

```sh
python3 scripts/oblivion_activation_coverage.py --data "$DATA" --evidence "$OUT/magic-probe" --output "$OUT/activation-check"
```

`activation.tsv` covers every placement and the unplaced SGST pickup class.
`bases.tsv` keeps all 22,766 bases of these types, including 7,851 without
a direct placement. 1,041,835 REFR, 2,332 ACHR and 1,582 ACRE resolve to a
base and CELL. 2,882 initially disabled and 13,032 with an enable parent
remain included. 825,693 scenery or emitter references (STAT, TREE, SOUN,
SBSP), 8,154 actor lists and 211,902 registered object placements. The latter
include 25,554 fixed lights that return NullAction. Four lights are portable.
`variants.tsv` separates those and furniture, beds, books, doors, flora,
containers and actors. Registration alone cannot verify activation. The
[M13 matrix](M13-ITEMS-INVENTORY-ECONOMY.md#item-and-operation-matrix)
is related item evidence, with separate direct checks still due.

* **F8 · missing encounters.** `encounters.tsv` keys 61,295 placements
  in 5,343 cells independently of QUST. Includes all ACTI, CONT, FURN,
  DOOR, LVLC, NPC_, CREA, other scripted bases and map markers. A cell key
  identifies the containing record even if the EDID is blank or grid
  coordinates repeat across worlds. Inclusion does not imply no quest uses
  the encounter. Follow the limits column for the most serious spawn gap.
  `world/phases.cpp` skips an enabled placement when
  `supportsOblivionLevelledPlacement` returns false. The real store probe
  checks each list at levels 1, 5, 10, 20, 30 and 50. It does not draw or
  require an encounter when chance-none applies.

| LVLC result at all six levels | Lists | Direct placements | First bounded check |
| --- | ---: | ---: | --- |
| Y, accepted pool | 675 | 6,910 | Reuse [Knights of Order](SHIVERING-ISLES-PLAYTHROUGH.md#the-knights-of-order-ambush). XLCM still ignored. |
| N, entry counts of two or three | 2 | 16 | LL0Deer100 0343c9 at 0054c7 (3,36). Also LL0Horse100 0343ca. |
| N, include rejected deer list | 21 | 1,181 | 1,099 wilderness and 82 road. FingerbowlCaveExterior (3,26), 089073 on LL1WildernessForest. One rejected choice prevents the entire draw. |
| N, nested template differs | 2 | 47 | SweetwaterCamp (10,4), 0947cf and 0947ce. Child lists supply TNAM 094048 and parent has none. |
| C, cyclic nesting exception | 1 | 0 | 079c90 points to itself. No other LVLC parent or script reference found. H9, leave unplaced. |

The 1,244 rejected placements span 1,177 cells. 31 have enable parents,
none are initially disabled. These are actual predicate rejections, not
observed visits or 1,244 guaranteed missing actors. Also, loadlvlc.cpp
reads and discards one eight-byte LVLO on unplaced TesKvatchCreature 027812
without a skip callback. Keep it separate from the cycle and rejections.

* **F5 · reset.** 11,883 of 18,488 container placements have the respawn
  flag. [Xeddefen](SHIVERING-ISLES-PLAYTHROUGH.md#xeddefen-reset-at-the-start-of-retaking-the-fringe)
  proves a queued ResetInterior for flagged stock. `applyInteriorReset`
  requires that queue. `CellStore::respawn` operates on TES3 lists.
  No equivalent general elapsed TES4 reset found for stock, harvested
  flora, actors or repeatable traps. Check one looted container alongside
  persistent storage, and revisit after the reset interval. Retain distinct
  scripted replacements and gate resets. 117 placed PitcherPlants lack
  PFIG and follow the empty branch. No missing ingredient inferred.
* **F7 · interaction.** 14,434 placements have an attached base script.
  All script IDs resolve. 5,525 have OnActivate, 5,081 a trigger event and
  3,664 OnReset. Counts overlap. 258 have a missing host command somewhere
  in their script, including 97 gates with ForceCloseOblivionGate (D6).
  No execution or specific event implied. Of 13,389 ACTI, 4,318 have
  OnActivate, 4,121 other trigger scripts, 225 named and 4,725 unnamed
  defaults. Default activation itself records a counter and may play
  a sound. Check 0545bd (Gatekeeper bones) for alternative triggers before
  treating any named default as a failed interaction.

### Placement review

`a5-10c-activation` retains A4's placement counts and adds an exterior
`reference_grid` from the authored position, in TES4 cells of 4,096 units.
The containing cell can be the world's persistent group. Keep its key.
In `phases.cpp` the support check precedes the random roll and the saved
empty-choice marker. The 1,244 failed checks bypass both. The 343
overlapping A5-09 contacts are a subset, not extra spawn rejections.

* The 258 script-risk references have 163 OnLoad, 100 GameMode, 26
  OnHit, 12 OnAdd, four MenuMode and three OnActivate associations
  (overlapping). B5, check Malacath 026b5b at −50,2 and Sanguine's chests
  0b123c in Leyawiin Castle and 01c13a at −21,9. By contrast, script
  06b6a5 has no direct attachment in the base inventory. The placed
  Apprentice stone 18a024 uses 0c9f23. Keep E6 open. The named Gatekeeper
  bones have a [successful Jayred route](SHIVERING-ISLES-PLAYTHROUGH.md#the-gatekeepers-weaknesses).
  No player OnActivate requirement established there.
* `a5-10c-script/missing-calls.tsv` and the placement results now share
  [site assignments](../../scripts/data/oblivion_compat/coverage/command-sites.tsv)
  when an operation spans several routes. All 26 placed ResetHealth
  risks are Arena OnHit scripts. The Molag Bal call is a quest script.
  The eight placed SetItemValue risks are house furnishings. C2 remains
  responsible for the separately acquired add-on receipts.
* `stock.tsv` covers 954 container bases with 10,434 CNTO entries,
  including 2,881 links to item lists. 677 such bases account for
  17,907 placements. 1,482 LVLI have 17,078 entries including 3,668
  nested links. No cycles or unsupported leaf types found. The LVLI
  reader defaults 93 short entries to one item. 04bf16 has no entries.
  This checks structure only. F4, open FallenRockCave chest 053b47,
  verify the actual draw and persistence. F5, revisit after the reset
  interval and compare with safe storage.

## UI states

```sh
python3 scripts/oblivion_menu_coverage.py --data "$DATA" --uiwork build/uiwork --output "$OUT/menus-check"
```

The installed master, [checklist](M19-UI-COMPLETION-PLAN.md#layout-and-interaction-checklist)
and the [pc68 evidence](M19-UI-EVIDENCE.md#frozen-m19-integration) agree on
51 layouts. `menus.tsv` links implementation files, review criteria and the
remaining G7 checks. `states.tsv` has 72 named layout/view combinations
plus pockets/denied and vampire/alternate from the visual index. This is
a bounded sample of states. Each input count describes actions **since the
previous screenshot**, which may include navigation or test setup. A pair
with the same input, save, selection and values is unverified unless
established separately. Omit `--uiwork` without the private pc68 evidence.
The same 74 cases and historical links remain. Receipt and comparison
counts then stay unknown.

* Rechecked historical logs, verification files, action results, presence of
  the inspected images and visual indexes. Runtime `d2a5d4bec9`, screenshot
  correction `4e3b2ac950`, archive report `be0d15fb0a`. Prior interrupted
  attempts and resumed inspections remain part of that history.
  `visits.tsv` has 114 base and 120 installed-content visits, 36,441
  recorded actions including waits, 4,849 screenshots. 234 visits included
  keyboard or text input, 60 mouse, 30 controller. 38 scenarios on both,
  two more (tomes and missing) on the add-on list in DLCList.txt order.
  The same files have a different order in the M2 inventory.
* `receipts.tsv` has 2,244 first layout observations per process on the
  requested canvas. All 306 layout/list/size combinations present, zero
  reported text or image diagnostics. The logical sizes were 1280×720,
  960×720 and 1024×640. 73 sample states have captures on all six
  combinations, loading has three separate base slides. No new frame or
  button acceptance. Console, recovery, modal returns and unusual saved
  states share paths beyond these examples. Preserve the two combat
  failures preceding the 67-segment voiced New and fresh Continue pass.
* `comparisons.tsv` retains 66 visual samples per size. Of 74 states,
  17 use original frames, 45 use retained reduced references, four lack PC
  references and eight lack indexed pairs. The 47 paired layouts reuse one
  original resolution. The separate resolution list, controller mappings,
  downloads and safe-zone guide remain open. Both wheel states followed
  controller input at all six profiles. Compare holding keyboard 1 at
  1280×720 before interpreting the apparent offset. Also verify focus,
  labels, Options, the perk prompt and quest notice transitions.
* `boot/session.cpp` installs the Oblivion factories. `modewindow.cpp`
  covers 24 mode cases and can return null. `dialogs.cpp` supplies Load,
  Save, Options and Credits. A failed `MainMenu::showDialog` can still fall
  back to SaveGameDialog. No installed trigger proven. The shared
  messagebox.cpp path above ten buttons cannot be reached by the 1,181
  winning MessageBox calls through argument count alone (maximum ten
  arguments including the message). Other engine prompts remain open.

### Menu review

`a5-11` rechecked the two inventories, process and action logs and
62 distinct PC source hashes across sizes, including 45 where the
original is now available only in a reduced pair. `comparisons.tsv`
includes the actual source and new target hashes. `captures.tsv` lists
819 distinct route/capture names underlying 4,849 screenshots. 797
have six visits each and 21 have just the three add-on visits (13 in
tomes/missing and eight in the workshop, spell-shop and crime routes).
The remaining label `potion-limit/allowed` occurs four times. The
[driver](../../scripts/oblivion_ui_regression.py) intentionally checks
four single-effect drinks on standard and different mixtures on the
other two canvases.

73 labels map to the 74-state sample. Loading uses separate slides.
The other 746 labels include intermediate frames and different values
on shared layouts. They are searchable evidence, without an inferred
one-to-one mapping to distinct states. Leave G7 open on the wheel,
unpaired and unindexed views. The [two earlier failed escapes](M19-UI-COMPLETION-PLAN.md#explicitly-deferred)
belong to E1, segment 16 for airborne rejection and segment 11 for the
zombie leaving melee range. The third pass does not settle either.

## Media paths

```sh
for n in m10 m11; do
    python3 scripts/oblivion_compat.py "$n-assets" --build build --oblivion-data "$DATA" --output "$OUT/$n-check"
done
python3 scripts/oblivion_media_coverage.py --data "$DATA" --output "$OUT/media-check"
```

`a4-10/paths.tsv` partitions the merged VFS by path, once per normalized
name. All 17 archives and loose files, 147,535 paths, 15 groups. The
[actor audit](M11-ACTORS-ANIMATION.md#official-content-audit) counts
actor-facing assets (e.g. 99 EGM). Here the 260 face companions include
**all** 154 EGM, 20 EGT and 86 TRI. This is a path and size audit. It
doesn't compare every file's bytes or exercise the renderer. `media.tsv`
links implementations and historical samples. `aliases.tsv` checks the
16 C++ texture alias destinations. Verify the Kvatch double-dot correction,
visible matching, generated distant scenery, trees and material fallbacks
in play. No direct consumer found for 10,810 LOD and 56 CMP files.
M9 pages distant references separately. 19 shader packages include a
Night Eye tint path. The 78 ancillary entries remain in the denominator.

* `references.tsv` has 33,349 winning MODL/2/3/4, ICON/ICO2 and M10 path
  fields. 31,871 direct, 628 original WAV, two reduced Dark Mace icons,
  524 resolved directories, 119 empty (111 EFSH and eight WATR), 93 IDLE
  group paths, 112 absent. Candidate search only. This excludes indirect
  paths like embedded NIF textures and scripted selection. See A4-07 for
  creature parts and animation lists. The [M8](M8-STATIC-RENDERING.md#official-content-audit)
  static and item slice uses ARMO/CLOT world MOD2 and MOD4. 16,237 uses,
  8,119 distinct present, **65 records to 64 absent paths**. Five direct
  placements, all in TestSERobert, TestHL or TestToddCrazy. Only indirect
  reachability remains open. Also absent are two ANIO to one path,
  five IDLE clips, three LTEX and one MGEF icon (BW07).
* The [M10](M10-ENVIRONMENT-MEDIA.md#official-content-audit) 1,340 references
  and 2,755 matched files include five SOUN and one WATR superseded records.
  Winners give 1,334 nonempty paths and 2,747 matches (variants can repeat).
  All 34 sound and two water exceptions match the reviewed list. Water uses
  a fallback. **Recheck the unused-sound assumption** for AMBWindRumbleLP
  086578. Two direct placements include 0caaba in FortCuptor02 (0ca9ab).
  G6 owns audible behavior there. A placement alone cannot establish playback.
* `voice.tsv` keeps 20,313 winning INFO, 25,173 numbered responses, 18
  empty. Of 20,295 with responses, 20,208 have all required numbers in at
  least one race/sex folder, 85 have no indexed audio and two are incomplete
  (Martin 09226a lacks response 5, Horse Armor 00a09f has 11 for 1).
  126 audio files lack a standard key, 163 indexed keys have no active
  INFO. 50,909 paired stems, 33 MP3 alone and six LIP alone. See
  `unindexed.tsv` and `orphans.tsv`.
* Use a single positive GetIsID subject outside ORs, NPC sex and the voice
  race chain as a conservative candidate. 5,795 unresolved subjects, 14,442
  complete sequences (19,096 responses, eight without paired lips), 58
  candidate gaps. Three of the 58 have full audio in **another** folder,
  DASheogorath 09554b and 09571e and Thieves Den's override of 03d078.
  Check script voice overrides, first-only playback, actual conditions
  and routing before claiming silence. G6 owns Horse Armor dialogue on
  C1's route, G2 the lip comparison. The [pc68 title run](M19-UI-EVIDENCE.md#menu-and-title-replays)
  logged 167 playbacks on a null device. Rechecked its
  `build/uiwork/escape1713/course/config/openmw.log` against installed
  paths. 131 distinct files, 104 INFO keys, 118 distinct voice files with
  lip events. The renderer uses companion presence and loudness. This
  leaves phoneme timing, device output and all other speaker cases open.

### Media review

`a5-12b` adds `--campaigns build/evidence/campaigns` and
`--playback-log build/uiwork/escape1713/course/config/openmw.log`.
`voice-logs.tsv` records the archive sets, log hashes and index sizes.
All 316 campaign logs loaded the two base voice archives (14,467 INFO
keys). The pc68 course also loaded the Isles voice archive (19,340).
Both used Oblivion.esm alone for plugin records. The full static index
has 20,373 keys across the installed set.

* `playback.tsv` links 1,181 decoder opens for 763 distinct files to
  697 INFO (all still won by the master). There were 753 successful
  lip-header reads for 681 files. Of 1,118 logged selection results,
  zero were unmatched. An absent INFO or unindexed file can return
  **before** that log. Opening a decoder doesn't prove audible playback.
  Of 697, 623 match the predicted folder and 74 have no single subject.
  Keep those in the 5,795 static unknowns. None of the 58 predicted gaps
  was sampled. No fresh speech or device test.
* Join `voice.tsv` to `quests.tsv` by quest key. The 58 break down into
  21 internal candidates, 29 helpers and eight playable-quest records.
  Of the 85 with no indexed files in any folder, 13 are on playable
  quests, including eight Charactergen entries. Prioritize the Horse
  Armor dialogue on C1/G6, then check the two MQ05 entries 095891 and
  095895 before treating them as missing speech.
* All 341 LSCR images resolve to 50 distinct targets out of M10's 59
  installed loading textures. G7 owns slide selection. The nine others
  remain in `paths.tsv`, with use outside direct LSCR links unknown.
