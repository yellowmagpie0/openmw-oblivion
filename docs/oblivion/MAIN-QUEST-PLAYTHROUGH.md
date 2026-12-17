# Main quest playthrough, 16 December 2026

Follow one new character from the Imperial Prison through Light the Dragonfires. Resume only from saves earned on this run. Local journal, screenshots and evidence live in `build/mq-dec16/`. The course is incomplete.

[Earlier checks, fixes and limitations](MAIN-QUEST-PLAYTHROUGH-HISTORY.md) cover the prison through the Great Gate. Bendu saved Bruma. Jauffre died. Paradise, Light the Dragonfires and the epilogue remain.

## The battlefield handoff

Martin accepted the Great Sigil Stone. verify_great_stone_delivery.py passed with great07 Won, win08 Assigned, par01 Loaded and the win08 log. Defense and Great Gate completed, Fame rose to 15, and Paradise began at 10. The local journal has 173 frames, including the earlier attempt that left too little time for the climb.

Resume at win08 Assigned (`7baed0769d0830c73fc328a4f14e74c5189ff6c69afbdcaef2b64dd2628d92f3`). Return to Cloud Ruler Temple for [the ritual](PARADISE-HANDOFF.md).

## Dressing for the ritual

Travelled directly from the battlefield and waited in the Great Hall. On entering, Martin's Prepare Ritual package 03782E removed his armor but left his existing robe and shoes unequipped. When an unarmored package takes off armor, select clothing that fits alongside any retained outfit. Keep the existing pending armor restoration on transition.

robered failed the new clothing expectation. robefocus passed four equipment tests including mixed clothing and restoration with unchanged condition. robeall passed 2,501 engine, 3,375 component and 664 Python tests. Replayed from par01 Noon. robecheck.py compared par01 RitualHall with par02 RitualHall, Robed and par03 Loaded at Paradise 10. The same inventory retained the weapon and gained equipped masks 12 for 12DD1E and 32 for 028733. Confirmed the robe visually. Armor restoration tested in the fixture.

Resume at par02 Robed (`8d663ad586fd55bffeabf7746cbd599f61cab0d43f72d918e40abe9f233c8e6d`). Ask Martin to open the portal.

## The Savage Garden

Selected the ritual reply in the Great Hall. The circle lit up and both stones vanished. The center of the portal looked nearly transparent but 0653D7 worked. verify_paradise_portal.py passed with par03 Before, Cast, Expired, Open, Arrived, par04 Loaded and the par03 log. Checked the statue and its equipment, Martin’s temporary weakness and expiry in the same session, and stage 20 with the entrance closed after reload.

Resume at par03 Arrived (`743a5a4af427332896bd028b0fd8a42ff0d7ce4aec26a2b2195fc1fa45e208db`). Meet Kathutet and obtain the Bands.

## Night sky state shared with actors

On the hill below the entry, both Clannfear Runts had black heads (par04/frames/004016.png). Replayed par04 Hill with temporary diagnostics. cl07 draw5.txt showed a shared root state overriding model materials with white emission, black diffuse and ambient and DIFFUSE tracking. The night sky wrote this override directly into the shared scene state. Install it on both private updater buffers instead.

skyred failed the new private material check. skyall passed 2,502 engine, 3,375 component and 664 Python tests. cl09 diagnostic shader stripes showed the restored white diffuse and authored gloss on the head and other meshes, replacing the unlit state seen in cl03. The normal render in cl08 still shows a silhouette at dusk because the head has zero authored ambient. No diagnostic shader or tracing code shipped.

Continue the lighting check from par04 Hill before resuming from par04 Clear.

## Lighting the attached head

Use the body's diffuse-as-ambient fallback for untinted TES4 rigid parts with a single root and Prn attachment. Preserve authored nonzero ambient and vertex colors. headred failed before the change. The fallback alone in par05 and the sky change alone in cl08 still gave black heads. With both, cl10/frames/after.png shows the skin, teeth and mouths on both attackers on the same hill at dusk. skyhead was invalidated by the preceding commit during verification. The stable skyhead2 rerun passed 2,502 engine, 3,376 component and 664 Python tests.

The winning route used the last staff charge and the claymore on a retry at normal difficulty. Resume at par04 Clear (`44b40ed66a3f7a55d283282a063ca27ef0632a4b811527026fe710b8181f0538`). Stage 20, no Bands. Kathutet has no saved reference here yet. Approach the bridge for the pre-duel check.

## Missing bridge guard

par06 Bridge left Kathutet disabled in 037E8F even though his AI had reached the bridge in 03687C. His inverted enable parent 03C38D was disabled by the ritual. Loading an inactive source cell for an AI arrival can produce initial enable flags without running the scene insertion hook. Check the current parent chain before accepting or rejecting the arrival, leaving active cells and roots alone.

