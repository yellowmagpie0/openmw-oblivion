# Fighters Guild playthrough

Carry Bendu Olo's earned saves from enrollment to Guildmaster using the original contracts, dialogue and world interactions. The campaign uses difficulty −100 and the installed Oblivion master. The local input driver supplies movement and observation. Save checks inspect the binary runtime record.

**Current checkpoint** — Bendu is a Journeyman and has completed Unfinished Business. Continue from `FightersGuildUnfinishedBusinessComplete` with Modryn Oreyn’s next assignment, Drunk and Disorderly. The later Anvil and Cheydinhal contracts, Modryn’s remaining assignments, the Blackwood Company and Guildmaster duties remain open. The alternate Rat Problem ending, Newheim’s Flagon, and expulsion and reinstatement remain to be checked separately. Preserve and document behaviors reproduced in original Oblivion.

## Enrollment in Anvil

Bendu started from `JoinedAzuraBrumaArrival`, fast-travelled to Anvil Main Gate, used the Fighters Guild door (0308D5) and spoke to Azzan (035743). His Join the Fighters Guild dialogue (02427A) offered two responses. Bendu accepted through 02427C. The script set Fighters Guild rank to 0 (Associate) and advanced Join the Fighters Guild to stage 100. The pre-enrollment and Associate saves are in `build/bruma-integration/replay/fighters-anvil-01/user/saves/Bendu_Olo`. Bendu entered with no bounty or infamy. The source save, master and initial binary hashes are in `build/oblivion-compat/fighters-guild/anvil-start-01.sha256`.

## A Rat Problem

Azzan's Contract topic opened the Rats response (0356B3). The first run reached stage 10, then both the dialogue result and the stage result stopped with OBSV100 at SetCellPublicFlag. Arvena's scheduled package left the front door unlocked, so Bendu still entered and defeated the first lion. The baseline stage-40 save retains the missing flags. `anvil-contract-failure-01.log` records both failed scripts.

The original Oblivion 1.2.0416 command table entry 00B0E5F8 dispatches to 005031A0. The handler passes a signed positive comparison to 004C9840, which changes bit 0x20 on the CELL and marks it changed. The executable hash and instructions are in `original-cell-public-01.txt` and `original-cell-public-setter-01.txt`. The fork saves that bit override by CELL FormKey and reads it for trespass and door access. Older saves use the authored flags until a script changes them.

Bendu repeated the Rats response from the Associate save in `fighters-anvil-04`. Both scripts advanced, the house (0308C3) and basement (04CE5C) received public flags, and Arvena's package was reevaluated. The separate `fighters-anvil-cold-04` process restored the contract and saved again. The five-save check in `scripts/verify_fighters_guild_anvil_entry.py` covers initial rank, enrollment, the original fault, both flags and the restored journal. Its report and the runtime trace are `anvil-entry-saves-04.log` and `anvil-contract-replay-04.log`. The course continued from `FightersGuildRatContractReloaded.omwsave`.

The public-cell change passed 2,388 engine tests in `anvil-cell-engine-05` and 637 Python tests in `anvil-cell-python-04`. The gameplay binary matches the CMake-built runtime in `anvil-runtime-04.sha256`.

### Pinarus’s escort

Bendu defeated the first basement lion (04CED7) and reported to Arvena. Pinarus’s Mountain Lions response (03662B) started stage 50 and selected his escort package (036632). Bendu followed him through the back of the house and the dock gate, then around the coastal trail to the hunt site. On the first run Pinarus reached the marker and completed his package, but his script variable stayed at 1. Activating him there produced the escort reminder (03661C). The trace and saved state are in `escort-failure-05.log` and `escort-arrival-state-05.txt`.

The original Oblivion command table at 00B0B1C8 assigns OnPackageDone and OnPackageEnd the same block ID (0x10) and handler (00504460). The fork now matches either name against the package completion event and retains the authored package filter. All 30 focused engine tests passed in `hunt-package-engine-09`.

