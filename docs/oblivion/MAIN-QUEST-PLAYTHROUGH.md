# Main quest playthrough, 16 December 2026

Follow one new character from the Imperial Prison through Light the Dragonfires. Resume only from saves earned on this run. Local journal, screenshots and evidence live in `build/mq-dec16/`. The course is incomplete.

[Earlier checks, fixes and limitations](MAIN-QUEST-PLAYTHROUGH-HISTORY.md) cover the prison through Miscarcand. Bendu recovered all three ritual items and entered the Great Gate. The timed retrieval, Paradise and the Imperial City finale remain. Continue from the latest checkpoint below.

## Bruma council and deployment

Countess Carvain accepted in the throne room. Waited one hour at the chapel and watched her join Martin, Baurus and Jauffre. Ordered battle with the militia without seeking additional city allies. verify_bruma_council.py passed on def01 Audience, WarCouncil and Deployed, defcheck Loaded and the def01 log. verify_bruma_deployment.py passed with def02 Loaded, nine citizens moved and one helmet issued.

Resume at def01 Deployed (`08d357c7df1b8f967e3c5c429572f717c5f4dc58bde5157d9b5e629aff8d7ae0`). Follow Martin to the east gate and protect him at the siege.

## Martin’s speech

At def02 Reunion, Defense reached 40 with Martin and the player in 0044F0 about 340 units apart. The ritual stone was already enabled and Martin had arrived before the player, so the older stage 39 recovery check does not apply. verify_bruma_speech.py passed on def02 Speech and Finished, defsp2 Reloaded and both logs. All five lines and both package callbacks fired once. The deferred cheering spell at stage 31 did not block the speech. A blue arch appeared behind the gate and several shields looked black in the storm.

Resume at def02 Finished (`ff5cc005a3b2f9724be104287017ba90b45b2e5897b1d55454f44f577b5f6c28`). Protect Martin through the waves.

## Holding the field

verify_bruma_first_wave.py passed on def02 Finished, def03 First and def04 Loaded. The Dremora and both scamps retained their bases, identities and scripts. Lost Martin twice after the third gate and saw the failure prompt. On retry from def04 Third, Jauffre died but Baurus killed the last nearby scamp and Martin survived. The outline filled in as the Great Gate rose. verify_bruma_gates.py passed on def03 First, def04 Second and Third, def06 Great and joined6.log (def04 through the Third save request followed by def06). Defense reached 100 and Great Gate started at 10.

Resume at def06 Great (`b69dac8c5939d5431579c181d2aa22960e57539f0094415943fa3d25ec670af4`). Reach the portal through the remaining attackers.

## Crossing the Great Gate

Martin died after the stage 100 save in def06. A second route through def08 Great passed verify_bruma_gates.py but the player died approaching the portal even on easier retries. Replayed from def08 Third with the in-game slider at −100. Ran up to the portal before it finished opening. Jauffre died, Martin and Baurus survived to entry. Restored 0 inside. The gates check passed with def03 First, def04 Second, def08 Third, def10 Great and joined10.log (through Second, through Third, then def10). Door 02756E teleported the player to 045FA7 and stages 15 and 20 followed. Twelve introductory fire casts from script 06946E were deferred.

Resume at def10 Siege (`0864e3e85eebb7e01f76fc1757e306135f1ebe1cb4630c845480b244db21acd6`). Timer elapsed 15.679 seconds, then 16.177 at great01 Loaded. Investigate slow movement on the timed route and reach tower 09C258.

## Timed approach to World Breaker Guard

Ten of 22 great01/stacks2.txt samples on the main thread included currentDoorState. A directed reachability check now skips lock and ownership queries across disconnected regions. It retains the same-cell drop fallback. In the straight approach from def10 Siege to the first positive X sample, distance.py measured 46.8 units per second on great01 and 90.1 on great02. These are single observations on this machine. The earlier historical approach was still faster.

doorfocus passed 62 AI tests including the new directed graph test. doorall passed 2,500 engine, 3,375 component and 664 Python tests. verify_great_gate_entry.py passed on def10 Siege, great02 Loaded and Tower, with tower02.log concatenating both runs. Elapsed time advanced from 15.679 to 16.177 to 119.660 seconds.

Resume at great02 Tower (`866828d867c7d693d8c8ab604aedcdcc7ea0b00d38adbfaf65bf40525d894cdd`). Ride the lift and cross the first bridge.

## World Breaker high bridge

