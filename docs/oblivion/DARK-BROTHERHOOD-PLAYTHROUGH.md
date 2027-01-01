# Dark Brotherhood playthrough

## Accidents Happen without the bonus

Checkpoint D3 branched from the earned `db17-07/DarkCleanBeforeFastenings`
save (`36a3976e0122`), previously used to earn Sufferthorn. The original
save and bonus route are preserved. The fork used normal difficulty,
the installed Oblivion.esm and runtime `889598bd7642`.

The player left the fastenings alone, walked down to Baenlin and killed
him using the equipped blade. Baenlin's original death script advanced
the contract to stage 30 and the journal said that the bonus was
forfeited. Gromm survived. The player received the kill, walked out of
the house through door 03040e and fast travelled to Cheydinhal East
Gate. Keep `d013/BaenlinDirectStage30` (`9474271b3ef5`) and
`d013/BaenlinDirectEscaped` (`fe39d7e3097e`) under
`build/evidence/b-01b1e0a2d8`. The original notice is visible in
`d013/BaenlinDirectKilled.png`.

Vicente used greeting 023F7B in the Sanctuary, completed the contract
at stage 100 and opened No Rest for the Wicked at stage 10. His payment
raised gold from 4 to 54, infamy from 2 to 3, and rank from Murderer
to Slayer. Sufferthorn and the broadsheet were absent. The accident
branch from the same starting save paid the same gold and promotion,
gave one Sufferthorn and enabled the broadsheet. The direct branch kept
stages 10, 15, 30 and 100, Baenlin's player kill credit and Gromm alive
after quitting and loading. Keep `d013/BaenlinRegularReward`
(`48aacd2de492`) and `d015/BaenlinRegularRewardCold`
(`69e0ea29b516`). The exact-state comparison is in
`d013/baenlin-saves.jsonl` and `d015/baenlin-cold.jsonl`.

## December 17 replay from before recruitment

