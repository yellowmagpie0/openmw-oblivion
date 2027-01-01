# Shivering Isles playthrough

Follow the authored campaign from the Niben Bay rumor to the succession
and return to Cyrodiil. Bendu is an escaped prisoner who investigates
the door, lets the guard handle the disturbance, and hears Haskill out.
The playthrough uses normal difficulty, game controls for movement and
activation, and the in-game journal and map. The replay driver steers
through player controls and saves checkpoints through the game menu.

## Current checkpoint

Both the Mania and Dementia courses returned to Niben Bay. Replays
623 and 624 cold-loaded the two endings on the final build. Both
retained *The End of Order* at 255, *The Prince of Madness* at 6,
one Staff, Sheogorath's Protection and Manipulate Weather.

The Kithlan-only, Anya-only and joint routes all completed accession
and reached *Retaking the Fringe*. Both command choices at Passwall
and both stronghold rescues passed. Each rebuilt Gatekeeper retained
the selected bonuses across reload. Both Fellmoor tribute choices
paid out, and guards fought in clear weather, fog and a thunderstorm.

These are linked playthroughs with branches replayed to their shared
quest state. Earlier sections record the failures seen on each build.
The final checks below cover the saved endings and the last branch
handoff. The outstanding waiting room and portal visual notes are
separate from quest progression.

## Final cold loads

Runtime SHA-256
`769a0a5cfc84e96de43ea900c1524279652508976bac71b24aaddcdd279f91d8`.

Replay 623 loaded `ShiveringIslesReturnedToCyrodiil504` and replay
624 loaded `ShiveringIslesUdicoCyrodiil604`. Both entered Tamriel
cell `006622` at the Strange Door. The earlier saves also recovered
the missing Gatekeeper abilities while Bendu was outside the Isles.
Both new saves matched their complete live snapshots.

- `ShiveringIslesColdEnding623` has SHA-256
  `4de766a9d78ff2d82750270ab48fd133a3808e07f5bc98420e084a6da308d4d0`.
- `ShiveringIslesColdEnding624` has SHA-256
  `7b97c36f77855255b451e73387d4e3b1d03c85e4d0859def0119829b6dd433f2`.

## Milestone D coverage review

The installed-data inventory through `DLCShiveringIsles.esp` has 390
winning quests. The master contributes all 62 records in the reviewed
`SE` quest namespace, comprising 35 playable quests and 27 helpers.
The helper exclusions retain their individual reasons in the
[editable inventory](../../scripts/data/oblivion_compat/coverage/Oblivion.esm.tsv).

