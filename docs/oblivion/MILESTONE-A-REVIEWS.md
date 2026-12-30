# Milestone A checkpoint reviews

All paths below are relative to `build/oblivion-compat/milestone-a/` unless stated.
Each entry ends a separate offline measurement on the installed English files, with the
starting HEAD and tested inputs recorded in its local summary (including dirty tool and
manifest hashes). No gameplay input, difficulty, starting save, new fresh-load or
unattended result applies. Historical results retain the route, revision and limitations
of their linked reports. No gameplay changes. Commands and current state are in the
[handoff](MILESTONE-A.md). Each subsequent instance is separately authorized for this audit.

## A1 • base only • passed

Started `be0d15fb0a`. Reused M1/M2, M14 binary readers, main and Fighters reports and
save checks. `a1-1/{quests.tsv,summary.json}` and `a1-2/` compared byte-identically.
Oblivion.esm SHA-256 `a26e21ea8c3041f8737ffb3a266129dedb7f8a88590625ecfecd5eb7f66b4a70`.
390 unique records match the independent esmtool count in `a1-esmtool.txt`
(binary SHA-256 `43167acaba49d09e0d1714970a2eaf6adedad2def677f6f2ae9e00fe8f0ae0df`).
47 unnamed, none missing EDID or deleted. Four playable with individual outcomes
(MQ16, armor, Fighters enrollment and Rats), 386 unknown in both dimensions, no
orphan reviews, zero helpers or internals classified yet. Three focused tests passed
(`a1-tests.log`). First denominator established. Defer alternate rewards and guild
eligibility to D6/D3. Next A2, first 20 unreviewed from 000925.

## A2 • base reviews

Each row is a passed, separately committed review. The unreviewed queue shrinks
by the batch size. Counts include the four A1 seeds. Categories are playable /
helper / internal / unknown (including unreviewed), zero deleted. Evidence is
outcome / progress / observed / unknown. Each join checked keys, editor IDs,
deletions, required fields, source files and totals against the same 390 records.
Local paths are `<instance>/{quests.tsv,summary.json}`. See the manifest's reason,
result, gap and next columns for each disposition and deferred branch. Reviewed
unknowns still need investigation. Next stops at the row's specified boundary.

