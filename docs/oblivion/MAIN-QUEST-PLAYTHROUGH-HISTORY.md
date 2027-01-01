# Main quest playthrough history

Earlier evidence for the [main quest playthrough](MAIN-QUEST-PLAYTHROUGH.md). Paths are relative to `build/mq-dec16/`. Resume instructions below describe historical checkpoints.

## First ambush

`prison/full/course` began a new Imperial game with Oblivion.esm (SHA-256 in `hashes.txt`). The intro was skipped. The SDL course used additional movement and camera input at the shackles, recorded in `manual-input.log`. The group stalled at CharacterGen 22. Reloading its retained quicksave 12 (SHA-256 `aaf49940ac232a574a74bc1bc8572ab9fdd55735bcb8b789d4be8498af88f7ce`) reproduced the exhausted route on the original build in `control02`.

The route from the holding room through door 04f7a2 ends on a balcony. All four Travel packages permit falls. When no connected route exists, a resident can now take a usable interior door to a nearby platform with a clear descent toward the arrival area. The engine still moves the actor and runs the authored scripts. The first attempt (`drop01`) reached stage 24 but missed the other three approaches. Including the Travel radius horizontally let all four descend in `drop02`. Each used the door once, Renault died and the guards defeated the four attackers. The native run ended without errors, pending work or unsupported commands. Both F5 files matched their live snapshots. The full engine inventory passed 2,492 tests in `ai02/verification.json` on source fingerprint `48deee177c5881b88a4abe9f4ec1308af35c4513f3ecb2ad6feb5f386ee60941`.

**Open reload discrepancy.** The strict course audit failed on the reference count. Both original and patched processes produced byte-identical load snapshots (`live-3-2.json`), adding 6,516 references and changing 117 custom states, 55 enabled flags and two AI positions relative to the source. No quest or player difference was observed. Keep this separate from the routing result.

## Escape and delivery

The stage 26 save from `drop02` matched the fresh `tunnels` snapshot. Bendu continued through the Substructure, Natural Caverns, Subterrane and Sanctum on e458f710f6. The course used SDL and manual input, then a Lua player controller and keyboard/mouse input from `lower01` onward. This was a continuous character with restarts after deaths and navigation failures. The existing unattended regression and walking-route gates remain separate.

- `cave01` reached the second ambush and the Warrior birthsign menu. The constellation appeared without an explanation of its effects. After a death in the third ambush, `escort01` resumed from the earlier Escort save. Baurus caught up after the player entered the Sanctum. The Emperor handed over one 0250a0. Bendu chose the Warrior class and used Baurus’s key.
- `escort01` Shore save SHA-256 `ace417c2527c9e872eb7e3e0442aee656b53bb26c839664579e3a6368fc4f9ed` reached tutorial 01e723 stage 100 and delivery 01e724 stage 20. The player and all quests matched on fresh load in `shore01`. Full state differed by 567 added references and 359 pending lock projection flags. The earlier FirstGoblin reload differed by 25 of those flags and one AI last valid position.
- Bendu used world map fast travel to Weynon Priory and offered Jauffre the amulet directly. The BeforeJauffre and Delivered files show one amulet then zero, delivery 40 then 100, and Find the Heir 01e725 at 10 with Martin’s location heard. Fresh load in `heir01` matched all player and quest data, with 61 added references and 311 pending lock flag changes elsewhere. This dialogue path omitted 42. The historical walking verifier expects a different path and was not used as a pass. Both the shore and delivery sessions ended with zero errors, pending or unsupported events.

Find the Heir started from `shore01/user/saves/Bendu_Olo/Delivered.omwsave` (SHA-256 `b1934a398eb0c37df1ed2291d9eadbab1d0672418cb1075b3c540a7658b0f432`). See local `index.html`, `checkshore.py`, `verify_delivery.py` and the session logs.

## Kvatch and the Keeper