Bendu replayed from `FightersGuildDockGateWait` in `fighters-hunt-08`. Pinarus reached the same marker, his original OnPackageEnd block ran once, and his scripted greeting (03661B) selected his hunting package (036633). A separate process restored the result as `FightersGuildHuntReloaded` in `fighters-hunt-cold-09`. The four-save check in `scripts/verify_fighters_guild_hunt.py` covers the original stall, the new checkpoint just before arrival, and the warm and cold hunt states. The runtime trace and save results are in `escort-arrival-replay-09.log` and `hunt-arrival-saves-09.log`.

### Quill-Weave’s nighttime visit

Bendu defeated the four outdoor lions. Pinarus's greeting (03661A) advanced the contract to stage 55. Bendu returned to Arvena, defeated the second basement lion (04CED8), then pressed her on Quill-Weave. At stage 70 Quill-Weave received five Venison. Bendu waited near the back wall through 9:36 p.m. and she never arrived. The saved AI row kept her in the action phase of her day-seven social Find (00C147), in Chorrol Castle Private Quarters, six game days past its window. The original NPC conversation only took place after Bendu entered the room. The saved baseline and traces are in `fighters-hunt-cold-09`, `quill-night-states-09.txt` and `quill-conversation-after-arrival-09.log`.

In an isolated Oblivion 1.2.0416 comparison, Quill-Weave could be back in her Anvil house after a wait with the old package still reported. When placed in the same private quarters at stage 70, she stayed there across two more days of ordinary wait. Three exits into the Great Hall reported locked, and every exit from the room has an authored lock. A read-only pathgrid audit found a route to Anvil when these locks were treated as passable. The castle lock behavior is stock. The reference executable and master hashes, start and wait captures, and door checks are in `original-quill-10` and `chorrol-route-regions-10c.txt`.

The engine now completes an expired, unconditional base Find at its offscreen NPC action. It preserves an in-progress conversation and still requires the actor and target for scripted or conditional visits. The focused regression covers low-process and unloaded actors, expiry after binary restore, and script-owned Find. All 31 focused engine tests passed in `quill-visit-engine-11`.

The final build reopened `FightersGuildQuillNightWait` in a new process. Quill-Weave’s expired Find completed and the original nighttime Travel package (036638) became active. In the campaign Bendu took the Chorrol Castle key from Orgnolf, opened the Great Hall exit (0272C7), and left through the castle door. Quill-Weave traversed both doors and Bendu fast-travelled back to Anvil. The traces are `quill-expired-visit-11.log` and `quill-castle-unlock-11.log`. The three-save check in `scripts/verify_fighters_guild_quill_visit.py` covers the expired visit, the resumed package and the unlocked exit. It preserves the stage-70 journal and all five portions of Venison.

### Venison at the lookout

Quill-Weave crossed Chorrol’s gate and the Anvil Main Gate after Bendu opened the castle exit. She reached the lookout, and her stock Travel completion set her script variable to 1. Bendu moved out of sight using the map. The next Escort package (04ED9F) selected a distant placed ingredient (009B34) as its target and reported success. The save still held all five portions in Quill-Weave’s inventory and no new venison at the marker. The trace and save evidence are in `quill-cargo-actual-12.log` and `quill-cargo-save-12.log`.

The fork now interprets an Escort with a scriptless ingredient and an authored marker as a carried delivery. The ingredient drop publishes a persistent world reference and removes the authored count from the courier’s stack before the package completion script runs. The existing ingredient admission also handles the player’s inventory drops. All 41 focused engine tests passed in `quill-cargo-engine-12`.

The cold replay from `FightersGuildQuillOutOfSight` produced five one-portion drops for five completed attempts. The repeat occurred while Bendu stood out of range, so the journal stayed at 70. The separate reload retained the same five world references and an empty venison stack. The four-save check in `scripts/verify_fighters_guild_quill_drop.py` verifies the original empty drop, the positional and quantity evidence, and the cold result. Continue the witness route from `FightersGuildQuillMeatApproach`, before her first drop.

