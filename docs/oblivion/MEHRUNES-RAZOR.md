# Mehrunes’ Razor

[Campaign controls and evidence root](HORSE-ARMOR.md).
Oblivion.esm, then DLCMehrunesRazor.esp 8d52b80c7ceb,
then the two observer scripts. The Razor mesh, textures
and icons are present in the installed Oblivion archives.
Normal difficulty on runtime 57dabe282ce1.

## Sundercliff Watch

C1 from b301/PeryiteSpellBreakerCold f4f990fe95a6.
The prior shrine course used diagnostic travel. All new
movement here used player controls. Out of combat after
character generation, c077 advanced 000ed9 to stage 10
and revealed the 00206b marker with flags 1 at 01:16:19.
Selected the quest in the notice. RazorOpeningIsolated
efe2a35546b4 matched disk and live. See
`c077/razorOpeningPlayable.png` and
`razor-opening-isolated.review`.

Restarted in c078 with the same plugin. The opening
journal and reveal flag survived (`razor-opening-cold.review`).
Dropped the
spare Goblin Shaman Staff using the inventory. The
inherited carry weight dropped from 325/320 to 315/320.
Followed the installed terrain path grid northeast
from Peryite's Shrine, passing Lost Boy Cavern.

c078 discovered Sundercliff Watch at 01:34:16.
The final approach used the official plugin's terrain
path grid overrides. Used the ordinary jump and forward
inputs to cross the last step, then Space on 00206a
at 01:35:48. The entry volume 004afa advanced the
quest to 15. Dismissed the journal and saved inside
000ce6 with 181 HP.

RazorWatchEntry 6fb9d92b7a21 and fresh c082
RazorWatchCold 828332fd893c matched their live
snapshots. Both retained stages 10 and 15, the two
journal entries and the discovered map marker (flags
3). See `razor-watch-cold.review`,
`c078/razorWatchInside.png` and `c082/razorWatchCold.png`.
C1 passed in isolation. C2 starts from RazorWatchCold
and covers the steward's door and the approach to the
village.

## Steward's door

C2 on c086 from RazorWatchCold. Used the earned Jone's
Shadow power at 01:46:35. Walked past the first Drothmeri
soldier at full health. RazorWatchShadowed 45a58aaf2642
is outside the door. Two earlier combat attempts ended
in player deaths while steering stalled. This route used
ordinary movement and magic at normal difficulty.

Opened the Abandoned Knapsack 00156e with Space at
01:47:22. Took the Small Diary 001582 and read all
six pages. The original OnAdd event opened the reader
and set stage 17 at 01:47:44. RazorStewardDiary b0440a0f3b6b
keeps the same diary script owner 0051 and door locals
DoOnce 0 and Button -1. Other items stayed in the pack.

Space on 001568 brought up the steward's question.
Selected Chimer. The authored script animated the door
at 01:49:03. Crossed to x4617.9 with 181 HP.
RazorStewardPassed 2c44536c4d89 kept one diary,
stage 17 and DoOnce 1 and Button 1. See
`c086/razorKnapsackContents.png`,
`c086/razorDiaryLast.png`,
`c086/razorStewardChallenge.png` and
`c086/razorStewardBeyond.png`.

Fresh c088 RazorStewardCold 81e480f28095 matched the
live state at the same position. The open door animation,
script locals, original diary instance and all three
journal entries persisted, with the marker still discovered.
See `razor-steward-passed.review` and
`razor-steward-cold.review`. C2 steward's door passed.
Continue from this save to the next Watch exit and
the village. The prisoner and later branches remain open.

## Village entry

C2 from c088/RazorStewardCold. The normal-difficulty
attempt beyond the door ended in a player death. A
separate follow-up c090 kept ordinary input and used
difficulty -50 to verify the route and world state.
The earned Volendrung defeated the steward 005fac
at 01:56:07 and soldier 000d9d at 01:56:50. Followed
the Watch path grid to 000e0b and used Space at
01:59:40 to enter Sundercliff Village 000ec4.

RazorVillageEntry 43f8297768f4 and fresh c092
RazorVillageCold f4869e67db4b matched live with
148.1 HP, stage 17, one diary and both deaths. The
cold client was back at normal difficulty. See
`razor-village-cold.review` and
`c090/razorVillageEntered.png`. The descent and load
door passed. Normal combat through the Watch remains
unverified. Continue from c092 to the Village jail.

## Morag Tong release

C2 from c092/RazorVillageCold, normal difficulty.
Waited 24 hours at the Village entrance and restored
181 HP. Cast Jone's Shadow again and followed the Village
path grid to the jail. Space on 001a1a entered 001a1b
at 02:05:02. RazorVillageJail 5b9a87f93bb2 is the save
before opening the cage.