After Jauffre’s assistance and map travel to the camp, Bendu walked to the barricade. Savlian advanced Find the Heir to 40 and Breaking the Siege of Kvatch (0224d8) to 10. Bendu tracked the siege in the journal and entered the gate. Ilend died. After combat retries from this run’s trail saves, Bendu entered the Blood Feast, crossed the bridge, killed the Sigil Keeper and spoke to Menien (089938). In heir05, KeeperDefeated and KeeperKey record zero then one 093ef5, with siege journal stages 30 and 40 added. Save hashes and live captures checked locally. The session ended with zero errors and pending events. Four unsupported Cast calls came from SpiddalCloudPlantSCRIPT (022c88), leaving plant poison unverified.

Local verify_key.py passed against the fresh heir06 load. All player and quest data matched, with 152 pending lock flag differences and one AI position difference elsewhere. The key opened 085f69 on the return trip. After another combat death, Bendu resumed from heir06 Door033b67. The fallback is heir05 KeeperKey (SHA-256 `d3a4056c62c05b65b3bea81b0ba5b308bca67c3731996d31d70e8a46d1175669`).

## Gate closure

At the top of the Blood Feast, heir07 AtSigilStone (SHA-256 `ef3340616fe6348af947dbc4abc47bdce3b4809d002610e5bdee905cf04117ed`) retained siege 40 and fame 1. Activating 032d44 awarded 212 stones in 212 failing updates without closing the gate. The script awards fame and a stone before requesting player PMS for effectFireShield (185dfe). Its 224-byte DATA has zero flags and empty ICO2. The player renderer can skip this absent particle layer. The membrane remains unrendered. Particle-only validation and restore admission stay strict.

On the patched build, sigil01/verification.json passed all 2,493 engine tests (source fingerprint `42cf2df6703dafb12a3808dcd9800966815962f6883f7555a6aa5f25f9287356`). Reloading AtSigilStone preserved player and quests with 219 added references and 461 pending lock differences. Keyboard activation in sigil02 closed 01e8a3 once, returned Bendu outside Kvatch and ended with zero errors, pending or unsupported events. Local verify_gate.py checked the committed GateClosed and fresh siege01 GateReloaded saves for one 041fd5, fame 2, stage 50, gate destruction, script completion, released key and no replay. Ilend remained dead, so this does not certify the allied Ilend route. Player and quests matched the fresh load with 14 pending lock differences and two changed AI routes.

Resumed from sigil02 GateClosed (SHA-256 `c5c1dacdc5e81608f4bdd405100d0a7a8e496ff3ee666169a86f25b804ae9936`).

## Southern plaza

Savlian led the counterattack to stage 70. At siege01 WestRoof (`386e906261b78a9a55ab7b7af75d1ee14860a8fd93f8abb293918983329d479c`), five attackers had died but the sixth could never appear. Placement 07200e uses creature template 090ab7 for the script and factions while list 1896b1 selects NPC 092da5 through 088b48 at level one. The class match required for dynamic spawns was incorrectly imposed on placed references. Selection and save validation now distinguish them.

plaza01/verification.json passed 2,494 engine tests on fingerprint `dee7930ca4cc3334b352ffbbb3c45235ba7c8f4c57293747ee2a8efdf86536df`. The patched plaza02 load differed from WestRoof by 21 pending lock flags. The Sixth save then had one living 07200e and five dead attackers. Bendu climbed the west ramp and defeated the Dremora, advancing to 80 once. Zero errors, pending or unsupported events. Local verify_plaza.py checked all six deaths, stage persistence and no reselection or repeated event in plaza03 ClearReload. The Cleared and fresh load snapshots matched with references compared by key.

Resumed from plaza02 Cleared (`49b83007ecc362331f956eaefcc85cd181333748bf28b7cd873fd7bd68535764`).

## Martin and Cloud Ruler Temple