arrivalred failed both directions. arrivalfocus2 passed 68 enable-parent and AI tests. arrivalall passed 2,503 engine, 3,376 component and 664 Python tests. par07 recovered the greeting on loading Bridge. Repeated the hour wait and road from par04 Clear in par08 without an intervening reload. kath.py found Kathutet enabled with both placement and AI in 03687C. He approached and opened greeting 03C93C. The unrelated Haskill HUD label still appears.

Resume at par08 Watch (`72173554f3d05a0c4bdecd0e41122804852a5cb75a054764f8f76fae239a55dd`) for the duel.

## The Bands of the Chosen

Asked about Mankar and chose battle. Defeated Kathutet with the Steel Claymore at normal difficulty and took the Bands and Purging Flame. Paradise scripts resurrected both Runts. They caught up at the entrance and killed Bendu several times. verify_paradise_bands.py passed with par08 Watch, Duel, Loot and log (including the first lock message), par09 Locked after replaying from Across, and par10 Loaded. Excluded par08 Equipped, a delayed save after dying and reloading.

Resume at par08 Loot (`ff2eea30dd6931fe4af651b7a57eb4131e12a449c007f401ce96acbe00cd2733`) for a safer trip to the Forbidden Grotto.

## Across the Flooded Grotto

Equipped the Bands in par12 after loading par08 Loot. Outran the resurrected Runts, used the outer door, waited an hour and crossed the water. The inner door glowed and admitted the player at stage 50. verify_paradise_grotto_door.py rejected the extra save from waiting. Local grotwait.py verified the exact Loot load, Autosave and Admitted writes by name, hash and single PID, no reload, plus the same log, item owner and journal checks.

Resume at par12 Admitted (`9beebbe6fecc2072e017c8ec92e176012a6b632ff580ae02120177facff1b24e`). Find Eldamil.

## Eldamil and Orthe

Two deaths to 03B67B in the Forbidden Grotto, including one attempt with Purging Flame. Replayed from par13 Healed using −100 for the Clannfear, then restored zero before the robed attacker and Eldamil. Accepted his plan and followed him to the cages. verify_paradise_inspection.py passed par14 Inspection and log for all eight turns, dialogue history and stages 56–58.

Resume at par14 Inspection (`082863a2ed110db69c8ed629391bbb746a2e4c0ab26b72e5048f92b03e9008af`) for the cage ride.

## The cage ride

verify_paradise_prisoners.py passed par12 Admitted and log for all five prisoner states, fire shader and idle playback. Walked into the cage. Logged Z −502.10 then returned to 73.26 without injury. verify_paradise_cage.py passed par14 Raised, log and par15 Loaded for stages through 67 and contact with 092B15 before and after restart.

Resume at par14 Raised (`71efef28e9d49c43fa6af21c280c8eed3118a8d8ce063ac9f6bb2505a75753b5`). Meet Eldamil again.

## Eldamil returns

Orthe killed Eldamil. Died trying to run past the next Clannfear. After reloading, used −100 for 03B674 and 03B678, returning to zero after each. Opened 03AF6C with the Bands. Stage 68 resurrected Eldamil and he removed the Bands at 70. Their OnUnequip script 03C802 still displayed the locked warning. Accepted his help. ally.py verified the saved inventory has no Bands, Eldamil is alive and the stage is 72.

Resume at par15 Ally (`a14a176e7bb942578704bd41b348e1bd9683c6b68621a2915914dfb328104786`). Climb to Carac Agaialor.

## The far exit

Fought the next Clannfear at zero until low on health, then used −100 for the rest of the cavern including the final Daedra. Restored zero before opening 03AFEC. Reached ParadiseHilltop. The earlier Ally snapshot already places Mankar in 01FB1E with package 08ADC1 and no Amulet on the player. No setup commands.

Resume at par15 Terrace (`e9da0811b39859cc55fbde86583f8b39e30c58f62f50297c434f14839a3563ad`). Meet Ruma.

## Premature attack on the terrace

Ruma started combat before inviting Bendu in at stage 75. Raven killed him. Both references had obscript.av.aggression 5 from stage 10, but par15 Terrace retained native aggression 50 and 80. Initialize a cold actor through the same low-process path as other explicit script operations before SetAV, ModAV or ForceAV. Do not reinterpret old fallback numbers that lack command kind and ordering.

avred failed the new cold SetAV test. avall passed 2,504 engine, 3,376 component and 664 Python tests. Replayed from win08 Loaded before the hand-in. avcheck.py verified native 5 on both references with no shadow value in av01 Assigned and av02 Loaded after restart. verify_great_stone_delivery.py passed again.

