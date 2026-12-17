# Main quest playthrough, 16 December 2026

Follow one new character from the Imperial Prison through Light the Dragonfires. Resume only from saves earned on this run. Local journal, screenshots and evidence live in `build/mq-dec16/`. The course is incomplete.

[Earlier checks, fixes and limitations](MAIN-QUEST-PLAYTHROUGH-HISTORY.md) cover the prison through the first Fury Spike balcony. Bendu delivered the Amulet, rescued Martin, recovered the Mysterium Xarxes, exposed the spies and gave Martin Azura’s Star. He is now helping Burd close the Bruma gate. The remaining course includes the other ritual items, the Great Gate, Paradise and the Imperial City finale. Continue from the latest checkpoint below.

## Corridors of Dark Salvation

A guard and Bendu killed the two scamps. The standard verify_bruma_upper_tower.py passed on burd14 Balcony, burd15 High, log and Corridor, and burd16 Loaded. Burd and both guards stayed together after the upper door and reload.

Resume at burd15 Corridor (`ece93a6a81ec21004b675e4373ef868806edf5441b1cd00773b5d8228d2db719`). Follow the southern ramps to the high balcony.

## High balcony

Each guard finished one of the two Dremora. The standard verify_bruma_corridors.py passed on burd15 Corridor, burd16 Middle, Upper, log and HighBalcony, and burd17 Loaded. All three companions survived and followed through the upper door.

Resume at burd16 HighBalcony (`cfa8929744b3044fc6d078f69bf42598f180805361bc4f541fee624edb6d5cbb`). Recover the Sigil Key from the Keeper.

## Sigillum Sanguis

Bendu killed the Keeper. Only Burd and 03a842 registered defense before the killing blow. The historical all-three defense check is unmet. Local keepershort.py checked those two defenders and retained all other verify_bruma_sigil_keeper.py checks. The single key transfer, door unlock, stage 40, chamber climate and entire living party passed on burd16 HighBalcony, burd17 Key, log and Sigillum, and burd18 Loaded and log.

Resume at burd17 Sigillum (`40f378ace022bcdb82a3db840136b8c747b8a73869e5520a07f31c8c4322964d`). Climb to the stone and bring the guards home.

## Bruma gate collapse

The standard verify_bruma_gate_closure.py passed on burd18 Facing, log and Returned and burd19 Loaded. One Descendent Sigil Stone, Fame up two to ten, all six guards alive, destroyed gate and stage 50 persisted. The Kvatch frame error did not recur. The journal shows the stone and the guards returning at sunset.

Resume at burd18 Returned (`e599be56ab743c8278028238da6b63fd0a016a40ebd3b4f806ba2dfbc6a4a52a`). Debrief Burd and report to Jauffre.

## Bruma Gate complete

Burd confirmed the training. Jauffre took the report in the East Wing. Returned to the Great Hall. The standard verify_bruma_gate_debrief.py passed on burd19 Debrief, Report and log and div01 Loaded. Bruma Gate completed at 100. Allies for Bruma opened at 10 and Blood of the Divines at 5.

Resume at burd19 Report (`57ec7024b17407001d0c3fef6dc70196851cf819b340b4f45abf78104c1047bb`). Ask Martin about the ritual. Continue without optional city recruitment unless needed for the defense.

## Sancre Tor Key

Martin and Jauffre were both present in the Great Hall. Local admission.py omits the two historical setup MoveTo events from the replay directory’s verify-sancre-admission.py. Both replies, stages 5–20, marker reveal, one key and reload passed with div01 Loaded, Briefed, Admitted and log and div02 Loaded.

Resume at div01 Admitted (`8eff1449197880b2795e0517ff8c69bab1b66bd6c49cdd4d95ef5540f0ea1402`). Travel west to Sancre Tor.

## Sancre Tor entrance

Walked the mountain road using the replay directory’s sancre-route.txt coordinates, stopping to fight at Capstone Cave. The standard verify_sancre_entry.py passed on div02 SancreApproach, SancreEntry and log and div03 Loaded. Discovery, stage 30, the level 100 lock opening and one scripted key removal persisted.

Resume at div02 SancreEntry (`5c6c46bdc3bc6c26d347921e0c2025244359d346bb8d332507efc7f134320c25`). Free the four Blades.

## Rielus and the missing brazier flame

Passed the darts, opened the portcullis and defeated the first Undead Blade. Rielus gave his account and departed for the tomb at stage 50. A large yellow error marker covered the brazier during dialogue. The installed GOTY master references SEFXWhiteFlameMedium.NIF from the Shivering Isles mesh archive. The original six archives lacked it.