The average lock on 001a88 started with seven picks.
Set its three tumblers with ordinary mouse input at
Security 7 and kept all seven picks. At 02:07:12 the
cage opened, the quest recorded MoragTongCellStatus 1
and assassin 001aae selected package 00252e targeting
commander 001a08. RazorMoragReleased c52c415c8134 kept
stage 17 and the open cage. The assassin used the jail
exit and the upper Village door 00157a into the Commune.

RazorMoragDeparted 4ce492a031c3 and fresh c093
RazorMoragCold 9d764bbed7a1 retained the open cage,
release flag and the assassin's active package in the
Commune. See `razor-morag-cold.review`,
`c092/razorPrisonLock.png` and `c092/process.log`.
The release and departure passed. The commander
encounter continues from RazorMoragCold.

## Commander and first Bezoar

C2 from c093/RazorMoragCold at normal difficulty.
Followed on foot and used Space on Commune door 00157a.
After a normal 24-hour wait, the assassin used quarters
door 0019ed while offscreen. The player followed on
foot along the upper route and used the same door.

RazorCommanderHouse 273b14861f1f is inside before
the outcome. The Morag Tong assassin 001aae killed the
commander 001a08 in their native melee encounter at
07:51:59 UTC−06:00. The player stayed at 181 HP and
did not attack. The original quest script set
MoragTongKillStatus to 1. Walked upstairs and used
Space on Enchanted Bezoar 001a15. The OnAdd script
advanced stage 40 and created one inventory instance.

c094/RazorCommanderBezoar a5a208024730 and fresh
c096/RazorCommanderBezoarCold 34323b7dd341 matched
their live snapshots. Both retained the commander’s
death and killer, the release and kill flags, and the
same Bezoar script owner 0052. See
`razor-commander-cold.review`, `c094/process.log`,
`c094.ai.jsonl`, and `c094/RazorBezoarFocusLower.png`.

Two follow-through issues were reproduced cold. The
assassin remained in the Act phase of 00252e targeting
the dead commander instead of selecting the authored
post-kill package 002533. The quest’s Bezoar01taken
marker flag stayed 0 after the inventory OnAdd event.
Stage 40 and the item acquisition still persisted. Keep
the original and cold saves for both reproducers.
Next C2 from the cold save is the Forgemaster’s Bezoar.

### Assassin after the kill

2b862e3854 releases an active Find visit when the
specific target's native life state is Dead. This works
in resident and low process and preserves the distinction
between interruption and a completed visit. All 66
`OblivionAiTest` cases passed in `dead-find-target-02`.
The first fixture run dropped the seeker's saved actor
values during restore. The corrected fixture preserves them.

Cold-loaded the original commander save in c101 on
runtime 26640d7637f4. The old package interrupted and
the assassin selected authored travel 002533 immediately.
`c101/RazorAssassinPostKill` fa98d7723da1 and
`razor-assassin-package.review` retain the new package,
assassination, and Bezoar. The travel then exhausted its
route retries between Commander's Quarters 0019af and
the Waterfront destination cell 006504. See c101.ai.jsonl
for the source and destination pathgrids. Reaching the
Waterfront remains open.

### Bezoar quest-marker flag

The implicit GetInCell in the Bezoar OnAdd script now
queries the cell of the inventory holder. This lets the
authored location check set the flag after the item
has moved into inventory. All 12 `OblivionItemScriptTransfer`
tests passed in `inventory-getincell-01`.

On runtime da96f8a89746, c103 loaded the original
pre-pickup Commander’s Quarters save. Repeated the
upstairs route and used Space to take the placed
Bezoar. Stage 40, one Bezoar and Bezoar01taken 1
persisted in c103/RazorCommanderBezoarMarker
ab6fe66babd9 and fresh c104/RazorCommanderBezoarMarkerCold
21ef4f9f73f7. Both matched live and disk, including the
same inventory script owner. See
`razor-bezoar-marker-cold.review` and
`c103/RazorBezoarMarkerFocus.png`. The earlier saves
with the flag unset are retained as reproductions.

## Forgemaster and second Bezoar

The original route into the lower Forge passed through the
Mines. c096 crossed the upper Forge and entered the Mines
through 0033b9 at normal difficulty. Normal attempts reached
the upper Mines passage in c105 and encountered pursuing
actors and a constricted approach to exit 0032bd. After those
attempts, c108 resumed from the earned upper passage at
difficulty −50. Ordinary movement, a jump and the original
exits reached the Forgemaster Tent through door 000efd.
Keep `c108/RazorForgeTentEntry` as the bounded pre-pickup save.

