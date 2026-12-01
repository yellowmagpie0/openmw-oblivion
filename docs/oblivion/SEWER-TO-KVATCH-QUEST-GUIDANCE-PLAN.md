# Main quest guidance from the sewers to Kvatch

Build a general TES4 quest tracker as a bounded M18 delivery for the existing OpenMW interface. It reads winning quest records, live quest state and world connections to put a current objective, bearing and pin on the existing HUD and map. Use the sewer-to-Weynon-to-Kvatch route as the first end-to-end acceptance course. The first checkpoint ends at the working entrance to the first Oblivion Gate. The follow-through reaches the Chapel of Akatosh once the gate course works with ordinary input. [Compatibility roadmap](../OBLIVION-COMPATIBILITY-ROADMAP.md) · [Kvatch gameplay handoff](KVATCH-HANDOFF.md)

The joined main-quest run has cleared Gutted Mine. Continue from the [cold mine checkpoint](#joined-gutted-mine), return to Azura’s Shrine on foot and collect the Star. The [automatic tracking issue](#joined-kvatch-tower-approach) remains open.

## Joined Amulet delivery

The player walked from the [earned post-sewer save](QUEST-ITEM-AMULET-HANDOFF.md) to Weynon Priory along the authored pathgrid. A highwayman stopped the player near the Great Forest. The player answered him in dialogue and ran on. Arrival recorded Deliver the Amulet stage 40. The player entered Weynon House through door `02461D`, saved there and restarted.

Prior Maborel directed the player upstairs. Jauffre took the Amulet and identified Martin in the Chapel of Akatosh. Deliver the Amulet finished at stage 100 and Find the Heir began at stage 10. The completion script requested stage 25 during its result. The save retains that completed stage and the final stage-100 journal. A fresh process preserved both quests and the Amulet's removal. Its checkpoint is `AmuletDeliveryReloaded.omwsave` in `weynon-amulet-cold-38/user/saves/Bendu_Olo`. Continue toward the Kvatch camp from that character. The runtime executable SHA-256 was `ced49eb97bbcb3267c67f293f262b79270aa3134b85a7c7ee995a88f4c2e9c90`.

Run the verifier from the repository root. It checks the saved quest and inventory states, original dialogue and the three process transitions by file hash.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
a="$r/main-quest-shore-walk-38"
b="$r/weynon-house-cold-38"
c="$r/weynon-amulet-cold-38"
orig=build/oblivion-compat/quest-items/normal-earned-amulet-owned-cold-drop-01/userdata/saves/Bendu_Olo/Quicksave.omwsave
python3 scripts/verify_weynon_amulet_handoff.py "$orig" \
    "$a/$s/WeynonHouseBeforeAmulet.omwsave" "$b/$s/AmuletDelivered.omwsave" "$c/$s/AmuletDeliveryReloaded.omwsave" \
    "$a/events.jsonl" "$b/events.jsonl" "$c/events.jsonl" "$a/console.log" "$b/console.log"
```

## Joined first Oblivion Gate

The same character left Weynon with Jauffre's supplies and walked to Kvatch. Hirtel described the attack below the camp. Several attempts ended in combat deaths during the journey. On the successful approach, the player resumed from `WeynonToKvatch385`, passed through the encampment and reached Savlian's barricade alive. The earlier attempt that spoke to Tavia reached Find the Heir stage 30. The successful route went directly from the camp to Savlian.

At the barricade, Savlian's Ambush package opened greeting `024853` with two choices. The player's queued activation reached the same dialogue while it was open and replaced those choices with greeting `17C45E`. Both call stacks were captured from the earned `WeynonCourseAtKvatchBarricade` save in `weynon-savlian-baseline-38/talk-backtrace.log`. The [original UI observation](KVATCH-TOPIC-LEARNING-ORACLE.json) shows both choices and the dialogue that teaches **Help**. The native talk action now preserves the already open conversation.

The rebuilt game replayed the same approach from the barricade save. The player chose **What will you do now?**, asked about Martin, offered help and agreed to enter the gate. Find the Heir reached stage 40 and Breaking the Siege of Kvatch reached stage 10. The player walked to the original gate `01E8A3`, activated it and arrived in Oblivion. Resume inside the gate from `weynon-gate-cold-38/user/saves/Bendu_Olo/JoinedKvatchGateReloaded.omwsave`. The game executable SHA-256 was `1fd573c7e957c60d480eedb58ecf7502ef7126189811f4bd2621d1ab4a2ad49c`. All 2,375 engine tests passed with an exact inventory match. The receipt is `build/bruma-integration/weynon-dialogue-checks-retry-38/verification.json`.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
road="$r/weynon-amulet-cold-38"
b="$r/weynon-savlian-baseline-38"
fixed="$r/weynon-savlian-fixed-38"
cold="$r/weynon-gate-cold-38"
python3 scripts/verify_joined_kvatch_entry.py "$road/$s/WeynonDepartedForKvatch.omwsave" \
    "$road/$s/WeynonCourseAtKvatchBarricade.omwsave" "$fixed/$s/JoinedKvatchGateApproach.omwsave" \
    "$fixed/$s/JoinedKvatchGateEntered.omwsave" "$cold/$s/JoinedKvatchGateReloaded.omwsave" \
    "$road/events.jsonl" "$fixed/events.jsonl" "$cold/events.jsonl" \
    "$road/console.log" "$b/console.log" "$fixed/console.log"
```

## Joined Kvatch tower approach

The player accepted Ilend's help at the first bridge and reached Breaking the Siege stage 25. Ilend survived three fights in the replay. The last save with him alive is `weynon-ilend-rescue-39/user/saves/Bendu_Olo/JoinedKvatchThirdScamp.omwsave`. In the continuation from that save, a player swing killed Ilend during the next fight. The player defeated the scamp and continued. A later replay from the Wastes trail used difficulty −50 after a combat death. The player entered the Blood Feast and retried the Rending Halls from the entrance after a scamp killed the player. Opening the inner door, fighting that scamp and crossing the room in that order cleared the route. The same character continued through the upper hall and defeated the Dremora before crossing to Reapers Sprawl.

Automatic guidance inside the plane displayed Haskill while Breaking the Siege was active. The bridge save has A Door in Niben Bay (`0133BF`) running at stage 10 with no captured journal entry. Its authored priority is 60, above the siege's 50. Selecting **Track quest** on Breaking the Siege in the journal displayed the Reapers Sprawl destination. `weynon-gate-cold-38/JoinedKvatchFirstDescent.jpg` and `JoinedSiegeTracked.jpg` record the automatic marker and journal selection. [Earlier tower and follower evidence](KVATCH-HANDOFF.md)

The Dremora Sigil Keeper gave his forced greeting in Reapers Sprawl and the player defeated him. Activating Menien in his cage ran greeting `089938` and advanced the siege to stage 30. Taking the key from the Keeper ran inventory script `1896B8` and advanced the siege to stage 40. The restart preserved the key, its script owner and both stage 40 journal entries. The transfer and stage advance each occurred once. [Earlier key ownership contract](KVATCH-SIGIL-KEY-ONADD-CONTRACT.json)

The joined saves are under `build/bruma-integration/replay`. `weynon-wastes-retry-39/user/saves/Bendu_Olo` holds `JoinedKvatchKeeperBeforeLoot.omwsave` and `JoinedKvatchKeeperKey.omwsave`. The ascent starts from `weynon-keeper-key-cold-39/user/saves/Bendu_Olo/JoinedKvatchKeeperKeyReloaded.omwsave`. The audit is `joined-kvatch-key-audit-39.json` in the same replay root. Find the Heir remains at stage 40.

## Joined first gate closure

From the reloaded key save, the player crossed back from Reapers Sprawl, opened the keyed door `085F69` and ascended through the upper Blood Feast into Sigillum Sanguis. The player defeated both guardians and activated the Sigil Stone `032D44`. The authored script removed the stone, granted one Sigil Stone `042090`, closed gate `01E8A3` and returned the player to Kvatch. The gate collapsed and the siege reached stage 50. The successful ascent and return used difficulty −50 and continued the save in which Ilend died.

The approach and return saves are `JoinedKvatchAtSigilStone.omwsave` and `JoinedKvatchGateClosed.omwsave` under `weynon-keeper-key-cold-39/user/saves/Bendu_Olo` in the replay root. A fresh process preserved stage 50, the destroyed gate, the Sigil Stone and the one-point Fame increase without re-running the reward. Resume from `weynon-gate-closed-cold-39/user/saves/Bendu_Olo/JoinedKvatchGateClosedReloaded.omwsave`. The audit is `joined-kvatch-closure-audit-39.json` in the replay root. Report to Savlian, join the counterattack and reach Martin in the chapel. [Earlier gate closure course](KVATCH-HANDOFF.md)

## Joined counterattack

Savlian acknowledged the gate closure and the player accepted his counterattack. His march finished at stage 65. The player entered the city through `0147DB` and Savlian's greeting `028003` started the six-attacker plaza fight at stage 70.

The guards defeated three attackers and the player defeated three. The final Dremora Churl `07200E` stayed on the upper floor through reload and city re-entry. A Flare cast from street level hit the building. The player followed the ramp between nodes 60 and 59 of the authored pathgrid `071FEB`, reached the upper floor and defeated the Dremora with Flare. This advanced the siege to stage 80. The plaza saves and trace are in `weynon-gate-closed-cold-39`. `JoinedKvatchFifthAttacker` reproduces the upper-floor encounter and `JoinedKvatchPlazaCleared` records the victory.

## Joined Martin recruitment

Savlian declared the chapel safe at stage 90. The player entered through `07214E` and explained Martin's parentage. Reply `01E8D7` recruited Martin, advanced Find the Heir through 50 to 60 and opened Weynon Priory at stage 5. The earned checkpoint is `weynon-gate-closed-cold-39/user/saves/Bendu_Olo/JoinedKvatchMartinRecruited.omwsave` under the replay root. The six plaza deaths and their attribution are in `joined-kvatch-plaza-audit-39.json`.

Saving during the civilian evacuation failed both in the live course and after restart. The debugger in `weynon-martin-recruited-cold-39/companion-cycle-gdb.log` identified Tierra `0091A2` and Oleta `090AB4`. Tierra's escort package `024AF6` targets Oleta and Oleta's follow package `024AC1` targets Tierra. The authored escort owns the destination to camp. Capturing both package targets as follower edges created a cycle. The fixed capture stores the escort target and destination in Tierra's actor state and records Oleta's follow edge in the companion graph.

The rebuilt game loaded the earned recruitment save, saved during the active evacuation and resaved in a second fresh process. Both saves preserve Tierra's destination and Oleta and Martin's follow targets. All 2,376 engine tests passed with an exact inventory match. The build receipt is `build/bruma-integration/weynon-escort-save-checks-39/verification.json`. The runtime audit is `weynon-escort-save-audit-39.json` in the replay root, using game SHA-256 `6898ca51e4e9d12dc9c097f4aad6ae383cc1e4fe89b172605f8837c43d715697`.

The evacuation replay starts from `weynon-escort-save-cold-39/user/saves/Bendu_Olo/JoinedKvatchEvacuationSavedReloaded.omwsave`.

## Joined return to Weynon Priory

The civilians crossed the chapel and city doors. Martin switched to the player follow package `01E8D8` and joined the player on the walk down to camp. Tierra's escort package finished during a one-hour wait at camp and its completion script advanced the siege to stage 95. The player used the world map to travel with Martin to Weynon Priory. The attack began at stage 7. `joined-weynon-travel-audit-39.json` records the camp and arrival saves, Martin's follow state and the elapsed journey.

The player fought the two exterior attackers who blocked the route and entered the chapel through `01DE21`. The player defeated both chapel attackers while Martin and Jauffre survived. Find the Heir reached 100. The save audit caught an initial input-helper activation of Jauffre across cells after he had moved to Weynon House. The accepted replay loaded `JoinedWeynonChapelDefended`, walked to Weynon House and used the activation key on Jauffre upstairs. The crosshair activation trace and his greeting and reply `01EE25` and `01EE2B` confirm the in-person handoff to Weynon Priory stage 20. Resume from `weynon-reunion-local-39/user/saves/Bendu_Olo/JoinedWeynonHouseReunion.omwsave`. [Weynon House gameplay handoff](WEYNON-HOUSE-HANDOFF.md)

The player walked through the cabinet opening and activated the empty chest, advancing Weynon Priory to 25. Back upstairs, the player spoke to Jauffre in person and took the Cloud Ruler Temple lead at 30. The temple marker was revealed and Martin began following with package `064C4B`. In both `JoinedWeynonCloudRulerLead.omwsave` in `weynon-reunion-local-39` and the resave `JoinedWeynonCloudRulerLeadReloaded.omwsave` in `weynon-house-local-cold-39`, Jauffre still retained the completed `JauffreWeynonPrioryUnlockChest` Find override `05D2CE` from the Amulet delivery. The next acceptance point is switching Jauffre to follow Martin before leaving for the temple.

Package selection now releases a completed scripted Find override. Loading the original stage-30 save selected Jauffre's authored Accompany package `01EE32` targeting Martin. A separate game process preserved both companion packages, stage 30, the empty chest and the revealed temple marker without executing the stage-30 result again. All 2,377 engine tests passed, including the scripted Find regression in high and low AI processing. The local receipt is `build/bruma-integration/weynon-find-override-checks-39/verification.json` and the gameplay audit is `build/bruma-integration/replay/weynon-find-override-audit-39.json`. The runtime executable SHA-256 was `57e3cd338b023411e744fea98c0bfb4507771751a3b236fdda4db682edb5f41c`.

### Joined Cloud Ruler Temple arrival

The player walked downstairs and opened the Weynon House exit `0260E5` with the activation key. Martin and Jauffre followed through the same door under their authored packages. The world map took all three to Cloud Ruler Temple in 12.05 in-game hours, and the landing save recorded distinct positions for the three travellers. The player walked up from the marker. Weynon Priory reached 35 and unlocked the main gate, Great Hall and both wings. Martin and Jauffre were 790 and 1,114 units from the main gate in the initial save. A fresh process preserved stage 35, the four unlocks and both living companions without running the stage result again. The local audit is `build/bruma-integration/replay/joined-cloud-ruler-gates-audit-39.json`. Resume the courtyard reception from `joined-cloud-ruler-gates-cold-39/user/saves/Bendu_Olo/JoinedCloudRulerGateApronReloaded.omwsave`. [Cloud Ruler Temple arrival handoff](CLOUD-RULER-GATES-HANDOFF.md)

### Joined Cloud Ruler Temple reception

Cyrus and Jauffre exchanged their voiced greetings, then the player walked through the gate and up the stairs. At stage 40, Jauffre oscillated before a waypoint at the open gate in both the joined replay and a separate process. His Travel package `037CEC` has to finish at the top of the steps for his script to set stage 41. Cycling the door left him at the same waypoint. Resident Travel packages now use the existing obstacle steering when following a navmesh route. Loading the stalled save, Jauffre stepped around the obstruction and reached his marker without player help. The full replay from stage 35 verified the gate exchange, player climb, two occupied ranks, six concurrent salutes, five answering voices, facing and dismissal.

The stage-45 checkpoint and a fresh resave retain both companions in the courtyard. Continue with Martin's greeting from `joined-cloud-ruler-reception-cold-39/user/saves/Bendu_Olo/JoinedCloudRulerReceptionReloaded.omwsave`. All 2,377 engine tests passed. The local receipt is `build/bruma-integration/joined-cloud-ruler-steering-checks-39/verification.json` and the replay audit is `build/bruma-integration/replay/joined-cloud-ruler-reception-audit-39.json`. The runtime executable SHA-256 was `3db8dc7eaebb038bbe7d07a3941a2f0eca8a1e2a1bc3a83346f8afd2d7c7943e`. [Cloud Ruler Temple reception handoff](CLOUD-RULER-RECEPTION-HANDOFF.md)

### Joined Path of Dawn briefing

Martin's conversation completed Weynon Priory and started The Path of Dawn. The player walked across the courtyard and activated Jauffre with the keyboard. The player declined immediate Blades membership and asked him about the Amulet of Kings. His three voiced responses advanced The Path of Dawn to 20 and directed the player to Baurus at Luther Broad's Boarding House. The original result placed Baurus by his meeting marker and enabled Astav. A fresh process preserved the journal entry, Martin's Emperor faction rank, Baurus's AI placement and the actor state changes without replaying the quest result. The local audit is `build/bruma-integration/replay/joined-path-of-dawn-briefing-audit-39.json`. Continue to the Imperial City from `joined-path-of-dawn-briefing-cold-39/user/saves/Bendu_Olo/JoinedPathOfDawnBriefingReloaded.omwsave`. [Path of Dawn briefing handoff](PATH-OF-DAWN-BRIEFING-HANDOFF.md)

### Joined warning at Luther Broad's

The player tracked The Path of Dawn in the journal, fast-travelled to the Elven Gardens District and followed the HUD bearing to the boarding-house front door. Baurus and Astav occupied their authored seats before the player used the adjacent stool. Baurus's warning and the third reply played with their matching voices and lip animation. The player stood after agreeing to follow Astav. The Path of Dawn reached 30 and the journal retained the stage-25 instruction. A fresh process preserved the standing player upstairs, both actors in the basement, Astav's follow package and his copy of the Commentaries. The local audit is `build/bruma-integration/replay/joined-baurus-warning-audit-39.json`. Follow them from `joined-baurus-warning-cold-39/user/saves/Bendu_Olo/JoinedBaurusWarningReloaded.omwsave`. [Luther Broad's surveillance handoff](LUTHER-BROADS-SURVEILLANCE-HANDOFF.md)

### Joined basement ambush and Tar-Meena lead

The player followed Astav through the basement door. The stage-31 save shows all three bound items equipped during the ambush. Baurus killed Astav and told the player to search the body. The player took the first Commentaries volume and spoke to Baurus again in person. His final three-part reply advanced The Path of Dawn to 36 and directed the player to Tar-Meena. The save verifier confirmed the book transfer, bound equipment cleanup, Baurus's survival and the sequence of journal entries. A fresh process preserved those results. The local audit is `build/bruma-integration/replay/joined-baurus-basement-audit-39.json`. Leave for the Arcane University from `joined-baurus-basement-cold-39/user/saves/Bendu_Olo/JoinedBaurusTarMeenaLeadReloaded.omwsave`. [Luther Broad's basement handoff](LUTHER-BROADS-BASEMENT-HANDOFF.md)

### Joined Tar-Meena briefing

The player left through both boarding-house doors, travelled by map to the Arcane University and walked up to the Arch-Mage's Lobby. Tar-Meena was seated on her authored bench. Her conversation finished at The Path of Dawn stage 40. The player held one copy each of Volumes 1 and 2, and the stage result added a single Volume 3 to the First Edition chest in the Market District. Both stage-40 journal entries and the two inventories survived a fresh load without repeating the grants. The local audit is `build/bruma-integration/replay/joined-tar-meena-briefing-audit-39.json`. Continue to First Edition from `joined-tar-meena-briefing-cold-39/user/saves/Bendu_Olo/JoinedTarMeenaFirstEditionLeadReloaded.omwsave`. [Tar-Meena briefing handoff](ARCANE-UNIVERSITY-TAR-MEENA-HANDOFF.md)

### Joined First Edition and Sponsor's note

The player travelled to the Market District, walked to First Edition and asked Phintias about Volumes 3 and 4 and Gwinas. Stage 50 moved Gwinas to his street marker while his previous two-second cooldown for the shop door was still active. The route search excluded that door and the Find package stalled. The debugger trace `build/bruma-integration/replay/joined-gwinas-route-attempt-39.log` captured the cooldown in the first update after placement. Scripted placement now clears the cooldown and retains the last crossing for reference. The regression extends the native placement test. All 2,377 engine tests passed in `build/bruma-integration/joined-gwinas-door-cooldown-checks-39/verification.json`.

The clean replay from Tar-Meena's checkpoint verified Gwinas's route through the shop door, all three voiced lines at the counter and a single package completion that transferred Volume 3 from the chest to him. The player received the book and the Sponsor's note peacefully. A fresh load kept the stage-72 journal, three volumes, one note and Baurus's placement in the Elven Gardens District. The local audit is `build/bruma-integration/replay/joined-first-edition-audit-39.json`. The runtime executable SHA-256 was `354768106ced498f73c77ef4cf455348c6575a12d6bc6bc041e5edefcb0e7535`. Continue from `joined-first-edition-cold-39/user/saves/Bendu_Olo/JoinedFirstEditionSponsorNoteReloaded.omwsave`. [First Edition handoff](FIRST-EDITION-HANDOFF.md)

### Joined Baurus escort into the Elven Garden Sewers

The player used First Edition's permitted exit, walked through the Market District gate and told Baurus about the Sponsor's meeting. His voiced briefing advanced The Path of Dawn to stage 75. The player returned within escort range after getting ahead of Baurus in the street. Baurus led the rest of the way and crossed grate `022cea`. Two saves taken while the player was still outside show him waiting in place on the far side as game time advanced. The player used the same grate and followed him down the stairs.

A fresh process retained the stage-75 journal, all three Commentaries, the Sponsor's note and the active escort. Both actors continued down the passage after the player moved. The local audit is `build/bruma-integration/replay/joined-baurus-sewer-entry-audit-39.json`. Continue to the wheel from `joined-baurus-sewer-entry-cold-39/user/saves/Bendu_Olo/JoinedBaurusSewerEscortResumed.omwsave` under the replay directory. [Elven Garden sewer escort](ELVEN-GARDEN-SEWER-ESCORT.md) · [Lower Hall route](BAURUS-LOWER-HALL.md)

### Joined Lower Hall briefing

Baurus operated the sewer wheel and raised its linked gate. An early attempt ended when two enemies reached the player beyond the next gate. On the replay the player stayed within escort range, used Heal Minor Wounds and defeated a goblin blocking a Waterworks walkway. The player used load doors `06af16` and `06af26` with the normal activation key, and Baurus reached the Lower Hall rendezvous alive. The Path of Dawn reached stage 76 and his voiced briefing offered all three replies. The player chose **I'm not ready yet** to keep both meeting roles available at the checkpoint.

A fresh process preserved the wheel and gate in their final poses, both living actors at the rendezvous, the three Commentaries and the Sponsor's note. Activating Baurus reopened the three replies. The local audit is `build/bruma-integration/replay/joined-baurus-lower-hall-audit-39.json`. Continue with the Sponsor meeting from `joined-baurus-lower-hall-cold-39/user/saves/Bendu_Olo/JoinedBaurusLowerHallReloaded.omwsave` under the replay directory. [Lower Hall route](BAURUS-LOWER-HALL.md) · [Sponsor meeting](SPONSOR-MEETING.md)

### Joined Sponsor meeting and fourth Commentary

The player chose to cover Baurus, climbed to the gallery and waited there crouched. Baurus sat in the authored chair and Raven delivered six voiced lines before recognizing him. The ambush save captured Raven's temporary armor, helmet and sword. Baurus stood up, defeated all three cultists and delivered his post-fight line. The player descended to the floor, searched Raven and took the fourth Commentary and Sunken Sewers key. The book advanced The Path of Dawn to stage 90, and Baurus started his return to Cloud Ruler Temple.

A fresh process preserved stage 90, all four books, the key and the defeat of the three cultists. The objective showed Tar-Meena and the player used door `022b85` to leave. The verifier accepts the current chair trace while still reading the earlier log format. All 628 Python tests passed in `build/bruma-integration/joined-sponsor-route-checks-39/verification.json`. The local audit is `build/bruma-integration/replay/joined-sponsor-meeting-audit-39.json`. Continue from `joined-sponsor-cold-39/user/saves/Bendu_Olo/JoinedSponsorFourthCommentaryReloaded.omwsave` under the replay directory. [Sponsor meeting](SPONSOR-MEETING.md) · [Tar-Meena's cipher](TAR-MEENAS-CIPHER.md)

### Joined return to Tar-Meena and the noon clue

The player left the sewers through Fathis Ules' basement and house, travelled to the Arcane University by map and asked Tar-Meena about the Mythic Dawn. The first conversation advanced The Path of Dawn to stage 91 and stored her two study copies with their signed stock counts. Two separate 24-hour waits through the normal menu led to stage 92 the next morning and stage 93 the morning after. Tar-Meena decoded the clue after the player confirmed having the last two volumes.

A fresh process kept the three journal entries, all four Commentaries, the key and Tar-Meena's two study copies. The lobby exit shows the Tomb of Prince Camarril as the next objective. The local audit is `build/bruma-integration/replay/joined-cipher-audit-39.json`. Continue at the lobby exit from `joined-cipher-cold-39/user/saves/Bendu_Olo/JoinedCipherGreenEmperorWayReloaded.omwsave` under the replay directory. [Tar-Meena's cipher](TAR-MEENAS-CIPHER.md) · [Noon inscription](GREEN-EMPEROR-WAY.md)

### Joined noon inscription and Lake Arrius lead

The player left the lobby, travelled by map to the Imperial City Palace and found the illuminated tomb. After the animation faded, activating the stone left The Path of Dawn at stage 93. The player waited 23 hours through the normal menu, saw the red map return and activated the tomb inside the noon window. The Path of Dawn completed at stage 100, Fame increased from four to five and Dagon Shrine began at stage 10.

A fresh process preserved the four Commentaries, Volume IV's released quest-item flag, the Sunken Sewers key and the visible, unvisited Lake Arrius marker. It also retained the doorkeeper's key and Baurus's rearmed inventory. The local audit is `build/bruma-integration/replay/joined-noon-inscription-audit-39.json`. Continue from `joined-noon-cold-39/user/saves/Bendu_Olo/JoinedNoonLakeArriusLeadReloaded.omwsave` under the replay directory. [Noon inscription](GREEN-EMPEROR-WAY.md) · [Lake Arrius Caverns](LAKE-ARRIUS-CAVERNS.md)

### Joined Lake Arrius password and Harrow greeting

The player travelled by map to Cheydinhal, used the west gate and followed the overland route to Lake Arrius. The cavern discovery incremented Places Found from two to three. The player entered the cave, gave the doorkeeper the password and received Mythic Dawn rank zero at Dagon Shrine stage 30. The doorkeeper delivered all three responses and used the gate's original script to unlock and open it.

Early replays forced Harrow's greeting while the player was still outside the gate. In the isolated original game, Harrow waited at his post with the gate open and began moving after the player entered his authored 800-unit watch area. The engine now applies the authored area to nonhostile Ambush greetings targeting the player. The rebuilt run held Harrow at the same position across two saves with 18 seconds of gameplay between them. The player then crossed the gate, saved, restarted and walked into the watch area to hear all five voiced lines and see both choices.

Continue from `joined-arrius-cold-39/user/saves/Bendu_Olo/JoinedArriusHarrowPassageReloaded.omwsave` under `build/bruma-integration/replay`. The local save and process audit is `joined-arrius-gate-audit-39.json`, and the isolated original-game captures and master audit are in `original-arrius-greeting-39` there. The replay build SHA-256 is `588475daf8eee02e9b16f69b97bb82f3bb32064491c8cec47feffa0788134876`. All 2,378 engine tests and 628 Python tests passed. The receipts are `build/bruma-integration/joined-arrius-ambush-area-checks-39/verification.json` and `build/bruma-integration/joined-arrius-discovery-checks-39/verification.json`. [Lake Arrius Caverns](LAKE-ARRIUS-CAVERNS.md) · [Harrow's escort](HARROWS-ESCORT.md)

### Joined Harrow initiation and shrine escort

The player gave Harrow the equipment, gold, keys and all four Commentaries and put on the initiate robe. The Sigil Keep Key and Volume III had already lost their quest-item protection earlier in the joined run. The transfer retained the exact scripted items in Harrow's inventory. Harrow selected Escort package `01f87d` and used both load doors. The player followed through each door and saved inside Dagon Shrine at stage 40.

The joined gear weighed 254.4 against Harrow's original fork capacity of 225. In the isolated original game, the authored ability `06bd4a` gave Harrow 245 effective Strength from a base of 45, and he walked away after the player handed him 2,500 steel arrows and their other gear. The engine now applies the carrying ability on NPC activation and retains the Feather magnitude established when it takes effect. The previously stalled save recovered more than 370 units of movement. In a separate 15 FPS comparison the prior build retired the greeting with the menu still open. The rebuilt run held the greeting through the choice, and an existing stage-40 save with the retired greeting resumed the escort on load.

Continue from `joined-harrow-ability-cold-39/user/saves/Bendu_Olo/JoinedHarrowAbilityShrineArrivalReloaded.omwsave` under `build/bruma-integration/replay`. The save and process audit is `joined-harrow-ability-audit-39.json`. The original-game observations and effect initializer are in `original-harrow-burden-39` there. The escort and restart executable SHA-256 is `704dd3e63938f2491b7ba0598e5d70af32aab5dc51d3951d55619b4db494f5a2`. All 2,379 engine tests passed on the final build. The ability change passed 3,342 component tests and 628 Python tests before the dialogue-only fix. Receipts are under `build/bruma-integration/joined-harrow-dialogue-checks-39` and `build/bruma-integration/joined-harrow-ability-checks-39`. [Harrow's escort](HARROWS-ESCORT.md) · [Shrine ceremony](DAGON-SHRINE-CEREMONY.md)

### Joined shrine ceremony and Jeelius release

The player walked into the sanctuary, triggering stage 45. Mankar delivered the sermon with the congregation and gestured at the pulpit. He used his owned portal to reach Paradise during stages 48 and 49. Ruma presented two answers, and the player agreed to her instructions to stay undercover at stage 50. The first cold reload preserved Jeelius unconscious on the altar and Mankar in Paradise.

The player activated Jeelius and chose to release him. He regained consciousness, got off the altar and fled at stage 51. In one trial the cult killed him while the player stayed behind. The playable release checkpoint comes from the earlier save. On the first restart Jeelius moved 11 units in about six seconds while pushing toward a pathgrid waypoint at the player's feet. The engine now uses the existing obstacle recovery for blocked Flee steering on a fallback route. On the rebuilt restart Jeelius sidestepped the obstruction, recovered a continuous navmesh route and moved 1,170 units in the same gameplay interval. The final resave keeps him alive about 1,469 units from the altar.

Continue from `joined-ceremony-release-fixed-cold-39/user/saves/Bendu_Olo/JoinedCeremonyJeeliusFreedReloaded.omwsave` under `build/bruma-integration/replay`. The book is still on its lectern. The local audit is `joined-ceremony-audit-39.json` and the earlier stalled route trace is `jeelius-cold-route-39.log` in the same directory. The rebuilt executable SHA-256 is `46674e7a06867e86d5eda5f134a30f49e5e8831fa889ae46458f3a5830a4f65e`. All 2,379 engine tests passed in `build/bruma-integration/joined-jeelius-flee-checks-39/verification.json`. [Shrine ceremony](DAGON-SHRINE-CEREMONY.md) · [Shrine escape](DAGON-SHRINE-ESCAPE.md)

## Current implementation

Quest routes now include locked teleport doors when the player carries their authored key. The reported siege stage 40 save held the Sigil Keep Key, and the installed master assigns it to the doors to Sigillum Sanguis. The regression checks that acquiring and removing a key changes the marker without opening the door. Nineteen focused Windows tests passed in `build-windows/checks-5179c8913a3a400d9faf860276cb06c0`. The route to the stone still needs a gameplay check.

The Kvatch plane marker now evaluates the authored `GetInCellParam` predicates, including the original Player reference alias. At siege stage 20 the installed master uses complementary predicates to switch between the tower approach and Menien inside Reapers Sprawl. The reporter's save was at that stage in the main tower. Six focused Windows tests passed, including a regression that switches targets when the player changes cells. The in-game course through the plane remains open. Local evidence is in `build-windows/checks-a909b4547323415293e9e4bc7a62ed60`.

Routes now trace back through linked exterior worldspaces. The installed master places Martin's chapel door in the Kvatch Entrance worldspace and connects it to Tamriel through the outer city gate. The same resolver can guide a player out of an unrelated interior before switching to the outdoor approach. Five focused Windows tests passed, including the exit, exterior approach and city-door transitions in a synthetic quest. Original record inspection established the Kvatch connections, while the continuous gameplay course remains open. Local test evidence is in `build-windows/checks-e0afafabf93b47d19eff3bc1fbde1cc8`.

The first travel-marker slice reads TES4 targets and journal entries, resolves the target or its accessible entrance from existing world connections, and presents the objective on the HUD, minimap and map. The map's **Show objective** action centers the marker, and its mouse tooltip displays the authored journal entry. Automatic selection currently prefers a resolvable target, then uses authored quest priority and stable form identity. The compact quest picker and native active-quest update order are later work.

The Windows evidence at `build-windows/checks-c588cc239cbc49c395ca86c9f80f8e30` verified 3,317 component tests and 2,321 engine tests at source fingerprint `57151052fec5cb564fbe26f86777943e67b0594263834e0852a777301955cd4f`. Four particle texture tests were excluded after the full run reproduced a missing PPM reader in the Windows dependency bundle. The focused Windows Python command passed 209 tests. `esmtool` loaded all 390 original quest records.

The earlier rendered diagnostic started a fresh process from a private copy of an earned post-sewer save. The HUD showed Jauffre's objective, and **Show objective** centered the pin and exposed the original Weynon Priory journal text. A separate diagnostic staged the player outside the priory and used the original door's activation to enter Weynon House, where the HUD bearing and local map showed the objective. The existing world-map background rendered white in that setup, including on the older local comparison build.

## Player experience

- Display the authored quest title and the current available journal entry. Keep the HUD compact with the title and destination label, and show the longer entry in the map panel where it can be read in full. Use reference, base-object and cell names for destination labels and localized UI strings for generic actions and empty states.
- Reuse the existing map binding. Add **Show objective** to center the pin on the relevant map, and a compact list of current quests with an **Automatic** option and a manual tracking choice. Expose both actions through existing gamepad focus and mouse input. Use a distinctive pin shape and label alongside color, and keep the objective readable with the minimap hidden.
- When an authored target is indoors or in another worldspace, use a verified connection to show the entrance or next transition. In the target's cell, use its current position. When a quest provides text but no eligible target, show the text and leave the bearing empty. Where the destination is known and the route is uncertain, label the destination and omit the suggested next doorway. Bearings communicate direction. The map and any existing road information support route choice.

## Content boundary

Production code and shipped tracker configuration use record types, winning records, runtime state and engine navigation services. Quest names, FormIDs, places and expected progressions in this plan belong in test fixtures and acceptance evidence. Quest-specific tables, hand-written regional pins, stage ranges, instructions and priority overrides are out of scope, including in shipped manifests. The same tracker should accept a mod-added quest or winning override through the normal load order.

`QSTA` identifies a destination and its eligibility. It does not always identify an outdoor approach, a prerequisite quest, or the intended route past a scripted barrier. Derive an entrance from usable world connections where there is evidence. Use a different quest when the general tracker selects it after a player-facing update or the player selects it. Where shipped content gives only a journal entry or a destination behind an unqueryable barrier, show the available information. A general tracker cannot safely infer arbitrary script intent.

## Quest state and target contract

A read-only audit of the installed English `Oblivion.esm` matched SHA-256 `a26e21ea8c3041f8737ffb3a266129dedb7f8a88590625ecfecd5eb7f66b4a70`. The IDs below refer to records in that master. Re-audit the winning records in the acceptance load order, especially target condition groups, door pairs, enable parents, and variants. The base-master audit identifies the records and script transitions. The rendered tests establish how they play. [Native evidence map](../../.codex/skills/oblivion-native-oracle/references/evidence-map.md)

| Earned state | Original anchor | Acceptance observation |
| --- | --- | --- |
| Physical outdoor exit while MQ01 may still be at 88 | MQ02 `01e724` targets Jauffre `01cb98` when its stage is greater than 10. The priory has map marker `01e6ed`. | The tracker selects the available Amulet quest from earned state and projects Jauffre via the exterior approach. The exterior door `02461d` links to Weynon House door `0260e5`. The pin remains useful before priory discovery and through MQ01’s timed completion. |
| Chorrol or the priory reached; Amulet delivery still pending | MQ02 30 and 40 are distinct arrival states, and 42 can occur in dialogue. Original 40 calls `ShowMap` for the priory. The handoff runs through 50 and 100, and 100 requests MQ03 10. | Retain the Jauffre objective through the arrival and dialogue variants. Presence at the priory alone leaves the delivery pending. Verify the Amulet transfer, stage results and learned topics from the actual conversation. |
| MQ03 10, including the branch where the player has already visited Kvatch | MQ03 `01e725` initially targets Martin `01e745`, whose authored cell is the Chapel of Akatosh. | The destination appears in the Kvatch area. Review the derived exterior projection from the road and camp. Where the chapel route is blocked, keep the authored guidance visible and distinguish the destination from a usable entrance. |
| MQ03 target conditions change during arrival and conversations | MQ03 can select Savlian `028a7a`. His dialogue also advances MS48 `0224d8`, including the observed 5 and Help-to-8 beats. | The pin follows eligible targets as conditions change. Preserve early-arrival and dialogue-order variants. Verify auto-tracking or selection of the siege from the compact quest list. |
| Savlian’s instructions earned and the gate is open | MQ03 40 refers to Savlian’s instructions. MS48 10 describes entering the gate and can target a reference inside the realm. Physical gate `01e8a3` differs from gate map marker `00cef7`. | The siege's interior target projects through the gate if the world exposes that transition as usable. Otherwise its authored entry supplies the instruction. On crossing, any exterior bearing clears and an eligible local target can take over. |
| Gate closes and the chapel route changes | MS48 50 targets Savlian. Later siege stages move the action into the city. MQ03 can target Martin or Savlian around stage 45. MQ03 60 targets Weynon Priory. | Eligible targets and connections change with the earned state. Verify the path back to Savlian and through the usable city and chapel entrances. End the acceptance run when Martin agrees to leave and check that the tracker continues to honor the native return objective. |

The sewer evidence establishes physical exit and legitimate MQ01 88 → 90 → 100 on outdoor continuation. Earlier Kvatch replays use an earned-Amulet source and a declared placement at the gate map marker. The joined run now reaches the [first gate](#joined-first-oblivion-gate) from the earned sewer exit through Jauffre's handoff. [Sewer outdoor continuation](SEWER-JOINED-EXTERIOR-VERIFICATION.json) · [Savlian dialogue evidence](KVATCH-TOPIC-LEARNING-VERIFICATION.json) · [Kvatch handoff](KVATCH-HANDOFF.md)

## Implementation sequence

### 1. Pin down progression and deliver the first travel marker

1. Build editable evidence-only scenarios for the original route, an unrelated official quest and a synthetic plugin or override. Record the winning quest targets, condition groups, script and INFO references and door pairs by canonical `FormKey`. Audit the original game's active-quest selection, active-quest changes after completed conversations, stage-entry flags, and the timing of conditional journal entries before claiming native equivalence.
2. In the TES4 `QUST` loader, retain ordered `QSTA` entries with resolved reference keys, flags and scoped `CTDA`/`CTDT` lists. Retain `CNAM` text and `QSDT` flags and conditions in their respective stage entries. Preserve quest-level dialogue conditions and stage-result identities and execution behavior. Validate lengths, stable form remapping, and ordered duplicates. Update the skipped-subrecord census. A compact current-entry view is sufficient for this deliverable.
3. Resolve target conditions against a read-only quest/world snapshot through the existing native condition evaluator. Implement condition functions by their game semantics, exercising stage, completed-stage, cell and reference/global queries as the cases require. Preserve authored order and OR groups and present multiple simultaneously eligible targets when the data provides them. Treat an unsupported or unknown result as unresolved, report it in a deduplicated diagnostic and retain any independently valid targets. Keep current stage distinct from completed-stage membership.
4. Have the quest runtime record the current eligible player-facing entry when the relevant stage result is processed. Audit event timing and repeat/completion semantics. Publish a coherent objective view once nested script effects settle. Reuse native stage and running state, and determine tracker eligibility from proven entry and completion semantics. Refresh target conditions as world state changes. Keep previously earned journal text keyed by stage and entry ordinal so later condition changes cannot rewrite that history. For old saves, recover targets from current state and show only text that is safely recoverable, falling back to the quest title when historical branch selection is ambiguous.
5. Use the same tracking policy for all quests. If the native active-quest rules can be established, use them. Otherwise make the fallback explicit: a manual selection stays selected while valid, and Automatic follows the most recent eligible player-facing quest update. Housekeeping stages and target-only refreshes should not steal focus. Use authored priority and a stable key as deterministic fallbacks where older saves lack update order. Let the player choose an eligible quest if multiple are relevant, including text-only quests. If required, add backward-compatible optional save metadata for the manual selection, entry identity and update order. Pins, world positions and route calculations are derived after load.
6. Ship the first vertical slice once an earned sewer save and a cold reload show the Weynon destination and an unrelated quest works through the same tracker. The pin is independent of discovery and fast travel. If the ordinary route needs a currently deferred command such as `ShowMap`, implement the command at its existing gameplay boundary and verify its semantics there.

Implementation entry points are the TES4 quest loader, the native condition evaluator, the existing quest state and the shared map. [QUST parser](../../components/esm4/loadqust.cpp) · [Condition evaluator](../../components/esm4/aiconditions.cpp) · [Quest state mutations](../../apps/openmw/mwworld/oblivionscriptmanager.cpp#L1450) · [Map window](../../apps/openmw/mwgui/mapwindow.cpp)

### 2. Resolve doors and moving actors, then join the Weynon–Kvatch route

1. Let the world layer produce both a regional destination and the immediate actionable target for the player’s cell. Within the same cell or exterior worldspace, use current reference coordinates. For a loaded actor, prefer its live position. For an unloaded actor, consult the existing saved and low-process positions before using the winning authored location. Respect enabled state, enable parents, deletion, and death when the action requires a living actor. Query by placed reference identity and avoid materializing distant cells, starting scripts, or storing GUI-facing pointers across cell changes.
2. Build or reuse a read-only index of directed transitions from winning `XTEL` links and world/cell identities. Consume dynamic destinations only when the owning gameplay service exposes them, including gates if their destination is assigned at runtime. Start with generic door links and inspect the existing interior-to-exterior projection for concepts to reuse. Search from the player or target through eligible transitions and distinguish the destination's exterior projection from the first transition to take now. Keep interior coordinates local. Account for disabled references, known locks and one-way connections, and handle cycles and multiple exits deterministically. A worldspace transition graph cannot guarantee walkability within terrain or infer an arbitrary script's lockout. Suppress a claimed next step where a connection is unknown or blocked. Cache topology by content revision and recheck dynamic availability as needed without loading distant cells or rebuilding widgets every frame.
3. Render both cues from the same objective view. Reuse world-map projection, local-map transforms, zoom and pan. Identify or clamp off-map objectives clearly, with a directional cue for offscreen targets and no stale bearing if the player is on the target or in the wrong world. Update on settled quest transitions, load, cell change, and changed target position or availability. Follow existing HUD visibility and dialogue behavior. Bind the map action to the accepted gamepad focus model and preserve the map’s normal player-centering action.
4. Walk out of the sewers, cross to Weynon, use the correct door, speak to Jauffre, verify delivery, and continue by road to the Kvatch camp and Savlian. Fix gameplay dependencies only when a reproduced failure blocks this course. Fix them at their existing ownership boundary, such as original INFO conditions/results, inventory transfer, quest events, or a real door transition. Keep guidance read-only throughout.

### 3. Follow the siege through the Kvatch entrance

1. Add the MS48 entry step and actual gate transition to the joined course. Verify the cue changes on entry and that a reload inside the realm never points across unrelated world coordinates. If a game service owns a gate link absent from the static index, expose it by transition type for all affected content. Use eligible authored targets and earned journal text on deeper siege beats. Use the current Kvatch handoff to identify remaining gameplay prerequisites.
2. After ordinary gate closure and the post-gate conversation work end to end, verify the transition back to Savlian, the usable entrance into ruined Kvatch, the chapel, and the switch to Martin. Run the chapel blocked/unblocked variants and return-leg handoff. Record the first-gate delivery independently if the existing siege course still blocks the chapel run. [Kvatch handoff](KVATCH-HANDOFF.md)

## Acceptance and evidence

| Layer | Evidence required |
| --- | --- |
| Record and parser | A synthetic TES4 fixture covers multiple `QSTA` entries, conditional `CNAM` entries, condition scoping, remapping, malformed lengths, and preservation of dialogue conditions and stage-result ordinals. The official-record audit anchors target and door identities and records winning content and hashes. |
| Generality | Run an unrelated official quest and a synthetic mod-added quest from the same UI. Test a winning override that changes the target and an entrance without engine or shipped tracker configuration changes. Cover competing tracked quests, manual persistence, a text-only stage, multiple eligible targets, a one-way or cyclic door chain, and unknown script-created links. All named route cases live in tests and evidence. |
| Engine and save | Test prior saves, early Kvatch arrival, MQ01 completing while MQ02 remains active, the MQ02/MQ03 handoff, competing MQ03/MS48 updates, changed actor positions, dead/disabled/missing targets, wrong-world and blocked-door cases. Cover marker removal and stable re-selection after load. Verify repeated queries leave gameplay state untouched. Include a Morrowind HUD/map regression. |
| Joined normal input | From an earned sewer exit save, use ordinary movement, activation, dialogue and map controls to reach Weynon, deliver the Amulet, then reach Savlian and enter the first gate. No player relocation, stage injection, item grants, or travel shortcuts in the joined acceptance run. Staged diagnostics can isolate a failing beat. Once gate closure works, run the same chain through the chapel and the conversation with Martin. |
| Fresh process | Save and restart on the shore, inside Weynon House before delivery, after the MQ03 handoff, and around the Kvatch/gate transition. Verify the current marker and next action after load. Check representative post-gate and chapel states for the extended course. Inspect saved stages, completed stages, inventory authority and accepted world transitions independently of the UI. |
| Visual and input | Capture the shore with the map and bearing, the priory exterior and interior, the handoff to Kvatch, and the camp, barricade and gate. Review with mouse/keyboard and gamepad, including a small supported resolution and another UI scale. Have a player follow the route using the build’s cues alone. Record where they miss a crossing or take the wrong path and refine only the cues implicated by that run. |

Use focused parser/world suites while developing. At the first-gate delivery and the later chapel checkpoint, record the implementation revision, exact test inventories, applicable sanitizer results, original-content run provenance, screenshots, and save/reload results. Report record parsing, executable behavior, visual checks and route completion as distinct evidence. Track remaining gaps by unsupported condition, command, transition type or UI capability so subsequent quests extend the common implementation. Full journal history UI, compass parity and exterior rendering remain separate work. [Build and test workflow](../../.codex/skills/openmw-build-test/SKILL.md)


## Joined Xarxes pickup and upper gate

The player continued from the [earned stage 51 release](#joined-shrine-ceremony-and-jeelius-release), opened the Mysterium Xarxes at the lectern and took it using the reading window. The illustrated pages rendered, Dagon Shrine advanced to stage 60, and the shrine key lost its quest flag. The original portcullis script opened the upper gate after a delay. Jeelius had already exhausted his travel retries while the gate was closed. Because the search had failed before finding a route, there was no saved cursor whose generation could signal the change.

The AI now queues a bounded retry when the stalled actor's source pathgrid changes. A fresh process also retries a restored cross-cell stall with no cursor against the saved gate state. The focused engine regression exercises both paths. The full inventory passed with 2,380 engine tests and no skips in `build/bruma-integration/joined-xarxes-gate-regression-39/verification.json`.

A replay before the upper gate opened reproduced the failed route search and recorded a successful retry after the original script enabled the gate's linked points. The acolytes killed Jeelius in that combat attempt. In the separate recovery of the earlier stalled save, he moved more than 480 game units in roughly three seconds. The player used the upper door, healed at the entrance to the living quarters and waited. Jeelius crossed the same door independently in low process, materialized alive and took the route toward the rear caverns. Both attempts used difficulty −50.

Resume from `joined-xarxes-quarters-recovery-39/user/saves/Bendu_Olo/JoinedXarxesQuartersWaited.omwsave` under `build/bruma-integration/replay`. The audit is `joined-xarxes-gate-audit-39.json`. The rebuilt executable SHA-256 is `da986966ea1cf2bb2d7872cd10967bb49d188e7a547a9621c99959993d9148f3`. [Earlier shrine escape playthrough](DAGON-SHRINE-ESCAPE.md)


## Joined escape to Lake Arrius

Cultists killed Jeelius during two efforts to escort him through the living quarters. The player replayed from the [altar choice](#joined-shrine-ceremony-and-jeelius-release), took the silver dagger and book, defeated the cultists along the route and opened the rock wall with the original handle `007EA0`. After fighting the pursuers and returning to the altar, the player freed Jeelius through the original release prompt. These attempts used difficulty −50 and switched to −100 after a player death. Jeelius crossed the sanctuary and rear doors independently.

The cavern landing was about 1,600 units from the first pathgrid node. The full navigation mesh query returned a partial path, and steering straight at the next node left Jeelius against rock. The planner now uses a reachable navigation mesh approach to join a distant interior pathgrid and replans from the end of a partial approach. A fresh replay started at the rear cavern landing. Jeelius followed the reachable approach and crossed the exterior door `01E900` in high process while the player stayed inside. That replay used executable SHA-256 `f0991bc831df0d10211a8d8ad90696d4138b833024427a884b56ac98ef6a1633`.

The joined escape reached stage 70 through ordinary door activation, with Jeelius alive outside. On a cold reload, his nearby greeting interrupted the journey to the Temple of the One. Walking away ended the greeting and left him waiting. An editor-location Wander now resumes its cross-cell journey after the greeting ends and recovers older saves left waiting away from the editor cell. Separate fresh processes verified resumed movement for both the open greeting and the old waiting state.

Resume from `joined-xarxes-lake-cold-39/user/saves/Bendu_Olo/JoinedXarxesEscapedWithJeeliusReloaded.omwsave` under `build/bruma-integration/replay`. The saved-state verifier and `joined-shrine-exit-audit-39.json` check the ordered quest events, independent door crossings and cold movement. All 2,380 engine tests passed with no skips in `build/bruma-integration/joined-xarxes-greeting-resume-checks-39/verification.json`. The final cold replay executable SHA-256 was `029337e57b5987ff0f0b9221f3db7512174deaadba8d726214ff2dd9f2b0b6f4`. [Earlier shrine escape playthrough](DAGON-SHRINE-ESCAPE.md)


## Joined Xarxes handoff to Martin

The player fast travelled from Lake Arrius to Cloud Ruler Temple using the world map. Jauffre intercepted the player on the stairs. His original greeting `020073` advanced Dagon Shrine to stage 80, and the two follow-up answers directed the player to Martin. The player opened the Great Hall and east wing doors and spoke to Martin in person. The verifier accepts both the direct stage-70 handoff and the authored stage-80 route through Jauffre.

Martin's first response removed the carried Xarxes and retired its inventory script instance. The follow-up about Camoran completed Dagon Shrine at 100 and started Spies at 10. The Great Hall study copy appeared, Fame increased once and Jeelius received one copy of each clothing item. The cold resave preserved those changes and Jeelius remained alive.

Resume from `joined-martin-xarxes-cold-39/user/saves/Bendu_Olo/JoinedXarxesDeliveredReloaded.omwsave` under `build/bruma-integration/replay`. Its SHA-256 is `5227c765dddc14458bf43797b68bacacc4c530f8a7cd0fd1c4bef42b3d4a1a17`. The official verifier and `joined-martin-xarxes-audit-39.json` passed, along with all 628 Python tests in `build/bruma-integration/joined-martin-xarxes-verifier-checks-39/verification.json`. [Earlier Martin handoff](MARTINS-XARXES-HANDOFF.md) · [Spies briefings](SPIES-BRIEFING.md)


## Joined Spies briefings

The player left Martin in the east wing and found Jauffre in the Great Hall. Asking about Spies and accepting the assignment advanced the quest to stage 20 and enabled Jearl. Captain Steffan left the west wing through door `000B77` under his morning package and entered the courtyard. The player walked outside, found him there and asked about Spies. His voiced response `020077` advanced the quest to stage 25 and directed the player to the Hestra Runestone at dusk.

The official briefing verifier checked all three stages, both conversations, Jearl’s availability and the restart. Resume from `joined-spies-briefing-cold-39/user/saves/Bendu_Olo/JoinedSpiesRunestoneLeadReloaded.omwsave` under `build/bruma-integration/replay`. The save SHA-256 is `703495d3dcbbb407957b1e28518825c50a7b219e5c3985b4474b0518e0c15055` and the process evidence is in `joined-spies-briefing-audit-39.json`. [Earlier briefings](SPIES-BRIEFING.md) · [Runestone encounter](SPIES-RUNESTONE-ENCOUNTER.md)

## Joined Hestra Runestone

The player walked the mountain switchbacks from Cloud Ruler Temple and waited at the stone until shortly after 18:00. The stone’s native script granted the bound dagger and gauntlets. Saving first failed when the runtime validated the boon against the empty inventory on the auxiliary player reference. Commit `3e0b1861eb` uses the player inventory for that ownership check and applies the same rule in the save inspector. All 3,342 component, 2,380 engine and 629 Python tests passed. The receipt is `build/bruma-integration/joined-spies-bound-owner-verified-39/verification.json`.

In the rebuilt course, Saveri reached the lookout from Bruma and attacked. The player defeated her with Flare, moved to the southern approach and fought Jearl after she attacked there. The player stepped close to Jearl’s body, opened the loot window and recovered both keys. Difficulty was −100. The boon expired before looting and the displaced dagger and robe returned to their slots. The stage-45 save and cold resave both retain zero bounty, both keys and exactly two spy deaths.

Resume from `joined-spies-runestone-stage45-cold-39/user/saves/Bendu_Olo/JoinedSpiesRunestoneEncounterReloaded.omwsave` under `build/bruma-integration/replay`. Its SHA-256 is `25ce6dda2f52c1e80cf735e00be34acf7a8126780230a1cfdd1489816d8fec3d`. The combat, normal activation and process evidence is in `joined-spies-stage45-audit-39.json`. [Earlier runestone course](SPIES-RUNESTONE-ENCOUNTER.md) · [Bruma investigation](SPIES-JEARLS-ORDERS.md)

A second dusk replay activated the runestone later and recovered both keys with 140.6 seconds left on the boon. An independent process with stock player controls resaved it with 140.4 seconds remaining. Four hours of ordinary Wait cleared the bound items and restored the displaced gear. `scripts/verify_runestone_encounter.py` passed on all four saves, and `joined-spies-runestone-boon-audit-39.json` records their hashes, process IDs and durations.

## Joined Bruma investigation

The player walked from the runestone through Bruma’s north gate, Castle Bruma and the barracks. A guard took the first activation when the group was crowded. Stepping to the side reached Burd. The original Spies response `02008D` set stage 50, and telling him about Jearl ran response `038BC6` and granted permission to search her house at stage 70.

The player left the castle, walked to Jearl’s house and opened the trapdoor `01E6EA` with the basement key. Reading the placed scroll `06719D` advanced Spies to 80. The player scrolled through the orders and took them from the reader. `scripts/verify_brumas_spy_orders.py` passed with one carried copy, zero bounty, the opened trapdoor, the removed world scroll and the journal lead to Jauffre. The audit is `joined-spies-jearls-orders-audit-39.json` under `build/bruma-integration/replay`.

Resume from `joined-spies-jearls-orders-cold-39/user/saves/Bendu_Olo/JoinedSpiesJearlsOrdersReloaded.omwsave` under the same replay root. Its SHA-256 is `66b7925dcc378fb07889f2cfa313c1dda22482c5896915188df8daae7b3d68b1`. [Earlier Bruma investigation](SPIES-JEARLS-ORDERS.md) · [Report to Jauffre](SPIES-REPORT-TO-JAUFFRE.md)

## Joined report to Jauffre

The player left the basement through the overhead hatch, crossed Bruma and took the northern road back to Cloud Ruler Temple. Jauffre had already walked into the East Wing for his midnight meal. The player entered through the Great Hall and showed him Jearl’s orders. His original three-line response `020085` set Spies to stage 90, recorded the warning to Bruma and directed the player to Martin. The scroll stayed in the inventory and became an ordinary item.

`scripts/verify_jauffres_spy_report.py` passed on the return journey, the dialogue, both journal entries and the independent resave. Steffan and Jena were about 127 and 128 units from Jauffre in both saves. Continue from `joined-spies-jauffre-report-cold-39/user/saves/Bendu_Olo/JoinedSpiesOrdersReportedReloaded.omwsave` under `build/bruma-integration/replay`. The save SHA-256 is `29377b2c3fc089a3ddb001a09211aacbee4fd01ddf307f90608a436a8e0ace1a` and the audit is `joined-spies-jauffre-report-audit-39.json`. [Earlier report to Jauffre](SPIES-REPORT-TO-JAUFFRE.md) · [Martin’s next briefing](BLOOD-OF-THE-DAEDRA-BRIEFING.md)

## Joined Daedric artifact briefing

The player returned from the East Wing and found Martin seated at his desk. His ritual briefing completed Spies at 100 and started Blood of the Daedra at 10. Asking about a Daedric artifact advanced it to 15. From the side of the desk the player opened the exposed spine of *Modern Heretics*, turned to the shrine directions and closed the reader, leaving the book in place. The quest recorded journal entries 10, 15 and 9, and Azura’s Shrine became visible on the map.

The resumed study package logged Martin seated as soon as the Great Hall loaded. The verifier now accepts that single chair event and the earlier two-event sit animation. It checks Martin’s desk chair in both cases, between entry and the briefing. The official runtime verifier and 633 Python tests passed. The test receipt is `build/bruma-integration/joined-daedra-study-log-checks-39/verification.json`.

Resume from `joined-daedra-azura-lead-cold-39/user/saves/Bendu_Olo/JoinedDaedraAzurasShrineLeadReloaded.omwsave` under `build/bruma-integration/replay`. The save SHA-256 is `83f6c342ebb378222ac019111d9707dfcf45748c73c7d72e366eddab342cb338` and the audit is `joined-daedra-azura-lead-audit-39.json`. The player is level one. [Earlier briefing](BLOOD-OF-THE-DAEDRA-BRIEFING.md) · [Azura’s Shrine journey](AZURAS-SHRINE-ARRIVAL.md)

## Joined Azura’s Shrine

The player left Cloud Ruler Temple, fast travelled to Lake Arrius Caverns and walked the mountain trail. Discovery registered once. Mels Maryon initially asked to be persuaded. Voice of the Emperor raised his disposition and the player asked how to summon Azura. Both lines of Mels’s offering advice played. At midday the altar gave the authored level-one response. Blood of the Daedra remains at stage 15 and Azura’s quest is at stage zero. Bendu has 17 major-skill increases recorded toward the next level.

On the walking approach the Ayleid well ran its one-frame backward group during `OnLoad`, then queued another backward group with the looping idle. The verifier accepts that authored startup while requiring a single idle. The first cold resave caught the short restart animation. A resave after 12 seconds of ordinary play showed the idle running again. The official shrine verifier and all 636 Python tests passed. The test receipt is `build/bruma-integration/joined-azura-well-log-checks-39/verification.json`.

Resume from `joined-azura-shrine-cold-39/user/saves/Bendu_Olo/JoinedAzuraAtShrineIdleReloaded.omwsave` under `build/bruma-integration/replay`. The save SHA-256 is `b666ebaff185a21d992697d7a02a038f560ceaded1200eb8d05b8c78d8bb95aa` and the audit is `joined-azura-shrine-audit-39.json`. [Earlier shrine journey](AZURAS-SHRINE-ARRIVAL.md) · [Bruma glow dust route](AZURA-GLOW-DUST.md)

## Joined glow dust and level two

The player fast travelled to Castle Bruma, waited until morning and joined the Mages Guild through Jeanne Frasoric. The guild granted rank zero, a key and a charter. The player opened the basement ingredient room and took one placed sample of glow dust without incurring a bounty. One hour of sleep in the guild bed triggered the level-up. The player chose Willpower +5, Speed +5 and Endurance +4. The level-up consumed ten of the seventeen earned major-skill increases. Azura’s quest remained at stage zero and Blood of the Daedra at 15.

`scripts/verify_azura_glow_dust.py --level-up` passed on the shrine source, the guild hall save and the independent resave. All 636 Python tests passed. The test receipt is `build/bruma-integration/joined-azura-guild-level-checks-39/verification.json`.

Resume from `joined-azura-guild-level-two-cold-39/user/saves/Bendu_Olo/JoinedAzuraGuildGlowDustLevelTwoReloaded.omwsave` under `build/bruma-integration/replay`. The save SHA-256 is `f85c7721e42c87d9cd5ecb82069a2e09d0b1dc65b8772ed9acf88fa514380cf0` and the process and level progression evidence is in `joined-azura-guild-level-audit-39.json`. [Earlier Bruma visit](AZURA-GLOW-DUST.md) · [Azura’s offering](AZURAS-OFFERING.md)

## Joined Azura’s offering

The player fast travelled from Bruma to Azura’s Shrine and approached the altar at 17:53. Accepting the prompt consumed the single sample of glow dust. Azura played all four original recordings while player controls were disabled. The script returned control, advanced Azura to stage 20, revealed Gutted Mine and unlocked the entrance. Blood of the Daedra stayed at stage 15. The player selected **Track quest** for Azura in the journal.

`scripts/verify_azura_offering.py --joined` passed on the guild source, the dusk approach, the accepted offering and the independent resave. The reloaded player retained level two, seven unused major-skill increases and the selected level-up gains. All 636 Python tests passed. The test receipt is `build/bruma-integration/joined-azura-offering-checks-39/verification.json`.

Resume from `joined-azura-offering-cold-39/user/saves/Bendu_Olo/JoinedAzuraOfferingAcceptedReloaded.omwsave` under `build/bruma-integration/replay`. The save SHA-256 is `b79a9c00a5ad72f5d585924705af354190e31ebd0f81c4f81ac059aef01689cb` and the process and voice evidence is in `joined-azura-offering-audit-39.json`. [Earlier offering](AZURAS-OFFERING.md) · [Gutted Mine](GUTTED-MINE.md)

## Joined Gutted Mine

The player walked the mountain road, opened the unlocked mine door and passed the swinging mace after triggering the tripwire. Bendu defeated the first Brethren with Flare, looted her equipped iron shortsword and used it in the next fight. He pulled the rope to open the rock wall and beat the third Brethren at the opening. In the lower workings he used Flare on the fourth and found the **Push Loose Planks** prompt on the route to the last. Three pushes ran the original `forward`, `backward` and `unequip` groups. The player walked through the released planks and defeated the last Brethren with the shortsword. Difficulty was −100.

Azura reached stage 30, enabled the five memorial lamps and their light, and added the return objective. The player walked back to the mine exit and waited one hour, restoring health from about 109 to 123. `scripts/verify_gutted_mine.py` passed on the offering source, cleared mine and independent resave. It checked one death per Brethren, the quest’s count of five, unchanged crime, the return journal and the enabled memorial lights.

Resume from `joined-gutted-mine-cold-39/user/saves/Bendu_Olo/JoinedAzuraGuttedMineClearedReloaded.omwsave` under `build/bruma-integration/replay`. The save SHA-256 is `daa011254676400ba053dab9144280bf2bd27b00711bba3748981b3bc25aba4d` and the process, activation and combat evidence is in `joined-gutted-mine-audit-39.json`. [Earlier Gutted Mine course](GUTTED-MINE.md) · [Azura’s Star](AZURAS-STAR.md)
