# Unattended campaign checks

Use a fresh CTest exit status for unattended acceptance. The local
development journals below link verified saves across invocations. They
record failed attempts from each contributing progress file. Older runs
without progress files have no retry history.

| Course | Chapters | Saves | Runs | Failed attempts | Journal |
| --- | ---: | ---: | ---: | ---: | --- |
| Brotherhood through weekly reset | 139 | 182 | 1 | 5 | `build/evidence/campaigns/brotherhood-journal-20/index.html` |
| Main quest through wearing Imperial Dragon Armor | 160 | 223 | 22 | 39 | `build/evidence/campaigns/main-journal-69/index.html` |
| Fighters Guild through The Unfortunate Shopkeeper | 17 | 21 | 1 | 1 | `build/evidence/campaigns/fighters-journal-9/index.html` |

The Brotherhood passed in one unattended CTest invocation. The main
quest reached its ending in linked runs and still needs a single
passing invocation. Fighters Guild passed
the first two Anvil contracts. See [CTest integration](#ctest-integration)
for the unattended commands. The Python gate passed 995 tests at
3024fd842d in `build/evidence/campaigns/dark-auto-python63`.

The earlier 64-run main journal rebuilt byte for byte in `main-journal-68`
after changing the writer to embed one image at a time. Peak RSS fell
from 1,170,852 to 108,984 KiB on the same 64 inputs. Both HTML and JSON
matched. The Python gate passed 930 tests at 7e17d619a8 in
`dark-auto-python54` before this change.

Main CTest 82 verified 49 chapters. Six attempts to leave Jauffre
in the west wing stopped at the weapons rack. Returning through the
Great Hall verified Orders and Runestone on both saves in 819 and 820.
Run 820 continued to Hestra. Neither replay needed a retry.

Main CTest 81 stopped on the plaza check after 17 chapters. All six
attackers were dead, but Savlian was unconscious for the third time.
The saved log reproduced the pending recovery check. Run 818 verified
Cleared and the chapel on attempt one without a knockdown. All 341
focused tests passed. The broad Python gate in dark-auto-python66
reported 20 fixture errors and three HUD and input failures outside
the campaign tests (1,031 tests total).

Main CTest 80 automatically replayed Defense to recover Amulet. A
diagnostic screenshot timeout then masked the retryable approach
timeout in Drain. Run 817 injected both failures on the first attempt
using a private wrapper. Both were logged, the retry reason was the
original movement error, and Drain verified on attempt two from the
same Sponsor save. Engine errors still cancel retries.

Main CTest 79 verified 49 chapters. Jauffre’s Spies topic shifted
below Mehrunes Dagon. Runs 813 and 814 reached Steffan, whose list
also wrapped Cloud Ruler Temple. Using the layout revealed by the
first reply, runs 815 and 816 verified Orders and Runestone on attempt
one from both BookDelivered saves.

Main CTest 78 passed the reception but Baurus stalled near the wheel
at (4337, 3643) on both Sluice saves. Passing him on either side
alone failed. After waiting he reached the exit with the intervening
gate closed. In 810 Bendu opened it but died to a fourth mudcrab.
Runs 811 and 812 cleared that crab before the bend and verified
Works with Baurus on the first attempt from both Sluice saves.

Run 804 then missed the gate exchange three times. Waiting one
in-game hour outside once stage 35 starts gave Jauffre time to take
his post. Runs 805 and 806 verified stage 36 before 40 and the full
Reception save on attempt one from two separate arrivals.

Main CTest 77 stopped at TempleArrival. Jauffre had reached the
door edge when the map opened, leaving him inside the priory.
Run 804 waited for both door transitions and verified TempleArrival
with both companions on the first attempt.

Main CTest 76 failed verification after 24 chapters. Cyrus was at
his post but the gate timeout skipped stage 36. A pause on the
approach failed in 799 and 800. Run 801 reached the closed gate.
Standing back one waypoint and waiting for the greeting itself
verified Reception on attempt one in 802 and attempt three in 803.
Both kept the full stage history check.

Run 798 clicked inside the narrower Take icon on the illustrated
book. It verified Jeelius’s release, the take event for 01E746 and
the Xarxes save without a retry. This used the isolated runtime69
build, before the later replacement of the reading window.

Main CTest 75 passed all cipher conversations and stopped after 42
chapters. Probe 795 read Silver Dagger as Silwer Daaacr. Runs 796
and 797 recognized the weapon and verified Recovered from both Altar
saves on attempt one. Run 797 then stalled taking the Xarxes.

Run 793 reached Tar-Meena but selected Mysterium Xarxes where
Mankar Camoran and Mysterium Xarxes wrapped onto two lines. Run 794
recognized reply 022B3D, asked about Mythic Dawn below it and reused
the adjusted row on both return visits. Hint, HintTwo, Cipher and
two 24-hour waits verified without retries.

Main CTest 74 cleared 36 chapters without retries. Both normal and
gold-only OCR returned empty text for World in Elven Gardens. Single
word mode read Warld. Run 793 verified two arrivals at the Arcane
University and exposed a separate topic selection issue.

The same font change affected later loot. Probes 782, 783, 785 and
786 missed Kastav’s key, the Miscarcand key, the Bands and a Sigil Key.
Runs 787, 789 and 790 passed Warden, Chosen Bands and Breaker Key
on attempt one. Run 788 needed a retry. Narrowing the Miscarcand crop
let 791 pass immediately. Probes 781 and 784 missed a guard joining
the fight. Run 792 verified all three guards and Sigillum on attempt one.

Main CTest 73 passed First Edition but could not read the key on
Raven. Probe 778 showed his item tooltips lower in the new font.
Runs 779 and 780 used the second crop on the same frames and verified
the key, fourth volume and quest handoff on both saves without retries.

Main CTest 72 reached First Edition. The new font shifted the wait
slider, so seven clicks advanced 22 hours instead of seven. On both
Scholar saves, runs 776 and 777 used Up to wait eight hours and
verified Sponsor on the first try. Brotherhood run 541 waited 21 hours
and verified Observed and Knife on attempt one with the same runtime.

Main CTest 71 stopped at the Elven Gardens after 26 chapters.
Probe 774 showed the new font clipped long district names. Reading
both row baselines and comparing the visible 30-character prefix for
long Imperial City names let run 775 verify Inn through Scholar with
no retries. The engine still has to confirm each full destination.

Main CTest 68 stopped when a concurrent link replaced the shared
executable. For long runs use a dedicated build or freeze a matching
openmw, resources, openmw.cfg and defaults.bin together. Local CTest
69 lacked the configuration files. CTest 70 used the complete copy
under `ctest/runtime69` (reports ebde92a596, built during local UI
work) and exposed clipping of World in the new font. Run 772 also
read Weynon Priory as Weunon Priori. Run 773 with a wider button crop
and aligned y corrections verified Delivered and Camp on attempt one.

Main CTest 67 passed Gutted Mine and stopped after 104 chapters.
Probe 765 found skeleton archer 165BE4 still engaged after the climb.
Runs 766–769 showed that checking only near the top could miss him.
In 770 and 771 Bendu intercepted him on the road from both Sancre
Return saves and verified ArmorAtTemple and MiscarcandAssigned on
the first attempt.

Main CTest 66 stalled after 66 chapters. The fourth brother stood
between supports in the north alcove. Six dagger attempts stalled
across two Deep saves. Approaching from the south worked in runs
760 and 762 but needed a retry in 762. Runs 763 and 764 took the
north angle and cast three Flares each. Both verified FourthBrother
and Freed on the first attempt.

Main CTest 65 stopped at dawn after 61 chapters. A Mythic Dawn
acolyte (022E44) pursued Bendu to the shrine and killed him six
times across the two arrival saves. Run 758 defended before speaking
with Mels and verified ShrineDawn and Accepted without retries.

Main CTest 64 passed 64 chapters before 09820B stood behind the
timber at (2170, 793) on both mine entry saves. Runs 756 and 757
stepped south of the post and verified PullRope on their first
attempts. Run 757 also verified the lower mine.

Main CTest 63 verified 76 chapters. The first turret attacker drew
Bendu east of a cliff on both bridge saves. Using pathfinding for
the return verified NorthRoad on the first attempt in 754 and 755
from the replacement and archived saves. Run 755 continued through
WestRoad with one retry.

Main CTest 62 verified 104 chapters. Fast travel failed six times
even after replaying Sancre Return. Probe 751 identified two engaged
bandits, 0A7108 and 0A7111, behind Bendu. Walking farther or checking
only at the final bend failed in 752. Run 753 intercepted both near
their camp and verified ArmorAtTemple and MiscarcandAssigned without
retries. The Python gate passed 991 tests at 472a60337f in
`dark-auto-python62`.

Main CTest 61 verified 75 chapters before a scamp patrolled south
of the ridge. Run 749 reached GuardDetail on attempt two by returning
via the crest. Run 750 also used pathfinding on the approach, lost
guards twice and verified GuardDetail on attempt three.

Main CTest 60 stopped after 29 chapters on the final approach to the
Arch-Mage’s Tower. Run 746 skipped the last step but stalled once
activating the door. Taking the west side of the stairs verified
Scholar in 747 and Hint, HintTwo and Cipher in 748 from the CTest 58
Gallery checkpoint, both on attempt one.

Main CTest 59 stopped after 33 chapters. Baurus stayed beside the
wheel for 100 approaches on all three attempts. In run 744 the first
short pass left him blocked. Continuing to the corner and waiting four
seconds on the second attempt verified Works. Run 745 repeated from
Sluice through Works, South and Hall without retries.

Main CTest 58 stopped at West Road after 77 chapters. The detail
lost guards twice and a flanker prevented rest once. Runs 737–741
exposed repeated Harrada impacts and rock walls on both detours.
Run 742 crossed the gap without stopping, checked the bend and rear
guard, and verified WestRoad. Run 743 repeated from NorthRoad and
verified WestRoad, Tower and HallsRamp without retries. Guards can
still take damage during the crossing.

Main CTest 57 passed Gutted Mine and verified 79 chapters. Guard
03A842 defended against the entrance scamp alone. Run 735 caught
missed Dremora defenses before crossing but lost a guard on the
other attempt. In run 736 Bendu killed the entrance scamp first.
All three defended against 0561CF and the guards killed both Dremora.
HallsRamp passed on the first attempt with the original verifier.

Main CTest 56 verified 66 chapters before both surviving brethren
crowded the crates, with the sentry east of the Orc. Run 733 still
swung into wood after turning too early. Run 734 followed the south
aisle to its end and verified FourthBrother, Freed and MineMouth
without retries.

Main CTest 55 verified 100 chapters from Shore, then stopped at the
prison landing three times after defeating 0B12D8. Run 718 reached
CatacombsHall without a fight. Both attempts in 719 detected and
defeated 0B12DA after 0B12D8. The first still stalled on rubble and
the second verified PrisonReturn and CatacombsHall.

Run `main-auto730` reached the outro three times. Ocato was recovering
from unconsciousness and did not greet Bendu before stage 80. Run 731
initiated the conversation when needed, heard the commission and
verified DragonfiresRelit on attempt one.

Run `main-auto717` was pinned by four attackers on the temple steps.
Runs 720–728 tested the approach and inventory controls. Run 729
cleared the steps, used three Weak Potions of Healing and reached the
temple with Martin on the first attempt. Sorcery and Respite remained
in inventory. Both saves verified.
Run `main-auto715` lost Martin three times on the way to the Temple
of the One. Twice 04A7BC reached him after the first sweep. In 716
Bendu checked the southern approach before turning west, killed 04A7BC
and verified MartinsLastHope on attempt two. The Python gate passed
961 tests at ea6a2e19a9 before this change in `dark-auto-python57`.

Run `main-auto707` left Martin alive in the Palace District when Bendu
crossed. Runs 708–713 exposed stalled approaches and lethal flank
attacks. Run 714 used a second approach around the melee, intercepted
the southern patrol and rested by the gate. It confirmed Martin in
ICTempleMQ1601 before saving and passed on attempt three. The fight
remains sensitive to timing.

Run `main-auto705` left Bendu at (5, 838), on Martin’s ritual marker
at (0, 824). Martin could not finish his package in three attempts.
Run `main-auto706` stepped aside and passed the spell, portal and
Savage Garden checks on attempt one.

Run `main-auto703` closed the Great Gate but Martin was still fighting
when approached with the stone. Run `main-auto704` waited 55 seconds
for Martin to finish, spoke again and passed ParadiseAssigned on attempt one.

Run `main-auto701` verified nine chapters through GreatGateNorthGuard
but was pinned on the rampart three times. Run `main-auto702` defended
the climb, opened the latch and passed the siege timer check on attempt one.

Run `main-auto697` verified 15 chapters through CountessAgrees. She stuck
at the pews when Bendu waited inside. In `main-auto699` her exterior
location query stayed at the entrance even after her package reached
the altar. Run `main-auto700` waited outside for that event and verified
her position inside (x=734), the council and deployment on attempt one.

Run `main-auto695` recovered the armor but failed to travel three times.
The diagnostic `mqprobe696` showed archer 165BD0 still engaged after the
melee fight. Attempt three of `main-auto696` defeated the archer as well
as 0A7108, travelled to Cloud Ruler Temple and verified ArmorAtTemple.

Run `main-auto693` verified the Warden and Valdemar but stopped at
the rubble on the prison stairs. Run `main-auto694` checked for nearby
attackers within 240 units after the stall, defeated 0B12DA and passed
through CatacombsHall on attempt one. Other routes keep their old radius.

From WestRoad, `main-auto689` verified 18 chapters through Judgment,
then stuck on the north edge of the opening before Casnar three times.
Run `main-auto692` centered the approach and passed both Casnar and the
return to PrisonEntrance without retries.

Main CTest 54 passed Works without retries but stopped after 49 chapters.
Jauffre returned to the hall while Bendu went outside. Run `main-auto698`
tracked him back through the door, heard his orders and found Steffan
on the first attempt from BookDelivered.

Main CTest 53 stopped after 33 chapters. When the last crab drew Bendu
out of escort range, he ran into a wall trying to rejoin Baurus. From
the same Sluice save, runs `main-auto690` and `main-auto691` each passed
Works on attempt one. In 690 Baurus kept up. In 691 he was still near
the bend at y=1609, so Bendu retraced the passage before following him.

Main CTest 52 stopped after 77 chapters. Nearby attackers killed guards
while Bendu pursued a distant enemy. Run `main-auto688` passed West Road
on attempt one from NorthRoad after prioritizing threats near the patrol.

On December 23, main CTest 47 passed from Shore through SancreEntry in
15,723 seconds. It recovered from one failed attempt each in Workings,
Last Brethren and Turret. The original report in
`build/evidence/campaigns/ctest/campaign-tests/main-2mj5e676` and the
rebuilt journal (`main-journal-55`) agree on all 93 chapters. The main runner was unchanged
during that invocation. The Python gate passed 827 tests at 00760bd1b3 in
`build/evidence/campaigns/dark-auto-python45`.

Chapters 94–160 continued from SancreEntry with matching hashes across
every save transition. Chapters 94–106 freed all four Blades, recovered
the armor and opened Miscarcand. Chapters 107–117 crossed the West Weald,
opened the ruin, claimed the stone, defeated the King and escaped via the
secret walls. Chapters 109–116 used difficulty −100. The delivery used 0.
The journal combines CTest 47 and these jobs under build/evidence/campaigns.

```sh
main-auto{366,367,368,370,373,375,376,378,379,380,382,384,387}
main-auto{388,390,391,394,395,396,399,600,603,606}
main-auto{607,608,609,611,613,615,616,617,621}
main-auto{624,628,629,630,631,635,636,637,640}
main-auto{642,643,644,646,648,652,656}
main-auto{659,660,663,664,665,667,668}
main-auto{672,675,679,681,682,684,686,687}
```

Run 606 passed without retries after two dialogue corrections during
development in run 605. Martin accepted the Great Welkynd Stone, awarded
two fame and sent the player to the Countess. The broad Python gate
passed 861 tests at d7ea739f98 in `dark-auto-python48`.

Chapters 118–119 (`main-auto607` and `main-auto608`) passed on their first
attempts. Martin placed the stone once. The object and quest flag survived
reload without another callback. The player waited nine hours outside
Castle Bruma and entered the Great Hall. Chapter 120 (`main-auto609`)
verified the audience with Countess Carvain and her agreement at stage 20
on the first attempt. Chapter 121 in `main-auto611`
passed after moving the waiting position out of the Countess’s path on
attempt three. She reached the altar and the save placed all four council
members in the chapel. Chapter 122 in `main-auto613`
verified the order to deploy, all nine citizen moves and a single helmet
grant on its first attempt. The direct chapel exit in run 614
led down the stairs to a locked door. Chapter 123 (`main-auto615`)
retraced the upper aisle and verified deployment through reload and outside
the city on the first try. Chapter 124 (`main-auto616`)
verified the reunion at stage 40, Martin’s five lines in order and stage 44.
Two attempts timed out tracking Martin. The third stopped tracking after
five seconds and verified all three checkpoints. Chapter 125 (`main-auto617`, difficulty −100)
reloaded SpeechFinished without a repeat. It verified all three first-wave
spawn markers, templates and scripts and both survivors on the first try.
Chapter 126 (`main-auto619`, difficulty −100) verified all three identities
on reload, gates two and three, both survivors and the Great Gate assignment
on attempt one. Run 618 stalled chasing a Dremora. The driver now breaks
off long pursuits and checks another group. Replaying from GreatGateOpen in run 620 lost Martin before portal entry.
The runner now detects companion death while the defeat dialog is open.
Run 621 replayed the siege from DefendingMartin, entered the portal
without reloading between combat and entry, then reloaded InsideGreatGate
and reached GreatGateGuardTower. Both chapters passed on attempt one
at −100. The timer advanced across the reload and approach. The journal
uses this longer siege chapter in place of run 619. Chapter 128
(`main-auto624`) rode the Corpse Masher and crossed the upper platform
on attempt one. Runs 622 and 623 showed that navigation toward the high
door from below misses the spiral ramp. The timer advanced at both
checkpoints. The east road in run 626 led to a lethal lava crossing in
run 627. Chapters 129–131 (`main-auto628` and `main-auto629`) took the
high bridge west, descended the opposite tower and crossed the Smoke
and Scorch via the opening in the cave floor. All three passed on attempt
one. Chapter 132 (`main-auto630`) rode the north tower lift, climbed
the spiral and activated switch 00b516 on the first try. Reinspection
verified the switch and latch 09c233. Chapter 133 (`main-auto631`)
descended the spiral and crossed the bridge into World Breaker on the
first try. Chapter 134 (`main-auto635`) waited for input readiness, cast
Heal Minor Wounds three times, defeated the Keeper and took only the
Sigil Key on attempt one. Runs 632–634 exposed loading and tooltip
timing issues. The replay verifies player credit and both inventories.
Chapter 135 (`main-auto636`) climbed the Vaults on attempt one. Both
teleports and the inner door animation verified. Chapter 136
(`main-auto637`) climbed from the balcony to the Great Sigil Stone on
attempt one with 743 seconds elapsed. Chapter 137 restored the climb’s
difficulty (−100) through the stone pickup after two defenders killed
the player in run 638 at 0. Runs 639 and 640 each passed on the first
try. Run 640 photographed the release before the wreck obscured the
view. Both saves verified, including stage 45, one stone, a stopped
timer, the return to Bruma and all four collapses. Chapter 138 in
`main-auto642` reloaded the victory and delivered the stone on attempt
one. Martin survived, fame advanced from 13 to 15 and Paradise started.
Run 641 mixed two verifier revisions and failed until rechecked. Use
ParadiseAssigned in run 642 for the return. Chapter 139 in `main-auto643`
travelled straight from the battlefield to Cloud Ruler Temple and verified
the assignment, fame and Great Hall on attempt one. Continue from
ParadiseAtCloudRulerTemple. Chapter 140 (`main-auto644`) waited ten
hours for Martin. Both dialogue responses and stage 15 verified on
attempt one with both stones still in place. Chapter 141 passed twice in
`main-auto645` and `main-auto646`. The second replay waited for the garden
to render. Martin’s cast, statue identity and gear, both stones, the portal
and the arrival verified. Run 647 reached the hill before Kathutet’s
cell loaded. Chapter 142 (`main-auto648`, −50) verified the hill and
continued to GardenBridgeRoad, where the live Kathutet and absence
of the bands verified on attempt one. Chapter 143 (`main-auto649`, −50)
followed the greeting through the question about Mankar and chose battle.
The player won the duel on attempt one. The bands remain on Kathutet
in KathutetDefeated. Runs 650–651 lost the player to nearby Daedra.
Run 652 replayed the duel at −100 to preserve health, then stalled behind
the front pair of attackers. Run 653 fought the front pair first but the
wrist-lock message blocked saving. Chapter 144 in `main-auto654` from
the run 652 duel verified all three kills in the log, one transfer and
unchanged script identity on equip. Run 655 found the rock face stopped
the player outside the Flooded Grotto use radius. Run 656 used the
activation key at the door and passed the extended chapter on attempt
one. The same process looted and equipped the bands, crossed the Flooded
Grotto and verified the live equipment check, the door message and
stage 50. Chapter 145 (`main-auto659`) reloaded the admission and
verified the full dialogue and stage 56 on the first attempt. Run 658
lost the player to a Clannfear. Run 659 defended on the lower path at
−100. Chapter 146 (`main-auto660`) passed on attempt one. It verified
all eight turns of the inspection, the occupied cage descending below
−450 and the player standing on the raised floor at stage 67. Chapter 147 (`main-auto663`, −100) verified the
raised cage on reload, stage 68 resurrection, removal of the bands and
Eldamil joining at stage 72. Run 662 exposed a blocked bend and the
OnUnequip warning from 03c802. The message incorrectly says the bands
are locked after removal. The driver acknowledges it when visible and
checks the inventory independently. Chapter 148 (`main-auto664`, −100)
reached the terrace on attempt two after shifting two points south at
the upper bend. Only 3.91 health remained. The player has no Amulet
and Mankar is in 01fb1e without fixture edits. Chapter 149 (`main-auto665`)
rested for an hour, recovered to 126 health and accepted Ruma’s
invitation. Palace entry with Mankar present and no Amulet passed on
attempt one. Chapter 150 (`main-auto667`) reached Mankar and verified
the eleven responses and stages 78–80 on the first attempt. Run 666
exposed a route name collision with Bruma Castle. Route names now have
a uniqueness test. Chapter 151 (`main-auto668`, −100) passed on
attempt one. The palace collapsed after Mankar died. The player returned
with the Amulet and handed it to Martin, who equipped it. Chapter 152 (`main-auto669`) verified
Martin following through the door, the Palace map journey, Ocato’s
audience, all seven subtitles, the crime reset and both attacks. Two
attempts without GUI subtitles waited through combat and lost Martin
or the player. Attempt three enabled subtitles in the chapter profile
and passed. Chapter 153 (`main-auto670`, −100) passed on attempt one.
Both attackers died and the save recorded stages 25 and 26 with Martin
alive in the same district as the player. Run 671
failed the street battle with Martin at 6.17 of 62 health on arrival.
Run 672 repeated both chapters on attempt one after an hour of rest
at Cloud Ruler Temple. Martin arrived at full health. Chapter 154
(`main-auto673`, −100) stayed within 700 units when choosing enemies,
lost Martin to 04a37c once and reached the Temple District with him
on the second attempt. With 25 health remaining, Martin fell three times
in run 674. Run 675 checked the southern patrol again, rested for
an hour and reached the Temple District on retry with Martin at full
health. Its pursuit of a distant enemy timed out. Chapter 155
(`main-auto676`, −100) checked for nearby attackers instead and reached
stage 35 on retry. The player heard Martin’s plan and chose Follow me.
Runs 677–679 found that the enemy group could pin the player
on reload. Run 679 checked for nearby enemies on the approach, spoke
to Martin and passed Last Hope on attempt one. Run 680 cleared the
summoners after the conversation but lost the player to Dagon. Chapter
156 (`main-auto681`, −100) put away the dagger, rested during the lull
and reached TempleOfTheOne with Martin at stage 40 on attempt one.
The alternative healing branch for a blocked wait has unit coverage.
Chapter 157 (`main-auto682`) verified the farewell, battle animation
groups, ending movie, completed journal, surviving avatar and armor
commission. On attempt one Ocato exhausted his route while the journal
advanced without the commission. Attempt two met him on the way in and
turned the camera toward Dagon during the battle. Chapter 158 (`main-auto684`)
verified the deadline, two rumor overrides and three retired guards on
reload. The smiths finished the heavy armor on day 36 after 336 hours.
Runs 683 and 684 both passed on attempt one. The second stepped back
for a view of the ruined temple. Chapter 159
(`main-auto686`) passed on the first attempt. Run 685 hit the wall
beside the prison gate. Two intermediate points led past the wall.
The player collected all five heavy pieces and finished the journal
at stage 30. Chapter 160
(`main-auto687`) verified all five pieces after a cold restart, equipped
each from its tooltip and verified the five worn slots on attempt one. The Python gate passed
926 tests before the camera and approach changes (`dark-auto-python53`).
On the discarded east route the Blood Fountain animation played at
00c6cc but 09d83c logged `deferred command=cast` and health stayed
at 65.37. The western crossing does not depend on the fountain.
The Python gate passed 892 tests at 208c452f9c in `dark-auto-python50`.

Main CTest 51 stopped after 66 chapters. Both enemies stood by the
crates in Gutted Mine. The nearer Orc blocked the path to the sentry
on three attempts. Run 657 from the same Deep save fought the Orc first
and verified FourthBrother and Freed without a retry.

Main CTest 48 failed after 32 chapters at the sewer wheel. With combat
defense enabled, `main-auto397` verified Sluice and Works while Baurus
cleared the room. In `main-auto398` the player defeated 08319d and Baurus
operated the wheel. Both replays passed on their first attempt.
Main CTest 49 lost the player three times on the slope to the Blood Feast.
`main-auto604` used the same active defense as the Miscarcand gallery
and verified Feast and Landing on the first try.
Main CTest 50 passed those chapters but stopped after 20 chapters when
OutsideChapel saved before Martin came through the door. Run `main-auto612`
replayed from SiegeWon and verified OutsideChapel, CityExit and Return
without a retry by waiting for Martin’s passage through each door.

The main course needs a single invocation from Shore
through ChampionOfCyrodiil. For older failed jobs with
`RESTORE-LIVE.txt`, extract the local snapshot archive before rerunning
live-state comparisons.

## Fighters Guild

This course starts from the Warrior’s Shore save at difficulty −100.
Run `fighters-auto1` passed enrollment in Anvil on attempt one, and
`fighters-journal-1` matched the original HTML. Fighters CTest 1
passed the same chapter in 114.45 seconds using the existing game build
and a separate CTest configuration in `build/evidence/campaigns/ctest-guilds`.
Run `fighters-auto2` accepted the contract and reached ArvenasRats on
attempt three. Two waypoints led around the stairs. Both public cell
flags and the complete stage 10 and 20 journal survived the handoff.
Run `fighters-auto3` passed on attempt one. The stage 30 and 40 saves
credit Bendu with the cellar lion and no pet kills. Arvena requested Pinarus.
Run `fighters-auto6` passed Pinarus on attempt one after runs 4 and 5
exposed blocked doors and a shorter topic list. HuntAccepted preserved
stage 50, escort package 036632 in phase 2 and script variable 1.
Run `fighters-auto9` passed the dock gate on attempt one. Runs 7 and 8
showed why the return route must clear the open upstairs door and check
Pinarus’s position before following him out of town.
Run `fighters-auto10` followed Pinarus from the docks on attempt one.
His escort completed and the scripted greeting selected hunt package
036633 with variable 3. HuntStarted is the sixth chapter’s final save.
Fighters CTest 2 stopped at Arvena’s locked door. Run `fighters-auto11`
showed she took 12 seconds after entering to unlock it. Run `fighters-auto12`
waited for her door policy and passed from the same save on attempt one.
The Python gate at 2d1118995f passed 942 tests (`dark-auto-python55`).
Fighters CTest 3 passed all six chapters through HuntStarted with zero
retries in 1044.94 seconds. `fighters-journal-4` matched the HTML from
`ctest-guilds/campaign-tests/fighters-j8r3x_uf`. Run `fighters-auto13`
continued to stage 55 on attempt three after handling the victory greeting
that pauses combat. The saved kills credit Bendu and Pinarus with the pride.
Run `fighters-auto14` reached AnotherLion at stage 60 on attempt three
after opening both upstairs doors to report the hunt to Arvena.
Runs `fighters-auto15` and `fighters-auto16` both passed stage 65 on
attempt one. The second replay exercised the shared cellar route after
refactoring. Both kills belong to Bendu, with no pet kills credited to him.
Run `fighters-auto17` reached QuillLead on attempt one. Arvena’s dialogue
advanced stage 70 and the save contains five carried portions and no drops.
The garden watch passed in `fighters-auto20` on attempt three and
`fighters-auto21` on attempt one. Moving behind Quill-Weave along the
wall let her complete the drop with Bendu watching. Stage 80 retained
four portions and placed one at the lookout in both saves.
Run `fighters-auto22` confronted Quill-Weave, heard her confession and
asked about the lions on attempt one. The stage 90 save retains the drop.
Fighters CTest 4 passed from Shore through RatsPaid without a retry in
1746.45 seconds. All 13 chapters and 16 saves are in `fighters-journal-6`
with byte-identical HTML to `ctest-guilds/campaign-tests/fighters-we67c8x4`.
The Python gate passed 954 tests at bb2dfa44da in `dark-auto-python56`.

Run `fighters-auto23` passed the report to Arvena on attempt one.
It verified the complete 12-stage journal, both public overrides cleared,
100 gold, one Fame, one Speechcraft and the new shopkeeper quest running
at stage zero. `fighters-journal-5` links 13 chapters and 16 saves from
CTest 3 and `fighters-auto{13,14,16,17,21,22,23}`. This covers the first
contract only.
Runs 24–27 missed Azzan while he was working upstairs or changing
rooms. Run 28 reached him at noon after two stalls below the office
door. The third attempt followed the dining hall stairs, verified
Apprentice rank and opened the shop at stage 10. `fighters-journal-7`
links CTest 4 and this extension for 14 chapters and 17 saves.
Run 29 stalled at the guild stairs. Run 30 followed the stairs down,
crossed the dock gate, heard Norbert’s Break-ins briefing and verified
stage 20 with all three burglars enabled on the first attempt.
Run 31 timed out waiting for a first hit. Probe 32 showed all three
burglars inside with aggression 100 but no active combat. Run 33
checked the shop location and aggression before drawing the dagger.
All three death scripts fired, stage 30 was reached and the bounty
stayed at zero. Norbert survived and reached the Flowing Bowl.
Run 34 expected the wrong exterior cell at the back door. Run 35
crossed AnvilTownCenter to the Flowing Bowl and verified stage 100,
100 more gold, one extra point of Fame, restored shop access and zero
bounty on attempt one. `fighters-journal-8` covers all 17 chapters and
21 saves through ShopPaid across five runs. Next is The Desolate Mine.
Fighters CTest 5 passed the rat contract but stopped against the
training targets on all three walks to the dining hall. Run 36 reversed
the return path through the aisle and verified ShopContract on the
first attempt from the same RatsPaid save.
Fighters CTest 6 found Pinarus in the upstairs doorway three times.
Run 37 walked around him. Run 38 spoke to him at the door instead
and verified both HuntAccepted and DockGate on the first attempt.
Fighters CTest 7 tried to wait during the descent into the garden.
The second attempt landed in time. Run 40 stalled on the wall once,
then waited on solid ground and verified the single venison drop at
stage 80 with a one-second pause after the vault.
CTest 7 from aec9a17462 finished all 17 chapters through ShopPaid
in 2164 seconds with that one automatic retry. Its original evidence
is in `ctest-guilds/campaign-tests/fighters-cb8_m28s` under the work
volume campaign directory. Rebuilding as `fighters-journal-9` preserved
all 17 screenshots and results, adding the run name and adjusting the
relative path to the same retry evidence in JSON.

## CTest integration

For limited scratch space set `OPENMW_CAMPAIGN_COMPRESS_LIVE=1` in the
CTest environment or pass `--compress-live` to a course script. With
this option the runner gzips each verified chapter’s live JSON snapshots
and compares the decompressed bytes before removing the plain copy.
It leaves failed attempts, saves, reports and event hashes untouched.
The verifier reads either format and hashes the original bytes.
For separate inspection use `gzip -dc live-1-2.json.gz` in the chapter
directory. Run `fighters-auto39` passed ShopPaid and its offline
recheck with 12,722,452 bytes of snapshots down from 132,154,016.

On a provisioned Linux build with testing and Oblivion enabled, configure
the private saves for the courses to register. Omit a seed to leave that test unregistered
in a new build. Clear a previously configured path with an empty value.
The main quest covers the shore through Light the Dragonfires, the two-week commission and wearing the complete reward.

```sh
cmake -S . -B build -DBUILD_TESTING=ON \
    -DOPENMW_BROTHERHOOD_SEED="$PWD/build/db-dec17/Start.omwsave" \
    -DOPENMW_MAIN_QUEST_SEED="$PWD/build/mq-dec16/escort01/user/saves/Bendu_Olo/Shore.omwsave"
ctest --test-dir build -L oblivion-campaign --no-tests=error --output-on-failure
```

For the partial Fighters Guild course, set `OPENMW_FIGHTERS_GUILD_SEED`
to the same Shore save. It has its own profile, saves and journal. Run
`ctest --test-dir build -R '^oblivion-fighters-guild$' --no-tests=error -V`
or use `python3 scripts/run_fighters_guild.py --output build/fighters-001 --retries 2`.
Use `--campaign fighters` to rebuild its report.

Use `-R '^oblivion-dark-brotherhood$'` or `-R '^oblivion-main-quest$'`
for one test. Set `OPENMW_CAMPAIGN_DATA` for a different game directory
or `OPENMW_CAMPAIGN_PYTHON` for the Python interpreter with Pillow. CTest
runs campaigns serially with two retries per chapter and a 24-hour limit
per campaign. Collect `build/campaign-tests/` as a private artifact. Each
run creates a separate directory and prints its path.

The December 19 CTest smoke run in `build/campaign-ctest-check` used
the existing engine and resources. The five main quest chapters passed
in 516 seconds. Registration checks covered neither seed, one seed and
both seeds. All 701 Python tests passed before the CTest changes in
`build/dark-auto-python18`.

## Unattended test job

Run on a worker with the private seed, game data and dependencies below.
Use a new output directory for each job. The process exits zero after
all selected chapters and the final report pass. No interactive input
or model connection is needed.

```sh
python3 scripts/run_dark_brotherhood.py --output build/db-job-001 --retries 2
```

All campaign scripts default to zero retries. With `--retries 2`, a
player death, an unavailable interaction or a timed-out action gets up
to two more attempts in a fresh game from the same hash-checked input.
The runner checks for deaths between actions, including while closing a
menu. Replaying the failed `main-auto650` log now reports player death
208 instead of a timeout waiting for BandsOfTheChosen.
Each failed attempt moves to `failed/CHAPTER/NUMBER`. Engine crashes,
mismatched evidence, quest failures and the wall time limit stop the job.
The wall time limit defaults to 1800 seconds per game process except for
Castle Hill training, which allows 4500 seconds. An explicit
`--chapter-timeout` overrides both. Allow several hours for the full job.

For unattended recovery, set `OPENMW_CAMPAIGN_REWINDS=4` in the CTest
environment or pass `--rewinds 4` directly. The default is zero. After
exhausting action retries the runner can replay the preceding chapter
and try again from its new verified save. The budget applies across the
run and each stalled chapter can trigger this only once. It cannot go
back before the selected start. Each replay gets the normal retry
budget. Crashes and verification errors remain fatal.

The failure record identifies the replayed chapter, the original input
hash and the archived directory under `failed/CHAPTER/NUMBER/superseded`.
Archived event logs retain their original absolute paths. Use the relative
save path in that directory’s `verified.json` to inspect the old save.
Only the final contiguous chain contributes checkpoints to the journal.
In `fighters-auto41`, a simulated obstruction on the coastal trail
triggered a replay from HuntAccepted. The new DockGate hash differed,
HuntStarted verified, and `fighters-journal-10` reproduced both chapters
and resolved the failed and superseded evidence.

Read `progress.json` for the current chapter, completed chapters and
retry history. Archive the entire output directory even on failure.
`results.json` records success or failure and the retries. A successful
run with retries is distinguishable from a clean first-attempt pass.
Run 281 exercised recovery with an injected interruption in a private
test wrapper. Attempt two completed the clue from the original input.

## Dark Brotherhood from Bruma through the weekly reset

Brotherhood CTest 54 at 05281e8781 passed all 139 chapters from Start
through NextWeek in 29,941.76 seconds. It verified 182 saves and
recorded five failed attempts. Boarding and Silencer each retried once.
After three stalls at Matthias the runner replayed Gifts automatically
and passed Matthias on the fourth attempt. The journal rebuilt from
`ctest/campaign-tests/brotherhood-iazmkpvp` matched the original HTML
byte for byte. JSON matched after resolving the evidence paths and
checking the run name. See `ctest-dark-54.log` under the campaign root.

Brotherhood CTest 53 replayed Guest and Neville successfully and
verified 81 chapters. Eugal Belette attacked at the Great Oak on both
Kin saves. Run 540 confirmed a direct hit before countering him, then
verified travel to Cloud Ruler Temple and Mountain on attempt one.

Brotherhood CTest 52 verified 49 chapters and automatically replayed
Primo after three failed cellar approaches. The new save also put
Bendu at the west foot of the stairs. Runs 538 and 539 walked around
the stairwell and verified NelsAlone and Released from the replacement
and archived Primo saves respectively, both on attempt one.

Brotherhood CTest 51 reached Neville after 48 chapters. Nels stuck
on the stairs twice and the direct approach to Primo climbed into
the living quarters doorway. Run 536 gave Nels three hours but Primo
went to bed. Run 537 waited an hour, added a second after a stall,
and approached Primo from below. Both private encounters and Released
verified without retries.

Brotherhood CTest 50 cleared Shadowhunt and verified 61 chapters.
Gogron kept landing blows after the first sneak attack while Bendu
tried to close to 82 units. Run 535 countered the blows, verified
all three training room deaths and both quarters deaths without a
retry, including reloading the third training room save.

Brotherhood CTest 49 verified 29 chapters before three stalls on the
way to Ocheeva (office turn, foyer and door). Runs 532 and 533
verified Shadowhunt and Medicine with a clear corridor. Run 534 used
`office-test.py` to inject a timeout at the last turn from the foyer.
The game walked the four-step detour and verified both saves on the
first attempt. The other two stalls did not recur.

Brotherhood CTest 48 passed Atraena and verified 44 chapters. With
Serpiginous Dementia (-10 Personality), Charm alone left Matilde
at greeting 02797F. Run 531 replayed from Doorman. Bendu confessed
his assignment and Matilde laughed (0275C6). Guest, Alliance and
Matilde verified on attempt one. Resume from Doorman or earlier
for an old Guest save with the same problem.

Brotherhood CTest 47 verified 26 chapters. The fixed nine-hour wait
ended before Atraena’s lobby package 04DE87 and all three attempts
ran into the staircase. Run 530 read hour 5, waited ten hours to
15:00 and verified Atraena on its first attempt.

Brotherhood CTest 46 passed the crossing on its first attempt and
verified 51 chapters. The pond inventory scan missed the Rose. Run
528 captured the tooltip grid and verified Pond. Reading the short
title separately selected slot (239, 476) on those images. Run 529
verified Shadowhunt and the Rose equipped on the first attempt.
An exhausted weapon scan now uses the configured retry budget.

Brotherhood CTest 45 stopped after 14 chapters when multiple attackers
blocked the first ascent. Run 527 paused before stepping onto the stairs,
fought 06BC12 on the landing and 06BC14 on the ascent, and verified
Dungeon without a retry.

Brotherhood CTest 44 reached Orders after 56 chapters but tried the
well route after using the house door. Run 526 detected door 030444,
retraced the house route and verified EastGate on the first attempt.

Brotherhood CTest 43 verified 63 chapters. Telaendril was still asleep
at 21:00 after all three waits and the bed stopped the last step.
Run 523 reached dinner from 18:00. Run 524 started at 19:00 and the
bed blocked the third strike. The retry again started at 18:00.
Run 525 waited from 19:00 until 22:00 instead, observed dinner package
026F56 and verified Purified0250fc on the first attempt.

Run `dark-auto514` left Alval at the inn when his dinner started.
Leaving directly from Fredas let him reach Leyawiin. In 516 Cingor
hit Bendu en route and blocked travel. Run 518 defended with the dagger,
retried after getting stuck north of the cathedral, caught Alval at
the West Gate and verified Stump and Cold. Runs 519 and 520 passed
Alval there on attempt one. Probe 521 separately walked the alternate
street route from the house to the cathedral and stopped by design.
A kill at the cathedral remains unverified.

Run `dark-auto511` completed 22 chapters through Justice. Bandit 18A572
followed Bendu to the bridge. Run 512 defeated her but attempted to
sheathe mid-swing. Run `dark-auto513` waited for the swing to finish
and reached the Flooded Mine from Justice on attempt one.

Run `dark-auto509` continued from the river through Sands but stopped
when a third mudcrab blocked travel outside Leafrot Cave. Run `dark-auto510`
checked 06DE55 among the nearby pursuers and passed Oak and Kin on
attempt one.

CTest 42 stopped after 71 chapters. A pursuer kept the camp unsafe for
the overnight wait on all three attempts. Run `dark-auto508` saw the same
rest flags (12) and crossed after dark on attempt one. Required waits
elsewhere still need the game to confirm their full duration.

The default command plays 139 chapters from before recruitment through
Listener, the first payment and the next weekly reset. Stop at
`--through listener` for the end of Honor Thy Mother or `--through stipend`
to include payment and a repeat refusal. The last chapter uses seven
24-hour waits. The December 23 journal links 182 verified saves from
multiple invocations. An uninterrupted replay of all 139 chapters remains unverified.
CTest 11 reached 61 chapters with one retry, then missed Gogron on
all three attempts when he left for dinner at 18:00. Run 428 started
from that 17:35 checkpoint, waited for the next training session and
verified all three training room kills on its first attempt.
CTest 17 stopped after nine chapters at the sanctuary wall on all
three attempts. Run 446 took the training room corridor from the
landing to the Black Door and reached Baenlin’s cellar without retries.
CTest 28 stopped after Orders. From west of the pillar the first step
back toward the desk blocked all three attempts. Run 471 walked directly
to the passage from that side and verified Hotel on the first attempt.
CTest 23 reached Mandate then stalled at a Dark Guardian in the
office corridor. Run 454 tried the east side twice, then passed on
the west and cleared the training room. Run 455 repeated the west
detour from the same checkpoint on its first attempt.
CTest 15 passed 61 chapters without retries before arriving while
M’raaj-Dar was still asleep. Run 443 waited for his training shift and
verified the next five kills. Run 444 repeated the wait and verified
all six remaining kills through Vigil without retries.
Run 428 continued through both brothers, then the full-day wait
skipped Telaendril’s stay before her next trip. Runs 429–432 missed her
in transit. Runs 433 and 434 verified the seventh kill on her return
by waiting for a meal. Run 433 rechecked her floor after entering.
Both reached the corridor instead of the earlier bedside position.
Both then walked into the wall on their way out. Run 435 followed
the corridor straight to the stairs, cleared both sanctuary exits and
reached Fort Farragut before catching on the approach to the tree.
Run 435 retried successfully. Run 436 jumped the shelf and verified
Silencer and RedEyes without retries from the other corridor save.
Run 435 completed all 75 chapters from Vigil to NextWeek, retrying
Silencer, Sisters and Caelia once each. Journal 15 links Brotherhood
CTest 11 with 428, 433 and 435. All 182 saves link across those four
invocations with 15 failed attempts recorded. A fresh uninterrupted
CTest pass remains outstanding.
Run 275 exposed a shared trapdoor route name. Run 277 replayed Bruma
through Rufio and the password after separating the two routes.
Run 278 cleared 30 chapters in one invocation. Run 280 resumed Shadowhunt
and verified the clue and potion before the merchant’s breakfast shift.
Run 282 stopped after three attempts on drain because Vicente had met
Bendu by the upstairs door. Runs 283 and 284 rechecked the route from both
the upstairs and downstairs starts through the sewer checkpoint.
Runs 307 and 308 verified the Purification from a save with Telaendril
asleep. The runner waits outside until her meal and returns to the quarters.
Run 309 reached Shadowmere by jumping the rock south of Fort Farragut
after all three walking attempts in 308 stalled there.
Run 311 resumed the Dovesi save from 301. When Neville was downstairs,
walking down to trigger his conversation with Nels passed both private
encounter checks.
Run 312 verified the camp after adding a waypoint on the rock where
pathfinding turned downhill on all three attempts in 309.
Run 298 verified 49 chapters from Bruma before the upstairs route to
the cellar stalled. Runs 313 and 314 verified Nels alone and release
from the manor starting upstairs and downstairs respectively.
Run 396 stopped three times beside a member standing between the pillar
and the stairs. Run 403 took the northern side from the same Practice
save and verified both brothers on the first attempt.
Run 315 verified both brothers after detouring around the wall when
the first fight ended near the stairs.
Run 316 crossed the river from the same camp after three failures in
312. Surface swimming uses direct steps to avoid routing back to land.
Run 322 verified the final Purification kill from 315 after a weekend
departure. The runner checks the active door and can wait up to three
extra days for Telaendril to return.
Run 325 verified the kill after Telaendril had already left town on load.
The runner checks her saved location and follows her on the correct
floor when she returns.
Run 327 reached Lucien from the quarters via the abandoned house after
the passage to the well repeatedly blocked the player in 325.
Run 323 stopped after accepting the Baenlin contract in the quarters.
Runs 328 and 329 verified the cellar route from the quarters and from
the training room with the shared sanctuary exit.
Run 331 opened the hollow rock on the first attempt from the save that
missed it three times in 327. The runner lets the camera settle first.
In run 330 the map reader missed the east gate. The same Rufio save
reached the east gate in 332 and the west gate in the separate
`build/map-west-01` probe. Its captured label read “Gast Gate”.
Run 331 stalled at the same crest three times. Run 334 passed the crest
and saved Camp with an intermediate waypoint. Its outer process exited
143, so the chapter verifier was run separately and passed both saves.
In 316 leaving the inn at 10 a.m. blocked travel three times. Probe
335 captured the enemies nearby warning, 336 waited eight seconds and
337 tried leaving the square. Runs 338 and 339 left at 1 a.m. and
verified Well and Vows from the Caelia saves of 316 and 230.
J’Ghasta greeted Bendu before the first training room player update
in 340. Run 341 took the Training checkpoint at the trapdoor,
handled the immediate greeting and verified the duel.
Run 333 stalled at the second sewer crossing three times. In 343
Bendu waited on the wider ledge and struck the two pursuing creatures
from farther away. The same Tunnels input passed through LastSewer.
CTest 14 fell off the last sewer stairs three times fighting two
pursuers. Runs 441 and 442 waited on the landing and dispatched the
first there. Both cleared the second on the stairs and entered the
dungeon from LastSewer without retries.
CTest 25 stalled on the same stairs with a rat blocking the way
without attacking. Jumping failed twice in run 466. Checking for the
living rat within 165 units cleared the stairs on the next attempt.
Run 468 verified the earlier CTest 24 crossing without engaging it.
Run 342 found Shaleez blocking the approach three times. Run 345
checked her location before advancing to the campfire and passed from
the same Mine save.
Brotherhood CTest 01 reached the inn but travel was denied on all
three attempts. Probe 347 captured the enemies nearby warning and 349
confirmed a Green Road bandit in pursuit. Run 351 fought the bandit
and passed through Welcomed from the same Password checkpoint.
Run 383 verified the hotel interviews through Voices without retries.
Run 421 failed three times leaving Fort Redman. Probe 423 found a
pursuing bandit still in range at the end of the retreat. Run 424
handled two mudcrabs and the late bandit and verified Fredas on the
first attempt.
Run 373 reached the coffin but could not travel after three tries.
Probes 384 and 385 found the bandit still pursuing after both fish died.
386 defeated both fish, continued south beyond Fisherman’s Rock, travelled
to Bruma and verified Fredas at the inn on the first attempt.
Run 346 could not travel from Fort Redman in three attempts. Probe 352
found a pursuing slaughterfish. Runs 353 and 354 walked farther south
before travelling. Run 354 activated the door of Olav’s within reach
and saved at the inn on the first attempt. Both runs accepted a stale
travel package a day late. Run 355 used the pre-wait autosave calendar,
waited six more days, found Alval at Olav’s and verified the kill at
Leyawiin’s West Gate. The new date check accepts 242 and rejects 353.
Run 391 reached the statue at 19:53. Hans joined the fight and prevented
Lucien’s greeting in three attempts. Probe 399 confirmed the engagement.
Runs 400 and 401 left Nornal around 13:00 from different Dry saves.
Both verified Ungolim, the unchanged bounty and Lucien’s handoff on
the first attempt, reaching the statue at 22:55 and 23:21.
Run 424 reached the statue while Ungolim was shooting from the next
cell. In 426 he crossed back before the save. Run 427 moved closer
and waited for him to be clearly inside the plaza. Lady and Lead both
passed without retries from the same Dry checkpoint. Run 427 finished
all 14 remaining chapters on the first attempt through NextWeek. Journal
14 follows CTest 5 through Skingrad and resumes at Guest in run 393.
It includes 19 failed attempts from the contributing runs.
Run 387 found Alval already inside his house. Runs 388 and 389 exposed
the blocked approach and a sheathing attempt during the last swing.
390 followed the aisle to dinner, struck from a crouch and sheathed at
the door. The reload, stump and next contract passed without retries.
Run 456 found Alval upstairs after his sleep package ended. Run 457
reached the locked bedroom, then verified the contract and return to
the street after adding the manual one-pin unlock.
Its Stump reload found Cingor pursuing from outside the house. Two
travel attempts failed. Defending against the saved attacker cleared
the way to the Market District and verified Stump and Cold.
Run 491 stopped after ten chapters when a scamp kept attacking at
Gnoll Mountain. Run 492 cleared the active pursuer before sheathing
and verified Southbound without a retry.
Run 489 stalled at Fort Redman after the mudcrab hit during the
water crossing. Run 490 interrupted the walk, fought it, resumed the
crossing and verified Fredas on the first attempt.
CTest 34 approached Primo from across the table after 48 chapters.
Run 494 stayed on the near side for his seat and verified Primo and
Nels on the first attempt.
CTest 33 reached 104 chapters but could not approach Shaleez beyond
the campfire. Run 487 followed the north side around the support and
verified the kill. Run 488 returned to Blankenmarch. Both passed
on the first attempt.
Run 419 reached Flooded Mine but died after trying to wait before a
pursuer caught up. The first hit came 15 seconds after arrival. Its
retry passed. Run 420 watched for up to 35 seconds and verified Mine
on its first attempt.
Run 417 passed 14 chapters but saved just inside Three Sisters Inn at
y = −496, five units outside the checkpoint tolerance. Run 419 took a
step inside after travelling from the same Andreas save and verified
Sisters without a retry.
CTest 24 reached 97 verified chapters before a second mudcrab blocked
travel from the Drunken Dragon. All three attempts of run 461 cleared
that attacker and the two scamps. Two stalled in Leyawiin before the
third verified Sisters.
The failure screenshots showed the inn sign obstructing the approach.
Run 462 stayed west of the sign and verified Sisters without a retry.
Run 476 verified 34 chapters after Well. Arquen killed Bellamont in
two failed attempts. Run 477 passed but the draw command arrived while
controls were disabled. Run 478 confirmed the drawn weapon after Arquen
joined, then verified player credit and Defeat on the first attempt.
CTest 32 could not travel from the pond after 54 chapters. Cingor
attacked after the Rose was spent. Run 486 switched to the Silver
Dagger, defended, restored Shadowhunt without the spent arrow and
verified Desk on the first attempt.
CTest 31 stopped after 42 chapters when the Dark Guardian occupied
the arch to the well. Runs 480–483 showed that changing waypoints
was insufficient. Run 484 detected the Guardian and used the Black
Door. Run 485 took the clear well passage. Both verified Doorman on
the first attempt.
CTest 30 stopped after 99 chapters when a patron blocked the inn exit
on all three attempts. Runs 474 and 475 skirted him on the east from
two Caelia saves. Both fought Cingor and verified Well and Vows without
a retry.
Run 463 verified Caelia but Cingor’s pursuit survived the overnight
stay. Run 464 checked the saved engagement outside the inn and verified
the Skingrad well and Vows without retries.
Runs 413 and 414 could not keep pace with Perennia after receiving the
gift list. Run 417 waited for her to reach the garden, then verified both
saves from the same Farm checkpoint. Run 418 repeated the check with
the earlier Farm save. Neither needed a retry.
CTest 29 stopped at the other Leafrot archer after 80 chapters. Run 472
cleared 0462c1 but twice pursued a mudcrab back toward the river. With
a range check the third attempt verified Oak and Kin. Run 473 repeated
the check from 455 and still fought the nearby mudcrab on the first try.
Run 455 verified 20 chapters from Mandate but could not travel outside
Leafrot on three attempts. A different mudcrab, 06de54, was pursuing
the player. Run 456 cleared it and verified Oak and Kin on the first try.
Run 405 stopped at Leafrot after 17 verified chapters. Probe 410 showed
a skeleton archer inside and a pursuing mudcrab outside. In 411 Bendu
tried to sheathe mid-swing. Run 413 cleared both before travelling, then
verified Oak and Kin on the first attempt. Run 412 verified both saves
without either pursuer. All 752 Python tests passed before this change
in `build/dark-auto-python27`.
Brotherhood CTest 10 reached the first contract but two residents
blocked the same stop in the hall on three attempts. Removing that
intermediate stop let Bendu walk past them and reach the ship. Run
425 verified Stowaway from the same Contract save on the first try.
Brotherhood CTest 9 later reached 48 chapters and failed three times
when Primo stood at the western landing. Run 422 approached him on
that side of the railing and descended the stairs directly. Primo,
NelsAlone and Released passed without retries.
CTest 21 missed Primo behind the pillar by the cellar door on all
three attempts. Run 452 took the stairs directly to the cellar side
and passed Primo, Nels and the exit without retries.
CTest 27 stopped three times at the dining table when Primo stood at
the far seats. Run 470 went around the table in both directions and
verified Primo and Nels through Released without retries.
CTest 18 stopped after 49 chapters on the floor above the cellar
door. Runs 447 and 448 skirted the foot of the stairs from both
sides of the ground floor and verified NelsAlone and Released on
the first attempt.
Brotherhood CTest 9 cleared 30 chapters before two attempts stalled
beside the seated reader. The third loaded the revised path along
the eastern side of the room and verified Hint and Invisibility. This
is development evidence because the route changed during the run.
Brotherhood CTest 8 cleared 15 chapters before a guard blocked the same
prison corridor three times. In run 408 staying on one side also failed.
Crossing from wall to wall on the landing led past him without striking
back and verified Cells and Dreth. Run 409 repeated the passage from the
same Dungeon save without a retry.
CTest 36 stalled three times against the east wall. From its Dungeon save,
`build/evidence/campaigns/dark-auto497` encountered the guard, backed
up and passed on the west. Cells and Dreth verified without a restart.
CTest 37 stalled three times heading directly to the Black Door from
(2131, 2120). `build/evidence/campaigns/dark-auto498` used the training
landing route from that Baenlin save and verified Cellar on the first try.
CTest 38 stalled three times at the earlier prison bend. From its Dungeon
save, `dark-auto500` drew the guard back, crossed behind him and verified
Cells and Dreth without a restart. Simply changing sides failed in run 499.
CTest 39 crossed the prison on its first try. Two attempts at Dreth
stopped just outside his 300-unit greeting radius. The third passed.
From the same Cells save, `dark-auto501` aimed farther inside the radius.
Dreth interrupted step 46 and the driver canceled the pending step.
The conversation, kill, guard survival and escape verified on the first try.
CTest 39 stopped after 54 chapters. A duty change locked the Legion
office door on all three approaches. In `dark-auto502` sneaking from
the courtyard stalled twice. On attempt three the revised route cleared
the steps before sneaking. Manual picks opened 02c415 and 08696e,
and the Desk save passed the stage and inventory checks.
CTest 42 passed Escort on attempt three after zombies 03660e and
03660d blocked consecutive turns on the previous attempts. Run 506
defeated 03660e but tried to put away the dagger mid-swing. Run 507
checked the weapon stance, defeated 03660d when trapped and put away
the dagger in the chapel. Safe passed on the first attempt.
CTest 41 completed 26 chapters before Ulen attacked on all three
Atraena attempts. Combat blocked the hotel wait. Run 505 missed with
the dagger across the counter, then stepped into the open lobby after
the first hit on retry. The player defended against Ulen, waited both
intervals and obtained Atraena’s clue with zero bounty.
CTest 40 stopped after 14 chapters on the sewer stairs. Probe 503
recorded a 15-point Strength penalty, leaving 200 capacity for 220.35
weight. Run 504 dropped spare greaves and boots through the inventory
and reached Dungeon on attempt one with the same penalty and 193.35
weight. Clue skips the greaves when they were already discarded.
CTest 19 failed to travel three times with a pirate already in combat
on reload. Run 449 checked the saved engagement, defended after the
first hit and reached the Black Band without a retry.
Brotherhood CTest 7 failed to travel after Escape. Probe 404 found the
dock pirate engaged. In 406 the first mate joined her. Attempt two
defended against both and verified the Black Band. Run 407 verified the
same handoff from the earlier Escape save without attacking anyone.
Brotherhood CTest 6 failed at the same occupied turn on all three exits
from the sanctuary. After moving west earlier, runs 397 and 398 verified
Stowaway on the first attempt from the Contract saves of CTests 6 and 5.
Brotherhood CTest 5 passed 44 chapters before Matilde’s 19:00 dinner
interrupted her basement trip. Waiting afterward failed in 392. Run 393
resumed at Doorman, entered at 17:00 and verified the private alliance
and Matilde’s death on the first attempt. For old late Guest saves,
resume one chapter earlier at `skingrad`.
Run 344 climbed past Matilde three times. Run 356 crossed the landing
before approaching the table, retraced the route and verified Alliance
and Matilde from the same Guest checkpoint on the first attempt.
Run 356 could not start Neville’s conversation from across the balcony.
Runs 357–361 found that triggering it at the south end or during his
early morning meal could strand him. Run 362 waited until the next
evening and verified the conversation and both Neville checkpoints.
CTest 02 reached Following but all three crypt attempts ended
overencumbered. The input weighed 249.35 against 250 capacity. Runs
364 and 365 dropped two spare weapons through inventory, defeated the
zombie and verified Safe at the Grey Mare. Run 365 used the expanded
tooltip area only when the original crop missed an item.
Run 394 verified Neville and Primo, then approached Nels from across
the shelves three times. Run 395 stayed on the stair side when Nels
was directly ahead and verified solitude and release on the first try.
Run 362 defeated Nels but could not leave his end of the cellar by
walking through the shelves. Run 366 followed the north aisle back
from his position and verified Released on the first attempt.
Run 355 missed the keeper while he was heading to worship. Run 367
set out at 19 but could not cross the burning beacon. Run 368 took the
shorter route around the gallery, obtained the key and returned to the door.
In 366 Cingor attacked on the way to the pond. Run 369 waited for
the final dagger swing to finish before sheathing, verified zero bounty
at Pond and landed the Rose on Phillida. Swim and Felled both passed.
CTest 26 reached Pond with Cingor attacking during equipment selection.
Run 469 defended with the dagger after reload, restored Shadowhunt and
the Rose, verified the arrow impact and passed Signet without retries.
Run 369 timed out on the first uphill turn after Foothills three times.
Run 370 walked east around the rocks before turning uphill and verified
Summit on the first attempt from that save.
The pursuer from the bank followed Bendu into the valley in 370. After
three timeouts, 373 fought off the pursuer, skirted the rock and verified
Valley from the same Summit save on the first attempt.
Run 373 needed all three attempts to leave the Waterfront. Moving the
first deep-water waypoint closer let 380 swim south and collect the
next contract on the first attempt from the same save.
Arquen can retain her equipped torch after the crypt, which
the campaign reports separately. The standalone Listener verifier still
requires it unequipped.

Run from the checkout on a Linux GPU worker with headless gamescope,
Xwayland, xdotool, ImageMagick (import), Pillow and libtesseract with English
data. Use the same Oblivion GOTY install and OpenMW build as below. The
private seed is Bendu's pre-recruitment Bruma Mages Guild basement save
from the December 17 replay. Keep the original observer declarations.
This course uses English UI, 1280×720 and difficulty −100.

```sh
python3 scripts/run_dark_brotherhood.py --output build/db-course-001 \
    --seed build/db-dec17/Start.omwsave
```

On success the runner writes a self-contained `index.html` with screenshots
and a machine-readable `results.json` covering only the chapters selected
for this invocation. Use the process exit status in automation.
The command stops on failure. Use `--through rufio` to stop after Rufio
or `--through stump` to finish A Matter of Honor. Run
`python3 scripts/run_dark_brotherhood.py --help` for every chapter name
in play order. To continue
a verified chapter in a fresh output directory, for example after Rufio,
run the following command.

```sh
python3 scripts/run_dark_brotherhood.py --output build/db-course-002 \
    --resume build/db-course-001/rufio
```

Each chapter loads the previous verified save in a fresh process. Its
`verified.json` links the input and output SHA-256 hashes. Retain the
whole run for provenance. Inspect `display.log`, `process.log`, the
screenshots and `events.jsonl` if a chapter fails. Travel selects a
place by reading the map list and checks the exact destination reported
by the engine. The driver uses movement controls and nearby activation.
It never writes quest stages. The inventory, NPC schedules and location
of an arbitrary alternate character are unlikely to match the route.

On December 18, `build/dark-auto28` passed the entire scripted opening in
one invocation from Bruma through the Black Band in about 30 minutes.
All eight chapter hashes linked. The report generator was run afterward
on those 14 earned saves. It rechecked every checkpoint hash.

Earlier on December 18, `build/dark-auto06` completed the four chapters in about
19 minutes with ten new verified checkpoints. Selena's murder, Lucien's
visits, Rufio's death, the password, Black Door and Ocheeva's rewards
passed. The roadside combat fallback was not exercised in that run.
Resuming that exact Sanctuary save in `build/dark-auto15` dropped the spare
rusty axe, completed Welcome to the Family and started A Watery Grave
at stage 10. The tooltip and dropped item ID must both match.
The next run, `build/dark-auto23`, proceeded unassisted from Bruma through
the escape from the Marie Elena. Vicente's meeting location differed on
the return. After adding a cell check and pathfinding, `build/dark-auto26`
resumed the verified escape, reported the kill and earned the Black Band.
The other escape save reached Vicente in the training room in
`build/dark-auto27`. Both returns passed. All 677 Python tests passed
in `build/dark-auto-python03`.
The stage history includes hiding in the crate and entering the cabin.

The same character continued from 28 in `build/dark-auto29` (offer and
cellar), `build/dark-auto30` (Accidents Happen) and `build/dark-auto32`
(Sufferthorn). The return required handling a third location for Vicente.
Baenlin died by script, Gromm survived and the 50 gold, Sufferthorn,
Slayer promotion, broadsheet and sewer key passed. The prison route continued with the
sewer key in `build/dark-auto34/drain`, the three-pin gate in
`build/dark-auto35/sewers` and the final crossing in
`build/dark-auto36/crossing`. Scheduled for Execution reached stage 20.
The guarded route passed in `build/dark-auto37/prison`. After allowing the
guard conversation to finish, `build/dark-auto38/dreth` verified the
escape, death attribution and surviving guards. `build/dark-auto39/scales`
verified the Scales, attribute changes, gold, infamy and handoff to
The Assassinated Man at stage 10. From that save,
`build/dark-auto40/chorrol`, `build/dark-auto42/witness`, both chapters in
`build/dark-auto43`, `build/dark-auto45/payment` and `build/dark-auto48/orders`
verified the staged death, Hides-His-Heart’s survival, revival, Gray Mare
escort, Cruelty’s Heart, promotion, well key and refusal of vampirism.
Runs 136 (report, sufferthorn, scales) and 137 (payment) rechecked the four
returns using the actual arrival hour. Payment also exercised the longer
route around the wall at the foot of the stairs.
The Lonely Wanderer continued via `build/dark-auto50/talos`, both
hotel interviews in `build/dark-auto52`, `build/dark-auto54/gardens`,
`build/dark-auto57/faelian` and `build/dark-auto58/shadowhunt`.
The private visit, direct kill without a skooma trade, Shadowhunt,
50 gold, one infamy and poison passed. Bad Medicine continued via 60 (Teinaava’s clue), 63 (invisibility purchase),
64 (Anvil) and 65 (highwayman and Fort Sutch Abbey). The combined journal
in `build/brotherhood-journal-2` covers 34 chapters. All 681 Python tests
passed in `build/dark-auto-python10`. The abbey vault and manual lockpick
passed in `build/dark-auto66` with stage 15 and Roderick alive. The tunnels in 67 and mercenary
conversation in 69 passed with all eight responses and no detection.
CTest 13 stalled three times at Teinaava’s chair. Runs 439 and 440
approached from the open side and verified Hint and Invisibility on
the first try from both CTest 13 and CTest 12.
CTest 22 hit the foyer corner three times on the training room route
to the merchant. Run 453 followed the foyer around the corner and
verified the invisibility purchase and arrival in Anvil without retries.
Run 286 found Laenafil at the flooded passage before the conversation.
Run 290 showed that leaving the cell and waiting did not clear her. The
abbey chapter now requests a retry from outside when her patrol blocks
the passage. Run 291 verified entry and passage from the same west save.
Brotherhood CTest 3 reached Sutch after 34 chapters but found Laenafil
in the tunnel three times after waiting a day outside. Runs 371 and 372
entered immediately from that same Sutch save and found her clear of the
tunnel both times. Run 371 also verified Passage and Voices unseen.
CTest 12 found her in the same spot on three immediate entries. Run
437 found her there after 12 hours but clear after 24. Run 438 verified
the automatic retry from the same Sutch save. After the first blocked
entry it waited one day, picked the lock and reached Voices unseen.
CTest 35 found her blocking the passage even after two days. From the
original checkpoint, one blocked entry now adds 24 hours and two or
more add 26 hours. Other failures do not change the schedule. Run 495
verified Voices on the first retry. Probe 496 simulated two prior blocked
entries and verified the 26-hour wait, Passage and Voices in game.
Run 287 independently passed the conversation and grate.
Run 287 later stopped below Matilde after three attempts. Run 292 used
the stairs to meet her on the upper floor and led her downstairs. Run 293
passed from the original ground-floor encounter.
Run 285 became overencumbered twice in the first sewer before recovering
on attempt three. Run 294 discarded the spare Steel Claymore on entry and
verified Tunnels from the same input on attempt one. Older checkpoints
still carrying the sword discard it in the next cell.
Run 393 reached the bedroom at 04:06 after Primo joined Dovesi. Run 394
watched Neville leave as his 03:00 search started and checked all three
other guests at the bedside. Dovesi was alone at 03:16. Both saves
passed on the first attempt from the same Night checkpoint.
Run 292 found Dovesi on the balcony. Run 295 reached her but the solitude
check caught Neville in the living quarters. Runs 296 and 297 passed
DovesiAlone and Dovesi from the balcony and staircase starts respectively
after waiting for Neville’s search when necessary.
Run 294 reached the Motierre assignment. Run 299 cleared the furniture
in Vicente’s quarters and answered Dar-Ma before continuing to the house.
CTest 16 stopped three times when Dar-Ma instead greeted Bendu on
the escape. Run 445 answered her on the south road, resumed the
interrupted step and verified Staged, Flight and Following without retries.
CTest 20 received the greeting on the next day’s chapel walk instead.
Run 450 resumed there and verified Following and Safe. Run 451 verified
Oak and Kin using the same handler. Neither run needed a retry.
Run 296 waited for a conversation that already played in Matilde’s chapter.
Run 300 checked its saved dialogue ID and passed both Neville checkpoints.
The runner still waits for the scene if the input has no such record.
Run 299 caught the office door pushing Bendu against the wall. Run 301
cleared the swing and accepted Ocheeva’s orders. Run 302 passed with the
door already open.
Laenafil spotted Bendu after the conversation in 68 and again in 70.
In 70 he fought back and opened the grate at stage 35. The upper chambers and
direct kill in 71 passed at stage 40 with the medicine still in the cabinet.
The regular route is tested. The unseen bonus route is still manual. The escape to the
abbey passed in 72. The return through the well in 74 earned
50 gold and one infamy without the bonus and opened Whodunit? at stage 10.
`build/brotherhood-journal-3` joins the 42 chapters and checks all 55 saves.
All 682 Python tests passed in `build/dark-auto-python11`.
Fafnir’s greeting and key passed in 78 at stage 15. In 82 the runner equipped all three
pieces of plain clothing and passed Matilde’s stage 20 introduction.
An evening entrance (98) and the private cellar meeting (100) passed.
The runner checks the game clock and sheathes the dagger for Matilde’s
alliance. The second evening in 101 and Dovesi’s private bedroom
encounter in 106 passed. In 108 Neville’s conversation triggered
his trip upstairs. Both private encounter saves passed. In 115 Bendu talked to Nels at dinner,
then found Primo alone. In 116 he followed Nels to the cellar and left
through the front door with all five private encounters verified. The payment, five
Blessing skill increases and Rose of Sithis passed in 117.
The combined journal `build/brotherhood-journal-4` covers 51 chapters and
71 earned saves. Run 122 reached Leyawiin and
verified both Shadowhunt and the Rose equipped. The stakeout in 124 verified all six
armor pieces unequipped, the single Rose hit and stage 20. The finger and correct
Imperial Watch Office Key passed in 125. In 129 the lockpick flag,
finger in the desk and stage 40 passed. Run 130 verified the 550 gold,
infamy, promotion, sealed orders and Fort Farragut marker. Runs 132 and 133 continued via the well and east gate to Fort Farragut with the Silver Dagger.
Runs 139 and 140 verified the two levers, gates, Lucien’s orders, gifts, rank
and target flags. Run 144 verified Ocheeva’s death, attribution,
counter and unchanged infamy. Run 149 verified three more in the training room.
Run 151 verified Teinaava and Vicente in the living quarters. Run 154 verified Telaendril,
player attribution for all seven deaths, stage 20 and the final counter of eight. Run 156 verified the hollow tree return,
infamy, Shadowmere and Hero Hill handoff. Runs 158 and 159 verified Shadowmere’s
location, both sides of the first note transfer, Celedaen’s activation and
the Leafrot map marker. Runs 161 and 164 verified three more trail saves on the way to Leafrot.
Run 169 cleared the ledge and verified the midstream save. Run 174 passed the rat and far bank.
Run 179 verified the final four trail chapters in one invocation. Run 187 verified the entrance and journal, including stage 20 and the book’s
activation script. Run 189 cleared the skeleton and verified entry to Leafrot Hollow.
Run 194 verified the combat outcome after detection. The hourglass
branch was checked against the earlier manual Sands save only. Run 196 verified the return to Chorrol,
Dar-Ma’s greeting, the 500 gold and second orders. Runs 203 and 206 passed the
mountain descent to Applewatch. Run 212 verified Perennia’s gift list, 100 gold
and first credited death. Run 215 picked the private door, reached Matthias by
pathfinding around the chair and escaped to Elven Gardens. Run 216 verified all
three sections of the trail to Muck Valley in one invocation. Run 219 verified
Sibylla and the third credited death after fixing the stagger response seen in
218. Run 220 retraced the cave and reached Five Riders Stables. Run 222 verified
six consecutive chapters from the stables to the Drunken Dragon. Run 223
verified Andreas’s reply, attack and fourth credited death. Run 229 fought off
the mudcrab and two scamps before travelling to the Three Sisters. Run 230 met
Caelia in her room and verified stage 30. Run 231 verified the well reward and
opened Broken Vows. Run 233 passed the training room and J’Ghasta’s defeat after
queuing a stop during forced dialogue. Run 234 verified the Waterfront, swim,
stocked box and 500 gold plus one Infamy at Old Bridge. Run 235 reached the
Flooded Mine at dawn and checked Shaleez’s Water Breathing. Run 236 reached the
campfire through the eastern passage and verified player credit. Run 237
verified the return dive and trail to Fort Redman, the coffin stocking flags,
500 gold, orders and schedule. Run 242 verified Bendu at Olav’s on Fredas with
Alval alive and still travelling. Run 243 found him at the West Gate and
verified the death and stage 20. The earlier doorstep route has manual evidence
only.
Run 458 stalled against Havilstein’s tent three times. Run 459 used
pathfinding after the wolf fight and verified the summit contract on
the first attempt.
Run 245 crossed the Market District exterior cells, collected the stump
reward and opened The Coldest Sleep. Run 248 verified seven chapters from
Wildeye to Gnoll Mountain and one pursuing scamp. Run 249 checked a living
Havilstein and no enabled chest before combat, then credited death, marker and
stocked chest. The standalone verifier now accepts an absent or disabled chest
before the kill. Both cases, premature activation and a missing active chest
were checked against 248 and 249 and in-memory variants. Runs 253 and 254
verified the approach to Nornal after correcting the terrain heights. Runs 255
and 256 reached the waterline, picked the gate and collected the orders in two
dives with no health loss. Run 257 verified the Bravil ambush and intervention
through Following a Lead. Run 260 saved the delivery at the barrel and verified
Enilroth’s testimony and unchanged possessions. Run 261 waited for the
night watch, climbed the tower and verified the key transfer. Run 262 verified
cellar entry. Run 265 defended against the dog and took the diary after
reading all 11 pages. Run 264 had advanced the journal without taking it
and failed inventory validation. Run 266 verified the promotion, robe and
hood at Applewatch. Run 267 checked both equipped pieces, the
midnight agreement and the party in Bravil. Run 268 verified both opening animations,
the party below and entry. Run 270 verified the confession,
both victims, player credit, Arquen and the protected Night Mother.
Run 271 verified the Listener, changed blade and
Whispers handoff. Arquen still had her torch equipped, reported separately.
Wrong gold, reply and strict torch expectations failed as expected.
Run 272 verified a different petition from
the earlier playthrough. In-memory variants rejected missing and ambiguous
assignments. Rechecked 45 and 261 after separating their two
Keeper validations. Run 273 verified the return, 200 gold and
repeat refusal. Run 274 verified day six and the weekly reset without a
second payment. All 692 Python tests passed in `build/dark-auto-python17`.
The linked journal at `build/brotherhood-journal-12/index.html` covers 139 chapters
and 182 saves over multiple invocations.
On replay, 184 passed through Ocheeva. Run 197 cleared the training room after
moving closer to Gogron before striking.
Run 200 cleared the brothers. Runs 208 and 210 verified Telaendril in the
living quarters and after returning downstairs respectively, through Lucien’s reward.
The upper landing seen in 209 has route selection coverage only.
The linked report in `build/brotherhood-journal-6/index.html` covers 65 chapters
and 90 saves across multiple invocations. All 686 Python tests passed through
Mandate in `build/dark-auto-python12`.
A fresh Bruma replay (76) reached the ship but stalled at two pirates in
the doorway. Retreating down the passage when struck passed in 94 and 95
from the boarding saves in 76 and 28 with different first attackers.
Brotherhood CTest 4 reached the prison drain but stopped three times.
Probe 376 saved after combat with 245.35 carried and Strength 45 instead
of 55. Runs 377 and 378 dropped the claymore, iron mace and steel bow
from the same SewerKey save and reached Tunnels carrying 220.35, below
the reduced capacity of 225. Neither replay took the penalty.
Run 379 continued through the escort and payment without retries.
Run 379 then stalled three times trying to fight Ulen across furniture.
Waiting outside in 381 shifted the fight inside the hotel. Run 382 waited
in the open lobby, defeated Ulen there and verified Hotel on the first try.
Run 96 passed all 13 chapters through drain from Bruma, including the ship.
Bendu became overencumbered in the second sewer. Run 120 passed from
the same drain save after dropping the spare steel claymore and
interrupting movement when struck. Bendu reached the last sewer with 82 HP.

## Combining resumed runs

Supply the original seed and each run directory in chronological order.
The report includes only chapters with `verified.json`. Failed attempts
are retained in the original directories. Duplicate chapters, gaps, a
different input hash or an altered checkpoint fail the command. No game
is launched by this reporting step.

```sh
python3 scripts/oblivion_campaign_report.py --output build/combined-001 \
    --seed build/db-dec17/Start.omwsave build/db-course-001 build/db-course-002
```

The December 18 local `build/brotherhood-journal-1/index.html` links 30
chapters and 42 saves from Bruma through the Bad Medicine assignment
across 20 invocations. It includes the initial uninterrupted run and
resumptions from earned checkpoints as the route was extended.

## Main quest from the shore

Use the same worker and the Warrior save earned in the December 16 prison
playthrough. This route starts **after** the tutorial, at difficulty zero. Combat
chapters can override this to −50 or −100. See `difficulty_overrides`
in the runner and the actual level beside each chapter in the journal.
It shares the Brotherhood runner’s display isolation, movement, map reader,
hash checks, resume protocol and HTML generator.

```sh
python3 scripts/run_main_quest.py --output build/main-course-001
```

Run `build/main-auto3` loaded Shore, checked the amulet before meeting
Jauffre, delivered it and verified Find the Heir at 10. Run 4 continued
through the warning at the Kvatch camp. Use `--campaign main` with the
report command to combine these runs. The linked journal is in
`build/main-journal-2`. Run 5 climbed the hill. Run 7 verified both
quests at the barricade and entry into the Kvatch gate. Run 11 crossed the
Deadlands using Minor Heal and reached the Blood Feast. Runs 13 and 14
reached the high bridge and second tower. Runs 15 and 17 verified the
Keeper’s defeat, Menien’s instructions and the key transfer without taking
the remaining loot. Runs 18 and 20 checked the return and the door unlocked
with the key. The linked journal in `build/main-journal-3` covers these
13 chapters. Run 21 climbed the lift and reached the summit. Run 22
followed the ramp to avoid the central drop, defeated both guards and
verified the player within reach of the stone. Run 23 checked a single leveled
reward, fame, the destroyed gate and the return to Kvatch at stage 50.
CTest 35 stalled at the second scamp in the tower. Run 311 followed
the walkway around the obstacle before attacking and verified both
Ramp and Summit without retries.
CTest run 03 reached a surviving Ilend on the first bridge. Run 24
replayed the failing input and verified the return-to-barricade answer,
stage 20, Bridge and Slope. The earlier linked journal had no encounter.
CTest run 04 reached Landing but the game denied the wait on the next
level. Run 32 started at the same Landing and passed HighBridge, Reaper
and KeeperDefeated without waiting on the exposed landing.
Run 25 reloaded the closed gate without a second award and followed
Savlian into the southern plaza at stage 65. Run 29 verified
all six attackers dead, Savlian alive and stage 80. The runner checks for
allied kills before swinging. Run 31 descended the west ramp,
recruited Martin and completed the siege. The linked journal in
`build/main-journal-5` covers 20 chapters and 28 saves. Run 34 followed the chapel stairs and verified Martin’s
escort through both doors and fast travel to Weynon Priory. Run 36
verified Eronor’s warning, Find the Heir complete and Jauffre alive at
stage 20. A hit can interrupt drawing a weapon after dialogue. The
runner checks the actual stance when an attacker survives. Run 37 checked
Jauffre’s report of the theft and both followers arriving with the player
at Cloud Ruler Temple. Run 39
verified the welcome, Martin’s speech and the handoff to The Path of Dawn.
CTest 36 advanced from 35 straight to 40 with Cyrus still away from
his post. Run 312 confirmed the closed gate. Waiting an hour on the
approach when Cyrus is away restored stage 36 and verified Reception
through stage 100 with the original checks.
Runs 40 and 41 deferred membership, checked the assignment with the
briefing verifier and found Baurus and Astav in the boarding house.
CTest run 05 stopped in the plaza. Runs 44 and 45 replayed both
problem inputs successfully by fighting on the street before climbing
and checking whether the Dremora had descended. Run 47
verified the seated conversation, Astav following Baurus and the player
standing up. Run 48 checked Baurus’s kill, the unique book and the
lead to Tar-Meena at 36. Run 49 verified Volume 2 in the player’s
inventory and Volume 3 still in the bookseller’s chest.
CTest 28 tried the shop door while Phintias was still on the stairs.
Run 286 mistook another merchant’s arrival for his. Run 287 waited
for Phintias to unlock First Edition 12 seconds after the last wait
hour and reached Sponsor without retrying.
Run 51 waited for the shop to open and Gwinas to collect the third book.
The job verifies the peaceful handoff of book and note at stage 72.
The merchants’ opening greetings vary, so it checks the speaker before
selecting the topic and then checks each quest response.
CTest 06 exhausted three attempts at the stone. Runs 54 and 55 passed
from both Summit saves, fighting the guard on the eastern gallery or
the upper walkway according to his current floor.
Run 56 followed Baurus from the Market District into the sewer, checking
his escort package, door, proximity and journal stage 75.
Run 57 saved before the wheel finished turning. Run 58 verified Baurus’s
activation and both completed animation poses.
Run 62 followed Baurus to the next gate, verified three enemies dead
and checked both characters reached the next cell alive.
Run 66 verified the south passage, Baurus at the Lower Hall and the stage
76 dialogue. The player stops following to deal with a pursuing mudcrab.
All 715 Python tests passed before this chapter in build/dark-auto-python21.
CTest 07 stopped in the chapel after clearing the tower. Run 67 detected
Savlian still outside and verified both Martin and the siege victory
after waiting for Savlian to enter.
CTest 15 passed 35 chapters. Raven’s scroll and book swapped places, so
all three attempts missed stage 90. Runs 167 and 168 identified the key
and fourth volume by tooltip and verified the handoff from the CTest and
original Hall saves respectively.
Run 70 verified Baurus’s meeting from the gallery, Raven’s temporary
gear during the ambush and the key and fourth volume at stage 90.
CTest 08 verified 31 chapters before exhausting the outdoor follow loop.
Run 71 passed the grate from that save. A focused test exercises the
longer escort with a door transition after 84 follow commands.
Run 73 stopped on the market street so Baurus could approach through
the district gate, then verified the sewer handoff.
Run 74 left through Fathis Ules’s house and checked the three cipher
conversations, both 24-hour waits and the journal through stage 93.
Run 75 tried the tomb at night, waited for the map to light up and
verified the handoff to Dagon Shrine at stage 10.
Run 77 passed from the Shrine checkpoint via the west gate after 76
selected the east gate. It checked one new discovery and stage 20 in
the cavern. All 720 Python tests passed in build/dark-auto-python22.
Run 79 handled the doorkeeper’s second greeting during the opening
animation, then verified the player past the open gate at stage 30.
CTest 09 saved before Martin followed the player indoors. Run 81
passed from the same Defended save after waiting for both follow
orders and Martin’s arrival.
Run 80 verified the initiation, surrendered gear and Harrow’s arrival
after crossing both doors. Run 82 passed the sermon, portal,
Ruma’s invitation and ritual dagger pickup at stage 50.
Run 84 descended the stairs to reach Harrow. The recovered inventory
matched every stack held by the player and Harrow before the fight.
Run 85 freed Jeelius and took the Xarxes with the priest still alive.
Run 86 passed through the upper gate with the book and checked that
Jeelius was still alive on arrival in the living quarters.
Run 88 checked the nearer guards and Jeelius’s survival. A third
guard can pursue Jeelius into the lower passage before Bendu arrives.
Run 89 failed because guards killed Jeelius. Runs 90 and 91 waited
one hour after the first guard and fought through the quarters.
Jeelius had passed door 01e900 by Bunks and was still alive at Rear.
Run 94 verified the secret passage, book and escape at stage 70.
Jeelius’s offscreen AI crossed into a new exterior cell ahead of his
reference in 93. Check the exit door, destination and continued movement
in this case. The standalone lake-only verifier still rejects it.
CTest 10 reached 33 chapters without retries. Another actor had
killed the first mudcrab before Sluice. Run 97 read life phases from
the load snapshot and followed Baurus through the second door after
96 left him behind. The same Sluice save passed Works.
Run 98 returned the book to Martin in the Great Hall and checked the
desk copy, script retirement, one fame award and Spies at 10.
Run 223 reached the stakeout from Daylight but the idle camera
prevented targeting the second spy three times. Run 224 restored
first person after each attack and verified both saves on the first try.
Run 100 found Jauffre in the west wing and took the direct exit to
the ramparts after 99 stalled near the stairs. It verified both
briefings, Jearl’s activation and Spies through 25.
Run 101 descended from the west rampart, waited for dusk and verified
both bound items and the remaining duration of the boon.
CTest 39 met Steffan on the south wall and fell into the courtyard
heading east. Run 324 retraced the wall west and verified Armed
from the same Runestone save on the first attempt.
CTest 11 reached the Keeper before the fight stalled at the lip of
the ramp. Run 105 used the outer edge and reduced difficulty from the
same Reaper input. Run 106 also passed through the key from CTest 10.
Run 107 verified both deaths, the recovered keys and zero bounty.
Run 108 reached Burd but failed to publish the journal. Run 109
verified permission to search Jearl’s house and published the report.
Run 110 checked the unlocked hatch, one copy of the orders, a resolved
journal entry at stage 80 and no bounty.
Run 113 followed Jauffre to the West Wing, verified the warning to
Bruma and checked that the orders became an ordinary scroll.
CTest 30 lost Jauffre during the 08:00 patrol change. Run 291 followed
him outside just as he went into the East Wing. Run 292 waited until
10:00 and verified Warning in the West Wing and ShrineLead in the hall
without retries. Both wings and the two temple exterior cells also
require Jauffre and the player together for the report.
Run 129 completed Spies, started Blood of the Daedra and verified the
shrine reveal after reading Modern Heretics. Both books stayed on the desk.

CTest 12 passed 23 chapters and stalled at the cabinet doorway three
times. The snapshot from 125 showed Brother Piner sleeping there. Run
126 waited for his morning schedule and verified the party at the temple.
Run 127 passed from an earlier save without the wait.

The morning crowd in the Elven Gardens stalled CTest 23 twice. The
third attempt and runs 261 and 262 passed without waiting. Run 263
paused the driver for 16 seconds in the street and verified one in-game
hour of waiting and Drain from the same Sponsor save.

CTest 38 stalled above an enemy in the chapel square. Run 315 stayed
in the square but 316 found a different patrol above the wall. Runs
317 and 318 grouped all survivors by elevation and verified the street
and parapet variants through Chapel without retries.
CTest 34 stopped at the wall after Savlian met Bendu on the parapet.
Run 310 checked the position again after the conversation, descended
the ramp and verified Chapel, Martin and SiegeWon without retries.
CTest 23 stopped twice against the parapet below the Kvatch roof.
Run 254 retraced the street approach from Cleared and verified
Survivors and Chapel on its first attempt. CTest picked up that change
on its third attempt, so this is a mixed-revision run.

CTest 22 exhausted all three attempts at the Lower Hall after 34 chapters.
Baurus could stop below the stairs or the player could slide underneath
while passing him. Run 241 also reached the first goblin just as the
approach timed out. Run 242 allowed a longer approach, jumped past
the stair lip and verified South and Hall on the first attempt.

CTest 22 took damage waiting at the sewer bend and retried Works.
Run 238 verified Works on the first attempt from the same wheel save.
The course now interrupts the wait and approach on a mudcrab attack.

CTest 21 reached 49 chapters before Jauffre was outside for all three
briefing attempts. Run 228 followed him out from the Great Hall, met
Steffan and verified Orders through Armed without a retry.

CTest 21 passed the rescue and twice followed a guard into a wall.
The third attempt passed when the guard moved closer. Run 227 followed
the bend to the farther guard and verified Bunks without retrying.

Run 231 missed the first west road patrol three times when it
started beyond the rise. Run 233 used the patrol position to decide
when to leave the road. After one guard loss it retried and verified
WestRoad with all six guards alive.

Run 226 reached the bridge but the southern scamp ranged too far
east for a slow approach. Run 229 caught it but lost a guard when
the other scamp came down the ridge. Run 231 verified the bridge
and turret without a retry. Run 232 verified the uphill variant
after one guard casualty and an automatic retry.
Run 302 lost guards on all three turret attempts while pursuing the
distant patrol first. Run 303 intercepted both roadside attackers first
and verified NorthRoad on its first attempt. The Python gate before this
change passed 794 checks in `build/dark-auto-python34`.

Run 217 then lost Jeelius after pursuers blocked the wait in the
quarters. Run 219 waited near the entrance and verified Bunks, Rear
and Daylight. Issuing wait immediately on load sometimes lost input
in 219 and 220. After waiting for the driver to respond, 221 and 222
verified Bunks from both Quarters saves. Run 222 retried one fight.

CTest 20 passed 44 chapters without retries, including noon. Jeelius
died between the altar and the quarters. Runs 211–216 showed the risk
of fighting in the crowd and the cultists’ normal route west. Runs 217
and 218 waited until both cleared the shared ramp before releasing
Jeelius. Both verified Released, Xarxes and Quarters on the first try.
CTest 27 died waiting for an attacking cultist on three attempts.
Run 285 defended against 024f40, let 024f41 leave and verified the
rescue, the book and the quarters on the first attempt.

CTest 19 passed the Lower Hall and stopped after 37 chapters when the
idle camera turned away from the tomb. Run 206 first reproduced the
problem with aiming alone. Its retry used mouse input to restore first
person and verified Night, Glowing and Shrine from the same Cipher save.

CTest 18 reached TempleBound, where the new bridge import shadowed
the escort verifier. With separate names both Defended and TempleBound
from that process passed reinspection, as did Party and GuardDetail
from 192. Regression coverage exercises both branches.
CTest 17 stopped at the Lower Hall after 34 chapters. Run 196 reproduced
the blocked entrance. Run 197 cleared the doorway, fought the two goblins
with Baurus before climbing and verified both South and Hall from the
same Works checkpoint on the first try.
CTest 42 stalled at the Market District signpost three times after
31 chapters. Run 340 approached the middle of the stairs from Sponsor,
met Baurus and verified Drain without a retry.
CTest 17 stalled twice in Works after Baurus stopped by the second
mudcrab. Run 193 and attempt three both passed after waiting at the
corner for him to catch up. This run changed during execution and
cannot certify a single revision. The prior Python gate passed all 745
tests in `build/dark-auto-python26` before the Works change.
CTest 16 stopped on the spiral ramp after nine chapters. Runs 177 and 178
started swinging at the Keeper from farther back and verified his defeat
from the same save. Run 177 also verified the key pickup.
CTest 14 passed 33 chapters. A mudcrab stayed in the side passage
instead of following Baurus. Run 153 replayed the same Sluice save and
verified all three deaths and the escort after clearing that passage.
CTest 13 passed 34 chapters before Baurus stopped on the stairs on
three attempts. Run 131 could not wait in the sewer. Probe 134 passed
on the left and let him catch up. Run 135 used this route from Works
and verified the stage 76 meeting and decision.

Runs 130 and 136 joined the Bruma guild and transferred a single sample
of glow dust with unchanged crime. Run 137 earned the missing major
skill gain in two laps up Castle Hill. Run 138 slept at the guild and
retained the level, attributes, health and offering upstairs. Run 140 climbed from Lake Arrius
and verified discovery with the dust intact. Run 144 used Voice of the Emperor
after Mels refused and waited until dawn. Run 145 verified the offering,
four responses, restored controls, quest tracking and access to Gutted Mine.
Main CTest 25 arrived at 7 of 10 major skill gains and stopped at 9
after 12 laps. Run 281 trained until the third Athletics increase on
lap 17, verified progress in the save, then reached level two and
retained the offering without retries.
Main CTest 24 stopped at the ramp after 64 chapters. Run 273 rejoined
the nearest point after the first fight but stalled at a rock by the rope.
Run 274 approached the third vampire from the south but needed two retries
in the second fight. With a steady reach of 96, runs 275 and 276 verified
all three deaths and the rope on the first attempt from CTests 24 and 23.
CTest 26 found the third brother below the timber supports three times.
Run 282 went back around the posts and verified the first three kills,
the rope and the lower passage without retries.
CTest 29 found the first brother beyond the bend and the next two
together. Run 288 reached the first fight but stalled at dagger range.
Runs 289 and 290 followed the drift, countered incoming blows and
verified the first three kills and the rope from CTests 29 and 26 on
the first attempt. Run 289 deferred rest until both attackers were dead.
CTest 31 stopped at the supports returning from the east branch. Run
293 followed the eastern path to the rope. Run 294 encountered a late
attacker twice, then waited four seconds before resting and passed.
Run 295 repeated the east branch with that pause and one automatic retry.
CTest 33 passed 66 chapters without a retry before the sentry blocked
the northern alcove. Run 309 took the bend after the orc attacked,
verified both remaining kills and reached MineMouth without retries.
The lower mine in 293 put the sentry behind the planks instead of
the orc. Run 296 cleared both but tried to rest on fallen boards.
Run 297 stepped back onto rock and verified the two fights through
the Star. Run 298 checked the opposite order through MineMouth.
Neither replay needed a retry.
Run 282 found the orc in the northern alcove. Run 283 took the
sentry first, retried the final fight and stopped on the direct return.
Following the bend back from the alcove verified the walk to MineMouth.
CTest 46 stopped after 66 chapters. The orc stood behind crates on
the near side of the planks. Run 361 still hit the corner. Run 362
cleared the sentry first and rounded the crates from the south. Run 363
verified MineMouth. Neither 362 nor 363 needed a retry.
CTest 43 stalled at the northwest timber after 64 clean chapters.
Runs 341–345 established that the post obstructs dagger attacks and
that a ramp attack can interrupt the approach. Runs 346 and 347
cleared the alcove with four Flares and melee at normal difficulty.
Run 348 could not reliably cast a fifth. Run 349 allowed one stagger
retry and verified all three kills and the rope on attempt three.
CTest 37 lost all three opening fights in the mine. The vampire hit
from beyond dagger range. Run 313 closed before counterattacking at
zero difficulty and saved FirstBrother, then stopped at a timber post.
Both initial attempts passed the first fight. On the third, the
runner rounded the post on the north side, defeated the two remaining
patrols and verified the three death counts and PullRope.
Run 224 found the second brother inside the movable wall. In 225 the
rope alone was insufficient. Waiting longer in 226 did not dislodge him.
The third attempt opened the passage and crossed to the other side
before attacking. All three death checks and PullRope passed.
Run 146 reloaded Accepted and entered the mine with all five followers
alive. The Python gate before that extension passed all 734 tests in
`build/dark-auto-python24`. Run 148 started the second fight from
farther back after a stall in 147. All three death counts and the rope
activation passed. Run 149 reloaded the rope save and reached the lower mine with all three deaths intact.
Run 150 passed all five chapters from Arrival through Deep with no retries.
Its ShrineDawn checkpoint keeps the Path of Dawn verifier separate. Both
the Blades briefing and the subsequent inn checkpoint passed reinspection
from main-gzh2kr0o.
CTest 23 stopped after 66 chapters when the fourth vampire blocked the
first step three times. Run 271 interrupted the walk but the fifth did
not strike first even when approached from the front. Run 272 engaged
him directly and verified both fights, unchanged crime, the lights,
full health and the walk back to the mine exit without retries.
Run 274 then found the orc beyond the loose planks. Run 277 stopped
at the barrier. Runs 278 and 279 defeated the sentry first and pushed
the planks three times. Run 280 also required forward, backward and
unequip in order and verified both fights and the return through the
opened passage after reload without retrying.
The last two brethren attacked together. Combat probes between runs 151 and 158 did not clear them
at zero difficulty. Run 159 could not rest between the fights. Run 160
used −100 and rested only after both deaths. All five counts, memorial
lights, crime, health and stage 30 passed. Run 161 repeated those checks
after reloading and walking back to the entrance. Run 162 walked back from the
mine and verified the two responses, Star, Fame and both quest journals.
Run 283 missed the shrine activation three times. Run 284 returned
to the original offering spot and verified the Star and Martin’s
ritual without retries.
Run 163 gave the Star to Martin exactly once, completed Blood of the Daedra
and opened Bruma Gate at stage 10. All 739 Python tests passed before the next
chapter in `build/dark-auto-python25`. Run 164 reloaded Ritual and verified
Jauffre’s approach, stage 20 and the guard detail. Run 166 walked down from the temple and
closed Burd’s farewell before approaching the gate. Stage 30, all guards,
the storm and the gate script passed. Runs 169 and 170 verified the
second-line save. Run 171 lost Bendu at zero difficulty.
Run 172 at −100 resumed the speech from line three, heard all replies and
cleared three dynamically spawned scamps without guard losses. Runs 173 and 174 lost guards.
175 verified the crossing after intercepting the scamps at full speed.
CTest 44 lost a guard to the western scamp on each attempt after
76 chapters. Run 350 intercepted it before passing the fork. The
player killed all three attackers and verified NorthRoad without retrying.
CTest 32 stalled after 74 chapters when the patrol moved beyond local
search range. Run 299 drew bridge attackers on the return. Run 300
intercepted all four, regrouped and verified Party. The bridge replay
hit the southern spikes until run 301 retraced the clear northern path
and verified GuardDetail. The runner checks saved deaths on reload
and still requires every bridge enemy dead and the guards alive.
176 replayed both chapters without retries, verifying all six survived
and split three on each side. Runs 188 and 189 verified the four bridge
enemies and living detail. Run 190 lost a guard on the way back down
the ridge. Runs 191 and 192 retried guard casualties automatically.
192 targeted the southern scamp individually to avoid pursuing a fifth
enemy before the death notification. The second attempt verified the
party. Run 201 went around the rock, verified all three enemies dead and
all six guards alive at NorthRoad. Run 202 started from 189 with a third
living scamp. The outer runner stopped during load, but the game finished
and separate verification of both saves passed. Runs 205 and 208 lost guards in the spike field. Run 209
was denied rest three times during combat. Run 210 continued without
stopping at the spikes and verified the WestRoad save with all guards
alive on its first attempt. Run 237 entered the Fury Spike and waited for
all three followers inside. In 235 a cliffside scamp kept the detail in
combat outside. Run 239 stalled twice equipping arrows. Using Flare
cleared the cliff and verified Tower. Run 240 repeated this from the same
WestRoad save without a retry. Run 243 verified all three
guards defending, Burd killing the first Dremora, the player killing the
second and the full detail at the ramp. The name check caught a collision
with the Kvatch ramp. Run 244 verified the distinct HallsRamp save on
the first attempt. All 758 Python checks passed at this point in
`build/dark-auto-python29`. Run 245 cleared two enemies in the chamber,
verified an empty spawn, opened the west gate and reached BeforeBlade.
CTest 45 lost the detail at the north door on three attempts. Run 351
cleared both flanking scamps after the Dremora and verified HallsRamp.
Run 352 repeated the crossing from CTest 41. Neither needed a retry.
CTest 41 stopped after 79 chapters. Burd counterattacked both Dremora
without defending the player. Run 339 moved ahead while he fought the
first. All three guards defended the player against the second and
HallsRamp passed on the first attempt.
Run 304 reached the ramp but one guard only defended against flanking
enemies. Run 305 held the second Dremora until the last guard joined
the fight, then verified HallsRamp on its first attempt.
CTest 40 stopped after 81 chapters when the last patrol attacked early.
Run 325 rounded the pillar after combat and verified Swing, UpperExit
and Balcony on its first attempt from that checkpoint.
Run 353 saved while a guard was still too far down the ramp. Run 354
checked all three distances before saving and verified BeforeBlade
from the same HallsRamp checkpoint on the first attempt.
Run 246 stalled against a pillar. Run 247 followed the patrol and verified Swing, UpperExit and Balcony.
Run 306 reached Balcony with an explicit empty roll for 05620F. Both
tower placements use LL1Daedra75 with a 25% empty chance. Run 307
verified the one-defender crossing without retries. Reinspection of
249 and 307 confirmed the same placements throughout the climb and
a death before the door crossing for each actual defender.
Run 355 found the guards on the landing but the player below it after
pursuing 056211. Run 356 returned to the door after that fight and
verified High and Corridor on the first attempt.
Run 314 saved before the rear guards arrived. Waiting alone in 319
left them on the stairs three times. Run 320 stepped beyond the door
to let Burd advance and checked all three positions before saving.
High and Corridor passed on the first attempt from the same Balcony.
Run 357 attacked the middle patrol from the floor below three times.
Run 358 checked its height before engaging and reached BrumaStone.
Run 359 repeated the climb from the Sigillum save in 336. Both passed
on the first attempt.
Run 326 missed one or more guard defenses against the Keeper on all
three attempts. Runs 327–334 tried different distances on the near side
of the bend. Runs 336 and 337 continued past the Keeper, verified all
three guards defending, took the key and entered the chamber. Each
needed one retry from a different HighBalcony save.
Run 248 followed the corridor
around the pillar and verified all three on its first attempt. Swing
checks a moving blade. The separate trap damage test remains in
[the ascent course](BRUMA-HALL-ASCENT.md). Run 249 verified Balcony, both defenders dead on the high landing
and all three followers through the door in one attempt. Run 250 verified
the two Dremora fights separately, with the party on both landings and
back on the high balcony. Runs 251 and 252 missed the key or waited
for an event the item does not emit. Runs 253 and 255 exposed incomplete
guard defense and missing recovery. Run 256 retried a tooltip miss and
verified all three guards defending, the unique key transfer, healing,
the lock, stage 40 and chamber climate. Run 257 fell through the central
opening, 258 stopped short and 259 could not rest near a patrol.
Run 260 followed the upper gallery without resting downstairs and
verified the three route defenders and party at the stone on its first
attempt. Run 264 verified one stone, two Fame, gate destruction,
stage 50 and all six guards alive outside. Run 265 reloaded the closed gate without another award, sheathed
the dagger and verified Burd’s reply and stage 55. Run 266 returned to the Great Hall and verified Bruma Gate completed,
Allies for Bruma at 10 and Blood of the Divines at 5 without a retry.
Run 321 lost Jauffre during the approach on all three attempts.
Run 322 used his recorded door transition to locate him again, followed
him into the East Wing and verified the key back in the hall without a retry.
Run 267 missed Jauffre as he left the Great Hall. Run 268 reached him
in the West Wing but stalled below the stairs. Run 269 retraced the
steps and verified Martin’s request and the key at stage 20 without
retrying. Run 270 walked west from the temple with two ridge checkpoints
and entered Sancre Tor on the first attempt. The route verifies discovery,
stage 30, the locked door, one key removal, teleport and survival inside.
Next is the first trapped Blade.

The original sewer integration and the armor pilot remain separate checks.

## Independent checkpoint checks

These Linux integration tests play **segments from earned saves**. Running
all four is not a new prison-to-ending playthrough. The previous campaigns
combined scripted controls and operator decisions. Their screenshots, logs
and save verifiers alone cannot replay those decisions.

### Run

Use a private worker with the built Oblivion fork, its resources, installed
GOTY data, Xvfb, xdotool and the screenshot tools used by
`scripts/oblivion_compat.py scenario`. Run from the checkout with a fresh
output directory. The local defaults use the original build tree and Steam
data directory. On another machine, provision the four private saves listed
in `SEEDS` in `scripts/run_oblivion_campaigns.py` under the case names below.
Keep the saves, game data and generated evidence out of Git.

```sh
python3 scripts/run_oblivion_campaigns.py --output build/campaign-checks-001
python3 scripts/run_oblivion_campaigns.py --output build/campaign-checks-002 \
    --build build --seed-dir /private/checkpoints --data "/games/Oblivion/Data" \
    --case main --case brotherhood
```

| Seed filename | Live actions and required result |
| --- | --- |
| main.omwsave | Start at the Imperial Prison with Dragonfires complete and the armor commission at 20. Walk through the gate, enter the armory, collect all five heavy pieces and save at 30. |
| brotherhood.omwsave | Start after the return from the crypt. Approach Arquen, hear her guidance, close dialogue and save with Honor Thy Mother complete and Whispers of Death at 10. |
| isles-623.omwsave | Load the first Niben Bay ending, check the active player and quicksave. Verify succession, staff and powers. |
| isles-624.omwsave | Repeat the ending check from the other succession route. |

The runner generates scenario manifests, uses a private display and profile,
and sends F5 to the running engine. The Lua movement driver uses pathfinding,
player controls and nearby object activation. It does not issue journal
commands. The old observer plugin declarations must match the saved content
fingerprints. The runner supplies inert handlers for those declarations.

A missing seed, stalled leg, failed action or state mismatch fails the command.
Read `results.json`, then the case's `scenario.json`, `process.log`, screenshots,
event stream and quicksave. The checks require matching input and output
hashes against the runtime events, advancing ticks in one process and agreement
between the new save and its live snapshot. The two Isles cases cover reload
only. They do not exercise the earlier choices that led to each ending.

## Extending coverage

For the main quest, start with the new-game sewer course. Preserve the
original seed and require each subsequent chapter to load the previous
verified save. An unrelated ending save starts a separate test.
The Mages and Thieves Guilds and
Knights of the Nine need new or restored checkpoints and route scripts.

## First live evidence

On December 18, 2026, the local main quest and Brotherhood segments passed
in `build/campaign-main3` and `build/campaign-db4`. Both Isles cases passed
in `build/campaign-isles2`. Each results file covers only its named cases.
The Brotherhood pilot needed a change to process dialogue before waiting
for 60 active frames. The gate approach needed a larger vertical tolerance
for the elevated door origins. All 668 Python tests passed in
`build/campaign-python-01`.

## H2 Last Brethren from CTest 83

The retained `main-yo5ibpd_/lower-mine/Deep` save
(`250dda588c31`) reproduced the final CTest 83 failure with the
current engine. The Orc 098207 died normally. The driver then
stalled near (1534.25, 2648.92, −395.20) among the supports while
routing to sentry 098208. The sentry was in the east aisle near
(1235.94, 2262.41, −396.14). A direct southward step also stalled.

Backing out along the Orc's approach and following the southern
bend reached the sentry using ordinary movement. Both vampire
deaths and Azura stage 30 were recorded. That exposed two later
driver failures. Azura's quest-update modal intercepted the
Wait key, and the old pointer coordinates missed the Wait
button after the modal was dismissed. The driver now dismisses
the notice before moving or waiting and accepts the Wait dialog
with Return. A separate pointer path in the temple finale was
outside this check.

`h2-last-brethren-05` repeated the exact Deep save at the
established chapter difficulty of −100. One attempt recorded
both native deaths, Azura stage 30 and a completed one-hour
wait. The verifier accepted Deep, FourthBrother and Freed
(`89732957a9f1`). This is an automation route and input repair.
The replay did not require a change to movement, combat or quest
rules. The three focused Python modules passed 311 tests.

The original failure, first probe, combat-only result, manual Wait
check and unattended replay remain in `build/evidence/b-01b1e0a2d8`
under `h2-last-brethren-01` through `h2-last-brethren-05`.

## H6 Azura shrine return

The soak pilot reached Azura's shrine and received the artifact,
then stalled on the first movement after the audience. The images
in `h6-azura-pilot-01` and `h6-azura-pilot-04` show the queued
Azura completion and Blood of the Daedra update. The driver now
dismisses both with Return after the quest-stage receipt.
`h6-azura-pilot-05` walked away and saved `Star`, passing the
artifact, journal, Fame, and memorial checks. The focused main
course module passed 189 tests.

The earlier two-vampire start was variable. `h6-azura-pilot-02`
and `h6-azura-pilot-03` record repeated player melee misses while
the Orc could hit near the supports. The narrower soak begins
from H2's earned `FourthBrother` (`b9ef5d081e62`) at the established
−100 difficulty and still includes the combat against 098208,
travel out of the mine and the quest reward.

### Eight-hour Azura soak

The two-loop pilot `h6-azura-pilot-06` verified selecting the oldest
slot in the in-game Load screen and explicitly confirming Yes.
The measured run used the same route, installed `Oblivion.esm`,
and release executable `facb804a8f44` at `3f77b37a88`.
One process completed 106 loops in 8 hours, 3 minutes and 2 seconds.
Each loop recorded the sentry's death, Azura stage 30, the mine exit,
the shrine journey, and a verified stage-100 reward save. It recorded
zero crashes, stalls, player deaths, load or save failures, or engine
error lines. The source hash was unchanged.

The sampler took 694 readings, including 99 at the same restored
cave position after the 30-minute warm-up. Comparing the medians
of the first and last five comparable readings, RSS rose 1.66%,
PSS rose 1.63%, and private dirty memory rose 1.72%. All were
below the 5% investigation threshold. The executable quit cleanly.
A fresh process loaded `FinalStar.omwsave` (`7b878ab6ffcf`) and
matched the saved player, quests, actor life and death counts,
factions, crime, and clock.

The journal, samples, memory maps, account readings, logs and save
are under `build/evidence/b-01b1e0a2d8/h6-azura-soak-01`.
See the adjacent `h6-azura-soak-01-verified.json` and
`h6-azura-soak-01-cold/verified.json`.

## H3 main campaign invocation and map driver

The original Bendu Shore file was absent. Aya's archived earned
sewer-exit save (`4aa41e66b5c1`) had the same Warrior birthsign,
class and Deliver the Amulet stage 20. Three invocations selected
the full main course, with two allowed retries and no rewinds.
All stopped in Weynon with zero verified chapters. The first two
exited 1. The third run stopped after recording the travel refusal
on its second attempt, and the command session exited 143.

The first run opened Inventory because Tab reused the last page.
F4 opened Map in the second run, but the driver was still looking
for the older place list. The current driver opens the World Map
tab, browses native destinations with Page Down, and confirms only
after the selected name exactly matches the requested destination.
The selection receipt is verbose and scoped to the embedded TES4
world map. From the earned `f026/FortNikelOutingAtWeye` save,
`f050` reached Weynon Priory and wrote `WeynonMapArrived`
(`52d0e2cfaf69`). The runtime passed 31 focused engine checks.
The map and campaign runtime modules passed 28 Python checks.

On Aya's seed, the captured Weynon prompt rejected travel because
enemies were nearby. The campaign remained at the sewer exit with
the Amulet. `f047/ShoreReady` killed 06C927 using ordinary melee,
but 06E407 remained engaged. Approaching 06E407 through the water
stalled. Walking to the west shore reached the intended horizontal
position at a higher elevation and left that engagement present.
The smallest retained later restart is `f048/ShoreWest`
(`607fd5cf7c2d`), still at stage 20 with 90.22 Health. The original
save remained intact. Resume the full campaign after earning a
travel-ready shore save. The existing linked completion remains
separate from this failed invocation.

The three invocation reports and their process logs, the confirmation
screenshots, and both shore branches are under
`build/evidence/b-01b1e0a2d8`.

### Normal-difficulty shore clearance

`h3-aya-shore-clearance-03` started from Aya's verified sewer exit
(`a8d4805950d4`). Aya killed both mud crabs at normal difficulty. The
second fight used a dive around the submerged obstruction. Keep
`ShoreSecondCrabDown` (`de4a0ab86570`) before the return to land and
`ShoreDryBeforeWait` (`72315db55951`) for the wait refusal. At the latter
save, the remaining engagements were Imp 06C603 and slaughterfish 06C64F.

The read-only navigation query in `h3-aya-shore-clearance-05` found a
route back onto the bank. Ordinary movement reached `WestRidge`
(`a6f657480298`) in the sewer exit cell, with the Amulet and delivery
stage 20. At that point the travel restriction still applied.
`h3-aya-shore-clearance-07` cold-loaded the ridge save and followed the
inland route. The wait check allowed rest, which restored Health to 110.
The world map then took Aya to Weynon Priory. A Door in Niben Bay opened
a quest notice on arrival. Return resumed play, and
`WeynonTravelAfterRetreat` (`056071f5dc44`) retained the Amulet and
delivery stage 20 in the Weynon exterior.

The main runner now reuses the inland route when starting at the ridge
and acknowledges the specific quest notice when it appears after travel.
The 190 main-quest tests and 29 campaign runtime and map tests passed.
`h3-main-campaign-04` starts the full course from the original `WestRidge`
save at normal difficulty, with two retries allowed and no rewinds.