From great02 Tower, rode the lift from −511 to 481. The automatic approach to the upper door stalled against a wall. Shorter pathgrid steps worked. Killed the Dremora with the staff, healed and crossed the high bridge. The siege engine was visible below. Door activations 016667 and 046002 reached 045FAF then 016654. great03 High and Second retained stage 20 at 230.77 and 272.79 seconds elapsed.

Resume at great03 Second (`fe1f8598d713520d38f88697068b7fc2535a57c109f378cb34460eaaed4f58d6`). Descend to the north exit and cross the Smoke and Scorch.

## Lava on the lower road

Descending the second tower and approaching the cave from great03 Road led into lava. Health stayed 47.399 for over 20 seconds below the surface. Oblivion.esm (SHA-256 `a26e21ea8c3041f8737ffb3a266129dedb7f8a88590625ecfecd5eb7f66b4a70`) world 045F94 specifies 039D98, flagged damaging, with 50 in the last two bytes of its 102-byte DATA. Apply that rate per second at foot contact, reduced by Resist Water Damage, in the existing breath and health transaction. This is an approximation. No original damage-rate comparison or short DATA variant check.

lavafocus passed all four breath tests. lavaall passed 2,500 engine, 3,375 component and 664 Python tests. watercheck.py compared great03 Crossing (`3a8c92b4c16720ad771d5bcafa1b089b4ea87e2390a3b01e66b4d2e8ce561053`) with lava01 Hurt. At identical coordinates Z −73.895, 0.498 seconds elapsed and health dropped to 22.499. Staying in the lava caused death with no killer.

Resume from great03 Second. Cross the western bridge from the upper floor and seek a dry approach to the cave.

## The Smoke and Scorch

Reloaded great04 West after missing the lower exit. Stepped off the central lift at 470, took 016680 and dropped west off the broken span onto dry ground. great05 Edge and Smoke retained stage 20 at 360.58 and 407.67 seconds. Death callbacks 202–204 credit Bendu for 09C26B, 09C1F4 and 09C1F5. Door 017538 reached 0461F8 with 439 seconds left and 40.93 health.

Resume at great05 North (`1dcc9863990b43885e0308eb2b0d751450fd01134ffe2d8c311cb266d10fb183`). Heal and climb to the rampart switch.

## World Breaker

Rode the lift, killed the guards, activated 00B516 and saw 09C233 play forward. Crossed the rampart, killed one guard and passed the second. Died in the central pool. Loaded great05 WorldBreaker from the death prompt, skirted the east rim and killed 09C227. Compared live-1-22 and live-1-32 inventory. Gained one 09C225 key and staff charge dropped from 176 to 32. Left three broken cuirasses and spare leather greaves on the Keeper. Door 0179B6 reached 01659E with 187 seconds remaining.

Resume at great05 Vaults (`0914851aca44e7e92311a4358faeefa7dedb9af30f8dd9f742054e4893a8c939`). Cross the vaults and climb to the stone.

## Making time for the final climb

great05 Balcony had only 109 seconds for roughly 19,000 units of climbing. Countdown text repeated each frame but the clock advanced 78.46 seconds over the roughly 78 second vault crossing. Retried from great02 Tower. Unloaded broken armor and spare gear on the first guard, reaching 180/290. Dropped to the platform in the western tower after retrying from great06 West. great07 North and Switch were 110 and 123 seconds earlier. Drank a Weak Potion of Sorcery to heal in World Breaker. Killed the Keeper again. Verified one key and 608 staff charge at 587.58 seconds elapsed instead of 712.63.

Resume at great07 Vaults (`fb18dcc9dd3adf43e6a6bb072262d8482d833a9eb08760f3f1b8e3a253e21211`). Climb the citadel and Sigillum Sanguis.

## Victory at Bruma

Reached the upper balcony at 658.28 seconds and used 017165. great07 BeforeStone had 77 seconds left. Took 03844F. Taken caught stage 45 before the grant, Received captured one stone. The return script logged stages 48, 45 then 50. The crawler filled the view on landing. verify_great_gate_victory.py passed with great07 BeforeStone, Received, Won, win08 Loaded and the great07 log. verify_bruma_return_daedra.py also passed with those inputs excluding Received. All four gates collapsed, ten surviving attackers disabled and eleven casualties retained. Difficulty stayed at zero inside the gate.

Resume at great07 Won (`7a71edc42e278cc71971f6eb4a7a848e5594a7769f64fe7b45c015afc3e83156`). Bring the stone to Martin.