| Instance | Start | Local IDs | Reviewed | Left | Categories | Evidence | Next |
| --- | --- | --- | ---: | ---: | --- | --- | --- |
| a2-01 | 5a7c58a4d3 | 000925–012105 | 20 | 366 | 21/3/0/366 | 18/0/0/372 | A2 from 0133bf through 0146a8 |
| a2-02 | 5e1c895711 | 0133bf–0146a8 | 20 | 346 | 39/5/0/346 | 30/1/0/359 | A2 from 0146a9 through 018e8c |
| a2-03 | 6c5b617b77 | 0146a9–018e8c | 20 | 326 | 56/8/0/326 | 32/1/0/357 | A2 from 019516 through 01e72d |
| a2-04 | f8076fcc57 | 019516–01e72d | 20 | 306 | 68/16/0/306 | 43/1/0/346 | A2 from 01e72e through 022e92 |
| a2-05 | e5d8990525 | 01e72e–022e92 | 20 | 286 | 80/21/2/287 | 51/1/0/338 | A2 from 0232cf through 0251e6 |
| a2-06 | fce981bcc6 | 0232cf–0251e6 | 20 | 266 | 92/27/3/268 | 61/1/0/328 | A2 from 02521a through 026de1 |
| a2-07 | 194fd22597 | 02521a–026de1 | 20 | 246 | 105/34/3/248 | 71/1/0/318 | A2 from 026de3 through 02ae32 |
| a2-08 | 9b749b734d | 026de3–02ae32 | 20 | 226 | 112/44/6/228 | 74/1/3/312 | A2 from 02ae33 through 02d71b |
| a2-09 | 883a86fc4b | 02ae33–02d71b | 20 | 206 | 124/49/7/210 | 82/1/3/304 | A2 from 02d71c through 030203 |
| a2-10 | d5e216ea49 | 02d71c–030203 | 20 | 186 | 140/53/7/190 | 96/1/3/290 | A2 from 03151e through 035714 |
| a2-11 | 6f151a5a5f | 03151e–035714 | 20 | 166 | 154/59/7/170 | 107/1/3/279 | A2 from 035715 through 03636f |
| a2-12 | da23c56702 | 035715–03636f | 20 | 146 | 174/59/7/150 | 124/1/3/262 | A2 from 037ce1 through 03fd3f |
| a2-13 | 84ea5145ae | 037ce1–03fd3f | 20 | 126 | 180/73/7/130 | 125/1/4/260 | A2 from 042b9c through 060952 |
| a2-14 | 70b7c5880a | 042b9c–060952 | 20 | 106 | 187/85/8/110 | 125/4/4/257 | A2 from 061c51 through 06e2e0 |
| a2-15 | 149c2b3fed | 061c51–06e2e0 | 20 | 86 | 190/102/8/90 | 126/4/5/255 | A2 from 071002 through 085485 |
| a2-16 | 20098c8920 | 071002–085485 | 20 | 66 | 203/109/8/70 | 126/4/5/255 | A2 from 08596c through 0bf01f |
| a2-17 | aa37058afb | 08596c–0bf01f | 20 | 46 | 215/117/8/50 | 127/5/6/252 | A2 from 0bf020 through 185fec |
| a2-18 | 83e2ac25de | 0bf020–185fec | 20 | 26 | 229/122/9/30 | 127/5/6/252 | A2 from 185fed through 18ba37 |
| a2-19 | ceaf4064d1 | 185fed–18ba37 | 20 | 6 | 248/123/9/10 | 127/5/6/252 | A2 from 18ba38 through 18d800 |
| a2-20 | dcb4c02f1f | 18ba38–18d800 | 6 | 0 | 252/125/9/4 | 127/5/6/252 | A3 DLCShiveringIsles.esp against the base master |

## A3 • official plugins in M2 order

Each row is a passed review, reducing remaining plugins by one. Local evidence
`<instance>/{summary.json,quests.tsv,esmtool.json}` records the cumulative prefix
and independent per-type counts from `build/esmtool dump "$DATA/<plugin>"`.
New and override counts cover all record types except the header, deletions are
a subset. QUST shows new / overridden. No evidence is inherited by an override.
Compare unknown evidence to A2's 252. New content can grow that queue.
The first scan rejected REFR 0100110B. Ten base REFR have index 1 without a master.
Following M2's self rule restored 1,167,016 unique base records, zero duplicates.
Six tests passed including that case, same-ID different types and deletions
(`a3-tests2.log`, earlier five in `a3-tests.log`). Each next review stops after
that plugin and its masters, or the specified A4 family.