For this Oblivion.esm-only run with the installed GOTY artwork, append [these eight archive lines](main-quest-goty-archives.cfg) to the isolated profile's openmw.cfg. Explicit archives replace automatic discovery, so keep the six base archives. This is specific to this test profile. No plugin change or change to global archive discovery.

Compared div03 Rielus and mist01 Restored. All eight archives mounted in order, the missing NIF error disappeared and the white flame replaced the yellow box (mist/before.png and mist01/frames/ghost.png). Player position, inventory and quests matched.

Resume at mist01 Restored (`89b5c4367a8b20545af9908d04085d35a352556f98df492711760ff620b9c126`). Three Blades remain. Take the hub to the Hall of Judgement.

## Kastav’s key

Freed Casnar at stage 51. His AI reached the tomb, but his physical reference was still in the Hall while outside the active area. Check all four at the shrine. The standard verify_sancre_prison_key.py passed on mist01 Defeated, KastavKeyTaken, BeyondPrisonDoor and log. The key moved from Kastav to Bendu, unlocked the level 70 door and allowed passage.

Resume at mist01 BeyondPrisonDoor (`4a8b7d4d3bb69fb4e0ee1d0fb0457afb1f1dfa8c898e297a51f5785dcf9145d5`). Find Valdemar in the prison and Alain in the catacombs.

## Four Blades freed

Valdemar took the ghost door and headed through the hub. Revisiting the Hall placed Casnar in the tomb. Alain killed Bendu on the first attempt. Reloaded mist01 Catacombs, equipped the steel claymore and spare armor and won. The stage 53 check from verify_sancre_shrine.py passed on div04 AlainFreed with four counted and one barrier remaining.

Resume at div04 AlainFreed (`9bf7edd606fef7bb1f8dcca2e2c7c9b36a751e20b59cdad154d41c6bde36b841`). Return through the Hall and hub to the shrine.

## Armor of Tiber Septim

The standard verify_sancre_shrine.py passed on div04 AlainFreed, Gathered, ArmorRecovered, log and div05 Loaded. All four ghosts arrived within 100 units of their markers. The last barrier dropped, stages 55, 56, 70 and 80 ran and the armor script transferred to inventory through reload.

Resume at div04 ArmorRecovered (`da50e4500c6588e0a0e9a2890a554021fa1fa594e05a9e1df4b8512cb0fe52e9`). Leave Sancre Tor and deliver the cuirass to Martin.

## Blood of the Divines complete

Cleared the ghost ambush on the exit stairs and killed the skeleton outside. Fast travelled back to Cloud Ruler Temple. Martin accepted the cuirass in the Great Hall. The standard verify_sancre_delivery.py passed on div05 BeforeDelivery, Assigned and log and mis01 Loaded. The item and its script owner were gone, Blood of the Divines completed and Miscarcand started at 10 with its marker revealed. Martin’s eyes looked unusually bright in the dialogue close-up.

Resume at div05 Assigned (`1ed9b2af285ae7635d3d635af95ecf32d385ec2bd7259a7192fee1aaffc83e9c`). Travel via Kvatch to Miscarcand for the Great Welkynd Stone.

## Miscarcand entrance

Left through the West Wing, fast travelled to Kvatch, rested and followed the overland route to the Ayleid ruin. The standard verify_miscarcand_entry.py passed on mis01 MiscarcandApproach, MiscarcandEntrance and log and mis02 Loaded. Entering set stage 20.

Resume at mis01 MiscarcandEntrance (`d4dbcb2d7112ef0f0e88447cb00a4c0cd923199cd3a2c993a5d615e26e3fe459`). Open the passages to Sel Vanua and Morimath.

## Passages to Morimath

Dropped from the bridge, opened the lower gate and triggered the shortcut. In Sel Vanua an archer and then a zombie killed the player on separate attempts. Reloaded through the death prompt, switched to the claymore and reached the second switch through the northern gates. verify_miscarcand_passages.py passed on mis02 SelVanua, Morimath and console.log including both linked switches and the pressure plate.

Resume at mis02 Morimath (`027967ea2ee368c4dfccce1f57b8668fdc9599af5dfe705c3dc90a960b86a5bb`). Reach the Great Welkynd Stone and check its guardians.

## Great Welkynd Stone

Reached the western gate, killed the zombie and took the stone. mis02 BeforeStone and Stone show the King and both guardians enabled in place by pickup. verify_miscarcand_stone.py passed on Stone, mis03 Loaded and the mis02 log, including the inventory script, MQ12 stage 30, guardian cells, light flag and both pit locks. The empty pedestal glowed again after restart despite 00C09D remaining disabled. Record for visual follow-up. An unrelated SECaldanaMonriusScript AddScriptPackage diagnostic during the earlier Sel Vanua retry reported uninitialized actor values. Neither blocked the quest.