This separate run starts from the main quest's Bruma guild checkpoint
(`build/mq-dec16/azura01/user/saves/Bendu_Olo/Dust.omwsave`, private copy
`build/db-dec17/Start.omwsave`). The historical completion below belongs to the earlier run.
**Completed.** One save chain reached Listener, earned the first 200 gold
and verified the weekly reset after a restart. The run used difficulty
−100 and earned the regular Bad Medicine reward. See [Whispers of Death](#whispers-of-death)
for the final save and local journal.

Bendu waited until the mages separated and killed Selena in the bedroom with one
concealed blow. `verify_dark_recruitment.py` passed on the source, `db17-01` Observed
and the fresh `db17-probe` BeforeVisit resave under `build/bruma-integration/replay`.
Lucien's scripted approach put the camera against his face. The close dialogue
view now frames him above all three choices. Compare `build/db-dec17/shots/visitor.png`
with `db17-02.png` in the same directory. The 42 selected engine tests passed in
`build/db-dec17/cam1` with runtime SHA-256
`a608019e3ca6448e2cc3da33be8f7adc972f68c9fb9a9e62ccc3ec2730b341bd`.
All 2,510 engine tests passed on 3f4878043c in `build/db-dec17/cam-all`.

Bendu used the Blade of Woe on sleeping Rufio. `db17-03` reloaded the password,
stages 10/20/30 and death credit. Both front-door tumblers opened manually.
One Black Door answer took him inside. Ocheeva's gifts tipped him over capacity
while walking, filling her dialogue with movement warnings. Reloading
`db17-03` DarkSanctuaryEntered into `db17-04` and walking through the same greeting
kept her text visible for the whole conversation. The warning appeared once
back in gameplay. Compare `ocheeva.png`, `greet1.png`, `greet2.png` and `weight.png`
in the shots directory. All 2,510 engine tests passed in `build/db-dec17/weight`.
The runtime SHA-256 was `fd21e75e2fd4b9d85e746f149d9f33c5259b0d31fdbedc93653c44ae44872152`.

### Vicente's contracts

The same character continued on difficulty −100. The private checkpoints below
are in `build/bruma-integration/replay/db17-*/user/saves/Bendu_Olo`. Logs and
the illustrated journal are under `build/db-dec17`.

| Restart | Save check | Evidence |
| --- | --- | --- |
| 04 → 05 | Sanctuary gifts and first contract | `next.log` |
| 06 → 07 | Tussaud killed aboard ship, Black Band retained | `ring.log` |
| 07 → 08 | Baenlin's accident, Gromm spared, Sufferthorn and Slayer | `prison.log` |
| 08 → 09 | Dreth killed, prison guards alive, Scales modifiers, gold and infamy | `chorrol.log` |

The prison check used `scales.py` with `verify_dark_execution.verify` for
DarkCleanDrethEscape, Scales and MarkedReloaded. It covers retention across
restart. This run didn't exercise dropping and recovering the Scales.

For The Assassinated Man, Bendu staged the death in front of Hides-His-Heart,
waited a day, revived François and escorted him to the Gray Mare. The camera
looked down at him during his farewell (`shots/mare.png`), but the text was
legible and stage 60 fired. Vicente promoted Bendu to Eliminator and gave him
Cruelty's Heart and the well key. `motierre.py` ran `verify_dark_assassinated.verify` on
09's DarkMotierreStaged, DarkBeforeAntidote, Following, DarkCleanMotierreSafe and Payment,
then 10's WandererReloaded (`talos.log`).
The CLI expects a present witness at stage 20. Briefing predates his appearance by
17 seconds (`hotel.log` and 09 console). The stage 30 save includes him.


### Ocheeva's first two contracts

In 10, Augusta and Atraena each responded to Voice of the Emperor. Bendu
picked Lorkmir's level 70 lock and waited inside. Faelian arrived alone.
The silver dagger killed him in one strike. The direct route omitted the
skooma exchange and house key (10 → 18 → 19 → 40 → 100). The local
`direct.py` adapts the Wanderer save check for those differences. It checked
Private, Unseen, Shadowhunt, DarkCleanMedicineAccepted and 11's MedicineReloaded
(`medicine.log`, before the subsequent movement helper failed in the inventory).
Bendu received Shadowhunt, 50 gold, one infamy and Roderick's Poison.

In 11 the well exit was obstructed by a skeleton (088FA7). The Black Door
still worked. Teinaava's clue, M’raaj-Dar's 85-gold invisibility potion and
the walk north from Anvil led to DarkFortSutchAbbeyEntrance. Laenafil saw
Bendu on the first entry. After waiting a day outside in 12, he heard all
eight lines and passed the mercenaries unseen. In 13 Ulmug guarded the
cabinet. Bendu used invisibility and opened it from the darker side.
`verify_dark_medicine_unseen.inspect` passed on 12's DarkSutchPastMercenaries
and 13's Dose after the exchange. Ulmug saw him leaving despite Chameleon.
Bendu killed Roderick directly and escaped through the abbey.

The regular reward check passed in `manor.log`. Local `seen.py` uses the
detected-route verifier with the extra stage 30 and swapped bottle counts.
It checked 13's Dose, Seen, DarkRoderickDead, Regular and DarkSutchWhodunitAccepted
and 14's DarkWhodunitRestored. The medicine stayed with Bendu. Ocheeva awarded
50 gold and one infamy, without The Deceiver’s Finery. The unseen escape and
bonus in the earlier campaign below are not results of this run.

### Whodunit?

In 14 Bendu wore common clothes and won over Matilde and Dovesi with Voice of the
Emperor. He caught Matilde in the cellar and Dovesi and Neville asleep upstairs.
Nels went for mead, leaving Primo alone. Bendu followed Nels downstairs last.
The eleven-save `verify_dark_whodunit.py` run passed (`rosecheck.log`).
It checked each private encounter, the release and report, 50 gold, one infamy
and five two-point increases through Blessing, Rose and 15's RoseRestored.
The journal in `build/db-dec17/journal/index.html` has 71 frames through the briefing.

### Permanent Retirement

In 15 Bendu watched Phillida approach the pond in armor. He fired the Rose from
Shadowhunt after Phillida changed on the bank. The first shot hit. His escort
remained beside him. The death script uses Kill without assigning a killer.
This checks the quest outcome and leaves general guard behavior unverified.
Bendu took the finger and office key, picked the desk's three tumblers and left
the finger inside. Ocheeva awarded 550 gold, one infamy and the Assassin rank.
Reading Lucien's orders revealed Fort Farragut.

`verify_dark_retirement.py` passed on Quarry, Felled, Signet, Delivered, Promotion,
Orders and 16's DarkSealedOrdersRestored (`lettercheck.log`).

### Of Secret and Shadow and The Purification

Bendu entered by the main gate, climbed out of the pit and reached the second
lever. He answered Lucien with silence (032BEE). The three-save gate, gift and
faction check passed on 16's DarkFarragutChamberGate and Mandate, then 17's
DarkPurificationRestored (`mandate.log`). He left through the hollow tree.

In 17 he used the silver dagger on Ocheeva, Gogron, Antoinetta, M’raaj-Dar,
Teinaava and Vicente. Telaendril went into Cheydinhal on her Thursday schedule
(LastOne). After six hours of waiting she returned (Vigil). She died on the lower
stairs and the quest advanced. The script counter went from six to eight.
He jumped into the hollow tree from the north and used the trapdoor (002906)
to report directly. The ten-save `verify_dark_purification.py` check passed
(`silencer.log`), from DarkPurificationSanctuary through the seven DarkPurified
saves, Silencer and 18's DarkShadowmereOrdersRestored.

### Hero Hill and Leafrot

Shadowmere stood outside the main doors (`red18.png`). Bendu walked to Hero
Hill and took the first note. Local `drop.py` passed against 18's Hollow and
Leafrot and 19's DarkFirstDeadDropRestored (`firstnote3.log`). Before the drop,
Celedaen had an AI row with no package and no saved reference override. His
original ACHR flags were 0xC00. The note enabled him with package 03648A and
disabled Lucien. The check covers both journals, note ownership and map reveal.

Bendu waited overnight, swam across the river (Trek249 to Trek266) and caught
Swamp Fever from a rat on the far side. He discarded two cuirasses (Bitten)
and entered Leafrot Cave. `verify_dark_wizard_journal.py` passed on 19's
DarkLeafrotEntrance and Discovery and 20's DarkLeafrotJournalRead (`discovery.log`).
The study journal activated and advanced the quest to 20. After Celedaen spotted
him, Bendu returned to DarkLeafrotHollow to try following his northbound patrol.

On the second approach Bendu slipped the Sands of Resolve (036484) out of
Celedaen's pocket. One scripted death credited Celedaen himself and advanced
the quest to 30. See 21's Sands and `sandstest.log`. Bendu took Orders #2 and
500 gold (719 to 1,219) from the Great Oak sack. The local `oak.py` adapts
the direct-combat check for the stolen hourglass and self-kill. It passed on
21's DarkBeforeGreatOakDrop and Kin and 22's KinRestored (`oakcheck.log`).

### Swamp Fever

The fever cost Bendu 50 carrying capacity and 20 maximum health. The guild's
mandrake advertised Cure Disease but stayed on the cursor after use. Unscripted
ingredients with that first effect now use the blessing path. The previous
shrine lookup selected abilities and missed diseases. Both paths now select
disease owners explicitly. The runtime check exercised the root only.

All 2,511 engine tests passed (`build/db-dec17/fever-engine/verification.json`),
including ingredient eligibility and removal of two saved diseases. Runtime
SHA-256 was `180ffbc4fc1fedc3d6fe57320b38a28ef10a47a53d23bc255e5821ec335ed294`.
The binary comparison in `compare.log` covers 22's Root and Rejected, 23's
Cured and 24's Restored. One root and Swamp Fever disappeared together.
Strength and Endurance recovered ten points each. Both abilities, equipment
modifiers and existing health damage survived the cure and restart.

### Next of Kin

Bendu reached Applewatch at night, waited for Perennia to come out to the
garden and accepted her list and 100 gold. He killed her there and picked
the private door in Talos Plaza after midnight. After killing Matthias he
escaped Styrbjorn and Marguerite Diel through the north gate without fighting back.
Sibylla attacked in Muck Valley Cavern. The first Flare struck a rat, the
second killed her. Blood Lung reduced maximum health to 100. A second root
from the Leyawiin guild basement restored 110. Clear retained the Warrior
birthsign and Night Mother's Blessing.

Andreas attacked after reply 002DD6 at the Drunken Dragon. The guard stayed out
of the fight. Caelia left the Three Sisters as Bendu reached her room.
He waited overnight and spoke with her there the next morning. Reply 002DDA
ended peacefully. His dagger strike then triggered stage 30. The Skingrad
well paid 500 gold and supplied Orders #3.

`scripts/verify_dark_next_of_kin.py` passed across nine saves, from 24's GiftList
to 25's VowsRestored (`build/db-dec17/checkkin24.log`). The check covers all
five credited deaths, the final script counter of six, gold 1,319 to 1,819,
Infamy 10 to 11, the emptied well and the training room and guard changes.
The private journal has 152 images through the departure from Skingrad.

### Broken Vows and the Flooded Mine

Bendu entered J’Ghasta’s hidden training room, named Sithis and fought him
in the passage. He swam south from the Waterfront and took Orders #4 and
500 gold under the Old Bridge. All five saves passed
`scripts/verify_dark_broken_vows.py` from 25's DarkJghastaTrainingRoom through
26's JusticeRestored (`boxcheck.log`). The box stayed stocked until collection.

A scamp followed Bendu to the mine. He killed it and went inside. On this
visit Shaleez swam east to west and died during her patrol. This triggered
Final Justice stage 20 without a player encounter. The surface-only input
driver also lacked a dive command. Switching to the existing diving driver
in 27 and standing still at the entrance reproduced the death.

NPC activation now includes racial Water Breathing through the existing
passive ability owner. The check uses the winning spell and effect data.
All 2,512 engine tests passed in `build/db-dec17/breath-engine`, including
a submerged NPC with repeated activation. The runtime SHA-256 was
`ebda2e9c87e10715c82ab68e312e593270b4a2c43758f09eaf99e0b12b38900c`.

The four-save comparison (`checkair.log`) starts with 26's DarkFloodedMineEntrance.
After 48 seconds at the entrance, 27's Waiting shows zero breath, a dead
Shaleez with a null killer and stage 20. On the rebuilt runtime, 28's Waiting
and 29's BreathRestored have a living Shaleez, 85 health, 14.8 seconds of breath,
one owned 047AD6 and stage 10. The second process found her still submerged.

### Final Justice

The west passage proved too deep for Bendu. On the fixed build he returned
to 26's entrance save and waited outside until morning. In 32, from 31's
FreshDive, he left spare weapons and iron at the door, swam east and killed
Shaleez with a single concealed dagger strike at the campfire. This time
the death advanced stage 20 with player credit. He swam back out with 106
health, passed Fisherman’s Rock and rounded the west wall of Fort Redman.

All five saves passed `scripts/verify_dark_final_justice.py` from 32's Ready
to 33's HonorRestored (`build/db-dec17/justice32.log`). The leaning coffin
paid 500 gold (2,319 to 2,819) and supplied Orders #5 and the schedule.
The fresh process retained the pickup flags, Infamy 13, Final Justice 100
and A Matter of Honor 10 with Alval enabled. The private journal has 173
full frames through the schedule.

### A Matter of Honor and Gnoll Mountain

Alval appeared at Olav’s on Fredas. His upstairs room required a key. Bendu
went south to Leyawiin and caught him on his doorstep on Sundas. His sleep
package reached the door near the end of its window. When the dinner package
took over he remained outside. Two dagger hits killed him. The Market District
stump held 500 gold and Orders #6. Five saves passed the inspection function
in `scripts/verify_dark_matter_of_honor.py` from 33's Fredas to 34's ColdRestored
(`build/db-dec17/checkhonor33.log`). This run did not repeat the older failed
crouch branch. Gold reached 3,319 and Infamy 14.

Bendu walked from Wildeye Stables via Two Decker Camp, turned west above
the eastern gate and fought two scamps. On the first summit attempt Redmaw
attacked but Havilstein took multiple hits without fighting back. Idle NPCs
lacked the response already available to creatures. A surviving, confident
NPC now acquires the player on a committed melee hit unless friendly hits
are ignored. OnHit can stop the new fight. This practical response does
not model all assault, faction or crime rules.

The new idle case failed on the old code (`idle-red`). The first full run
(`idle-engine`) exposed an older assertion expecting passivity. The updated
script test also exercises StopCombat for an idle receiver across restore.
All 2,513 engine tests passed in `build/db-dec17/idle-final`. Runtime SHA-256
was `53fc385bc0dc1de04921d97e16c6c5f715bb87b9186a25e2ff869b8d29d7d3ad`.

From 34's ReachedTrail, 35's Retaliation saved one player target after
Havilstein turned and hit Bendu with his axe. In 36 he struck again before
Bendu swung. DarkHavilsteinDefeated recorded player credit and stage 20
(`provoke2.log`). The disabled chest was absent from the two stage 10 saves,
so the older verifier’s assumption of an existing chest there needs separate
handling. The enabled reference was present after the kill.

### Nornal to the Black Hand

After Gnoll, Bendu passed Muck Valley Cavern on the walk to Nornal. He
drowned on the first attempt. From DarkNornalWaterline he made separate
dives to pick the gate and fetch Orders #7. He drowned again on the way out,
then resumed from the underwater Kiss save and swam lower under the arch.
The Coldest Sleep inspections passed from DarkHavilsteinDefeated through
38's Dry (3,319 to 3,819 gold, Infamy 14 to 15, `checkcold38.log`).

Ungolim fired from the arch near the statue around 08:35, outside the
evening window described in the orders. Bendu rushed him with the dagger.
Lucien interrupted almost immediately after the kill (03:05:25 in 38's
console log). There was no intervening stage 20 save. The Kiss inspections
passed at DarkLuckyOldLady, AnvilLead and 39's FollowingRestored
(Infamy 16, zero bounty, `checkkiss38.log`).

Bendu watched Enilroth deliver Orders #8, questioned him and left him alive
with his 503 gold. The barrel had one note and no gold (`checkpond.log`).
Ulfgar surrendered the key. Bendu picked the inner lock, slipped by the dog,
read the diary and took it. Testimony through Diary passed the Following a
Lead checks (`checklead.log`). The forced greeting at Applewatch briefly
framed the door. Direct conversation showed Arquen normally.

Bendu wore the Black Hand robes and hood and accepted the ritual after
midnight. Speaker, DarkRitualHandoff and 40's DarkRitualReloaded passed
the remaining inspections (Infamy 17, `testhandoff2.log`). The entrance
checks passed during the animation and after all four entered
(`entrance40.log` first two checks). The third check ran before the file
existed and passed separately on DarkNightMotherCrypt (`inside40.log`).
Logs here are under `build/db-dec17`.

### Honor Thy Mother

The crypt played five exchanges and Mathieu’s confession. He killed
Banus and Belisarius. Bendu attacked from behind, killed Mathieu and
left Arquen alive. Both saves in 40 (`battle40.log`) passed the attack
and defeat inspections in `scripts/verify_dark_crypt_battle.py` with
ghost protection enabled. The Night Mother retained 345 health.
41 loaded BellamontDefeated and reached the greeting again. Named passed
the protected stage 50 and Listener inspections (`named41.log`).

The private Listener checks use 3,819 starting gold and Bendu’s last
reply 090796. After the trip back, Return had the enchanted 0918FF
instead of 022BA8, rank 7 and Infamy 27. One equipment discrepancy
remains. UnequipItem logged success at 03:38:56, but Arquen still had
a torch in slot 18 in Return and Whispers. The original unequipped
assertion failed (`return41.log`). A separate check expecting that
equipped torch passed both saves (`night41.log`). Arquen gave guidance
normally, completing Honor Thy Mother and starting Whispers of Death.

### Whispers of Death

In 41 the statue named Haderus in Sentinel (086710, 08671E, 08672F,
086733). The Listener checks used those installed responses instead of
the earlier random assignment. Names passed in Bravil (`list41.log`).
DarkWhispersDelivery, Paid and Repeat passed in Cheydinhal (`gold41.log`).
The three recruits were enabled. Arquen still carried the equipped torch
in the delivery save. Greeting 00A09F awarded 200 gold on day 66, from
3,819 to 4,019. Greeting 00A0A0 refused a second payment.

42 started from Repeat. Restored, DaySix and NextWeek passed the
Listener checks (`rearm42.log`). After six 24-hour waits the assignment
was still paid. On day 73 the seventh wait reset Speak to zero and
restored the statue marker. Whispers remained active at 10 and gold
stayed at 4,019. The resumable endpoint is
`build/bruma-integration/replay/db17-42/user/saves/Bendu_Olo/NextWeek.omwsave`.

The offline journal contains 243 live screenshots across 23 chapters.
The editable captions and generator are in `build/db-dec17`. The local
export beside this checkout is `../oblivion-dark-brotherhood-2026-12-17/`
with a matching ZIP. All frame dimensions, internal links, checksums
and the archive passed validation. No game data or images went into Git.

This closes the continuous replay. Follow up separately on Arquen’s torch,
the Applewatch greeting camera and the timing of Ungolim’s encounter.

## December 18 unattended recruitment regression

In `build/dark-auto04`, Selena retaliated after the first melee hit. Her
death on the next hit no longer counted as murder, blocking Lucien.
The engine now remembers when the player provokes an idle NPC until
combat ends. Hostility remains an approximation using combat targets,
fight scores and factions. This change covers player melee provocation.

Both focused tests and all 2,513 engine tests passed in
`build/db-dec17/provoke-test` and `build/db-dec17/provoke-all`.
Starting again from the same Bruma save, `build/dark-auto05` verified
the murder, sleep visit and stage 10 with the Blade of Woe.

## Earlier campaign

Follow one character from recruitment in Bruma through the sanctuary contracts, the dead drops, Honor Thy Mother and the first repeatable Whispers of Death assignment. Carry each accepted save into the next quest. Exercise the original handoff dialogue and check journal, rewards and persistent changes across a restart. The playthrough used difficulty −100.

**Completed course** — Bendu finished the continuous course from recruitment through the first Whispers of Death payment. The weekly assignment became available again on day 63. Separate replays verified the undetected Bad Medicine bonus and handoff, Alval Uvani’s mead allergy, and a successful shot with the earned Shadowhunt and the Rose of Sithis.

The closing checks passed 2,387 engine tests in `sutch-final-engine-112` and 637 Python tests in `campaign-python-final-112`. The Shadowhunt integration checkpoint passed 1,146 TES4 component tests in both the normal and sanitizer builds in `db-integration-98b`.

## Recruitment in Bruma

The starting save is `build/bruma-integration/replay/joined-azura-shrine-cold-39/user/saves/Bendu_Olo/JoinedAzuraGuildGlowDustBeforeBed.omwsave`. Bendu has access to a guild bed. Dark00General is running, Dark01Knife is stopped at stage zero and the murder count is zero.

At revision `5712cb5165`, four ordinary melee hits in the Bruma guild basement killed Selena Orania. The death callback credited the player. The resulting save still had a zero murder count, a clear murderer flag and a stopped Dark01Knife. Load and save observations, process log and private save are under `build/bruma-integration/replay/dark-recruitment-02`. The saved file SHA-256 is `4eec77c4354223bf2e5776fd1c3e27d70a478a1447b7f29bf740d76cb76da057`.

The replay in `dark-recruitment-03` recorded the original “forces unknown” message and enabled Lucien (0177D2). The independent `dark-recruitment-cold-03` process loaded and resaved that result. `scripts/verify_dark_recruitment.py` checked the starting save and both resulting saves, including one player murder, the running quest at stage zero, the general quest's recruitment variable and Selena's death attribution. The game binary SHA-256 was `71aeacd07051e7c9e28c22c184267997b1924cd33bc7c1ea27b56fbd16e06eb3`.

The death callback uses the fork's combat target and fight score to distinguish a peaceful NPC. This is an approximation for resident actors. The original executable's player-owned counter mutation is documented in the Hackdirt player conditions evidence. Its caller at 00600949 also consults the victim's process and evil status.

The pre-sleep checkpoint is `dark-recruitment-cold-03/user/saves/Bendu_Olo/DarkRecruitmentReloaded.omwsave`.

## Lucien's first visit

At `305719bca1`, Bendu went to bed in the Bruma Mages Guild basement and slept a full hour. Lucien never arrived. The quest's MenuMode block needed a frame during sleep to detect the player, move Lucien and interrupt rest. The failure and pre-sleep checkpoint are in `dark-first-visit-01`.

In `dark-first-visit-02` the same bed triggered the chill message, interrupted sleep and opened Lucien's three-choice greeting. Bendu accepted the contract. The journal reached stage 10, the player received one Blade of Woe (022BA8) and the inn marker (01779A) appeared. The `dark-contract-road-01` process loaded and resaved all three outcomes. Its checkpoint is `DarkRufioContractReloaded.omwsave`.

Lucien's departure script separately reported an unsupported AddSpell for his fade.

Lucien's fade was replayed from the pre-sleep checkpoint in `dark-first-visit-03`. His original script granted ability 066C40 after dialogue and his Chameleon actor value rose to 50. The original executable initializes CHML with fixed actor value 46 and flags 0100007A at 00417B27. The authored spell is a self ability with magnitude 50. The independently loaded and resaved `dark-fade-cold-03` checkpoint retained a single owned effect and magnitude 50. The sleep, greeting and contract also passed on this replay. Six focused activation tests passed in `black-door-engine-05b`, including the delayed activation regression. All 636 Python tests passed in `build/oblivion-compat/dark-brotherhood/fade-python-01`. The ongoing Green Road run uses the earlier stage-10 checkpoint.


## Rufio and the second visit

Bendu travelled to Bay Roan Stables and followed 104 pathgrid points to the Inn of Ill Omen. He entered the trapdoor and Rufio's room. At `b876eb67fe`, killing Rufio advanced the journal to 20. Lucien interrupted sleep again but resumed his old Fort Farragut travel package (066C41) and left through two doors without giving the password. The failure is in `dark-rufio-01`.

After correcting cross-cell scripted movement, `dark-rufio-final-03` replayed the fight, one death callback, bed activation and greeting in a single process. Lucien selected the greeting package (0CD3FC), spoke response 022504 and gave the password in response 022BA9. The journal reached stage 30. The independent `dark-sanctuary-road-03` load and resave retained Rufio's death credit, stages 10/20/30 and the password.

Seven focused engine tests passed at `9f24704168` with matching source fingerprints. The exact inventory and XML are in `build/oblivion-compat/dark-brotherhood/recruitment-engine-01`.

## Lockpicks for the abandoned house

The level-20 front door correctly stopped Bendu without picks. He travelled to the Imperial City. At `9f24704168` the three loose lockpicks authored on the Three Brothers Trade Goods counter were missing. The screenshot, scene inventory and pre-pickup save are in `dark-sanctuary-road-03`.

After native placed references resolved the original base type, `dark-lockpicks-04` loaded the same save. All three picks appeared at their authored positions. Keyboard activation recorded three successful pickups (031478, 03145F and 03145E). The saved inventory and the independent `dark-black-door-04` resave both contained three picks and recorded each world reference as consumed.

## The Black Door and joining the Sanctuary

Bendu broke one pick at the level-20 front door, opened it on his second attempt and reached the Black Door via the basement. At `63433f71f2`, answering “Sanguine, my Brother” unlocked the door but left Bendu outside. A second activation entered the Sanctuary. The original script calls Activate from GameMode after it reads the password answer. The original executable (SHA-256 `a8f313845c1545e9a60e1e995961eef4c033115da9443f6d756341df3c2b7dc6`) resolves an omitted activator on the target reference at 005076BD through 004D8360. The accessor reads extra-data type 13 hex, offset 10 hex, at 0041F860. The original door also requests a cell buffer purge on load.

After retaining the activating reference and clearing the scene’s cell preload cache on PCB, `dark-sanctuary-final-05` replayed the pre-answer save. One activation and one answer transferred Bendu to the sanctuary and advanced the journal to 40. Ocheeva greeted Bendu, awarded a Shrouded Hood and Shrouded Armor and completed A Knife in the Dark. Vicente’s Contract topic and acceptance completed Welcome to the Family and opened A Watery Grave at stage 10. `scripts/verify_dark_sanctuary.py` checks both outfits, both quest transitions, the door state and the independent `dark-watery-cold-05` resave. There were no unsupported PCB diagnostics on the corrected run. Six focused activation tests passed in `black-door-engine-05b`, including the delayed activation regression. All 636 Python tests passed in `build/oblivion-compat/dark-brotherhood/black-door-python-05`; the previous placed-item fix also passed its five focused engine checks.

The earlier `dark-black-door-04` branch scouted the Marie Elena following the second activation. Bendu hid in the crate, crossed the lower and middle decks, killed Gaston Tussaud and returned to Vicente. The journal completed, but the inventory delta from the captain’s death to the report was empty. The original 019132 dialogue script grants one Dark02RewardRing from list 02FBC3. The corrected campaign replay below exercises the same report.

## A Watery Grave

From the independently reloaded contract, Bendu crossed Cheydinhal, travelled to the Imperial City Waterfront and hid in the packing crate. He entered the lower deck at stage 25, reached the captain’s cabin at stage 26, killed Gaston Tussaud at stage 30 and escaped through the deck door. He found Vicente in the sanctuary living quarters. At `f3c63c23ed` the pre-report and post-report saves in `dark-watery-cold-05` showed the journal advancing to 100 with no ring.

The winning reward list 02FBC3 contains seven eight-byte LVLO entries. Its level-one item is 02FDDB. The Oblivion.esm audit counted 93 compact item entries across 13 lists. The original executable’s LVLO reader at 004B024A initializes the count to one at 004B0264 before reading up to twelve bytes. The fork discarded each compact entry before registering its item.

The rebuilt `dark-black-band-06` run loaded the pre-report save. Vicente’s ordinary greeting 019132 selected one 02FDDB and completed the journal. The independent `dark-accidents-06` process retained the ring, captain death credit and completed stages 10/25/26/30/100. `scripts/verify_dark_watery_grave.py` checks all three saves. The new compact/full-entry regression and six existing levelled spell tests passed in `build/oblivion-compat/dark-brotherhood/black-band-components-06`.

## Resupplying for Accidents Happen

Bendu broke his remaining picks on Baenlin’s level-20 cellar hatch. In the sanctuary quarters, M’raaj-Dar refused his unowned Glow Dust. The original merchant’s AIDT services include ingredients. The engine excluded that category from both the offer selection and the transaction.

Replaying `dark-accidents-06`’s `DarkBeforeSupplier` save in `dark-supplier-08`, M’raaj-Dar bought one Glow Dust for 19 gold and sold four lockpicks for five gold each. Bendu returned to the hatch with two gold. The independently loaded and resaved `DarkSupplierReloaded` in `dark-baenlin-09` retained the purse, four picks, 26 picks in the merchant chest and the merchant’s ownership of the Glow Dust. `scripts/verify_dark_supplier.py` checks the three campaign saves. Eighteen component checks passed in `supplier-components-08`.

## Accidents Happen

Bendu waited until evening, picked the cellar hatch and entered Baenlin’s basement. His last two picks broke at the upstairs door on the first attempt. After reloading the basement save, he searched a food barrel, opened the upstairs door and reached the crawlspace. Baenlin’s native chair package seated him at 02D0A1. Bendu removed the fastenings while Gromm was alive. Both object animations played, control returned to the player and Baenlin died without player kill credit. The journal advanced to 20.

Bendu left by the front door and returned to Vicente. Greeting 023F7C awarded level-one Sufferthorn (0347EB), 50 gold, the Slayer rank and one infamy. Vicente then gave Bendu the Imperial City Sewers Key. The pre-report and rewarded saves are in `dark-baenlin-10`. An independent process loaded the accepted prison contract and resaved it in `dark-execution-11`. `scripts/verify_dark_accidents.py` checks the full 10/15/20/100 bonus journal, Gromm’s survival, Baenlin’s scripted death, the broadsheet, dagger, gold, faction rank and next contract/key across restart.

## Scheduled for Execution

Accepting Vicente’s contract caused a sustained slowdown before Bendu left the sanctuary. The original Dark04Execution quest script repeatedly calls ModDisposition on guard 0950D1. Debugger samples in `dark-execution-11/script-hot-*.log` show the engine copying or destroying the whole runtime state inside that command. Updating an existing disposition entry now prepares the script cache and writes just the existing integer.

Two processes loaded the same `DarkExecutionAccepted` save. Among the recorded frames numbered 150–299, median script time fell from 179.93 ms to 10.43 ms and median frame rate rose from 3.84 to 17.84 FPS. Both independent resaves retained the guard’s −100 modifier and stage 10. The raw measurements are in `dark-execution-11/frames.stats` and `dark-execution-12/frames.stats`. Twelve focused disposition tests passed in `prison-disposition-components-12`.

Bendu used Vicente’s sewer key, fought the sewer creatures after they killed him on the first attempt and picked the gate. He gathered the prison keys, opened Valen Dreth’s cell, answered his greeting, killed him in melee and left via the Bastion. The pre-report save is in `dark-sewer-13`. Vicente’s bonus greeting 0251B9 advanced the journal through 10/20/40/100, awarded 50 gold and raised infamy from 3 to 4. The original run deferred AddSpell on the Scales and stored their local flag on the item base.

In `dark-scales-14`, replaying the report granted the Scales of Pitiless Justice and the original active-effect tooltip. Bendu’s Strength, Intelligence and Agility rose by 2 and Personality fell by 2. Dropping the Scales reversed all four changes and cleared the ability. Picking them up reapplied it once. Vicente gave Bendu the Languorwine Blade and Antidote. The independent `dark-chorrol-15` process loaded and resaved this handoff. `scripts/verify_dark_execution.py` checks all five campaign saves, including player kill credit, zero guard deaths, inventory and world script ownership, gold and all four modifiers. All 209 runtime-state tests in `scales-components-14b` and 637 Python tests passed.

## The Assassinated Man

The character travelled to Chorrol South Gate and entered Motierre’s house on foot. In `dark-chorrol-15`, Motierre was awake and standing in reach, but his forced greeting never opened. Dark05Assassinated’s GameMode block repeatedly aborted at GetSleeping. The original executable with SHA-256 `a8f313845c1545e9a60e1e995961eef4c033115da9443f6d756341df3c2b7dc6` evaluates GetSleeping at 004F4A80. The jump table at 004F4AFC maps actor process states 6–10 to results 1/2/2/3/4, with zero outside those states. The fork now reports the bed animation phase, with occupied sleep packages providing the sleeping state for actors without a visible pose.

Loading the same stalled save in `dark-motierre-16` opened greeting 0253B6 automatically and set stage 20. Bendu heard the enforcer outside, Hides-His-Heart entered, and the two NPCs spoke. The `DarkMotierreBriefing` save was made with the Languorwine Blade equipped. Six focused furniture, save and sleep checks passed in `motierre-furniture-components-16`. This replay also exposed a separate blocker. Two blade contacts on Motierre dealt 4.60 and 13.67 damage without triggering his OnHitWith block.

The rebuilt `dark-languorwine-17` process loaded the same briefing. One Languorwine Blade hit delivered OnHitWith with the blade as its filter and Bendu as its action reference. The original script set stage 30 and staged Motierre’s death with no player kill credit. Bendu escaped through Chorrol South Gate with Hides-His-Heart alive, waited 24 hours, then found Motierre unconscious on the chapel slab. Activating him consumed one antidote and set stage 45. His next greeting set stage 50 and enabled the three zombies. At the Gray Mare, the journal remained at 50. The escort save records Motierre’s follow package 02EE1E interrupted in the undercroft with a null target. The original PTDT requests NPC base 000007 by object ID. Both melee-script engine tests passed in `motierre-hit-engine-17`.

The rebuilt `dark-motierre-clean-19` process loaded `DarkBeforeAntidote` and repeated the revival. This time Motierre’s follow package resolved Bendu as its leader. Bendu killed the zombie that intercepted them. The `DarkMotierreFollowing` save retains the live player as both target and companion leader. Motierre traversed both chapel doors. Eugal Belette attacked Bendu outside, drawing Motierre into combat. Bendu reached the Gray Mare and waited there overnight. Motierre followed him inside and delivered farewell 02EE2D, advancing the journal to 60. All 52 engine checks in `motierre-escort-engine-18` passed.

Vicente’s report 02D393 promoted Bendu to Eliminator, awarded level-one Cruelty’s Heart (0347DD) and the Sanctuary Well Key (00B258), and raised infamy from 4 to 5. In `dark-motierre-clean-19`, both SetQuestObject calls in the stage-100 result deferred, leaving the blade weightless and protected. The rebuilt `dark-motierre-release-20` process replayed the same pre-report save. Both release flags became false. The blade tooltip showed its authored weight of 5, and encumbrance rose from 27 to 32 with the same inventory. Bendu declined Vicente’s vampire offer, spoke to Ocheeva and accepted The Lonely Wanderer. The independent `dark-lonely-21` process retained the handoff, and the original ladder script unlocked the well for him. `scripts/verify_dark_assassinated.py` checked six campaign saves covering the staged death, witnesses, antidote, follower, inn, rewards and next contract. All three quest-item engine checks passed in `motierre-release-engine-20`.

On the continuous replay after the Fort Sutch distance fix, the 24-hour wait outside Chorrol finished without advancing the clock. Each hour threw an exception while looking up Imperial Prison Guard 0950D1. His stock placement starts disabled. The prison quest had caused his actor values to be initialized, and the loaded dungeon still held the disabled reference outside the public reference registry. Reloading the escape save worked because the saved reference included his disabled state.

Hourly rest now looks at references in all loaded cells as well as the public registry. In `dark-chorrol-prison-guard-99c`, Bendu resumed after Baenlin’s death, reported to Vicente, accepted the prison contract and waited 24 hours in the same session. The three binary saves passed `scripts/verify_dark_prison_wait.py`. The clock advanced 24.018 hours including ordinary play, and rest left the disabled guard’s actor values and update time unchanged. The original exception, winning placement and replay are recorded in `prison-guard-rest-99`. All 6 selected resident lookup, resource restoration and projection checks passed in `prison-guard-rest-engine-99`.

### Accepting the Dark Gift

The separate `d024` branch started from the earned
`db17-09/DarkCleanLonelyAccepted` save (`b94b6e362759`) at normal
difficulty. Darkness Eternal was at stage 10 after the earlier refusal.
Bendu crossed from the training room to the Sanctuary and met Vicente
in the living quarters. The repeat Dark Gift topic offered both
answers. Acceptance ran 04CE45 and reached stage 20 with no disease in
`DarkGiftAccepted`.

Bendu used bed 04BBD5 for one hour. The pending level-up allowed three
choices. Bendu selected Willpower, Speed and Endurance at +5 each.
After the level-up window closed, the original quest script granted
Porphyric Hemophilia (03DB3D) and advanced to stage 100.
`d025/DarkGiftFirstSleepCold` (`b5e2ed03472b`) keeps stages 10, 20
and 100, and a single disease with its five-point Drain Fatigue
effect. The first attempt to save while the level-up window was open
timed out. The save after closing it and the fresh-process resave both
succeeded. The receipt comparison is `dark-gift-review.jsonl` under
`build/evidence/b-01b1e0a2d8`.

Vicente's death and stages 115 and 116 remain open.

### Level two during the first sleep

The E5 review reused the earned normal-difficulty sleep and
cold load. Before sleep, Bendu was level 1 with 17 major-skill
advances toward leveling. The menu showed a limit of three
attribute choices and kept Exit unavailable before selection.
The saved values advanced Willpower from 30 to 35, Speed from
40 to 45 and Endurance from 55 to 60. The five other attributes
kept their starting values.

The level-up spent ten advances and left seven toward the next
level. The attribute and specialization counters reset. Base
Health rose from 110 to 126, consistent with the new Endurance
base and the level bonus for this case.
[Construction Set health multiplier reference](https://cs.uesp.net/wiki/FStatsHealthLevelMult)

The cold save retained level 2, all eight attributes, 126 Health
and the same advancement counters. Evidence is in
`build/evidence/b-01b1e0a2d8/dark-gift-level-review.jsonl`
and `d024/DarkGiftFirstWake.png` under that evidence root.
Training limits and the attribute cap remain separate.

### Becoming a vampire

E7 resumed `d025/DarkGiftFirstSleepCold` at normal difficulty and
used the same Sanctuary bed. Two 24-hour sleeps moved the original
Vampire quest's day counter to 1 and 2. The third sleep stopped
after six hours, 54 added sleep hours in all. When the calendar
moved from day 21 to 22, the vampire dream appeared and the quest
removed Porphyric Hemophilia.

The script set PCVampire to 1 and vampire faction rank to 0. The
active effects menu showed Vampirism 25 and Weakness to Fire 20,
and the spellbook showed Hunter's Sight. The first vampire
attribute and skill bonuses were active. The independent comparison
confirmed the day counter, disease removal, bonuses, power and
faction rank in `e011/VampireAwakened` (`9ffc4705a6f0`) and
`e012/VampireAwakenedCold` (`b8d4d5d79240`) after a full restart.
The receipt and dream screenshot are `vampire-incubation-review.jsonl`
and `e011/AfterIncubationDayThree.png` under `build/evidence/b-01b1e0a2d8`.
Natural sunlight exposure, higher stages and the cure quest remain
open. The separate [Deepscorn feeding case](POST-CAMPAIGN-HANDOFF.md)
retains its earlier scope.

## The Lonely Wanderer

At the Tiber Septim Hotel, Augusta’s clue set stage 18. Atraena initially refused to confide in Bendu. After he used Voice of the Emperor, her original dialogue set stage 19 and named Lorkmir’s house. Bendu met Faelian on his walk through the Talos Plaza District. On learning that Bendu had no skooma, Faelian named his dealer in Bravil and set stage 20. Two Mythic Dawn agents interrupted travel. Bendu escaped through the Elven Gardens gate. The city and dialogue saves are in `dark-lonely-21`.

Nordinor offered five bottles of skooma at midnight. One cost 121 gold and Bendu had 102. The dealer’s AIDT weapon service was missing from the barter window. The silver dagger in the campaign save retains Mythic Dawn ownership, so Bendu used his own Sufferthorn to verify the repair. Before the change, selecting that weapon left the offer at zero. In `dark-nordinor-22`, Nordinor paid 12 gold for it. A separate repurchase for 50 gold exercised transfer back to the player. The continuing campaign resumed from the sale in `dark-bravil-funds-23`. The four-save verifier is `scripts/verify_dark_nordinor.py` with `--sale-price 12 --purchase-price 50`. It checks condition, enchantment charge, ownership, merchant stock and the purse. All 18 component checks and eight engine checks passed in `nordinor-trade-checks-22b`.


Bendu sold an unowned guild potion to Nordinor for 29 gold, then bought one skooma for 121. The purchase left 22 gold and four bottles in merchant stock. In `dark-bravil-funds-23`, Faelian was still travelling toward his expired Waterfront shift at noon. After five hours of waiting he was in the Temple District, past the 5 p.m. end of his visit to Lorkmir’s house. The checkpoints are `DarkWaitingAtLorkmirs` and `DarkFaelianMissedAppointment`.

The repaired runtime loaded the same noon checkpoint in `dark-faelian-shift-24`. Faelian selected the house package (02F882) immediately. After the same initial three-hour wait he entered the Elven Gardens at 15.07. Bendu met him on foot, traded the skooma for Lorkmir’s House Key (017833) and opened the house with it. The AI trace is `dark-faelian-shift-24-ai.jsonl`. All 50 OblivionAiTest cases passed in `faelian-shift-engine-24`. After the conversation the trace recorded a separate visibility-loss transition into Wait outside the house.

At `843c556e78`, the greeting ended with Faelian in Wait outside the house despite a saved destination inside. In `dark-faelian-greeting-25`, the repaired runtime restored the key exchange, resumed his walk when Bendu moved away and crossed the house door at 15.51. The separate `dark-faelian-restore-25` process started from the older, already-stuck Wait save. Faelian also entered the house in that replay (`DarkRecoveredFaelianJourney`). All 50 AI engine tests passed in `faelian-greeting-engine-25`.

The campaign continued from the first replay. The Languorwine Blade killed Faelian inside the house. The death callback credited Bendu and the journal advanced to 40. The before/after saves are `DarkFaelianInPrivate` and `DarkFaelianKilledInPrivate`. Bendu fast-travelled to Cheydinhal and used the Sanctuary Well Key from Vicente’s previous contract to enter through the well (01E550).

Ocheeva’s greeting (02FF08) awarded Shadowhunt, 50 gold and one point of infamy. Her Contract response (03005D) finished Enter the Eliminator and started Bad Medicine with one bottle of Roderick’s Poison. `scripts/verify_dark_wanderer.py` passed on seven campaign saves, from the Bravil purchase to the independent `DarkBadMedicineReloaded` resave. It checked journal stages 10/18/19/20/25/40/100, the private meeting during Faelian’s shift, death credit, both rewards, infamy and the next contract.

During the return, several Brotherhood members stood close together near Ocheeva at night. Waiting until morning cleared the passage and Bendu spoke to her. The trace also recorded that her morning training-room package could not route from her location in the Sanctuary. The report and next contract were both reachable. Revisit that route if a later Sanctuary objective depends on it.

## Bad Medicine

Bendu followed the road from the Horse Whisperer Stables, survived a highwayman and entered Fort Sutch through its courtyard. At `3c2a9173af`, the quest reached stage 15, then its GameMode script repeatedly raised OBSV100 for `player.IsActorDetected`. The original entrance and failure are in `dark-bad-medicine-26`.

The original 1.2.0416 command handler at 005053D0 dispatches to 006760D0, which checks processed NPC observers for a detection state of 3 (seen). The PE identity is in `build/oblivion-compat/dark-brotherhood/sutch-original-exe.json`. The fork uses its existing visual acquisition result for living, conscious NPCs. This approximates the original detection history and combat-search exception.

In `dark-sutch-detection-27` the same entrance save restored the player’s equipment, poison and quest. The journal held at 15 while the approach was out of sight. Turning into the corridor exposed Bendu to Gerard (0314DA). His visual detection became true, and the journal advanced to 35 with Roderick alive and the poison still in hand. Three saves were checked in `sutch-witness-saves.log`. All 64 selected AI and world tests passed in `sutch-detection-engine-27`. The witnessed branch is separate from the campaign’s attempt to deliver the poison.

Teinaava’s Contract response (00C083) gave Bendu the abbey clue at stage 12. He bought 14 lockpicks from M’raaj-Dar, picked the level-40 abbey trapdoor on the eighth attempt and entered at stage 15. In the independent `dark-abbey-tunnels-30` run, Laenafil spotted him in the flooded passage. He fought through the guard post and reached Roderick in the upstairs bedroom. His blade killed Roderick and the journal advanced to 40. The original medicine stayed in the cabinet.

Bendu returned through the abbey trapdoor, fast-travelled to Cheydinhal and used the Sanctuary well. Ocheeva was in the training room. Her original greeting (034896) awarded 50 gold, raised infamy from 6 to 7 and closed Bad Medicine. Her next Contract response (0275CA) started Whodunit? at stage 10. The six-save check in `scripts/verify_dark_medicine.py` passed through the independent `dark-whodunit-31` restart. It checked the journal, player death credit, medicine, poison, regular reward, absence of bonus finery, infamy and the next contract.

On the return visit through the abbey, Bendu waited outside for a day and got past Laenafil unseen. Ulmug and Neesha blocked the doorway beyond the flooded passage. The campaign saves trace the cause back to Three Brothers Trade Goods, before Bendu joined the Brotherhood. The shop entrance happens to be within 700 units of the fort conversation marker when the two interiors’ local coordinates are compared directly. The original quest script consumed its one chance to start the conversation while both mercenaries were elsewhere.

In Oblivion 1.2.0416 the marker reported 651 units from the player inside the fort and maximum float from Alval’s house, even at matching coordinates. In the fort, the original exchange reached its eighth line. Screenshots and executable identity are in `original-sutch-unseen-95`. The fork now checks coordinate space before computing distance for scripts and AI conditions. Bendu replayed the market trip from the last unaffected campaign save. `scripts/verify_dark_sutch_trigger.py` checked the earlier shop failure and both new shop saves. The conversation stayed armed before and after picking up the three lockpicks. The saves are under `dark-sanctuary-road-03` and `dark-sutch-clean-origin-97`. Existing saves retain their recorded quest flags. All 76 selected AI and tutorial-action engine tests passed in `sutch-distance-engine-97b`, including crossing into another interior at identical coordinates and returning to the marker.

On the replay from before the shop, the two mercenaries finished their eight lines inside Fort Sutch. They started walking to the medicine cabinet and Roderick’s bedside, then both stopped to face Bendu in the narrow passage. In `DarkSutchUnseenGreetingBlock` both had line of sight and targeted the player for a greeting while their detection checks were false. The journal was still at 15.

In the isolated Oblivion 1.2.0416 comparison, the player crouched at the same approach with Sneak staged at 75. With the contract active and the final conversation variable staged at eight, Neesha and Ulmug walked past on their assigned packages. The player remained undetected. The positions, package checks and executable identity are in `original-sutch-greeting-101`.

An ambient greeting now checks whether the NPC detects a sneaking player. When a greeting ends partway to a wander destination, the NPC resumes the walk, including within the same room. In `dark-sutch-hidden-101` Bendu waited for the conversation and walked through the passage unseen. A separate process loaded the blocked save and both guards resumed their posts. The two saves are checked by `scripts/verify_dark_sutch_greeting.py`. The 736 AI and world tests in `unseen-greeting-engine-101` and all 2,387 engine tests in `campaign-engine-101` passed.

Farther along, both mercenaries repeatedly steered into the curve at the flooded ramp. In the original comparison both crossed the ramp and reached the upper rooms. Interior Wander packages now follow a reachable stretch of navmesh when the full route falls back to the authored pathgrid. A guard assigned to an area can follow a partial corridor and rejoin the pathgrid. The steering also backs away from an obstruction before retrying. In `dark-sutch-patrol-proof-112` Ulmug reached the medicine post at game hour 12.24 and Neesha reached her vigil at 13.75. Bendu stayed concealed and the journal held at stage 15. Both arrivals are in `sutch-unseen-100/patrol-arrival-112.log`. All 2,387 engine tests passed in `sutch-final-engine-112`.

On the abbey road, Bendu chose the highwayman’s 100-gold payment and kept all 112 gold. The stock result (0A31C8) passes a negative count to RemoveItem. The original Oblivion 1.2.0416 also kept the player’s purse unchanged when run with that count. The original probe is `TollNegativeCount.jpg` in `original-sutch-greeting-101`.

The medicine cabinet accepted Roderick’s Poison and transferred the real medicine to the player through its inventory. The exchange advanced the journal from 15 to 30 with Roderick alive. The stock record includes stage 20, but the winning script audit found no writer for that stage. Bendu’s subsequent attempt to slip past Gerard advanced to 35 just before he pulled the courtyard gate lever. On another replay, M’raaj-Dar sold Bendu a Weak Potion of Invisibility for 85 gold. The earlier engine kept the bottle in the player’s inventory after the use attempt. In the isolated original game the same bottle was consumed, Invisibility rose from zero to one and the courtyard lever cancelled it. The saves are in `dark-sutch-invisible-107`. The original captures are in `original-sutch-invisibility-108`.

Drinking the potion now spends one bottle and installs a timed effect that the existing detection check reads. The shared active-effect save retains the timer across a reload. The first active save in `dark-sutch-potion-consume-111` recorded 13.575 seconds remaining. A fresh process restored it, then activating the same lever cancelled it. The warm session also recorded ordinary expiration. Five saves passed `scripts/verify_dark_sutch_invisibility.py` in `sutch-unseen-100/invisibility-saves.log`.

In `dark-sutch-tunnel-111`, Bendu drank the potion, ran past the mercenary at the ramp, and left through the abbey hatch (04B761). The journal held at 30 through the escape and the return trip to Cheydinhal. Ocheeva’s original greeting (034895) closed Bad Medicine, awarded The Deceiver’s Finery and 50 gold, and raised infamy from 6 to 7. Choosing the next Contract response (0275CA) started Whodunit? at stage 10. The fresh `dark-sutch-whodunit-cold-112` process loaded that handoff and saved again. Six saves passed `scripts/verify_dark_medicine_unseen.py` in `sutch-unseen-100/campaign-saves.log`, with the associated runtime events and file identities in `handoff-runtime.log` and `handoff-runtime.sha256`.

## Whodunit?

Fafnir’s Dark08FafnirStand package (085D65) specifies a Wander radius of zero at FafnirStandRef (085D64), beside the manor door. The original `dark-whodunit-31` replay selected a pathgrid destination over 3,000 units from the marker. By the time Bendu looked for him, Fafnir was over 5,000 units away. The corrected `dark-summitmist-fafnir-32` process loaded the same accepted contract, recomputed the saved destination and reached the marker. Fafnir greeted Bendu on his approach, gave him the Summitmist Manor Key (0837D1) and set stage 15. Three saves are checked in `fafnir-stand-saves-accepted.log`. All 50 AI checks passed in `fafnir-stand-engine-32`.

At the manor entrance in `dark-summitmist-fafnir-32`, Matilde’s introduction (0275CC) showed three replies. The original quest repeats StartConversation every half second until a reply advances stage 15. The fork opened her dialogue 144 times during the failed attempt, replacing the choices with generic greetings and leaving controls disabled.

The corrected `dark-matilde-replies-33` process loaded the same key save and crossed the door again. Matilde opened the introduction once. All three replies were still available after seven seconds. Bendu’s first reply (0275C6) advanced stage 20 and restored his controls. The front door displayed the original message barring exit while the guests live. All 37 dialogue menu and conversation checks passed in `matilde-greeting-engine-33`, including the regression for repeated GameMode calls and explicit topic changes from dialogue results.

In a separate branch in `dark-matilde-replies-33`, Matilde faced Bendu as he struck Nels in the main room. Nels died and the journal stayed at stage 20. The [Unofficial Oblivion Patch history](https://www.afkmods.com/Unofficial%20Oblivion%20Patch%20Version%20History.html) records the original guests overlooking open attacks. This playthrough preserves that stock behavior. The campaign restored the save from before that strike.

Bendu asked Matilde to search the basement (02798F). In `dark-manor-private-34`, she remained upstairs after Bendu descended. An ambient greeting had interrupted her newly selected Wander package (0292C8) before it resolved the basement destination. When the greeting ended, she waited indefinitely.

In `dark-basement-alliance-36` Bendu repeated the same conversation from before the alliance. Matilde resolved the route, resumed it when Bendu walked away and entered the basement through door 02D271. In a separate process, `dark-matilde-recovery-35` restored the original stuck `DarkWaitingForMatilde` save. She entered the basement there as well. Both arrival saves place the other four living guests on the main floor. All 50 AI tests passed in `matilde-basement-engine-35`.

Bendu found Matilde in the basement, Dovesi in the living quarters, Neville in another bedroom after a four-hour wait, Primo on the main floor and Nels in the basement. Each pre-strike save places the guest alone with Bendu among the living. The fifth death advanced the journal to 30. Bendu opened the front door and left with the Summitmist Manor Key.

The four-hour wait revealed a discrepancy between Matilde’s physical body and her AI position. Her body stayed in the basement, but the AI continued her Follow package and saved her on the main floor. The corrected engine checks actor life before advancing packages. In `dark-dead-rest-37`, Bendu repeated the wait from the save after Dovesi’s death. In `dark-manor-restored-38`, a separate process loaded the save with the existing discrepancy and resaved it. The three-save check in `manor-corpse-saves-38.log` confirms Matilde and Dovesi retain their death credit and both AI positions match their bodies after the replay and the restore. All 50 AI checks passed in `manor-dead-engine-37`.

Ocheeva’s greeting (0275C1) closed Whodunit?, awarded 50 gold and raised infamy from 7 to 8. The first reward replay printed all five permanent skill increases but deferred AddSpell. The saved skills stayed unchanged. The original ability (0CBD13) has five self Fortify Skill effects of magnitude 2. The original 1.2.0416 initializer at 00417EBB–00417ED6 supplies Fortify Skill flags 00080072 and associated data zero. Each effect specifies its own skill.

Bendu repeated the report in `dark-blessing-40`. Blade rose from 37 to 39, Acrobatics from 23 to 25, Sneak from 6 to 8, Security from 10 to 12 and Marksman from 5 to 7. His next conversation (032BE9) accepted Permanent Retirement and supplied one Rose of Sithis. The independent `dark-retirement-campaign-41` load and resave retained all five increases and the next contract. The eleven-save check in `scripts/verify_dark_whodunit.py` passed, as did 23 focused ability and actor-value tests in `night-mother-engine-40`. The playthrough preserves this stock witness behavior by request.

## Permanent Retirement

Bendu fast-travelled to Leyawiin’s North East Gate, walked to the pond and waited until the afternoon. In `dark-retirement-39`, Phillida (015EB0) was still asleep in the barracks at 16:27. His sleep package (1778F4) had a zero timer and a reserved action. The offscreen executor passed the completion signal in the effect-action field, so the sleep reservation never cleared.

In `dark-phillida-awake-42`, loading the already-stuck afternoon save completed sleep and Phillida walked out of the barracks. In the campaign replay `dark-phillida-swim-43`, he woke, visited the Coast Guard Station, then selected the swim package (1778E6) and left the station for the pond. The saved five skill bonuses and Rose carried through the journey. All 50 AI tests passed in `phillida-sleep-engine-42`. The afternoon inventory still showed six pieces of equipped Imperial Watch armor during the swim package.

The four-save inventory comparison in `phillida-armor-saves-45.log` tracks each of the six pieces. Before the fix Phillida wore all six during his swim package. Afterward he carried all six unequipped at the pond. A separate process restored that save, confirmed the same inventory, and advanced to his evening meal (1778E8), when he wore all six again. All 51 focused AI and apparel tests passed in `phillida-armor-focused-44.log`.

Shadowhunt and the Rose could be equipped together, but the ranged controller refused the enchanted bow and also excluded the Rose’s ammunition flag. The later Shadowhunt replay below used the earned bow. Bendu picked up an iron bow in the Leyawiin barracks and equipped it with the Rose. For the next afternoon’s shot, the overnight wait had left Phillida near the pond with no armor equipped, still travelling to an expired sleep assignment. His scheduled swim was observed separately in the prior afternoon.

In `dark-rose-contact-46` two shots missed. Bendu restored the pre-shot save and tracked Phillida on the road. The Rose struck 015EB0 for 9.69 physical damage. The projectile dispatched OnHitWith using ammunition 03266D and the original script (035E0A) checked armor, killed Phillida and advanced the journal to 20. Three binary saves checked in `rose-contact-saves-46.log` retain the arrow before the shot, consume it on impact and persist the script’s Arrow local. The 39 focused bow, arrow and hit-script tests passed in `rose-contact-tests-46/engine.log`. The first verification wrapper detected a source change during the build. The subsequent combined gate, `phillida-integration-48`, passed all 89 tests with matching source fingerprints.

The twenty-hour wait in `dark-rose-contact-46` repeatedly sent Phillida through the same barracks door. Rest had moved him while normal frame updates were paused, and a later hour compared his position against the old observation. After recording the current physical placement at each rest step, `dark-rose-swim-47` repeated the wait from the same save. Phillida entered the barracks, completed sleep, visited the Coast Guard Station and selected his afternoon swim. The binary saves in `rose-overnight-saves-47.log` compare the two runs at 16:13 and 16:15.

Bendu took the finger from Phillida’s corpse. Initially the finger entered his inventory but the quest stayed at 20 because the engine dispatched MenuMode only during rest. In `dark-phillida-loot-48` a new process loaded the post-hit save and repeated the transfer. After the loot window closed the journal reached 30. The three binary checks in `finger-menu-saves-48.log` confirm one finger in each inventory, and the quest’s GotFinger local advanced from zero to two in the fixed run. Bendu fast-travelled to the Imperial City Prison and entered the Legion offices with the same journal and finger.

In the campaign replay `dark-rose-swim-47`, Bendu shot Phillida on his afternoon swim route. The Rose struck him for 10.87 physical damage, his OnHitWith script killed him and his OnDeath advanced the journal. Bendu did not see him enter the water. In `dark-watch-office-49` Bendu took the finger and Imperial Watch Office Key, travelled to the Prison District and used the key on the level-90 inner door. He opened the level-30 desk with one ordinary lockpick attempt. Placing the finger inside advanced the journal to 40. Ocheeva’s greeting (035E00) paid the contract and the 500-gold bonus, bringing gold from 116 to 666. Infamy rose from 8 to 9, the faction rank became Assassin (3), and her next greeting (035E02) supplied Lucien’s sealed orders.

The inventory initially rejected the unenchanted letter (035E03) as an unsupported spell scroll. After the book-use change its OnEquip ran, but the reader showed an empty sheet. The inventory projection had selected TES3 formatting, which truncated the untagged text. `dark-lachance-orders-text-50b` reopened the unread save and displayed the instructions through Lucien’s signature. Closing it revealed Fort Farragut and enabled Lucien (02FD77). `dark-farragut-road-51` loaded and resaved the result before Bendu left through the sanctuary well. The seven binary saves passed `scripts/verify_dark_retirement.py`, including the scripted item’s persistent read flag, the Assassin promotion, the desk contents and the map reveal. Nine focused book, scroll and script tests passed in `lachance-orders-text-engine-50b`.

## Of Secret and Shadow

Bendu walked from Cheydinhal’s East Gate and entered Fort Farragut by the main door (0174F5). The entrance lever (06BDDD) raised the first portcullis. After falling into the pit he climbed the lower passage and reached the final lever (017C7A). One Dark Guardian had already killed another. When the lever set its SkeletonKill flag, the remaining five died and the portcullis (002405) opened. Bendu walked into Lucien’s chamber and the Speaker initiated the conversation.

Lucien’s response (032BEC) completed Of Secret and Shadow and opened The Purification at stage 10. Bendu received one poisoned apple and one Summon Rufio scroll. The stock dialogue assigns Brotherhood rank 5 at this meeting. The original stage-100 script stops Permanent Retirement, so the handoff quest itself retains its running flag at 100. The campaign preserves that behavior.

In `dark-purification-return-52`, a fresh process loaded the accepted orders. The three binary saves passed `scripts/verify_dark_purification_orders.py` in `farragut-meeting-restart-52.log`. They cover both gate activations, the journals, gifts, rank, the seven new faction memberships and the removal of essential status from Ocheeva, Vicente and Teinaava. Bendu then climbed the rope ladder to the hollow tree outside.

## The Purification

The first run reached journal stage 20, but the sanctuary witnesses were wrong. After the fight with Gogron, his saved script marked all seven assassins as witnesses. Ocheeva and Vicente had died in the main sanctuary, and M’raaj-Dar had died in the training room. The living quarters occupy a separate interior with overlapping coordinates. The remote Guardian’s attempted disposition change also raised a script error. The detector had calculated hearing from local coordinates across rooms.

Bendu repeated the course from the pre-fight sanctuary save in `dark-purification-witness-53`. Detection now checks that the observer can perceive events and that the actors share an interior or exterior worldspace. Gogron’s script marked Antoinetta, Telaendril and Gogron himself in the quarters. The three dead witnesses in the other rooms and the Guardian had clear witness flags. The disposition errors disappeared. The two binary Gogron saves are compared in `purification-witness-paired-53.log`. All 14 focused detection, disposition and combat tests passed in `purification-detection-engine-53`.

Bendu used the silver dagger against Ocheeva, Vicente, Teinaava, M’raaj-Dar, Gogron, Telaendril and Antoinetta. The seven binary saves in `purification-seven-saves-53.log` retain each death and credit Bendu. The quest counter rose from one to six, then its original script recorded eight and advanced the journal to 20 after the seventh death. Bendu left by the well and fast-travelled back to Fort Farragut.

Lucien’s greeting (02FDB3) and Bendu’s response (032BF0) closed The Purification at 100, enabled Shadowmere (032BF5) and opened the Hero Hill assignment (030203) at 10. Infamy rose from 9 to 10. In a fresh process, `dark-hero-hill-54` restored the reward save, resaved it in Lucien’s chamber and exited through the hollow tree. The ten binary saves passed `scripts/verify_dark_purification.py` in `purification-reward-saves-54.log`. The horse’s enable state persisted. Mounting Shadowmere was outside this check.

## The Dead Drop

Hero Hill appeared on the map after Lucien’s briefing. Fast travel correctly required discovery, so Bendu travelled to Fort Farragut’s known marker and walked overland. The original rock script placed one copy of Dead Drop Orders #1 (02FB3E) inside the hollowed-out rock (031B43). Bendu opened it by facing the rock and pressing the activation key. Taking the note closed The Dead Drop at stage 100 and started Affairs of a Wizard at stage 10. The note displayed both the Leafrot Cave instructions and the location of the following drop beneath Chorrol’s Great Oak.

A fresh process loaded the orders at Hero Hill and continued the journey. The before, after and cold-resaved binary checks in `hero-first-dead-drop-55.log` verify the transfer, both journals, Lucien’s disappearance from the fort, Celedaen’s enable state and the Leafrot Cave map reveal.

## Affairs of a Wizard

Dead Drop Orders #1 describes stealing Celedaen’s hourglass. Before the fix, a crouched activation on a living NPC opened dialogue. An isolated replay from the Purification reward save reproduced Lucien’s greeting in Fort Farragut (`dark-pockets-before-55`). With the fix, the same interaction opened his pockets. A caught attempt closed the menu, displayed the message and left his belongings untouched. A successful attempt transferred his three gold pieces, increasing Bendu’s purse from 666 to 669. The campaign kept its own inventory.

`scripts/verify_dark_pickpocket.py` checked both actors’ inventories in the original, caught, successful and independently reloaded saves. The results are in `build/oblivion-compat/dark-brotherhood/pickpocket-saves-56.log`. The live before/after evidence is in `dark-pockets-before-55` and `dark-pockets-fixed-56`. The fresh load in `dark-pockets-cold-56b` used game binary SHA-256 `ce6f758d8b50fab5f9607585cb6c97446c355668c0db28024357bf1cf514f246`. All ten selected pickpocket and crime-report component tests passed in `pickpocket-components-56`. The caught-case replay exercised Lucien alone. Nearby witnesses and guard pursuit remain unverified.

The original NPC activation regression initially failed before its first assertion because its headless world had no player to own the activation snapshot. With the player and both NPC references restored through the existing fixture, the scripted receiver test and the shared loot contact test passed in `pockets-engine-56c`.

On the approach, the first river crossing ended in drowning while Bendu followed the riverbed. Replaying from the near bank with upward swim input kept him at the surface for the crossing. He reached the far bank at 92.996 health and entered Leafrot Cave through its exterior door (031B41) at the same health. The interior save is `DarkLeafrotEntrance`.

Bendu defeated a rat and reached the study at stage 10. The journal, *The Path of Transcendence* (03647F), was absent from the table in `DarkLeafrotJournalMissing`. Its stock reference starts disabled and persistent. In an isolated original Oblivion 1.2.0416 run, the journal returned GetDisabled 1 at quest stage zero. After staging that test character at stage 10 and entering Leafrot Cave, the same reference returned GetDisabled 0 and its own Enabled local was 1. The screenshots, executable and master hashes are in `build/oblivion-compat/dark-brotherhood/original-leafrot-journal-58`. A separate original-game command granted Celedaen his scripted death ability (0C48A0). GetDead changed from 0 to 1 and the contract advanced to 30. The original probe did not exercise the hourglass transfer.

After the script update, the journal enabled itself on loading the same failure save. Bendu faced the journal and opened it with the activation key. Closing the book advanced Affairs of a Wizard to stage 20. The book’s Enabled local was 1 and the quest’s Journal local was 2. Bendu carried the first orders, his inventory contained no hourglass, and the Chorrol drop remained disabled. Bendu then used the lower passage door (033D6F) to enter Leafrot Hollow. Five tests covering enable parents and item-script state passed in `journal-engine-59`.

A separate process loaded and resaved the stage-20 checkpoint. The before, after and reloaded saves passed `scripts/verify_dark_wizard_journal.py` in `journal-saves-59.log`, including the journal’s activation by the player and persistent script locals.

Celedaen spotted Bendu in Leafrot Hollow. On the direct route, three silver dagger hits killed him, the original death script advanced the quest to 30 and the Chorrol sack (031B44) became available. The combat save retains player kill credit and no hourglass in Bendu’s possession. Bendu returned through both cave doors, travelled to Chorrol South Gate and walked to the Great Oak. Taking the sack’s contents yielded 500 gold and Dead Drop Orders #2. Bendu read the note, Affairs of a Wizard closed at 100, and Next of Kin opened at 10. The reward and a fresh-process resave passed `scripts/verify_dark_chorrol_drop.py` against the before-drop save in `great-oak-saves-62.log`.

The stock stage-100 script uses ModAV Infamy. On an isolated original character, removing the note from the staged sack let its GameMode script complete the quest. GetPCInfamy stayed at 0 and player.GetAV Infamy rose from 0 to 1 (`original-leafrot-journal-58/sack-script-settled.jpg`). The fork likewise kept Bendu’s raw Infamy at 10 and raised the script modifier from 1 to 2. The comparison requires the sack script to run in gameplay. Calling SetStage directly from the original console gave different results.

Before the hostile-activation fix, activating Celedaen while he was attacking Bendu opened an ordinary greeting in `dark-leafrot-alcove-65`. In the original executable, Celedaen reported the player as his combat target and Activate Player left combat running (`original-leafrot-journal-58/enemy-activation.jpg`). After the fix, `dark-leafrot-hostile-66` restored Bendu’s combat save and recorded keyboard activation on Celedaen. Combat continued without a greeting. The before and after saves retained stage 20 and exactly one hourglass on Celedaen (`hostile-saves-66.log`). Both focused engine tests passed in `hostile-engine-66`. Sneaking into range without alerting him remains an independent gameplay check.

Bendu reached Celedaen’s pockets by following the patrol north through the final passage. In `dark-leafrot-northbound-68`, taking the Sands of Resolve (02FB3F) transferred the item and ran OnAdd. The original quest tried to grant the death ability (0C48A0). The fork deferred AddSpell, leaving Celedaen alive and the journal at 20. The binary failure save is `DarkSandsBeforeAbilityFix`.

In `dark-sands-approach-71`, Bendu repeated the theft from the earned cave checkpoint. The engine applied the ability’s zero-duration self damage through Celedaen’s health state. One death callback ran with Celedaen as the damage source, the journal reached 30, and the Chorrol sack enabled. The campaign continues from the separately verified direct-combat route. Four focused engine tests passed in `sands-engine-69`. The failure, successful theft and independent resave passed `scripts/verify_dark_sands_of_resolve.py` in `sands-saves-71.log`. The restored save kept one hourglass in Bendu’s inventory and recorded one non-player-attributed death with no pending callback.

## Next of Kin

After reloading the Chorrol checkpoint, Bendu travelled to Cloud Ruler Temple and descended to Applewatch on foot. He found Perennia (0034B6) outdoors on the farm. His orders had revealed Applewatch and given her one delivery list and 100 gold.

Perennia went inside before Bendu could speak to her outdoors. He followed through the farmhouse entrance and asked about her children. The original conversation paid 100 gold, gave one Draconis Gift List (002DAB), revealed Muck Valley Cavern and the Drunken Dragon Inn, and advanced the quest to 15. Bendu defeated her in the farmhouse and left through the main door.

After travelling to Talos Plaza, Bendu first checked Matthias’s day patrol, then followed him home. A normal lockpick attempt opened the private quarters (037DD5). Bendu defeated Matthias upstairs and left the house. The three saves through `DarkMatthiasDefeated` passed the checks in `kin-first-two-saves-69.log`. The journal remained at 15 and the family counter rose from zero to two. The first exit attempt ended in a crowd of hostile NPCs. The resumed run left by the north door to Elven Gardens (02C390).

Bendu left Elven Gardens by fast travel to Black Waterside Stables and walked southwest to Muck Valley Cavern. The first fight with Sibylla and the rats stalled near a bedroll outside dagger range. After loading the pre-encounter save, Bendu moved to the other side of the chamber and switched to Flare. The recorded projectile hit Sibylla (031002) for 32.184 damage at the campaign difficulty. Her death callback credited Bendu and the quest counter reached three. The binary check in `kin-sibylla-save-69.log` passed for `DarkSibyllaDefeated`.

Bendu travelled to Five Riders Stables and exited through the Old Gate (05104D). He followed the roads to the Drunken Dragon Inn. His reply about Perennia triggered Andreas’s original combat result (002DD6). The defeat (031025) advanced the saved family counter to four. The binary check is in `kin-andreas-save-69.log`.

Caelia was away from the county hall. Her saved location was a room at the Three Sisters Inn. Bendu reached the room and chose the response that ran Caelia’s StartCombat result (002DD8). The death callback credited him for Caelia (04F130) and the quest advanced to 30. The binary check in `kin-caelia-save-69.log` recorded five credited family members, the gift list and a family counter of six after the stage transition.

In Castle Skingrad Courtyard the well (031001) stocked 500 gold and Dead Drop Orders #3. Bendu opened it from beside the grate, took both items and read the orders. Next of Kin closed at 100, raw Infamy rose from 10 to 11, and Broken Vows opened at 10. Its stage result unlocked the training room, enabled J’Ghasta and moved him to the original training marker. It also set Bendu’s temporary guard faction rank to zero. A fresh process was started from that checkpoint.

All nine saves passed `scripts/verify_dark_next_of_kin.py` in `kin-complete-saves-72.log`. The independent resave retained the five credited deaths, reward, consumed contents of the well, new quest and its three scripted changes.

## Broken Vows

Bendu followed the hidden stairs in J’Ghasta’s Bruma house. J’Ghasta initiated the conversation, Bendu replied that Sithis had invited him, and the original result started combat. His credited defeat advanced Broken Vows to 20, removed the temporary guard faction rank and enabled the Rotten Box (0191F4) beneath the Old Bridge.

In `dark-broken-vows-72`, the box held an empty inventory immediately after the defeat. Its script advanced Broken Vows to 100 and Final Justice to 10 while Bendu was still swimming to the bridge. Opening the box confirmed that Bendu could collect neither the note nor the gold. The winning container (030147) supplies one Dead Drop Orders #4 (030146) and 500 gold. The script had created saved reference state on enabling the box from another cell, before the loaded container could supply its authored stock.

In isolated original Oblivion 1.2.0416, the box contained both items before enabling, after the stage-20 result enabled it remotely, and after the player arrived. Broken Vows remained at 20 and Final Justice at zero. This probe used a disposable save and console commands to stage the encounter. The executable, master and starting save hashes and the three observations are in `build/oblivion-compat/dark-brotherhood/original-old-bridge-73`.

The fix initializes authored container stock when a script first creates saved reference state. An existing saved inventory still determines whether a container has been emptied. The campaign replay in `dark-old-bridge-fixed-73` started before J’Ghasta’s defeat because the failure save had already advanced past the reward. After the fight, the save recorded both items while Bendu was still in Bruma. He travelled to the Waterfront, crossed to the Old Bridge and opened the box at stage 20. Taking its contents advanced Broken Vows to 100, increased gold from 1,766 to 2,266 and Infamy from 11 to 12, and started Final Justice at 10. Bendu opened Orders #4 and read the assignment to the Flooded Mine.

`scripts/verify_dark_broken_vows.py` checked six saves, including the original failure and the independent resave in `dark-final-justice-74`. The resave retained J’Ghasta’s defeat, the removed guard exemption, the reward, the emptied box and the revealed, unlocked Flooded Mine. Results are in `old-bridge-saves-74.log`. Four focused world and enable-parent tests passed in `old-bridge-engine-73`. The game binary hash is in `old-bridge-openmw-73.sha256`.

## Final Justice

Bendu travelled to Bay Roan Stables and walked to the Flooded Mine. The exterior door opened at stage 10. Bendu swam through the first submerged tunnel with 101 health, found Shaleez patrolling the west wing and took the deeper second passage. He surfaced with about 68 health and cast Heal Minor Wounds before fighting her. One player-credited death callback advanced the journal to 20 and revealed Fort Redman.

Bendu swam back to the entrance through the west passage, healed and left by the same door. An animal blocked fast travel outside. After defeating it, he travelled to Blankenmarch and headed overland for Fort Redman. The entrance and defeat saves confirm the journal transition and unchanged gold and Infamy.

The coffin (01922A) received its three scripted items as Bendu approached from Fisherman’s Rock. He went around the fort wall to the western opening and followed the ground-level passage to the leaning coffin. Taking 500 gold, Dead Drop Orders #5 and Alval Uvani’s Schedule advanced Final Justice to 100 and A Matter of Honor to 10. Gold rose to 2,766 and Infamy to 13. Bendu opened and read both documents in the inventory.

Five saves passed `scripts/verify_dark_final_justice.py` in `final-justice-saves-75.log`. The independent resave retained the credited defeat, the reveal, the collected contents and the coffin’s script flags. It also retained A Matter of Honor at stage 10 with Alval Uvani enabled.

## A Matter of Honor

Bendu tracked the contract in the journal. Alval’s saved AI state reached the West Weald Inn in Skingrad before Bendu travelled to Bruma. Bendu entered Olav’s Tap and Tack on Turdas evening and waited eleven hours. The original Fredas travel package brought Alval to the inn. Bendu took two attempts to open the level-seven door to the back room. `DarkAlvalFriday` records his arrival before the fight.

Crouched attacks in `dark-matter-of-honor-75` began their animations without damaging Alval. Standing at the same position restored contact. Three recorded hits killed him, his OnDeath set the original quest flag, and the quest script reached stage 20. The campaign continued from the standing result. The pre-defeat save `DarkAlvalSneakSwing` records the failed crouched branch.

Original Oblivion 1.2.0416 confirmed physical contact while crouched and detected. In a disposable setup with Alval facing the player, one ordinary Silver Dagger strike reduced his health from 85 to 83.5. The original executable, master and starting save hashes and the before and after observations are in `build/oblivion-compat/dark-brotherhood/original-sneak-swing-76`.

The fork now resolves crouched melee with the victim’s signed awareness and the existing Sneak mastery rules. Replaying the saved encounter from the same position reduced Alval’s health from 85 to 5.7 with the dagger and advanced the quest to 20 on the next crouched attack. An independent resave retained one credited death. On a separate replay Bendu dropped the dagger and struck while crouched, reducing Alval’s health to 66.4 and spending fatigue. The binary hash is in `sneak-swing-openmw-76.sha256`.

Bendu left Bruma and fast-travelled to the Imperial City Market District. The hollowed-out stump (01C5CF) held 500 gold and Dead Drop Orders #6. Taking both completed A Matter of Honor, raised gold to 3,266 and Infamy to 14, and started The Coldest Sleep at 10. Bendu read the orders. Ten saves passed `scripts/verify_dark_matter_of_honor.py` in `honor-saves-77b.log`, covering the failed and corrected attacks, both credited deaths on their respective branches, the stump and the two independent resaves.

Three focused detection and stealth component tests passed in `sneak-swing-tests-76`. The first engine run found an outdated expectation that crouching should reject unarmed contact. After updating the fixture, three focused weapon and unarmed engine tests passed in `sneak-swing-engine-76b`. The reloaded campaign save also retained the Gnoll Mountain marker and enabled Havilstein and Redmaw.

In a separate original-game probe at stage 10, Alval consumed one supplied mead during his Eat package. His script advanced Drink to 3 and the quest’s Paralyze flag to 1. The observations and hashes are in `original-alval-mead-77c`. The player route for arranging the drink remains open.

## The Coldest Sleep

While the character stood idle in the Market District in `dark-gnoll-mountain-78`, two hostile NPCs defeated him. Confirming the death prompt closed it and left him at less than one health. The log contained only the startup read of the external save, which held 110 health. The confirmation required a registered character even when startup had successfully loaded a save by path.

The confirmation now invokes the loader for the last save path with or without a local character slot. In the isolated `dark-external-defeat-probe-79` run, a Lua health write staged defeat with an external save and an empty local save directory. A mouse click selected Yes on the normal prompt. The same file was read a second time and Bendu returned at 110 health. The binary resave also retained his location, inventory and quest state. The probe and two focused save-record tests are recorded in `external-defeat-probe-79.log` and `external-defeat-engine-79`. The campaign continued from the healthy Market District checkpoint and travelled to Wildeye Stables.

The direct west-face climb also stalled in original Oblivion 1.2.0416. From the staged position (46140, 154289, 27460), walking east reached height 27502. Six more seconds yielded 27501, and repeated jumps ended at 27465. The upper northern ledge also blocked a direct approach in the original game. Five seconds of walking south from (55781, 159124, 32745) ended at (55695, 159095, 32721). Screenshots and verified executable, master and fixture hashes are in `original-gnoll-climb-79`. The campaign used the ground around the steep sections.

In `dark-gnoll-campaign-79`, Bendu crossed the valley near Two Decker Camp, climbed to the eastern Oblivion Gate and followed the authored trail west to Gnoll Mountain. The approach and summit saves are listed in `gnoll-authored-east-c.log`. A creature from the gate followed him to camp, where Redmaw killed him. The ordinary death prompt restored the summit checkpoint. On the second attempt Bendu defeated the pursuing creature and Redmaw, then killed Havilstein with the Silver Dagger. The credited death advanced the journal to 20 and revealed Nornal. While the dungeon was still unloaded, the enabled Sunken Chest (01755B) held Dead Drop Orders #7 and 500 gold.

Bendu fast-travelled to Muck Valley Cavern, continued south to Nornal and entered through its stone door. The chest remained stocked at stage 20. Bendu opened the level-30 submerged gate, then ran out of air while checking the chest. After loading the waterline save, he returned to the surface, opened the gate, took both items from the chest and swam back to air. The journal completed The Coldest Sleep and opened A Kiss Before Dying. Gold rose from 3,266 to 3,766 and Infamy from 14 to 15.

Five binary saves passed `scripts/verify_dark_coldest_sleep.py`. The checks in `coldest-sleep-saves-81.log` cover Havilstein’s single credited death, the Nornal reveal and chest stock before and after arrival, the reward, and the independent `dark-kiss-before-dying-81` resave. The checkpoint also passed 1,145 TES4 component checks and 637 Python tests in `coldest-sleep-components-79` and `coldest-sleep-python-79`.

## A Kiss Before Dying

Bendu walked back out of Nornal and fast-travelled to Bravil. At 00:52 Ungolim was already at the Lucky Old Lady. He attacked as Bendu approached. Four Silver Dagger hits killed him, the journal reached stage 20 and the guards left Bendu alone. His bounty stayed at zero.

Lucien enabled in Anvil but never came to Bravil. In `dark-kiss-before-dying-81`, both `DarkUngolimDefeated` and `DarkUngolimGreetingStalled` retained eight opponents from the All-Saints Inn, Leafrot Cave and Muck Valley Cavern. After another 2 hours and 49 minutes in game, the quest was still waiting for the player to leave combat.

In a disposable original Oblivion 1.2.0416 session, the rats put the player in combat after `coc MuckValleyCavern`. Seven seconds after `cow BravilWorld 15 -9`, `player.IsInCombat` returned false. Staging the contract and Ungolim’s death there produced Lucien’s betrayal greeting. The inputs, screenshots and executable, master and fixture hashes are in `build/oblivion-compat/dark-brotherhood/original-ungolim-combat-81`.

The fork now counts enabled combat opponents in the player’s current cell or active scene for the player combat query. Loading the stalled save in `dark-ungolim-recovered-81` let the original quest move Lucien to Bendu and start the three-choice greeting. Bendu heard how the orders were switched and agreed to watch the Anvil barrel. The quest restored controls, advanced A Kiss Before Dying to 100 and started Following a Lead at 10. Gold held at 3,766, the bounty stayed at zero and Infamy rose from 15 to 16. Four targeted engine tests passed in `ungolim-combat-engine-81`.

Five binary saves passed `scripts/verify_dark_kiss_before_dying.py` in `kiss-before-dying-saves-82.log`, including the stalled save and the independent Bravil resave. The resave retained the credited death, all three Lucien dialogue responses, both journal outcomes and the lack of a bounty.

## Following a Lead

In Anvil, Bendu approached the pond and waited behind the statue. The quest gave Enilroth one Dead Drop Orders #8 and 500 gold, moved him to the city marker, then evaluated his package. At `055588418c` the courier remained more than 5,000 units from the empty barrel with 502 gold and the orders. The campaign save `DarkAnvilPond` in `dark-following-a-lead-82` retained his interrupted Escort package (00396C) and its `target-unresolved` reason.

In an isolated original Oblivion 1.2.0416 session, the player was placed near the Anvil pond and Following a Lead was started at stage 10. Enilroth walked from the city marker to within 51 horizontal units of the barrel. He deposited the single note and kept his full 503 gold. The barrel contained zero gold and the package completion changed the quest’s Move variable to 2. The before, approach and result screenshots and executable, master and starting save hashes are in `build/oblivion-compat/dark-brotherhood/original-enilroth-82`.

After correcting the destination, the original stalled save resumed in `dark-enilroth-delivery-83`. Enilroth crossed the city on foot and reached the correct barrel. He circled it for over 40 seconds with the note still in his inventory. In `DarkEnilrothAtBarrel` he stood 56 horizontal units from the barrel center and 39 units below it. The three-dimensional distance exceeded the 64-unit arrival tolerance while the container’s collision kept him outside its center.

The courier now approaches the container, transfers the quantity named by the package and dispatches OnPackageDone. In `dark-enilroth-delivery-84`, loading the save beside the barrel transferred one note. The barrel had no gold and Enilroth retained all 502 gold and his other possessions. The quest’s Move variable advanced to 2. After an independent restart in `dark-lighthouse-lead-84`, Bendu asked Enilroth about the lighthouse and received the stage-20 journal entry. The dialogue enabled the diary. The lighthouse map marker already has its visible and fast-travel flags in Oblivion.esm. Five binary saves passed `scripts/verify_dark_enilroth_delivery.py` in `enilroth-delivery-saves-84b.log`, and 53 focused AI and inventory checks passed in `enilroth-delivery-engine-84`.

The final build passed 18 inventory component checks and 53 AI and world checks in `enilroth-stock-84`, including partial and repeated deliveries, unopened container stock, bound items and signed restocking counts.

Bendu found Ulfgar Fog-Eye in the lighthouse and invoked the Brotherhood’s name to obtain the cellar key. It opened the exterior hatch. The locked wooden door inside required a lockpick. Bendu opened it on his fourth attempt, read the traitor’s diary and took it. The stage-30 journal sent him to Applewatch, where Arquen promoted him to Speaker and gave him the Black Hand hood and robe. She told him to return between midnight and three. After waiting until midnight he agreed to travel, completing Following a Lead and starting Honor Thy Mother. Gold stayed at 3,766 and Infamy rose from 16 to 17.

## Honor Thy Mother

In `dark-lighthouse-lead-84`, the ritual moved Bendu to Bravil and disabled his controls. Two minutes later all four members of the Black Hand were still inside Applewatch. The arrival and stalled saves both had RitualPosition 2 and zero elapsed time on both quest timers. The interpreter truncated the fractional result of GetSecondsPassed while adding it to a float belonging to a different quest.

Loading `DarkRitualStalled` into the corrected build brought Arquen, Mathieu, Banus and Belisarius to their separate places beside the statue. The party save recorded 2.041 seconds on the teleport timer. Arquen then greeted Bendu and explained the incantation, advancing Honor Thy Mother to 20.

In an isolated original Oblivion 1.2.0416 session, staging the ritual from a disposable quicksave moved all four members to Bravil. RitualPosition reached 3, TeleportTimer reached 2.023 seconds and ArquenTalkTimer reached 5.008 seconds. The four distance queries placed them 149 to 778 units from the player. This probe checked party movement. The staged quest order gave Arquen her earlier Applewatch greeting. The observations and executable, master and starting save hashes are in `build/oblivion-compat/dark-brotherhood/original-bravil-ritual-85`.

Eight campaign saves passed `scripts/verify_dark_following_a_lead.py` in `following-a-lead-saves-85.log`, including the original stalled save and the independent `DarkRitualReloaded` resave. After reload Arquen gave the Bravil greeting, recited the prayer and advanced the journal to 30. All four members entered the crypt and the quest restored Bendu’s controls. The statue animation played, but the script reported that the pedestal’s animation failed. This is the next check at the entrance.

The interpreter change passed 29 ObScript component checks in `bravil-ritual-vm-85`. The preceding Anvil checkpoint at `76f7c6f7b8` passed 1,146 TES4 component checks and 637 Python tests in `anvil-integration-85`.

In the original-game probe, disabling the separate statue activator isolated the pedestal (0148EC). On the selected pedestal, IsAnimPlaying Equip returned zero before PlayGroup, one immediately afterward and one after resuming the game. The screenshots are `NativeBasePlayback` and `NativeBasePlaybackFrame` in `original-bravil-ritual-85`. The pedestal and statue each contain an embedded Equip sequence in the stock meshes archive.

The fork now gives animated TES4 static models their own controller and keeps them out of the active scenery batches. In `dark-statue-opening-86`, both opening animations reached 12% together and finished before Bendu entered the crypt. The player saw the hatch, walked closer, received its tooltip and activated it with the keyboard. The four members were waiting inside. In the independent `dark-statue-recovery-86` run, loading the old save with the failed pedestal request restored its animation and reached its open pose.

Six saves passed `scripts/verify_dark_crypt_entrance.py` in `dark-crypt-entrance-saves-86.log`, including the earlier failure, its recovery, both moving objects and Bendu’s entry. The build passed 12 model-loader and sequence checks and 74 engine checks in `bravil-pedestal-86`. On entry, the crypt was nearly black despite Arquen having her torch equipped. The next check is the confrontation under the intended lighting.

## The Night Mother's accusation

Bendu heard the five exchanges between Arquen and the Night Mother and Mathieu's confession. Just before the attack, the campaign save in `dark-statue-opening-86` showed Arquen carrying an equipped Torch02 (02CF9F). The room was dark. In an isolated original Oblivion 1.2.0416 session, removing Arquen's torch left the Night Mother visible against a black room. Equipping the same torch illuminated the stone walls and tomb. The screenshots, selected actor and hashes are in `original-crypt-torch-87` under the Dark Brotherhood evidence directory. The winning torch model has a Torch parent and an AttachLight node. The NPC renderer now attaches that model and the light from its native record while equipped.

In the same failed campaign save, the quest kept resetting the victims' health and trying to start combat. The source of Dark18MotherScript includes a reference after each StopCombat. Its four compiled StopCombat commands at SCDA offsets 1759, 1919, 2125 and 2238 have empty payloads. All five StartCombat commands carry one reference argument. The original command signatures are recorded in the [native combat provenance](M15-NATIVE-RULE-PROVENANCE.md). The fork now compiles StopCombat with its receiver alone.

The independent `dark-crypt-battle-87` process loaded `DarkCryptConfrontation`. The tomb became visible and the script advanced from Traitor 3 to 4. Both binary saves retained the confession, the five exchanges and Arquen's equipped torch. The two checks are in `crypt-confrontation-87/campaign-saves.log`, alongside 30 passing ObScript and 14 engine checks. Mathieu began swinging his Dagger of Numbing. His attacks still failed to damage the restrained victims.

## Mathieu's Dagger of Numbing

The two restrained Speakers each had one health. In `DarkDaggerOfNumbingStalled`, Mathieu repeatedly swung his Dagger of Numbing (03DB7D), with no damage, wear or charge spent. Its enchantment (00BF3F) delivers five frost damage on touch. The fork only admitted immediate fire damage in this path. The melee contact now uses the matching elemental resistance from the winning effect definition, alongside Resist Magic and the existing charge transaction.

In `dark-crypt-frost-88`, the first two hits spent five charges each and killed Banus and Belisarius. Each included five frost damage alongside the physical damage. Arquen called for help and the script restored player controls. Bendu's Silver Dagger killed Mathieu and advanced Honor Thy Mother to 40. The independent `dark-listener-cold-89` process loaded that defeat, received the Night Mother’s greeting and resaved at 50. Five binary saves passed `scripts/verify_dark_crypt_battle.py`. The two save reports, 24 component checks and four engine checks are in `crypt-frost-88`.

Bendu heard the Night Mother name him Listener, chose to depart, exchanged the original Blade of Woe (022BA8) for the enchanted level-one blade (0918FF) and returned to the Sanctuary with Arquen. Her guidance (009C7C) completed the quest and started Whispers of Death at 10. The return and handoff saves are `DarkSanctuaryListener` and `DarkWhispersAccepted`.

The fight also exposed a separate ghost discrepancy. The fork's saved SetGhost flag was true, yet Mathieu damaged the Night Mother and she hit him back. In the staged original encounter, his forced target remained the Night Mother. With SetGhost on, her health stayed at 345 and she acquired no combat target. With SetGhost off, it fell to 321.86 and she targeted Mathieu. She retained her spectral appearance in both cases. Screenshots and source identities are in `original-crypt-ghost-89`. Her visual effect comes from AbGhostNPC and GhostEffectScript.


## Whispers of Death

Bendu returned to the replacement Lucky Old Lady statue (06BD12) in Bravil. He heard all four voiced messages. The Night Mother named Dahlima, a Khajiit in Blackrose, Black Marsh. The statue refused to repeat the list before delivery. The three new Sanctuary recruits appeared after Bendu left Cheydinhal.

After the return trip, Arquen’s greeting 00A09F paid 200 gold on day 56, bringing Bendu’s purse from 3,766 to 3,966. Her next greeting (00A0A0) refused a second payment. The independent process `dark-whispers-cold-90` loaded that save. After six 24-hour waits the assignment remained paid. On day 63 the seventh wait restored the statue’s marker and reset Speak to zero. The quest remained active at 10 with the same gold.

Ten binary saves passed `scripts/verify_dark_listener.py`, from the Night Mother naming Bendu Listener to `DarkWhispersRearmed`. The report is `whispers-90/campaign-saves.log`. The continuous campaign included the detected Bad Medicine outcome and a bow shot for Permanent Retirement. The undetected Bad Medicine and Shadowhunt replays have their own checkpoints.

## Ghost protection in the crypt

The corrected melee contact ignores the collision body of a protected actor when a strike lands. Mathieu can still select the Night Mother as his forced target. In `dark-crypt-ghost-90`, he killed Banus and Belisarius, then missed the Night Mother eight times. She stayed at 345 health and made no attacks. Bendu killed Mathieu, advanced the quest to 40 and heard the Listener greeting after a fresh launch in `dark-ghost-cold-91`.

The original encounter comparison is in `original-crypt-ghost-89`. The new replay and its cold resave passed all five checks in `scripts/verify_dark_crypt_battle.py --protected`. The save report and the results of 254 component and 55 engine tests are in `crypt-ghost-90`. The Night Mother still wore opaque clothes in this build.

The Night Mother's spectral appearance comes from her innate Ghostly Powers ability (04D7D8). Its self effect sets actor alpha to 0.01 and starts GhostEffect (0B9923). The original shader package's SLS2075 and SM3035 pixel programs combine the scrolling fill texture with fill color and weight the rim with the material normal. The decoded constants, instructions and package hash are in `dark-membrane-native-92.txt`. Original torchlit and dark-room captures are in `original-crypt-torch-87` and `original-crypt-ghost-89`.

The fork now draws the translucent actor and the authored membrane over her animated body and clothing, with the effect's frost-cloud particles. In a fresh process, Bendu loaded `DarkSpectralPortrait` and faced her in the crypt. The masonry showed through her clothing, her head, sleeves and hem had visible cyan edges, and the other actors retained their ordinary appearance. The close-up is `dark-ghost-appearance-92/MembranePortrait.jpg`. Particle placement and density are approximate. All eight effect-rendering tests and four EFSH component tests passed in `ghost-appearance-92`, which also records the runtime and shader hashes.

## Alval Uvani’s mead allergy

Bendu bought a bottle of mead from Olav for three gold, carried it from Bruma to Leyawiin and put it in Alval’s drinks cupboard (08325E) after removing the wine. In the original Oblivion 1.2.0416 comparison, the player stocked the same cupboard and removed competing food. During his Sunday meal Alval took the bottle. With the player concealed, he drank it, became restrained and set the quest's Paralyze flag to one. The purchase, cupboard and schedule in the fork used ordinary gameplay. The original comparison used console staging. Its captures and hashes are in `original-alval-loose-mead-91`.

In `dark-alval-sunday-93`, the nine-hour wait ended with Alval back in Bruma. He had gone through his front door, but the switch from sleep to dinner discarded his route before the engine placed him in the loaded room. The fork now validates the retained floor position when selecting the next package. A resident diner can walk to a reachable cupboard he has permission to use, take a single food item and dispatch its equip event when he finishes eating.

In `dark-alval-meal-94`, the same wait brought Alval home. He walked downstairs, took the mead at 18.09 and drank it. His script restrained him five seconds later. In the fresh `dark-alval-reaction-cold-94` process, the cupboard was empty, Alval was still restrained and the allergy had run once. Bendu killed him beside the cupboard with his Silver Dagger. A Matter of Honor reached 20 with player death credit. The original campaign separately verified the Market District handoff from stage 20.

Eight binary saves passed `scripts/verify_dark_alval_mead.py`, covering the purchase, cupboard transfer, earlier failed dinner, corrected approach, allergy, restart and contract kill. The report, package trace and script events are in `alval-meal-94`. The 54 AI, item-transfer and script-global engine checks are in `alval-meal-engine-94b`.


## Shadowhunt and the Rose of Sithis

In original Oblivion 1.2.0416, a level-one Shadowhunt spent 12 charge when an arrow hit a wall. At four charge it could still fire a physical arrow. Against Alval, a charged hit lowered both health and magicka. An ordinary bow with the same base damage lowered health alone. Screenshots and executable identity are in `original-shadowhunt-93`. Shadowhunt’s four authored effects have zero duration. Their magnitudes contribute to the charge cost. The fork applies immediate health and magicka damage and gives the released arrow its own charged state, including in flight across saves.

Bendu resumed at `DarkRoseSwimInSight` with Shadowhunt and the Rose already earned. He equipped Shadowhunt and shot Phillida. The Rose hit event advanced Permanent Retirement to stage 20. The bow fell from 100 charge to 88, one arrow was spent and Phillida’s magicka fell from 122 to 117. A missed shot from the same checkpoint left Phillida alive at full magicka and cost the same charge. The independent `dark-shadowhunt-cold-98` process retained the hit, charge and quest result. The four binary saves passed `scripts/verify_dark_shadowhunt.py`. The result is in `shadowhunt-98/campaign-saves.log` under the Dark Brotherhood evidence directory.

The 26 bow, launch and charge checks in `shadowhunt-engine-98` and 25 contact and projectile checks in `shadowhunt-contact-98` passed. The integration run in `db-integration-98b` passed all 1,146 selected TES4 component tests in both the normal and ASan/UBSan builds, plus all 637 Python tests.
