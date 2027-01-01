# Knights of the Nine playthrough

Follow the official `Knights.esp` campaign from the Anvil chapel attack
through the pilgrimage, the Crusader's relics and the defeat of Umaril.
Use the Prophet's map and ordinary travel to visit the shrines. Play Bendu
as a pilgrim who helps the chapels, speaks humbly to the Prophet, and uses
the relics as he earns them.

The recorded course reaches both stopped stage-200 quests after the
Priory speech and cheer. The final cold checkpoint is
`KnightsCompleteFinalBuild` in `knights-final-release-cold-159`.
Its save audit is `fork-knights-final-release-cold.json`.

## Installing Knights on an existing save

The base-game checkpoint `MagesGuildMageAnvilArrival` failed to load in
`knights-entry-01`. Knights replaces the chapel altar at 010491 and
deletes several placed objects, including 0354AB. The first rebuilt
run passed reference admission and then rejected the old Altar of Mara
script revision in `knights-entry-fixed-06`.

Save admission now uses the content override history to retire saved
object state for confirmed replacements and deletions in newly added
plugins. When such a plugin overrides a script, the loader checks its
previous compiled declaration and carries matching locals into the
winning revision.

`knights-entry-fixed-10` loaded the original save and wrote
`KnightsAdmittedBaseSave`. The independent `knights-entry-cold-12`
process loaded that save and wrote `KnightsAdmittedCold`.
`scripts/verify_knights_save_admission.py` verifies both resaves against
the original, including the changed and deleted objects, the altar
locals, player inventory, class, reputation and completed base-game
stages. The game binary SHA-256 was
`c67b1b17f8f6f6bf49d9fbbf997029085766d20accf2680790c75f069f262725`.

## Anvil chapel and the Prophet

The clean entry probe started on the road outside Anvil with the official
plugin and archive installed. In `knights-fresh-road-05`, the quest detected
the arrival outside Anvil and activated the chapel attack at stage 5.
Bendu travelled to Anvil and saved at `AnvilPilgrimageRumors`. In
`knights-prophet-clean-07`, he reloaded that save, entered the chapel
through the north door (030970), saw the desecration, and asked the Anvil
guard about the attack and the Prophet.

Outside the chapel, Bendu asked the Prophet about Umaril and Pelinal,
volunteered to seek the relics, and made no claim to fame. The final reply
(Knights 002ADB) advanced Pilgrimage to stage 10, granted one map
(Knights 000EDD) and set the Nine Divines rank to 0. Bendu opened the
map from his inventory. `AnvilBeforeProphet` is the dialogue branch point
and `KnightsPilgrimageAccepted` is the accepted checkpoint. Logs, saves,
and captures are in these named directories below
`build/bruma-integration/replay`.

In `knights-prophet-branches-08`, Bendu asked directly about the chapel,
initially declined the quest, then claimed worthiness. The Prophet
refused that claim and left the quest at stage 9. Bendu ended the
conversation and reopened it. Quest for the Relics was still offered,
and the humble answer led to stage 10 and one map. The two saves are
`KnightsProphetPrideRefused` and `KnightsProphetRecovered`.

In `knights-entry-penitent-11`, Bendu carried 11 earned Infamy from the
Taking Care of Lex checkpoint. Travel outside Anvil started the quest.
On returning to the chapel district, the Prophet used the penitent
greeting (Knights 00290A). The humble reply (002ADD) opened the same
Pilgrim's Way assignment. `KnightsPenitentAccepted` retains stage 10,
one map, 11 Infamy, and zero bounty.

### Penitent reply with Fame and Infamy

At normal difficulty, `d022` added the installed `Knights.esp` to
the earned `db17-38/AnvilLead` save (`60dee86fe0c3`). The save
started in Bravil with Fame 7, Infamy 16 and no bounty. The original
quest initialized at stage 5. Bendu travelled to Anvil Main Gate and
walked to the Prophet outside the chapel.

Fame 7 qualified for greeting 002909 and exposed the Hero of Kvatch
reply. Bendu chose the humble answer and got the Infamy-conditioned
reply 002ADD. Asking how to find the relics ran 002ADB, advanced
Pilgrimage through stages 9 and 10, added one map (000EDD) and set
Nine Divines rank 0. The fresh `d023/KnightsPenitentAcceptedCold`
save (`abadf627588b`) retains stage 10, the single map and the
original reputation and bounty. Keep
`d022/KnightsBeforePenitentChoice` (`e75a0b7bdb6d`) at stage 5.

The ordinary path around the portico needed a detour around a column.
Two queued quest notices delayed the accepted save beyond the driver's
wait. The runtime wrote the save and recorded its hash before exiting.
The two process receipts and `knights-penitent-review.jsonl` are in
`build/evidence/b-01b1e0a2d8`. The runtime is `213686d9d177`.
The Prophet's preaching script (000DA2) repeatedly deferred
`IsTalking` during the approach. The F1 replay below covers the
repair. The Hero of Kvatch choice, pilgrimage prayers and relic
restrictions are separate branches.

### The Prophet's daytime sermon and evening schedule

F1 resumed `d023/KnightsPenitentAcceptedCold` (`abadf627588b`)
with installed Knights at normal difficulty. The `f001` baseline
logged 241 unsupported `IsTalking` queries and no sermon. The
native script now checks whether the referenced actor is speaking
using the existing script response and voice state. A conversation
partner's voice leaves the queried actor free. [IsTalking reference](https://cs.uesp.net/wiki/IsTalking)

In `f002`, the Prophet spoke the original response 002A72 in the
Anvil portico and continued through 002A6D and 002A6B. The subtitle is visible in
`f002/ProphetPreaching.png`. The authored preaching package 002E5B
ends at 21:00. The first save after waiting retained the old package
briefly, and the trace then recorded sleep package 002DE2 starting.
`f005/ProphetActiveNightCold` repeated the switch from that save
and retained the running sleep action.

The ordinary Activate binding brought Bendu inside the Chapel of
Dibella in `f003`. The offscreen Prophet went from 002E5B to 002DE2
while the player waited indoors. The first return approach timed
out at the door. A fresh process opened the earned indoor save and
left through the same door in first person. `f004/ProphetAfterChapelReturn`
retains the same Prophet, now active with the sleep package selected.
Pilgrimage stayed at stage 10 throughout. Bed selection and the
next morning's sermon remain open.

The 73 focused AI and conversation tests passed in
`prophet-speech-focused-02/verification.json` (runtime `52b2797441f7`,
source fingerprint `04c3c9afbf7a`). All eight named saves matched their
live runtime snapshots. The comparison is
`prophet-comparison.jsonl` under `build/evidence/b-01b1e0a2d8`.

## Pilgrimage