Reinspection of the [two archived cold endings](#final-cold-loads)
found the court wrapper (`SE04Shell`) stopped at its flagged stage
210 after stage 200, and Ciirta's eye subquest (`SE11a`) at stage 100
with its own journal entry. Both earlier eye pickup saves still
have the subquest at 10. The later completion is verified on the
two ending saves. Disciple survival by route remains open.
Fellmoor sabotage (`SE39`) stays at stage 0 in both endings.
The campaign's defense and tribute give separate evidence.

The review now counts 19 playable outcomes, one quest with partial
progress (`SE39`), one with observation only (`SE36`, Hirrus) and
14 without play evidence. Those 14 cover Vitharn (`SE32`), smith
commissions (`SE30`), oddities (`SE38`), Brithaur (`SE35`), specimens
(`SE37`), Pyke (`SE34`), Bernice (`SE41`), Ushnar (`SE43`),
Tove (`SE42`), Ahjazda (`SE44`), Big-Head (`SE45`), Uungor
(`SE40`), Split (`SE46`) and the Hill of Suicides
(`SEHillSuicides`). A quest with an outcome can still have open
alternatives. The weather replay closes one such branch of `SE14`.
Other weather rolls, the next day's reset and Sheogorath's
Protection remain open.

The updated installed inventory is under
`build/evidence/b-01b1e0a2d8/d7-isles-inventory-02`. The earlier
inventory and independent save inspection, `archived-journals.jsonl`,
are under `build/evidence/b-01b1e0a2d8/d7-isles-inventory-01`.

## Playthrough milestones

The main course crossed into Dementia, defeated a Grummite archer on
the road, and walked through Crucible to Sheogorath's Palace. The fully
visible Haskill gave advice on Xedilian there. The audience completed
*Through the Fringe of Madness* at stage 200 and started *A Better
Mousetrap* at stage 8. `ShiveringIslesSheogorathCommission` in
`isles-dementia-road-retry-55` retains the two awarded quest items.
The fixed build read the Manual and advanced to stage 10.
`ShiveringIslesManualRead` in `isles-manual-activation-fixed-62` is
the first reading checkpoint. Bendu took the Palace exit and used
the Isles atlas to travel to the previously discovered Flooded Camp.
Bendu followed the road south, escaped the Grummite archer near
Xavara, and entered Xedilian at stage 15. Bendu activated all three Judgment
Nexuses and sounded the Attenuator. The Resonator completed *A Better
Mousetrap* at stage 200 and started *Baiting the Trap* at stage 5. The
countdown resumed through the same handoff on a cold load. Bendu cleared
the pursuing Grummites on the next attempt, activated the Resonator,
and used the pad to reach Kiliban. Both first-chamber choices reached
stage 15 and opened the exit. Both courses completed all three chambers
and reached Kiliban's reception rewards. The main save is
`ShiveringIslesBaitingKnightsTriggered` in `isles-xedilian-mania-second-91`.
The lethal save at the same handoff before the ambush is
`ShiveringIslesBaitingLethalRewards` in
`isles-xedilian-swarm-animation-fixed-90`. Fire Trap, Drop Keys, and
Ghost Illusion have each passed a cold replay on the repaired builds.
Bendu defeated all three Knights with Dawnfang and heard Kiliban's
warning. Both branches completed *Baiting the Trap* at stage 200.
Bendu reported the Knights and demonstrated Summon Haskill twice.
The main save `ShiveringIslesBothCourtsAssigned` in
`isles-summon-active-cold-116` has *Understanding Madness* at stage 10
with both court quests active. Begin *Addiction* by speaking to Thadon.
`ShiveringIslesBothCourtsGreymarchFirst` in
`isles-summon-greymarch-first-119` provides a second checkpoint for
the court order.

Bendu found Thadon painting in the Mania Garden and took Wide-Eye's
advice. The alternate save `ShiveringIslesKithlanDunrootAdvice` in
`isles-addiction-kithlan-121` reached stage 30 after using Voice of the
Emperor to gain Kithlan's confidence. Both advisors revealed Dunroot
Burrow. The main course defeated the Elytra outside Dunroot and entered
the Burrow after taking Felldew. The recovery branch earned a dose from
the replacement Elytra and entered as well. The main course reached Kelp
Fen at stage 45, cleared the Drone Tunnels, and reached the Chalice tower.
The main save `ShiveringIslesAddictionCompleted` in
`isles-addiction-road-recovery-139` has *Addiction* at stage 200 and
*The Lady of Paranoia* at stage 10. Bendu returned the Chalice to Thadon
in the House of Mania. Both severe withdrawal abilities reduce Health
and attributes. The final penalty survives a fresh process and clears
after another earned dose.

The Syl-first branch reached stage 90. Herdir caught up
after being stranded at a locked door, Ma'zaddha refused to talk, and
Caldana revealed the nighttime meeting. Bendu heard the conspirators
from the side street after their schedules recovered, then confronted
Ma'zaddha in Sickly Bernice's taphouse. Nelrene denied involvement.
`ShiveringIslesMazaddhaAppointmentDoorStillLocked` in
`isles-lady-mazaddha-appointment-155` retains the blocked appointment.
Bendu entered the house through the unlocked front door after the repair.
`ShiveringIslesBesideAppointmentBody` in
`isles-lady-appointment-legacy-recovery-159` retains the old body-discovery
stall. `ShiveringIslesFoundBodyWithoutReload` in
`isles-lady-appointment-corpse-warm-162` reached stage 92 by walking
toward the corpse. Bendu used its key, then took Nelrene's shortsword
and read Ma'zaddha's note in `isles-lady-appointment-corpse-diagnostic-161`.
Bendu confronted Nelrene with her shortsword. She named Muurine at
stage 110. Muurine confessed at the taphouse, then Syl sent Bendu
to the torture chamber at stage 130. Syl's switch worked on the
repaired build and the Syl-first course reached stage 200.
`ShiveringIslesLadyCompletedFromSylSwitch` retains that result.
*Addiction* remains at stage 5 on this branch.
The discovery replay reached stage 65 and recovered the next night.
`ShiveringIslesSecondNightMeetingComplete` in
`isles-lady-discovered-warm-158` retains stage 70 after both actors
walked to the rendezvous in one uninterrupted run. After recovering
the meeting, Bendu also tried refusing to promise Ma'zaddha immunity.
Ma'zaddha still asked him to come to the house at midnight.
The Addiction-first course verified that Anya withholds her testimony
when questioned without Herdir and speaks when he returns. Both
entered and left Ma'zaddha's home. Bendu then reached stage 55 by
questioning Ma'zaddha in the street. Bhisha revealed the rendezvous,
and Bendu heard the full conversation from cover. He promised
Ma'zaddha immunity in the taphouse, then obtained Nelrene's confession
before finding the evidence. Bendu entered Ma'zaddha's house after
the appointment repair and discovered the body. Bendu took the key,
shortsword and note, heard Muurine's confession, and reported to Syl.
Both court quests and *Understanding Madness* reached stage 200.
Bendu reported to Sheogorath, followed the northern road past the
Order obelisk and discovered Cylarne. The main course received Vika's
key and defended the main passage with Ulfri. Replays 252 and
258 completed the Altar of Despair battle and lit the Dementia torch.
On Kaneh's course, Bendu scouted both passages, took the Underdeep,
and witnessed Kaneh kindle the flame. The repaired warm replay
returned the last Dark Seducer to the altar while Bendu remained
inside. Bendu carried the flame to the Sacellum Arden-Sul and lit the
Mania Great Torch at stage 200.

`ShiveringIslesDementiaGateArrival` in `isles-dementia-crossing-52`
retains the first crossing. `ShiveringIslesManiaEntry` in
`isles-mania-key-48` retains the Mania crossing.
`ShiveringIslesBothGateKeys` in `isles-both-gate-keys-49` retains both
keys before the crossing.

`ShiveringIslesJayredKilledGatekeeper` in `isles-jayred-archer-54`
retains the bone-arrow branch's stage-150 checkpoint.
`ShiveringIslesTearsCollected` in `isles-relmyna-investigation-30`
retains the state before coating. The cold adventurer fight ledge
case is `ShiveringIslesColdFightThird` in
`isles-gatekeeper-ordinary-cold-31`. A subsequent cold load of
that checkpoint completed through combat. The current build repeated
that cold load in `isles-gatekeeper-cold-ledge-current-64`. Bendu
stood still and the four adventurers died, advancing the quest to
stage 10. See `gatekeeper-cold-ledge-current.json`. The ledge stall
has not recurred in the subsequent cold replays.

The waiting room beams and portal reload visuals remain open.

## The rumor and the Strange Door

The course uses the official GOTY `Oblivion.esm`, the Shivering Isles
archive-loader plugin, and the expansion's meshes, textures, sounds
and voices. Its input is the earned sewer exit from
`build/oblivion-compat/sewer-regression/focused-closure-01/exit/reload/course`.
The setup using the Knights finale lacked MQ01 stage 90. The sewer exit
had the required stage and an unstarted Niben Bay quest.

In `isles-niben-sewer-03`, Bendu waited 24 hours, read the rumor, selected
its quest marker and travelled to the Bay Roan Stables. Its
`ShiveringIslesNibenRumor` save contains stage 10 and the rumor journal
entry. The same entry and player position survived the cold load of
`ShiveringIslesBravilDeparture` in `isles-niben-bay-04`. The wait logged
nine base-game package diagnostics and still completed.
The crossing resumed from Bravil in `isles-niben-bay-05`. Bendu swam
to the island, discovered A Strange Door, and watched Gaius defeat
Belmyne. He asked Gaius what had happened and said he would go in.
The four parts of the gate speech played and the journal reached 20.

The earlier discovery route also works. In `isles-direct-discovery-21`,
Bendu left the sewers after midnight, travelled to Bay Roan Stables and
walked and swam to the portal during the same day. The save
`ShiveringIslesDiscoveredWithoutRumor` recorded stage 10 with discovery
entry 0 and the portal's discovery flag. The audited save and live state
are linked in `build/oblivion-compat/shivering-isles/direct-discovery.json`.

## Portal entry and return

The baseline stopped the door script at `SetPlayerInSEWorld`
when Bendu pressed Space at the ready portal. The stage-20 save
`ShiveringIslesPortalBlocked` retained Bendu in Tamriel, Belmyne dead
at Gaius's hand, and the realm flag clear.

The command now writes the existing saved realm flag and republishes
the associated bounty view. The original 1.2.0416 command at
`0050EA30` stores the truth value of the extracted integer in the
Player byte at `+0x116`. The pinned executable probe tested 14 cases
with the argument extractor stubbed. See `original-player-realm.json`
in `build/oblivion-compat/shivering-isles`.

`isles-niben-portal-fixed-06` loaded the blocked save. The same Space
activation crossed to Haskill in `SEGreetingRoom` and enabled the Isles
jail markers. `isles-niben-portal-roundtrip-07` cold-loaded that checkpoint,
returned through the opposite door and reentered the Isles. The realm
flag and five jail markers switched in both directions. The two bounty
balances, Belmyne's recorded death and the stage-20 journal survived.
The `portal-*.json` save audits are in
`build/oblivion-compat/shivering-isles`. Named replays are under
`build/bruma-integration/replay`.

The runtime matches the CMake-built game executable, SHA-256
`0d5933002404c94910051e62dad8cd8d238c602f63a5d499013f0817d9603925`.
All 2,441 engine tests passed in
`build/oblivion-compat/shivering-isles/player-realm-integration-03/verification.json`
on source fingerprint
`2063749e1bab84b064de376b9566ba875be86e3b705629fff09c122069b7d22b`.

## Seated dialogue and the choice to return

Using chair `05C401` seated Bendu correctly, but aiming at Haskill
selected the book on the table. In `original-isles-haskill-08`,
ordinary Space from the equivalent chair began Haskill's greeting.
Console setup in that isolated original probe established stage 20
and placed the player in the room. The original interaction setting
`fActivatePickSphereRadius:Interface` is 16. The fork approximates
that reach along the view ray for a visible actor surface when the
ordinary ray finds no interactable target.

An increased activation distance isolated the problem in
`isles-haskill-radius-control-09`. The normal-distance replay
`isles-haskill-focus-fixed-10` cold-loaded the original seated save,
focused Haskill and opened the introduction through Space. Bendu
asked about the people outside, heard the offer, declined, and left
for Cyrodiil. The stage-40 saves preserve the refusal response
`05E372`. In `isles-haskill-return-cold-11`, Bendu cold-loaded the
Cyrodiil save, reentered through the Strange Door, sat again, and
heard Haskill ask if he had changed his mind. Both answers were
available.

The diagnostic run reached 201 after accepting the offer. It
repeatedly logged the unsupported `SetActorAlpha` and left Haskill
standing at the scene after the room opened. Its
`ShiveringIslesHaskillFadeBlockedControl` save preserves that behavior.

All 2,441 engine tests passed in
`build/oblivion-compat/shivering-isles/haskill-actor-focus-integration-01/verification.json`.
The runtime SHA-256 is
`6aee049668cc1a0affac9c18be908601c1609de1c7fde7af50b3b9a84863f7c8`.

## Haskill's departure

The previous engine skipped Haskill's fade and the subsequent move
to marker `01444D`. The original 1.2.0416 command handler at
`0050D680` clamps its float argument to the opacity range before
sending it to the actor process. The fork applies it as an opacity cap
alongside existing visibility rules and saves the actor's value.

Bendu accepted after returning, watched the scene, and stood using
Space in `isles-haskill-fade-fixed-12`. In
`isles-haskill-fade-recovery-13`, the same executable cold-loaded
`ShiveringIslesHaskillFadeBlocked` from the previous engine and
completed the pending departure without repeating dialogue. Both
save audits agree with their live states on Haskill's move to cell
`012F55`, his reduced opacity, and quest stages 201 and 5. See
`haskill-fade-normal.json` and `haskill-fade-recovery.json` under
`build/oblivion-compat/shivering-isles`.

The runtime SHA-256 is
`cdce0dfe9d2ed5ed47f473d2a1253cf131ea5bfc3496341b8783cbf88142a655`.

## The Fringe atlas

Bendu tracked Through the Fringe of Madness, but the world map showed
Skingrad and placed Bendu's arrow in Cyrodiil. The map now selects the
authored atlas when entering an exterior. The Fringe `011F7B` inherits
the Isles atlas from `SEWorld` `009F18`. Player, place, and quest markers
use that atlas's worldspace and bounds.

`isles-fringe-atlas-cold-14` cold-loaded the baseline save from the
Fringe. `fringe-atlas-cold.jpg` shows the Isles atlas and
`fringe-atlas-objective.jpg` shows the tracked objective after selecting
Show objective. `isles-fringe-atlas-roundtrip-15` crossed to Cyrodiil and
back through both ordinary portal activations in one session. Its
`cyrodiil-atlas-return.jpg` and `isles-atlas-reentered.jpg` show the atlas
and player position change in both directions. The runtime SHA-256 is
`526b56b7a7855df40e2e06c7e6c9a6e17f048d52bdab802b23f69b39b17f67bf`.

## Gaius's warning

In `isles-niben-no-rumor-18`, Bendu left the sewer without waiting, but
fast travel crossed midnight and produced the rumor before he reached
the island. Gaius again defeated Belmyne. Bendu asked about the door,
chose “Maybe I'll stay out here,” and heard Gaius endorse the decision.
The gate speech played across the conversation and its aftermath.
On reconsidering, Bendu got Gaius's follow-up greeting and entered
normally. The `ShiveringIslesGaiusDeclined` and
`ShiveringIslesEnteredAfterGaiusRefusal` saves preserve both positions
at stage 20.

## Jayred's forced sneak flag

Jayred's script `012069` stopped each frame at `GetForceSneak`, before
checking for his arrival at the Gardens of Flesh and Bone. The getter
and setter now share a saved actor movement flag. The
original 1.2.0416 probe tested 28 cases at `0050C330` and `0050C390`
with actor lookup and argument extraction stubbed. See
`original-force-sneak.json` in `build/oblivion-compat/shivering-isles`.

`isles-passwall-sneak-fixed-17` cold-loaded the Passwall save and ran the
same script without the missing-command diagnostic. The engine speech
test also exercises the setter, getter, resulting movement flag, and
continuation to the next command. All 2,441 engine tests passed in
`build/oblivion-compat/shivering-isles/fringe-engine-integration-01/verification.json`.
Jayred's garden escort and combat follow still need the campaign replay.

## The Gatekeeper's essential status

The Orc Captain's script `019F70` halted at `IsEssential`, ahead of
both its protection check and its combat setup. The script now reads
the existing actor flag, including the same base overrides that
`SetEssential` writes. The original 1.2.0416 probe exercised 16 cases
through handler `00506CC0` with actor classification and base lookup
stubbed. See `original-isessential.json` under
`build/oblivion-compat/shivering-isles`.

In `isles-gatekeeper-essential-fixed-19`, the game cold-loaded the
affected Passwall save. The Captain made all eight Gatekeeper bases
essential, began combat as Bendu came into range, and issued the
early orders. The same executable also reached the authored locked-gate
journal entry through Space. The combat remained stalled at the first
adventurer's turn and the scene's temporary healing spell was deferred.
The baseline saves capture those states for recovery tests.

The runtime SHA-256 is
`397b4eecc01f5d1e1c8850b3383be9c2046c09d791b199289fb41d9a8286a678`.
The engine test evidence above covers both script changes.

## Waiting during the fight

In the original 1.2.0416 probe `original-isles-gatekeeper-20`, console
setup placed the player at the approach and established the same
quest stage and Gatekeeper reference. With the game unpaused, the
fight advanced to stage 10 and the Gatekeeper lost essential status.
`native-completed-verified.jpg` records the result.

The Captain's authored wait branch stops the fight once time actually
starts advancing. The fork now exposes that condition to ObScript.
The original handler `00505D90` checks whether the signed Player rest
counter at `+0x590` is positive. The six-case executable probe is
`original-is-time-passing.json` under
`build/oblivion-compat/shivering-isles`.

`isles-gatekeeper-wait-recovery-23` cold-loaded the stalled fight.
Opening the wait menu left the adventurers alive. Confirming a
one-hour wait ran all four authored deaths, cleared the Gatekeeper's
essential status, and advanced the journal to 10.
`gatekeeper-wait-recovery.json` reconciles the resulting save and
live state. This replay used runtime SHA-256
`edcad16fffed2867b3c92505de6ac92f1a171315f1acbe0ede3ef9c3a5125b49`.

## The ordinary adventurers' fight

Mobile fighters can turn in place when an opponent is within reach.
An authored pathgrid can also guide a pursuer toward the target's floor
when the mesh projects its destination onto another storey. The damage
resolver now admits the Gatekeeper's innate restoration, applied in the
actor's Health update. The captain's scripted Ability applies temporary
Fortify Health and continuous Restore Health, with ownership carried
in the save. In the original 1.2.0416 game probe
`original-isles-ability-26`, the Gatekeeper's 80 base Health remained
80 during the ability, current Health rose to about 1080, a duplicate
grant did not stack, and removal returned current Health to 80.

In `isles-gatekeeper-ordinary-29`, all five scripted grants were
present in the mid-fight save with their +1000 Health modifiers.
Bendu watched without intervening and the journal advanced through
combat. The cold reload from the mid-fight save then stalled after
two deaths. `isles-gatekeeper-cold-control-35` loaded that later
checkpoint and the fight finished without player intervention.
Its save and live-state audit confirms stage 10, four downed
adventurers, all eight Gatekeeper variants clear of essential status,
and the living Gatekeeper at 80 Health with the temporary modifier
removed. See `gatekeeper-ordinary-midscene.json` and
`gatekeeper-ordinary-cold-control.json` in the Shivering Isles
evidence directory. The runtime SHA-256 is
`62c88964b9b07128030cf80000edd0c8bcf4261792903b617e599d6f28097458`.
The two broader engine build attempts stopped under memory pressure
while compiling the tests. Later engine runs passed. Replay 64 cleared the ledge case.

## The Gatekeeper's weaknesses

Bendu deferred Jayred's offer, revisited the topic, accepted, and
received a lockpick. `ShiveringIslesJayredEscortBegins` records stage 60.
After a cold load on the trail, Jayred led him to the gate, voiced the
lock prompts, and entered after Bendu picked it open. Running ahead
into the courtyard drew its defenders while Jayred was outside. In
`isles-jayred-escort-replay-33`, Bendu crossed the gate and stayed
beside the entrance. Jayred found the bones, returned to Bendu,
and advanced the quest to stage 80 when asked about the arrows.
Bendu waited outside, returned to Jayred, and took the twenty level-one
arrows at stage 90. Jayred equipped his share, followed Bendu out of the
house, and mirrored his crouch and stand inputs.
In `isles-jayred-wait-order-42`, the numbered wait reply ran
`08E4F1` and wrote `FollowWaitToggle=2`. Jayred still followed
Bendu out of the house on package `0120D3`. The saved
`ShiveringIslesJayredIgnoredWait` is a baseline for that branch.
The isolated original 1.2.0416 probe `original-isles-jayred-50`
set up stage 90 for the dialogue. The actual Wait here reply selected
package `0120D4` and Follow me restored `0120D3` without further
package evaluation commands. In a separately positioned combat setup,
Jayred drew his Iron Bow and applied the bone-arrow weakness to the
Gatekeeper, lowering Resist Magic to 25 while retaining his twenty
arrows. See the package and combat screenshots in that run.

In the original 1.2.0416 probe `original-isles-weakness-37`, the
Gatekeeper's ability `055738` lowered Resist Magic from 75 to 25 and
dealt an initial Health pulse. Removing his innate regeneration exposed
the continuing damage, about eight Health per second. The fork applies
an initial pulse and integrates the damage and restoration rates over
simulation time. The quest script owns the removal time.

In `isles-bone-arrow-weakness-39`, the ordinary bow release hit the
Gatekeeper from the approach and invoked the bone-arrow script. The
active save recorded 70.42 Health, 25 Resist Magic, and nineteen arrows
remaining. After a cold load in `isles-bone-arrow-weakness-cold-40`,
the script removed the effect and the Gatekeeper returned to 80 Health
and 75 Resist Magic. The `bone-arrow-weakness-active.json` and
`bone-arrow-weakness-cold-expired.json` audits match the saves to their
live states. This was runtime SHA-256
`dd6b077f1da05eaf6b00c0ee9c671dcc726533083c1d71ac25377d82d841655b`.
Jayred acquired the Gatekeeper as his target at follower disposition
100. His Iron Bow stayed unequipped because the ranged combat path
admitted only weapon-capable creatures.

Interruptible Follow and stationary packages now reevaluate conditions
that read script variables. In `isles-jayred-wait-fixed-53`, the Wait
here reply selected `0120D4`. Jayred stayed inside while Bendu left.
Bendu returned, chose Follow me, and Jayred resumed `0120D3` and
crossed the door behind him. A cold load of the affected save in
`isles-jayred-wait-cold-fixed-56` selected the stationary package at
Jayred's saved position outside. The `jayred-fresh-*.json` and
`jayred-restored-wait.json` audits record the package and actor cell.

Native NPC archers can now equip their bow and use compatible
pre-equipped ammunition. In `isles-jayred-archer-54`, Jayred cold-loaded
with a directed combat target, equipped his Iron Bow, and used the
script-equipped gatekeeper arrows. His first hit applied the weakness.
The saved fight recorded 51.96 Health and 25 Resist Magic, and Jayred
retained twenty arrows. The death callback credited Jayred and the
quest advanced to stage 150. See `jayred-first-arrows.json` and
`jayred-gatekeeper-death.json`. The runtime SHA-256 was
`37108995e09d1734156348361dc6435076f4c48018a15b9bb94d198b5b97b581`.
All 2,441 engine tests passed in `jayred-engine-01`.

On the other branch, Dredhwen told Bendu where to find Relmyna
(stage 20). Relmyna refused his request and directed him to Nanette
(stage 25). Bendu read the letter upstairs after Relmyna left the room,
leaving it on the table. The read action advanced the journal to stage 30.
In `isles-nanette-clue-41`, Bendu cold-loaded the stage-25 refusal,
walked to Nanette's house, and asked about the Gatekeeper. At
disposition 42 she withheld the secret. Voice of the Emperor raised
her disposition by 30. Her response `08E4F8` explained the nightly
visit and advanced the quest to stage 30. `ShiveringIslesNanetteClue`
and `nanette-clue.json` record this route without reading the letter.

From off the road, Bendu saw Relmyna arrive in the 11 p.m. to 2 a.m.
window, heard the scene, and reached stage 130. Aiming at the exposed
corner of the cloth at her feet allowed ordinary activation. The journal
advanced to 140 and added three doses of Relmyna's Tears.

The completed crying animation previously kept Relmyna in a scripted
pose while her inn package tried to walk. The package exhausted its
retries at the gate. In the isolated original 1.2.0416 probe
`original-isles-relmyna-58`, the authored scene advanced from the
final crying beat, the idle finished, and Relmyna walked under
package `01A16C` toward the inn. The fork now finishes selected
idles and restores only their remaining playback. Older saves that
exhausted the route during a finished idle retry the path once.

In `isles-relmyna-fresh-idle-60`, the stage-30 witness save played
both crying gestures and produced the stage-130 update. Relmyna then
walked away, about 510 units from the earlier stalled position at the
`ShiveringIslesRelmynaWalkingToInn` checkpoint. In
`isles-relmyna-stall-recovered-61`, the affected stage-140 save
restarted the same inn package and reached The Wastrel’s Purse. The
`relmyna-new-scene-return.json`, `relmyna-return-old-stall.json`,
`relmyna-stall-recovered.json`, and `relmyna-inn-arrival.json` audits
record the fresh and cold cases. All 2,441 engine tests passed in
`relmyna-idle-engine-02/verification.json`. The
in-progress save in `isles-relmyna-midgesture-65` captured the
final gesture at 0.087 completion. Its cold replay
`isles-relmyna-midgesture-cold-66` finished the idle, advanced to
stage 130, and walked about 510 units under the inn package. See
`relmyna-midgesture-input.json` and `relmyna-midgesture-resumed.json`.
The cold recovery runtime SHA-256 was
`ad39254ed648e0874b199fe3a9a162790dd69c73ba6d3705b541c225c79ea76d`.

Attempting to use the Tears on the equipped axe left all three doses
in inventory with no weapon coating. The original game also offered
to poison the next bow shot in `original-isles-tears-38`. A coated
iron arrow reduced the original Gatekeeper's Resist Magic from 75 to
0 and Resist Paralysis from 100 to 0. His Health remained at about
78.18 after the shot, with the earlier regeneration gone.

The fork now consumes one dose after confirming the coating. On melee
contact the script fires once after the coating is spent. A bow
transfers the dose to the released arrow, which retains it in flight
through native save schema 125. The authored script removes the two
innate abilities, and both removals survive a save. This covers
effects whose scripts act at application.

In `isles-tears-sword-cold-45`, a sword coating saved in a prior
process survived load and stripped both abilities on the first landed
blow. Bendu died during the subsequent exchange. In
`isles-tears-bow-46`, Bendu coated a bow, fired a standard iron arrow,
and quicksaved in flight. Both the uninterrupted impact and the cold
load in `isles-tears-bow-flight-cold-47` applied the script once. The
cold save showed 78.70 Health, zero magic and paralysis resistance,
two remaining doses, and no remaining projectile. The `tears-*.json`
audits in the Shivering Isles evidence directory match these saves to
their live states. The cold run used runtime SHA-256
`7aba51b8ae8548b432e62a2b48e5cac1ceab3960d0b53e6f8f24f894fe27f960`.

All 3,365 component tests passed in `tears-poison-components-02`,
all 646 Python tests passed in `tears-poison-python-integration-03`,
and all 2,441 engine tests passed in `tears-poison-engine-01`.
After the poisoned bow hit, Bendu used Flare from the approach and
finished the Gatekeeper with the salvaged steel longsword. Normal
combat credited Bendu and reached stage 150. The Gatekeeper's corpse
held both keys. Taking only the Key to Dementia reached stage 161.
Haskill gave directions to New Sheoth, and the Dementia gate granted
Blessing of Dementia (`08F024`) and reached stage 190. Taking only
the Key to Mania on a cold replay of stage 150 reached stage 160.
The Mania gate granted Blessing of Mania (`08F023`) and also
reached stage 190. Taking both keys on a third replay reached
stage 162 and played Haskill's guidance. See `dementia-entry.json`,
`mania-entry.json`, and `both-keys.json` for the checkpoint audits.
`gate-branch-ownership.json` records the key and blessing in each save.

## Sheogorath's commission and the Manual

Bendu heard Sheogorath's commission in the palace, completing the
Fringe quest at stage 200 and starting *A Better Mousetrap* at 8.
The audited save retained the Manual and Attenuator. Haskill remained
visible and answered the question about Xedilian. See
`sheogorath-commission.json` in `build/oblivion-compat/shivering-isles`.

The Manual's OnEquip uses Activate to open the book. The fork used to
send another OnEquip during that default action, hitting the script
depth limit on each reading. The default action now suppresses the
event on the same book while reading it. In the isolated original
1.2.0416 probe, clicking the Manual in inventory opened the book,
advanced stage 8 to 10, and kept the copy. The original probe images
are `manual-original-*.jpg` under `original-isles-relmyna-58`.

The cold fork replay `isles-manual-activation-fixed-62` opened the
book, paged forward, closed it and opened it again. Each reading sent
one depth-1 event, the first added the stage-10 journal entry, and
the save kept both quest items. The runtime SHA-256 was
`4821f7408dfeab9daad54b45f2c1860e1a69c2911940d34e477b392982590f8f`.
See `manual-fixed-read.json` and the 2,441 engine tests in
`manual-activate-engine-01/verification.json` on source fingerprint
`23be80123f6449d4052117bb99a587fabb5b9f1ea96750c6508cbab6d47b1fdd`.

The alternative is to ask Haskill about Xedilian and follow the
Reactivated topic. The voiced answer set stage 10 in
`isles-haskill-xedilian-advice-63`. The save kept both tools and the
Manual had no inventory script state yet. See `haskill-xedilian-advice.json`.

A separate replay took the atlas from the Palace Grounds to Flooded
Camp. The save places Bendu in the exterior cell at the discovered
marker. See `flooded-camp-fast-travel.json`.

## Xedilian's vestibule

Bendu reached Xedilian from Flooded Camp, crossed the exterior bridge
and used the entrance. The approach advanced the journal to stage 15.
See `xedilian-entrance.json`.

The button visibly opened the first metal gate, then each world
frame failed as a nearby authored Grummite corpse entered physical
processing. Its rotation matrix had determinant about 0.999827.
The renderer validated that animation local as a finished rigid body
pose during initial admission. Native source capture now uses the
controller locals from the first admission, and the existing
physical handoff projects the composed rotation to a rigid pose.
The debugger evidence is in `xedilian-vestibule-nonrigid-stack.log`
and `xedilian-vestibule-nonrigid-actor.log`.

In original 1.2.0416, the button opened the gate and ordinary forward
movement reached y=9852.95 on the stairs. In the fork, the fresh
replay opened the same gate with the button and walked onward. A
cold load of the previously stalled save also admitted the corpse
and walked down the stairs, then back through the open gate. See
`xedilian-passed-vestibule.json`,
`xedilian-vestibule-stall-recovered.json`, and
`xedilian-open-gate-cold-roundtrip.json`. The runtime SHA-256 was
`b127493a9b5038f7b99bb0826a366efc389d3de3904899b99aae7a69fee46533`.
All 2,441 engine tests passed in
`xedilian-physical-source-engine-01/verification.json` on source
fingerprint `ceacbb0a4ffd3a8dfbcadab74f52dbe46ea767d696586a32d6bb3aa74c2149eb`.

A cold load of `ShiveringIslesPassedVestibule` opened the Cyrodiil atlas
under the Xedilian title. The map now uses the restored Isles realm to
select the atlas when an interior checkpoint has no exterior selection.
The same save opened the Isles atlas, listed the discovered Isles travel
destinations, and switched to the Xedilian local map and back. Screenshots
are in `isles-xedilian-atlas-fixed-71`. The runtime SHA-256 was
`b48373f2ecadb8def10f559b1219ec3a2bef984ed9770994ad83aacdb4a0ff8d`.
All 2,441 engine tests passed in `xedilian-atlas-engine-01/verification.json`
on source fingerprint
`7755b158d9e6fbb8a9027555f0c572dfb31abc785ecdd7a8d75fdd4d0db5e615`.

## First Judgment Nexus

Bendu defeated the archer and shaman, then looted the Crystal Staff
from the shaman. Its inventory script consumed the staff, added a
Focus Crystal, and advanced *A Better Mousetrap* to stage 20. The
first Judgment Nexus consumed the crystal, advanced to stage 25,
and opened its linked gate. Bendu walked through the gate. See
`xedilian-first-focus-crystal.json` and `xedilian-first-nexus.json`.

In the same dungeon, a cast requested immediately after the previous
cast completed could inherit its final animation frame and be
rejected. The previous cast's remaining playback is now cleared before
the new cast binds. Using the same approach save and repeated normal
cast input, `isles-xedilian-cast-baseline-72` recorded three rejected
Heal Minor Wounds casts across four releases. `isles-xedilian-cast-fixed-73`
recorded four starts and four successful releases with no rejections.
The fixed runtime SHA-256 was
`deb5f5105a61f53c622c8b6982460e834ad9e5bdeed82f73df1225824e00dced`.
All 2,441 engine tests passed in `xedilian-cast-engine-01/verification.json`
on source fingerprint
`b40d3b99bb54e28bf90db0e4cb80e4ebc2f6d0f108c2b39b7c493ed727b6aa4f`.

## Trapped floor, Grummites, and second Judgment Nexus

Bendu followed the opened gate, pushed the treasure-room button, and
fell into the lower passage. The floor changed from z=-223 to the
lower passage around z=-825 while the journal stayed at stage 25.
`xedilian-treasure-floor-lower-passage.json` records the checkpoint.

Three ordinary sword swings in the lower staircase fight previously
produced no contacts. The Whelp's innate Water Healing was treated as an
unsupported passive actor-value ability, so melee rejected both directions
and the creature blocked the stairs. The resident actor update now runs
the authored Water Healing script's start, update and finish events.
Its two regeneration spells use the existing continuous health update.
The frost resistance and fire weakness now load through the usual passive
ability path. In original 1.2.0416, an isolated Whelp fixture had 50 frost
resistance, -25 fire resistance, and lost health to a normal steel longsword
strike. It held at 13.01 Health during the dry indoor observation. See
`original-isles-grummite-74/grummite-original-{actor-values,sword-contact,indoor-health}.jpg`.

On a cold load of `ShiveringIslesSecondNexusStairBlock`, the Whelp and
Bendu both landed normal melee hits. Bendu killed it with four sword
strikes and walked up the staircase. The death ran the Water Healing
finish event. An outdoor replay at Xavara showed a Grummite regain Health
in the rain after a normal Flare hit. A cold load of the wounded save
resumed the same scripted effect and reached full Health. See
`grummite-stair-{legacy,recovered}.json` and
`grummite-rain-{wounded,recovered,cold-recovered}.json`.

The crystal-bearing shaman also refused sword contacts after the Water
Healing fix. Its winning nested leveled list leads to 100 castable spells
and one ability skipped by original leveled transfer. The contact resolver
now follows those lists before deciding whether they can grant contact
effects. Four regular sword strikes killed the shaman on a cold load of
`ShiveringIslesSecondShamanMelee`. Bendu took its Crystal Staff and reached
stage 30, activated the second Nexus at stage 35, and used the door to the
Halls of Judgment. See `shiveringislessecondfocuscrystal.json` and
`shiveringislessecondnexus.json`. The combined runtime SHA-256 was
`806d34c786ff704b9f4809814399c6cedb65cc7c55d88de6e4216086c5390722`.
All 2,441 engine tests passed in `xedilian-grummite-engine-02/verification.json`
on source fingerprint
`c0c0540c6872d4fa1237702b2291e64027edec694983258c3421491782bedd35`.

## Third Judgment Nexus and the Resonator

The third shaman's Crystal Staff used an inventory-event script with a
local variable, so the staff resolver rejected the weapon. Staff casting
now accepts scripts limited to inventory events. The level-one staff fired
normal 10-point shock bolts on a cold replay. An isolated equipment fixture
showed the highest-level variant hit Bendu and a nearby Whelp for 30 points
each, spending one charge cost for the shot. The original 1.2.0416 fixture
also showed the shaman firing its staff. That observation included a Whelp
attack, so it establishes staff use and supplies no isolated damage value.
See `isles-xedilian-staff-fixed-80`, `isles-xedilian-staff-area-81`, and
`original-isles-crystal-staff-79/staff-stock-observation-*.jpg`.

Flare previously retried a faulting projectile impact every frame against
the shaman's spell absorption. A hit now rolls absorption once, consumes
an absorbed projectile, and credits the spell cost to the target's Magicka.
In an isolated durability fixture, three of five normal Flare casts were
absorbed. Two landed for 6.855 Health each and awarded Destruction progress.
See `xedilian-shaman-absorption-witness.json`.

Bendu defeated the shaman in ordinary sword combat, looted its staff, and
returned the crystal at stages 40 and 45. Using the Resonator played the
Attenuator sound and advanced the quests to 200 and 5. A cold save made
with 4.229 seconds remaining advanced both quests once, enabled Kiliban,
and played the Resonator and energy animations. See
`xedilian-{thirdfocuscrystal,thirdnexus,resonator-countdown,resonator-cold-activated}.json`.
The runtime SHA-256 was
`9ca5fb26afb41a5f116a9239e509bd571f4dd0dba9ced0b9b3e997a3ed17c8df`.
All 2,441 engine tests passed in
`xedilian-crystal-staff-engine-01/verification.json` on source fingerprint
`d12021a6991da61ea559510a3161ef32936c44e7c9cebd778fcccd1d516ddefe`.

## Kiliban and the first observation chamber

After clearing the Resonator room, Bendu activated the Resonator at full
Health and used the newly accessible pad. Kiliban's greeting, the briefing,
and crossing between the observation switches led to stages 10 and 12.
`ShiveringIslesBaitingBeforeFirstChoice` preserves both available switches.
Giant Gnarl grew, chased the adventurers and faded. Lewin survived the
illusion and the other two moved toward chamber two. Bendu followed
through the gate and used the next pad. See
`xedilian-resonator-survived.json`, `xedilian-baiting-before-first-choice.json`,
and `xedilian-baiting-before-second-choice.json`.

Gnarl Swarm exposed three separate failures. The adventurers' StartCombat
calls against three disabled Gnarls aborted the script before it could
signal the swarm. The original 1.2.0416 StartCombat returns successfully
when either actor lacks a process. The fork now accepts that case for an
authored disabled actor and still rejects invalid references. The eleven
small Gnarls are disabled persistent creature references, so their GameMode
scripts now run under the same rule as disabled persistent objects.
Finally, Gnarl models supply side power attacks and named backhand variants.
The animation resolver now uses these authored clips when the canonical
groups are absent.

An isolated original-game fixture accepted the normal Gnarl Swarm switch
and reached stage 15 with GnarlCount 11 and Lewin slain. See
`original-isles-gnarl-swarm-87/swarm-original-journal.jpg`. In the fork,
the old stalled save advanced past all three StartCombat calls, all eleven
Gnarls enabled, and the saved fight with no contacts resumed through
ordinary attacks. All eleven died, the quest killed Lewin, stage 15 was
set, and the second observation gate opened. See
`xedilian-baiting-gnarl-combat-block.json`,
`xedilian-dementia-swarm-active-no-contacts.json`, and
`xedilian-gnarl-swarm-cleared.json`. The runtime SHA-256 was
`d318ba07855aa0405d4f890fd37dfe4e6b49b60e07499c21f86a640f6d4b9d7a`.
All 2,441 engine tests passed in `xedilian-swarm-engine-02/verification.json`
on source fingerprint
`8459fd78dd38fe3f9c6425212610916635a4ea362e48451303fe294bdd267fdd`.

## Second and third observation chambers

The main course used Drop Keys and reached stage 20. Ghost Illusion
advanced from stage 47 to 50, and Kiliban led Bendu to the reception
chamber at stages 55 and 60. The lethal course used Fire Trap, which
killed Syndelius, and Raise the Dead, which killed Grommok. That route
also reached Kiliban's rewards. Both routes received Grommok's Journal
and the time-appropriate leveled blade. See
`xedilian-baiting-{drop-keys-cleared,ghost-illusion-cleared}.json`,
`ShiveringIslesBaitingLethalRewards` in
`isles-xedilian-swarm-animation-fixed-90`, and
`ShiveringIslesBaitingKnightsTriggered` in
`isles-xedilian-mania-second-91`.

Fire Trap originally skipped both Hunger statues' Entropic Bolts while
the rest of the scene still advanced. Static casters now launch the
authored instantaneous area fire spell using the existing projectile
path. The area applies at the impact or at the target marker when the
marker supplies no collision shape. On a cold replay of the second room
after Giant Gnarl, both statues cast, both bolts hit the two adventurers
for the authored one point each, and the scene reached stage 20.
See `xedilian-baiting-fire-bolts-verified.json` and
`isles-xedilian-fire-projectile-fixed-92/console.log`. The runtime
SHA-256 was
`cb81143ee9f4b4d9e41d13d60bc4e08d7ee22a766b3ad4ca75bb30475d7d8bcd`.
All 2,441 engine tests passed in
`xedilian-fire-projectile-engine-01/verification.json` on source fingerprint
`b3a9b59aab39d12a049c162aac2b86a7dfffc2fc6c495d2a0eeeb549e4db5a5b`.

Ghost Illusion's crouched-madness animation uses the compressed spline
offset 65535 to mark absent channels, even though the shared pool holds
78,144 values. The renderer read those channels as animated data and
sent nonfinite scale into the skeleton. Absent channels now use their
authored default when present. A cold replay played Grommok's recovery
and reached stage 50 without the previous frame errors or culling
warnings. A cold Drop Keys replay also played the falling keys and
reached stage 20 without the previous culling warnings. See
`xedilian-baiting-ghost-recovery-verified.json` and
`isles-xedilian-dropkeys-spline-fixed-101/console.log`. The runtime
SHA-256 was
`e19a17a3a416660b192c59baa184886fae7180e8ca1dfb4ca51690e3a3b376fa`.
All 3,365 component tests and 2,441 engine tests passed in
`xedilian-ghost-spline-checks-01/verification.json` on source fingerprint
`b514190806fa4301e3a2649d709d9c9fb38a9f89e55f3103b2d9e323a3bdff34`.

## The Knights of Order ambush

Walking out of reception enabled three leveled placements, but their
list used an NPC template and the placement path only accepted creature
templates. The placement now validates the template and eligible
actor types before drawing. Its saved identity uses the selected actor
with the template's script and factions. An isolated original 1.2.0416
fixture with the authored trigger active showed three hostile Knights
at the sealed door. See
`original-isles-knights-99/stock-knights-at-door.jpg`.

On the main course, a cold load of the old blocked save selected the
level-one Knight at all three placements. All three attacked with the
authored swords and resumed combat from a new save with their chosen
identities and equipment. The lethal route also enabled all three
through its ordinary reception exit. See
`xedilian-knights-materialized-cold.json`,
`isles-xedilian-knights-restore-104/console.log`, and
`isles-xedilian-knights-lethal-105/console.log`. The runtime SHA-256 was
`6a3b8734e5a3fac6c026f6b1dd2c1157bcf53a0de3bb8fdff327fabc2879c174`.
All 2,441 engine tests passed in
`xedilian-knights-npc-template-engine-01/verification.json` on source
fingerprint
`3e0e8f681df722e75b26d747c47fdf0ae72b8972820c345e2086a21f82254ea8`.

## Dawnfang and the return from Xedilian

Dawnfang's touch enchantment combines fire with the zero-duration
Nourish Blade script. The melee resolver now admits that combination
and runs the script's start and update with fresh locals after the
charged hit commits. An isolated original 1.2.0416 fixture showed a
nonlethal hit reducing the Knight's Health and the weapon recording
two kills after later fatal strikes. See
`original-isles-dawnfang-106/dawnfang-original-nonlethal.jpg` and
`original-isles-dawnfang-106/dawnfang-original-counter-value.jpg`.

Bendu cold-loaded the checkpoint before the approach, struck each
Knight with the earned blade, and spent five charge per contact.
After three kills, the saved Nourish Blade counter was three and the
Knight scripts opened the exit at stage 70. Kiliban's explanation
completed the main route at stage 200. Bendu rested and left through
the unlocked door. The lethal route defeated the same ambush with
the steel sword and also heard Kiliban's explanation at stage 200.
See `xedilian-dawnfang-knights-cleared.json`,
`xedilian-baiting-main-complete.json`, and
`xedilian-baiting-lethal-complete.json`. The Dawnfang runtime SHA-256 was
`22a342054feff570629f2ef472cfebf82f25e2cf1607e6e36a9e4cb6d5d8523e`.
All 2,441 engine tests passed in
`xedilian-dawnfang-contact-engine-02/verification.json` on source
fingerprint
`c0cf49eb868de7a597a17787b149dc845364f63c1a1625d18ff0ab72caa1c9a4`.

## Summon Haskill and the court assignments

Bendu defended himself on the road from Xedilian and travelled to New
Sheoth Palace once the fighting had ended. He reported the Knights and
the restored ruin to Sheogorath through dialogue. The audience awarded
Summon Haskill. The earned starting save is
`ShiveringIslesSummonHaskillGranted` in
`isles-xedilian-dawnfang-verified-110`.

The power uses its native self-cast release and the authored five-second
script. The compiler resolves its bare elapsed-seconds query, and the
effect saves its remaining time alongside its script locals. Friendly
player greetings triggered by Ambush packages now account for both
actors' collision bounds. In an isolated original 1.2.0416 Palace
fixture, Haskill walked around the throne and greeted the player at
about 180 units of separation. See
`original-isles-summon-throne-113/throne-stock-haskill-coordinates.jpg`
and `throne-stock-player-during-greet.jpg` in the same run. The repaired
fork opened the authored greeting from the corresponding position.
Haskill can still be partly hidden behind the throne during that view.

`ShiveringIslesFirstSummonActive115` saved a released cast and an active
effect with 4.408 seconds remaining. The cold load in
`isles-summon-active-cold-116` resumed the first greeting and finished
the effect once. Bendu returned to Sheogorath, summoned Haskill again,
and asked about Jyggalag and the Greymarch. The resulting save has
*Understanding Madness* at stage 10, *Addiction* at stage 5, and *The
Lady of Paranoia* at stage 10. The alternate Greymarch-first dialogue
order reached the same assignments. See
`summon-haskill-active-115.json`,
`summon-haskill-both-courts-assigned.json`, and
`summon-haskill-greymarch-first.json`.

The rapid recast displayed the cooldown message and preserved the
running summon. In a separate save with the Player's realm flag cleared,
both casts displayed the realm restriction and left Haskill in place.
Bendu also left through the Palace door before the greeting. The authored
cleanup returned Haskill to the throne room, and a later cast in the
courtyard delivered the first tutorial greeting. See
`summon-haskill-realm-refused.json`,
`ShiveringIslesHaskillReturnedAfterExit.json`, and
`ShiveringIslesHaskillRecalledAfterExit.json`.

The runtime SHA-256 was
`39cfd2b04591401b9d1620dff4b7e16b5fa1aa30ef6d7a101d9f7357a60454be`.
All 2,441 engine and 3,367 component tests passed in
`summon-haskill-engine-components-07/verification.json` on source
fingerprint `a5a792d01d356db2c77be13dbe86f01e763b6184025af869a68ea7599bce65ba`.
After updating the Python fixture admission test for schema 126, all
647 Python tests passed in `summon-haskill-python-08/verification.json` on
source fingerprint `857f26b75e21a6fce8c239d49cfbb4f1d2e73b98bce13a7faf8f3b78d95b2056`.

## Addiction and the entrance to Dunroot Burrow

Thadon's Chalice dialogue advanced Addiction to stage 10. Wide-Eye's
Dunroot advice reached stage 20. Kithlan initially refused the same
subject. After Bendu charmed him with Voice of the Emperor, his Felldew
advice reached stage 30. Both routes added Dunroot Burrow to the map.
The Palace and Kithlan checkpoints are in `isles-addiction-thadon-120`
and `isles-addiction-kithlan-121`.

Bendu followed the northern road and used Flare against the Elytra at
the entrance. Its death loot included Felldew. The membrane refused hand
activation. On the baseline build, using the ingredient kept the dose
in the inventory and the quest at stage 20. The original 1.2.0416 game
advanced to stage 40 upon ingesting the ingredient, opened the membrane,
and removed the initial euphoria in two steps. It entered withdrawal at
stage 45. A subsequent dose retained stage 45 and restarted euphoria.
The isolated original-game probe is `original-isles-felldew-122`.

The repaired ingredient path consumes the dose and runs the authored
instant effect. Its two euphoria abilities apply their native attribute
modifiers. From the same earned save, Bendu took the dose, gained 20
Strength, Intelligence, and Agility, walked through the animated
membrane, and activated the root door. The runtime evidence is in
`ShiveringIslesDunrootBaselineIngredientRejected.json`,
`ShiveringIslesDunrootFirstDoseActive.json`, and
`ShiveringIslesDunrootBurrowEntered.json`. The tested runtime SHA-256 was
`f45b0864d0d72ee1f31f1016e394bfe6a6e02806dda2749950a3fdafa572f7a9`.

A cold load of the active dose preserved the buffs and the open
membrane. Bendu crossed and entered using the root door without
dispatching the ingestion script again. The quest advanced to stage 45
when the dose wore off. Bendu took another dose from a hatchling inside
the Burrow and reset euphoria while stage 45 remained recorded. See
`ShiveringIslesDunrootDoseColdEntry.json`,
`ShiveringIslesDunrootWithdrawalStarted.json`, and
`ShiveringIslesDunrootRefillRestartsEuphoria.json`.

All 2,441 engine and 3,367 component tests passed in
`felldew-ingestion-engine-components-02/verification.json` on source
fingerprint `187dc1273120ecc3ceeddf3fc317d5d6f29e01975153fbfd530cc9f652ad1abe`.

### Replacement Elytra

After the starting Elytra died, the original barrier reset its guard
flag when the timer expired. See `original-dunroot-guard-timer-elapsed.jpg`
in the original-game probe. The baseline fork repeatedly rejected the
script's directional `PlaceAtMe` at the same point. Native actor placement
now applies the authored direction and distance before publishing the
new reference.

The recovered route cold-loaded the earned save from just after the
first guard died. Bendu carried no Felldew. The barrier spawned one
replacement at its authored marker and cleared the guard flag. A cold
load restored that same replacement. Bendu defeated it, harvested its
Felldew, and used it to open the membrane and reach stage 40. The first
corpse retained its original dose. The replacement's death restarted
the timer. See `ShiveringIslesDunrootReplacementSpawned.json`,
`ShiveringIslesDunrootReplacementCold.json`, and
`ShiveringIslesReplacementFelldewEntered.json`.

The replacement runtime SHA-256 was
`2e0d270a8f54942dc67fe76d8d71e23fd389b64aed9bbe17f5ca8c96dfc1b732`.
All 3,367 component tests passed in
`dunroot-respawn-components-01/verification.json` on source fingerprint
`f79714c4ea0a7bf8b36f4b78a4fab6b320f83cc6cb188dd5102cb0c6eedc8917`.

### Crippling and Ruinous Felldew Withdrawal

The baseline ran the quest timer and deferred the last two ability grants.
The winning spells `01318d` and `01318f` pair their attribute drains with
10 and 15 points of Drain Health from `00186d`. In the original executable,
the initializer call at `004177BF` supplies flags `0x01000077` and Health
actor value 8. See `felldew-drain-health-original-executable.txt` and the
low-Health original-game withdrawal probe in `original-isles-felldew-122`.

The repaired course waited inside the first Burrow level after taking the
replacement Elytra's Felldew. At quest stage 45, the three successive
checkpoints showed maximum Health of 100, 80 and 75, with current Health
of 81.79, 61.79 and 56.79. The final two checkpoints recorded owned direct
drains of 10 and 15 points. A fresh process restored the final drain,
current Health and the underlying Health modifier. The engine regression
also covers lethal drain and removing the ability after death.

See `ShiveringIslesFelldewBeforeSevereWithdrawal.json`,
`ShiveringIslesCripplingFelldewWithdrawal.json`,
`ShiveringIslesRuinousFelldewWithdrawal.json` and
`ShiveringIslesRuinousWithdrawalCold.json`. The runtime SHA-256 was
`5547404e1f4826058f79abf786096933484e7d07f729b7c5355878a2bd431d46`.
All 2,442 engine, 3,367 component and 647 Python tests passed in
`felldew-withdrawal-engine-components-python-02/verification.json` on
source fingerprint
`4c31ef9a4b5b5e91b52d97584385b4b358763b08335bf6d8390a7088864d1171`.

The recovery branch left the Burrow under Ruinous withdrawal. With
Strength reduced, Bendu put down a spare rusty cuirass to travel under
the reduced carrying limit. He defeated the respawned entrance Elytra
and drank its Felldew. The script removed Ruinous withdrawal, restored
maximum Health to 110 and current Health to 91.79, restarted Euphoria,
and retained quest stage 45. See
`ShiveringIslesRuinousWithdrawalClearedByReplacementDose.json` from
`isles-addiction-withdrawal-recovery-130`.

### The Chalice of Reversal

Bendu crossed the fourth level, defeated the Elytra near the tower door,
and reached the tower at stage 50. The baseline physically took
`0131c9` and saved one Chalice in Bendu's inventory. Its GameMode-only
script still belonged to the placed reference, so the quest stayed at
stage 50. See `ShiveringIslesDunrootChaliceTakenQuestStalled.json`.

The first repair transferred the singleton's script on pickup. The quest
advanced to stage 60, unlocked `01691d`, and advanced the obelisk quest to
stage 35. The scripted cast from `01f4bf` still deferred, leaving Bendu
wounded. See `isles-addiction-chalice-first-132`.

The original game advanced to stage 60 and set Felldew state to -1 when
the isolated probe put the Chalice in inventory. At the tower entrance
Health stayed at 32. At the pedestal, about 105 units from the caster,
the same check increased Health from 40 to 90. See
`original-isles-chalice-131/stock-renewal-{position,pickup-result}.jpg`.
The fork applies the winning Health, Magicka and Fatigue restoration
within 256 units of the authored caster.

The fresh pickup and the cold load of the stalled save each advanced to
stage 60 with one carried script owner and an unlocked exit. The fresh
replay reached 110 Health immediately after pickup. The stalled save
recovered from 7.94 to 110 Health. See
`ShiveringIslesDunrootChaliceRenewed.json` and
`ShiveringIslesDunrootHeldChaliceRenewed.json`.

Bendu carried the Chalice through exit `01691d` to the exterior.
The replay used runtime SHA-256
`97fff3497332d6dac97cbdbd35f616dc01c3687532b027ece3e4b36b468fe8cc`.
The Chalice fixes passed all 2,442 engine and 3,367 component tests at
`dd9f482b2f`. See
`chalice-engine-components-02/verification.json`.

On the road to New Sheoth, an Elytra and a Grummite archer blocked map
travel. Bendu took the road to Highcross, defeated the archer with
Dawnfang and the remaining Elytra with Flare, and took the normal map
travel to the palace. This course lost Runs-in-Circles to the archer.
Thadon returned from the Mania Garden to the House of Mania and
accepted the Chalice in the dining hall. The normal save has stage 200,
the court trophy enabled, the Chalice removed from inventory, and the
obelisk quest at stage 40. Its SHA-256 is
`67e6a30f9b1c8d8f807d37f09461a47b0f3aca2071889ab2547fa584a69f39b6`.

### Felldew after the cure

The baseline consumed a second dose after obtaining the Chalice. The
post-cure timer started, but the spell grant was deferred. The original
game raised maximum Health and Magicka when the post-cure ability was
added. An isolated removal reduced a wounded player's Health from 4 to
1. See `original-isles-felldew-finished-137/post-cure-stock-{active,fading}.jpg`.

On the repaired build, Bendu took Felldew from the Sanctum table and
consumed it through the inventory. Maximum Health rose from 110 to 130
and maximum Magicka from 80 to 110. Strength, Intelligence and Agility
each rose by 5. The authored timer removed all five bonuses while
preserving the existing injury and stage 60. Loading the active save in a
fresh process restored the remaining duration and produced the same
expiry. See `ShiveringIslesPostChaliceFelldewActiveAndExpired.json` and
`ShiveringIslesPostChaliceFelldewExpiredCold.json` from
`isles-addiction-post-cure-clean-140` and
`isles-addiction-post-cure-cold-141`.

The runtime SHA-256 was
`b89e8a12ee0208c5551daae61903ea13c844101ec57c526631c24743b0b9b68a`.
All 2,443 engine, 3,367 component, and 647 Python tests passed with
source fingerprint
`c1b0c4cccc325f1797679ff0bcd115cce73314af0c32d9e660c1cd7a1c3f88bf`.
The engine regression covers expiry while the player has 4 Health.
See `post-cure-felldew-engine-components-python-01/verification.json`.

## The Lady of Paranoia

In the Syl-first checkpoint, Bendu met Syl in her throne room at stage
10. Accepting the investigation reached stage 20. Bendu opened the
torture chamber door and recruited Herdir, reaching stage 30. Herdir
followed through the House of Dementia door onto the palace grounds.
Bendu spared Kithlan, found Anya on the palace stairs, and used the
authored interrogation option. Herdir and Anya were in the same
exterior cell, less than 200 units apart. The save retained stage 30,
Herdir's target Anya, and a running retry timer. See
`isles-lady-syl-first-142`, including
`ShiveringIslesSylFirstHerdirCrossing` and
`ShiveringIslesAnyaQuestioningStalled`.

Herdir's cast was deferred on every retry. The winning spell `07ff2b`
specifies a five-second scripted effect. Its script `07ff2a` marks the
target hit, drives the target's reaction, and opens the follow-up
conversation on expiry. The repair applies this authored effect directly
to a visible target within range and stores its remaining time with the
target's script instance. This cast uses direct application in place of
projectile flight.

The repaired build loaded the stalled save, let Herdir finish the cast,
and saved Anya with 4.832 seconds left on the effect. Anya initiated
dialogue when it expired, and Bendu's reply advanced the quest to stage
50. A separate cold load of the active save expired the effect once,
cleared Herdir's cast and Anya's hold, and advanced to stage 50 through
the other reply. See `isles-lady-herdir-effect-fixed-145`,
`isles-lady-herdir-effect-cold-146`, and the audits
`ShiveringIslesHerdirAnyaEffectActive.json` and
`ShiveringIslesAnyaQuestioningCompletedCold.json`.

The runtime SHA-256 was
`a821f59ffb01fc26634c429de74e41b9341b8a3fd2b9e2f49d1f973fd7a96413`.
All 2,443 engine, 3,367 component, and 647 Python tests passed with
source fingerprint
`a343def16b584556bed7a7ca59dd6c859e113095e80d3af5b02fac89f32ee071`.
See `herdir-engine-components-python-01/verification.json`.

### Questioning in Crucible

Herdir followed Bendu to Crucible through normal map travel. After
Bendu visited Ma'zaddha's house, Herdir stayed at the locked exterior
door even after Bendu returned to the street. Anya remained in the
quest's cached target slot, so the next interrogation cleared
Ma'zaddha as the target before Herdir could cast.

The repaired build cold-loaded `ShiveringIslesMazaddhaEveningSearch`.
Herdir resumed his route without the door unlocking and caught up with
Bendu on the rooftop. Ma'zaddha received the effect, retained his own
target identity in the quest, and gave the authored stage-55 refusal.
Caldana Monrius then revealed the meeting and advanced the quest to
stage 60. See `isles-lady-herdir-retarget-148`, including the normal
saves `ShiveringIslesHerdirRecoveredFromLockedDoor`,
`ShiveringIslesMazaddhaQuestioningRetargeted`, and
`ShiveringIslesMazaddhaRefusedAtStage55`.

The runtime SHA-256 was
`5feac970bc08fe47865b6f40eff75f6db185cbeb9667c4292854861f160512b2`.
All 2,443 engine tests passed with source fingerprint
`d00c9dbb3318624248491e355fddadc99e0d1b4994b760ed3843b3c21fab1297`.
See `lady-follow-retarget-engine-01/verification.json`.

### Resuming the nighttime rendezvous

Ma'zaddha kept the scripted hold package `07ff29` after Caldana's
testimony. The hold package has no conditions and the spell's finish
script clears Herdir's ownership locals. At 00:47, Ma'zaddha was still
on the rooftop while Nelrene had reached the lower street. See the
normal save `ShiveringIslesMeetingBlockedByTortureHold`.

A fresh process loaded that save, cleared the expired holds on
Ma'zaddha and Caldana, and selected Ma'zaddha's authored midnight
rendezvous package `081180`. He descended from the rooftop to the
lower lane. Nelrene continued to her meeting position after Bendu
stepped away. The progress save `ShiveringIslesMeetingApproaches`
retains stage 60, Ma'zaddha's route, and Nelrene within 60 units of her
marker.

Bendu backed into the covered side street at `(43523, 13358, 1453)`.
Ma'zaddha reached the rendezvous and exchanged five authored lines
with Nelrene. Her warning to keep the Inquisitor out of the conspiracy
advanced the quest to stage 70. The normal save
`ShiveringIslesFirstMeetingOverheard` has SHA-256
`2caca2899836f07aaae39ecbfeac1b236e70f6673f1557e38f446deedd2c8f19`.
Bendu waited until morning and found Ma'zaddha at the taphouse. Bendu
asked who was giving the orders and agreed to spare Ma'zaddha in
exchange for names. His promise to meet the next night reached stage
80. The normal save `ShiveringIslesMazaddhaPromisedMoreEvidence` has
SHA-256 `b1b08279f4bb835eb309d42679c7c0640f4cc13ba1852f6af01922ea67f36e8e`.

The runtime SHA-256 was
`c205e054b811751d7c57f395bcb078708fee97b4535a208e1498061583b9bdab`.
All 2,443 engine tests passed with source fingerprint
`1392cb85613f597c87689d95458a0a7ec5e1d4fd3e487aef8ab4685c69177866`.
See `lady-release-hold-engine-01/verification.json`.

### Leaving Ma'zaddha's house with Herdir

Bendu used the permitted exit through the locked interior door
`0124e3`. Herdir stayed in the house. A fresh load reproduced the
stall and the AI trace reported `door-route-no-connected-exit`. Both
door records kept their level-20 locks while Bendu was outside.

The repaired build took the same exit with Herdir 130 units behind
Bendu in the house. Both arrived in Crucible with the lock intact.
Herdir resumed following on foot and questioned Ma'zaddha in the
street. The normal saves `ShiveringIslesHerdirBeforeAuthorizedLockedExit`
and `ShiveringIslesHerdirFollowedAuthorizedLockedExit` record the
crossing. The implementation uses the existing native party transfer
for nearby followers when the player's permitted exit succeeds.

The runtime SHA-256 was
`0a47c5db0e692aca86d688b1041e34275cea98140a5ea84f61c9ec7d63c77ab8`.
All 2,443 engine tests passed with source fingerprint
`13fc6b43e26a7cf05b9c870c897bd3d658bf7945f2168c76391a5efbc9a61017`.
See `lady-follow-trespass-exit-engine-01/verification.json`.

### The next night after discovery

Bendu approached the interrupted meeting in the open and spoke to
Nelrene. Her warning advanced the quest to stage 65. Bendu returned
to the side street and used Wait across midnight. The quest reset
Ma'zaddha's discovery flag, but his current sleep package kept him
at home during the rendezvous slot. See
`ShiveringIslesNelreneDiscoveredBendu` and
`ShiveringIslesNextNightSchedulesObserved`.

The repaired build cold-loaded the next-night save, selected
Ma'zaddha's authored rendezvous package, and brought him to his
marker on foot. Nelrene selected her own rendezvous package and
walked into the lower street. `ShiveringIslesMidnightConversationCheck`
retains stage 65 with Ma'zaddha at the meeting and Nelrene about 115
units from her marker. The repeated conversation is still pending.

The runtime SHA-256 was
`132e7495d1642f7415d43a2c6fe9e90d75fe824712041a7b0d163eab3a1223d8`.
All 2,443 engine tests passed with source fingerprint
`227e480a72f8a16c25ccabebda9b9981ded7e64b3f2cdfd48906210555affc86`.
See `lady-next-night-engine-01/verification.json`.

A cold load of that intermediate save rebuilt the local corridor and
let Nelrene reach the marker. The next repair refreshed the corridor
on foot when she approached on the coarse pathgrid route. The replay
`isles-lady-discovered-warm-158` started at about 01:09, before either
actor reached the street. Around 02:31 Nelrene found the new corridor
and reached her marker. Bendu remained in cover and heard enough of
the resumed conversation to reach stage 70. No reload was needed
during the approach. The normal save
`ShiveringIslesSecondNightMeetingComplete` has SHA-256
`9349e3e5d6319b9fb0e512bdd3e33cb2c06c19c3e4d75ce78706102795f5bb41`.

The runtime SHA-256 was
`7904f0aca02b8552c1e54dc84e320ab4bfed3176411683eab5dd1769044fb4f9`.
All 2,443 engine tests passed with source fingerprint
`dd789d1029fa3aae3c7a7dbd43730d3ace2b8be4f4f8cfd2894cd2abd51418fa`.
See `lady-rendezvous-approach-engine-01/verification.json`.

In the earlier discovery replay, the meeting restarted the same night
despite the warning. The repaired conversation honors Ma'zaddha's
discovery flag until the quest's daily reset. In
`isles-lady-discovery-night-163`, Nelrene spotted Bendu in the open
and advanced the quest to stage 65. Bendu withdrew and the scene
stayed interrupted. The next night Bendu remained in cover, heard
all five lines from the beginning, and reached stage 70 in the same
process. `ShiveringIslesDiscoveredMeetingStaysInterrupted` records
the first night. `ShiveringIslesDiscoveryRecoveredFullNextNightScene`
has SHA-256 `471c58a98bb6ca8e3a957db5431f84a4355d9fa4addc86882187ebdb0a6d9c73`.

The runtime SHA-256 was
`659a3f0579ca7eb739848325efc41559ac3c9776c889edb21aaafb1ec6914cd0`.
All 2,443 engine tests passed with source fingerprint
`230181544e1e3f84bf175e33bccfb75a93c09fc1a3c8569529de18ab011ea105`.
See `lady-discovery-day-engine-01/verification.json`.

In `isles-lady-nelrene-retry-path-157`, Bendu went to the taphouse
and chose “I'll make no such promise.” The authored response `081189`
sets stage 80 and offers the same appointment. The normal save
`ShiveringIslesMazaddhaNoPromiseAppointment` has SHA-256
`c16872b0397c10d2b414ef3aef99e980c96d7579c4c9ca4dc852b4bb70a00c54`.

### The midnight appointment at Ma'zaddha's house

The old stage-90 save had both ends of Ma'zaddha's front door locked
past midnight. The quest had already set its appointment flag. The
living Ma'zaddha remained enabled because his object script could
only run in an active cell. The repair lets that script finish while
he is indoors away from Bendu and opens both ends of the front door
after the appointment becomes due.

The legacy replay `isles-lady-appointment-legacy-recovery-159`
disabled the living actor, enabled the authored corpse, and unlocked
both door references. Bendu used the front door without a key or a
lockpick. `ShiveringIslesBothAppointmentDoorsUnlocked` has SHA-256
`f6a3c403a25757b9613b6c500b71a3efa992a8a6590cec07fb012f19b3377783`.

In `isles-lady-appointment-fresh-160`, Bendu agreed to the appointment
at stage 80 and traveled to the house without confronting Nelrene
first. The front door still asked for lockpicks at 08:30. After Wait
carried the clock across midnight, Bendu walked in through that same
door. `ShiveringIslesAppointmentStillLockedBeforeMidnight` and
`ShiveringIslesFreshAppointmentUnlockedAfterMidnight` retain those
states.

The runtime SHA-256 was
`38c37c833113f2795b89a41d6d26e1103021f5889d5cdd7f9ad19465ad16251a`.
All 2,443 engine tests passed with source fingerprint
`63d0cdb432643499dc046986e11eb2742a12ad65bcbb0968e46ac41042de3f86`.
See `lady-appointment-engine-01/verification.json`.

### Discovering the body and collecting the evidence

The physical body was in the house, but an older AI state supplied
an exterior location to the corpse's distance check. During Wait,
the scheduler could advance packages for disabled references and
for authored corpses before they acquired native life state.
Reloading beside Ma'zaddha reconciled the reference and let the
journal advance to stage 92.

The repair excludes disabled actors from Wait simulation and keeps
authored dead NPCs out of offscreen movement. Distance checks on an
incapacitated actor use the physical location. In the uninterrupted
replay `isles-lady-appointment-corpse-warm-162`, Bendu waited through
midnight, opened the front door, and reached stage 92 by approaching
the corpse. Its old AI state still carried the exterior coordinates
and stayed stationary through Wait. The normal save
`ShiveringIslesFoundBodyWithoutReload` has SHA-256
`36a3728ffbf759ff302c14691c797d30f1928e31550cba383aa4dbf6ba330364`.

On the diagnostic branch, Bendu took the cupboard key from the
body, reaching stage 95. He used the key on the upstairs cupboard
and took both pieces of evidence. The shortsword advanced the
journal to stage 100. Bendu read the note, which names Muurine and
explains how Ma'zaddha came to possess Nelrene's sword. The normal
save `ShiveringIslesNelreneHardEvidenceRecovered` has SHA-256
`3604826ea1049e69b1b7320f83d964e764933478435b0a933b72516c08f436b0`.

The repaired runtime SHA-256 was
`13ddb30d7577cead4a03c23bf0a7c556d15e96a0b83abc69e53aac8542486932`.
All 2,443 engine tests passed with source fingerprint
`735eb40074aff3860f2ff5f7fac59966d74e06d7b2100268ae2ae0958979acbc`.
See `lady-corpse-ai-engine-01/verification.json`.

### Syl's verdict

Syl addressed Muurine at the cage, walked to the switch and activated
it in `isles-lady-appointment-corpse-diagnostic-161`. The switch ran
its timer, but all three marker casts were deferred. The save
`ShiveringIslesExecutionSwitchMagicDeferred` retains stage 130 with
the switch open and Muurine alive.

The repair launches the authored shock spell from the three chamber
markers. The projectiles follow the scene's named recipient and use
native shock damage on contact. A surviving target exposes the hit to
the authored script. The repair also resumes a spent switch from the
older save when the prisoner is alive and no shock is in flight.

In `isles-lady-execution-legacy-shock-165` the older save resumed
the discharge and reached stage 200 through Syl's automatic greeting.
In `isles-lady-execution-native-switch-166` Syl gave her speech, used
the switch, and the button script launched all three spells. The
greeting completed the quest in both runs. Both normal saves contain
Ruin's Edge, the enabled trophy and Muurine's death, with Nelrene
disabled. `ShiveringIslesLadyCompletedFromSylSwitch` has SHA-256
`f6110e2324facfa8c996b21bc3d4bdc4ba1da8415faae85cc5312d587b962f98`.

The runtime SHA-256 was
`ca9e01bec876624e8887c6dfad7315d4021093e62d7a5d76c7ac4a79c9cbb052`.
All 2,443 engine tests passed with source fingerprint
`aa4f234ab89590799c69ab65d1ed99505752b61805e318928b0c88c7d8044181`.
See `lady-execution-shock-engine-01/verification.json`. The handoff
to Order obelisks reached stage 50 and encountered `ClearOwnership`
in two authored activation scripts.

### Reloading Syl's verdict

A cold load of `ShiveringIslesLadyCompletedFromSylSwitch` rejected the
saved killer because the shock marker has no actor stats. Restore now
checks placed damage sources against their winning reference and base.
The same save loaded in `isles-obelisks-legacy-recovery-171`. Muurine
remained dead with marker `081791` as the killer, and Bendu kept
Ruin's Edge and the completed journal and trophy.

The runtime SHA-256 was
`7ec52d9cbd8b56f4763ea157512b1b475b00a390e1df2f64ae271ad62ef4fd3c`.
The integration candidate passed all 2,443 engine tests with source
fingerprint `6babbd735fb76aea03cb3948639d0f0d8143dec9310e125d3432de54e936f1f4`.
See `lady-execution-load-obelisk-landing-engine-03/verification.json`.

### Order obelisk activation

`ClearOwnership` now clears the reference's owner, faction rank and
ownership global in the live and saved state. The authored script can
then initialize the obelisk's Knight reserve. From the pre-switch
checkpoint in `isles-lady-obelisk-start-167`, both obelisks at `06446e`
and `07cf88` activated during Syl's quest handoff. Their saved reserve
counts were two apiece and both energy effects were running.
`ShiveringIslesObelisksActivatedOnLadyCompletion` has SHA-256
`9c9908c7b4dcbc9febf212e0dbe64d42c6c59fdbc3eca5fc964672927fe389e4`.

The runtime SHA-256 was
`79bc460d293440cc282e9b49df9670186b829505dd4f5c053db0b8d8aa0f5754`.
All 2,443 engine tests passed with source fingerprint
`32d4a4eb6eed5f8efb7b214acca0a392a66499f22c18c4716eeea1de74c1b0ce`.
See `lady-obelisk-ownership-engine-01/verification.json`.

Older saves had already set the obelisks active before the unsupported
command interrupted their activation. On load the engine now replays
that authored activation for obelisks matching the interrupted state.
In `isles-obelisks-legacy-recovery-171` both handoff obelisks went from
zero to two Knights in reserve. The normal save
`ShiveringIslesLegacyObelisksResumed` has SHA-256
`560e3a58fb03f348df696132fe74fa12c0496c73ba1c826f815eac8f1844e3fb`.
A fresh process loaded it with the same counts and no repeat activation.
`ShiveringIslesObeliskReservesPersist` has SHA-256
`fa049430ab5abcf4088474e4ecb66ec1e5a0a084c46c0de99093340d43ee06fc`.
Both used the runtime and integration evidence recorded for reloading
Syl's verdict above.

### Nelrene's crossing from Palace Grounds

On the Addiction-first course, Bhisha's testimony opened the nighttime
rendezvous. A normal Wait at the hiding spot reproduced Nelrene's
offscreen route failure. The paired gate marker `012f79` is in Crucible
grid (11, 4). The winning XTEL from gate `013025` puts her at
(45000.72, 18955.02, 3722.42), across the seam in grid (10, 4).
Door routing, offscreen traversal and resident placement now use the
cell containing the landing point.

Bendu heard all five lines and reached stage 70 after waiting in
`isles-main-nelrene-exterior-landing-172`. A cold load of the already
stalled route in `isles-main-nelrene-stalled-cold-173` also reached
stage 70 that night. Their normal saves have SHA-256
`89ab0119a04d5f51e96be18538d5e4f19a8455766502d4c10992ace1ae212da0`
and `bff644a16bd6197eaa47e0e3b0e3d734cfef6bb527d37658b5f7c591b14763c3`.
The final build preserved the authored marker cell for same-grid
landings. In `isles-main-nelrene-landing-boundary-175`, Nelrene again
crossed into the correct exterior cell and the route continued to
Crucible Lower, where the conversation advanced stage 70. The normal
save `ShiveringIslesRendezvousAfterLandingFinal` has SHA-256
`364b4b74bbc1504d7fe20f40e35ebd1a209407f8fc4255a4c723264e61bc0ed9`.

The final runtime SHA-256 was
`8a62c0a0baf9792078e8e1eab82d5a1123c9e5bb44313f141becae76c8b29a90`.
All 2,443 engine tests passed with source fingerprint
`6babbd735fb76aea03cb3948639d0f0d8143dec9310e125d3432de54e936f1f4`.
See `lady-execution-load-obelisk-landing-engine-03/verification.json`.

### The appointment after an early confession

Bendu promised Ma'zaddha immunity and then used Herdir to question
Nelrene three times. Her authored confession `080d7e` set stage 110
before Bendu collected the evidence at stage 100. The appointment
handler had used the highest stage as its cutoff. At 01:47 the
interior door was unlocked, but attempting the exterior door still
opened the lockpick interface. Bendu cancelled without using a pick.
`ShiveringIslesEarlyConfessionAppointmentLocked` has SHA-256
`3f2c40614c14a0924917f895ed7e6dece1f0b3ba59ce19f0df085810dc771ff3`.

The handler now checks whether Bendu completed the evidence stage.
The blocked save resumed in `isles-main-early-confession-door-recovery-176`.
`isles-early-confession-midnight-177` repeated the wait from before
midnight. Both runs crossed the front door and recorded body discovery
at stage 92 while retaining stage 110. The normal save SHA-256 values are
`303a065be0daab2d14267d7acca15a9bd6992372d39e3923478aca118f2a314f` and
`3062967b1a631b1010455b3fc929883f9b368dfa46cc62fb713222472583d8b8`.

The runtime SHA-256 was
`a6b8036c77f41ac4b170b245a891fb1dd1723572b75e4a6b2cccd6b6cff51932`.
All 2,443 engine tests passed with source fingerprint
`06d6c40597d80d5deeca02789d821e15b9c85064d8a24973c85b43313206ef99`.
See `lady-early-confession-appointment-engine-01/verification.json`.

### Looting Ma'zaddha's displaced corpse

The visible corpse moved away from its placed coordinates. Aiming at
its torso returned empty focus on the old build. The fallback now tests
the ragdoll's current collision bodies along the crosshair ray, with
world geometry still able to block the test.

In `isles-main-corpse-physical-focus-178`, Bendu cold-loaded the saved
corpse pose, approached the body, and opened its inventory by pointing at
the visible torso. He took the cupboard key, unlocking the evidence
cupboard and collecting the shortsword and note. He read the note,
which corroborated Nelrene's testimony about Muurine. The normal saves
`ShiveringIslesCupboardKeyFromDisplacedBody` and
`ShiveringIslesMainProofAfterEarlyConfession` have SHA-256
`9d5e2eed0bc896e0056ab8c23f37887b4a0219f46c663895e5d6b408acec079a` and
`3ee24ea342dcac7e4242889d5d6095670e0a20b903ce2f5d2967898c5827264e`.

The runtime SHA-256 was
`c8470e5c7d01a692bf7f63aeaa78f8eb848e956388e97e431fdc9ee1f4c9b843`.
All 2,443 engine tests passed with source fingerprint
`3efe74b0936837290e35d969799414009fdeac489e66855dbac25ad29af1fc0a`.
See `lady-corpse-focus-engine-01/verification.json`. The body still
drifted before settling. Nelrene appeared without her authored
leveled uniform on the daylight guard package.

### Syl's approach with Herdir in the chamber

After Bendu reported to Syl in her private quarters, Herdir stayed on
the first pathgrid waypoint to the lever. Syl exhausted the approach
and remained stalled after Bendu stepped clear. The winning package
`081736` is UseItemAt with standing reference `0135ef` and activator
`054c87`. The repaired approach skips an occupied entry waypoint when
it can use the next waypoint, uses collision avoidance when blocked,
and retries a saved failed approach to a named activator or door.

In `isles-main-syl-occupied-entry-182`, Bendu walked east to give Syl
room. She passed Herdir and pulled the original lever. Muurine died,
Syl awarded Ruin's Edge, and both court quests and *Understanding
Madness* reached stage 200. *The Cold Flame of Agnon* reached stage 5.
The audited save SHA-256 is
`62363e63e104edf56fbfab69cc50aa0447dd9c2a495974211f5b4d43e46bb9af`.
A cold load of the terminal stall recovered without player movement in
`isles-main-syl-occupied-entry-183`. The audited recovery save SHA-256 is
`823f55b8225a7f620a1290f5d890026b5a76c45004d9199af8ee9d0fae02b622`.

All 2,443 engine tests passed in `lady-syl-switch-obstacle-engine-02`
with source fingerprint
`87e5d12aafe74c5c986a4d0caf7ed58b52ba8b8173edb21cc87a196dafb3f507`
and runtime SHA-256
`988f32f85862f8bf2dd1dc6893a3e7250cd617ffe80428552c7b3038f1ae14bd`.

## The Cold Flame of Agnon

Bendu returned to Sheogorath through the door from the House of Dementia.
The authored audience advanced *The Cold Flame of Agnon* to stage 8.
The Cylarne marker appeared on the Isles atlas. Travel to it would require
discovering it in person, so Bendu travelled to the previously discovered
Dunroot Burrow and followed the northern road.
`ShiveringIslesColdFlameCommission` has SHA-256
`1e0ff683f6c96156b6ed9ed19e4d0c9a0c790e51ec55ea72d38d5b6ab62af654`.

The game crashed twice on this road beside `SEObelisk13Exterior` while
the obelisk spawned Knights of Order. Both traces stopped in
`osg::State::applyAttribute` on the graphics thread. The obelisk's
spawn-box script plays the shock shield model repeatedly while a Knight
materializes. Attached and world effects now modify their own StateSet
before attaching it to the scene. The regression covers the normals
mask and ambient uniform on two instances of the same model.

The repaired build loaded
`ShiveringIslesNorthernRoadBeforeObelisk` in
`isles-cold-flame-road-render-fixed-185`. It played the shock and summon
effects, unloaded the obelisk exterior as Bendu walked west, and saved
beyond the crash site. The checkpoint
`ShiveringIslesNorthernRoadBeyondObelisk` has SHA-256
`962253c6b503fb40d95352c9da5b912a58c6dc50f5a201ca1c66d146285622f7`.

The same run continued toward Cylarne and saved
`ShiveringIslesCylarneRoadLeg154` with SHA-256
`1bb3a1462d6d05acaa4680021bb065c033fc87b49005c65d76ce1d66207f3808`.
The runtime SHA-256 was
`06dbbef83974e3f53225bf0de3ba67a0dd3948efa74773acb8d7fb7fd6b18b34`.
All 2,444 engine tests passed in
`cold-flame-render-effect-engine-01/verification.json` with source
fingerprint
`844ec5b0b2ce1b79dc2238abed69d3ddeae433662527689b9844486c7b46c216`.

A second cold crossing in `isles-cold-flame-obelisk-second-crossing-188`
played the shock effect and saved across the same stretch.
`ShiveringIslesNorthernRoadRepeatedCrossing` has SHA-256
`b5343e0252c2115cdd385bcbb0ebcfe8896e73b091188fe1408f243d5ac636fa`
and retains stage 8.

### The Order priest's obelisk ownership check

The priest's script uses the obelisk's explicit faction owner to decide
whether the obelisk is deactivated. An unsupported `IsOwner` aborted
the script each frame, including its shield and resurrection decisions.
The command now compares the reference's explicit owner against the
requested form. With no argument it checks the player's NPC base.

The original 1.2.0416 command table entry at `00B0F430` maps `IsOwner`
to execution at `00500570` and evaluation at `004F8AD0`.
Sixteen original instruction cases exercised matching, mismatched and
absent owners, the omitted player owner and a missing subject.
The probe stubbed argument extraction, the ExtraData lookup and the
player-base virtual getter. See `original-isowner.json`.

In `isles-cold-flame-isowner-190`, the repaired runtime cold-loaded
the pre-obelisk save and ran six ownership checks in the authored
script before the observation snapshot. Neither the snapshot nor the
runtime log recorded an ownership diagnostic. The test also verifies
the query after changing and clearing ownership with shifted content
indices. All 2,444 engine tests passed in
`cold-flame-isowner-engine-01/verification.json` with fingerprint
`322cfd5c0a82932726ef3907b70f1a31fbd9783dc2d7e2897a8030a58e55341b`
and runtime SHA-256
`ded595df30a35345343569f8fec38938d9e8046ac28058003cdcab33fd8476ef`.

### Cylarne and the wardens' equipment

Bendu reached stage 9 on foot in `isles-cold-flame-cylarne-191`.
Vika heard Sheogorath's commission and gave Bendu a Cylarne key at
stage 10. Bendu used that key on the descent to the Altar of Despair,
opened the metal doors and spoke to Stela at stage 20 and Ulfri
after the main passage scout trigger at stage 38. In the alternate
run `isles-cold-flame-golden-saint-192`, Chuna gave Bendu the same
access at stage 15, Kaneh and Mirel argued at stage 30, and Bendu
accepted Kaneh's scouting assignment at stage 45.

The wardens and several troops lacked their authored armor and weapons.
Both inventories were already empty in the version 90 sewer-exit
ancestor, from before native NPC leveled equipment was resolved.
The fresh control `ShiveringIslesFreshCylarneStock` contained the
level-one gear. The engine now resolves the omitted leveled equipment
when opening an affected old save. It keeps existing items and equipment
slots and skips recorded deaths. Modern saves keep their saved inventories.

In `isles-legacy-sewer-stock-migration-194` the original ancestor
opened and produced `ShiveringIslesLegacyStockRestored` with SHA-256
`1f1138afb6d6708d550faadb4e98e15a93e66104675aa95f25a2d2f6130e8e52`.
The later campaign saves had already been rewritten to version 126.
The verified inventory additions were carried forward to copies of
the two pre-battle checkpoints using their common ancestor.
`legacy-gear-dark-branch.json` and `legacy-gear-golden-branch.json`
record the item lists and file hashes. In a fresh process, the Golden
Saint checkpoint retained stage 45 and a normal save confirmed the
wardens' and Ulfri's authored weapons and equipped armor.

All 2,445 engine tests passed in
`cylarne-legacy-gear-engine-02/verification.json` with fingerprint
`8c193dd7438ad2d06cf2936b03b34f75b79ee0649f4a1a0b2d83447c19e0b9af`
and runtime SHA-256
`e7ed644439a554f18e152d340e45e940af1a85479e30a19bbfdf11f13b361250`.

### Cylarne's Scalon trap

In `isles-ulfri-restored-stock-196`, Bendu defended the main passage
with Ulfri. The battle reached stage 200 and the Flame of Agnon
reached stage 105. Entering the trap dispatched the Scalon scripts,
which deferred their authored damage spell. The environmental
projectile path now handles instant Damage Health and restores
in-flight projectiles from placed activators.

In `isles-statue-normal-trigger-199`, Bendu opened the gate, armed
the trap with its room switch and walked into the passage. Both
statues cast the winning level-one spell `041f73` at the placed
target `050338`, and both impacts dealt six damage. Bendu left the
room and saved `ShiveringIslesScalonDamageVerified` with SHA-256
`558395f8352c8651677834ccb97eca9ff6d34362854adca9e69ad64548788d98`.
All 2,445 engine and 647 Python tests passed. See
`cylarne-statue-projectile-engine-01/verification.json` and runtime
SHA-256 `4992ada4ee01abc77fd3073994066feeebf2ea7cbb49bab10be7c9d10e56b8ab`.

On the alternate course, Bendu scouted both passages, reported the
lightly defended Underdeep and persuaded Kaneh to take it at stage
50 in `isles-kaneh-scout-report-200`. On the main course, the next
checkpoint is `ShiveringIslesDespairAltarWitness` in
`isles-ulfri-restored-stock-196`. Kaneh's altar Travel package
`055374` stalled beneath the staircase at Flame stage 105. The
saved route starts at pathgrid node 88 over her head, with node 89
on her floor at the foot of the stairs.

### Recovering the altar stairs

In the stalled Dark Seducer checkpoint, Kaneh's Travel package
`055374` aimed for pathgrid node 88 at Z −286 while she was at Z
−400 beneath the stairs. Trying the nearby floor and steering around
the obstruction exposed a disconnected lower area. The probe
`isles-altar-surface-probe-209` found a lower navigation polygon,
but every route from it to the altar ended in a partial path.

Same-cell interior Travel can enter the pathgrid at floor level and
use obstacle steering. When its route starts overhead and the
navigation mesh supplies no complete path, it can recover onto a
nearby walkable surface at the authored entry. Recovery checks
physical clearance and leaves the destination and quest state intact.
Old saves stalled at the mismatched entry get one retry on restore.

`isles-altar-waypoint-surface-213` cold-loaded the original stalled
checkpoint and recovered Kaneh and four Golden Saints without
moving Bendu. The saved state put Kaneh on the upper level at Z
−136.45 with Bendu as her normal combat target. Bendu subsequently
defeated the recovered warden with Duskfang. The normal checkpoints
are `ShiveringIslesAltarStairRecoveryVerified` (SHA-256
`3153ec0258cbf27cbf2cf25d2ea33b27540b801b5df98deb57e96a9af2d1a69c`)
and `ShiveringIslesUlfriWardenDefeated` (SHA-256
`929cc3492d20124fe3db41161d2a31a48146ad116650350a64e8bffd318732b5`).
Both retain the active battle. All 2,445 engine and 3,368 component
tests passed in `cylarne-altar-route-engine-08/verification.json`.
The runtime SHA-256 was
`b480a13687db813cd4ab2f6569f08d2b6f4535bf9b665772bde8fc9922b680a7`.

### Underdeep victory and remaining flame checks

On Kaneh's branch, the Underdeep battle reached stages 100, 190,
and 200. Ulfri fell at stage 120. Bendu and Kaneh's soldiers fought
the reinforcements at the altar. In `ShiveringIslesUnderdeepClearedDespair`
the Dark Seducer warden `018dc0` remained outside with a combat
controller targeting the dead Golden Saint warden `018dc1`.
Returning to the courtyard retired the target, allowing the warden
to walk through the Underdeep to the altar. The soldiers defeated
her and reached stage 140. The pre-return checkpoint preserves
the stale target with the player still inside. A cold reload can
resume the route even on the previous build because the exterior
CellStore is no longer registered.

`isles-warden-warm-underdeep-216` loaded `ShiveringIslesKanehUnderdeepMarch`
and walked the Underdeep and altar approach in one session. When
Chuna died, the inactive-cell update retired Vika's terminal combat
target. Vika then took exterior door `012cd5` and altar door `019b16`
without Bendu returning outside. The trace records
`terminal-combat-targets-retired` for `018dc0` and both door transitions.
All 2,445 engine tests passed in `cylarne-warden-combat-engine-01`.
The replay runtime SHA-256 was
`1ab5717008623ab8c05a065f820d124fc3e1862f3de3484ed34d11342af80d8e`.
Bendu then fought Vika at the foot of the altar stairs and defeated her.
`ShiveringIslesVikaFoughtAtAltar` preserves that result with SHA-256
`e82cf21afbf7552252f6e27da83452ab0c1ea6097e5d57bdbc55e9c3d1dcdb02`.

Kaneh spoke to Bendu at stage 150 and reached the sacrifice marker.
Her authored package and death callbacks advanced the sequence to
stage 180. `ShiveringIslesKanehKindledAgnon` preserves that result.
Bendu then walked into the visible courtyard flame. The quest stayed
at stage 180. `ShiveringIslesAgnonFlameContactStalled` saves the
player inside the effect. The mesh audit in `agnon-trigger-bounds.txt`
found a phantom rotation matching the root rotation. Applying both
places the trigger above the visible flame. The Oblivion NIF loader
now applies the inherited rotation once for the layer 12 NonAccum
trigger with the same rotation and no local offset. A component
regression covers the authored basis and a translated control.

`isles-flame-overlap-recovery-218` cold-loaded the stage 180 save.
The courtyard light `01320c` dispatched its authored `OnTrigger`
and advanced to stage 190 while Bendu stood in the flame at the
original saved position. `ShiveringIslesCarryingAgnonFlame` has
SHA-256 `47fcae860d5a30a4baf29951d6871eb2705f5f9e93a7c93d69159b350f6f685a`.
All 2,445 engine and 3,369 component tests passed in
`cylarne-agnon-phantom-engine-01/verification.json`. The runtime SHA-256 was
`814c7e638e216816e4a50e31ce14d64ff4668e24b7f1e9f024d20ac85968b375`.

### The Great Torch

The first replays reached stage 200 while leaving both braziers dark.
The winning `0400ce` and `0400cf` triggers run their stage timer even
when `IsSpellTarget` fails. `AddSpell` had deferred the authored Flame
ability `013209`, so the brazier-enable branch never ran.

The Flame ability now runs its start, update and finish events, persists
ownership and script locals, and renders the particle portion of the
player shader. Existing saves at the carry stage recover the missing
ability before either torch is lit.

`isles-agnon-carried-fresh-220` acquired the ability from the courtyard
flame, used the atlas to travel to Crucible, spoke to Dervenin at stage
196, chose Mania at 198, and crossed trigger `018de7`. The quest removed
the ability and enabled the Mania brazier `06d428`.
`ShiveringIslesManiaBrazierIgnited` has SHA-256
`aefdb9d5d22c699727eb75715e3a96bc2befd01eb6a71acc8a5c73dae626b055`.

`isles-agnon-carried-legacy-221` cold-loaded the old Sacellum approach
save at stage 190 and restored the ability. Bendu spoke to Arctus at
stage 195, chose Dementia at 199, and crossed trigger `0400d4`.
`ShiveringIslesDementiaBrazierIgnited` has SHA-256
`4ac09ae1cb4f4eb10c5a1d2336cf2620d59101051d8645b290dd5cb023503ceb`.

Both saves show the selected brazier enabled, the other disabled, and
the carried ability and its effect instance removed. *The Cold Flame
of Agnon* ended at stage 200 and *Ritual of Accession* started at stage
5. Sheogorath sent Bendu to the priests at stage 8. All 2,445 engine
tests passed in `agnon-carried-flame-engine-01/verification.json`.
The replay runtime SHA-256 was
`d559b7bdd1b5ec9e2e5dc985c1d8426db38bbd2d69f463796bddc9bccd41499b`.

Both brazier scripts used the `SAA` alias to reveal Sheogorath. His
load script also used it to hide him at the carry stage. The engine
now dispatches the alias through the existing `SetActorAlpha` command.
`isles-sheogorath-torch-alpha-227` cold-loaded the original Mania
approach checkpoint and recorded opacity zero on Sheogorath `013641`.
Bendu accepted Dervenin's request and crossed `018de7`. The authored
trigger restored opacity to one, lit the Mania brazier and started
*Ritual of Accession*. The before and after saves preserve both the
opacity and light state. All 2,445 engine tests passed in
`agnon-sheogorath-alpha-engine-01/verification.json`. The replay
runtime SHA-256 was
`084ba5c598c94ffd1189f1d5949ba090659b8a95b22210b0562c8044afbd0b19`.

### Ulfri's recovery during the counterattack

At stage 105, the original `ShiveringIslesAltarCornerCollision`
checkpoint reproduced a frame error on two cold loads. Ulfri's Get Up
idle queried `IsWaiting`, and the engine threw on each update. Player
movement resumed when the authored Wander procedure array became
available to the query evaluator.

The winning `01951a` package has authored type 5 and flags `0x43002`.
The original executable selects procedure array 1 for type 5. Twelve
native cases in `cylarne-ulfri-wander-native-oracle.json` exercised
each cursor with and without the explicit waiting flag, including
when combat controlled the actor. The authored array contains no WAIT
procedure, and the forced waiting flag still governs the query.

`isles-ulfri-wander-getup-224` cold-loaded the stalled save. Bendu
walked clear of the corner and Ulfri completed two get-up sequences.
`ShiveringIslesGetUpRecoveryVerified` has SHA-256
`0203d855a840bbd89db32074406b42dfacc3b90e9c82ebed3b733a4230173147`.
The replay runtime SHA-256 was
`fcb9af3f4da3468b613d30505d111cdbf3c40a001811ecdac2a960bef9f5c2b9`.
All 2,445 engine and 3,370 component tests passed in
`cylarne-wander-getup-engine-04/verification.json`.

## Ritual of Accession

### The Greenmote Silo

Bendu waited until noon and followed Wide-Eye from the garden.
In `isles-mania-ritual-wide-eye-226`, watch trigger `07b370`
advanced the quest to stage 18. Wide-Eye opened the hidden passage
and stage 20 restored player controls.

The visible ladder had a collision surface between its rungs. An
isolated original-executable probe, `original-isles-mania-ladder-229`,
set up the open passage and used Space to enter the silo. At the
fork's saved lower lip, the rendered ray had no target within 150
or 166 units. The collision ray hit ladder `0167e7` within 150.

Oblivion gameplay focus can now use the first unobstructed collision
hit on an enabled teleport reference when no usable target was found
by the rendered ray. `isles-mania-silo-ladder-recovery-231` cold-loaded
the stalled approach and verified the same ray result. The ladder
tooltip appeared, and Space ran its authored activation script and
entered the Greenmote Silo. All 2,445 engine tests passed in
`mania-ladder-activation-engine-01/verification.json`. The replay
runtime SHA-256 was
`6cdc4ec82123b8f2e3cf96baa3b593b6a5b1eac3d70b1a1122de13cd2609bde7`.

### The succession rituals

Bendu snuck through the silo and activated the Greenmote pile twice.
`ShiveringIslesGreenmoteTwoDosesCollected` records stage 25 and exactly
two doses. Some patrols detected Bendu during this route. He climbed
back to the Palace Grounds and entered the Duke's Quarters in the late
afternoon. The meal on the table and Thadon's wine on the middle shelf
each consumed one dose. `ShiveringIslesThadonMealAndWineDrugged` records
stage 30 and zero remaining doses, with SHA-256
`aa8c3f867a699ab0f6002df052022955a0c83d3c9bb0d2ccbd987f90589f89d0`.
Bendu returned to the House of Mania in time for Gundlar to serve the
meal. Stage 35 disabled movement and Thadon's speech began. The
Gamescope session ended during the speech after a libei event error.

The cold replay in `isles-mania-feast-stage35-cold-233` resumed the
speech, played Thadon's collapse, and restored controls at stage 40.
Bendu collected Thadon's blood, offered it at the altar, heard Dervenin
proclaim him Duke of Mania, and witnessed Syl's departure. Sheogorath
awarded the Ring of Lordship and the power to summon a Golden Saint.
The handoff save records stage 200 and *Retaking the Fringe* stage 5,
with SHA-256
`8aa8ab18cae70d9ff12d117598067ff72250a1994a2bae55a060dd8b205f0087`.
The runtime trace showed that the stage 200 result stopped at
`SetCellOwnership SENSDukesQuarters`. This also interrupted the
subsequent cleanup of Thadon and the served meal.

The original `SetCellOwnership` command defaults to the player base
when the owner is omitted. Its executable handler writes the owner to
the cell and preserves the rank and permission global. The fork now
saves these ownership changes and uses them in trespass, acquisition,
and AI ownership queries. The stage 200 replay in
`isles-mania-quarters-transfer-241` assigned Duke's Quarters `04fe1b`
to the player `000007`, disabled Thadon and the tray, and advanced
*Retaking the Fringe* to stage 5. The save SHA-256 is
`048e550a706956d37ac1eb3ea5b0b1de610f9f0e954c03e45c587be3d634135c`.
The independent save read and fresh process in
`isles-mania-quarters-transfer-cold-242` agreed on those values.
The game binary SHA-256 was
`89dc6d18abd69613d8c2d0f2987c1964310262718736121b52a637b982bd8bd2`.
All 2,446 engine tests and 3,370 component tests matched their exact
inventories in `mania-cell-ownership-integration-03/verification-post-run.json`.
The Fringe result then reported unsupported `ResetInterior` for
Xeddefen after switching the quest's world markers and doors.

In the missed-feast replay, Bendu stayed in the Palace Grounds until
Thadon died. Gundlar finished serving after midnight, so the authored
offscreen check fired the following evening. Bendu returned at stage 35
and received the late-arrival journal entry, then took blood from the
body at stage 45. `ShiveringIslesMissedFeastBloodCollected` in
`isles-mania-missed-feast-236` has SHA-256
`88e3362f01c07337d4aae93e32664a86d374cf05553d7d6c4895fe7d0ebb675b`.
In the console-prepared original-game fixture, a six-hour wait from
18:43 left Thadon alive after midnight. The next evening, Gundlar was
in the House of Mania, and a later wait left Thadon dead offscreen.
See `original-isles-feast-wait-237` for the screenshots and input hashes.

In Dementia, Voice of the Emperor persuaded Kithlan to hand over his
key. Anya's disposition reached 57 after the same spell, short of the
authored threshold of 60. Bendu proceeded with Kithlan alone, defeated
both royal guards, and heard Kithlan explain the decoy. In the garden,
he activated the Bust of Sheogorath and took the exposed ladder into
Xirethard. `ShiveringIslesSylTunnelEntered` records stage 28 and the
first Xirethard cell, with SHA-256
`7ca4a7a67371afa932becb76fea72b539e25e7b96813e04af8a3478a86b0a126`.

The already-promoted campaign save carried the same missing leveled
equipment previously found at Cylarne. A replay copy took the
inventory additions from the migration of the common version 90
ancestor for 13 Xirethard actors whose stock still matched that
ancestor. `xirethard-legacy-gear.json` records the additions and both
source hashes. In `isles-dementia-xirethard-equipment-235` the first
guard wore her armor and landed blows with a Dark Shortsword.
Bendu defeated her and one archer before crossing the upper bridge.
Bendu used both Xirethard Depths switches and crossed their opened
walls. On the second attempt at the royal chamber he defeated Syl and
one guard with Dawnfang, took the heart from Syl's inventory, and
escaped through the eastern door. `ShiveringIslesSylHeartCollected`
records stage 35 in `isles-dementia-syl-combat-retry-240`, with SHA-256
`b02dfd7c74ef0e22927c246eaa499bdc7fd73bb2dec09382b41c35cdd790ca16`.

## Xeddefen reset at the start of Retaking the Fringe

The two stage 5 journal branches each request resets for
`XPXeddefen01`, `XPXeddefen02`, and `XPXeddefen03` after changing
the ordered Fringe world markers and doors. The old engine reported an
unsupported command for all three requests.

Original executable SHA-256
`a8f313845c1545e9a60e1e995961eef4c033115da9443f6d756341df3c2b7dc6`
identifies opcode `0x1127` and the handler at `0x506260`. It marks the
cell's reset timestamp due and sets the interior expiration flag.
In the isolated original-game fixture `original-isles-resetinterior-244`,
The player took all stock from urn `079f70`, verified the urn was empty,
ran the command while outside Xeddefen, and returned to find rerolled
loot. Door `0109e4` kept its scripted lock throughout. This chunk
covers the quest's deferred reset, respawning container stock and the
preserved door state. Actor respawn and original save-time cell cleanup
remain outside the verified behavior.

On the Dementia route Bendu escaped Xirethard with Syl's heart,
defeated three pursuing Dark Seducers, and reached the Sacellum.
The altar consumed the heart and Arctus proclaimed Bendu Duke at
stage 40. After Thadon's interruption and departure, Sheogorath
completed the succession at stage 200 and started *Retaking the Fringe*.
In `isles-dementia-reset-fixed-248` the resulting stage 5 entry 0
queued all three cells. `ShiveringIslesDementiaRetakingResetQueued`
has SHA-256
`203823fb5d3ddfd52380c4cc1cd8c68db007f3432d41b382db8e8b619584952b`.
A cold process in `isles-dementia-reset-cold-249` saved the same
pending set. Separate diagnostic cell entries applied the three
resets to 6, 1, and 1 respawning containers respectively, and the
subsequent save had an empty pending set. The diagnostic used console
cell transitions. The campaign resumes from the cold save taken
before those transitions.

In `isles-mania-reset-fixed-250`, Sheogorath's reward ran the stage 5
entry 1 result and queued the same three cells.
`ShiveringIslesManiaRetakingResetQueued` has SHA-256
`a50741aec9ae2dd87ad01f8dff285f64a62ccc7333a867412f162c74256b8790`.
Both live branch replays used game binary SHA-256
`7a37f5582393edb377eb6458c49652bdb818d9d63be3dbdb29f1506c616875b3`.

The focused regression verified deferred restocking, preservation
of non-respawning stock, and one-time application. All 2,447 engine
and 3,370 component tests matched the inventories in
`retaking-interior-reset-integration-07/verification.json`.
Repository-wide Python discovery reported 20 errors in four legacy
M15 fixture modules that reject the current schema. Running the same
modules with the unmodified schema 127 reader reproduced all 20 errors.

## Passwall opening encounter and troop race conditions

The stage 20 trigger originally rejected its count-two `PlaceAtMe`
call in replay 245, so neither marker created its opening Knights.
The count-one stage 26 waves did start, but their native actor placement
materialized an empty inventory before authored stock could resolve.
The troop-order GameMode script also stopped at `GetIsRace`.

Original executable SHA-256
`a8f313845c1545e9a60e1e995961eef4c033115da9443f6d756341df3c2b7dc6`
shows the positive-count placement loop at `0x5152c4` and direct NPC
race selection at `0x4f6f40`. Isolated original replay 251 placed two
equipped Knights with one command. Their observed spacing was about
42 units after the player moved. The fork gives grouped actors a
48-unit local offset while preserving the count-one position.
Fresh actor placement resolves authored stock and full actor copies
preserve the source inventory.

In replay 254, Bendu reached stage 20 through the normal road trigger.
Three Knights from the two authored calls spawned, equipped their
armor `041f1c` and sword `041f2f`, and fought Desha. The checkpoint
`ShiveringIslesRetakingInitialKnightsEquipped` has SHA-256
`d4a96f83ff19a92eb3bfb624b00f458a9847b2e3d077ff3f5be7b4ef2136395a`.
Cold replay 255 resaved the fight as
`ShiveringIslesRetakingOpeningKnightsCold`, SHA-256
`4854e438dc20ae3f30e1f7a874ca3ace19553e1a2c360ab3ae93a5af79308a2c`.
Independent save inspection confirmed all three exact reference
identities and both equipment slots in the cold save. The first
player-issued bow order reached the Golden Saint branch of `0179fb`,
equipped the bow and 30 arrows, and exposed the following
`SetCombatStyle` blocker before the package reevaluation. Later replays covered
orders and all three waves.

Runtime SHA-256
`d7a04d993827acd551c942bc3e4e854fb5b177c0809c90c689d4e92747f1f452`.
The exact inventories under
`build/oblivion-compat/shivering-isles/passwall-orders-spawns-integration-02/verification.json`
passed all 2,448 engine and 3,370 component tests.

## Passwall combat style and deployment

The winning `0179fb` script equips each soldier after the player
chooses an order. It then sets the combat style, marks the order
complete, raises alert and evaluates the package. The unsupported
style command aborted that sequence and restarted equipment changes
on subsequent updates.

In original executable
`a8f313845c1545e9a60e1e995961eef4c033115da9443f6d756341df3c2b7dc6`,
opcode `10b1` dispatches through `0x505250` and `0x5e0fb0`.
The NPC setter `0x521b40` and creature setter `0x51c6c0` write the
shared actor base and mark it changed. The fork saves that override
in schema 129 and uses the effective style for live and restored
combat policies.

Replay 257 cold-loaded the stalled archer order. The next update
applied the archer style, raised alert and evaluated the package in
one pass. The player then ordered both axe soldiers and the sword
and shield flanker through normal dialogue. The resulting
`ShiveringIslesRetakingAllTroopsEquipped` has SHA-256
`b4b69f57311ab3b07d5f7fe8dd633fce9b84b8c30978c847c99ef14474203812`.
Cold replay 259 independently retained the four styles, equipped
items and completion flags. The cold save
`ShiveringIslesRetakingTroopOrdersCold` has SHA-256
`30f4e1522ac340c7510b24dfd3a0e52011edabae3540b976cd9ff1d1a9ae9cc9`.
The first wave spawned three equipped Knights after Bendu told Desha
the troops were ready. The flanker and Bendu each defeated one.

Runtime SHA-256
`39eb53ec778b0721410d7435620e4884300ce9a7ea63cd62fb9d5db90fa39bcd`.
The integration gate passed all 2,449 engine and 3,370 component tests
in `passwall-style-integration-03/verification.json`. The 219 targeted
Python save-state tests also passed.

## Ulfri's counterattack through the Great Torch

Replay 252 continued the Dark Seducer counterattack from stage 105.
Bendu defeated Kaneh, opened the passage gate with its wall switch,
defeated the final Saint, and returned to Ulfri. Her altar package
completed and she lit the Flame of Agnon. Bendu touched the courtyard
flame at stage 190 and saved `ShiveringIslesUlfriCarriesAgnon`, SHA-256
`1921df3a4b0b94214c819c6596b0de0d85d066c9a31f72aac262ab79cd803dff`.

Replay 258 cold-loaded that save, travelled to Crucible and pledged
the flame to Arctus. Crossing the Dementia torch trigger enabled
the brazier `06d429` and removed the carried ability `013209`.
*The Cold Flame of Agnon* reached stage 200 and *Ritual of Accession*
started at stage 5. `ShiveringIslesUlfriDementiaBrazierLit` has
SHA-256 `5bc38a817803f5fd91dc1a0768c18124e49cc571a9ad9b4bcef7cc56fb344c05`.

## Accession summon powers

After accession, both reward powers appeared in the magic menu.
The native player cast dispatcher had no handler for either reward.
In the original executable
`a8f313845c1545e9a60e1e995961eef4c033115da9443f6d756341df3c2b7dc6`,
a normal cast placed an equipped Golden Saint and recorded daily use.
A controlled cast confirmed the Dark Seducer counterpart. Winning
records link `03161e` and `03161d` through `Z010` and `Z009`
to the equipped actors `0459a8` and `0459a9`. Both powers are
self-cast for 60 seconds and cost zero Magicka.

The fork now places the authored actor near Bendu, gives it a follower
relationship, and stores its remaining lifetime and the player's daily
use. Placement uses a 96-unit offset. Replay 261 cast through the
normal magic controls after the Golden Saint accession and recorded the
equipped summon in `ShiveringIslesPasswallGoldenSaintActive`, SHA-256
`12c45d1ea3d12269e7e86abea0a5c7a94a852100e6cf2bc8a05d264eac8b9be1`.
Replay 262 cast the Dark Seducer power earned through the other
accession and saved `ShiveringIslesDementiaDarkSeducerActive`, SHA-256
`caad049dcbdd6d84066e78a927115f0bc541d26368f741518ff0ba4e406ea428`.

Replay 263 cold-loaded the Dark Seducer save, rejected a second cast
that day, and saved the same enabled actor with 55.59 seconds left.
Waiting one hour disabled the actor and retained the day's power use.
After waiting overnight, Bendu cast again and took the ordinary Sacellum
door to Crucible. The same summon from that cast arrived in Crucible
with 54.73 seconds remaining. The cold, expiry, and door saves have
SHA-256 values `cfbe60c3c8cdaed72b1708ed0cbe198410942196b0dac123aa211a4b0cfde517`,
`647c81e4a6d3bfb5f405ad65144a72d4b5c7cbb1a9053ba56d85412be5ae2467`,
and `e8abc7ed58593249c8cc1b41d219a796ffc0781dfb7feefb96b7969097be7655`.

The final runtime has SHA-256
`75e35d6f0568b6fc29e62ad9dd8f2fa19f33119813bc2b21a6fc570fa2fce9cd`.
The integration gate passed all 2,449 engine and 3,370 component
tests in `passwall-summon-integration-04/verification.json`.

On the same Mania replay, all nine Knights fell across the three
Passwall waves. The quest advanced to stage 30. Desha's ordinary
dialogue advanced it to stage 35 and opened the way to Xeddefen.
`ShiveringIslesPasswallCounterattack` has SHA-256
`14ffb9053bcaa93ce00f738a8ae98926c3544e26c603613ffe7f710a0489abf1`.

## Passwall's opening regeneration

The four Mazken assigned to Passwall carry ability `052fdf` from
their actor bases. It restores five Health per second during the
opening fight. The stage 20 battle controller removes it after the
three starting Knights die.

Replay 263 lost the third Mazken, `0179db`, during that opening.
The fork's ongoing Health update read innate restoration only from
creature records. NPC restoration now uses the same update, and
ObScript uses the same base-spell lookup when testing, adding or
removing the ability.

Replay 265 cold-loaded the same Dementia Fringe entrance. All
three starting Knights fell and all four Mazken survived. The
authored script removed the ability from each of them. Independent
inspection of `ShiveringIslesDementiaOpeningAllFourSurvived` confirmed
all four living actor states and all four saved removal flags.
The save has SHA-256
`eb5afc346d57fc4be7b102900e11144513c6781d96a2ea7a9699d539da89dcca`.

Runtime SHA-256
`dee92d6894cd9993ddc1888aa2ce5cf5f0e69c8b2c85b529e475f29504b93a9c`.
The integration gate passed all 2,449 engine and 3,370 component
tests in `passwall-regeneration-integration-02/verification.json`.

## Udico's recovery and the Passwall movement lock

Udico fell during the opening encounter and reached the stock
`EscortWaitingWave` condition while getting back up. His selected
Ambush package was `08e8e8`. Evaluating its waiting state raised
an error every frame before physics ran. Replays 268–270 reproduced
the lock from `ShiveringIslesPasswallPlayerWedged`, SHA-256
`ef26a8580ea26260164ba554cac2539b363227569f5d5381746ea7e9dbc9bfca`.

The original executable selects procedure array 32 for Ambush
packages. Its entries have no Wait procedure, so the package's
waiting flag supplies the answer. See
`passwall-getup-ambush-oracle.txt` for the executable instructions
and winning records, and `passwall-getup-ambush-red-01` for the
failing regression.

Replay 271 cold-loaded the locked save. Udico completed physical
recovery through states 3, 5, 6 and 0, approached Bendu and gave the
opening report. Bendu chose to command the Mazken directly, reaching
stage 25, and walked roughly 197 game units away from the former
stuck position. The stage 25 save is audited in
`passwall-getup-recovered-audit-271.txt`.

Runtime SHA-256
`a84003685ea2c0f2e9d4377fad0325750a4cfe6047cb76693789e45b36957a9f`.
All 2,449 engine and 3,371 component tests passed in
`passwall-getup-ambush-integration-02/verification.json`.

## Blessing of Dementia at Xeddefen

At stage 45, Bendu selected the power he earned at the Dementia gate.
The cast input produced no spell while three Knights closed in. The
winning `08f024` record gives a targeted Demoralize effect with a
30-foot radius and a 10-second duration. An isolated original-game
probe observed a level-one Knight flee at unchanged Confidence and
resume combat after the effect expired. A second cast that day was
rejected. `dementia-blessing-original-observation-273.txt` records
the executable hash and observations.

The repaired power uses the authored projectile and lets affected
actors retreat while retaining their combat targets. The magnitude
conversion reaches level 12 at full effectiveness. The original-game
probe covered level one.

Replay 274 cold-loaded the healed lower-ambush checkpoint. Bendu cast
once and sent Knights `017199`, `01719b`, and `01719c` into retreat.
The active save contains all three timers and one use of `08f024`.
Bendu reached Xeddefen, Fane at full health. The Fane checkpoint has
SHA-256 `9f4a608226708cb48eb05097932de23885ab5aa9d7da73bd50ae4e8e6456086f`.

Replay 275 cold-loaded the active save, rejected the same-day recast,
and recorded the three Knights farther away with 7.83 seconds left.
The expired save confirms that all three timers cleared and the daily
use persisted. Independent inspection is in
`dementia-blessing-cold-active-audit-275.txt` and
`dementia-blessing-cold-expired-audit-275.txt`.

Runtime SHA-256
`1f8cdaa5ba6ebe7436aa543bfbc16a817f4de8f95527a8fb59cd1339f8b784bb`.
All 2,450 engine and 3,371 component tests passed in
`dementia-blessing-integration-02/verification.json`.
All 219 targeted Python runtime-state tests passed.

## Xeddefen obelisk activation

At the west face of the Great Chamber obelisk, the activation ray hit
the unnamed lightning effect `08da0a`. On the previous build, Space
selected that effect and left Bendu without a prompt. The south face
worked. An isolated original-game probe opened the Heart prompt from
the west, including at a 24-degree downward pitch. The executable
hash, coordinates, and screenshots are recorded in
`xeddefen-obelisk-original-west-278.txt`.

The focus pick now resolves that unnamed effect to the named obelisk
`04fe0a` when both references occupy the same position in the same
loaded cell and the obelisk is enabled. The surface hit still determines
activation distance. Replay 279 saved the failing position with three
Hearts. Replay 280 cold-loaded that save and reopened the authored prompt
with Space from the same coordinates. Declining retained three Hearts.
Accepting consumed one and left the quest at stage 50. Both saves are
independently inspected in `xeddefen-obelisk-west-fixed-save-audit-280.txt`.

The main southern approach also exercised the authored power-down,
stage 70, and the door to Felles. Its overload checkpoint has SHA-256
`ad9d1600bd65c7e606c67f2e357a4fa0f789767c218e39afc252a8bab99a30f8`.

Fixed runtime SHA-256
`916f7a69b5cc653eb078a76e881dd7b866f342e1d8e0fa5ee09b6baf3a7014a0`.
All 2,450 engine and 3,371 component tests passed in
`obelisk-focus-integration-01/verification.json`.

## Udico's route through the Great Chamber

Replay 519 resumed from the Fane entrance and followed the lower
passage after replay 517 had shown both upper gates working. Bendu
summoned a Dark Seducer, defeated both opening Knights, and took a
Heart of Order. After resting, he defeated the keeper and took a
second Heart. He opened the last Fane gate and entered the Great
Chamber through door `0106b1`.

The approach advanced the quest to stage 50. Three Flare casts from
the staircase defeated the placed Knight `04fe10`, whose Heart
brought the total to three. Bendu used the obelisk's ordinary prompts
and waited for its spawn animation between insertions. The collapse
advanced the quest to stage 70 as he withdrew up the stairs. The
native save records zero Hearts and the stage 70 journal entry.
The inventory and quest audits are `xeddefen-udico-two-hearts-519.txt`,
`xeddefen-udico-three-hearts-519.txt`, and
`xeddefen-udico-collapse-519.txt`. The stage 70 save has SHA-256
`390305b76082dc19f39915377c1c03f60b62f7770e2c3fed6fdab7b54107bf6c`.

## Felles and Fales Knight equipment

The carried-forward campaign had empty inventories for all ten placed
Hold Position Knights in Felles and Fales. In the isolated original
level-one probe, both examined Knights wore Order armor and carried a
sword. The two Knight bases share the same equipment lists. The save
migration restores that equipment for living Knights with completely
empty inventories from the affected versions. Replay 284 loaded the
original campaign checkpoint, inspected all ten Knights, and observed an
actual sword attack. Replay 286 cold-loaded the repaired save and found
the same equipment and counts. The independent audits are
`xeddefen-all-hold-position-stock-audit-284.txt` and
`xeddefen-stock-cold-persisted-audit-286.txt`.

Runtime `148857f29d90a2960b1b9384ce79e5d1155b25ed59f08a8384ecb0c6555c4165`
passed all 2,450 engine tests, 3,371 component tests, and 219 Python
runtime-state tests. The integration record is
`xeddefen-stock-integration-01/verification.json`.

Bendu completed Shelden's escort, opened the Felles gate with its
upstairs switch, and reached the exterior at stage 80. Shelden survived
and spoke about rebuilding Passwall. The stage 80 save is
`3dead8c11f3b2d03156121ee5c7829ba0164545acbd6d1413994f1a5de2a9393`.
That checkpoint precedes the Fales gate conversation and the return
through pursuing Knights to Desha.

## Shelden's second call in Fales

Original Oblivion's `Player.GetLOS` sees the metal gate `079b55` from
Shelden's passage, even when the camera points away. A corner farther
back blocks the check. The isolated original coordinates and captures
are in `xeddefen-fales-original-gate-los-285.txt`. The fork had sent
scenery targets through actor-only sightline handling, so the good
response never played on the original campaign run.

The player now tests scenery from the camera to its rendered bounds
and accepts a hit on the target itself. Replay 291 walked from Fales
entry, heard `079bdd` and then `079b66`, and continued south beyond the
alternate bark trigger. The quest stayed at stage 70 and the second
trigger recorded its completion with `SheldenCutoff` at 5. The
independent audit is `xeddefen-fales-gate-los-audit-289-291.txt`.
Loading between the two lines exposed a separate reset of the saved
conversation state.

Runtime `50dd711bac1ee819b8480164e58b517bc2a39da80ca8bf66fa098b0287c67494`
passed all 2,450 engine and 3,371 component tests in
`xeddefen-scenery-integration-01/verification.json`.

## Reloading during Shelden's Fales conversation

An original-game fixture kept `SheldenCutoff` at 3 after a warm load
and a cold restart with the first bark trigger still enabled. In replay
289, the fork reran that trigger's `OnLoad`, reset the saved value to 2,
and played the first line again at the gate. Receiving `OnLoad` again
on a later visit remains supported.

Replay 294 cold-loaded the same campaign save with the first line
already heard. It played the next line `079b66` and advanced the scene
to 5. Replay 295 cold-loaded that result and walked south past the
alternate trigger. The value stayed at 5 and neither line replayed.
The independent save inspection is `xeddefen-fales-onload-audit-294-295.txt`.
Runtime `123a2a062f1276ef504a602ca499b2a423315cddbf740894d767a0af473c0152`
passed all 2,450 engine and 3,371 component tests in
`xeddefen-onload-integration-01/verification.json`.

## Reporting to Desha and resuming movement at Passwall

Bendu and Aurig Desha fought the Knights pursuing him into Passwall.
Desha recovered after being knocked unconscious and gave her authored
report. The greeting `017973` advanced Retaking the Fringe to stage
100, started its aftermath quest, and enabled the palace trophy. The
stage 100 save and combat attribution are inspected in
`retaking-desha-stage100-audit-290.txt`.

On the return road, Shelden's essential recovery reached the
`EscortWaitingWave` animation condition while his Sleep package
`14c47a` was active. The unavailable condition aborted every frame,
blocking movement and casting. The original executable assigns Sleep
procedure array 4, whose entries have no Wait procedure. The fork now
uses that array for the waiting check. A live recovery with a genuinely
unavailable idle condition also uses the existing recovery without an
idle and logs the actor and condition.

Replay 298 cold-loaded the exact stuck save. Shelden progressed from
knocked state 3 through 5 and 6 to 0. Bendu moved on the road and made
a new save. Independent inspection confirmed Shelden alive, the ragdoll
retired, and the stage 100 journal preserved in
`passwall-stage100-getup-sleep-recovered-298.txt`. Runtime
`bfb5460e20b160a7bc66b11bc31828295aa9b3eb461abcc83b5f7fea4c1b0f48`
passed all 2,450 engine and 3,372 component tests in
`passwall-sleep-getup-integration-01/verification.json`.

## Refusing Shelden and returning to the palace

The refusal in dialogue `018704` left Shelden behind. Bendu defeated
two Knights, opened the upstairs switch in Felles, and took the Fales
door. The quest script killed Shelden when Bendu changed cells. Bendu
crossed Fales, used the exterior door, and reached stage 80 alive.
The save has SHA-256
`4c4436463a172aed31ea06793f53e966d84cebfef633a7fa91d747e4a4f5996a`.
The independent inspection is `xeddefen-refusal-stage80-audit-299.txt`.

Replay 519 took the same refusal after Udico's counterattack. Bendu
used the Blessing of Dementia to reach the switch, healed while
retreating through the cutoff, and escaped Fales. Shelden died when
Bendu left Felles. The stage 80 save and native snapshot agree on
Shelden's death and Bendu's arrival outside. Bendu recovered, walked
back to Udico, and heard her report `01796c`, which advanced the quest
to stage 100 and started the aftermath quest. The verified save
`ShiveringIslesUdicoRefusalReported519` has SHA-256
`5a12d8351d338486cb93c4a70568fec7b7c09dfd4ab478a1fb31a956ec98760c`.
The audits are `xeddefen-udico-refusal-stage80-519.txt` and
`xeddefen-udico-refusal-stage100-live-519.json`.

On Udico's route, Bendu crossed back through door `05541a` and
traveled from the main Isles atlas to New Sheoth Palace. Sheogorath's
greeting `01b081` completed *Retaking the Fringe* at stage 200 and
advanced *Rebuilding the Gatekeeper* to stage 10. The Xaselm marker
was revealed. The native save `ShiveringIslesUdicoGatekeeperCommissioned519`
matches the live snapshot and has SHA-256
`b4718a6829f5c87fd243970a425c7335c6a984f6fdcf98e3c920903d5d80373b`.
The audits are `udico-stage200-gatekeeper-stage10-audit-519.txt`
and `udico-stage200-gatekeeper-stage10-live-519.json`.

On the escort route, Bendu returned through the Gates of Madness.
An engaged Germinal Gnarl from the mainland road blocked fast travel
and later attacked. After Bendu defeated it, the atlas took him to New
Sheoth Palace. Sheogorath's greeting `01b081` completed *Retaking the
Fringe* at stage 200, ran stages 5 and 10 of *Rebuilding the Gatekeeper*,
and revealed Xaselm. The commission checkpoint has SHA-256
`96e9af2aedf4fc53ad60becfd6884958f38abbff9fd29fa06193f1f4a75be3d2`.
The independent inspection is
`retaking-stage200-gatekeeper-stage10-audit-298.txt`.

## Personality potions and Anya's disposition

The earlier court replay measured Anya at disposition 27. Voice of the
Emperor raised it to 57, three points below her cooperation threshold.
In original Oblivion, the Strong Potion of Personality consumed one
item, raised Personality from 50 to 70, and returned it to 50 when the
effect expired. The stock records for the weak, standard, and strong
potions provide 10, 15, and 20 points for 30 seconds.

On the previous fork build, using the strong potion left the item and
Personality unchanged. The repaired build applies the existing timed
attribute effect, and cold reload preserved the consumed count and
active bonus. The effect expired once and the saved Personality
returned to 50. The stock probe and fork inspections are
`personality-potion-original-302.txt` and
`personality-potion-runtime-audit-305-304-306.txt`.

In a diagnostic copy of the court save with one supplied potion, Bendu
drank it, used Voice of the Emperor, and reached disposition 62. Anya
gave her authored agreement `013ffb` and offered to draw two guards
away from Syl's wing. The campaign shopping route reached Falanu,
whose current stock had no Personality potion. Later replays covered
ordinary acquisition and both the Anya-only and joint routes.

Runtime `216150d161295e4e9944002bfa9d7fd8bfe31fed7689ff044f8d66e2b224be53`
passed all 2,451 engine tests in
`personality-potion-engine-03/verification.json`.

## Wait feedback on the Xaselm trail

After Bendu survived an Elytra ambush with the summoned Golden Saint,
the wait key displayed the raw setting name `sNotifyMessage2`. The
wait restriction itself worked. Original Oblivion displayed “You
cannot wait when enemies are nearby” for an engaged enemy beyond
immediate melee range. The fork now uses its native game settings
for the enemy, underwater, and bed messages.

Cold replay 308 loaded the exact post-ambush campaign save, SHA-256
`09969af4028a1eff21695a98a8e6f19831088b88da13fb35ab75e83601ae5175`.
Pressing the wait key kept eligibility flags at 12 and displayed “You
cannot wait when enemies are nearby.” The original screenshot is
`original-isles-fales-cold-reload-293/OriginalFringeEngagedFarWait.jpg`.
The corrected screenshot is
`isles-native-rest-feedback-308/XaselmWaitDenied-4.jpg`. The
underwater and bed text paths were checked against the winning
records. Runtime
`9cf9699c2909b43b5c2bb08a0387afaef36b157c4c0b1305de85a9ec621b4f1a`
passed all 2,451 engine tests in
`native-rest-feedback-02/verification.json`.

## Dropping gear in Xaselm

Bendu tried to drop broken Rusty Iron Greaves from his inventory at
the Xaselm entrance. When the cursor pointed into open space, the
older build rejected the drop and kept the greaves. Replay 322
reproduced the rejection and then successfully dropped the same pair
when Bendu aimed at the nearby door. In an isolated original
Oblivion test, dropping an unequipped Steel Cuirass while aiming into
open space removed it from inventory and released it beneath the
player's hands.

The repaired build releases loose items in front of the player when
there is no surface under the cursor. It uses the player's position
if the path ahead is obstructed. Replay 326 loaded the same campaign
checkpoint used in replay 322 and dropped the greaves from the normal
inventory screen. Bendu closed the inventory and saved. An independent
comparison of the saves found the inventory count fall from one to
zero and one enabled physical greaves reference in Xaselm
(`010330`), with condition 0 and Bendu identified as the dropper.
The output save SHA-256 is
`ff33b1e69f472c50d6b792bd465b22db0f378116bafeb8a24a2952a6202af7b3`.
The runtime SHA-256 is
`6f791676a11e0b6bc96d9493d9b71fe48f3b3bec383097e1e19da5c62f0800d0`.
All 2,451 engine tests passed in
`inventory-drop-surface-04/verification.json`.

## Crossing Xaselm

Bendu cleared the skeletons and the archer, then fought the first
two Flesh Atronachs with Dawnfang and a summoned Golden Saint. The
Saint defeated the third Atronach near the lower switches. Bendu used
both buttons, `054c77` and `054c78`, and rested. The resulting
`ShiveringIslesXaselmTrapsDisarmed328` save has SHA-256
`a9e58bb1bc7409b4b75ed6c829e2414cd901d4a003d70fe80de80999065d3781`.

Cold replay 330 loaded that checkpoint, crossed the lower floor and
opened the upper gate using button `043705`. Bendu defeated the
last guard with help from the Golden Saint and entered the Experiment
Chambers through door `01866d`. The resulting save records Bendu in
cell `010359` and *Rebuilding the Gatekeeper* at stage 10. An
independent inspection of both saves found the two trap triggers,
`043628` and `04362a`, still switched off after the cold replay.
The Experiment Chambers save has SHA-256
`048564eb015868019987a199a418ebc6c145648965a7cde26f1dc6292a34ccd0`.

On the Dementia course, Bendu approached from Blackroot Lair along
the eastern slope and used the Xaselm stairs to reach the entrance.
The lower rooms on this run contained a skinned hound and two
skeletons where the earlier run encountered Flesh Atronachs. Bendu
defeated them with Flare and disabled both traps with buttons
`054c77` and `054c78`.

After a cold reload, replay 529 used button `043705` to open the
upper gate. The guard resisted most of Flare's damage and killed
Bendu. Replay 530 loaded the checkpoint just inside that gate.
Bendu summoned a Dark Seducer before rounding the corner and
defeated the Mangled Flesh Atronach with Duskfang. He then entered
the Experiment Chambers through `01866d` at full Health.

The stage 10 save `ShiveringIslesUdicoEnteredXaselmExperiments530`
matches the live snapshot. It records both traps switched off in the
previous cell and the final guard dead. Its SHA-256 is
`72d6a1d0a76cabacd8f64f715dd28af2bcfe0199e65930654fd5a19a32645983`.
The inspection is `udico-gatekeeper-xaselm-experiments-530.json`.

Replays 530 through 534 cleared the Experiment Chambers on the Dementia
course. Bendu used Duskfang and the summoned Dark Seducer against the
interior guards, then used Flare from the stairs to defeat two skinned
hounds. He opened faction-owned door `04405f` and used Duskfang against
the last Mangled Flesh Atronach. He entered the Sanctum with full Health
through `01868d`, then spoke to Relmyna beside the cages. She gave him
key `01b068` and revealed the Ordered Gardens. He opened `0440f0`
and used the secret exit `01ae38`.

Both the audience and exit saves match their live snapshots. The exit
save `ShiveringIslesUdicoXaselmSecretExit534` records cell `00d45c`,
stage 20, one key, and marker flags 3 for Xaselm's secret entrance
and 1 for the Ordered Gardens. Its SHA-256 is
`57a04d108b73b2c24a9e1a34d6e05e1f6608fe308e0f95c0addcc6e45d1bc254`.
The inspection is `udico-xaselm-audience-and-exit-534.json`.

On the Mania course, Bendu defeated the remaining Experiment Chamber
guards and Relmyna's skinned hound with Dawnfang and the Golden Saint.
The faction lock on `04405f` admitted him during the quest. He entered
the Sanctum through `01868d` and found Relmyna beside the caged victims.
He acknowledged Jayred's help, cited Sheogorath's authority, and asked
Relmyna for her magic. The voiced audience awarded key `01b068` and
advanced *Rebuilding the Gatekeeper* to stage 20.

`ShiveringIslesRelmynaGardenKey332` records both the key and the stage 20
journal entry. Bendu then opened metal door `0440f0`, followed the stairs
and used exit `01ae38`. The independent inspection of
`ShiveringIslesXaselmSecretExit332` found Bendu outside in cell `00d45c`.
Xaselm's secret entrance was available for travel, and the Ordered
Gardens marker was revealed for discovery. The exit save has SHA-256
`c7d34385b296886ce70493b7e5ac1273f4eb4966ff8144001009311edfae6bfe`.

After both courtiers agreed to help in replay 335, Bendu crossed the
private garden and used Kithlan's House Dementia Key `017237` on
`04feb4`. Entering the Duchess's quarters set stage 22 and Anya's
diversion disabled bedroom guards `053097` and `053098`. The
`ShiveringIslesJointDiversionInside335` save independently records the
unlocked door, both disabled guards, and cell `04fe1a`. Its SHA-256 is
`a499fa8a162490eb85fe550fe1d557cbb07c082e7009ca8653919c80e02d4a3c`.

## Anya and Kithlan's morning court

Bendu sold the Talisman of Abetment and a Brass Topaz Ring to Seed-Neeus
in Chorrol and bought one Strong Potion of Personality from Angalmo
for 223 gold. He returned to Dementia through the Strange Door and
waited until court. The campaign save with the purchased potion,
`ShiveringIslesAnyaPotionAtCourt329`, has SHA-256
`5d12ae6244a1a9b9a9e447cd12e2a65d7016c38396c44f37ce327b7a8a719c52`.

Anya and Kithlan's daytime packages reported arrival at court, but
both actors were still beside their bed. Cold replays 333 and 334
loaded the same campaign save, let both characters settle into sleep,
and waited eight hours through the normal wait menu. The old build
left Anya about 2,983 units from her court chair. The repaired build
skipped the old furniture exit after the schedule had already moved
her and seated her within 39 units of that chair. Kithlan likewise
moved from the bedroom to court. Both output saves kept *Ritual of
Dementia* at stage 10.

The baseline save SHA-256 is
`77954178041ac4367d6c7fe9ca8cca1eafc13e810214b0c1bae856b1cc0bbfbd`.
The corrected save, `ShiveringIslesAnyaCourtAfterWaitFixed334`,
has SHA-256
`255941a2d641c2141918124fa3a601d8efb4faf89f37a13d96545aa622ad9f66`.
Runtime
`b33459072a471b632f6f2c8f32f1f5e3d60926821a95dfc5c1e03920fecf26a3`
passed all 2,451 engine tests in `court-furniture-rest-01/verification.json`.

## Picking the Duchess's lock with Anya's help

Bendu recruited Anya alone after using the purchased potion and Voice of
the Emperor. The garden door to the Duchess's quarters, `04feb4`, was
locked at level 99. The earlier menu offered only Auto Attempt, and
Bendu lost all ten ordinary picks at his current Security skill. An
isolated original-game check at Security 5 opened the native manual
interface on the same door and showed five tumblers.

The revised interface lets the player lift each tumbler and click again
while it is at the top. It uses its own timing and approximates how
Security affects the timing window and how many set tumblers fall after
a break. In a separate replay from the same doorstep, Auto Attempt
had a 0% chance at Bendu's Security skill, consumed one pick, and left
the door locked and the quest at stage 15.

In replay 337, the next attempt after Cancel still showed all ten picks.
Replay 340 cold-loaded the same doorstep checkpoint, deliberately
broke one pick with an early click and then set all five tumblers. The
ordinary door activation took Bendu into the Duchess's quarters. Anya's
diversion disabled `053097` and `053098`, and *Ritual of Dementia*
advanced from stage 15 to 22. The cold replay 341 confirmed the open
lock, both disabled guards, nine ordinary picks, and no House Dementia
Key. The runtime reported a manual success and the saves recorded zero
Auto Attempts.

The doorstep save `ShiveringIslesAnyaAtVeryHardLock337` has SHA-256
`9b869cc04082da406fdd410343c2d3962c0871c344b3d173d2b7fe50bfabbf87`.
The re-saved cold checkpoint `ShiveringIslesAnyaManualDiversionCold341`
has SHA-256
`f072854a44a570371d34e6680935698ee8d5dfc9884791d6811ca59c03850c9b`.
Runtime
`1210f071b7eccb6275b47ba69916deb1fbd519484b949aeb8d453fe07aa9fbbb`
passed all 2,451 tests in `manual-lock-engine-02/verification.json`.

## Conservatorium components and the Xirethard approach

Bendu used Relmyna's key to enter the Gardens of Flesh and Bone and
reached the Conservatorium through `0444c1`. He fought the undead on
the stairs and crossed the root gate opened by the pull pod `044923`.
In replay 339, he recovered the Dermis Membrane from `013582`, then
followed the ascending side passage and collected Osseous Marrow from
the bone tree `013583`. The save contains both items and both journal
stages, 45 for the membrane and 40 for the marrow.

`ShiveringIslesConservatoriumMarrow339` has SHA-256
`6495c3fdeb930b57eedcc19a42052fe0a4afa6a5d71e9b0f098b4ccf71821f9a`.

On the Dementia course, Bendu used gate `05541b` to enter the Ordered
Fringe, crossed occupied Passwall, and opened the Gardens grate
`054e36`. Relmyna's key opened `01b5bf` at stage 20. A skinned hound
killed him after he stopped beyond the first root gate. Cold replay
535 loaded the Gardens entrance save. Bendu opened the roots with
pull pod `044918`, recovered nearby, and took the east passage.
He defeated the hound below the final stair with three casts of Flare
and used `0444c1` to enter the Conservatorium at full Health.

`ShiveringIslesUdicoEnteredConservatorium535` records cell `010a5f`
and stage 20. The save matches the live snapshot and has SHA-256
`bdf48fa0e9c86fe5a2aae565f99e18f95519e5697dcf7b28c90975bca9bf79b2`.
The inspection is `udico-gardens-conservatorium-535.json`.

Bendu cleared the entrance and called a Dark Seducer to help fight the
first flesh atronach. Pull pod `044923` opened the roots. Beyond them,
he defeated an archer and two more atronachs, rested on the ramp, and
crossed the lower chamber to the stone stairs.

Cold replay 536 loaded `ShiveringIslesUdicoConservatoriumStoneStairs535`.
Bendu used Flare against the skeleton on the far landing, climbed the
north passage, and activated `013582`. The save and live snapshot agree
on stage 45 and one Dermis Membrane (`0523b5`).
`ShiveringIslesUdicoConservatoriumDermis536` has SHA-256
`c5bcdcfa69c356b8694128ea97238d33b295a842aaa79466129b53feaa999cde`.

Bendu retraced the lower passage, defeated both archers on the rise,
and took the Osseous Marrow from `013583`. The journal recorded stage
40 after 45 and kept both entries. He fought past the skeleton at the
west exit, rested, and opened `01b1e1` into the Caverns of Susurration.
Both the Marrow save and the Caverns save matched their live snapshots.
Each retained one of each ingredient (`0523b5`, `08ebff`) and current
stage 45. `ShiveringIslesUdicoEnteredCaverns536` in cell `010a4b` has
SHA-256 `792a6bdf7b0bafee8d375fb745460550d02a17e90c358c8c813fc8f8cb828a73`.

On the Anya-only route, Kithlan met Bendu at the stairs after he
investigated the decoy. The conversation advanced *Ritual of Dementia*
to stage 25. Bendu found the bust `055418`, reached stage 28 in the
garden, and used the opened ladder `052f46` to enter Xirethard. He
crossed the first dart corridors with time to recover between them.
His checkpoint past the darts still has nine ordinary picks and no
House Dementia Key.

`ShiveringIslesAnyaXirethardPastDarts341` has SHA-256
`4c3ae84b5629d94165b9f666d343294374057c4a9107e5525b30a0f0d2630ae1`.

## Activating the Essence of Breath

On the Dementia course in replay 536, Bendu defeated five Hungers and
crossed four root gates. Each opened on approach and closed behind him.
From the cavern floor at `(-2964, 336, -3630)`, Activate started the
bottle animation. It reversed after 7.6 seconds. His next activation
gave one Essence (`013578`) and advanced the quest to stage 55.
Trigger `059bc7` opened the exit roots `0459d8`. Bendu walked through
and took door `0459d7` into the Natatorium.

`ShiveringIslesUdicoCavernsBreath536` and
`ShiveringIslesUdicoEnteredNatatorium536` each matched the corresponding
live snapshot with one of each of the first three ingredients. The
Natatorium save in cell `010a6a` has SHA-256
`0aed6e445c93935058ffb0f8574ded676a28e2e29c9842a8296065276435cc94`.

Bendu followed the green trail through the Caverns of Susurration.
The roots opened as he approached and closed behind him after he
crossed. From the floor beside the Essence, the original Oblivion
runtime offered the interaction and awarded one Essence after the
bottle filled. The fork returned an empty focus at the same position
and angle. A diagnostic ray found the activator's collision hull
about 26 units from the camera. The rendered surface was about
168 units away.

Oblivion focus now accepts the first physical hit on a named activator
when the render pick misses an interactable surface. Replay 347 loaded
the original fork checkpoint and used the normal Activate key from the
same position. The bottle played forward, an early press displayed the
wait message, and the next press after the backward animation started
awarded the Essence. The save contains three components and stage 55.
It also records the bottle and the breath controller disabled and the
exit trigger enabled.

`ShiveringIslesCavernsAtBreath339` has SHA-256
`0fd86ec55d09eaca1c72d7ae3b02646f4501a3d22d7677730012a78b00723665`.
`ShiveringIslesCavernsBreathCollected347` has SHA-256
`944bdc6f0329c2718115a2e0dd6c455ad06d61c228f34207612ee243fcdc530e`.
Runtime
`fc41a1650380b9fa7b9ece9d5697dfa3f6ccb89965d28e1bc6627108e4b1c397`
passed all 2,451 engine tests in `cavern-breath-focus-01/verification.json`.

## Blood Liqueur and the four components

Replay 536 followed the outer passage, cleared the stairs, and used
`07dfed` to open the metal door. A second press as the switch reset
left the passage open. Bendu walked through, defeated the chamber
guardian, and took the Blood Liqueur from the west side of the basin.
The saved journal retains the collection order 45, 40, 55, 30 and the
return objective at 60. The save matched the live snapshot with one
each of `0523b5`, `08ebff`, `013578`, and `013577`.
`ShiveringIslesUdicoAllGatekeeperComponents536` has SHA-256
`48f0f7d6b0af4e19a85e0924c477b94b1f962f32bdb26501dc2a9d86c90dc68f`.

On cold replay 348, passing the enabled exit trigger opened roots
`0459d8`, and door `0459d7` took Bendu into the Natatorium. After
clearing the room's guards, he pressed the button `07dfed` under
the chest platform. The button unlocked and opened `059cee`, which
gave access to the chamber's flesh atronach and blood pool.

After defeating the atronach, Bendu approached the pool from the
west and angled his view down toward the basin. The fork activated
`013581` through its collision surface at that approach. The same
floor position and a downward angle also worked in the isolated
original-game comparison. The fork awarded the Blood Liqueur and ran
both journal stages 30 and 60.

`ShiveringIslesAllGatekeeperComponents348` contains one of each
required item, all four collection stages, and the instruction to
return to Relmyna. Its SHA-256 is
`30f7320008e56867810a5c96268f8e649b4034550650ca8ab0f9db11a595889b`.

## Leaving the Gardens with the ingredients

Replay 536 completed the return without reloading. Bendu approached
the first return pod until it came into focus, pulled both pods, and
crossed the original entrance roots. The exterior save matched the
live snapshot at stage 60 with all four components. All three gates
retained their fully open animation state and the corresponding pod
as their last activator. From outside the Gardens the atlas offered
Passwall, where the HUD still pointed to Relmyna.

`ShiveringIslesUdicoGardensExited536` has SHA-256
`54ffd29bc9c9b5d757a258e480158d8d7a8ee289f2e10e7b7484d7e5b03f5d54`.

Bendu returned through the Natatorium door `0444f0`. In the Gardens
he opened roots `045a20` and `04491a` using their return-side pull pods
`045a22` and `04491b`. A cold load preserved the opened gates. After
defeating the flesh atronach on the central path, Bendu crossed roots
`044919`, which remained open from the outbound leg, and returned
to the Fringe through door `01b5c0`.

`ShiveringIslesGardensExited351` places Bendu outside the Gardens
in the Ordered Fringe. It preserves stage 60, one of each ingredient,
and the three gates in their fully open positions. Its SHA-256 is
`78de205d69cbef8f783077da25718748b792fa8091f68b648213c23fc1b9aa9a`.

## Relmyna's workshop and the ceremony handoff

On the Dementia route, fast travel from the Gates of Madness was
blocked by a Germinal Gnarl (`050c18`). Bendu defeated it with Flare
and successfully retried from the same spot. He entered Xaselm through
`01ae39` with Relmyna's key. She recognized all four components and
opened the workshop after the Body Parts conversation.

Bendu chose Frost Shielding, Nimbleness, Chopping, Breast of Magic,
Wound Sharing, and Angry Mind. Switching from Slashing to Chopping
restored the Slashing display and removed its item. The stage 75
save matched the live inventory. Relmyna accepted the alternate set
by the cages and selected package `014b02` for the ceremony.
`ShiveringIslesUdicoRitualArranged536` matched live state at stage 80
with all six selected parts and the four ingredients. Its SHA-256 is
`d288f3c943b616fa3e8f0569495a0c08491d152e25aaccdc92cda71f5f48b9da`.

Bendu used the Ordered Fringe atlas to reach Passwall, walked to the
Dementia gate, and crossed into the Realm of Sheogorath. The atlas
took him to Xaselm's secret entrance. The earned key opened door
`01ae39` from outside and led directly into the Sanctum.

Relmyna recognized the four ingredients. Her Body Parts dialogue
advanced the quest to stage 70 and the workshop wall `044124` opened.
Bendu crossed it, descended the stairs, and chose the Helm of Power,
Heart of Spell Turning, Arm of Shock Shielding, Arm of Bashing,
Legs of Fortitude, and Breast of Life. Choosing Shock Shielding
returned the earlier Fire Shielding choice to its stand. The save
records all six choices and stage 75.

Bendu reported to Relmyna again. Her greeting advanced the quest to
stage 80 and directed him to the statue. The save records the six
body parts, the four ingredients, and Relmyna's ceremony package.

- `ShiveringIslesXaselmSecretReentered351` has SHA-256
  `c3324e6ee301287303cb54c43acb18aab7776acbaf6a2f4faaffbb33f48101e6`.
- `ShiveringIslesGatekeeperBodySelected351` has SHA-256
  `7ba706d3127705cae09611fe76bb3c1380935286f48e263ab4a69266949c6011`.
- `ShiveringIslesGatekeeperRitualArranged351` has SHA-256
  `f35c2d77b245502b18c9e784b5404e71ecaaf184e168086a160e327da3b36d93`.

## Starting the Gatekeeper ceremony and activating the Cistern

On the Dementia route, Bendu waited two in-game hours at the statue
and accepted Relmyna's invitation immediately. After the lid retracted,
Activate from the south rim found nothing. Reloading the same save in
537 reproduced the miss. Replaying the Mania save in 539 picked the
unnamed flame effect `07a89d`. The earlier lid fix depended on which
part of the animation was under the crosshair.

The fork now checks the active Cistern behind either surface. It
projects the view onto the pool plane to reject shallow views through
the rising flames. A downward pick can reach the exposed pool at foot
level while keeping the normal actor distance limit. This approximates
the original game's shallow miss and downward hit from probe 353.

Replays 544 and 545 loaded the Dementia and Mania rim saves respectively.
Both rejected the shallow attempt and accepted the downward attempt
after the lid opened. Each stage 105 save matched live state with the
body parts consumed and four ingredients intact. Replay 546 started
before Relmyna arrived and repeated the same two results without a
reload during the ceremony. All 2,458 engine tests passed in
`cistern-open-03/verification.json`. The runtime SHA-256 was
`2bb7144185b9464ee90d2f305423f017fc44dd87de8832f98798c22891459e24`.

Bendu reached the statue first and waited two in-game hours. Relmyna
arrived and offered to start the ceremony. Bendu chose to delay it.
Replay 352 cold-loaded that save, spoke to Relmyna again, and accepted.
Her instructions ran stages 90 and 100. The lid opened and the Cistern
became active.

The original game picked the Cistern from the south rim with the
camera angled down into the pool. Normal activation removed the
test fixture's Helm of Power and advanced the ritual to stage 105.
At the corresponding approach in the fork, Activate picked the
unnamed lid `07a898`.

The existing Oblivion focus handling now resolves that lid to the named
Cistern `07a8a0` while both references occupy the same position in the
same cell and the Cistern is active. Replay 354 cold-loaded the same
rim save and used Activate from the same position and angle. The body
parts left the inventory, the body-drop animation played, and the
quest ran stage 105. All 2,451 engine tests passed on runtime
`3003928cc509a91f180a5a4af25e06fb646879947396d5e1815f862bb00b0631`
in `cistern-focus-01/verification.json`.

Bendu followed the four spoken prompts from the same rim. Each
activation consumed one ingredient and advanced the ritual through
stages 115, 125, 135, and 145.

- `ShiveringIslesGatekeeperCeremonyDeferred351` has SHA-256
  `1510e21a12b134d16cd8ac1478793a97a6f4433144ad74191e8a543a6c1f621e`.
- `ShiveringIslesGatekeeperCisternSouthRim352` has SHA-256
  `20fa3fda3991dbe420665a2e87eafbc2d67bb6e3ca15006047dd1f083fbe968e`.
- `ShiveringIslesGatekeeperBodyInCistern354` has SHA-256
  `4d5440b6ce71c817652b589a0257788cee9422dd49c8b4a054bcffdfaa90d867`.
- `ShiveringIslesGatekeeperRitualIngredients354` has SHA-256
  `17b3055cbf6b96780566bd20c2cf27be042ffbda10b088f58f80825bdecec3fc`.

## Assembling the Gatekeeper and recovering the ceremony

At stage 155, the altar script called `GetSelf` on the chosen Gatekeeper
reference. The fork returned the Cistern, which was running the script,
so both stored aliases pointed to the Cistern and all six Gatekeepers
remained disabled. The next ritual step stopped on `PushActorAway`.

Explicit `GetSelf` now returns the command's subject. A stage-155 save
with both stale aliases repeats the altar's body selection using the
saved choices. `PushActorAway` uses the existing native actor recovery
path. In the original executable, the command entries point to
`0x50bff0` and `0x50eab0`, respectively. The isolated original-game
probe 355 returned Relmyna's selected reference and visibly knocked the
player down with magnitude five while preserving health.

Replay 356 cold-loaded the stalled save. Replay 357 loaded the earlier
save at stage 145 and stood beside Relmyna when asked. Both selected
the Helm-and-Mace Gatekeeper `043ddb`, completed the knockdown and
recovery at 110 Health, removed the temporary ritual creature, and
learned Summon Flesh Atronach. Relmyna's final speech advanced both
replays to stage 170. The five selected body-part abilities still
defer, and the Knights' entrance stops when the altar tries to change
the living Felas into a Priest of Order.

- `ShiveringIslesGatekeeperLegacyRebuilt356` has SHA-256
  `6d9b6c167c9270a96981e4fa72d8983ecbd268a90e6a51c546249936e5e7d2b1`.
- `ShiveringIslesGatekeeperRitualCompleted357` has SHA-256
  `f649b2d7b17a32532c3a77033ad16e4f038236cb29c594cd12b3a8b5ae38ba40`.

All 2,451 engine tests passed on runtime
`07dbe4cf65325d01ddf479e8e41ee0669d903dbf28774136d73b635e410d8ee3`
in `scripted-push-02/verification.json`.

### Dementia ceremony with the axe

In replay 544 Bendu placed the six parts, then supplied each of the
four ingredients at Relmyna's request. The save at stage 145 matched
live state with all ten offerings gone. Replay 546 started from the
statue before Relmyna arrived and accepted at the first opportunity.
Both runs reached stage 170 with only the axe and bare head variant
`043ddf` enabled. The altar removed the temporary creature, and Bendu
learned Summon Flesh Atronach. The same five body-part spell commands
still deferred. The stage 170 saves matched their live snapshots.

- `ShiveringIslesUdicoRebuilt544` has SHA-256
  `5e2bee4dd9e178e90d35d2966c7c31fd9870497602d02e20c5727a4d68ab6f61`.
- `ShiveringIslesUdicoRebuiltLive546` has SHA-256
  `3566f3353767bde77e4ef8078a8a4ae6ceedaab8c924df6a494767ca9ad019ad`.

### Restoring the five body-part abilities

The Cistern calls AddSpell before enabling its chosen creature. The
disabled reference had no actor values yet. Scripted grants now use
the low-process constructor before applying the abilities. The original
effect defaults for elemental shields and reflection are recorded in
`M15-PASSIVE-ABILITY-DEFAULTS.json`. The shield also adds to physical
defense. A focused test adds and removes a shield twice.

Replays 617 and 618 repeated the two ceremonies from stage 145. Both
reached 170. The helm and mace gave 20 each to Strength, Endurance,
Reflect Spell, Shock Resistance and defense, and 50 to Health. The
bare head and axe gave 20 each to Willpower, Agility, Reflect Damage,
Frost Resistance and defense, and 50 to Magicka. This checks ability
ownership and actor values. It does not measure reflected hits.

Replays 619 and 620 loaded the old stage 170 saves from 357 and 544.
Recovery checks the altar and quest references, the living creature
and the five choices. Existing grants or removal markers suppress
recovery. Cold loads 621 and 622 repeated no grants. Each of the six
saves matched its live snapshot. Spell ownership and nonzero maximum
modifiers agreed across each group of three. A missing modifier and
an explicit zero were equivalent for this comparison.

The `ShiveringIslesGatekeeperParts` checkpoints have these SHA-256
digests by replay number.

- 617 `742dddd9189f883480b37f258602f3efc77de1d01eaeb87b25408dc29219091b`
- 619 `6d93aa74de280d76ef27dc4dbaffc7a928cabe5083a7c1b107a27f43b7095dec`
- 621 `36ef7fa4c9a879ffc545ab49abad5a2786f2d19cb143fe4f29e05d38f938d476`
- 618 `08399901b88f84a6dfe4a91339082b70dbf5961663b88ef5d0bc01e48effb9da`
- 620 `774ce17b1b58c1dbe61c0e9857161dafa566db0e27915f08a8366729cc072dbc`
- 622 `a6cce30b9f754a966848f0aec87a750c3240697b0ed3764fc0a18dfce86b768d`

Integration passed 2,467 engine, 3,374 component and 650 Python tests.

## Felas and the Palace report

Felas was alive when the rebuilt Gatekeeper reached stage 170. The
altar script moved Felas and four Knights into position, then aborted
on `SetClass` before it could equip his robe and start the attack.

In the original executable, `SetClass` writes the shared NPC base
class and recalculates its stats. Isolated probe 358 changed Felas's
Intelligence from 41 to 47, Destruction from 15 to 42, and base
Magicka from 102 to 117. Health remained 24 and Fatigue remained 161.
The fork now saves the shared class and recalculates the actor's
stats. AI and script class queries use the effective class.

Replay 359 loaded the stalled stage-170 save. Felas changed class,
equipped one Priest of Order robe, and entered combat with the four
Knights. His stats matched the original probe. Replay 360 cold-loaded
that save and preserved the class, stats, robe, and combat assignments.
Original probe 362 also confirmed that an Order Knight reached the
Cistern and died in the Gatekeeper fight. The fork stopped the group
at the ridge before the exterior navigation repair below.

Bendu reported to Sheogorath in replay 361. The native greeting
advanced *Rebuilding the Gatekeeper* to stage 200 and enabled the
Mace trophy. The Dark Seducer messenger spoke with Sheogorath.
Bendu asked about Jyggalag, then spoke with the messenger and
accepted the request to rescue the Mazken at Pinnacle Rock.
*The Helpless Army* reached stage 10 and revealed the map marker.

- `ShiveringIslesFelasClassAndKnights359` has SHA-256
  `3ed9f2cce59f58f216578cd72cf1bd9ee055a8e8a2a93a7c0656015ce20038ba`.
- `ShiveringIslesFelasClassCold360` has SHA-256
  `79096d00186479e17004ffddb3cfdce3303f10a5a9cd56f6e870ad8a4fb6b906`.
- `ShiveringIslesGatekeeperReported361` has SHA-256
  `ed26331b0d9e9c798a8043fcf46ee369f117fa21c98d82d7f18e8a57b03f282a`.
- `ShiveringIslesHelplessArmyPinnacleRockDirected361` has SHA-256
  `8e5f5f4ebc67b0b37ee83b0d6c5d73a158432b172c4c02897ff7c1783574db3a`.

The `felas-class-integration-03` gate passed 2,451 engine, 3,372
component, and 648 Python tests. The gameplay runtime SHA-256 was
`6be64baede22e19713318e3ad580a8c297ea186b86b9781b4ce5f56473770bfd`.

## The Order attack at the Cistern

The Knights stopped together on the north ridge above the Cistern.
The new exterior combat approach can use linked native pathgrids
within the same worldspace when a mesh route falls short or crosses a
steep change in height. The authored route leads around the ridge.

Replay 365 cold-loaded the save where the Knights were already stuck.
All four descended, took the southern approach, and exchanged blows
with the Gatekeeper. The save records him as the killer of all four
near the Cistern. In replay 363, Felas reached the Cistern and the
Gatekeeper defeated him. Bendu stood back in both replays and finished
at 110 Health.

- `ShiveringIslesOrderAmbushFlank360` has SHA-256
  `f5d01cbe2c20524352109112172a94457d422039c81491ae3216de509009e1bd`.
- `ShiveringIslesOrderKnightsDefeated365` has SHA-256
  `591d7a005b74e7a7b8659d6d3a7b310c2500747d700228806f8f2eac82270b45`.
- `ShiveringIslesOrderAmbushResolved363` has SHA-256
  `779050b01141502c1343b8e3688cf0e64582be81bf86efc1f80f750381b61201`.

All 2,452 engine tests passed in
`ambush-route-checks-01/verification.json`. The gameplay runtime
SHA-256 was `69365b9365576a48e358d71d4619556eb7bb47b26e16e33ba513e4d73afcd624`.

Replay 367 exposed a second stall on the southern route. The Knights
and Felas were at the edge of their cells. Each had a waypoint within
384 units in a neighboring cell, and none had one that close in the
cell underfoot. Exterior route endpoints now look across the boundary
when the local grid has no nearby anchor.

Replay 374 cold-loaded that stall. All four Knights and Felas crossed
the cell boundary and fought the Gatekeeper. The save records him as
the killer of all five. Bendu remained by the Cistern at 110 Health.
Replay 376 loaded the earlier save at the start of the attack and
recorded the same outcome.

- `ShiveringIslesAmbushFreshAfterThreeMinutes367` has SHA-256
  `dc9311065e77e2d014d08c52697603d62be23db731e1bc1b3cde804631a5bb8b`.
- `ShiveringIslesAmbushNeighborResolved374` has SHA-256
  `677dbacacc400ef343401dc0b3032628ec3b0ecf06a19b50371c3979f2f51414`.
- `ShiveringIslesAmbushNeighborFreshResolved376` has SHA-256
  `31c0282724f01d0baa1f9715e165f983d5b4b7f5212d0e13fc7610c68e7a6a65`.

All 2,454 engine tests passed in
`ambush-neighbor-checks-01/verification.json`. The gameplay runtime
SHA-256 was `433eb8e09ad7e47aa6bce6f4cb7c81157c26aadff22568e1af96db786c09fc09`.

### Replanning across the ridge

In replay 544 the four Knights crossed the boundary at X = -36864,
then turned back to the waypoint at (-36946, -4364, 818). Saves from
08:02 to 08:07 show them on alternating sides of that boundary. Felas
crossed and fought the Gatekeeper alone. Reloading the looping save
on the original build in replay 550 also let the Knights through.

Replanning used to discard progress on every cell change. When the
target is unchanged and the new linked exterior path still contains
the next waypoint, combat now keeps that waypoint. An unrelated route
or an interior cell change starts at the beginning as before.

Replay 547 loaded the looping save. Replay 548 loaded stage 170 before
the attackers began their approach. The axe Gatekeeper killed Felas
and all four Knights on both runs. Bendu stayed by the Cistern at
110 Health. The saves matched the live snapshots.

- `ShiveringIslesUdicoOrderLoop544` has SHA-256
  `c9ec974565df021baf05afe507da32c7076ca5b41057222e8f36191ca0c638f5`.
- `ShiveringIslesUdicoOrderDefeated547` has SHA-256
  `e17d24dc3852703a7e1bac9befea79b2b6979d957fb125e2ae3cfb6d730f4c0e`.
- `ShiveringIslesUdicoOrderDefeated548` has SHA-256
  `0a45dc4c859e39cbcef802329f83e03b6b97341bb294a0070876881311eda370`.

All 2,459 engine tests passed in `ambush-cursor-02/verification.json`.
Runtime SHA-256 was
`b4b32f750256d8c3014b6c641746de745dc0e57fab6003e82ab197d672aaaf05`.

Replay 551 began with the last ingredient in place and ran through
the attack without a reload. All four Knights crossed the ridge and
died fighting the Gatekeeper. Felas stalled off the road south of
the boundary. Three saves showed him at (-36776, -4833, 907).

The closest road point was about 507 units from Felas. Replay 552
loaded the stranded save on the same build and found him still at
the same coordinates after 55 seconds. Exterior combat now retries
the start search at 512 units when the usual 384-unit search finds
nothing in either the current or neighboring cells. This leaves the
target search and interior tolerances unchanged.

Replay 553 loaded the same save. Felas reached the Gatekeeper, who
defeated him about 25 seconds after the first player observation.
The stage 170 save matched live state.

- `ShiveringIslesUdicoOrderRidge551` has SHA-256
  `9f71ec23efd9901635fc04c1c8d3119d26863fc95b471f7f1870c3e51c77557d`.
- `ShiveringIslesUdicoFelasDefeated553` has SHA-256
  `2a613cf685cb3db504a7b88c6b2596d864674713612dfeb9b3f40b854f83ebaf`.

All 2,459 engine tests passed in `ambush-offroad-01/verification.json`.
Runtime SHA-256 was
`5d1741fecdb93319d93a0b46fbb74a9c46bd9e90346631d1a30063ee4deefe08`.

Replay 554 started at stage 145 and ran through the attack without
reloading. The Gatekeeper defeated Felas and all four Knights. Bendu
remained at 110 Health. The save matched the live snapshot.
`ShiveringIslesUdicoOrderDefeated554` has SHA-256
`b2a380461b1f074d682c35d2351fb6e5091a08c949a8df9453c64c01c739bc0d`.

## The Flesh Atronach reward

The ritual taught Bendu the greater power. The original game casts it
without a Magicka cost and selects a creature from leveled list
`0459aa`. At level one, the original-game probe 369 summoned a
Mangled Flesh Atronach and rejected a second cast on the same day.

Replay 370 cast the earned power in Sheogorath's Palace. The fork
selected the level-one creature `07e0b1`, recorded player ownership,
and stored a 120-second duration. Replay 372 cold-loaded the active
save with more than 117 seconds remaining. The summon expired during
normal play and the daily limit still rejected a second cast. Bendu
also summoned it on the road in replay 371, where it fought a pursuer
while he crossed the coastal ridge.

- `ShiveringIslesFleshAtronachActive370` has SHA-256
  `281272c008e212a0f1e5f6ab550e97267baf6e81e03c6954be26d5008a981238`.
- `ShiveringIslesFleshAtronachCold372` has SHA-256
  `27772b7e51ad3c23baa66c68dc66f599dbcf9b971a733a14be492af69fb68daf`.
- `ShiveringIslesFleshAtronachExpired372` has SHA-256
  `d7e3613b5e94f157f799a8d991f03772dd9d3e138f081e53ac113cb5e5f65b32`.

All 2,454 engine tests passed in
`flesh-atronach-checks-01/verification.json`. The gameplay runtime
SHA-256 was `de1f2398e6b768181a1313e2a035a5526b1e289c2efea2e57218c8b3558e154e`.

### The Golden Saint messenger

Bendu left the Fringe after the axe Gatekeeper defeated the attackers
in replay 547. He travelled to New Sheoth Palace and reported to
Sheogorath. *Rebuilding the Gatekeeper* stopped at stage 200. Only
the axe trophy `081db8` was enabled. The Golden Saint messenger
`0164c0` ran up to the throne and exchanged voiced lines with
Sheogorath. Bendu asked why Jyggalag had yet to attack, when the
change would come, and whether he could prevent it.

*The Helpless Army* advanced through stages 3, 4 and 5. Sheogorath
marked Brellach `00da42` on the map. Bendu asked who sent the
messenger, then asked about Brellach and Issmi. The Golden Saint
briefing reached stage 15. The marker was visible, with fast travel
still unavailable. Bendu travelled to Highcross for the journey on
foot. Both Palace saves matched their live snapshots.

- `ShiveringIslesUdicoPalaceReport547` has SHA-256
  `42e2d8f7ebe32be4e7d1cfd9d32163ced818566ca04f60f390715ce14a3ec308`.
- `ShiveringIslesUdicoBrellachBriefing547` has SHA-256
  `e2a9338a53efc81b9c73d0a67611832f7b7849104bdcba191702aee90c49364c`.

The road checkpoint `ShiveringIslesUdicoFrenziedCamp547` retained
stage 15 and matched live state with SHA-256
`279e88830350013e1a3d4df18115aae75ae673268c77013fbb09058222bae2e7`.

## Issmi's post at Brellach

In replay 547, Issmi and both escorts left their assigned posts
before Bendu reached Brellach. The Frenzied Camp save still placed
their references on the steps. Offscreen AI had already sent Issmi
to (28160, 89344, -280) and both escorts followed. All three ran
out of air when the area loaded. Both warriors drowned. Issmi kept
losing consciousness as soon as she recovered.

Issmi's package `01745a` specifies a zero-radius wander at her
editor placement. The same-cell resolver treated that as permission
to choose any waypoint. It now holds the assigned position. Loading
an older save discards an incompatible destination and lets the
actor return from its saved location.

Replay 557 began after the Gatekeeper defeated the attackers on the
uninterrupted course. Bendu asked if he could prevent the Greymarch
before asking when it would start, then chose “What can I do?” with
the messenger. This also reached stage 15. Issmi targeted her post
at (26698, 86124, 896) and settled within 64 units of it. Her two
escorts stopped nearby. The Palace saves matched live state.

- `ShiveringIslesUdicoBrellachHelp557` has SHA-256
  `f101b424ce748394b4fce98e20501e1cfe0739ab7f33b152712a0f9a2c43a265`.
- `ShiveringIslesIssmiWaiting557` has SHA-256
  `6ef73625ffe5c936ab82cf5743c38df6ceeae322342a9d01c4a57c64215b75e8`.

All 2,460 engine tests passed in `issmi-post-01/verification.json`.
Runtime SHA-256 was
`877d29a8c2673d7e30bc6ac524799c84c3988df525af279a6e85432290e7f2d5`.

Replay 555 loaded the old Frenzied Camp save. As Bendu followed the
road Issmi returned to (26727, 86177, 893) and both escorts followed
on dry ground. The stage 15 road save matched the live snapshot.
`ShiveringIslesUdicoIssmiRoad555` has SHA-256
`7e734df3ef5dd5c259058d71604ac25ae544650408d3633fa079052f3c7ea052`.

### Recovering a save after the drowning

In `ShiveringIslesUdicoBrellachApproach547` both escorts were already
dead and Issmi was unconscious underwater. Replay 556 corrected her
destination, but she kept losing consciousness before she could swim.
Replay 558 let knocked-down native non-player actors float during
recovery. Issmi surfaced with full air, then circled above a submerged
waypoint. Changing the authored path check alone in replay 559 left
the same problem on the generated route.

Exterior swimmers now pass above submerged waypoints on both kinds
of route. Replay 560 loaded the damaged save. Issmi surfaced, swam
ashore and started the conversation herself. Bendu asked about the
opposition first and agreed to enter immediately after hearing about
Staada. The save matched live state with stage 25, Issmi conscious
with 23.2 seconds of air and her follow package active. Both previous
deaths remained recorded.

- `ShiveringIslesUdicoBrellachApproach547` has SHA-256
  `7b9a435adfefd3f2e6aff1d9682f973fd1967b3374ec93cc33e1281e0240410e`.
- `ShiveringIslesUdicoIssmiRescued560` has SHA-256
  `3201ee2aae49c1bb847aa12dcf048c271271320fe9d2fa4c2ecc6a6867758124`.

All 2,461 engine tests passed in `issmi-shore-03/verification.json`.
Runtime SHA-256 was
`78de7fe166dae58bb958568b7a7cc81e98f4bf6b208bcf832d231b5b8062b9ad`.

Issmi followed Bendu through the exterior door and stood behind
him in the Hall of Honor. `ShiveringIslesUdicoIssmiReturned560`
matched the live snapshot with SHA-256
`860f8dfbc5a5180fa3fb8ad3626bb1e2fa02dc4d77b39b74b6f99dcccffcc00f`.

### Entering the Hall of Honor with both escorts

At the same approach in replay 555, Issmi and both warriors were
alive on the steps. Issmi approached Bendu and explained Thadon's
betrayal. He asked about Staada first, then about the opposition,
and chose “I'm not ready yet.” The delay save retained stage 15.
Bendu spoke to Issmi again and chose “Right, let's go.” This reached
stage 25. Issmi and both warriors crossed door `013164` after Bendu.
All three were alive in cell `01032c`. The saves matched live state.

- `ShiveringIslesUdicoIssmiWait555` has SHA-256
  `1bca8c3db4c9f1c7d763c844d18ce2eb7474fa7ab94cd54ad7e6a700fb576321`.
- `ShiveringIslesUdicoHallOfHonor555` has SHA-256
  `30583d4a4bf9439d337fc479b9970716c0d316cbcebca9c4726312d317f604ed`.

In cold replay 561 Bendu walked around the warrior on the steps
after declining Issmi's offer. He opened door `013164` without
speaking to Issmi again. Entry advanced the quest to stage 25.
All three Saints were alive within 135 units of Bendu inside the hall.
`ShiveringIslesUdicoIssmiSkipped561` matched live state with SHA-256
`4a9575c5cf09329a8924280137e96c9ab98e1c2584bf43ca103035b568cc94cf`.

### Through the Hall of Honor

In replay 555 Bendu and the Saints fought west through the hall.
After defeating the Knight and Priest guarding the chime, Bendu
rested an hour. Activating `09492a` played the chime and enabled
the linked path points. All three Saints survived to this save.
`ShiveringIslesUdicoHonorChime555` matched live state with SHA-256
`f3b97ba9a30dc7ce12e7376371cb42afa52b9f938fa56dadb218ccf65744242d`.

### Following across the Hall of Reverence doorway

Bendu defeated the Knight on the stairs and Issmi killed the Priest.
Bendu opened the metal door and crossed trigger `054cdb`, then entered
the Hall of Reverence through `01d08c`. In the entry save Issmi was
already beside him. Both warriors were still in the Hall of Honor
with active routes to Bendu. Both crossed and reached him in replay
555. Cold replay 562 loaded the same split party. Without moving
Bendu, both warriors crossed and all three Saints were alive within
135 units of him in `010358`. Both saves matched live state.

- `ShiveringIslesUdicoReverence555` has SHA-256
  `f1d741a4d235b6c8f7166d2201124fd8f106979231b9a1c23b666e892c576634`.
- `ShiveringIslesUdicoRejoined562` has SHA-256
  `6b64c8d9dd0425fc52dd33008672f81721cb38be03e08eae6749aa96b3807513`.

### The prison gate and Duskfang Superior

Bendu took the western passage in replay 555. He climbed the stairs
and pressed button `048ab1` from the east. Gate `047f31` opened and
enabled its linked path points. All three Saints reached the gate.
Warrior `01745e` defeated the Knight beyond the next door.

Dawnfang had counted twelve kills before dusk. Its replacement,
Duskfang Superior, stopped dealing damage. Bendu died to the Knight
on the prison stairs. In replay 564 the earlier Knight `048b3d` was
visible, within reach and on level ground with Bendu. Across 21
attack actions the player committed zero hits. The weapon effect
resolver rejected the upgraded blade's third effect.

Replay 565 repeated the same approach from the gate save. The three
hits each applied physical damage, three frost damage and one point
of magicka drain. Charge went from 750 to 705 and the script counted
the kill. Bendu then defeated the Priest and the Knight on the stairs.
Cold replay 566 resumed at 705 charge, spent 15 on the first hit and
reached 630 after five more hits in total. Issmi killed the Priest
in this run. The Knight on the stairs counted as Bendu's second kill.
All four checkpoints matched live state.

- `ShiveringIslesUdicoPrisonGate555` has SHA-256
  `5bc750ebb475bdea58bd1b480d0a12ef694610751aca8ad02e08ddad5f97f671`.
- `ShiveringIslesUdicoDuskfangSuperior565` has SHA-256
  `daf2f33769273258b12b6f51c35cb5e76684187decb59e3c0ee6fcba267cc106`.
- `ShiveringIslesUdicoDuskfangSecond566` has SHA-256
  `738752dd6ecc512497130e599cc93a1629fc114d46295564cb7d2661fe035817`.
- `ShiveringIslesUdicoStaadaPrison565` has SHA-256
  `402be0dee14f0abb1deecde815833c17889f7502ec916f04cf3d37bb1875fefa`.

The runtime comparison used binaries with SHA-256
`78de7fe166dae58bb958568b7a7cc81e98f4bf6b208bcf832d231b5b8062b9ad`
and `59b1f8d88edc160c22b1618dea0d34aa89d352266cd8c172c1f3426cf6035725`.
The engine resolves the one-second absorb as a single transfer at
contact. The headless test covers both health and magicka variants.
Replay 571 below verifies Dawnfang Superior in gameplay.

### Rescuing Staada and entering the Hall of Devotion

In replay 565 Staada spoke to Bendu and followed him at stage 35
with just her direct sword `017d2f`. Her guaranteed armor list
`041509` was missing from the saved stock as early as Xirethard
in replay 335. The campaign descends from the version 90 sewer save
described under Cylarne. Dylora already had her armor in replay 382.

The existing legacy stock repair now recognizes Staada in her prison
before stage 35 with only the unequipped sword. Cold replay 567
restored equipped armor `01a32b` and preserved the sword. Replay 568
loaded the already freed Staada from 565 and left her inventory alone.
Bendu rang chime `01e502` again in replay 567. Staada approached
the door and greeted him as he climbed the stairs. Identifying himself
as Duke of Dementia and asking about the Wellspring reached stage 35.
Staada retained the armor and followed him past door `048735`.

Staada, Issmi and warrior `017460` crossed door `01d2c6`.
Warrior `01745e` was still in the Hall of Reverence when the
quest killed the escort. Staada asked Bendu to restore the water
and died, advancing the quest to stage 45. The saves matched live
state.

- `ShiveringIslesUdicoStaadaArmored567` has SHA-256
  `2ac07ef3426b6fcba869058b86e45ee6d0f6807533b7c97160de58f57ca0899c`.
- `ShiveringIslesUdicoStaadaPostRescue568` has SHA-256
  `9ade8a550ee38c0a04aa6c4484262f0a1dce3f71d52364b42f18bd4c26f2f44a`.
- `ShiveringIslesUdicoStaadaRescued567` has SHA-256
  `daf182026a6fb3fcf6c297aeff6da52fbf1324741e182f7d9a4631f6c5f15e6d`.
- `ShiveringIslesUdicoStaadaFell567` has SHA-256
  `946c8b36745adbc098bf611291579b64ced51a0ce3d50040f1df12099cc3f956`.

All 2,462 engine tests passed in `staada-engine-01/verification.json`,
including both upgraded blade variants and the inventory repair.
Replays 567 and 568 used runtime SHA-256
`14c5fc13ff6b465c19498e3af5047c4a2bf676e6ee037d6184dcf00c22011b21`.

### Crossing the Hall of Devotion

In replay 567 Bendu rang the hall chime (05dbaf), crossed the bridge
and descended the west stairs. Replay 569 confirmed the staircase
Knight was within sword reach once Bendu closed the gap. A second
Knight (081ba3) pursued Bendu from the first landing and killed him
on the exit stairs.

Cold replay 570 resumed on the west stairs, defeated the pursuer at
the first landing and continued through the metal door. Bendu used
button 04789c to lift gate 0471d6, fought through the eastern door
and climbed to the Font of Rebirth. Duskfang Superior counted ten
kills by the last stair. Door 01d76f led to cell 010348 at stage 45.
The three warriors already in the Font died on entry. The following
saves matched live state on the same build as replay 567.

- `ShiveringIslesUdicoDevotionWest567` has SHA-256
  `63ace2320e6a8260b7184a5cae65d8394dcaf54a6d7c580613118800d45aa369`.
- `ShiveringIslesUdicoFontEntered570` has SHA-256
  `eb22b7b3792e450de94b58e2f79dce756b7f86993dc8535e8112b74a46a0e7fd`.

### The Font gates and Dawnfang Superior

Gate 048b47 told Bendu to look elsewhere. He followed the lower
passage under the bridge and climbed the opposite stairs. Button
04955d opened gate 048b46, which in turn opened 048b47. The bridge
Priest was Duskfang's twelfth kill. Bendu opened the metal door,
defeated Knight 04940e and used button 04906c to raise gate 048b48.
Approaching the frozen Wellspring advanced the quest to stage 53
with all five Knights in the chamber alive.

Cold replay 571 used divided physics and the same runtime as 570.
After loading the Priest checkpoint, Bendu waited from 2 to 7 a.m.
The game exchanged Duskfang Superior for Dawnfang Superior (07d436)
and equipped it. Three hits against 04940e reduced the new blade's
charge from 1,100 to 1,034 and earned its first kill. Each save below
matched the live snapshot.

- `ShiveringIslesUdicoFontPriest570` has SHA-256
  `aceb21b67a82a778718382f0c19950687763450f9630b497dbf3b359340ee748`.
- `ShiveringIslesUdicoCapstone570` has SHA-256
  `9a8baffb75221bd5d0fe3a2534c598345408de94c37fed854bad1720836b20dd`.
- `ShiveringIslesUdicoDawnfang571` has SHA-256
  `4332d764a53a1678d30dfd62ceb41bbf0a75a872c80e241bc8e501e33379ade6`.

### Restoring the Wellspring in Brellach

In replay 571 Bendu put his armor in his pack. He ran the circuit
with all five Knights present but was too far away to activate the
chimes. Replay 572 continued with divided physics. Bendu set down
his steel armor, shield and rusty axe by the entrance, reducing his
load from 251 to 145 out of 275. He rang the northeast, northwest,
southwest and southeast chimes from close range. The capstone script
accepted the four tones within its original timer.

The save after the fourth chime also resumed under default physics
in replay 573. Both runs reached stage 54. The stage 54 save from
572 shows all four water references enabled. Staada, Issmi, both
escorts and all three local warriors were alive in the Font. Warrior
01745e came from the Hall of Reverence. All five Knights were still
alive and converged on Bendu in the southeast corner. Bendu died in
both attempts. These checkpoints matched their live snapshots.

- `ShiveringIslesUdicoLight572` has SHA-256
  `757f6fbd875aa1eaed1e5aa9d7a08c52f8d079b8de63c3af2d0913a336538e6c`.
- `ShiveringIslesUdicoTones572` has SHA-256
  `b6ea3190635d51d1c39a02dbc98b6dbe0dd83b764f98f74d1b1e883e62d19305`.
- `ShiveringIslesUdicoWellspring572` has SHA-256
  `8e4aa8d264de1af1df4db1415d16d70dd674d6cdac3f12c168585a54b8692b28`.

### Staada’s reward in both orders of battle

Replay 575 resumed from the fourth chime. Bendu drew the Knights
past the revived Saints and up the stairs. Issmi killed three Knights
and warrior 01745e killed two. Warrior 017460 died in the fight.
The final kill advanced stage 54 to 55. Staada intercepted Bendu on
his return. He asked about Thadon first and then the Saints' plans.
He equipped her armor and helmet and cast Summon Golden Saint.
The engine created a summoned actor with a 120-second duration.

Replay 576 resumed from the entrance to the chamber in
`ShiveringIslesUdicoLight572`. Bendu killed the five Knights before
ringing the four chimes in 29.67 seconds. The quest advanced from
53 directly to 55, with all seven Saints alive. Bendu asked about
the Saints' plans first, then Thadon. Both orders awarded spell
018dbc, armor 07eb15 and helmet 07eb1b once, completed *The Helpless
Army* at 200 and started *Symbols of Office* at 5. Both replays used
divided physics. These saves matched live state.

- `ShiveringIslesUdicoDefended575` has SHA-256
  `dee9da6603943796fee6a3b1f794771fe86490c207a382d5ebebe2cce8edf46e`.
- `ShiveringIslesUdicoStaadaReward575` has SHA-256
  `6aa48a84790e5a4fa6af4242afc4d6a58fa2aec5ebfd6789c20edc735598e4e7`.
- `ShiveringIslesUdicoSummon575` has SHA-256
  `573ada1479754740b13b9ee496321b988124c9d5aa385ce1185cb865840d93a8`.
- `ShiveringIslesUdicoSevenSaints576` has SHA-256
  `8ef2b7a0d9cb1ca36293ad5f10ce30f825924b0b05b1067ea57629923ee7d7d5`.
- `ShiveringIslesUdicoAllSaved576` has SHA-256
  `f440f42102069b79668e6f667add7b66225c3b66210c2f70c2c5fd510f17c076`.

### Leaving Brellach and fighting the Young Baliwog

Bendu wore Staada's gifts and opened the western gate with 04940c.
Door 01d93b led back to the Hall of Honor. He opened the two shortcut
gates with 049638 and 049621 and left through 01d091. Nearby enemies
prevented fast travel. He summoned a Saint on the way down the steps.

A Young Baliwog (052eaa) followed him along the road. Replay 576
acquired it as a visible sword target without dealing damage. Cold
replay 577 recorded 22 attack actions from the Baliwog and no hits.
Its Water Healing script (05ec70) prevented resolution of the entire
creature spell list, so both sides lost melee contact.

The resident effect handler now runs the Baliwog's Water Healing.
Activation initializes its missing disease selection once. Replays
578 and 579 restored the same road save. In 579 the Baliwog hit the
summoned Saint for 6.93 damage and Bendu landed the killing blow.
The script ran its finish event. The dead creature retained Water
Breathing and a recorded empty disease selection after cold reload
580. The comparison is in `bali-contact-observations.json`. This
road fight did not exercise regeneration while swimming.

Bendu found clear ground, rested and travelled to New Sheoth Palace.
All 2,463 engine tests passed in `bali-engine-02/verification.json`.
Replays 578–580 used runtime SHA-256
`95ffa14bd019967e20e0b9ffa004a8d4f9fb14ed6099f9cedbafffbc2ea14fce`.
The saves below matched live state.

- `ShiveringIslesUdicoShortcut576` has SHA-256
  `1d236e352c9ebf2a1d04855a300bc6d8abb3cb9498241f138719d996fa2937f7`.
- `ShiveringIslesUdicoBrellachSaved576` has SHA-256
  `dadf133190489bffd05d57bcbc521d15cbdf4fa8d4ff05a8ea3260103b542acd`.
- `ShiveringIslesUdicoRoad576` has SHA-256
  `4b1725fdaa064283ae12623ef451b8d7a14c7affdf894483287865984871749f`.
- `ShiveringIslesUdicoRoadClear579` has SHA-256
  `84091b48f0d1cb2f44f5925d1a747264e178d5bdb09b814fa38623c7877d7334`.
- `ShiveringIslesUdicoRoadReload580` has SHA-256
  `b3f0f83f4f2d8855655429ce97f16faf136ea26975b0e3c27fca45ffbcc90069`.
- `ShiveringIslesUdicoSymbols579` has SHA-256
  `aff9e5f039b8afbe44cf6472a49ee47ac7583a11f87e29824bc5eb1313a803f2`.

### Returning to the Palace and reaching Dyus as Duke of Dementia

Replay 579 reached stage 20 of *Symbols of Office* after Sheogorath's
farewell. A Starved Hunger killed Bendu near Knifepoint Hollow. On
reloading the Palace save, Bendu left before stage 10. Returning
allowed the scene to finish and Haskill gave him the crystal again.

On the second trip from Flooded Camp, a Skinned Hound and an Elytra
Hatchling caught Bendu together. After reloading the road save, he
turned to face the hound first, defeated both with Duskfang and rested
with 29 Health left. He entered the Hollow, opened the metal door
and used the crystal on the Ancient Door. He crossed the debris and
asked Dyus about the tree before the eye. Stages 45 and 40 in that
order unlocked the final reply. Both trials started at stage 10.

The decoded stage 50 save matched live state with the crystal gone
and neither ingredient acquired. `ShiveringIslesUdicoDyus579` has SHA-256
`14206e8c73cdc31f7544c181c05fb2be9282ca222ed71cee96ded684261e73db`.

### Taking the Screaming Branch first

Bendu followed the road from Cylarne. As on the Mania trip, the direct
line between two pathgrid points led into a rock near (-24800, 47200).
Walking around its west side brought him back to the road. Bendu entered
Milchar on foot and rested in the Nexus. A Young Baliwog attacked
near the Grove door. Bendu escaped into the Grove and healed.

Replay 579 triggered the reflection and summoned a Golden Saint.
Replay 581 cold-loaded the save before the stone and used Relmyna's
Flesh Atronach instead. The two snapshots agreed on quests, player,
inventory and script instances. The full digests differed in reference
custom state and AI state, including pending door lock updates and
last valid positions. In both runs the shadow equipped Shadowrend
and attacked. In 581 Bendu fought with Duskfang, then fell back to
heal. The atronach killed the shadow at stage 160.

The tree gave one branch even after a second activation. The trial
recorded stages 90 and 100. *Symbols of Office* reached stage 190.
Bendu used the button and pad to return to the Nexus and defeated
the Baliwog. Both decoded saves matched their live snapshots with
one branch, no eye and no staff.

- `ShiveringIslesUdicoBranch581` has SHA-256
  `c5efe1a92e3be2a3eca09cd8ea3959b7e6cf365f48a7b45cab307e97f09f119c`.
- `ShiveringIslesUdicoNexus581` has SHA-256
  `904c11433d1eb720c0f3aaeb7ace40e4788599a6b97fe99585aba9d28afc4804`.

### Both revolt outcomes with the branch already acquired

After defeating a Baliwog and an Elytra outside Milchar, Bendu could
travel to New Sheoth Graveyard. He opened the metal gate and took the
road to Howling Halls. The Narthex save recorded stage 101 while
retaining 190. Bendu took the spare robes, defended himself from the
Apostle who attacked before the disguise and recovered a dagger and
the Howling Chamber Key. He passed two more hostile Apostles in the
Narthex. The congregation let him pass.

Bendu told Ra'kheran the truth about Sheogorath and accepted at once.
The dagger on the cupboard and the one beyond the locked Antechamber
door brought him to three and triggered stage 112. He handed them over
on the first request. At stage 115 he followed the meeting and saved
between the two transfers. The inventories of Ra'kheran, 014b70 and
01a38d contained two, one and zero daggers respectively. Cold replay
582 resumed with the second transfer. Each had one dagger afterward
and in both final saves.

All four confrontation lines ran in both replays. In 581 Ra'kheran
killed Ciirta and spoke to Bendu about leading the Apostles. In 582
Ciirta killed Ra'kheran (111), then 01a38d killed Ciirta. Both recorded
140. Taking the eye via Ciirta's inventory triggered 191 then 195.
Each decoded save matched its own live snapshot with one eye, one
branch, no staff and no Apostle Daggers in Bendu's inventory.

- `ShiveringIslesUdicoMeeting581` has SHA-256
  `6bff16ee92e1014c4b3368b922713114b93c6f4e692da84d5fdb492b23f16757`.
- `ShiveringIslesUdicoEye581` has SHA-256
  `16037cdb9b2be106b521f4c8de3f8c5a4cfebfd83c8db0cc60f6526de10f17d1`.
- `ShiveringIslesUdicoEye582` has SHA-256
  `fe1716c25e6f9ded1c2217635717dd370c8f83f60f80b4f01e2c08c7e83094ae`.

### Interrupting the staff handoff

Back in Knifepoint Hollow, Bendu closed the conversation after Dyus
recognized the ingredients. The Staff topic remained available when
he spoke to Dyus again. After requesting the staff he saved during
the animation at stage 195. Both ingredients were gone and he had
no staff yet.

Replay 581 continued uninterrupted. Cold replay 583 resumed creation
without another conversation. Both awarded one unimbued staff, set
*Symbols of Office* to 200, closed both trials at 100 and started
*The Roots of Madness* at 5. Each save matched its own live snapshot.

- `ShiveringIslesUdicoForging581` has SHA-256
  `c5aac9e387779e53a420a7e533f43eab25f6eadb9794f27c9d9559c20e3afe49`.
- `ShiveringIslesUdicoStaff581` has SHA-256
  `64bbdcb05fbf9b014050d1e01f410109443a6da7602259065afdf95a969dc2af`.
- `ShiveringIslesUdicoStaff583` has SHA-256
  `34d4edeb26e66ef4703091c27bfb37daeeb3caf327ebd184323088ca0882f79f`.

### Taking the western passage first

In replay 581 Bendu consulted Haskill before touching the Font. He
asked how to stop Jyggalag and about the Fountainhead. *Symbols of
Office* completed at 205. Door 01307F admitted him at *Roots* stage
20 with stages 5, 9 and 10 recorded. Gnarl 019CC7 opened 019D85 and
the journal reached 30. Bendu went west, defeated priest 019D79 with
Duskfang and took one Shard of Order at stage 50.

Door 0199A9 led to the Pool of Mania passage. Gnarl 019EE9 activated
the sealed door 019EDA and restored its path points before Bendu
reached it. He crossed to (4329, 1357, -312) with the shard still in
his inventory. The earlier eastern route used the shard here in
replay 482. All three decoded saves matched their live snapshots.

- `ShiveringIslesUdicoRoots581` has SHA-256
  `8da9df5b3396e98dab01789fc26c13a04f5b79af92a12cb320265b9add3ac95e`.
- `ShiveringIslesUdicoWest581` has SHA-256
  `7064f998b4dac20c8f83a470e46a80fb656ff2d0f0373e649bfa02a0b016250a`.
- `ShiveringIslesUdicoGnarl581` has SHA-256
  `41ae5533f5352764374028ec009128d7414ea90b1b8f66e1900cec9f95f53d99`.

### Cleansing Mania before Dementia

Bendu opened 019ED8, descended to the pool and cast Summon Golden
Saint from Brellach. Spell 018DBC summoned 0459A8 for 120 seconds.
The mid-fight save shows the Saint alive, priests 0171CB and 0171C9
dead and 0171C7 alive. Bendu circled the crystals to the north and
defeated the last priest with Dawnfang. All three kills were Bendu's.

0171C7 activated the Pool of Mania (01397F) on death. Stage 150 was
the only major pool stage recorded, with the traitor encounter still
ahead. Door 0199AE returned Bendu to the Fountainhead with one shard.
He walked southwest along the upper ledge to (3220, 4826), then
northeast off its edge to the lower passage near (3405, 5229).
The three saves matched their respective live snapshots.

- `ShiveringIslesUdicoSummoned581` has SHA-256
  `1e4d9e5e9609bd9ca227aac2ad3419263e0e9b4ab1fe402e88c7c97215a53216`.
- `ShiveringIslesUdicoMania581` has SHA-256
  `52f950064b250c8b736bc0e42120db7412399cfc1800582b6e8ab34598a68a73`.
- `ShiveringIslesUdicoManiaReturned581` has SHA-256
  `055947b4cb85ff85f600c4042d4e0d9f0a53df8c35a21583fed725ed32e42928`.

### Restoring the traitor's taunts

The eastern priest (019D77) requested stage 50 again. Bendu retained
stage 150 and took a second Shard of Order. The gate at 019ECC spent
one shard and enabled its linked path points. Beyond the gate Bendu
saved before the fight with all three priests and Thadon alive.

In replay 581 all three priests attacked and died without their
`OnStartCombat Player` handlers running. The quest variable TraitorTalk
remained zero. The engine now dispatches the event to the actor with
the opponent as the action reference after publishing a new combat
controller. Repeating StartCombat on it does not repeat the event.

Cold replays 587 and 589 each ran all three handlers. Thadon's voiced
taunts started while the priests were alive. In 589 Bendu killed the
priests first. Thadon entered combat, drew his weapon and struck Bendu.
His own StartCombat calls did not repeat his entry event. His death
activated 016D07, setting stages 160 and 180. Both pool flags cleared,
both priest counts reached three and TraitorTalk reached two. Each
decoded save matched its live snapshot.

- `ShiveringIslesUdicoTraitor581` has SHA-256
  `e671510d7a00ec536455f3d0029bdec7ffc0ecfc8ad96ce69882e09745925ef6`.
- `ShiveringIslesUdicoTaunt587` has SHA-256
  `b6676a54ec34b9e715b9ef504e44fbd324d93487a15c059d08877d57449f2111`.
- `ShiveringIslesUdicoThadonLast589` has SHA-256
  `43bdf566c9552a94a638a3a4fabc527b18e52e4e7f824fda0318dd07363ef0d6`.

The controller regression and all 2,464 engine tests passed in
`combat585-engine/verification.json`. Thadon still had the Order
Priest's Robe in inventory without wearing it in this run.

### Returning to the Font and giving orders

In replay 589 Bendu left by the Dementia shortcut, crossed the main
passage and opened the first Root Door from inside. At the palace the
Font removed the incomplete staff and granted one Staff of Sheogorath.
Roots stopped at 200 and The End of Order started at 5.

On both succession paths Bendu challenged the messenger's presumption.
Both replies advanced to stage 6. The captains waited at opposite doors.
Bendu told Autkendo Jansa that nothing was required of him. She explained
the danger and left for the courtyard. No second conversation was
needed. On a cold load of the Mania Font save from 482, Bendu asked
Aurmazl Zudeh for her report and ordered an immediate attack. Both
captains advanced the quest through 8 to 9. All three saves decoded
identically to their live snapshots.

- `ShiveringIslesUdicoFont589` has SHA-256
  `826a670e5a87f32f734bdd48f56e4770d5236321078f2af392d783027cd3ac7c`.
- `ShiveringIslesUdicoJansa589` has SHA-256
  `64cc0b2dfafbe3585d1e247fb478eb38c42981c75e5e8d3c0db578d889a31090`.
- `ShiveringIslesZudehAttack593` has SHA-256
  `68fe302cc18b3fd9c6d9ae9b4b7b738243eb76afcf13be69056adb027ddc7919`.

### Thadon's change of clothes

Thadon returned in his underclothes in replays 581 and 589. His saved
inventory included one Order Priest's Robe (044C45) with no equipped
slots. In isolated original-game probe 588, the stock succession script
gave him the robe and disabled him. GetEquipped was zero then and one
when he returned in the Dementia pool at Roots stage 150. The probe
used console setup separately from the campaign.

Restored inventories skip initial outfit selection. On re-enabling a
living NPC with empty apparel slots, the engine now selects apparel
before inserting the model. Cold replay 591 resumed from the Golden
Saint summon in Mania. Killing the last priest enabled Thadon and moved
him to Dementia. His robe already had equipped mask 60 in the resulting
stage 150 save, before Bendu left Mania. The decoded save matched the
live state. All 2,464 engine tests passed in
`robe591-engine/verification.json`.

- `ShiveringIslesUdicoRobe591` has SHA-256
  `69ec184611cae74f58f62b69d27575900147d9bdfd44483990dc3b6c35366168`.

Bendu used the one shard he had kept from the western passage to
open 019ECC. The save beyond the door and its cold replay both had no
shards and all four opponents alive. The robe was visible on Thadon
on the dais in replay 591 (`RobeVisible.jpg`) and remained equipped
with the same mask on cold reload. Both saves matched live state.

- `ShiveringIslesUdicoTraitor591` has SHA-256
  `2ff802c3c2bc12f0c66f5e4bb3fd42776ca99e9feb6b89e89937751a7182e658`.
- `ShiveringIslesUdicoCold592` has SHA-256
  `2b564b258e24aec2db973ba49b042b8b1eb6548af77b93f5cfe81061a7a9804b`.

### Defeating Thadon while the priests still fight

Bendu called a Dark Seducer using his accession power. While she
drew a priest back toward the entrance, he defeated the nearest priest
and climbed the stairs to face Thadon. Thadon's death left the quest
at 150. The Dementia pool remained corrupted, with one dead priest and
two still alive. Bendu returned down the steps, defeated the second
priest and found the last one on the entrance ramp.

In replay 592 and on cold reload 594 after Thadon's death, the final
priest activated 016D07. Stages 160 and 180 completed. Later requests
for stage 50 left the journal at 180. Both pools were clean, both
priest counts were three and the traitor flag recorded his death.
All three saves matched their live snapshots.

- `ShiveringIslesUdicoEarly592` has SHA-256
  `b25945ff7e18c7c768627e591913365fa006fb4fd6a23b38737878ee7b0ec921`.
- `ShiveringIslesUdicoPool592` has SHA-256
  `4e6a433933582ae991688806057726df3fb42e73ea859f88a70c013427d4543c`.
- `ShiveringIslesUdicoPool594` has SHA-256
  `29cbad7bdf95522de38c9727ebe49da7c6211815d2bc70dd5cf4c7253af5a4b4`.

### Leading the Mazken into the courtyard

After defeating Thadon early, Bendu imbued the staff and asked what
Jansa needed. He offered to lead the attack. This completed stages
5, 6 and 9. Stage 8 sends the guards ahead and was absent as expected.
On the earlier refusal route Jansa left first and Bendu followed
through the Dementia exit. That save recorded 5, 6, 8, 9 and 10.

In 592 Bendu tested the opposite exit. The Mania landing was still
at stage 9. The courtyard approach triggered 10 and Jansa, her
messenger and two guards joined him near the stairs. The second
obelisk activated at 20. In 595 Bendu reloaded his pledge, healed
and went through the Dementia door. He summoned a Flesh Atronach
as the fighting reached the stairs. The first fallen Knight carried
one Heart of Order. These saves matched their live snapshots.

- `ShiveringIslesUdicoCourtyard589` has SHA-256
  `4090df285e218e88cd69130046c2df87b58974bb866982ff997c88d21d8b856f`.
- `ShiveringIslesUdicoLead592` has SHA-256
  `5cff154f7de2c5c392b5e26adf1f0ce4e8dedaec1de8c49ba58d538c9341e9fd`.
- `ShiveringIslesUdicoFollow592` has SHA-256
  `b4160b66f92be5307759f4862fa96b344f256a69eb07c8b84267d88f8991037b`.
- `ShiveringIslesUdicoBridge595` has SHA-256
  `9327cf5df5a9319a1658ae9ee6f64bea84173c3fda47df482e9621768c86e043`.

### Jansa and the first obelisk

Bendu stopped to recover the first Heart on the stairs. Knight 015640
killed Jansa and both of her guards. Bendu killed that Knight, recovered
its Heart, and fought through to the southern courtyard. He and the
summoned Flesh Atronach defeated two more Knights. The four bodies
each supplied one Heart. Bendu used three at 01563A. Stage 23 and
one remaining Heart survived the loss of the captain.

Replaying from the stairs in 597, Bendu went around the group on the
south side and rushed to meet 015640 alongside Jansa. She killed the
Knight. Jansa and both guards were alive at stage 20. All three saves
matched the live snapshots.

- `ShiveringIslesUdicoFour595` has SHA-256
  `469930db5baf89b2f15b745b39485625ef3b30467f15b7836413d935c71c467a`.
- `ShiveringIslesUdicoFirst595` has SHA-256
  `6a7b3cc738d42ca1b2070f79d6d69563d38aed013c3b5506138efffb1b9c54eb`.
- `ShiveringIslesUdicoJansa597` has SHA-256
  `993b675ca7950ca450ea4957188b13e9934539c024332748d4a2d0485547d295`.

### Shutting down the northern obelisk first

From the bridge fight in 597, Bendu intercepted the next Knight and
defeated the northern priest on the ramp. Jansa and her party were
still alive. Bendu took the second Heart and fought south to collect
a third. The priest returned and killed Jansa on the way back.
Bendu reached the northern obelisk and used the Staff to hold off
reinforcements. All three Hearts were consumed, and the save recorded
stage 24 without 23. Bendu died on the return trip. In 599 the other
order reached the palace doors with stage 23 and one Heart remaining.
The door explicitly required Bendu to stay outside and defend the palace.
Each decoded save matched the live snapshot.

- `ShiveringIslesUdicoRescue598` has SHA-256
  `6e44692db210e3b75236a67c66cac99251c20408758bd0106afad0b6063a75fc`.
- `ShiveringIslesUdicoNorthFirst598` has SHA-256
  `072ca5ac9dddecb6812c94bd1862e93ac0c96913b0574c689a5880d38a71c41a`.
- `ShiveringIslesUdicoRegroup599` has SHA-256
  `72662715d358062df8a921ca4aa8730fc03b2012ad5341dafc48287dbacb7da7`.

### Defending the palace as Duke of Dementia

Replay 600 continued from the rescue attempt in 598. Jansa and both
guards fell while regrouping on the ramp. Bendu summoned a Flesh
Atronach, recovered Hearts from the fallen Knights on the stairs and
ramp, and fought the reinforcements until he had six. He used the
Staff to hold back the next wave while placing three Hearts in the
southern obelisk, then crossed the bridge and repeated this in the north.

Replay 601 loaded the six-Heart save and crossed the bridge first.
Bendu disabled the northern obelisk and healed on the way south.
The last Heart triggered stage 23 after 24, then stage 25 immediately.
Both logs show six individual removals of 04a863. Both stage 25 saves
matched their live snapshots and contained both shutdown stages.
Both encounters advanced through 35 and 38 to Jyggalag at stage 40.

- `ShiveringIslesUdicoStairs600` has SHA-256
  `ae363635d1d1cdab72ce369fc39c7bce40262a4893627e2d67491078bf878ca8`.
- `ShiveringIslesUdicoSix600` has SHA-256
  `7b13aa62d3c03927edb05e568074f35a87b9a181557084b58eb3db7bedda9436`.
- `ShiveringIslesUdicoBoth600` has SHA-256
  `df0a76f15a4f2ef653ef459b6893a76f3cec6d8470df3568c2baa3a2e4eafc04`.
- `ShiveringIslesUdicoBoth601` has SHA-256
  `622f915b80701d0393119600510c162129f56d4a103e82cd9f3e23ab8b27b660`.

### Facing Jyggalag without a summon

Bendu tried to call a Golden Saint in 601. The daily limit held and
Jyggalag killed him. Replay 602 cold-loaded the north-first stage 25
save. The Knights and priests fell and Jyggalag appeared. Bendu healed
by the southern obelisk and fired the Staff as Jyggalag approached.
The hit removed ability `080d86`. Bendu switched to Dawnfang, exhausted
its charge, and finished the fight with physical damage. He survived
with 5.36 of 110 health. Jyggalag's death triggered stage 100 and
journal entry 1. Both checkpoints matched their live states.

- `ShiveringIslesUdicoPrince602` at stage 40 has SHA-256
  `bf56b927242dc4a7b7d01c71fc0ed1e8de1eef14fb585fc31b21e9c1c0522af2`.
- `ShiveringIslesUdicoVictory602` at stage 100 has SHA-256
  `38915c730d13c27e5218bf95924c410c4580d4a126d8d9c9104f620129e0021b`.

All eight voiced lines played. Stage 195 and *The Prince of Madness*
stage 5 followed together.

### Returning directly to the throne room

Bendu climbed the eastern stairs after the speech and entered through
01302b. Inside, *The End of Order* was complete in the journal and
still running at 200. Script 01564a waits for Bendu to leave the
throne room before setting 255. Bendu spoke directly to Haskill
(0133d4) in the aisle. The greeting set *The Prince of Madness* to
stage 6. Bendu asked about Duties before Benefits and sent Dark
Seducers to Fellmoor. He left through 01307c. The exterior save
confirmed stage 255 with SE13 stopped, SE14 at 6, and both 04bd29
and 05dd22 granted. Both saves matched their live snapshots.

- `ShiveringIslesUdicoDirect602` has SHA-256
  `18f0801c18953f73afe7b0e9d87353c073ee9566d0045726bb3d632232478a0c`.
- `ShiveringIslesUdicoCrown602` has SHA-256
  `449fce7ec9df29373b62412132e8b95261081929c47265514fac603ec6b3814c`.

### Defend the Realm at Fellmoor

Haskill's report enabled travel to Fellmoor. On arrival in replay 602,
SE14 tried to place five attackers every frame and failed before it
could place the defenders. The attack list 0895ff and its Gnarl
branch 046828 both name the same template 04682e. The engine now
accepts that repetition and still rejects a replacement template.
All 2,465 engine tests passed in `fellmoor-engine-603`.

Cold replay 603 recovered the stalled save. It spawned five creatures
from the attack list and four Dark Seducers (046836) from marker 04682a.
Replay 604 took the other dialogue choice from the pre-audience save.
The same settlement received five creatures and no guards. The two
saves bracketing recovery matched the live snapshots.

- `ShiveringIslesFellmoorBlocked602` has SHA-256
  `4bb3f64d24b8be9ce3f856cb599b88120ac81e6ccf8820e4d56e0f6e0a9ef954`.
- `ShiveringIslesFellmoorResumed603` has SHA-256
  `55d14c2b4a58966d77d9a54fea72d3430493c151d27a0d2f40484caba6ce8940`.

### Tribute and the Dementia return

In 604 Bendu declined guards. Kishashi killed one attacker and Bendu
defeated four. In 605 Bendu resumed the guarded encounter from 603
and killed all five himself. None of the four guards landed a hit.
The Staff held the attackers back while Bendu healed. The fifth death
triggered the all-clear on both routes. In 605 a separate Skinned
Hound (050dc0) still blocked travel. It attacked Bendu in the water
south of Fellmoor. After killing it he could rest and travel again.

Haskill paid 1,000 gold for the unassisted assignment and 500 for
sending guards. The balances were 1,002 and 502. Both saves reset
SE14's attack and guard variables. On the first route Bendu used the
Fringe marker and crossed the Strange Door into Niben Bay. Cold replay
606 preserved the arrival position in 006622, 1,002 gold, both powers,
SE13 stopped at 255 and SE14 at 6. The saves matched live snapshots.

- `ShiveringIslesFellmoorSolo604` has SHA-256
  `9c9c10abc74c7e54e431471c7c25d8fb7b3843a2556eb7ca8468222a7299ab0b`.
- `ShiveringIslesTribute604` has SHA-256
  `445e6aaec7592d25c1c37b2d9a12ba15fccf4f2e7456907f591c0eb9174c0772`.
- `ShiveringIslesFellmoorGuard605` has SHA-256
  `8ba7181dbbe274e163c1c6ac638dc949ca1afd0df6ce8074c5a04308367aa08d`.
- `ShiveringIslesTribute605` has SHA-256
  `b4b93bd721da7d27fd43bdc1309e854cf62812ae31e396e439652cb61e58042c`.
- `ShiveringIslesUdicoCyrodiil604` has SHA-256
  `44559d5bdb7b25fa3e67b201d42dcb566dbf4de30af16d7de872813c073337b5`.
- `ShiveringIslesDementiaReturn606` has SHA-256
  `1d1055881fd3ae8f1abcdb9a211d00d2824be40524fc825da1e058549552d39a`.

## Defending Fellmoor at night

The original game in isolated probe 607 showed a Dark Seducer and an
Elytra targeting one another at 4 a.m. In replay 608 a hostile creature
failed to detect a guard less than seven units away with clear sight.
Exterior perception was reading interior cell lighting. It now includes
the weather's blended ambient light.

Replay 609 resumed the same encounter. Two attackers hit guards and
received hits back before Bendu drew his sword. A guard killed one
attacker, a resident another and Bendu the remaining three. The quest
reported the settlement safe. Bendu clipped a guard on his last swing
after the message, so this is combat evidence only. The decoded save
matched the live state, including the cleared attack and pending tribute.
`ShiveringIslesFellmoorAssisted609` has SHA-256
`dbaa751aa612d28d2c91324bc3d5d2a6482253fcb35edfabb948548e452afbb1`.
Replay 612 spawned a new group in clear weather and three guards hit
attackers while Bendu stood back. All 2,465 engine tests passed.

In the fog in replay 610, residents fought while the
guards stayed idle. With weather `044f5a` confirmed at 4 a.m. in the
original game, all four guards targeted creatures (isolated probe 613).
The original probes used scratch saves and console setup. Campaign
replays used player controls.

The weather estimate now includes the directional light the renderer
uses at night. It approximates the light falling on the lit half of
an actor. It does not trace cast shadows. A regression test uses the
original fog colors with no movement or combat bonuses, then checks
blocked sight and removal of the directional contribution.

Replay 616 cold-loaded the stalled fog encounter. Before Bendu acted,
attackers `86` and `87` hit guards `8b` and `8d`, respectively.
Both guards hit back. The startup weather log showed a different sky
before restoration. The two saves' WTHR records both identified
`044f5a` as current with no next or queued weather. Both decoded
quest states matched live snapshots. Guards also fought after a new
trip from the palace in a thunderstorm (615).

- `ShiveringIslesFreshFellmoor610` has SHA-256
  `66e25e369864d8f37af9108a04cdbe9b5ce4068677343b344343e16d2c2ec5b6`.
- `ShiveringIslesFellmoorWeather616` has SHA-256
  `7b37948ec7180e3af44018d81aa75061e68626b451da63f12efab1042886a923`.

All 2,466 engine tests passed, including the fog regression.

## Entering Pinnacle Rock

Bendu followed the southern road and crossed the coastal ridge with
the summoned Atronach. The quest unlocked Pinnacle Rock's exterior
door. In replay 375, Bendu stepped up to the door and entered with the
ordinary activation key. *The Helpless Army* advanced to stage 20,
and Adeo selected her follow package and crossed the same doorway.

`ShiveringIslesPinnacleRockEntered375` has SHA-256
`566e59fadf04a9672308defa20d683611a68ea24ba7ad52e0c711918ecc76771`.

## The first crystal walls

Bendu rang the first chime from below. Both walls began their break
animation, then the fork stopped advancing physics because it could
not load the stationary collision body. The original asset has a
fixed packed-triangle mesh and sixteen separate shards. The collision
loader now keeps the root's authored triangles and gives the shards
their existing dynamic bodies. Original-game probe 378 independently
confirmed that ringing this chime signals the wall to play its break
animation.

Replay 377 reproduced the freeze on a cold load. Replay 379 loaded the
same save with the repair, formed all seventeen bodies for each wall,
and walked past the crystals. Replay 380 cold-loaded the resulting
save and walked into the next section. Both wall states survived the
transition.

- `ShiveringIslesPinnacleFirstChime375` has SHA-256
  `14b7b2c123724c40764ce0abdd14bb7156d6036d744a2817153c873ba51a98a5`.
- `ShiveringIslesPinnacleFirstWallsPassed379` has SHA-256
  `126fc206279c58ab523357aa41b5bcf41709afd3f8538a2b33de67d5e7243549`.
- `ShiveringIslesPinnaclePassagesEntered380` has SHA-256
  `000ea67918702115c56c170b00dbf30ff2aee3b8f3cec580ce058bf89960dd0f`.

The gates passed all 3,373 component and 2,454 engine tests in
`pinnacle-crystal-components-01/verification.json` and
`pinnacle-crystal-engine-02/verification.json`. The gameplay runtime
SHA-256 was `b549e866c734edab368f2aa7524ca0fc9cb371bdd8b27b59b57f998a00dd193b`.

## Adeo's route and Dylora's rescue

In replay 383, Adeo steered toward the same interior waypoint for
several minutes while Bendu waited at the prison gate. Original-game
probe 385 placed Adeo at the same position with her authored Follow
package active at stage 20. She reached the corridor near the gate
within a minute. The fork now uses the existing obstacle recovery
when a resident interior follower is steering along an authored
pathgrid. This lets the follower sidestep and replan under collision.

Replay 388 cold-loaded the gate checkpoint and left Bendu standing
where he had waited in replay 383. Adeo recovered from the blocked
approach, followed the corridor, and reached her 150-unit follow
range within 25 seconds of the first recorded sample.

- `ShiveringIslesPinnacleGateRecovered382` has SHA-256
  `5e194ca87d72042eafaab6f5d832de644abc6cf78a88d061793f08e277f6d847`.
- `ShiveringIslesAdeoFollowObserved383` has SHA-256
  `95d750ac51a430d0133a971b0442c840817b6efbf70d0cabbb5e9b7a1a31c92b`.
- `ShiveringIslesPinnacleAdeoCaughtUp388` has SHA-256
  `dfdd3039ed23d6a457fef3de854783fa2b3d767d78fa41be2dbf913823eb0c54`.

All 2,454 engine tests passed in
`pinnacle-adeo-engine-02/verification.json`. Replay 388 used the
runtime SHA-256
`a4812366418ee1550c28c7d737210b29628d87b8a164889f0bf05a5d850fbd98`.

Bendu opened the prison gate from the upper switch and freed Dylora
by ringing the prison chime. Her explanation advanced the quest to
stage 30. In replay 384, Dylora and Adeo followed Bendu through the
door to the lower halls. Dylora's farewell and the scripted loss of
the party advanced the quest to stage 40. In replay 387, Bendu rang
the lower-hall chime, used the corridor switches, and reached the
Font of Rebirth at stage 40.

- `ShiveringIslesPinnacleDyloraFell384` has SHA-256
  `bf17ccf6358d38f6675503458565790ac6cca223eb4d39939ed20dca1244bdfb`.
- `ShiveringIslesPinnacleFrozenWellspring387` has SHA-256
  `02d21ee69118ac75dbef07eafea2c260ea3c842d39012bc5cda92fe4f910b4fa`.

### The Wellspring's chimes and resurrection

Bendu opened the Font's gates and reached the chimes at stage 48.
Replay 399 rang all four with the default fixed physics step under
headless rendering load, and the first tone expired before the fourth.
Original 1.2.0416 also lost movement distance under reduced frame
rate while the script continued to measure elapsed time. The paired
original movement captures are in `original-isles-pinnacle-low-fps-396`.

In replay 400, Bendu put his broken armor aside and ran between the
four chimes in 29.44 seconds. The run used the engine's existing
divided physics setting to keep movement responsive under the same load.
The chimes used their authored 30-second timer. The resulting checkpoint
`ShiveringIslesPinnacleFontFastFourChimes400` has SHA-256
`49140e288b0bb1563d8156ea1be2240539e6351abe9c7d7301a0fce135e2536d`.

The water returned, but Dylora's resurrection failed on her leveled
weapon list (041518). The original game advanced to stage 49 in the
isolated chime probe `original-isles-pinnacle-chime-391`. The fork now
resolves leveled stock through the normal inventory rules before
committing a full resurrection and its random draw.

Replay 401 opened the earned four-chime save in a fresh process with
default physics. The capstone restored the water and revived Dylora,
Adeo, and both accompanying warriors before advancing to stage 49.
Dylora, Adeo, and the first warrior received their level-one stock.
The second warrior moved into the player's cell before resurrection
and kept her previously empty inventory under the active-actor path.
The read-only audit `pinnacle-wellspring-recovery-401.json` records
their life states, cell, inventory, and the restored water.

- `ShiveringIslesPinnacleWellspringRestored401` has SHA-256
  `ecdf70ae9ab2c9cc2aa297193bf972f614cbea5d3c528458dfc6b39e1a8c7deb`.
- All 2,454 engine tests passed in
  `pinnacle-resurrection-engine-01/verification.json` with fingerprint
  `e9bb96bb1ed1f0debe74a624627456ae7af799c5dd084c3dbaa1cfd47fb7b60e`.
- The replay used runtime SHA-256
  `5b598b1992195cf2d6b1a7d17cbdd151f11bdd4bce9bae6d42bbea287d55e3b7`.

The recovered checkpoint led to the remaining Knights and Dylora's
reward. The later Brellach course also exercised resurrection.

### The Mazken defend the player

In the original-game probe 403, Adeo and the first accompanying warrior
entered combat when the player drew the Knights through the gate.
Probe 411 measured both allies' disposition toward the player at 10.
The fork's probe 408 kept Bendu at the gate while the Knights struck
him beside the unarmed escorts. Trace 409 recorded that the escorts
detected the Knights and were following Bendu, with a disposition of
10 toward him and 0 toward the Knights. Their fight score was -15.

An active escort can now engage a detected hostile NPC that is
pursuing the player, even when the fight score is below the ordinary
threshold. This applies when the escort favors the player over that
opponent and has positive aggression. Eligibility uses the hostile
actor's current directed combat target.

Replay 412 cold-loaded the earned stage-49 save. Adeo and the warriors
entered combat at disposition 10. Adeo killed the Priest of Order
and Knight 01ccd0, whose authored death script incremented the quest
counter to one. The stage-49 combat checkpoint
`ShiveringIslesPinnacleMazkenFight412` has SHA-256
`82322de4c078f030b28200cac292dceec2a6fc4b5f4d54d217428ad466c929ae`.

All 2,454 engine tests passed in
`pinnacle-escort-defense-engine-01/verification.json` with fingerprint
`19a97139573482d643d705285ae753bca3c67d1efd84444aed44e430f17a1527`.
Replay 412 used runtime SHA-256
`c7ea9c2179d8e37a14cfa1530723a29e90400be68f888c8cbe0f5c9b03007d0e`.

### Regrouping outside Pinnacle Rock

Bendu withdrew through the lower halls and opened the far side of the
reverence gate before returning to the exterior in replay 418. The wait
menu allowed 24 hours outside, restoring his resources and recharging his
powers. The quest remained at stage 49 with one of the five Knights defeated.

The Ring of Lordship and Raiment of Arden-Sul grant 8 and 7 points of
Shield. Original game probe 419 reported 15 points of armor from the pair
after the equipment effects updated. The fork's inventory showed 9 armor
both before and after Bendu equipped them. Equipped constant Shield now
feeds the native DefendBonus actor value. The same save cold-loaded in
replay 420 showed 24 armor with the Steel Shield and both enchantments.

- `ShiveringIslesPinnacleDukesGear418` has SHA-256
  `850b2fea3c5a584f37529ceae664239ebec42936dd15b53152e5948784be1a70`.
- All 2,454 engine tests passed in
  `pinnacle-constant-shield-engine-02/verification.json` with fingerprint
  `811ddf39ba3ce291d90512055ed2edfa1d773a1999f0ac46698c185694d6b285`.
- Replay 420 used runtime SHA-256
  `90d00311f192119b147eb9b346f4c5a175385cab7ab497b3c061f46e78965572`.

### Finishing the defense of the Wellspring

Bendu and his summons cleared the entrance guards and returned to the
Font in replay 421. Bendu defeated two of the remaining quest Knights.
Replay 422 preserved the third kill in its cold load and added a fourth.
With his health nearly gone, Bendu opened the west gate from the south
button and escaped through the wooden door from the Font to the Hall of
Honor. The door on the Hall side still required a key. He rested in the
Hall and used the east button to open the west passage back to Reverence.

In replay 423, the Blessing of Dementia scattered the guards at the lower
passage doorway. Bendu passed them with cover from his Flesh Atronach.
He called a Golden Saint in the Font and defeated the fifth quest Knight
with his blade. The authored death script advanced the quest to stage 50
and unlocked the Hall side of the shortcut. Dylora followed her search
package across both doors from Reverence and greeted Bendu in the Font.

Bendu asked about Syl and the Mazken's plans, then took his leave.
The authored dialogue completed stage 100, granted Court of Madness rank
8, taught Summon Dark Seducer, and awarded the leveled armor and helmet.
*Symbols of Office* started at stage 5. The reward save and the
fresh-process save in replay 424 both record those quest, faction, spell,
and inventory changes in `helpless-army-mania-cold-424.json`.

- `ShiveringIslesPinnacleShortcutRetreat422` has SHA-256
  `df04cc396939f29997e687c05db88b5e41c1a9067ca14176a016a064cac7f1ae`.
- `ShiveringIslesPinnacleAllFiveDefeated423` has SHA-256
  `0cff04a29667ac076d2617ed29c2cf13e08a9504ce7f2b5355581cdfca254756`.
- `ShiveringIslesHelplessArmyCompleted423` has SHA-256
  `e67de71bad9cf9062033b6de64471fd742f56f51948fc02a8b7a720162df456a`.
- `ShiveringIslesHelplessArmyColdVerified424` has SHA-256
  `960dff46143abfbcb9282bc032d946ee09b891cd4fda714465e5604d8b543cf0`.

### Sheogorath's farewell

Bendu returned through Crucible and approached Sheogorath in the Palace.
At stage 5, the farewell glow filled the view and intercepted the talk
action. Replay 424 reproduced the blocked talk from two sides.
`ShiveringIslesSymbolsSheogorathLightBlocked424` has SHA-256
`f8898bad131328fff280068f3f8cd7c255c4bea926929b8e90768b0adf11edda`.

Original Oblivion 1.2.0416 showed the room without the glow at stage 5,
opened dialogue on the normal talk key, then played the transformation
after the farewell. The original scratch course is
`original-isles-symbols-sheo-light-425`. The enabled effect reference
`081a67` uses stock model `SE11SheoPoofFX.NIF`. Its clamped
`SpecialIdle` hides the glow at its endpoint. The authored farewell
invokes `Forward` on the same reference.

The fork now holds the endpoint of this type of introductory sequence on
TES4 static scenery and excludes hidden animation nodes from Oblivion's
render intersection. Replay 426 verified that the startup pose cleared the
glow and isolated the remaining hidden-mesh obstruction. Replay 427
cold-loaded the same earned save. The talk action reached Sheogorath
`013641` from the saved position and his three replies led to the
farewell. The script played `Forward`, the glow returned on cue, and
the quest reached stage 10. The earlier accession fade also left
Sheogorath's body transparent at the start of this replay.

The two save states are independently decoded in
`symbols-farewell-state-427.json`. `ShiveringIslesSymbolsFarewell427`
has SHA-256
`5c3bcb0819e8bced5daaa66fbcee1c3d0e6857fd385fd1960e624837978a67d8`.
All 2,454 engine tests passed in
`symbols-sheo-fx-engine-02/verification.json`. The tested source
fingerprint is
`12693013cb522975c4595e8be28ae854f8c13d99bd0f4d3962aa6e03aae6d845`.
The replay 427 executable SHA-256 is
`0df7b29ccc534ed09dbd77f702872b43a50ad13585ca4f78b700a6ff3c71bf57`.

The original stage-5 opacity probe in
`original-isles-symbols-sheo-alpha-428` found that a disable and
re-enable transition restores an actor's opacity. Calling `Enable`
on an already enabled actor and reloading a save with the actor enabled
both retained the scripted opacity. The accession script fades and
disables Sheogorath, and *Retaking the Fringe* stage 10 re-enables him.
The engine now clears the opacity override on the transition to enabled
and repairs the stale accession fade in older saves before the farewell
starts.

Replay 429 cold-loaded the earned stage-5 save, showed Sheogorath in his
robes, and opened dialogue with the normal talk action. Bendu selected
the first two replies in the opposite order from replay 427. The
farewell played and stage 10 disabled Sheogorath with opacity zero.
`symbols-visible-farewell-state-429.json` verifies those terminal
states. `ShiveringIslesSymbolsVisibleFarewell429` has SHA-256
`d965c897e2b177e353216d2570905f0f459a3a3febe4b800e1d8de03c0841caa`.
All 2,454 engine tests passed in
`symbols-sheo-alpha-engine-01/verification.json`. The tested source
fingerprint is
`e5c1c832719abc1298235d41a3035dbe9db73479418fe303fe6f526e5b7578a0`.
The replay 429 executable SHA-256 is
`d78f9c661713586d8c9c1dc3f906a6f78f9d51a5283d73dc41cdb8466f83c4b6`.

### Knifepoint Hollow

Haskill advised Bendu to remake the Staff and gave him the Knifepoint
Crystal at stage 20. Bendu left the Palace through its front door,
used the atlas to travel to Flooded Camp, discovered the hollow's map
marker, and followed the hillside into the entrance. Inside he opened
metal door `052e06` and reached the Ancient Door `014b73`.
Activating it played `Unequip`, consumed the crystal, and advanced the
quest to stage 30. Bendu still cannot walk through the doorway.

`symbols-knifepoint-blocked-state-427.json` compares the save with
the crystal to the save that records the door as destroyed with the
animation at its endpoint. `ShiveringIslesSymbolsCrystalConsumedBlocked427`
has SHA-256
`f50b36a300681e8e15e5355a50f6553a3b5776bead5536212a7feb0443dc68b1`.

Original Oblivion broke the door into separate bodies and allowed
Bendu to cross it with ordinary movement at stage 30. The isolated
probe is `original-isles-knifepoint-door-432`. The winning
`RuinsDoorFallApart.NIF` has 15 keyframed Havok pieces and one
`BoxInertia` piece. The existing physics release rejected the entire
door because of the last piece. The fix admits that motion type when
the model also has multiple keyframed bodies.

Replay 433 opened the intact door with the crystal, released all 16
bodies, and walked through to Dyus. Replay 434 loaded the old stage-30
save and walked through without a crystal or another activation.
Replay 435 cold-loaded the released bodies from replay 433 and walked
back across the doorway. The decoded saves in
`symbols-crystal-door-released-state-433-435.json` retain the destroyed
state and 16 bodies. The cold crossing save
`ShiveringIslesSymbolsCrystalColdRecrossed435` has SHA-256
`a891551ad598e0972bfe2ed5110263edf931f02ee7ed0d3177c188e71ec88926`.

All 2,455 engine tests passed in
`knifepoint-door-engine-01/verification.json`. The tested source
fingerprint is
`6662e751c2a1117640ee1a3cde3aaa8eb8c0ec31ac2425b5be298fb4c9a77b43`.
The replay 433 executable SHA-256 is
`6f950fa87f8a06c3ca59d01f47a2c13400c7cada6630adf7d614f6b5de379b79`.

### Ciirta's eye

Bendu entered Howling Halls at stage 101. He took the spare Apostle
Robes from the Narthex and equipped them through the inventory. The
robe script joined him to the Apostle player faction. He took the
first dagger while defending himself from an Apostle who had seen him
before he put on the robes. Two other Apostles retained the
disposition penalty they applied before the disguise.

Bendu heard Ra'kheran's proposal, deferred his decision at stage 105,
and accepted on returning at stage 110. He collected the two loose
daggers, using the Howling Chamber Key to reach the Antechamber.
At stage 112 he withheld the daggers and left the conversation.
`ShiveringIslesSymbolsDaggersWithheld433` preserves that choice with
all three daggers. A fresh conversation accepted them and reached
stage 115.

Bendu followed the revolt through the dagger distribution and
confrontation. Ciirta killed Ra'kheran, recording stage 111. One of
his allies killed Ciirta and advanced the quest to stage 140. Bendu
took the eye from Ciirta's inventory at stage 191 and left through
the Narthex. `ShiveringIslesSymbolsHowlingReturned433` has SHA-256
`3f0b54da499d6f050c85a0b4aa82632ed58a7e15224ac6e60c0f7157c5cae131`.

Replay 436 cold-loaded the earned stage-112 save from before the
handoff and followed Ciirta's direct dialogue through the duel.
Bendu defeated Ciirta and obtained the eye at stage 191 with the
three daggers still in his inventory. The save audits are
`symbols-howling-eye-audit-433.json` and
`symbols-howling-direct-eye-audit-436.json`.
`ShiveringIslesSymbolsCiirtaDirectEye436` has SHA-256
`617ec19f50ce377ca4c5837470f7b17c42cb57ab8001a3a22143c1443fdc05c2`.

### The Grove of Reflection

Bendu entered Milchar after Howling Halls and crossed the Nexus into
the Grove. Replay 443 retraced the exterior approach with ordinary
walking and activated the root door from the hillside. Original
Oblivion admitted the same approach in `original-isles-milchar-entry-440`.

The standing stone uses `CreateFullActorCopy` and then changes its
reflection's health, speed, factions, combat style, equipment, and
appearance. Original Oblivion copied the character's name and skills,
rendered the shadow effect, and applied Damage Health and timed Weakness
to Magic when Shadowrend connected. The isolated original probe is
`original-isles-mirror-437`, using executable SHA-256
`a8f313845c1545e9a60e1e995961eef4c033115da9443f6d756341df3c2b7dc6`.

The fork now gives the copy its own identity, base actor values,
factions, combat style, and shadow ability. Shadowrend spends charge
on contact and applies both effects. Replay 441 spawned the shadow
from the standing stone in a fresh Grove encounter. Replay 442 recovered
the reflection from a save made by the older build and preserved its
encounter state. The recovered player template had its authored
factions, and Shadowrend damaged Bendu with the weakness active.
Replay 444 cold-loaded that state with the same live-state digest.
Replay 439 retreated and let Weakness to Magic expire after ordinary
weapon hits. The decoded saves are recorded in
`milchar-mirror-final-442.json` and `milchar-mirror-expired-439.json`.

Dylora awarded a two-minute Dark Seducer summon at Pinnacle Rock.
Replay 445 cast the power in the Grove through the magic menu.
Replay 446 cold-loaded it with 118.749 seconds remaining and the same
live-state digest. The Brellach reward also uses the two-minute spell
path. Its ordinary cast remains part of the Brellach replay.
`ShiveringIslesMilcharDyloraSummoned445` has SHA-256
`198e6cefd64aaad79092dc9d52de2020bfadbbee41685ef69491a7303a0d01c9`.

All 2,455 engine tests passed in
`mirror-summon-engine-445/verification.json`. The tested source
fingerprint is
`7b4ba861c4a327f51171f0b97f0b213bbba0849f64fd9634e1ab440510a5f4b6`.
All 220 Python runtime-state tests passed in
`mirror-runtime-python-438.log`. The replay 445 executable SHA-256 is
`83aa13574f2b430c8b80059bccb7b9efdefbeaebd6f975ff1fe812fc5310f69f`.

Bendu withdrew from the standing stone to heal, rallied with a summoned
Golden Saint, and resumed the fight with Dawnfang and the Flesh Atronach
power Relmyna taught him. The Flesh Atronach delivered the final blow.
Stage 160 recorded the reflection's death on normal difficulty.
`ShiveringIslesMilcharReflectionDefeated447` has SHA-256
`6779af7e06f6e8703e680481c520b0aa2dd627f2ba33cdf984efdc9b44040152`.

Bendu took the Screaming Branch by activating the Tree of Shades.
*The Trial of Reflection* completed at stage 91, and *Symbols of Office*
advanced to stage 195 because he already carried the eye.
`ShiveringIslesMilcharBranchTaken447` has SHA-256
`f4d328f45aeab52083a731cd14591065921743497a9b8a20274fe152814ce421`.
The save audit is `milchar-reflection-and-branch-447.json`.
Bendu opened the secret wall with the push button, walked through it,
activated the teleportation pad, and took the Nexus door to the Isles.
`ShiveringIslesMilcharIngredientsReturned447` has SHA-256
`54c1796743003fd987acd4c31c826b89ba5fc5793435f7aa3ef3d9791332d055`.

### The Staff of Sheogorath

Bendu defeated the Elytra outside Milchar, rested for an hour, and
traveled to Knifepoint Hollow. He walked back through the remains of
the Ancient Door and asked Dyus about the staff.

After dialogue ended, Dyus's scene removed Ciirta's eye and the
Screaming Branch, played the staff effect, and awarded the uncharged
Staff of Sheogorath. *Symbols of Office* reached stage 200 and
initialized *The Roots of Madness* at stage 5. The normal saves and
inventory comparison are recorded in `symbols-dyus-award-447.json`.
`ShiveringIslesDyusStaffAward447` has SHA-256
`b4f4219bfe68ac27d7862793adfa3a82491a95a7e45d53b8b7ba7231d4aa60c3`.

### The Fountainhead entrance

Bendu tried the Font of Madness. Its Order crystals prevented him
from imbuing the staff and advanced *The Roots of Madness* through
stages 7, 9, and 10. That sequence completed *Symbols of Office*
at stage 205. Haskill identified the poisoned pools and suspected
Syl. His instructions unlocked the door beneath the tree at stage
20. Bendu walked around the throne room and entered through that
door.

Replay 448 spoke to Haskill before touching the Font. His alternate
opening led to stages 9 and 10, and his instructions again unlocked
the door at stage 20. Both saves put Bendu inside the Fountainhead
and record the open route in `roots-fountainhead-entry-447-448.json`.
The main entrance save has SHA-256
`6c4af503fa269ff090aa95a4a56ef26da3881692754e4e95250be25b9d1b88a4`.
The Haskill-first entrance save has SHA-256
`3d7b64f821ca53565156ab2d44e3fe06ed873429b88ac0b5bf3a8fae473e923d`.

### The first crystal gate

The original game replay 449 showed the Gnarl Cultivator clearing the
first Root Door (019D85). Bendu crossed the opening at stage 30 with
the door open. The isolated setup loaded the authored chamber at
stage 20. The capture `original-gnarl-door-crossed-449.jpg` has
SHA-256 `1a61bb8e53de6a51aa613dfdaff2d029742f442ff30ab5bb8d2e380c8047924e`.

The fork stalled the cultivator at stage 20. It advanced the animal's
wander offscreen despite its authored No Low Level Processing flag.
The closed door disabled its own path point, leaving the nearest
enabled point on the far side. The animation lookup also missed the
stock `forwardwalk.kf` name. Replay 477 measured forward intent at
99.92 units per second with zero forward movement queued.

The fork now honors the processing flag, routes Travel packages to
reachable points beside a disabled door link, and loads the stock walk
animation through the canonical group. On the clean runtime, replay
481 loaded the previously stalled save and replay 482 entered directly
from the palace. In both, the cultivator (019CC7) activated the root,
the script reenabled the path point, and the quest reached stage 30.
Bendu crossed under normal movement and had no Shard of Order. The
exact save audit is in `roots-first-gate-verified-481-482.json`.

The main checkpoint has SHA-256
`bfda6027043d4c2a05938e1b8cad2fb3353978feb1764c4c95a2cf8b44198966`.
The recovered checkpoint has SHA-256
`3716da87f37088d80b373dd7bd4316a0805044b88a266870eb2cd682ec855f68`.
The runtime SHA-256 was
`8ecbf1e3786f47cbe57398f4a71091aa30a6d77a7e2db80e0d80aabde38460c2`.
All 2,455 engine tests and 648 Python tests passed in
`roots-gnarl-door-engine-02`.

### The minor pool and the Shard of Order

In replay 482, Bendu opened the next Root Door (019D7E) and reached
a poisoned minor pool. He defeated the Priest of Order with Duskfang.
The priest's death activated the pool script and advanced *The Roots of
Madness* to stage 50. The body rolled into the pool. Bendu approached the
body, opened it normally, and took its one Shard of Order.

Bendu took the entrance to the Pool of Dementia and used the shard at
the ordered Root Door (019ECC). The script consumed one shard, enabled the
linked path points, and retracted the crystal growth. Bendu walked through
the opening. The checkpoint `ShiveringIslesRootsShardGateCrossed482` has
SHA-256 `cc25d198c040f17e8cb92379644e453d02a5b6f4ccb246cfc2af175402ea8882`.

Replay 483 tested the second chrysalis (079A7C) from the recovered
stage 30 checkpoint. Bendu jumped beneath it and activated the pod.
The forward animation played, a new Gnarl spawned, and the journal reached
stage 60. The checkpoint `ShiveringIslesRootsChrysalisHatched483` has
SHA-256 `b480b3bef3fd10c2d7a7830ec69fc0d6c8a0b0bde34e5524cb1ef18799f84fe2`.
The normalized save comparisons are in
`roots-minor-pool-shard-chrysalis-482-483.json`.

### The Pool of Dementia

Bendu reached the major pool and defeated all three Priests of Order
with Dawnfang. The last priest's death activated the pool (016D07) and
advanced *The Roots of Madness* to stage 160. The journal sent Bendu to
the Pool of Mania. He climbed out through Root Door 0199B3 and returned
to the Fountainhead.

The save audit `roots-dementia-cleansed-returned-482.json` records each
priest's death, the quest stage, and the change of cell through the
shortcut. `ShiveringIslesPoolDementiaReturned482` has SHA-256
`5b7fcbd9f50e9cbd22194c73832dc594e4e7a20ac410fa4b4f44a8cb38a30954`.

### The Pool of Mania and Syl

Bendu crossed the Fountainhead to the western minor pool. He defeated
its priest, took a second Shard of Order, and used it to open the
sealed Root Door (019EDA) in the Pool of Mania passage.

Bendu defeated the three priests at the major pool. During the fight he
cast Summon Dark Seducer, the reward from Pinnacle Rock. The normal cast
created the Mazken for 120 seconds, and she struck one of the priests.
The active summon is recorded in `ShiveringIslesManiaSummonMazken482`,
SHA-256 `ff7d1f38389c95f794cf0da768b73487b3ee2704acddfa4cafb42fe7954da30b`.

Syl fought with her hammer. Her death activated the Pool of Mania
(01397F) and advanced *The Roots of Madness* through stages 150 and
180. Bendu returned to the Fountainhead through Root Door 0199AE.
The checkpoint `ShiveringIslesBothPoolsReturned482` has SHA-256
`9ffc63e5114f3be448d3cc9d292fdeb01ece1f0c0b2c6c9cb9464362982ab76f`.
The audit `roots-mania-both-pools-482.json` records both pool stages,
the three priest deaths, Syl's defeat, and the return through the shortcut.

### Opening the Dementia gate with a hatchling

In replay 483, Bendu left the minor priest's shard and hatched a
Gnarl in the Dementia passage. Activating the sealed door called the
Gnarl. It began following after Bendu came back into range, then
repeatedly stalled near path point 105 at (18017, 1836, 357).
An isolated original-game probe placed a Gnarl at the bend. It
reached (17464, 2331, 320) under its own movement.

In the fork, followers can now bypass an obstructed waypoint when
a collision sweep confirms that their body fits through the approach
to the next waypoint. Replay 487 loaded the stalled save. The Gnarl
cleared the bend, opened Root Door 019ECD, and later cleared the
crystals at 019ECC. Bendu walked through with no Shard of Order.
The save audit is `roots-dementia-gnarl-recovered-487.json`.
`ShiveringIslesDementiaGnarlGateCrossed487` has SHA-256
`cb6471f52d03d54241f3fcda3bf1caa203057833600da8bf8963f90f7597e810`.
All 2,455 engine tests and 648 Python tests passed in
`roots-routes-engine-01`.

Bendu also tested Root Door 019ECD from the reverse side. The original
game offered the door prompt. In the fork, the activation ray could hit
the static Root Hall Skin Doorway instead. The fork now resolves that
frame to its usable door when both share a position.

Replay 489 reopened the closed door from the reverse side and crossed
it by walking. `ShiveringIslesDementiaReverseDoorCrossed489` has SHA-256
`0c3d4d79eed9db26ea9fa6666c4de0fdd227c9c0da9169658026fbe30a28950c`.
The audit is `roots-dementia-reverse-door-489.json`.

### Imbuing the Staff of Sheogorath

Bendu returned to the palace and activated the restored Font of Madness.
It exchanged the incomplete staff (0135B8) for the Staff of Sheogorath
(04FD09), ended *The Roots of Madness* at stage 200, and started
*The End of Order* at stage 5. The checkpoint
`ShiveringIslesStaffImbued482` has SHA-256
`e4ff85f1c51b4bfb4be0877a933e4a125080cd1347a62578b7c45256ca6f08ee`.
The inventory and quest comparison is in
`roots-font-and-end-of-order-482.json`.

### Palace equipment and the first assault

The Golden Saint messenger brought Bendu to Aurmazl Zudeh. Bendu chose
to lead the attack and crossed to the palace grounds. The first replay
reached stage 20 and placed a Heart of Order in the southern obelisk.
The carried-forward save left several Knights and palace allies without
their leveled equipment. The messenger fought barehanded in that replay.

Fresh fork replay 492 generated the expected stock. Original-game replay
493 independently found the Golden Saint armor and sword on the captain
and messenger and the Order armor and sword on the Knight commander.
The original executable SHA-256 is
`a8f313845c1545e9a60e1e995961eef4c033115da9443f6d756341df3c2b7dc6`.

Save admission now restores the missing leveled equipment of affected
palace actors before the assault. It preserves retained direct stock
and resolves the levels against the winning records. Replay 494
cold-loaded Bendu's stage 9 save and recovered equipment for both courts
and the placed Knights. The Golden Saint messenger then killed the
Knight commander with her sword. Bendu used his earned Flesh Atronach
power and the summon killed the first priest in the courtyard.

The repaired checkpoint `ShiveringIslesPalaceGuardEquipment494` has
SHA-256 `4deb6f6c4e670434e3bbe4ae65a919df33eda9079c88ca46cd24488a4bd92440`.
The save comparison and combat evidence are in
`end-of-order-equipment-repaired-494.json`. All 2,455 engine tests and
648 Python tests passed in `end-of-order-stock-engine-02`.

### Voice of Sheogorath and the palace obelisks

Bendu used the Blessing of Dementia to hold off the Knights while he
fed three Hearts of Order into the southern obelisk. He retreated up
the palace stairs, recovered, collected more Hearts, and defeated the
northern priest with Dawnfang. The northern obelisk was reachable from
its southwest side. An isolated original-game probe confirmed that the
crystal also blocks activation from the farther west approach.

The Staff of Sheogorath now delivers Voice of Sheogorath as an area
projectile. Its timed script pacifies nearby Knights and restores their
AI when the effect expires. It preserves the running script and actor AI
state across a cold load. A separate original-game probe verified the
start and expiry against two Knights. On the fork, the first courtyard
cast affected five Knights and spent 1,000 charge. Bendu used the opening
to place three Hearts in the northern obelisk. The quest advanced through
stage 25, the Knight cleanup at stage 35, and Jyggalag's arrival at stage 40.

The cold-load checkpoint `ShiveringIslesBothPalaceObelisksDisabled500`
has SHA-256
`52b23e3a892c2fb172b7545abc3e822d74fffe37e0cd7f427dc67383194d7b70`.
The runtime audit is `voice-of-sheogorath-field-and-palace-obelisks-499-500.json`.
All 2,455 engine, 3,374 component, and 649 Python tests passed in
`voice-of-sheogorath-engine-01`.

### Jyggalag's regeneration and the Staff

Jyggalag's five level-scaled abilities pair continuous Health restoration
with Resist Paralysis 100. The level-one boss entered with the resistance
missing, and the Staff could neither remove nor restore the paired ability.
An independent original-game shot confirmed that the Staff lowers his
paralysis resistance from 100 to 0.

Replay 501 admitted the ability on arrival and removed it through a normal
Staff hit. Replay 502 cold-loaded the save with 14.198 seconds remaining.
Resistance stayed at 0 until the effect expired, then returned to 100.
Bendu landed a Duskfang strike after another Staff cast. Jyggalag stayed
at 64.705 Health while the Staff held, then recovered to 70 after the
script restored the ability. Jyggalag also landed ordinary melee attacks
that Bendu partially blocked.

The active checkpoint `ShiveringIslesJyggalagStaffActive501` has SHA-256
`75c39a5e3605c8a49cf88cae5fa30dcfd09a07d02e4cffa820bacb91277d43ce`.
The replay and save-state audit is
`jyggalag-staff-suppression-and-regeneration-501-502.json`.

Replay 504 began the duel at full Health, called a Golden Saint, and
used the Staff before closing with Duskfang. Bendu delivered the
killing blow at stage 100. Jyggalag's final speech advanced through all
eight voice lines, leading to stage 195 and the start of *The Prince of
Madness*. `ShiveringIslesJyggalagSpeechComplete504` has SHA-256
`ddf61637aed494415a801789a9de195730fe40ae1625d412e3ed591d3a642b8d`.

All 2,456 engine, 3,374 component, and 649 Python tests passed in
`jyggalag-combined-engine-02`.

### The Prince of Madness and the Strange Door

Bendu crossed the reopened Door to Bliss after Jyggalag's speech. The
battle cleanup reached stage 255. Haskill asked to speak in the palace,
so Bendu returned through the grounds and entered the throne room by
its eastern door. Haskill's audience completed *The Prince of Madness*
at stage 6. Bendu heard his duties and received Sheogorath's Protection
(04BD29) and Manipulate Weather (05DD22).

Bendu used the Isles atlas to travel to the Door to Cyrodiil marker in
the Fringe. Ordinary activation of the Strange Door (078C6C) took him
to the Niben Bay island in Tamriel. `ShiveringIslesReturnedToCyrodiil504`
has SHA-256
`4400457559df3aba482d7e9f9b1fe7134dbf98dc44db9fcfabc292f8260644ab`.
Cold replay 507 preserved the Tamriel arrival, both quest stages, and
both powers. The save boundaries and quest audit are in
`prince-of-madness-and-return-to-cyrodiil-504.json`.

### Manipulate Weather after the succession

At normal difficulty, Bendu cast the earned power with the Cast key
outside the palace from `d016/IslesWeatherOutsideBefore`
(`481b1467f5c1`). The baseline runtime recorded no cast. The first
repair replay, `d017/IslesWeatherActive`, changed the weather and spent
the daily use, but the script deferred the Healing Rain grant.

In `d018/IslesWeatherActive` (`5401bbbd8355`), the original script
changed SE Fog (044F5A) to SE Rain (044F5C) and applied Healing Rain
(05DD24), a 10-point Restore Health effect. Health rose from 70.16
to 74.42 before the save. A new process loaded the same rain, a single
buff and 13.994 seconds on the controller in
`d019/IslesWeatherActiveCold`. At expiry the authored finish block
removed the buff. Health reached 110, and both
`IslesWeatherExpiredCold` and `IslesWeatherRefusedCold` retained the
same daily-use timestamp. The second Cast press started no cast, and
the HUD showed 0 / 1 uses.

On the separate `d021` branch, Bendu used the world map to travel to
Door to Cyrodiil and cast before activating the Strange Door (078C6C).
`IslesWeatherPortalActive` has Healing Rain and time remaining.
After the door crossed to Niben Bay, the script's update removed
Healing Rain before its finish block ran. `IslesWeatherDeparted`
has no buff, controller or weather override and retains that cast's
daily-use timestamp. The paired save inspection is
`d021/isles-weather-departure.jsonl`. The earlier `d020` attempt
stopped when the legacy map helper opened Inventory.

The installed master defines the zero-cost power (05DD22), its
15-second self script (05DD21) and the weather and buff branches. The
isolated original executable stopped at Steam error P:0000065432.
The comparison here uses installed records and live OpenMW evidence.
The other randomized buffs, indoor refusal and the next day's reset
remain open.

Evidence is in `build/evidence/b-01b1e0a2d8`.
`isles-weather-focused-04/verification.json` records 66 focused
engine cases, including the supported controller and the rejection
of a saved buff without its controller duration. The gameplay
runtime is `213686d9d177`. The startup, save and shutdown receipts
and `isles-weather-checked.jsonl` record the exact input and output
states from the two processes. The installed file identities are in
`isles-weather-oracle/inputs.sha256`.

### Refraction during Jyggalag's speech

The original game's finale draws the ripple mesh through a refraction
pass. The fork drew it as opaque geometry, leaving a black ring around
Jyggalag's apparition. The NIF loader now routes TES4 materials named
`Refract` or `RefractF` through the shared distortion pass.

Replays 508 and 509 loaded the same stage-100 checkpoint and reproduced
the viewing angle with post-processing off and on, respectively. The
ring cleared in both views. All eight speech lines ran and the quest
reached stage 195 in both replays. The matched frame comparison is in
`jyggalag-native-art/refraction-finale-comparison-506-508-509.json`.
All 2,456 engine, 3,374 component, and 649 Python tests passed in
`jyggalag-refraction-engine-01`.

### Anya's diversion and Xirethard guard equipment

Bendu followed Anya's diversion past the darts and opened the metal
door (07E217) at the lower landing. In the carried-forward stage-28
save, the first hostile Dark Seducer fought barehanded. A survey found
that all 13 living Xirethard and Depths guards had lost their leveled
equipment. A previous playthrough used a manually repaired copy of
the save to get through this encounter.

Replay 513 cold-loaded the original unarmed-ambush save and recovered
the missing stock for all 13 guards during normal save admission. The
two elite guards kept their equipped helmets. The four archers kept
their existing arrows and gained the arrows from their leveled lists.
The original executable confirmed the direct and rolled arrows occupy
the same stack. At level 1, its first melee guard had the expected
shortsword, cuirass, shield, and helmet, and archer 07E20C had a bow
and 17 arrows.

The first Dark Seducer hit Bendu with her shortsword, and Bendu
defeated her with Dawnfang. The save
`ShiveringIslesAnyaArmedAmbushDefeated513` has SHA-256
`8fe4f7973b11a702761572cf45014a4b6d95e284df883a3cbbd03ef503d89bdf`.
The inventory comparison is in
`xirethard-guard-equipment-510-513.json`. All 2,456 engine,
3,374 component, and 649 Python tests passed in
`xirethard-stock-engine-02`.

Bendu opened both secret walls in the Depths, defeated a royal guard
and Syl, and collected her heart. Replay 513 verified the heart in
the stage-35 save against the quest and Syl's death state. He walked
out of the Subterrane, travelled to Crucible, and offered the heart
at the Sacellum. Arctus proclaimed him Duke. Thadon's confrontation
and departure ran before Sheogorath granted the Ring of Lordship
and Summon Dark Seducer through his final audience.

`ShiveringIslesAnyaRetakingTheFringe513` has SHA-256
`368a7978e99a08ecf2bf71c4847b5f1186e57998b973952ae7b64785d4872da6`.
The canonical save matched the live state. It contains the completed
Ritual of Dementia at stage 200, the Dementia entry of Retaking the
Fringe at stage 5, and all three queued Xeddefen resets. The evidence
is in `anya-syl-heart-513.json` and `anya-dementia-accession-513.json`.

### Both Anya and Kithlan help Bendu

Replay 611 returned to `ShiveringIslesJointEnteredXirethard335`.
Bendu rested at the entrance and in shelter after each dart corridor.
He crossed the firing lanes without pausing to inspect the traps.
He opened the lower metal door, fought the guards, passed the bridge
and used both secret switches in the Depths. He defeated Syl and
took just her Heart. After escaping through the Subterrane he returned
to Crucible and placed the Heart on the altar.

Arctus proclaimed Bendu Duke of Dementia at stage 40. After the
conversation between Sheogorath and Thadon, Thadon finished travel
package `0784c3` and stage 45 fired. Bendu accepted Sheogorath's
charge. The save matched live state with accession at 200 and
*Retaking the Fringe* running at 5 with journal entry 0. Bendu still
held Kithlan's key, had learned Summon Dark Seducer and no longer
carried the Heart. The pending resets were exactly `01032f`, `010354`
and `010339`. This is the same handoff used by the Anya-only course.

- `ShiveringIslesJointPastDarts611` has SHA-256
  `7758b9556239a9ab5d2e4b32835a80cec84e80c605981abc196afed1ceee9ae9`.
- `ShiveringIslesJointSylHeart611` has SHA-256
  `5910a16b792c2cfe9f1751c0d4a56369507d389e8731389d61c6400e57d92885`.
- `ShiveringIslesJointProclaimed611` has SHA-256
  `6d952dbf427d9f35b37dd39cf4c28e8354e6740b3156b485293b8b50e232c157`.
- `ShiveringIslesJointRetakingTheFringe611` has SHA-256
  `d9939d9bbcd28feb742934be1ae1aecf00850604416a0b860be8ddbbf19004e7`.

## Udico leads the defense of Passwall

Replay 514 cold-loaded Anya's stage 5 accession checkpoint. Bendu
crossed the Gates of Madness on foot and fought alongside Udico in
the opening encounter. After the three Knights fell, he entrusted the
defense to Udico, delayed briefly, then returned and told her the
Mazken were ready. The normal stage 26 save
`ShiveringIslesUdicoCommanderFirstWave514` records Udico and all four
Mazken alive.

Bendu supported the defense with a summoned Dark Seducer, the
Blessing of Dementia, and Dawnfang. During the first wave, a
follow-through swing accidentally killed one allied Mazken. Bendu
reloaded after combat deaths. In the final wave he repaired his
broken cuirass and drew the remaining Knights apart along the west
bank with Flare. The last Knight's death advanced the quest to stage
30, and Udico approached Bendu and briefed him on infiltrating
Xeddefen. His dialogue choices advanced the quest to stage 35.

The stage 35 save and live state match in
`udico-command-victory-515.json`. They record Udico alive, all three
opening Knights and all nine wave Knights dead, and the normal
victory and briefing stages completed. The archived save has SHA-256
`49931d8baa7a49b2aa1ebaff393bb925026c69faff8b987e6b0521c19bca44e2`.

## Xeddefen's first gate without the key

Bendu slipped past the outer patrols and entered Xeddefen through
`0181ba`, reaching *Retaking the Fringe* stage 45. In the earlier
Mania course the Priest of Order's key opened the first metal gate
`01706e`. Replay 515 reached the gate after leaving the key behind.
Bendu broke two picks, then set both tumblers through the manual
lockpicking menu. The gate opened and he walked through it to the
lower stairs.

The archive `ShiveringIslesUdicoManuallyOpenedPassage515` matches
the live state in `xeddefen-manual-entry-515.json`. It records stage
45, the unlocked gate, seven remaining picks, and no Xeddefen Key.
Its SHA-256 is
`f7477961543c9823d47bda03b0d39396cea567acc3ef4fe92efa11f4d818ab63`.

## The upper Fane's linked wave trigger

Bendu reached the Fane after using the Blessing of Dementia to scatter
three Knights in the lower tunnels. An Order Knight opened the east
gate, and Bendu crossed onto the upper bridge. The trigger
`017c5c` placed the second wave at the far end of the Fane. Its
script kept running while Bendu stood inside the volume. Each
`Disable` briefly removed the trigger before the engine reapplied
the enable parent. The resulting scene updates made movement time out.

The isolated original executable kept the trigger in the state of
parent `05503a` when either direct command opposed the parent's
state. It also moved a displaced Knight back to its marker while
the player still overlapped the trigger. The engine now leaves the
state of a linked reference to its resolved parent when a script
calls Enable or Disable. Materialized leveled actors retain their
existing ability to disable themselves.

Replay 517 cold-loaded the slow bridge save and walked to the west
gate through ordinary movement. The median interval between trigger
frames fell from 0.521 to 0.109 seconds. Both wave actors continued to
move to their authored markers while Bendu was in the volume and
started traveling once he crossed it. The stage 45 save and live
state match in `fane-parent-runtime-fixed-517.json`. The cold input
and bridge-crossing save have SHA-256 values
`0c437ba35559b8a107482dfd310e003013cee65a3b0833a5c8c09b50e3c883fe`
and `a98992c0d550a64e95b5577203a0d814aa09565c8b68cadf21eda631d3a81097`.
The original probe is recorded in `fane-original-trigger-oracle-516.txt`.
The engine integration record is `fane-enable-integration-01/verification.json`.

## The priest's blessing in the lower tunnels

Replay 521 opened the first gate without the key and passed the Priest
of Order alive. The lower trigger requested Jyggalag's Embrace
(`01706a`), but the fork deferred the cast. The stage 45 checkpoint
`ShiveringIslesEmbraceBaselineCastDeferred521` showed no Health bonus
on the nearby Knights.

The original executable showed a projectile with two effects. The
first adds 30 Health for 30 seconds and the second runs the spell's
script after three seconds. Nearby Knights and the player received
the Health bonus, including when the priest aimed at himself. The
priest was outside the effect's recipient set. The wounded Knight
and the wounded player each survived expiry at 1 Health. The isolated
original probes are `xeddefen-embrace-original-520.txt`,
`xeddefen-embrace-original-area-expiry-522.txt`, and
`xeddefen-embrace-original-self-524.txt`.

Replay 523 crossed the same lower passage. The cast landed and
increased a Knight's Health from 18 to 48. A save with both effects
active matched the live state. Its SHA-256 is
`cd97b55d22633c65076f2a181d1321e1178f21269ff1b965d4f4a466dd3e6ff2`.
Replay 525 cold-loaded that save with the exact remaining durations.
Further casts fortified Knights `0171eb` and `0171ee`, and the
authored script assigned package `017068` to both. Bendu also
received the Health bonus. He crossed into the Fane with 32.18
Health and was alive at 2.18 after the bonus expired.

The save comparisons are `xeddefen-embrace-save-match-523.json`,
`xeddefen-embrace-cold-match-525.json`, and
`xeddefen-embrace-player-expired-525.json`. All 2,458 engine
and 3,374 component tests passed in
`embrace-integration-02/verification.json`. All 222 Python
runtime-state tests passed.