Fresh c109 restored normal difficulty. Space on the second
placed Enchanted Bezoar 005674 ran OnAdd 0013ba, set the
Forgemaster quest-marker local and advanced the quest to 50.
`c109/RazorTwoBezoars` 55c1eab95a05 and fresh
`c110/RazorTwoBezoarsCold` 46b39a72cfef matched independent
save decodes. Both held two Bezoars with the same script
owners 0052 and 0053. The first marker stayed 0 because
this branch used the earlier stage-40 pickup. The first
marker fix has its own cold evidence in c104 above.
Both saves and decodes are recorded in
`razor-two-bezoars-cold.review`. All evidence is under the
same campaign work directory.

An ordinary 24-hour wait in the tent restored health from
22.83 to 181. Keep `c110/RazorTentRested` 118a0ee95bbee.
c110 returned to the lower Forge at normal difficulty and
used Space on Pull Rope 002693. Its script activated Rock Wall
002694 from the intended side and both played their forward
animations. Pursuers killed the player during the first
attempt to cross the opening. The cause of the movement
stall at the wall remains unisolated. The next bounded check
is crossing the shortcut to the Village and using both
pedestals at the lower Commune gate.

## Opening the Bezoar gate

After its rope opened the Rock Wall, c112 cleared three
pursuers at difficulty −50 using ordinary combat. The player
walked through the opening and used door 003437 back to the
Village. Keep `c112/RazorForgeShortcut` 1628336c2259.
The normal-difficulty c115 reload was overwhelmed while
attempting to wait. c116 continued at −50, reached lower
Commune door 00157b and saved `RazorLowerCommune`
f654066d0bc5 with both Bezoars. Its first pedestal activation
consumed one item. An archer killed the player before the
second activation in both c116 and the direct c117 retry.

On a separate diagnostic branch c120 added six Strong
Potions of Healing and two Strong Potions of Invisibility
from the installed master. The player drank three healing
potions through the inventory before continuing at −50.
The two Bezoars were carried from the earned stage-50 save.
Space on pedestals 00202c and 002534 consumed both items,
ran scripts 002522 and 002540 and advanced the quest to 60.
The original quest script disabled marker 002524 and all
four linked barriers. Ordinary activation of 002545 entered
the Excavated Ruin 000ecc.

`c120/RazorBezoarGateOpened` a40be56722b2,
`c120/RazorExcavatedRuin` c5f39f26c7d1 and fresh
`c122/RazorExcavatedRuinCold` d18dfff34e50 matched their
independent save decodes. The cold run restored normal
difficulty. All three saves held stage 60, zero Bezoars,
both placed flags and the gate's completion flag, with
all five references disabled. See
`razor-bezoar-gate-cold.review` and
`c120/RazorGateOpenedJournal.png`. Next C2 is the crossing
to Varsa Baalim and the route to the Nefarivigum.

## Varsa Baalim and the Nefarivigum

At normal difficulty c122 rested in the Excavated Ruin, then
walked its original passages to 002fdb. Space entered Varsa
Baalim and the quest advanced to 70. Varsa's native combat
log recorded 0064eb killing 0064ed before the player joined
the fight. The player crossed the plaza using Jone's Shadow,
then went through Cava Beldameld via 002f2e and 003ae4.
`c122/RazorVarsaUpperBeldameld` 2167d0cd9952 kept that branch.

The player descended the rock ledge on foot to the lower
passage, then crossed Cava Marspanga through 002fe6 and
003ae2. The fights in the two caves did not block passage.
The player drank one remaining healing potion from the
diagnostic supplies and went down the final spiral to door
002feb. Space entered the Nefarivigum 000ed0, with 166.35
health on arrival. The entire city crossing ran at normal
difficulty.

`c122/RazorVarsaBaalim` 9fc2fb2a5f4a,
`c122/RazorNefarivigumEntry` 9b3ec2a11aeb and fresh
`c127/RazorNefarivigumEntryCold` e3cbf4c5cfa6 matched
independent save decodes. All retained stage 70, the city
entry flag and the open Bezoar gate. See
`razor-varsa-cold.review` and `c122/RazorVarsaJournal.png`.
Continue with Drothan, the champion choices and the Razor.

## Drothan and the field journal

The normal-difficulty c127 run defeated Frathen Drothan
(00218f) with the Ebony Warhammer. The native death callback
identified the player as the killer and Drothan's original
script advanced the quest to 80. The player then took
Drothan's Key (0014fc) from his body through the loot menu.
Reading the placed field journal (001aeb) with Space ran
its original script (001b3a) and advanced the quest to 90.

The live observations matched independent save decodes for
`c127/RazorBeforeDrothan` eb08eae9eb18 (70),
`c127/RazorDrothanDefeated` d51620ef7135 (80) and
`c127/RazorBeforeChampionChoice` 8ff6425301a1 (90, key
count 1). The stage 90 save preserves the choice between
forcing the gate and consuming the Champion's heart.
See `c127/RazorDrothanFightResult.png`, `c127/RazorJournalCloser.png`
and `c127/RazorStage90Prompt.png`.