From the clean acceptance save, Bendu travelled to Whitmond Farm and
walked uphill to Arkay's wayshrine (175F0D). The prayer set stage 12
and left his Infamy at zero. `KnightsBeforeArkay` and
`KnightsArkayPrayer` preserve the two states. The shrine displayed its
clean-player message and OpenMW deferred its authored blessing spell.
In the isolated original game, the same prayer took Health from 80 to
90, with base Health at 80 and no additional increase on a second
prayer. The original probe and hash checks are in
`original-knights-arkay-09`.

The scripted wayshrine cast now applies the winning spell's timed Fortify,
restoration and disease cure effects. A second cast refreshes the effect.
`knights-arkay-fixed-14` records two ordinary prayers at Arkay, one journal
stage 12, and Health 90 with base Health 80. `knights-arkay-cold-15` loaded
the second prayer's save with the effect active and expired it after a
one-hour wait. `scripts/verify_knights_arkay.py` compares those saves with
the original fork baseline and the penitent's save. The live binaries have
SHA-256 `ed7a5b7ae751ca62b69936fa15c893f1f6be70c3c7fe0bf593c7dbae159d3789`
and `edb0984bd67d55f3b1c5de28ce7f2882e819ea65385f580cc2652fa403d985bf`.
The 215 focused component checks and 646 Python checks passed under
`build/oblivion-compat/knights/blessing-components-01` and `blessing-python-02`.
All 2,435 engine and 646 Python tests passed at `fda30d6a52` in
`build/oblivion-compat/knights/blessing-integration-03/verification.json`.
The early fork captures missed the basin's blue glow. The restored
casting light and the daylight and nighttime replays are recorded below.

The penitent visited Arkay by the road north of Anvil. The altar gave
the penance response and counted the prayer once. `KnightsPenitentArkay`
retains stage 12, 11 Infamy and 100 Health with a base of 100.
`knights-penitent-road-13` continued after a fresh load, recording Dibella
and then Akatosh without duplicating the prior journal entries. The
checkpoint `KnightsPenitentAkatosh` has prayers 11, 12 and 13 complete.

From the clean cold-load checkpoint, Bendu prayed at Dibella near Weynon
Priory and at Akatosh near Bruma. `KnightsDibellaBlessed` records +10
Personality. `KnightsAkatoshBlessed` records +10 Speed and +10 Magicka,
with the earlier Personality blessing still active. Akatosh's stage 11
appears once even though it was earned after stages 12 and 13. Bendu
reached Julianos from Chestnut Handy Stables and recorded prayer 14 in
`KnightsJulianosBlessed`.

`knights-cowl-branch-16` started from the Thieves Guild course's
`ThievesCowlBountyPaid` save. The Prophet accepted the Gray Fox reply
(Knights 002AE1) and gave the map at stage 10. At Dibella, the worn
Cowl raised Infamy to 100 and the shrine refused the prayer, with no
stage 13 or blessing. Removing it restored personal Infamy to 29. The
next prayer recorded stage 13 with no blessing. The three checkpoints
are `KnightsCowlAccepted`, `KnightsCowlRefused`, and
`KnightsCowlStowedDibella`.

Bendu swam to Stendarr's shore from the Imperial Prison Sewer exit.
The clean save's Health was about 51 before the prayer and 100 after
the healing and +10 Endurance. `KnightsStendarrBeforePrayer` and
`KnightsStendarrBlessed` preserve those states. `KnightsPenitentStendarr`
records the same prayer at 11 Infamy and retains damage from the swim.
The penitent also visited Mara, Zenithar near Kvatch, and Julianos after
Akatosh. Those checkpoints are in `knights-penitent-west-18`.

The clean pilgrim visited Zenithar near Bravil. Sir Roderic approached
when Bendu stepped off the shrine. He offered to share the road after
the pilgrim reply (Knights 002AA5). `KnightsMetRoderic` records his
greeting at stage 8 without losing the existing prayers. Bendu then
walked to Talos and recorded stage 18 in `KnightsTalosBlessed`.

### Blessing expiry during travel

The baseline kept two timed blessings through the 5.61-hour trip to
Chestnut Handy Stables. In `original-knights-travel-17`, the isolated
original executable had Health 90 before travelling to Fort Cedrian and
base and current Health 80 after about nine in-game hours of travel.
The scratch probe used console positioning and revealed the map markers,
then used the ordinary fast-travel confirmation. Its before and after
captures and executable/content hash check are in that directory.

Map travel now ages the active Fortify effects by the trip's simulated
duration. From `KnightsAkatoshBlessed`, the fixed game kept both blessings
after a 1.30-hour trip to Wildeye Stables and expired them after the
13.91-hour trip to Bay Roan Stables. Magicka returned from 90 to 80.
`scripts/verify_knights_blessing_travel.py` verifies both saves in
`knights-blessing-travel-19` and compares the baseline. The executable
SHA-256 is `021db7cd9a5ceebdfe4d9ba1bf3f7b395ce14959ea5361cc8c4d11aad0af7431`.
All 44 focused map-travel and combat-service tests passed at `0786fb6e36`
in `build/oblivion-compat/knights/blessing-travel-engine-01/verification.json`.

### Completing the nine prayers

From Talos the clean pilgrim reached Mara, then walked from Skingrad
East Gate to Kynareth. `KnightsCleanBeforeFinalPrayer` in
`knights-clean-last-shrine-20` preserves the final approach. Kynareth
completed the prayers and granted Pilgrim's Grace. The penitent
completed Kynareth first, travelled to Bay Roan Stables, and walked to
Talos. `KnightsPenitentBeforeFinalPrayer` in `knights-penitent-west-18`
preserves that approach. Talos showed the absolution message.

Both campaigns stopped after Pelinal's last speech in the vision.
The first failure occurred at stage 30, where the unsupported
`EnableFastTravel` command aborted the script before it could place
the shrine return marker and light or start the opening narration.
The command now uses the world travel switch already saved with the
game. In `knights-vision-fast-travel-21`, Bendu prayed at Kynareth
from the earned checkpoint. The opening narration played at the
shrine before the transition. `KnightsVisionTravelLocked` records
stage 35, fast travel disabled, and the return marker at the exact
saved shrine position. The light is 200 units above the marker as
authored. The executable SHA-256 for this replay is
`22794d8463749039d31a28a66336b5a08cf02da10289e4f6c33fbcff97eb1cb9`.

Pelinal's greeting stalled with him 59 units from Bendu. The authored
Travel radius is 120, but the two actors stood in adjacent Tamriel
cells (005ED4 and 005ED3). His second Travel package also needed to
walk back across that boundary to the editor placement. The native
game returned to the exact starting shrine and opened The Shrine
of the Crusader at stage 5. `original-knights-vision-21` records that
probe. The scratch setup used the console to start stage 30 with
the original executable and official content.