Savlian announced the plaza victory. Bendu recruited Martin in the chapel (01e8d7), then spoke to Savlian again to finish the siege. plaza03 SiegeWon matched the fresh martin01 load, including Martin following the player (01e8d8). The two left through the city gate and used map travel to Weynon Priory. Eronor’s warning completed Find the Heir. Jauffre survived the attack, reached the secret room and reported the amulet stolen. All three reached Cloud Ruler Temple by map travel.

- verify_cloud_ruler_arrival.py passed on Apron. Cyrus opened the gates and stages 35, 36, 40–45 ran with six OneHandCheer calls. The Reception save request waited on Martin’s dialogue, so the stage 45 checkpoint and instrumented formation audit are not claimed. The save shows stage 100, including the intervening stages. Siege stage 95 fired late but its completed stage remained 100.
- Bendu deferred Blades membership and asked Jauffre about the amulet. verify_path_of_dawn_briefing.py passed its save checks on martin01 Dawn and dawn01 DawnReload. Fresh load matched except for 494 pending lock flags. Both plaza03 and martin01 ended with zero errors, pending or unsupported events.

Resumed from martin01 Dawn (`5030926ce41feb0425e304a2b2dced006c8431a58a4e8ad2f2d32ee92fc434f7`). The Path of Dawn 01e727 is at 20. Find Baurus at Luther Broad’s in the Elven Gardens District. Local index.html has 45 scenes through the briefing.

## Baurus at Luther Broad’s

The briefing stripped five armor pieces from an already enabled Baurus (martin01 snapshots 17–18). His civilian clothes stayed unequipped through the fresh dawn01 load. Script removal of the last worn apparel now runs the same replacement check as enabling a living NPC.

outfit01/verification.json passed 2,495 tests including native removal coverage on fingerprint `f13fa3224319fd382b52d0509b576ee699277becac2dfea2dc276f51695f5b4a`. Replayed the briefing from martin01 Reception. The briefing save checks passed again. Local verify_outfit.py confirmed matching item counts, equipped sword, shirt, trousers, boots and bracers in outfit02 Dawn and dawn02 Inn. Fresh load differed by seven pending lock flags. Visually confirmed civilian clothing in the inn.

Resumed at dawn02 Inn (`72f29de3ecec59fe140e737572459da921492be4f37c855e141cb717b0a660c8`) for surveillance.

## The first three Commentaries

In dawn02, Bendu sat beside Baurus and agreed to follow the watcher. Activate while aiming at the stool left him seated. Looking at an empty wall and pressing Activate completed the exit animation. Baurus killed Astav in the basement and Bendu took Volume 1. Map travel led to Tar-Meena at the Arcane University and Phintias at First Edition. Gwinas completed the purchase, then gave Bendu Volume 3 and the Sponsor’s note after hearing about the assassination.

The surveillance, basement and Tar-Meena briefing save checks passed on Standing, Lead and Scholar respectively. The First Edition verifier passed with both the Sponsor save and dawn02/console.log, including the purchase dialogue and inventory transfer.

Resumed at dawn02 Sponsor (`691597710c01ae2a495fde1e44acb1624fd46197c312bb966dd6820e45d53a64`), MQ05 stage 72. Return to Baurus in the Elven Gardens for the sewer meeting.

## Elven Garden Sewers

Baurus met Bendu on the Market side of the gate. The stage 75 escort paused when Bendu got too far ahead and resumed when he returned. The sewer escort verifier passed on dawn02 Drain with sewer01 Following as the post-restart walking check. The restart differed by 455 pending lock flags. Baurus operated the wheel. A mudcrab killed Bendu near the passage door during performance investigation.

Eight of 22 sampled main-thread stacks in sewer01/profile.txt included the linear Charm lookup. Disposition now uses the saved-reference index and reuses winning disposition settings during one actor pass. disposition01/verification.json passed 2,496 tests on fingerprint `da48c117509fcd78e5ecff8d1c03fdff8d891df08bc79218597036fd4de4c792`.