## The Champion's heart

At normal difficulty c129 spoke to the Champion at his altar
and took the Beating Heart (001af2) through the container
opened by his script. The original ingredient effect (001af6)
consumed the heart, roused the Champion, removed his collision
cage, added four Infamy and contracted Porphyric Hemophilia.
The engine deferred the poison and Prion Disease. Keep
`c129/RazorHeartDeferralRepro` 5bfb2897cfbe for that failure
and `c129/RazorChampionHeartOwned` 3ca6289376ae before use.

AddSpell now uses the existing timed self-magic path for an
explicit NPC or creature recipient. Scripted Drain Attribute
diseases use the player's existing passive-effect ownership,
disease count and removal path. Nine focused engine tests
passed in `razor-scripted-self-effects-02/verification.json`.
The first run passed eight and exposed missing effect-name
metadata in the synthetic removal fixture. The replay used
runtime 09d2694cddf3, built from the same engine source.

A fresh c131 process used the retained heart with ordinary
inventory input. At stage 90, `c131/RazorHeartEffectsActive`
88825cbaa594 saved 8.30 seconds of the Champion's poison,
the player's two 20-point attribute drains, Porphyric
Hemophilia and four Infamy. The poison killed the Champion.
His original death script opened the gate. Walking past
the gate triggered the award, which selected 005fbc from the
original leveled list and completed stage 100. Keep
`c131/RazorRecovered` 9c4805ba2c19 and
`c131/RazorInForgottenTunnels` after the original exit into
the tunnel. See `razor-heart-recovery.review`,
`c131/failure003.png` (the completion notice interrupted
the walking command), and `c131/RazorWeaponOwned.png`.

The first normal-difficulty force-gate attempt in c127
roused the Champion and refused to open the gate with
Strength at or below 90. The fight remained unfinished.
Use the stage 90 choice save for a better-equipped attempt
or for the high-Strength gate outcome.

## Forgotten Tunnels and the combined award

c131 took the original door 0032f5, opened the unlocked
rear gate 005093 with Space, and swam to door 00346a.
`c131/RazorOutsideSundercliff` 28d7a7939863 retained one
Razor and both diseases outside on the Niben shore. Its
independent save decode matched live state.

The combined c132 run loaded `c131/RazorHeartEffectsActive`
in a fresh process with all 11 official files. The poison
source, recipient, elapsed time and both player diseases
matched at load. The poison then killed the Champion and
the original gate opened. The completion notice matched
the isolated run. `c132/RazorRecoveredCombined` 30e93b421064
has the same Razor variant 005fbc, charge 8,000, item script
owner, stage 100 journal, five disabled references, death
attribution and disease ownership as `c131/RazorRecovered`.
See `razor-combined-cold.review`,
`c132/RazorCombinedAwardNotice.png` and
`c131/RazorNibenShoreLoaded.png`.

## Forcing the gate

On a separate copy of `c127/RazorBeforeChampionChoice`,
c134 received one ordinary and one strong official Strength
potion as diagnostic supplies. Drinking both through the
inventory raised the displayed carrying capacity from
320 to 495. The original gate's Yes choice animated it
open. Crossing the altar awarded a Razor at stage 100
with the Champion alive, no disease from the heart and no
Infamy change. The gate script set both of its choice flags.

`c134/RazorForcedGateRecovered` b8fd56819fd7 and fresh
`c136/RazorForcedGateRecoveredCold` de0482331f57 retain
the same charged Razor and living Champion. See
`razor-forced-gate.review` and `c134/RazorStrongGateResult.png`.
The low-Strength approach followed by defeating the
Champion in combat remains unverified.

## Using the Razor

The existing melee resolver rejected the Razor's scripted
weapon effect paired with equipment damage. Mixed native
strikes now run their original scripts and use the shared
equipment wear path on an accepted contact. The equipped
Razor variant's original record specifies ten points of
armor damage for five seconds. The current implementation
applies the 50-point total on the strike. Timing and the
script effect's separate visual remain open.

The normal-difficulty c138 run hit the original Champion
with the equipped Razor. One charged strike reduced his
armor 03e9b3 from 750 to 700, spent 84 charge from 8,000
and dispatched the original banishing script 001ab2.
The random kill did not occur on that hit. The new charge
and armor condition matched independent save decodes in
`c138/RazorMixedStrikeSaved` f7116d063850 and fresh
`c139/RazorMixedStrikeCold` bcbcd7000e5d. Keep
`c136/RazorChampionStrikeReady` 58abc4909958 for replay.
See `razor-mixed-strike-cold.review` and `c138/process.log`.
Two focused engine tests passed in
`razor-mixed-strike-01/verification.json`. Runtime
090b7e1f14bf was built in the same check.