### Witnessing the drop

The stock quest requires Quill-Weave to miss the player with her own sight check and the player to see her when her delivery ends. In the isolated original, turning Quill-Weave at the same marker changed her sight result while the player still saw her. A separate stock probe reached stage 80 and reduced her venison from five to four. The disassembly, paired observations and staged witness are recorded in `original-quill-observation-13.txt`.

The fork’s scripted sight query now uses the NPC’s horizontal view and occlusion, or a camera visibility check for the player. The focused test compares both directions with resident actor collision bodies. All 33 engine checks passed in `quill-witness-engine-14`.

Bendu reopened `FightersGuildQuillMeatApproach` and moved into view as Quill-Weave looked away. Her original completion script advanced stage 80. The saved checkpoint `FightersGuildQuillWitnessed` contains four carried portions and one dropped portion. The save check is `scripts/verify_fighters_guild_quill_witness.py` and the result is `quill-witness-save-14.log`.

### Reporting to Arvena

Bendu confronted Quill-Weave and heard her confession through Mountain Lions (036623), reaching stage 90. He reported her to Arvena (03663E) and reached stage 100. The completed save records 100 gold, one point of Fame and one base Speechcraft increase against the starting balances. Both public-cell overrides closed, the journal contains all 12 stages on this route, and The Unfortunate Shopkeeper (035714) started at stage 0. The before-and-after save results are in `anvil-rats-reward-15.log`.

The completed Rats changes passed all 2,390 engine tests and 637 Python tests at `818552f332`. The test inventory, source fingerprint and results are in `rats-integration-15/verification.json`.

## The Unfortunate Shopkeeper

Azzan’s Advancement dialogue promoted Bendu to Apprentice. Contract and Norbert Lelles (0356BC) opened the shop to Bendu and started stage 10. Norbert’s Break-ins response (03573F) started stage 20 and enabled the three burglars. Bendu waited inside. The burglars crossed the front door (0308DE) under package 03573B and turned hostile after 11 p.m. Bendu defeated Storn and Dranas, and Norbert defeated Aenvir. All three original death scripts ran and advanced stage 30. Norbert’s report response (0356B5) finished stage 100. The four-save check records 100 gold, one point of Fame, no bounty and the shop’s restored access flag in `shopkeeper-completion-saves-15.log`.

When Bendu stayed nearby after the briefing, Norbert remained in the shop past midnight despite announcing that he would wait at the Flowing Bowl. The isolated original reproduced this behavior when the player remained at the same spot and waited 11 hours. In the fork’s cold replay Bendu walked away after the briefing. Norbert resumed his route, used the back door (04D53F), and reached the Flowing Bowl. Bendu defeated all three burglars and collected the same reward at the tavern. The continuation save is in `build/bruma-integration/replay/fighters-shop-cold-15/user/saves/Bendu_Olo`. The comparisons and save checks are in `shopkeeper-native-observation-15.txt`, `shopkeeper-greet-replay-15.log`, and `shopkeeper-cold-save-15.log`.

## The Desolate Mine

Burz gro-Khash opened the contract in Cheydinhal and gave Bendu three weapons. Bendu followed the road to the mine and handed Rienna the bow, Elidor the sword and Brag the hammer. The stock stage-30 script gave all four actors the Mine Key and selected the fighters’ hunt packages. Brag opened the locked gate (00274C) and killed the first goblin. All three Find packages then finished with that same dead target. Bendu defeated the remaining nine goblins and returned to Burz. His Contract response (028889) paid 200 gold and awarded one Fame point at stage 100. The earned `FightersGuildDesolateCompleteBaseline` save records all three fighters surviving. The baseline for the failed hunt and the reward are in `desolate-baseline-clear-save-17.log` and `desolate-baseline-reward-save-17.log`.