Local measure.py replayed sewer01 Following (`2b17d5bf9b45b358f74f5b8d6646f9189d45967b9542295090fa68135c70f855`) with matching load snapshots. beforewheel took 26.3 seconds to reach the wheel and logged 205 ticks across a 25-second wait between saves. afterwheel took 22.5 seconds with 280 ticks but one rat survived. wheel02 took 18.0 seconds with 293 ticks. Both defense scores remained 81 on this matched replay. Local verify_wheel.py checked both rat deaths, Baurus’s survival and next package, wheel and gate animations, player health, inventory counts, equipment and quests. These are single-route timings with variable AI behavior.

Resumed from wheel02 Gate (`9328cbeea531229c60011e0e0b2ba2474c622f64cd901a551e4634207ee81b93`). Follow Baurus through the passage to the Lower Hall.

## The Sponsor

Bendu killed the mudcrab and followed Baurus through the Waterworks to the Lower Hall. After postponing once to heal, Bendu agreed to cover Baurus from the gallery. Raven exposed the ruse. Bendu descended the stairs and Baurus killed all three cultists. Bendu took the Sunken Sewers key and Volume 4 from Raven.

The Lower Hall verifier passed on wheel02 Hall and its route log. The Sponsor verifier passed with Gallery, Ambush, Fourth and the route log, including temporary gear during combat and its removal on death. The illustrated journal has 60 scenes through the fourth book.

Resumed from wheel02 Fourth (`aeb4d9d71bcf1e5d93d574f21506a22b6406230f8eedbeb590386fb56fa0e242`), MQ05 stage 90. Return to Tar-Meena for the cipher.

## Green Emperor Way

Bendu left through Fathis Ules’s basement and returned to the University. The cipher verifier passed with Hint, Cipher and the route log covering both 24-hour waits. The intermediate stage 92 check passed on HintTwo. At the palace an early activation left the quest at 93. After a ten-hour wait and the remaining minutes in real time, the map lit up. The noon verifier passed on Night, Glowing, Shrine and the route log. Reading it advanced 95 and 100 once, raised Fame to 5 and started Dagon Shrine. Local index.html includes both views of the inscription.

Resume at wheel02 Shrine (`fe3101409ce62ad6046dc2859702f052c42a46a3bf3ceda0245c8d6dc86ba7e0`). Travel via Cheydinhal to Lake Arrius, MQ06 stage 10.

## Lake Arrius and Harrow

Travelled via Cheydinhal, climbed to the lake and gave the password. The passage verifier passed with wheel02 BeforeLake, Password, Harrow and the journey and gate log. After surrendering the gear, Bendu passed through door 090871 first. Harrow waited indefinitely with the gear behind a locked return door. The greeting package had brought him through 022c69 in the opposite direction. Reloading wheel02 Missing on the old build in harrow01 reproduced the stall.

When the active route returns through the previous door pair, let the escort follow. The two-room regression failed in the original door suite and passed after the change, including waiting at the landing when the player is behind. All 2,497 engine tests passed in harrowfix01. On the same Missing save Harrow crossed and the transfer check passed in harrow02 Recovered. Replaying from before surrender in harrow03, Bendu again crossed both doors first. Harrow followed after 18 and 48 seconds respectively. The escort verifier passed with wheel02 Harrow, harrow03 Initiate, Escort and console.log.

Resume at harrow03 Escort (`3e97ebfcfadedc9bc7617364e0eb3caedf709f27da94313030b7dcd93c08b168`) in the shrine at stage 40. Follow Harrow to the sermon.

## Dagon Shrine escape

The ceremony verifier passed for harrow03 Altar and Flee with the sermon, portal and release log. Early releases left Jeelius vulnerable at the closed upper gate. Bendu died twice during the attempts and Jeelius died on two other attempts. Replayed from Altar in rescue04. Defeated Ruma and Harrow, retrieved the equipment and let the congregation flee before releasing Jeelius and taking the book. The ceremony save checks passed on harrow03 Altar and rescue04 Released. BackAltar is already past the stage 50 decision and fails that precondition.

