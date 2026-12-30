# Oblivion coverage and remaining gameplay gaps

Milestone A measured the installed English game at `3a18a1c344`. No gameplay
change or new playthrough. M20 and release acceptance remain open.
See the [handoff](MILESTONE-A.md), [methods and reproductions](MILESTONE-A-FEATURES.md)
and [checkpoint comparisons](MILESTONE-A-REVIEWS.md). Paths below are relative
to `build/oblivion-compat/milestone-a/final/`.

## Quest outcomes

Eleven official files in M2 order contain 1,190,841 record revisions, 1,188,447
distinct records and 1,187,868 active winners across 63 types. The master
includes Shivering Isles. Its separate ESP has a header only. Two Thieves Den
overrides reduce 416 QUST revisions to 414 distinct quests. No deleted QUST.

| Winning source | QUST | Playable | Outcome | Progress | Related observation | Unknown evidence on playable |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Oblivion.esm including Isles | 388 | 252 | 126 | 7 | 4 | 115 |
| Knights | 17 | 11 | 11 | 0 | 0 | 0 |
| Thieves Den | 3 | 1 | 0 | 0 | 0 | 1 |
| Battlehorn Castle | 1 | 1 | 0 | 0 | 1 | 0 |
| Orrery | 1 | 1 | 0 | 1 | 0 | 0 |
| Frostcrag, Horse Armor, Mehrunes' Razor, Vile Lair | 4 | 4 | 0 | 0 | 0 | 4 |
| Spell Tomes and Shivering Isles ESP | 0 | 0 | 0 | 0 | 0 | 0 |
| **Combined** | **414** | **270** | **137** | **8** | **5** | **120** |

**137/270 (50.7%)** have at least one documented outcome. This counts
quest records, with no credit for an untested alternative. The other 144
records are 131 helpers, nine internal candidates pending reachability review,
and four unresolved (MS17, MS17FIN, SleepingTalk and NQDKvatch). Across all
414, including helpers, 140 outcomes, eight progress, 12 observations and
254 without linked evidence. No record excluded because of a blank name.

* In `official/quests.tsv`, filter playable records without an outcome.
  The 133 split by first owner into D1 side quests and training 62, D4 Isles 18,
  D3 faction consequences 16, B5 shrines 13, D2 houses 10, C1 add-ons seven,
  D6 main/guild alternatives two, E7 two and B1/B3/B6 one each. Each row,
  including successful routes, retains its next branch or verification gap.
  Compare `base/quests.tsv` for the two displaced helper records.