In an isolated original Oblivion 1.2.0416 comparison, the player remained by the entrance and the party killed eight goblins over two observations. Brag moved on after the early kills, and Rienna died during the fight. The authored hunt packages (0292CD, 0292CF and 0292CA) specify multiple targets using a shared Creature base (02888E). The boss uses its own base. The authored records and original comparison are in `desolate-parties-authored-16.txt` and `desolate-native-observation-17.txt`.

The fork’s group Find now keeps its chosen living creature and resolves a replacement after that creature falls. Earlier saves with a completed hunt package can resume. In the cold replay from `FightersGuildDesolateArmed`, Bendu killed the first goblin (0288A4). The binary `FightersGuildDesolateRetargeted` save records all three fighters pathing toward 048F41 while the quest remained at stage 30. Rienna killed that goblin and Elidor killed 048F43. Details are in `desolate-fixed-retarget-save-17.log` and the `fighters-desolate-hunt-17` runtime trace. All 41 focused checks and all 2,391 engine tests passed in `mine-hunt-engine-20` and `mine-hunt-broad-20`.

Bendu finished the other goblins, heard Rienna’s no-casualty greeting (028870) and reached stage 40. The fighters crowded a narrow passage on the way out. Bendu retreated, waited one game hour and passed them along the east wall. He left through 015E5A, returned to the Cheydinhal guild and received the full reward again. The stage-40 and stage-100 saves record all ten goblin deaths and three surviving fighters. `FightersGuildDesolateComplete` has 403 gold, 10 Fame and zero bounty. See `desolate-fixed-clear-save-17.log`, `desolate-fixed-crowd-escape-21.log` and `desolate-fixed-reward-save-21.log`.

A separate replay reproduced the blockage with Elidor alone in the narrows. The isolated original allowed forward movement through the staged passage. The fork now lets a stationary actor in the action phase of Find Player give way through the existing crowd movement rules. In a cold replay from `FightersGuildDesolateCrowd`, Elidor moved aside while Bendu walked past and left through 015E5A without waiting. The stage-40 save retained all three surviving fighters. See `desolate-exit-original-21.txt`, `desolate-exit-yield-passage-23.log` and `desolate-exit-yield-save-23.log`. All 58 focused checks and 2,392 engine tests passed in `mine-exit-yield-engine-23` and `mine-exit-yield-broad-23`.

## Unfinished Business

Burz promoted Bendu to Journeyman (033565) and his Contract response directed him to Chorrol. Vilena assigned him to Modryn, who sent him to find Maglir. At the West Weald Inn in Skingrad, Maglir identified Fallen Rock Cave through Brenus Astis’ Journal (024292). Stage 40 enabled the journal (037A69) and revealed the cave on the map. The briefing save records rank 2 and journal stages 5, 10, 20 and 40 in `unfinished-business-briefing-save-23.log`.

Else God-Hater attacked in the inn after the briefing. Bendu died during the first attempt to leave and defeated her on reload. He used the unlocked side door (02BA82) and walked from the Skingrad West Gate to Fallen Rock Cave. A read-only collision query identified a route around the outcrop to the ledge below 015235. Bendu walked that route and entered the cave using the door. He opened the journal and used Take, advancing stage 50. On the return, a mud crab and a skeleton caught Bendu at a narrow passage. He reloaded the journal save, defeated both crabs near the book and the skeleton at the passage, and crossed the original exit (0158E0). See `unfinished-business-inn-defense-24.log`, `unfinished-business-fallen-rock-surface-route-24.log`, `unfinished-business-journal-save-24.log` and `unfinished-business-cave-defense-25.log`.

Bendu told Modryn that he had completed Maglir’s task (024295). The stage-100 result removed the journal, gave him 100 gold and one Fame point, and started Drunk and Disorderly. `FightersGuildUnfinishedBusinessComplete` has 503 gold, 11 Fame and zero bounty. The journal holds stages 5, 10, 20, 40, 50 and 100. The save check is in `unfinished-business-reward-save-25.log` and the continuation save is in `build/bruma-integration/replay/fighters-unfinished-25/user/saves/Bendu_Olo`.