Travel arrival now honors a positive radius across exterior cells
in the same worldspace. Resident Travel can also use a continuous
navmesh corridor across the seam. In `knights-vision-recovery-28`,
the persisted clean stall resumed the return walk and the package-end
event advanced the vision. In `knights-vision-penitent-29`, a fresh
prayer at Talos played the whole scene and completed both Travel
packages. `KnightsCleanVisionReturned` and
`KnightsPenitentVisionReturned` are the continuation saves.
`scripts/verify_knights_vision.py` checks the shrine return position,
all nine prayers, the clean power grant and penitent absolution,
restored controls and travel, and the unlocked gate inside Vanua.
All 2,436 engine tests passed on the tested source fingerprint
`599691324659d14561dbb6ba2962a1405827702af8b1b5bd01364bcc8681c1ef` in
`build/oblivion-compat/knights/vision-integration-08/verification.json`.
The live executable SHA-256 is
`42cc492e1e1e2f6036aa7aa0d6d04d51a901ee6b2d77ceb6a1fda5efcde1d222`.

### Pilgrim's Grace

In `knights-vision-recovery-28`, the earned power appeared in the magic
menu, but the ordinary cast was rejected. The isolated original probe
`original-knights-grace-30` granted the power in the console, then used
the magic menu and cast key. The power raised both Strength and
Intelligence from 40 to 50 and Magicka from 80 to 100. Waiting restored
the original values while the repeat cast remained on cooldown.

The fork now applies the eight authored +10 Fortify effects for 300
seconds and records the successful use in the greater-power cooldown.
The magic menu names each attribute and the active-effect display
groups the modifiers under their source spell. Bendu cast the earned
power in `knights-grace-cast-31`. `knights-grace-cold-32` loaded the
active save, rejected a repeat, expired the effects after a three-hour
wait, and accepted a new cast after 24 game hours had elapsed.
`scripts/verify_knights_grace.py` checks the saved attributes, duration,
expiry and cooldown. All 71 focused engine tests passed on source
fingerprint `0d72c57fda3e7c58e38d342f5eaf494fdc8f386b040948230d31d754165255a6`
in `build/oblivion-compat/knights/grace-engine-03/verification.json`.
The live executable SHA-256 is
`6cc95508b9cb78447a3bc95334acd4361dd0631747615d4a7a7ef9296062d200`.

## The Shrine of the Crusader

At stage 5 the fork named the Helm as the objective, but Show objective
did not move the map to Vanua. The isolated original probe
`original-knights-vanua-map-33` started stage 5 and used the journal's
Map button. The original pinned the underwater entrance (Knights
0026A4) in the Niben.

The world map now traces usable load doors to an exterior entrance when
the interior AI pathgrid has no connected route. The cold replay
`knights-vanua-guidance-34` centered Show objective on the entrance and
reported it 1.59 km away from Kynareth. The map and compass captures are
`VanuaWorldMapCentered.jpg` and `VanuaCompass.jpg`. All 13 quest-guidance
and map-travel engine tests passed in
`build/oblivion-compat/knights/vanua-guidance-engine-02/verification.json`.
The live executable SHA-256 is
`bcbec7027a071831d0da7102ad60d4caec40de03b4191458347cd5a671147bc8`.

### Vanua and the first relic

Bendu swam through the underwater entrance and reached air at the top
of the first stairway. He cleared the hostile undead, pressed the block
that opens the passage, and passed the gate unlocked by Pelinal's
vision. Both branches start at the earned `KnightsBeforeAmielAndHelm`
save in `knights-vanua-halls-39`. This course used difficulty `-100`.

- **Journal first.** Bendu took Sir Amiel's key, ring and journal,
  opened the western gate, and followed the Lost Catacombs to the
  Helm. Taking it completed the Shrine of the Crusader and disabled
  the rock blocker. Bendu picked up the Fine Steel Longsword and the
  Knights of the Nine Shield beside Sir Amiel, then returned through
  the southern gate, the guardian's chamber, and the flooded passage.