Bendu fought through the living quarters and turned the handle. The standard escape check rejected Daylight because it requires Jeelius at the lake. The local longescape.py checked his survival, AI door history, the stage 70 journal, one taken book, the key flag, the wall and both event sequences. In Quarters, Rested and Bunks (live snapshots 16, 24, 82), Jeelius had passed 022c36, 022dce and 01e900 respectively. His reference still pointed into the cave in Bunks while his AI was already outside. In Rear and Daylight (154, 155) both placed him alive in 0153b8 after door 02c3fb.

Resume at rescue04 Daylight (`e1a0f9185b57b87de0a0084dbbf6996d63c136d656b9ac2cc36516e5f0353352`). Return the book to Martin at Cloud Ruler Temple.

## Return to Martin

Fast travelled from Lake Arrius, spoke to Jauffre on the steps and found Martin reading in the Great Hall. The local great_hall.py copy of verify_martin_xarxes.py uses cell 0313ae and omits the east wing door event. It passed with rescue04 GreatHall, Delivered and console.log. The single book and its inventory script were retired, the desk copy appeared and Fame rose once to six. Jeelius survived. Dagon Shrine completed and Spies started.

Resume at rescue04 Delivered (`e32fbd982f12c6ae75ed7949f57dcd1a84404d04cbc8d1458fc280ba53c441d2`). Ask Jauffre about Spies, MQ07 stage 10.

## Spies at dusk

Jauffre briefed Bendu in the Great Hall and Steffan was on the ramparts. The standard briefing verifier hit a missing reference for Jearl before the orders. The master ACHR flags were 0xc00 (initially disabled). In Delivered she had no saved override, package or selection. Local brief.py checked that case and the usual subsequent activation, stage, dialogue and journal checks on rescue04 Delivered, Orders, Lead and spies01 Resumed. The enabled override persisted.

Followed the switchbacks down to Hestra, waited three hours and accepted the stone's offer. Jearl attacked at sunset and Saveri after dark. The unmodified runestone verifier passed on spies01 Armed and Encounter, spies02 Resave and Expired. Both deaths counted once, both keys were recovered and the bounty was zero. Reload retained 3.08 seconds of the 6.27 seconds left on the boon after play resumed. The original equipment returned on expiry.

Resume at spies02 Expired (`ba9693dac0d4cb1bed5fcca9681f02b88b94e17af0bb14d4be73398e88062325`). Seek Burd's authorization in Bruma, MQ07 stage 45.

## Search and report

Burd moved from the barracks into Castle Bruma's Great Hall before contact. The search of Jearl’s basement left zero bounty and a single copy of her orders. Fast travelled from outside her house to Cloud Ruler, waited until morning and reported in the Great Hall. Martin was seated at his desk. His briefing completed Spies, raised Fame to seven and began Blood of the Daedra. Read Modern Heretics and left it on the desk.

Local hall_orders.py, hall_report.py and hall_lead.py adjusted the historical room and route checks to the two Great Halls and fast travel. They passed with spies02 Expired, Authorized, Evidence, spies03 Proof, Report, spies04 Reported, Briefed, ShrineLead and azura01 LeadReload. The report used spies03/console.log and the briefing used the consecutive spies03 and spies04 logs. Reload checks used the same private driver.

Resume at spies04 ShrineLead (`02d7a9ae5eaa137ed34cee2e3ee9d67d7ca51ed5916d2fc7ae2953fc4f083abb`). Obtain glow dust and level up in Bruma before visiting Azura.

## The offering from Bruma

Waited overnight for Jeanne, joined the Mages Guild and took the single glow dust sample from the basement. One hour in a guild bed advanced Bendu to level two (Strength 58, Endurance 60, Speed 45). The unmodified verify_azura_glow_dust.py --level-up passed on azura01 LeadReload, Offering, azura02 Loaded and the azura01 log, including unchanged crime state, key, charter, membership and removal of the placed sample.