Resume at mis02 Stone (`7d542d85be9aa9d83b1dce214499aa35feb6ad11f23ae5fcb8cad1ee6f7b1ac5`). Fight through to the King's passage after a guardian killed the player during inspection.

## King of Miscarcand staff

This King rolled a Staff of Thunderbolts (0914C7). At mis03 KingsPassage he repeatedly selected missing hand-to-hand attacks. The staff resolver now admits paired timed area shock and weakness, with per-recipient timers and charge on release. The new regression failed at admission in thunderred2 and passed in thunderfocus3. thunderall passed 2,499 engine, 3,375 component and 664 Python tests.

Replaying KingsPassage (`ae13fe8b1ec4ecf34da1c3a3ea308a738897797a7d6fee084d6fc92066f64b7c`) in shock01 equipped the staff. Two releases reduced charge from 3200 to 2912. Hit and shock02 cold load retained 19.36 health, 30 damage per second and 100 weakness with 0.445 seconds left. The next hit killed the player. The diagnostic branch verifies the encounter, not the escape. Resume at mis02 Stone and recover the key.

## Secret passage out of Miscarcand

The King killed the player on the default bridge crossing and at reduced difficulty on retries. Resumed from mis03 KingsPassage at close range. Won with the claymore using the in-game difficulty slider at −100 for this fight, restored it to 0 immediately and took the key and staff. At 0, two staff impacts hit both guardians for rates of 21 then 35.7 with 70 weakness, killing both. The standard verify_miscarcand_escape.py passed on KingsPassage, mis05 KingKey, Escaped, mis06 Loaded and the mis05 log, including both hidden walls.

Resume at mis05 Escaped (`bff01249c92901a115aae3b6d48dd78f8a8d89e08e718a5fc30a11c7679270dc`). Clear the goblin and deliver the stone in the Great Hall.

## Miscarcand complete

Martin and Jauffre spoke in the Great Hall. Delivered the stone and agreed to seek the Countess’s support. verify_miscarcand_delivery.py passed on mis06 GreatHall, Assigned and log and def01 Loaded. The stone and inventory script were removed, fame rose by two to 12 and Defense of Bruma started at 10.

Resume at mis06 Assigned (`fc880dd98be84c91677aa840a2b34ebc1aeec6438a8cc7e104562bf9d38e3f69`). Seek an audience at Castle Bruma and meet the council at the chapel.

## Bruma council and deployment

Countess Carvain accepted in the throne room. Waited one hour at the chapel and watched her join Martin, Baurus and Jauffre. Ordered battle with the militia without seeking additional city allies. verify_bruma_council.py passed on def01 Audience, WarCouncil and Deployed, defcheck Loaded and the def01 log. verify_bruma_deployment.py passed with def02 Loaded, nine citizens moved and one helmet issued.

Resume at def01 Deployed (`08d357c7df1b8f967e3c5c429572f717c5f4dc58bde5157d9b5e629aff8d7ae0`). Follow Martin to the east gate and protect him at the siege.

## Martin’s speech

At def02 Reunion, Defense reached 40 with Martin and the player in 0044F0 about 340 units apart. The ritual stone was already enabled and Martin had arrived before the player, so the older stage 39 recovery check does not apply. verify_bruma_speech.py passed on def02 Speech and Finished, defsp2 Reloaded and both logs. All five lines and both package callbacks fired once. The deferred cheering spell at stage 31 did not block the speech. A blue arch appeared behind the gate and several shields looked black in the storm.

Resume at def02 Finished (`ff5cc005a3b2f9724be104287017ba90b45b2e5897b1d55454f44f577b5f6c28`). Protect Martin through the waves.

## Holding the field

verify_bruma_first_wave.py passed on def02 Finished, def03 First and def04 Loaded. The Dremora and both scamps retained their bases, identities and scripts. Lost Martin twice after the third gate and saw the failure prompt. On retry from def04 Third, Jauffre died but Baurus killed the last nearby scamp and Martin survived. The outline filled in as the Great Gate rose. verify_bruma_gates.py passed on def03 First, def04 Second and Third, def06 Great and joined6.log (def04 through the Third save request followed by def06). Defense reached 100 and Great Gate started at 10.

Resume at def06 Great (`b69dac8c5939d5431579c181d2aa22960e57539f0094415943fa3d25ec670af4`). Reach the portal through the remaining attackers.