Resume at av02 Loaded (`1d41926eb482bf6af665a702a2d710ebd5c9f45f25c01ff5f2ed004cb56f3584`). Repeat Paradise through the invitation and check the change to 50 at stage 80.

## The invitation and speech

Replayed the ritual in av03. Used −100 from the garden through the grotto on this repeat, back to zero before 03AFEC. Rechecked verify_paradise_prisoners.py with Forbidden, verify_paradise_inspection.py with Inspection, verify_paradise_cage.py with Raised and ally3.py with Ally. The same locked Bands warning appeared on removal.

avcheck.py found aggression 5 on both siblings at Arrived, Terrace, Welcome and Palace. They escorted Bendu peacefully. Eleven speech records and no player Amulet in speechcheck.py. At stage 80 both now have 50. First Ruma OnStartCombat was after that stage. Screenshots 189–191.

Resume at av03 Speech (`fcbd86befdf03ad1702b5441746564e60d670545061d01a25fdf2ee716ea8ae3`). Defeat Mankar, wait for the collapse and return the Amulet.

## Paradise completed

Mankar killed Bendu at normal difficulty. Loaded Speech and defeated him with the Steel Claymore at −50, then restored zero immediately. Did not search the body. The collapse returned Bendu to the Great Hall and granted one Amulet. Martin wore it and assigned Light the Dragonfires. verify_paradise_return.py passed with av03 Speech, Recovered, Assigned, fire01 Loaded and av03 log. The journal has 194 frames.

Resume at av03 Assigned (`aee32aa2ed57922456e559e8fda52ec06de2e33a9d8168b337246b25b74212d5`). Escort Martin to the [Elder Council](DRAGONFIRES-HANDOFF.md).

## Outdoor pursuit during the council audience

Enabled subtitles and travelled to the Imperial Palace. During the forced council scene in fire01, Styrbjorn and Marguerite Diel landed 19 melee hits for 76.85 damage before controls returned. Both were still pursuing the player on 097CCB, which requires an exterior target in the Imperial City. Recheck location conditions at the existing selection interval while a movable reference Find is travelling or stalled. Retain mandatory packages.

findred3 reproduced the stale pursuit using short frames after an earlier single large frame hit the simulation cap. findall2 passed 2,505 engine, 3,376 component and 664 Python tests. Replayed fire01 Council with both actors already on 097CCB. They switched to 0352B7. audience.py measured zero hits while controls were disabled in fire02. verify_dragonfires_council.py passed in both runs, including seven captions and the two scripted attackers.

Resume at fire02 Invasion (`3133bb6f571ca40706e9c2952a84176f29fa3fba9a073514388efaf1d594802c`). Protect Martin on the way to the Temple of the One.

## The Temple of the One and the locked camera

Lowered difficulty to −100 during the council and street fights, returning to zero between fights in the chamber and inside the temple. After several deaths, cleared the Palace District, waited five hours, left spare gear and the broken cuirass behind, then intercepted a Scamp. A guard killed the second one. Martin arrived with 62 health and Bendu with 43.5 (fire02 Temple, 42cd1287761f5bc4dad78f1baa344760e8eb03215bbf4a6f77b372a65ad9e486).

The first ending passed verify_dragonfires_finale.py (fire02 Wall), but the camera stayed on the wall behind Martin. The stock stage 46 result uses DisablePlayerControls without arguments. In the [original executable](DRAGONFIRES-HANDOFF.md) checked by hash in controls-pe.json, 0x5047f0 calls 0x663070 with one flag. The input path processes mouse sensitivity at 0x671c58 and 0x671d8a before the control gates at 0x671e40 and 0x6725d3. This is static evidence. Preserve looking for this command while retaining explicit masks and full reset.

lookred failed on looking. lookall passed 2,506 engine, 3,376 component and 664 Python tests. Fresh process fire03 loaded Temple. The scene logged movement, fighting and view switching locked with looking available. Mouse input after farewell followed Martin to the altar and then the fight overhead. Stages 50 to 54 took 8.0 seconds and 58 to 60 took 51.5 seconds. See journal scenes 199–206.

Next check Ocato's commission and the completed state through reload.

## Light the Dragonfires completed

The shipped outro ran for 58 seconds. Told Ocato what happened, received the Champion title and discussed the armor. verify_dragonfires_finale.py passed with fire03 Finished (`baa9f31cf51ee478e223a73f3f84cb7748baed211c4bb5fc655dff7893080c35`) and cold fire04 Loaded against fire03/console.log. The journal shows the stage 100 ending under Finished. Baurus survived. 211 pictures.

verify_dragonfires_survivors.py passed its two save checks but expected separate disable traces for 08FD02 and 08FD04. Both ACHRs have XESP 031C74. Local endguards.py passed the same two save checks and the ordered rumor, child cascade and parent disable events. Next collect the Imperial Dragon Armor from this commission.