Resume at azura01 Offering (`5fee05cc8738eb4d293adcd3d77b328081386f5bdbe495adf936897148ec1677`). Follow the trail north from Lake Arrius to Azura.

## Azura at dawn

Travelled from Bruma to Lake Arrius, climbed to the shrine, used Voice of the Emperor after Mels refused and offered one glow dust at dawn. Selected Azura in the journal. Local mountain.py checked the level-two arrival and briefing, discovery count and well animation (azura02 Arrival, Briefed and log). No level-one refusal on this route.

The joined offering verifier initially rejected the journey from Offering because progress changed from 4 to 5 between Ridge and HighRoad. Athletics rose from 34 to 35, the sole base change from Loaded to Arrival, with crime unchanged. The unmodified verifier passed from Arrival through Dawn, Accepted and azura03 AtShrine with the azura02 log, including all four lines, restored controls, tracking and mine access.

Resume at azura02 Accepted (`ad12176ecb1fd4f2a41e9965cc442cc96cb57d136548bc5096c68ca88a8cbcd9`). Follow the marker to Gutted Mine.

## Gutted Mine

Three deaths counted in the front workings. The pull rope opened the passage. The Orc pursued Bendu upstairs and killed him on the first attempt. Reloaded azura03 Deep, switched to a leather cuirass, iron boots and steel claymore and survived with two healing potions. The last Brethren initially greeted Bendu without offering topics. Defeating her advanced Azura to 30. Rested and walked out to the interior door.

The unmodified verify_gutted_mine.py passed on azura02 Accepted, azura04 Cleared and azura05 MineReload. Five unique deaths, the return journal, lamp flags, full health and unchanged crime persisted.

Resume at azura04 Cleared (`d402be274a701443f184bb790a40e84d4b4605e25d03dff607df520f0f548ff7`). Claim the Star at the shrine.

## The Star

Walked back after the encounter outside the mine. Azura granted one Star at sunset. Fame reached eight and the objective switched to Martin. The working-tree verify_azuras_star.py --joined (pre-existing local edits) passed on azura04 Cleared, azura05 Star, azura06 StarReload and the azura05 road and reward log. Both journals, memorial, crime state, Mels and the artifact survived reload.

Resume at azura05 Star (`502e2efcde316b0515ae43bb574693d8ba5ddb0c8c6b5acff1d3cf621ece6c98`). Give the Star to Martin at Cloud Ruler.

## Blood of the Daedra complete

Fast travelled to Cloud Ruler Temple, walked to the Great Hall and gave Martin the Star. Asked what else he needed. The unmodified verify_martin_artifact.py passed with azura05 Star, azura06 BeforeMartin, Delivered, burd01 Reload and the azura06 log. The single removal, ritual journal, disabled wisps and Bruma Gate stage 10 persisted.

Resume at azura06 Delivered (`1039f4496af2cd8d84bfae75cd82715f7926a9c430369cfc370dc4f4528055d5`). Find Jauffre, brief Burd and close the Bruma gate.

## The Bruma guard

Jauffre entered the Great Hall to deliver his orders. Walked down to Bruma, asked Burd to hold, stepped past the barricades into the storm and saved. After restart Burd offered both choices again. Local muster.py substituted the Bruma driver prefix and nearby downhill waypoints (13660, 160201 and 28672, 153039) for the historical Arrius route. It passed on azura06 Delivered, burd01 Assigned and Muster, burd02 Waiting and both burd logs, including the gate script and guard detail checks.

Resume at burd01 Muster (`1090523612a5c96c295f1df4e72706753102b4a3ea1563a7ad77bbdf3539ac3c`). Accept Burd’s offer and follow the detail.

## Inside the Bruma gate

Saved on Burd’s second line. Lost one advancing guard in burd02 and another in a separate retry. In burd04 the scamps surrounded Bendu. Reloaded the speech and intercepted them on the road in burd05. Burd, a guard and Bendu killed one apiece. Rested and entered after the guards. All three shared the arrival point initially, then spread out on the first stretch of road and stayed apart on reload.