- **Helm first.** In `knights-vanua-helm-first-40`, Bendu used the ledge
  and crossed the railing before descending to Sir Amiel.
  `KnightsHelmBeforeAmiel` recorded Priory stage 12 and the enabled
  rock blocker. Searching Sir Amiel removed the rock. Taking his
  belongings recorded stages 5, 6, and 10 and revealed the Priory.
  The key opened the southern gate. Bendu crossed the animated exit
  gate and returned to the Niben after a cold load in
  `knights-vanua-surface-42`. `KnightsHelmFirstOutsideVanua` retained
  the Helm, key, ring, journal, and the equipped Helm's Serene Beauty
  spell. [Original-game route](https://gamefaqs.gamespot.com/xbox360/927345-the-elder-scrolls-iv-oblivion/faqs/43413)

Both saves recorded the Shrine of the Crusader complete and the
Priory active. The altar's `SetRigidBodyMass 0` logged an unsupported
command on load. Ordinary activation awarded the Helm in both replays.
All 2,437 engine tests and 646 Python tests passed on source fingerprint
`9f939bb7553281ed779374c8153cc90058e8501a65472b4793a7989a8255e793`
in `build/oblivion-compat/knights/vanua-integration-03/verification.json`.

## Priory of the Nine

Bendu read Sir Amiel's journal, crossed the West Weald from Skingrad
and used the ring on the Priory seal. The seal lowered and exposed
the staircase. `KnightsPrioryStairOpen` in `knights-priory-approach-43`
preserves the opened seal and Priory stage 15.

The compass showed Hirrus Clutumnus on arrival. The official Priory
quest removes its destination at stage 15, while the unrelated
Shivering Isles quest SE36 is running in the background with no
reached stages. In `original-knights-priory-guidance-44`, the
isolated original game used console setup for the earlier stages
and placement at the Priory. The exterior quest script then reached
stage 15. The original compass cleared its quest arrow and the
Active Quest page still showed the Priory.

Automatic quest guidance now requires a reached stage, matching
journal visibility. The regression in `priory-guidance-red-01`
selected the background quest before the fix. All 13 guidance and
map-travel tests passed in
`build/oblivion-compat/knights/priory-guidance-green-02/verification.json`.
The cold replay `knights-priory-guidance-fixed-45` showed the Priory
title without a destination and retained the open staircase. Captures
`PrioryStairColdAndCompass.jpg` and `PrioryActiveJournalCold.jpg` record
the HUD and journal. The live executable SHA-256 is
`160349eda624ba2681683f236f719c6020c15e55b05c5481621abe62325f561d`.

### The undercroft trial

Bendu walked down the opened staircase and through the basement.
In `knights-priory-guidance-fixed-45`, the undercroft trigger summoned
the knights at stage 25. Sir Amiel challenged Bendu, who defeated Sir
Gregory with the Fine Steel Longsword. Gregory's death ran the quest
script, but it stalled on `Resurrect 1`. The earned save
`KnightsPrioryGregoryResurrectionStall` retains the corpse and stage 30.

In `original-knights-priory-trial-46`, the scratch probe used the
console to enter the undercroft and kill Gregory after the ordinary
greeting. The trial script raised him as a ghost and he stayed out of
combat. The original executable's keep-state branch restores Health
and enters GetUp. Its 3,840-path instruction probe was rerun in
`build/oblivion-compat/knights/priory-resurrection-oracle-01`.

The fork now preserves attached actors' state through resurrection,
uses their existing GetUp controller, and clears the dead actor's
stale combat controller. In `knights-priory-resurrection-clean-48`,
the stalled save resumed without input. Gregory stood up, returned to
his place, and stayed out of combat while Amiel called Sir Casimir.
`KnightsPrioryCasimirDuelStarted` retains Gregory's equipment and one
recorded death. Casimir targets Bendu and Gregory has no combat target.
The save audit is `priory-resurrection-oracle-01/fixed-recovery.json`.
Nine focused tests passed in `priory-resurrection-engine-03/verification.json`. The live
executable SHA-256 is
`cbe48704b1037f8fb42ea7039f92c3166ea4dbafc86c3ef667db359a199a2330`.

The original greeting in `original-knights-priory-trial-46` showed
Sir Amiel translucent with a cyan rim. The fork drew him opaque.
The Knights' innate ability (000E03) starts `NDGhostEffect` (002E63)
at alpha 0.04 and repeats the same alpha in its update block. The
existing visual ability resolver now accepts that idempotent update.
`knights-priory-apparition-fixed-49` replayed the approach from the
earned pre-trial save and captured the translucent greeting in
`PriorySpectralAmielGreeting.jpg`. All eight effect-rendering tests
passed in `priory-apparition-build-01/verification.json`. The live
executable SHA-256 is
`a96567f754d9aef6131a2533cb98757d354429bedb2df5d89aa103a5748c5a36`.

All eight defeats ran in `knights-priory-resurrection-clean-48`.
Amiel kept his scripted Find package after the opening greeting. His
last GetUp then failed repeatedly at `EscortWaitingWave` and Bendu
could not move, even after the timer opened the alcove. The original
probe `original-knights-priory-find-50` observed that Amiel was waiting
during the greeting and used Travel with normal `IsWaiting` false
after it closed.

Closing a Find greeting now completes the package and releases the
script override. The fresh `knights-priory-find-fresh-52` replay
selected Amiel's Travel package at stage 30 when Bendu closed the menu.
The stalled save in `knights-priory-find-recovery-51` also released
Find and advanced Amiel's GetUp to state 5. It then hit a renderer
ownership error during that recovery. The phase regression failed in
`priory-find-red-01`. All 23 focused component and 96 focused engine
tests then passed in `priory-find-green-02-components` and
`priory-find-green-02-engine`. The full inventories passed all 3,363
component, 2,437 engine and 646 Python tests in `priory-components-06`,
`priory-integration-04` and `priory-python-05`. The live executable
SHA-256 is
`c3bc15ba2271c69b9f29bbc6edcec690b2dd8a15baeca548840d6cc5cf47102e`.

The ghost particle emitter could attach to the actor after the native
GetUp renderer captured the rig. Adding or refreshing that independent
emitter invalidated the renderer's hierarchy. Declaring it as an
attachment keeps its updates outside the physical rig. The regression
in `priory-particles-red-01` failed when the cloud spawned and when it
respawned. All 132 focused tests passed in `priory-particles-green-02`.

Two cold replays covered the earlier stalled save and the later save
after the barrier timer had opened the alcove. In
`knights-priory-final-recovery-53` and `knights-priory-late-recovery-54`,
Amiel stood up, Bendu walked through the alcove entrance, and ordinary
activation awarded the level-one heavy Cuirass (000ECE). Both saves
retain eight recovered knights with one recorded defeat each, the
unlocked exit, and the four relic quests at stage 5. The save audit
reports are `final-recovery-save.json` and `late-recovery-save.json`
in `build/oblivion-compat/knights/priory-amiel-idle-oracle-01`.
All 2,437 engine tests passed in `priory-integration-final-07`.
The live executable SHA-256 is
`564be945cd5dd245c0597a6bf1ce44282ca7512a0aa15c81bdaecc9f53e2a497`.

### The four relic briefings

Bendu equipped the Cuirass and asked Amiel about the order and Sir
Berich. He initially deferred Casimir's story, then spoke to him again
and learned how the Gauntlets were lost in Chorrol. Ralvas directed him
to Saint Kaladas's shrine in Leyawiin, Henrik named Fort Bulwark, and
Juncan sent him to Kynareth's priests. Bendu left through the reopened
undercroft door and the house. `KnightsPrioryFourRelicsOutside` retains
Priory stage 70, all four relic quests at stage 10, the equipped
Cuirass, and zero Infamy and bounty. The save audit is
`build/oblivion-compat/knights/priory-four-relics-briefed.json`.

### Saint Kaladas's trial before the Boots

Bendu heard Carodus Oholin's story and prayed at the tomb in Leyawiin.
The prayer stalled at stage 15 because its shield visual required an
ordinary persistent reference. The original game attaches that temporary
visual to the player and clears it on reload. In
`original-knights-mace-prayer-55`, the original script advanced to stage
51, returned the player after each of two walks into the gap, and
preserved stage 91 and both falls on reload.

The fork now accepts the player as a model visual owner. In
`knights-mace-fixed-56`, the exact stalled save resumed to stage 51.
Bendu walked into the gap, returned to the tomb at stage 91, and left
the chapel. In `knights-mace-repeat-57`, he cold-loaded the first return
and prayed again. A second fall at a different angle returned him to
the tomb and raised the count to two. Both falls preserved his Health,
and the bridge stayed disabled throughout. The save audit is
`build/oblivion-compat/knights/mace-prayer-original-01/fork-repeated-fall.json`.
All 40 focused engine tests passed in
`mace-prayer-player-model-02/verification.json`. The live executable
SHA-256 is `fc9699d510bb407a877650293a0f96d4f5ec85d0a01492de664563d35b374afa`.

### Kynareth's Grove of Trials

Bendu tracked Nature's Fury, left the Imperial City by its west bridge,
and walked through Weye and the Great Forest to Avita Vesnia. He heard
her instructions and went alone to the grove. The Guardian appeared
at stage 21, but its script failed every frame at `IsIdlePlaying`.

The original game returned zero during the Guardian's ordinary
movement and one after it selected its authored special idle.
The fork now queries playback of that selected idle, including after
save restoration. All 33 focused tests passed in
`kynareth-idle-engine-01/verification.json`. The exact stalled save
loaded in `knights-kynareth-idle-fixed-60` with the idle query working.
The Guardian still took a generic wander package and later attacked
without starting the timed test. In `original-knights-kynareth-idle-59`,
it travelled to the grove first and passed the player at stage 50 for
standing without retaliation. The live fork executable SHA-256 is
`6171dbea6ed3e8d84ab759bda364801ac217d3e9b5dfb938fa299ba51b84a470`.

The original `Enable` selected the Guardian's Travel package while its
condition was true and retained that selection after the script changed
the condition. The fork now evaluates a newly enabled native actor's
package before the script continues. All 93 focused tests passed in
`kynareth-enable-engine-01/verification.json`. In
`knights-kynareth-enable-fixed-62`, the Guardian selected the authored
Travel package (002E5A). A combat request interrupted the approach
immediately, and the timed trial still did not start. The live
executable SHA-256 is
`25754e4842e0a321dce91f82d41e09b9ebf074a65e607e8a9e7441b935485ce1`.

The shipped Guardian script has an extra `endif` before its first
`elseif`. The parser had discarded the later conditions, which let
combat start while the Guardian was approaching and reset the timer
on every update. The parser now recovers the conditional at the event
block level. The official corpus audit compiled all 10,487 units and
identified four affected programs, including the barrier script at
Garlas Malatar. The comparison is in
`kynareth-idle-original-01/recovered-corpus-proof.json`.

In `knights-kynareth-conditional-fixed-63`, the Guardian reached the
grove before starting combat once. Bendu stood without striking back,
the 15-second timer completed, and the grotto opened at stage 50.
Bendu passed both Spriggans and collected the heavy level-one Boots
(000ECF). `KnightsKynarethBootsEarned` retains Nature's Fury at stage
200 and Priory of the Nine at stage 100. A separate replay let Bendu
retreat and reach the failure stage 30. Avita granted a retry, and
`KnightsKynarethRetryBeforeGrove` retains the active test with the
Guardian reset. Save audits are in `kynareth-idle-original-01`.
All 3,364 component, 2,440 engine and 646 Python tests passed in
`kynareth-conditional-integration-01`. The live executable SHA-256
is `c6b2e8c553522910129c2913b4870a36fbc7113af20e4d5e2d994784e74a2683`.

The original applied the Guardian's `SetScale 1.8` to its reference
and used the creature base scale of 1.30. The fork had read a missing
operand and used the minimum reference scale of 0.5. It now reads
the sole operand. The selected warning animation also persists
through the Guardian's last locomotion update.
`knights-kynareth-guardian-65` cold-loaded the retry. The Guardian
approached at reference scale 1.8, finished its 3.389-second warning
display, and ran the 15.091-second combat trial. Bendu stood his ground
and collected the Boots again after the grotto opened. The audit is
`kynareth-idle-original-01/authored-guardian-retry.json`.
All 89 focused engine and 12 focused component tests passed in
`kynareth-guardian-engine-01`. The live executable SHA-256 is
`529a5a33c8d68c69dc9da15243edc51ebe0e421dbbe708e65582b9de5be59afa`.

### Returning to Leyawiin with the Boots

In `knights-kynareth-guardian-65`, Bendu returned through the undercroft
and prayed while carrying the Boots. The bridge stayed disabled until
he put them on inside the vision. He walked across, took the level-one
Mace (000F32), and returned to the tomb. The route checkpoints are
`KnightsMaceVisionBootsCarried`, `KnightsMaceVisionBootsWorn`, and
`KnightsMaceAcquiredReturned`. The bridge supported walking but its
mist was absent from the route captures. The original scratch probe
`original-knights-mace-bridge-66` shows the authored mist in the vision.
The bridge mesh uses one-sided billboards with their front faces on
local positive Z. The fork was pointing those faces away from the eye.
In `knights-mace-bridge-rendered-75`, a cold load showed the mist
around the starting platform. Equipping the Boots made the central
path visible, and Bendu walked across to recover the Mace again.
All 35 selected component checks passed in `mace-bridge-components-01`.
The live executable SHA-256 was
`add69dff356b54de58ca91115005a13db8a8efe93e76294ec8943b388982ad5e`.

On returning to the chapel, melee contact repeatedly failed in
`KnightsLeyawiinDefenseInProgress`. The Aurorans' innate ability
000E20 combines Resist Shock and Resist Magic. The missing Resist
Shock definition caused the fork to reject contact involving an
Auroran. The original executable initializes RSSH with actor value
68 at 004180D1. The restored definition lets the fork install both
resistances on the existing encounter save. In
`knights-auroran-resistance-67`, defenders and Aurorans landed
hits and Bendu's steel longsword killed the Auroran at 0016F2.
`KnightsAuroranResistanceRecovered` preserves both resistances on
all four Aurorans. The audit and 42 engine checks are in
`auroran-shock-resistance-01`. Twenty component checks passed in
`auroran-shock-components-01` and all 646 Python checks passed in
`auroran-shock-python-02`. The executable SHA-256 was
`0e924fc3244194548f3e741f1390b11b66b348ba3043ff6547618c9fcc23f1ee`.

The Mace itself also rejected contact because its paired Fire Damage
and Turn Undead enchantment had no handler. A normal-difficulty replay
of the exact stalled save in `knights-mace-contact-normal-68` dealt
physical damage and charged the Mace from 300 to 297. The Auroran's
25 Resist Magic reduced the fire rate from 2 to 1.5 Health per second.
`knights-mace-burn-cold-69` loaded the active burn. Its remaining 1.886
seconds dealt 2.829 damage after accounting for the chapel defenders'
recorded strikes. The weapon retained 297 charge on reload. In
`knights-mace-undead-normal-70`, the Mace also turned a hostile
undercroft ghost. The ghost moved away and both effects expired.
Save audits are in `mace-enchantment-engine-01` under
`build/oblivion-compat/knights`. All 47 selected engine tests passed in
`mace-enchantment-engine-02` and all 646 Python checks passed in
`mace-enchantment-python-01`. The live executable SHA-256 was
`58ad5aa5f446bad337683e3935e471564a4bb1f0042f294f2e569447e0ff903f`.

On the main replay in `knights-leyawiin-defense-71`, Bendu killed the
first and last Aurorans with the Mace. The chapel defenders killed the
other two and survived. `KnightsLeyawiinDefended` records all four
deaths, stage 200 and Carodus alive. Bendu accepted Carodus's offer and
watched him start his Priory travel package. `KnightsLeyawiinCarodusRoad`
is the main continuation outside the chapel.

The Auroran's helmet and torso originally rendered black above its
gold leggings. Their stock skinned meshes have black ambient material
values and no vertex colors. The torso and helmet now use their
diffuse tint for ambient light in that case. The same encounter save
shows the gold surfaces in `knights-auroran-armor-rendered-76`.
All 35 selected component checks passed in
`auroran-armor-components-01`. The executable SHA-256 was
`b780d8684a75ef6b413cea6cbecf3f3ee87c15766af0fdc1122c5f300261fdf7`.

The other fall result was exercised in `knights-mace-fall-hint-72`.
Bendu tried two more crossings after the second-fall checkpoint. The
fourth fall returned him unhurt and gave the hint to seek the other
relics. The script reduced the fall counter from three to one after
recording the hint once. The save audit is
`mace-bridge-mist-01/four-fall-hint.json`.

### Accepting Carodus after a refusal

In `knights-carodus-choice-73`, Bendu initially refused Carodus and
accepted when they spoke again. Carodus stayed on his fallback
Wander package (002E21) through an hour of waiting. The original
game selected Travel after the same two replies and sent Carodus
out of the chapel. The captures and executable and plugin hashes
are in `carodus-reconsideration-01` and
`original-knights-carodus-reconsider-74`.

The fork now checks for newly eligible packages while an interruptible
Wander greeting holds the actor facing the player. Carodus selected
the Priory Travel package (002E20) on a cold load of
`KnightsCarodusAcceptedNoDeparture` and after Bendu accepted him again
from the earlier refusal save. The departure checkpoints are
`KnightsCarodusColdDeparture` and `KnightsCarodusReconsidered`.
All 76 selected engine checks passed in
`carodus-reconsideration-engine-01`. The live executable SHA-256 was
`b0337f785acbdd48e89630878f07aa6c590efe57c0d94598239eff7adc8f9345`.

### Stendarr's Mercy in Chorrol

Bendu asked Areldur about the Gauntlets, heard Kellen's story, and got
Areldur to explain the sacrifice. He declined the first altar prompt,
then prayed and learned Lay Hands. The original fork save reached
stage 50 with the power but skipped the altar's restoration and
rejected the cast at Kellen. The installed original game healed the
player at the altar and granted the Curse of the Consumed on touch.
The original executable and plugin hashes, captures, and fork save
audits are in `stendarr-mercy-original-01`.

The fork now applies the altar's healing and cures, executes both
restorative touch powers, and stores the Curse of the Consumed with
the player's other script-granted abilities. In
`knights-stendarr-fixed-main-90`, the altar restored Bendu from 58.265
to 60 Health. Lay Hands transferred the curse, removed the temporary
power, and opened Kellen's conversation. Kellen finished all four
running packages and told Bendu he would travel. The first Merciful
Touch replay raised Orag gra-Bargol above her maximum Health. The
original game left her at 59 when she was healthy and restored her
from 39 to 59 after a controlled injury. Touch restoration now
applies up to the target's missing Health or Fatigue. Bendu returned
to Leyawiin and restored the wounded Kantav Cheynoslin from 10.419
to his maximum of 44 Health in `knights-merciful-touch-wounded-97`.
An independent cold load and repeat cast left Kantav at 44 Health in
`knights-merciful-touch-full-cold-98`.

The separate lie branch completed the curse transfer, Kellen's four
runs, and the Gauntlets pickup. Kellen used a generic greeting after
the runs on that branch. Both saves reached Stendarr's Mercy stage
200 and kept the curse. After a cold load, standing Fatigue recovery
after ordinary jumps was about 5 points per second under the curse
and about 10 on the uncursed control. Base Fatigue remained 120.
The earlier altar and curse replays used executable SHA-256
`d0171776421fd428a8e25dcc684fd97a38b8508d07cd5d4525de04c31a67ad8c`.
The healing cap was verified with executable SHA-256
`dac7a27ee6044e6cdf6736237df9e065a95850604bbb2855be6269c61798d7f0`.
All 2,440 engine tests passed in `stendarr-mercy-integration-02`.

## Fort Bulwark approach and Stone Guardians

Bendu followed the Blackwood road from Leyawiin, discovered Fort Bulwark,
and advanced Wisdom of the Ages to stage 20. He defended himself against
the entrance guard, read both Conjurer's notes inside, and opened the
turn-handle gates and drawbridges. The first correct candle plate saved a
counter of 1. A wrong plate reset it to 0 and left the gate closed. He
retraced his steps, completed the sequence, and crossed into the second
hall. Opening Sir Thedret's cell and asking what he knew advanced the
quest to stage 30 and revealed the guardian riddle.

The old fork stopped advancing a guardian's script on the first `Rotate`
call. The original executable uses a signed rate in degrees per second,
adds the elapsed turn to the selected axis, and wraps the stored angle in
radians. A separate original-game probe invoked the fourth guardian's
authored lever and read a final angle of 90 degrees. The fork now runs the
authored turns. Bendu faced all four guardians inward, crossed the opened
secret wall, and saved `KnightsBulwarkShieldSanctuaryEntry` in the third hall.
`knights-bulwark-guardian-cold-repair-104` loaded the baseline's stalled
first turn and finished it without pulling the handle again.

A lethal dart hit also stalled the old game. The player was dead in the
save, and the native ragdoll setup rejected an independently attached
visual effect every frame. The updated renderer keeps those effects out
of the actor's physical hierarchy. In `knights-bulwark-death-retry-102`,
an actual dart death after casting Heal Minor Wounds brought up the normal
reload prompt and loaded the earlier living checkpoint when accepted.
Bendu's main run timed the dart volleys, recovered with Restoration, and
crossed both bridges.

The winning records, executable instructions, baseline replay, and save
audits are in `bulwark-record-route-01`. The main guardian run is
`knights-bulwark-guardian-retry-100`. The death fix was replayed with
executable SHA-256
`e2a6f32b9e38fca4b9d4dc4750692b793eb86b9cc819204d790026b5134c90c6`.
`bulwark-rotate-and-death-integration-02` verified all 3,365 component tests
and 2,440 engine tests against the combined source.

### Rodgar's puzzle and the Shield

The central chest assigned the first item but failed to open when its
script called `SetOpenState 3` on the open back door. The original
executable requests an open transition for every nonzero argument.
The fork now accepts those arguments. In the baseline workaround, Bendu
walked back and closed the door before retrying. Putting the Sword in
the wrong chest cleared it and reset the attempt. The next draw gave
him the Gem, which its matching chest accepted. In
`knights-bulwark-chest-cold-repair-107`, the earlier stalled save opened
the chest with the door still open. Bendu retrieved the assigned Sword,
put it back, and retrieved it again with the puzzle still active.

In `knights-bulwark-shield-main-106`, Bendu placed all eight items,
reopened the empty chest after the gate opened, and took and equipped
the Shield. Wisdom of the Ages reached stage 200, and The Faithful
Squire began at stage 5. Bendu returned through the lower drawbridge
and fast-travelled from outside the fort to the Priory, where Lathon
greeted him. `KnightsBulwarkShieldEquipped` and
`KnightsFaithfulSquirePrioryEntry` preserve both checkpoints. The save
audits and original instructions are in `bulwark-record-route-01`.
All 2,440 engine tests passed in `bulwark-chest-door-integration-01`.
The replay executable SHA-256 was
`1372a40ad6fd99c133c83b8fd2009bbf92e6179e7cf95a7e1c63a1f085672814`.

## The Faithful Squire and Priory recruitment

Lathon greeted Bendu at the Priory, gave him the Greaves and told him
where Sir Roderic fell. Bendu knighted him and accepted his offer to
accompany him. In `knights-lathon-reconsider-109`, Bendu initially
declined and then spoke to Lathon again. The new offer reached stage 15
through the reconsideration reply and retained the original Greaves.

After recruiting Lathon and Areldur, both Travel packages stayed at
the bend above the basement while Bendu remained in the house.
Walking into the basement or reloading the stalled checkpoint let
them finish. The terminal pathgrid waypoint now uses the same reach
as the door approach. In `knights-priory-recruit-fixed-112`, both actors
crossed the basement door after fresh acceptance while Bendu stayed
upstairs. Both Travel packages completed and the save recorded Sir
Lathon, Sir Areldur and the previously inducted Sir Carodus at rank 0
with their issued armor. The package trace and
`KnightsPrioryRecruitsCompletedInHouse` preserve the result. The replay
SHA-256 was `a1e163b2f516635e88d9c618b47317ca328321e01168138aaaa6d5b6d4ee5443`.
All 2,440 engine tests passed in `priory-recruit-route-integration-02`.

In `knights-bulwark-thedret-later-108`, Bendu left Thedret's lever and
cell gate untouched and still recovered the Shield. The quest set
Thedret's JoinedOrder flag. `KnightsThedretLeftClosedTravel` records
him out of the cell and moving through the second hall. The trace
records his exit from the fort after Bendu returned to the exterior.
Two ordinary three-hour waits at the Priory advanced his journey.
`KnightsThedretClosedCellInducted` records the completed Travel script,
rank 0, and equipped knight armor with the cell lever still untouched.
The save audits are in `build/oblivion-compat/knights/priory-recruitment`.

During a separate return from the basement, Areldur's Sleep route
wedged him against the animated staircase and blocked Bendu's ascent.
Waiting until Areldur changed schedules let Bendu climb in
`KnightsPrioryStairsAfterWait`. The isolated original-game fixture
`original-knights-priory-recruit-111` also let the player climb with
Areldur occupying the stairs. Ground-level passes in that fixture
put the humanoids about 46 units apart at contact.

A cold replay of `KnightsPrioryStairBase` reproduced the deadlock with
the previous bounds. Applying an approximately 23-unit horizontal
radius to TES4 humanoid movement let Bendu climb past Areldur
immediately, including with default settings in the rebuilt engine.
`KnightsPrioryEngineClearanceClimbed` records the ascent with Areldur
still present. See the comparisons in
`build/oblivion-compat/knights/priory-recruitment/fork-stairs-engine-fix.json`
and the 2,440 passing tests in `priory-humanoid-clearance-integration-01`.

## Underpall and the Sword of the Crusader

In `knights-priory-recruit-fixed-112`, Lathon followed Bendu into
Underpall and reached Sir Roderic's body in the Reflecting Chamber.
Bendu defeated Vlindrel with Flare, picked up the desecrated Sword
without equipping it, and carried it out through both keeps and the cave.
`KnightsUnderpallReturnedOutdoors` is the continuation checkpoint.

An ordinary equip in `knights-vlindrel-curse-baseline-118` recorded
stage 55 while deferring the scripted curse. The isolated original
game applied Stunted Magicka 1 and five 100-point weaknesses after
`AddSpell`. Removing the ability restored all six values. The fixed
fork applied the same values from the ordinary equip event, and casting
Flare spent 14 Magicka that stayed spent through unequip and a cold
reload. Activating the high altar before the chapel was clear replaced
the desecrated Sword, removed all six modifiers, and resumed Magicka
regeneration with two Aurorans still alive. See the saves and readbacks
in `build/oblivion-compat/knights/sword` and the 2,440 engine tests in
`vlindrel-curse-integration-01`.

In the main route Bendu defeated all three Aurorans first, then used
the high altar, equipped the purified Sword, and reached Blessing of
Talos stage 5. The original game confirmed the change in carry weight
from the replacement Sword. A fixture holding 4 units stayed at 4 with
the desecrated weapon and reached 27 with the purified weapon. Bendu
set aside his spare Fine Steel Longsword and sandals to carry the relic.

Both Crusader weapons were tested in combat. Vlindrel's innate shader
and alpha script had prevented the fork from resolving even enchanted
melee contacts. The original game lost health to a Mace strike in the
isolated fixture, and the cold fork replay from
`KnightsUnderpallBeforeVlindrel` defeated him with five Mace hits and
recorded stage 50. The purified Sword's Fire Damage and Damage Magicka
pair had also blocked the complete contact. The fixed altar-first
replay made an ordinary Sword hit for 17.55 immediate Health damage,
applied 5.25 Damage Magicka after the Auroran's resistance, and spent
6 charge. That killed the final Auroran, recorded stages 70 and 100,
and opened the Blessing of Talos. See `KnightsUnderpallMaceDefeatedVlindrel`,
`KnightsChapelConsecratedFirstComplete` and the 2,440 passing engine
tests in `crusader-sword-combat-integration-01`.

## The Blessing of Talos

Sir Thedret returned from the main Fort route with the Knights of the
Nine rank 0 and knight armor equipped. At the Priory he greeted Bendu,
then used the Chapel door and sat through the Prophet's three voiced
sermon parts. Bendu spoke with the Prophet, learned the Blessing of
Talos and lost Stendarr's Curse. The Sword and Blessing quests both
stopped at stage 200, and Umaril the Unfeathered began at stage 10.
`KnightsTalosBlessingReceived` retains the power and the cleared
curse after a cold reload. The save readback is in
`build/oblivion-compat/knights/sword`.

Bendu accepted Brellin and Avita in the chapel. Both selected their
authored induction Travel packages and equipped their knight armor
before the battle. `KnightsPrioryGatheredForGarlas` captures
the departure for Garlas Malatar.

## The Garlas Malatar rendezvous

Bendu traveled to Hrota Cave and followed the shore to Garlas Malatar.
The quest stalled at stage 10 because its first relocation of Lathon
hit an unsupported `IsPlayersLastRiddenHorse` call on his horse.
The script moved Lathon again every frame. The original game returned
false for Lathon's horse when the player had never ridden it. The fork
now uses the same last-ridden state for ObScript and AI conditions.

The cold replay from `KnightsGarlasMalatarApproach` moved Lathon and
his horse once, reached stage 15, and let the knights finish traveling
to camp. Bendu asked Thedret to wait, then reopened the conversation
and gave the signal to reach stage 20. He entered the ruin on foot and
reached the knights' first fight at stage 22. See
`KnightsGarlasRecoveredStage15`, `KnightsGarlasAttackDeferred` and
`KnightsGarlasFirstGallery`, the audits in
`build/oblivion-compat/knights/garlas`, and the 2,440 passing engine
tests in `garlas-horse-rendezvous-integration-01`.

## Garlas Malatar and the Orb

Bendu used the first Push Block, crossed the south gate, and reached
stage 30. In Ceysel, the second block opened both gates and reached
stage 35. He took the east gate into the fighting, followed the
western hall up to the balcony, and struck the Orb Guardian with
the Sword of the Crusader. The Auroran rose again after eight seconds
while the Orb was intact.

After Bendu destroyed the Orb, the quest disabled the Aurorans, but
enable-parent synchronization immediately restored the spawned actors
under their still-enabled markers. The guardian resumed its attacks
and killed Bendu. The original fixture reached stage 40 with
`TimeStopped` set and the authored spawn marker still enabled.
The fork now retains a spawned actor's script-driven disable until
its parent changes or the actor is enabled again.

The fixed replay from `KnightsGarlasBeforeOrb` disabled all five
Aurorans, opened the barrier and saved at stage 40 with Bendu alive.
`KnightsGarlasOrbColdReload` retains all five disables after a cold
load. Bendu walked through the barrier and entered Carac. See the
save audits in `build/oblivion-compat/knights/garlas` and the 2,440
passing engine tests in `garlas-orb-guardian-integration-01`.

The separate northern gate replay in `knights-garlas-protecting-knights-138`
crossed the first chamber's other exit and reached stage 30. In
`knights-ceysel-west-gate-156`, Bendu crossed the western Ceysel gate,
took the hall stairs to the balcony and destroyed the Orb. The stage-40
save still had all five affected Aurorans disabled. Bendu walked through
the opened barrier and saved inside Carac as
`KnightsCeyselWestRouteEnteredCarac`.

## Umaril and the return to the Priory

Bendu took the stairs into Carac and struck down the first lieutenant.
Two ordinary Crusader's Sword strikes defeated Umaril's physical form
and opened stage 50. The baseline game rejected the learned Blessing of
Talos. The original fixture showed Strength and Endurance rise by 20,
Speed and Agility fall by 15, and the cast at stage 50 start the move
to the sky.

The fixed game cast the Lesser Power without spending Magicka or
recording a daily use. All four modifiers survived the stage 60 move.
A cold load from `KnightsTalosTransitionPending` resumed the original
script timer and reached the sky once in
`KnightsTalosPendingCastReloaded`. In the main run, Bendu walked
across the sky and struck Umaril's spirit. The original script
handled the defeat, returned Bendu to the Undercroft at stage 90,
restored fast travel and released the weather override. The ceremony
finished at stage 200 and returned movement control. Bendu left
the Undercroft through its ordinary door. See
`KnightsOfTheNineCelebrationFinished`, the readbacks in
`build/oblivion-compat/knights/garlas`, and the 2,440 passing engine
tests in `talos-lesser-power-integration-02`.

The physical-fight replays also verified Umaril's conditional spells.
Entering Carac without the Crusader's Greaves increased Umaril's
Strength, Agility, and Luck by 60 and Blade by 50. Equipping the
Greaves to complete the set removed the four bonuses. A Crusader's
Sword hit applied 83 points of fire weakness, which Umaril's death
script removed. See the Garlas save audits and the 2,440 passing
engine tests in `umaril-battle-abilities-integration-02`.

## The Priory epilogue

Sir Thedret recovered from his knockout when Bendu entered the
basement. Bendu told him of Umaril's defeat and reached epilogue
stage 20. Thedret stayed in the basement because three disabled
Aurorans still occupied his saved combat state.

On a cold load of the same stalled save, Thedret cleared combat,
selected his travel package, and used both doors to reach the
Priory grounds. He delivered all six speech parts and the gathering
cheered. Both quests stayed at stage 200 on a cold load, where
Thedret offered to follow Bendu. The save audit found that the active
controller had cleared while the older engagement records survived.
The final replay from the stalled stage-20 save cleared both owners.
`KnightsEpilogueCompletedWithCleanCombat` records both quests stopped,
Thedret alive, and no retained combat links. The engine gate passed
all 2,440 tests in `epilogue-combat-save-integration-01`.
Bendu used the restored fast travel to reach Anvil Main Gate from
the cold-loaded completed quest in `knights-epilogue-completed-cold-143`.
The clean finale save cold-loaded with both quests still stopped at
stage 200 and Thedret alive with no combat links. He accepted Bendu's
follow and wait commands and returned to his duties when asked.
`KnightsThedretReturnedToDuties` records that state in
`knights-finale-clean-cold-157`.

## Crusader's Gauntlets

Bendu recovered and wore the Gauntlets during the quest. An isolated
original-game comparison measured 50 points of Resist Disease while
equipped. The fork previously applied only their five-point
Restoration bonus. Equipped apparel now contributes Resist Disease
to the player value the melee disease check reads. The bonus is
rebuilt from worn inventory on cold load. The gear regression checks
equip, unequip, save reconstruction, and a disease roll affected by
the bonus. All 2,441 engine tests passed in
`gauntlets-disease-resistance-integration-02`.

## Carac overlook lightning

The overlook trigger locked the return door but skipped its three
scripted Shock Damage casts. The winning script directs one activator
to cast at three markers in its cell. The fork now launches the
authored projectiles toward those markers using its environmental
spell path. Bendu cold-loaded `KnightsCaracUpperHall`, walked through
the trigger, and continued down the overlook. The replay
`knights-carac-overlook-146` logged all three launches with their
authored targets. All 2,441 engine tests passed in
`carac-overlook-lightning-integration-02`.

## Crusader's Shield

The original game reported ten points of Reflect Spell with the
Shield equipped. In an isolated native combat fixture, an imp's
spell harmed the imp at 100 percent reflection and harmed the
player after the chance was set to zero. The fork now reads the
Shield's equipped bonus and redirects supported hostile elemental
and fatigue projectiles to their caster on a successful roll.

Two fork fixtures replayed the same Vanua ghost encounter. With
reflection disabled, the projectile damaged Bendu and drained
nine Fatigue. With a test base chance of 90 plus the Shield's
authored ten points, the projectile drained the ghost's Fatigue.
Its frost immunity prevented the returned Health damage. The
spell awarded no Destruction experience. The two saves and the
readback are recorded in `knights-shield-reflect-148`,
`knights-shield-control-149`, and `shield-fixtures`. All 2,441
engine tests passed in `crusader-shield-reflection-integration-01`.

## Wayshrine casting light

Arkay's blessing uses the Restoration model and the cyan
`SpellRestorationMedium` light from the winning effect record. The
fork now places that light at the altar and retires it at the end
of the model's casting sequence. The daylight and nighttime
replays in `knights-arkay-casting-light-158` show the basin brighten
and return to its prior appearance. The original particle plume
remains a visual difference.

The tested game executable has SHA-256
`9a79e55e4a36c55d0152ebeb7461be8f74c186ed411a4e5c4bc34f61a39bafab`.
All 3,365 component tests and 2,441 engine tests passed in
`wayshrine-casting-light-integration-02`.