| Instance | Start | Plugin | New/override/deleted | QUST | Keys QUST | No evidence | Gap and owner | Next |
| --- | --- | --- | --- | --- | ---: | ---: | --- | --- |
| a3-01 | e20437ba1d | DLCShiveringIsles.esp | 0/0/0 | 0/0 | 390 | 252 | Header only. Isles quests in master, D4 and G4 still open | A3 DLCBattlehornCastle.esp |
| a3-02 | 3293bc37a7 | DLCBattlehornCastle.esp | 2700/373/74 | 1/0 | 391 | 252 | C1 siege and acquisition, M7 and journal probes only | A3 DLCFrostcrag.esp |
| a3-03 | 19e17bd19e | DLCFrostcrag.esp | 1064/252/94 | 1/0 | 392 | 253 | C1 tower entry, C3 merchant conflicts | A3 DLCHorseArmor.esp |
| a3-04 | f65b64e080 | DLCHorseArmor.esp | 111/27/0 | 1/0 | 393 | 254 | C1 stable offer and horse eligibility | A3 DLCMehrunesRazor.esp |
| a3-05 | bffe1391f3 | DLCMehrunesRazor.esp | 5268/234/15 | 1/0 | 394 | 255 | C1 Sundercliff. M7 effect script fixture gives no quest result | A3 DLCOrrery.esp |
| a3-06 | 5176f6f1ac | DLCOrrery.esp | 120/23/2 | 1/0 | 395 | 255 | C1 isolated entry, combined opening only | A3 DLCSpellTomes.esp |
| a3-07 | f86ab83bcf | DLCSpellTomes.esp | 702/58/0 | 0/0 | 395 | 255 | C1 conjurer 0045d6 and distribution, see handoff for M19 probes | A3 DLCThievesDen.esp |
| a3-08 | 1f1f852b75 | DLCThievesDen.esp | 1884/266/135 | 1/2 | 396 | 256 | C1 cove. C3 compare Arena 02991f and DispositionBlockers 02a86b | A3 DLCVileLair.esp |
| a3-09 | b0acb7e770 | DLCVileLair.esp | 1000/181/1 | 1/0 | 397 | 257 | C1 lair and entry, E7 cure overlap | A3 Knights.esp |
| a3-10 | f1e1ea4f90 | Knights.esp | 8582/980/258 | 17/0 | 414 | 262 | D5 Infamy, relic alternatives and post-finale | A4 ObScript commands |

## A4 • feature families

Each review uses all eleven files in M2 order. [Methods and examples](MILESTONE-A-FEATURES.md).
Each local directory includes the named family TSV and `summary.json`. “Passed”
describes inventory checks. Known failures remain listed for the owning milestone.

**A4-01 commands • passed inventory, reference difference open.** Start `43b8101c7b`,
tested on `3d20b51424` after a separate UI docs commit. 11,098 units, 0 frontend
failures. 39,752 sites across revisions (30,793 command, 8,959 predicate) reconcile
exactly with the registry. 11,051 winning units, 39,453 sites. Of 272 names, 231 have
branches, 13 reviewed partial, 2 PC-specific, 26 missing at 175 sites. 246 without
individual evidence. `a4-01/tests.log` passed 14 including three new focused checks.
`a4-01/reference.json` records the nonzero Python comparison, 8 AST and 342 IR
differences over 342 units. H9 must reconcile the stale M6 checks. No gate weakened.
One of ten family reviews done. Next A4-02, binary conditions through all contexts.

### A4-02 · binary conditions

Offline from `faf2dec3f4`. Full field walk found 64,432 winning conditions plus
57 superseded. `a4-02` agrees on 64,339 CTDA and 93 CTDT. INFO 51,800, PACK
6,830 (matches M14), IDLE 1,726, QUST 4,076. 124 functions across 226 context
pairs. 92 dispatch branches, 5 reviewed partial, one PC constant, 26 missing
(381 uses). 464 unmatched sites include two partially handled idle functions.
Four linked focused checks by function, 120 without individual evidence. All
16 focused tests passed. Two of ten families measured, eight left. No repair
or campaign replay. Stop here. Next A4-03, dispatch of official event blocks.

### A4-03 · events

Offline from `b1ce4007e5`. `a4-03` has 13,545 entries across revisions,
13,471 winning (5,808 explicit plus 7,663 results), 455 winning units without
entries. Declaration counts agreed on all units. 27 normalized event names,
33 context/name pairs. 21 branches, 6 partial, 3 missing at 40 blocks and
3 unmatched effect contexts at 7 blocks. 15 pairs have observations, 5 scheduled
evidence, 13 unknown. The two-filter fixture initially lacked a comma and parsed
as one expression. Corrected fixture, retained failure, all 17 checks passed.
Three families measured, seven left. Stop here. Next A4-04, all record fields.

### A4-04 · record fields