The standard entry verifier passed all save checks but expected a crossing in the abandoned first attempt. Local party.py checked burd02 through the six lines, replies and spawn, and burd05 from line three through the replies, spawn, gate and stage 35. Saves were burd01 Muster, burd02 Speech, burd05 Party and burd06 Returned. All six NPCs remained alive, three on each side.

Resume at burd05 Party (`4e81271a4b5f9e4eecb902c29589bf6118445c61455ef01faa4b43c9f2919507`). Cross the broken bridge and reach the Fury Spike.

## Fury Spike

Retried after guard losses at the bridge. Waiting restored the escorts’ health. Followed them down to the scamp below the bridge, then crossed to the ridge. Seven deferred Spiddal plant casts in burd10, the same gap as Kvatch. A turret projectile saved in flight hit terrain after restart. That branch lost guards. Resumed from burd10 Turret before the shot and kept all three alive on the climb into the tower.

The standard verify_bruma_gate_tower.py passed on burd05 Party, burd10 Turn and Flight, burd11 log, burd12 Tower and burd13 TowerReload. The projectile test was a separate branch. All four bridge enemies died, the rear guard stayed behind and three companions entered the tower at distinct positions.

Resume at burd12 Tower (`33821b25874a5b2999e33bda38390cb4c6a937959bf28fc551443c9c22afd315`). Clear the lower chamber and take the north door into the Rending Halls.

## Rending Halls entrance

Burd killed both lower-floor Dremora. All three companions defended Bendu against the second. Used the north door and rested before the ramp. The standard verify_bruma_rending_halls.py passed on burd12 Tower, the burd13 log, burd13 Ramp and burd14 Ramped. The party stayed together and distinct.

Resume at burd13 Ramp (`88a98af0eb3120a913b55d3aca55223491321afa39611c569dd26e8c2601d089`). Take the curved ramps and blade corridor to the Fury Spike balcony.

## Fury Spike balcony

The blade hit Bendu for 27 damage and Burd for 35. Burd killed the scamp and both guards survived. The standard verify_bruma_hall_ascent.py passed on burd13 Ramp, both legs in the burd14 log, BeforeBlade, Swing, UpperExit, Balcony and burd15 Loaded. The gallery includes the party on the balcony.

Resume at burd14 Balcony (`b5f0c78a394aa872a2999d8c9b2fc029dc04eec4d70b9962eb0a86efa2639ab7`). Climb to the Corridors of Dark Salvation.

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

## H1 stage-22 cold-load comparison

The historical `build/mq-dec16/control02` and `drop02` artifacts
were unavailable. The fallback was Aya's receipt-verified autosave
`milestone-g-new-continue-01/course/retained-saves/3-0011-Autosave.omwsave`
(`511aa80da6d7`), earned at the same CharacterGen stage 22 as the
older control. The saved snapshot matched its parsed native save.

Two fresh processes on candidate `3024206cb56d` loaded that same
save with the installed base data and the recording's −82 difficulty.
Both exited cleanly and produced byte-identical initial snapshots
(`ca19202b64c3`). Player, quests, scripts, actor AI and game clock
matched the source. All 43,628 reference identities survived.

The save and both loads differed in 87 reference rows. Thirty-three
doors consumed their deferred lock projection marker. All other
fields of those doors, including lock state and level, matched.
The other 54 differences were enabled flags. The first was 008B65,
which became enabled along with its installed enable parent 020096.
An independent scan of the installed master resolved the entire
parent chain and inversion flag for all 54 and matched both loads.
The original 6,516-reference difference is still unverified.

See `h1-prison-cold-02`, `h1-prison-cold-02.log` and
`h1-prison-enable-parent.jsonl` under `build/evidence/b-01b1e0a2d8`.
The first harness attempt stopped before launching the games because
the scenario runner registers a main-thread signal handler.