* C1–C4 remain open for all eight smaller add-ons. The Orrery opening and
  staged Battlehorn exercise establish no full route. `official/tomes.tsv`
  covers 286 books and 286 spells. Three books lack direct leveled entries.
  The [staged learning checks](M19-UI-EVIDENCE.md#spell-tomes-spell-icons-and-the-northern-patrol)
  leave discovery and distribution open. Seven of 60 local spells fail the
  generic delivery check.

## Implementation and evidence

Each row counts distinct features separately from their uses. Unknown is the
number of **features** without a linked verification result in the main table.
A link may be a focused test, supporting observation or failure. Some unknowns
have trace labels only. A branch or resource match establishes no gameplay
outcome. Families overlap and have different units. Do not sum these rows.

| Report | Distinct | Uses | Implementation measured | Unknown |
| --- | ---: | ---: | --- | ---: |
| [Script](MILESTONE-A-FEATURES.md#commands) | 272 names | 39,453 calls | 227 branches, 17 partial, 2 PC-specific, 26 missing | 236 |
| [Condition](MILESTONE-A-FEATURES.md#conditions) | 124 IDs | 64,432 predicates | 92 branches, 5 partial, 1 platform constant, 26 missing | 115 |
| [Event](MILESTONE-A-FEATURES.md#event-dispatch) | 33 context/name pairs | 13,471 entries | 21 branches, 6 partial, 3 absent senders, 3 unmatched | 6 |
| [Field](MILESTONE-A-FEATURES.md#record-fields) | 576 type/field pairs | 4,664,933 fields | 514 reader, 5 header, 48 skipped, 6 no store, 3 partial | 485 |
| [Magic](MILESTONE-A-FEATURES.md#magic-effects-and-delivery) | 153 codes | 6,270 effects | 68 operations, 48 special, 11 partial, 2 missing, 21 unmatched, 3 unused | 96 |
| [AI](MILESTONE-A-FEATURES.md#ai-packages-and-procedures) | 12 types | 7,668 packages | 10 branches, 2 partial. 4,823 packages unseen in sampled selections | 0 |
| [Creature](MILESTONE-A-FEATURES.md#creatures-and-animation-groups) | 43 groups | 992 definitions | 31 partial, 11 assembly, 1 template group | 17 |
| [Creature/animation](MILESTONE-A-FEATURES.md#creature-and-animation-review) | 777 stems | 2,327 KF files | 775 catalogued, 2 outside actor paths. Binding traces for 56 stems | 770 |
| [Activation](MILESTONE-A-FEATURES.md#placement-and-activation) | 25 types | 1,045,749 placements | 16 registered, 5 partial, 4 scenery/emitter. Includes unplaced SGST type | 4 |
| [Menu](MILESTONE-A-FEATURES.md#ui-states) | 51 layouts | 74 sample states | All rendered historically. Only 62 states have a PC reference, 45 reduced | 0 |
| [Media](MILESTONE-A-FEATURES.md#media-paths) | 15 groups | 147,535 paths | 7 partial, 7 with a path or alternative, 1 unknown | 2 |

Use each directory's `summary.json` for counts by implementation, evidence,
priority and usage. In the TSVs, `next` names the owning checkpoint. P1 indicates
likely progression or persistent state impact. A command and a binary predicate
can have the same name. Of 236 unknown commands, 47 have trace labels and 189
have neither a label nor an individual check. Of 115 unknown conditions, 53
have value traces and 62 have neither. The UI sample leaves matched inputs
open. Across 20,295 INFO with responses, 14,442 match a predicted speaker,
58 have candidate gaps and 5,795 lack a single predicted speaker. Decoder
opens cover 697 INFO, including 74 of those unknowns and none of the 58 gaps.

## Largest gameplay risks, in priority order

Ranked by likely impact in ordinary play, breadth and strength of evidence.
The ranking guides triage. Only B1 is recommended as the next assignment.

1. **F8, missing encounters.** The store rejects 1,244 of 8,154 leveled
   placements in 1,177 cells at all six sampled levels. The world skips the
   roll. A nested deer list alone disqualifies 1,181 wilderness and road
   placements. Start with Fingerbowl Cave exterior 089073 in
   `activation/encounters.tsv`. This table keys 61,295 encounters by
   reference and cell independently of quest membership. Enabled state and
   chance still matter. E2 owns the 272 ignored XLCM level modifiers.
2. **E1, enemy casting and contact.** No general humanoid spell selection
   and release found in combat playback. 208 NPCs have direct aimed spells
   or powers. Mannimarco used melee where the original comparison showed
   a summon. Only 11 of 258 creatures with aimed spells resolve a choice.
   Contact checks reject 76 definitions. `creature/contact-risk.tsv` has 39
   direct and 3,722 possible leveled placements. Of the latter, 343 already
   fail spawning and 40 others have every leaf rejected. Check Tidewater
   Cave 0878db. These are preconditions, with no new combat replay.
3. **E1/E3, weapons and spell delivery.** All 71 enchanted ammunition
   definitions are excluded in playback. 37/71 enchanted bows fail the
   resolver, including earned Ruin's Edge 055757. 198/228 staves fail
   without a live script host, including 143 enchanted without scripts.
   Check Staff of Worms 04a24e and missing REAN. 378/713 charged melee
   weapons fall outside the static code combinations, including Razor
   variants. See `magic/sources.tsv`. Special paths and scripts can narrow
   the actual failures. E3 also owns deferred siege and Spiddal casts.
4. **B5/C2/D1–D3, scripted progression and rewards.** There are 175 calls
   without a host operation, 381 uses of missing condition IDs and 40
   event blocks without a sender. Malacath's statue and dialogue use
   separate absent race checks. SetItemValue precedes 11 Battlehorn
   upgrades. SetCellFullName precedes house updates. OnSell has no sender
   for the Collector statues. `script/missing-calls.tsv`, `condition/unmatched.tsv`
   and `event/unmatched.tsv` locate candidate sites. Five **observed** INFO
   skips in `condition/skipped.tsv` include three on Fighters expulsion
   025e2a. A skipped reply doesn't establish a blocked quest.
5. **F4/F5, stock and world reset.** Flagged stock has a scripted interior
   reset path. No general elapsed TES4 reset found. 11,883 of 18,488
   container placements have respawn enabled. Compare Fallen Rock Cave
   chest 053b47 with persistent storage across time away and a restart.
   `activation/stock.tsv` covers structure. Ordinary replenishment, flora,
   actor and trap reset remain open.
6. **F1/F6, schedules and travel.** Tar-Meena's noon practice reached
   a deferred action in the archived course. Six unmatched flags affect
   2,266 packages. All 45 raw procedure codes still lack execution checks.
   Compare resident and offscreen behavior on 0693fc. Check the two
   stalled dogs on 1771fd separately. See `ai/traces.tsv` and `ai/flags.tsv`.

## Verification risks and release hold

* **H1 first among persistence questions.** [Main quest](MAIN-QUEST-PLAYTHROUGH.md)
  and armor survived a fresh process. Whole-world differences on control02
  and drop02 are unresolved. No save corruption diagnosis from this audit.
  Reuse [Fighters](FIGHTERS-GUILD-PLAYTHROUGH.md), [Mages](MAGES-GUILD-PLAYTHROUGH.md),
  [Thieves](THIEVES-GUILD-PLAYTHROUGH.md), [Brotherhood](DARK-BROTHERHOOD-PLAYTHROUGH.md),
  [both Isles returns](SHIVERING-ISLES-PLAYTHROUGH.md) and [Knights](KNIGHTS-OF-THE-NINE-PLAYTHROUGH.md)
  within their original route and difficulty limits.
* **E1/E2 and H2/H3.** The three [automation journals](CAMPAIGN-AUTOMATION.md)
  cover 316 successful chapters and retain 45 unsuccessful attempts. 223
  chapters used −100, one used −50 and 92 used zero. Only Brotherhood
  passed its full course in one unattended invocation. Main linked 22 runs.
  Fighters automation stops after two contracts. Normal-difficulty combat,
  alternate outcomes and the full combined load remain unverified.
* **G1–G8.** Reuse the [voiced New to Continue course](M19-UI-EVIDENCE.md#frozen-m19-integration).
  Preserve both earlier combat failures. Start G7 with keyboard 1. Media
  has 112 absent direct path references, including reviewed exceptions.
  Verify actual routing before attributing missing sound or visuals.
* **H4–H10.** Stress, integrity, soak, performance, platform and full
  integration gates remain separate. H9 also owns the M6 reference drift
  (8 AST and 342 IR differences). The frozen pc68 Morrowind recordings
  passed 79 actions. No new Morrowind, sanitizer or release run was
  warranted by this offline audit and opt-in test. No engine behavior changed.