Offline from `6408a5a3e8`. `a4-04` matched the independent reader on every
plugin and type. 63 families, 1,190,841 revisions, 1,188,447 keys, 579 winning
tombstones. 4,681,886 fields across revisions, 4,664,933 active including
headers. Of 576 pairs, 515 have reader/store paths, five header paths, six no
store, 48 full and two partial skips (13,395 calls, 903,107 bytes, no unlisted
skips). Nine linked focused checks by pair, 567 without individual evidence.
All binary condition totals agree with A4-02. 19 tests passed. Four families
measured, six left. Stop here. Next A4-05, effect definitions and delivery.

### A4-05 · magic

Offline from `44822fc534`. Three base tests passed in `magic-filter-01`.
`magic-all-01` added official effect and resolver coverage. Evidence of restrictive
weapon paths warranted adding bow and apparel checks. All four filtered engine
tests passed in `magic-all-02`, the input for `a4-05`. 21 Python checks passed.
145 definitions, 150 used codes (eight without a definition), 153 in union.
6,270 uses match A4-04. 5,807 shared operations, 54 instant equipment, 409 outside
both. 68 codes with operations, 48 special, 11 partial, two missing, 21 unmatched,
three unused. 32 linked observations or focused checks, 121 unknown beyond the
probes. The [delivery gaps](MILESTONE-A-FEATURES.md#magic-effects-and-delivery)
prioritize weapons and add-on spells. Five measured, five left. Stop here. Next
A4-06, AI packages and procedures.

### A4-06 · packages and procedures

Offline from `19844419cc`. `a4-06` matched M14 on 7,668 PACKs, 12 types,
6,830 conditions and 180 actors without assignments. 13,106 PKID links and
285 script uses resolved. 10 types with branches, two partial. Seven campaign,
two observed, three unknown. Six unmatched flag names, 995 unlinked packages.
Reconciled the two-record M14 header difference. 45 query codes and 119 array
positions agree with M15. Preserve the F1 procedure and action risks. 23 tests
passed. Six families measured, four left. Stop here. Next A4-07, creatures
and animation groups.

### A4-07 · creatures and animation groups

Offline from `eb71bd0bf4`. Four filtered engine checks passed twice.
`creature-all-01` without visual rules rejected 98 contact inputs. With
the actual profile's scripted visual abilities `creature-all-02` rejected
76. All A4-05 TSVs reproduced byte-for-byte. `a4-07b` replaces the initial
family grouping in `a4-07` to surface partials (31 of 42 modeled families,
plus a template bucket). 992 CREA, 1,582 ACRE, 11 of 258 direct touch/target
casters selected. 10 family observations, 33 unknown. M11 fingerprint agrees.
777 KF stems, 775 in actor catalogs, seven linked observations or focused
checks, 770 unknown. 25 Python tests passed. Seven families measured, three
left. Stop here. Next A4-08, placements and activation.

### A4-08 · activatable objects and non-quest encounters

Offline from `c372027bd4`. `placement-all-01` failed on cyclic nesting.
Independent LVLO walk identified the single self-link. The probe now reports
that specific exception per level. All four filtered tests passed in
`placement-all-02` with identical magic and creature results. The first
placement join also exposed an eight-byte LVLO silently discarded by the
runtime. 28 Python checks passed including this layout. `a4-08` reconciles
1,045,749 placements and 14,915 placed bases. 25 types including unplaced
SGST, five partial, 16 registered and four scene types. 10 linked observations,
11 related, four unknown. 1,244 rejected leveled placements, 258 with script
risks. Eight families measured, two left. Stop here. Next A4-09, M19 states.

### A4-09 · UI states

Offline from `6d14cc6aa7`. `a4-09` verified pc68 receipts on 306/306
layout profiles. 234 prior visits and 4,849 captures, no new gameplay.
72 checklist examples and 66 reviewed views overlap by 64. Of 74 cases
62 have PC pairs on 47 layouts. Five layout differences, four capture-only,
two with additional observations and 40 swept. Matching inputs remain open.
The portable run also returned 51 layouts and 74 cases. 29 tests passed.
Nine families measured, one left. Stop here. Next A4-10, media.

### A4-10 · media paths

Offline from `ee1ae39a3b`. Both `a4-10-m10` and `a4-10-m11` count locks
passed. `a4-10` measured 15 groups and 147,535 paths, 11 historical
observations, two related and two unknown. 33,349 winning fields,
112 absent references including 36 M10 exceptions. 14,442 of 20,295
response-bearing INFO have a full direct subject candidate, 58 gaps,
5,795 subject unknowns. pc68 playback evidence reused. 32 focused tests
passed. All ten A4 audits complete, reducing the unmeasured family count
to zero. No new play. Stop here. Next A5-01, review base quest results
and evidence links before the combined add-on check.

## A5 • reconciliation

Each row or section closes its own offline instance. Compare with A2, A3 or
A4 as indicated. Checkpoint owners in the TSVs refer to the plan. A smaller
unknown count reflects better attribution unless there is new execution evidence.

### A5-01 · master quests

Passed from `3e52532642`, `a5-01`. Compared every structural and category
field to A2-20. All 390 identical, no orphans. Result links rose 138 → 146.
252 playable now have 126 outcomes, seven progress, four related and 115
unknown. Of the other 138, two outcomes and seven observations. Still four
unresolved classifications, MS17 and its FIN, SleepingTalk and NQDKvatch.
D7/F1 own their reachability. Nine internal records retained for review.

Recovered the Aleswell ending, Fort Irony and staged Fellmoor progress,
Watchman, vampire cure item, Hirrus guidance, Brotherhood startup and
MS13Alt. Corrected the Sands theft through reward, Savilla and Rosentia.
Staged and background checks remain separate. M19's diagnostic MG05A is
still open. The MS04 parser example alone does not establish a route.
Added high-risk house, shrine and side quest call sites to the route gaps.
D1 has the most playable entries without outcomes (62), D4 has 18.
33 tests passed including owners and Markdown anchors. Stop here. Next
A5-02, reconcile A3 against this review and M2, including add-ons without
a QUST.

### A5-02 · combined quest and add-on inventory

Passed from `59459116d1`. `a5-02` repeated byte-identically. Rechecked all
ten A3 per-plugin esmtool counts, master declarations, hashes, all structural
fields and winning histories. [M2](M2-FORM-IDENTITY.md#rechecking-the-graph-for-quest-markers)
keys and revisions match. 416 QUST revisions yield 388 winners from
Oblivion.esm, three Thieves Den (two overrides), 17 Knights and six other
add-ons. With A5-01, 262 → 254 unknown evidence. 140 outcomes, eight
progress, 12 observations. Three outcomes belong to helpers. Of 270 playable
records 133 still lack an outcome. No C1 route proved complete by these
links. Preserve the [four deleted actors check](M19-UI-EVIDENCE.md#books-character-choices-and-the-return-through-the-sewers)
for C3. Compare the Arena and DispositionBlockers overrides separately.
Eleven Battlehorn and six Thieves Den receipts need C2 SetItemValue checks.

`tomes.tsv` joins all 286 books to a single spell reference per attached
script. 226 master spells plus 60 local, 286 distinct. 284 direct entries
in 24 lists cover 283 books. 00229f, 0022bf and 002329 appear in
TestQASpellTomes 004fa3 along with all others but have no such list
entry. C1 owns distribution including the conjurer. C2 owns use, especially
the seven listed spells rejected by A4-05. M19's staged 0012ae grants
00120b. The 00127c pages for 0011e6 establish no cast result.
34 tests passed including master/local spell and superseded list checks.
Two inventory reviews closed. Stop here. Next A5-03, commands.

### A5-03 · commands

Passed from `f5c47ce080`. `a5-03` and `a5-03b` have identical archived
trace tables, the latter adds call ordering. A4-01's 272 names, 39,453
winning calls and all 175 missing sites match. 228 branch matches,
16 partial (up three with fallback review), 26 missing and two PC
behaviors. Unlinked checks fell 246 → 236, including 47 with journal
labels only. All assigned by function. Six units logged deferral in 316
successful chapter logs. E3 owns the siege fire probe from siege, before
expanding to other deferred spells. 35 focused tests passed. Stop here.
Next A5-04, reconcile binary condition gaps with dialogue and idle owners.

### A5-04 · binary conditions

Passed from `93adace1bc`. `a5-04` matches A4-02 across all 124 IDs,
64,432 uses, 226 contexts and 464 risk sites. 26 missing, five partial,
92 branch and one platform constant. Unknown checks 120 → 117. Of those
53 have diagnostic values without checked outcomes. First confirmed
failure for D3 is the skipped Fighters response 025e2a (three chapter
entries across one run). F1 and B5 split generic and shrine clothing
responses. No campaign regression inferred. 36 tests passed. Stop here.
Next A5-05, compare event producers with the same chapter logs.

### A5-05 · event dispatch

Passed from `7b9bf6e1b0`. A4-03 declaration counts and implementation
statuses unchanged. `a5-05` and `a5-05b` (clarified Watchman note)
agree on 30,885 traces. First join left 121 unmatched to winning units.
Both units are overridden by Horse Armor, no unknown identity after
joining history. Type-level unknowns 13 → 6 with Alval, corpse transfer,
combat, quest and effect evidence. 40 blocks still lack senders and
seven effect entries need binding review. 37 tests passed including
alias and override deduplication. Stop here. Next A5-06, reconcile
live fields and silent discards with M1 and M2.

### A5-06 · record fields

Passed from `3e01c036d2`. `a5-06` retained all A4-04 totals for 63 types,
576 field pairs, 4,664,933 live fields including 52 header uses and
13,395 explicit skips across revisions. 1,187,868 active records.
LVLC/LVLO moved to partial. M2 and 153/153 filtered components checked
before updating the reviews. 38 focused Python tests passed. Unknown
verification links fell 567 → 485. ROAD use and the four dangling graph
targets have owners. E2 remains the most useful placement check at
FallenRockCave. Stop here. Next A5-07, reconcile magic delivery,
rejections and known exceptions.

### A5-07 · magic

Passed from `0674ec6001`. `a5-07b` reconciles A4-05's 6,270 effects and
6,096 sources with all 11 plugins, M2 and A5-05. Two missing operations
and 21 unmatched codes remain. Unknown direct evidence shrank from 121
to 96. 25/25 filtered component and 39 Python tests passed. Four
unresolved or wrong-type script links and three nulls now have owners.
Prioritize Ruin's Edge on the saved Syl route in E1. Stop here. Next
A5-08, assess AI schedules and procedure evidence.

### A5-08 · packages and procedures

Passed from `ccde507975`. `a5-08b` matches A4-06 definitions, procedure
tables and flags. 2,845/7,668 winning PACKs selected in the retained pc68
base course, 781 with a completion, one deferred cast and five stalled
pairs. 22 overridden PACKs selected only in their earlier form. Unknown
links fell from three to zero **types** but 4,823 definitions have no
selection in this sample. F1, observe Tar-Meena at noon. 45 raw codes
still need execution evidence. `a5-08-checks` passed 27 component and 66
engine tests. 40 Python passed. `a5-08-script` updates A5-03 to 17 partial
commands. `a5-08-condition` reduces A5-04 unknowns from 117 to 115.
All other tables including traces unchanged. Stop here. Next A5-09,
match creature and animation gaps to encounters and observations.

### A5-09 · creatures and animation

Passed from `373cdd01c0`. `a5-09b` matches A4-07 definitions and paths.
Unknown family evidence shrank from 33 to 17 of 43 including templates.
Of 777 stems, 56 have campaign binding evidence, seven broader links.
76 contact rejections are unchanged. New exposure join identifies 39
direct and 3,722 possible leveled references including 343 with earlier
spawn limits. E1/B5, test a Tidewater Cave troll. 42 Python checks and
a duplicate generation of risk rows and traces passed. Stop here. Next
A5-10, reconcile placement limits and activation paths.

### A5-10 · placed encounters and activation

Passed from `9224d19064`. `a5-10c-activation` matches all 61,295 A4-08
encounter keys and original columns except 258 more specific owners.
Three direct OnActivate risks, 1,244 spawn rejections unchanged. 24
missing command sites rerouted in `a5-10c-script`. Four scenery/emitter
types still lack activation evidence. F8, start at Fingerbowl Cave.
Initial `a5-10` stock rows sampled before counting placements. Corrected
the order and checked against all 18,488 container references. No
unmatched stock types. 45 Python tests passed. Stop here. Next A5-11,
reconcile UI states with the frozen pc68 evidence.

### A5-11 · UI states

Passed from `540b2a1e88`. `a5-11` matches A4-09's 51 layouts, 74 sample
states and 2,244 receipts byte for byte. All 819 capture labels now
enumerated. All 62 PC reference sources accounted for, including 45
reduced pairs. Four missing and eight unindexed cases unchanged. No new
matched-input acceptance. E1 owns both prior combat failures. G7, start
with keyboard 1. 46 Python tests passed. Stop here. Next A5-12, reconcile
media paths and playback evidence, then report Milestone A.

### A5-12 · media paths

Passed from `0b2940022d`. `a5-12b` matches all A4-10 VFS, voice and
alias counts. Repeated TSV outputs identical. 341 loading image fields
assigned to G7. 112 absent direct paths, 58 subject gaps and 5,795
unresolved subject choices unchanged. Historical coverage now identifies
697 INFO with decoder opens, including 74 static unknowns. Prioritize
Horse Armor 00a09f in C1/G6. 47 Python tests passed. Stop here. All
inventory families reviewed. Next, reconcile Milestone A reports, run
the Python tooling integration check and hand off without gameplay.

## Milestone A review · inventory passed, gameplay acceptance open

Started `73a59b4206`, tested `3a18a1c344`. Consolidated the eleven-file
reports and master-only inventory in `final/` using the
[replay recipe](MILESTONE-A-FEATURES.md#reproduce-the-combined-audit).
`final-run.log` and `final-check.log` record the rerun and comparison.
All 62 TSVs matched their last reviewed versions byte for byte. Verified
the plugin hashes, source hashes, feature totals by status and usage,
record totals, merged asset index and encounter joins. All 155,516 rows
with a next checkpoint have valid owners. These rows include overlaps
and routine verification work. The 758 editable review rows cite 54
tracked files. No new input, fresh process gameplay or campaign run.

* `final-tests.log` passed 47 focused Python tests. `python-01/verification.json`
  passed all 1,212 Python tests with stable source fingerprint, no skips.
  Reused verified `placement-all-02` (four engine cases), `a5-06-components`
  (153), `a5-07-components` (25), `a5-08-checks` (27 component and 66
  engine). These were filtered checks at their recorded revisions.
* A3 → final unknown quest evidence 262 → 254. A4 → final unknown
  evidence for commands 246 → 236, conditions 120 → 115, event pairs
  13 → 6, field pairs 567 → 485, effects 121 → 96, package types
  3 → 0 and creature groups 33 → 17. Evidence gaps shrank while the
  implementation gaps remained. The [gap report](MILESTONE-A-GAPS.md)
  preserves observed failures, static candidates, missing measurements
  and separate acceptance gates. No exclusions or waivers added.
* **Stop.** All 53 checkpoint instances reviewed. Recommend only
  [B1, first Arena bout](MILESTONE-A.md) for a subsequent session.
