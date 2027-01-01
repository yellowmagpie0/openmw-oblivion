# Oblivion release review

**H10 decision is hold.** The clean Linux build and focused gameplay
checks passed. The current candidate still has normal-input progression
failures, partial content and visual coverage, and a reference-host
performance result below both targets.

## M20–M27 acceptance

| Milestone | Evidence that carries forward | Remaining acceptance |
| --- | --- | --- |
| M20 base-game engine coverage | The [Milestone A audit](MILESTONE-A-GAPS.md) classified the official corpus. D through H added focused and live coverage for powers, combat, AI, crime, ownership, respawn, terrain and UI. | Reconcile the remaining reachable commands, conditions, data fields, effect combinations, leveled encounters and presentation paths. The basic live scenarios and historical static counts cover different populations. |
| M21 main quest | The [linked campaign](MAIN-QUEST-PLAYTHROUGH-HISTORY.md) reached the ending and reloaded. H2 repaired the Gutted Mine driver and verified both vampire deaths. | The [current New replay and recovery](M19-UI-EVIDENCE.md#milestone-g-visual-coverage-review) stopped at the escort and sewer fights. [H3](CAMPAIGN-AUTOMATION.md#h3-main-campaign-invocation-and-map-driver) repaired map input but reached zero verified chapters in the full invocation. On Aya's Shore branch enemy 06E407 kept travel blocked. A current end-to-end course and major-stage original comparisons remain open. |
| M22 factions and Arena | The [Arena](ARENA-PLAYTHROUGH.md#champion) ran all 21 paid bouts at normal difficulty. Archived Fighters, Mages and Thieves routes reached their leadership handoffs, and the [Brotherhood driver](CAMPAIGN-AUTOMATION.md) passed through the weekly reset. | Alternate contracts, expulsions, re-entry and other consequential branches remain open. Mage and Thief course evidence is at −100 difficulty. The current single-invocation checks cover only the recorded subsets. |
| M23 base quests | The editable inventory has 114 outcomes among 217 playable base quests, including faction and main quests. Across base and official add-ons it has 151 outcomes among 270 playable quests, up from 137 in the A review. | Another 119 playable records across the official corpus lack a recorded outcome. Branches remain open even where a primary outcome exists. The [inventory](../../scripts/data/oblivion_compat/coverage/) retains per-quest gaps. |
| M24 Shivering Isles | Both [archived succession endings](SHIVERING-ISLES-PLAYTHROUGH.md#final-cold-loads) persisted. D4 verified Manipulate Weather with installed data, including the buff, expiry, realm departure and daily-use persistence. The D review recorded 19 of 35 playable outcomes. | Sixteen playable quests lack an outcome. Other weather rolls, the next-day reset, protection and realm-wide visuals remain open. The isolated original executable stopped at Steam startup error `P:0000065432`. |
| M25 Knights of the Nine | [Knights](KNIGHTS-OF-THE-NINE-PLAYTHROUGH.md) reached and reloaded its recorded finale. All 11 playable records have a primary outcome, and D5 verified the high-Infamy penitent response. F1 verified the Prophet's sermon and evening change. | Complete the remaining relic and follower alternatives, post-completion interactions and schedule cases. |
| M26 smaller official DLC | The [C review](SMALLER-ADDONS-REVIEW.md) records isolated and combined checks for all eight add-ons and a primary outcome for each of their seven playable quest records. | Full canonical combined campaigns and individual alternatives remain open. The retained Deepscorn post-feed movement lock, underwater entrance, and other gaps are linked in the C review. |
| M27 hardening | H4 passed 100 save/load pairs and a fresh reload. H5 refused a copied save with a missing official add-on. H6 completed 106 verified loops in eight hours and three minutes, with comparable PSS up 1.63% and a verified final cold load. H8 passed clean Linux install, launcher discovery and older-save forward load. H9 passed the complete Linux normal-build test inventories. The [H7 follow-up](M9-EXTERIOR-WORLD.md#30-fps-follow-up) reached 33.08 and 34.12 FPS median on the same GTX 1080 Ti route and 1080p High settings. | H7 recorded 5.60 and 5.78 FPS 1% lows and frames over one second. The M27 targets remain 60 FPS median and 45 FPS 1% low. The full visual, sanitizer long-run, fuzz, cross-platform and universal Morrowind gates remain open. |

The [G review](M19-UI-EVIDENCE.md#milestone-g-visual-coverage-review)
keeps the missing original comparisons and the wide quick-key
wheel placement difference. Its sanitizer evidence covers 1,235 ESM4
component cases at `c270683446` with leak checks disabled. The H6 soak
was a normal build. The historical Morrowind replays and G5's Balmora
save/reload carry their original scope. Earlier M4 corruption and reorder
evidence also retains its original scope. H9 ran the clean Linux
integration gate, leaving the [historical M6 reference drift](MILESTONE-A-GAPS.md#verification-risks-and-release-hold)
for a separate comparison.

## Next runnable reproduction

Start with the retained normal-difficulty waypoint 11 save
`milestone-g-escort-recovery-02/course/retained-saves/3-0021-Quicksave.omwsave`
(`60a167240c38`) under `build/evidence/b-01b1e0a2d8`. Load a private
copy with installed Oblivion data. Replay the ordinary-input approach
to the section 65 sewer step and capture movement, contact and the
attack from rat 066A04 around (−807.7, 355.4, 6614.2). Preserve that
input before changing the movement or combat path. A verified recovery
can then support a fresh New through Continue replay.

The H9 tested source is `8647741a96`. The receipt, test inventories and
runtime hashes are in `build/evidence/b-01b1e0a2d8/h9-linux-integration-01`.
The [handoff](POST-CAMPAIGN-HANDOFF.md) links the prior checkpoint
evidence. The review concludes the ordered plan locally.
