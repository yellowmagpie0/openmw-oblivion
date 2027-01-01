# Arena playthrough

## Starting point and controls

Started at `01b1e0a2d8` from a copy of the earned level 2 main quest
`main-auto732/Champion` (SHA-256 prefix `a424d0826822`). Oblivion.esm and
official archives, normal difficulty (0), Imperial Warrior, 126 health and
5 gold. Used the campaign observers, movement, aim and activation controls,
mouse and keys for menus, travel and attacks. No console state changes.
Interactive runs, with manual steering. The older map and equipment driver
needed different clicks and two corner approaches needed shorter steps.

Local evidence root `build/evidence/b-01b1e0a2d8`. Each run has
`process.log`, `events.jsonl`, observer snapshots, input files and
`userdata/saves/Bendu_Olo`. Hash prefixes below refer to saves unless
marked otherwise. Use `oblivion_campaign_runtime.verified_states` for
the disk and live comparisons.

## First bout

- `b101` left the Armory and travelled by map to the Arena. Entered the
  Bloodworks through 037873 and spoke to Owyn 127672. INFO 029ca6 and
  00c1b7 gave Arena rank 0 and ArenaDialogue 20. Equipped the heavy
  raiment 029921 and kept the Dragon helmet and silver dagger. Dropped
  two spares to get under the carry limit. Ready for a Match opened
  127670 and moved 18ae5b into position. Used door 127671.
- `Inside` (`c8d1dec8f661`) preserved that entry before the first loss.
  The counterattack driver missed most swings. Death paused quit and the
  harness killed that process. A new process `b102` loaded Inside. The
  announcer, gates 091b7e and 091b7f and StartCombat ran. Closing to
  melee range and quick strikes killed 18ae5b, credited to the player.
  `Winner` (`d8bbd7ef6386`) recorded FightOver and one kill. Health
  fell to 37.39, dagger condition to 54.5 and raiment to 1908.7.
- Through 091b75 back to the Basin 037978, `BasinFailed` showed the
  problem. UseBasin was set, the message appeared and health stayed at
  37.39. Cast from 092281 was deferred. On the patched runtime
  (`bfd17197f7de`, `b103`), reloading Winner and repeating this route
  delivered 092282 at impact to the player and six nearby actors.
  Health returned to 126. No separate Shivering Isles replay here.
- Owyn's greeting 027668 gave 50 gold (5 → 55) and one fame (18 → 19).
  ResetInterior ran on 091b46. Arena stopped at 10, the three helper
  quests stopped and the temporary faction cleared. The paid save
  `b103/Paid` (`bf9db5b534f2`) retained first win and one kill. The
  separate Thieves Den override and a disqualification remain untested.
- Focused gates `restore-01` passed 72 checks including the installed
  master and the new activator flight save case. After a local variable
  rename and reusing the same type check, `restore-02` passed the 69
  fixture checks. Commit `0fec75e242`, runtime `f9b02f53b9d6`.
- `b104` loaded Paid after a clean quit. `Cold` retained 126 health, 55
  gold, 19 fame, rank 0, stage 20, equipped gear and condition, the
  defeated opponent and reset. Ready for a Match now gave INFO 00c0e6,
  activated the red gate and moved **18ae6a** to 091b7d. Saved `Second`.
  The next physical crossing failed. See [locking the gates](#locking-the-gates).

B1 passed through cold eligibility. See below for the later
disqualification course. The Thieves Den override remains open.

### Disqualification and re-entry

In `b259`, loaded `b101/Inside` on executable
a651ed4cc1c0. Opened the gate normally and hit the first
opponent once with the silver dagger. Replaced the Arena
raiment with Imperial Dragon armor through the inventory.
The announcer called the disqualification and combat stopped.
Followed the opponent into the tunnel and landed another hit.
The authored 02a2b8 OnHit script ran through `ResetHealth`
and displayed the order to return to Owyn. The two melee
hits totalled 4.70 damage. `OpponentReset` c88d9a6401c5
recorded the opponent at base Health 45, with zero kills
and disqualification 3.

The blue gate allowed departure. Owyn reprimanded the
player and reset the match to stage 10. No gold was paid.
After quitting, `b260/DisqualificationCold` 38abf6d4468e
retained five gold, zero kills, no active match and the same
opponent Health. Equipped the raiment and booked the first
opponent again in `RematchAfterDisqualification`
14b30bbe76ef. See `arena-disqualification-chain.txt`,
`b259.review`, `b260.review` and both process logs.

## Locking the gates

The first payment and second booking succeeded, yet the next walk
failed in `b104`. `Paid` and `Cold` had lock level 100 **and an open
pose** on 127670 and both match gates. Booking 00c0e6 unlocked and
activated 127670, switching it to *close* (`Second`). `Blocked` showed
that completed pose, the player against the bars and no way through by
activating the gate. This was a physical progression defect.

The installed 1.2.0416 executable (SHA-256
`a8f313845c1545e9a60e1e995961eef4c033115da9443f6d756341df3c2b7dc6`)
confirms the missing behavior. Static instruction check, no execution
stubs. Lock 1072 at 00504a10 checks reference flag 4 via 004d8260 and
0041f830. If set, 00504a71 calls 004de460 with (0,1) before writing the
lock. That path checks base type 18 hex via virtual slot +170 hex,
clears the flag, and handles Open and Close sequences if resident.
GetOpenState 004f5520 → 004de660 uses that flag for the open (1) versus
closed (3) endpoint even without a live animation. This supports closing
on scripted Lock independently of the authored default. No original-game
animation timing claim.

Reproduce from `b103/Restored` (after the first Basin, before payment),
speak to Owyn, save, quit, reload, book the second fight and walk up to the
Arena. The old already-locked saves retain their recorded poses.

`gate-01` passed 31 engine checks including relocking a default-open
offscreen door across save and restore. With runtime `80602ea3fb01`,
`b105/PaidAgain` preserved the same reward. Both inactive match gates
were fully closed and the active gate was 84% through closing.
After a clean quit `b106/Cold` continued that motion and retained the
same rank, one kill, gear, fame and 55 gold. Booking 00c0e6 now opened
127670. Walked through it and used 127671. The announcer ran again,
both match gates opened and 18ae6a started combat. This checks the live
and unloaded script Lock paths without changing the authored default.

## Brawler

Normal difficulty throughout. `b106` lost to 18ae6a after 18 dagger
hits and a focus timeout. A copy of its `Second` in `b107` took an
iron claymore (0ad460) from the Bloodworks, dropped the spare bow and
club and equipped the sword at 289/290 encumbrance. No bounty. The game
session ended with signal 15 on the next ramp approach, with no reported
engine fault. `b108` resumed `Armed` (`7c67936d5df1`) and used longer
range and held attacks with the claymore.

- 18ae6a died with the player as killer. `Won2` recorded 53.92 health and
  two kills. After the Basin, 01dc4d gave 50 gold and one fame.
  `Paid2` recorded 105 gold, 20 fame, 126 health, all three gates shut
  and the temporary faction cleared.
- Booking 00c167 opened the gates again in the same process. Archer
  18ae6b fired ten arrows before dying to the player. `Won3` had 81.96
  health and three kills. After another wash, 01dc4c promoted the player
  and paid 100. `Paid3` had 205 gold and 21 fame with no bounty.
- Track one possible combat issue under E1. Six held claymore attacks
  against 18ae6a selected six standard swings and six power attacks.
  The two separate hits at 21:11:35 and 21:11:36 in `b108/process.log`
  provide a timing case. The expected behavior of held input is open.

`b109/Cold` from `b108/Paid3` retained rank 1, 205 gold, 21 fame,
the three kills, condition and equipped gear. 01c284 moved 18ae66
to 091b7d for the next match (`Fourth`). First promotion passed.

## Bloodletter

- `b109` recovered from a short-range aim timeout and beat 18ae66.
  `Won4` had 13.43 health. Wash and payment 025b39 left 305 gold
  and 22 fame. 0182cc sent both 18ae68 and 18ae69 to the pit.
- In the first attempts the swordsman and archer turned on each other.
  From `b110/Entry` (`efca71b026cb`), `b111` shows the first stray arrow
  (104 at 21:28:26) and a melee hit back a second later. The archer
  killed his partner, the player killed the archer and 0164c4 still
  paid out. Kept that branch apart from the campaign.
- Fixed NPC arrow retaliation (`6e55fb0967`). A common current opponent
  and positive shared faction reaction give an approximation of the
  controller-backed ally path documented in
  [M15](M15-NATIVE-RULE-PROVENANCE.md#friendly-hit-notification-order-and-process-inputs-native-prerequisite).
  Use the existing per-victim timed counter through the fifth accident.
  IgnoreFriendlyHits bypasses the count. This leaves player attacks and
  deliberate hostilities alone. Full ally detection, voice and the
  aggression decision after the threshold remain open for F.
- `crossfire-01` passed 58 focused tests. Run
  `python3 scripts/verify_arena_crossfire.py "$run/process.log"` on a
  verbose pair encounter. The pre-change logs (`b110`, `b111`) fail on
  retaliation. `b112` passed after arrow 106. The swordsman kept fighting
  the player and killed us. The death menu blocked the observer quit
  and the harness ended the process after its timeout.
- `b113` passed on the same earned entry, drawing the swordsman further
  up the ramp, casting Flare and using held attacks. Arrows 104 to 106
  dealt damage and raised the count from 1 to 3. Two further sword hits
  struck the player. The player killed both opponents (callbacks 255
  and 256). `Won5` has six opponent deaths, three hits in the victim's
  timed list and 29 health. Wash and payment 0164c4 gave 405 gold,
  23 fame, 126 health and all three doors locking closed. 0182c6 moved
  18ae67 in at 19h.
- 18ae67 died at 21:43:40, with the player as killer. Although that
  actor has no OnDeath handler, ArenaCombatant (02a2b8) polls GetDead
  in GameMode. `Won6` recorded seven kills, FightOver and 61.04 health.
  After the wash, 0164ca promoted the player and paid 150 gold.
- Track corpse cleanup under F5. Both dead references remain enabled
  in cell 091b46 in `Paid5` and `Won6`, with the same positions.
  See `gate63.png`. The queued reset handles respawning containers.
  Native cleanup of these moved actors is unverified. No obstruction,
  repeat death or lost payment in the next bout.

`b113/Paid6` (`c2e16632dbb8`) and `b114/Cold` match on rank 2,
seven credited kills, 555 gold, 24 fame, no bounty, stopped match
state, worn gear and condition. All five named saves in `b113` matched
their live snapshots. The fresh process then used bedroll 132a91.
Thirteen hours of sleep reached level 3 with six more points banked.
Chose Strength, Speed and Endurance. At 09h, 0182c0 moved 18ae65 for
the next match (`Booked7`). Second promotion passed.

## Myrmidon

The first two fights from `b114/Booked7` used level 3, heavy raiment,
Flare and the same iron claymore. Normal difficulty. The player killed
18ae65 (16.53 health left) and 18ae64 (90.09 left). The Basin restored
136 health. 017690 paid 150 gold, raising the balance to 705 and
fame to 25. 0182b9 booked the second opponent.
017696 paid another 150 (855 gold, 26 fame). After 0182b4,
18ae63 used melee despite carrying a bow. At 21:54:40 the Journeyman
Heavy Armor message interrupted attacks. Mouse dismissal resumed
combat and the player killed 18ae63. `Won9` preserved Heavy Armor 50,
83.11 health, ten kills and FightOver. See `b114/journeyman.png`.
This establishes the notification and resumption. The wear modifier
remains a separate E check.

`b114` received signal 15 at 21:56:01 during the walk back from
the Basin. The log ends during movement with no reported engine
error. `b115` started from `b114/Won9`, retaining the bout state.
After another wash, 01769c paid 200 gold once and promoted the
character to rank 3. All nine named `b114` saves matched live state.
`b115/Paid9` (`ae32d374c235`) to `b116/Cold` retained rank 3, 1,055
gold, 27 fame, no bounty, ten kills, condition and the cleared
match state. 0182ae moved 18ae61 into place (`Booked10`). Third
promotion passed.

## Warrior

### Mixed melee effects

`b116/Booked10` (`11b49e09b44d`) moved 18ae61 into the pit with
Shimmerstrike 02990e, condition 500 and 200 charge. ENCH 0977ba has
five seconds of Light on the wielder and an instant Frost Damage
touch effect on the target. In `b116/process.log` there were 18 attack
selections, two committed misses and **no committed hits**. The resolver
discarded physical contact along with the unsupported effect pair.
`Won10` preserved full player health (136), unchanged dagger condition
and charge. Kept this route out of subsequent progression.

Admit instant elemental Touch together with timed Light on Self in
either order. Damage and charge still go through contact preparation.
A new paid strike refreshes the wielder's timed effect. Playback uses
the installed light definition. `light-01` passed 155 engine tests
including the installed mixed strike test. Runtime SHA-256 prefix
`d945faefe917`.

From the same booking, `b117` used Flare before first contact.
The first hit (3493) dealt 3.1185 physical plus 5 frost and spent
14 charge. `Frost` recorded 127.88 player health, 186 weapon charge
and one magnitude 100 Light on 18ae61 only, 0.148 seconds into its
five-second duration. See `b117/light.png` for the illuminated pit and
the unrelated lingering bodies. Only the first contact is in this save.

`b118` resumed `b117/Frost` (`db6d2ac10c85`). Hit 3494 spent 14 of
the saved 186 charge. Eleven hits each added 5 frost damage, three
misses spent no charge. The player won with 38.37 health. `Won10`
retained 32 charge and 493.52 weapon condition. No light remained
on the dead wielder. See `a529a897b2`. The focused test covers
refresh and expiry. The script query has no separate gameplay witness.

### Promotion

`b118` continued from the saved combat. 0176a3 paid 200 after
the wash. 0182a8 moved 18ae62 into place. The player won with
90.19 health. 0176a9 paid another 200 for 1,455 total and 29 fame.
0182a2 booked the battleaxe fighter 18ae60. Only one opening Flare
landed. The enemy killed the player at 22:18:04. As in `b112` the
death screen blocked observer quit, with forced termination after the
timeout. `Booked12` remained intact.

Two further attempts from the booking ended in player death.
In `b120` the fatigue loss of 100 from Star of the West reduced
incoming blows briefly. Tried a different approach from the last
payment. No change to difficulty. In `b121`, after 17 hours on the
Bloodworks bedroll, chose Strength, Speed and Endurance for level 4.
`FourthLevel` had 146 health. Travelled by map to the Market District.
At A Fighting Chance, Rohssan repaired 01c6cd, 029921 and 0adda2 for
15, 1 and 39 gold. The Main Ingredient sold ingredients. At the
Gilded Carafe, Claudette 01d212 sold ten Weak Potions of Healing
009310 from chest 03800b for 830 gold.

`Purchased` preserved 570 gold, the ten potions and full condition
(400, 2000 and 168 for helmet, raiment and sword). Travelled back
to the Arena and took 0182a2 at 13h. Two Flares hit. Using the
inventory mid-fight for four drinks restored health from 61.56 to
141.56. See `b121/sip164.png`. Twenty axe hits in total. `Won12`
retained six potions, 86.05 health, 13 credited kills and FightOver.

After the wash 0176af paid 250 and granted rank 4. `b121/Paid12`
(`8d46b0e882dc`) has 820 gold, 30 fame, no bounty and the cleared
match state.
All six named saves matched live state. `b122/Cold` matched
rank, kills, condition, six healing potions, balance, reputation
and match flags. Owyn's 01829c moved 18ae5c for bout 13.
Fourth promotion passed.

### Crafted restoration after bout 12

E4 loaded the earned `b121/Purchased` (`a9b7df08aed9`) at normal
difficulty. In the Market District, Bendu bought a novice mortar
from Claudette for 45 gold, then a Daedra Heart and a portion of
Lady's Mantle Leaves from Ogier for 40 and 8. In the Alchemy menu the
pair produced one Restore Health potion, rated at one point per
second for five seconds. Both ingredients were consumed, the
mortar remained, and Alchemy advanced from 5 to 6.

On this branch Bendu won bout 12 with 134.08 Health after using
ordinary healing potions during combat. He drank the crafted dose
after the opponent died, before using the Basin. Health rose to
139.08 over the potion's duration and held there. The bottle was
gone. `e008/AlchemyDoseCold` (`3390940db502`) retained Health,
Alchemy, the mortar and the ingredient debits after a full quit and
load. The warm and cold save comparisons are in
`build/evidence/b-01b1e0a2d8/arena-crafted-restoration-review.jsonl`.
This covers one novice recipe and one dose. Stacking remains open.

## Gladiator

From `b122/Booked13`, the fighter 18ae5c landed 21 sword hits.
Three more drinks, 71.10 player health and 14 kills at `Won13`.
0176b5 paid 250 to 1,070 and raised fame to 31. 018293 booked 18ae5f
in the same process. All at normal difficulty, level 4.

`b122/Booked14` (`2ff7c8302808`) gives E1 a short hostile humanoid
reproducer. Walk to 127671 and up the ramp. NPC_ 029939 has direct
SPLO entries 0a97b1 Entropic Bolt and 05dcb6 Corrode Weapon in
addition to leveled lists.
Here the actor equipped 0977c7 at 22:46:35 and landed twelve sword
hits for 19.41 total. No enemy cast. All five player projectiles
missed. Nine sword hits won the match (`Won14`, 126.59 health).
The aimed combat spell path in `combatselection.cpp` calls a CREA-only
resolver in `effects.cpp`. This is the
[humanoid combat gap](MILESTONE-A-GAPS.md#largest-gameplay-risks-in-priority-order) despite a
playable melee encounter. The expected native cast frequency is unknown.

After the Basin, 0176b8 paid another 250 to 1,320 and raised fame
to 32. 018290 booked 18ae5e with the glass warhammer 0977cb.

### Bout 14 blade and block review

The E1 replay `e001` loaded the earned `b122/Booked14` at normal
difficulty with the installed master. Bendu was a level 4 Warrior
with Blade 41, Block 30 and Heavy Armor 51. He carried the iron
claymore, heavy Arena raiment and Imperial Dragon Helmet. The
Warrior birthsign, Greenspore, Droops and Rust Chancre were active.
The save `Arena14BeforeGate` (`3bdcfb1e9249`) retains this setup
with 146 Health.

The Yellow Team Warrior 18AE5F used her silver longsword for normal
and power attacks. A held claymore block reduced the first power
hit by 15%, with 3.47 Health damage. The player's block hit and the
opponent's recoil both recovered, and subsequent contacts landed
after the block was released. A short Attack press landed one
normal hit. A 1.2-second hold began a normal swing, then replaced
it with a power swing before the normal swing made contact in this
trial. The power swing hit the opponent's block and Bendu recovered
from his own recoil. The sample had no ordinary damage-roll stagger.
See the scoped [stagger and recovery evidence](M15-S4-DELIVERY-AUDIT.md#remaining-acceptance-to-planned-runs).

Bendu won with 118.98 Health after 12 outgoing and 14 incoming
contacts. The claymore fell from 147.84 to 138.59 condition, and
the raiment fell from 1,865.05 to 1,849.43. After the Basin,
0176B8 paid 250 gold. The before-gate, victory and payment saves
matched their live snapshots. Evidence is in
`build/evidence/b-01b1e0a2d8/arena-bout14-review.jsonl` and
`e001/Arena14Block.png` under the same evidence root.

The opponent again used no aimed spell. The installed record gives
her Entropic Bolt and Corrode Weapon, which remain an open combat
delivery gap. This replay resolves the melee matchup. Allied
retaliation and held input across other weapons and frame rates
remain open.

#### Difficulty comparison

E2 cold-loaded `e001/Arena14BeforeGate` at difficulty −20 (normal
is 0). The save kept the same class, level, skills, equipment,
passives, opponent and 146 starting Health. The move and attack
recipe repeated the normal encounter. Contact timing and order
varied after the first block.

The first matched incoming power hit was 3.47149 Health damage
at normal and 1.73575 at −20. Both contacts had the same 15%
block fraction and 49 attack Fatigue cost. This matches the
half-damage expectation from the installed multiplier of 5.
Bendu's one unblocked normal claymore hit at −20 did 9.20
damage, compared with a median 4.50 over seven comparable normal
contacts. The limited sample supports the expected direction and
approximate scale. Later damage also depends on Fatigue and wear.

The easier fight took seven outgoing contacts against 12 at normal.
Bendu won with 135.26 Health against 118.98 at normal. Owyn paid
250 gold at both settings. The easier victory and payment saves
matched live state in a separate process. See
`build/evidence/b-01b1e0a2d8/arena-bout14-difficulty-review.jsonl`.
This checks difficulty for this matchup. Encounter level ranges,
enemy spell use and other difficulty-dependent outcomes remain open.

#### Star of the West

E6 returned to `e001/Arena14BeforeGate` at normal difficulty.
The installed Imperial race record grants Star of the West
(047ADE), a zero-cost touch power. Bendu selected the racial
power from the Magic menu. The first attempt after a claymore
recoil started no cast. After he re-aimed at the warrior, the
release took her Fatigue from 138.66 to 38.66. Bendu was already
at his Fatigue cap of 181. His Magicka stayed at 80.

`e009/ImperialStarUsed` (`38606bcb0e17`) recorded one use.
`e010/ImperialStarRefusedCold` (`d787aa28c908`) kept exactly the
same timestamp after a full quit and load. The same-day Cast
press was refused and the HUD displayed 0 / 1 uses. Evidence
is in `build/evidence/b-01b1e0a2d8/imperial-star-review.jsonl`
and `e010/ImperialStarRefused.png` under that evidence root.
Caster recovery below the cap and the next day's reset remain open.

### Glass warhammer

The losses matter for interpreting the final result. Each run kept
normal difficulty. The driver timed out quitting on the death screen.

| Run | Result or reproducible case |
| --- | --- |
| b122, b123 | Defeats at 22:50:27 and 22:53:45. Three staggers in the first fight, eight misses in the second. All eight named b122 saves verified, including Booked15 and Paid14. |
| b124, b125 | From Paid14, slept 15h and travelled to the Gilded Carafe. The ten weak potions were still gone. Bought five ordinary and one strong for 1,113. Signal 15 while walking in b124, then after saving in b125. Recovered using the verified market Autosave (`8fd0e1e4ab17`) and Resupplied (`7f97a93cbc92`). |
| b126, b127 | Two losses from the resupplied booking. Held power swings exhausted fatigue. Short taps gave 19 hits and 38 misses. Verified quicksaves show gaps of 215 and 212 units. |
| b128 | `OPENMW_OBLIVION_MELEE_TRACE=dynamic:player:0000000000000001` from b126/Booked15. The enemy was eligible and in cone on all 23 queries. All five misses were outside 166.4 reach plus 47 for body radii. Lost after dealing 100.9 of 112 damage. |
| b129, b130 | Further defeats from b128/Entry15 (`4dab969775ee`). Four long shots missed in b129. Nine short-range Flares with a Weak Potion of Sorcery all hit in b130. From 23:19:10 to 23:19:28 at 1995,1656, movement failed to close the gap despite Athletics use. Quicksave `264087ed0637` is a case for F5 near the cluster of bodies. |
| b131 | Same entrance, east route via 2600,1542. Eight spells hit. Misses also here, without nearby bodies. Defeat at 23:23:23. Quicksave `b8407fa2407b` retained 99.39 player health, 52 magicka, no healing potions and 30.85 enemy health. |

`b132` resumed the verified b131 quicksave. The first magic-menu
keypress came too early. Recovered manually from the menu timeout.
Flash Bolt consumed scroll 0888bf, spent no magicka and hit for 20.
Two ordinary Flares hit for 5.7 each. The player killed 18ae5e at
23:25:08. `Won15` had 38.53 health, no scroll and 16 kills. After the
Basin, 017832 paid 300 and promoted the player. Signal 15 after
`Paid15` (`53a91794faaf`). Both named saves matched live state.
`b133/Cold` retained rank 5, 16 credited deaths, condition, 507 gold,
33 fame, no bounty and cleared match flags. 02b1e7 moved 18ae70,
18ae6c and 18ae6d to 091b7d. Fifth promotion passed.

### B2 dependency for the three Gladiators

`b133/Entry16` (`70b7e68546ce`) and the perimeter attempt
`b134/Circuit` (`7694a2b9faf1`) reproduced 33 and 34 incoming hits
to death. Opponents 18ae70, 18ae6c and 18ae6d made 35 and 87
selections respectively, all alternating left/right. Bases 029945–7
have no ZNAM. The default 40 attack and 30 block settings (0038bf,
0038c0) still resulted in an unconditional attack whenever facing and
in reach. No one attempted a block or power strike.

Read-only checks of the installed 1.2.0416 executable (SHA-256 as in
[M15 defaults](M15-COMBAT-STYLE-DEFAULTS.json), local
`original-gate.json`) guided a practical approximation. Attack and block
scores at 546800 and 546d40 use 547b90 for effective skill. Power
at 546930 uses fatigue with explicit 0/100 endpoints. See 6208ce for
the combined score with fCombatMaxHoldScore (initializer 9e9e60,
30), 62094a for selection and 620bfb for hold timing. These are
static observations. No original-game behavioral replay.

Mobile humanoids can now choose to guard, hold, swing or perform a
standing power attack. The target's attack, guard, stagger and knockdown
affect scores. Sample once per decision. For AI the existing saved
melee input holds the remaining time, cleared on retarget. Defense uses
the actual BlockIdle and release path. No player or save schema changes.
Separate work for E1 includes creature and ranged tactics, dodging,
directional power choice, spell and consumable selection, and bare-hand
blocks against NPC weapons lacking a complete hit continuation.

`tactics-01` passed 43 component checks. One engine failure in
DefaultMeleeAiUsesPhysicalReachAndReleasesControlsOnDisabledProcessing
exposed lost readiness before an animation controller binds. Restored
the signal without spending a draw. Isolated `tactics-02` passed,
then `tactics-03` passed all 43 component and 57 engine checks
selected. Runtime `3b5f116dae07`.

At normal difficulty `b135` replayed Entry16 with the same five Flare
attempts. Four hit for 22.8. `Guard16` (`375d5a82fc2b`) matched live
state with 83.37 player health. Clean quit. Process 3252761 (`b136`)
loaded the save from process 3252476. Both held blocks and all three
inputs, targets and strikes matched at load (`guardcheck.log`). 18ae70
had 0.116 s of guard left and 18ae6d had 0.385 s. The engine bound
and released the one-hand and unarmed guards and resumed 18ae6c's
strike 3715. New logs include both power groups, both ordinary sides,
holds, releases and two hits with 0.075 absorbed by 18ae70. The player
lost at 23:46:54 (death modal, harness timed out on quit).
This verifies tactics and restart, leaving bout 16 open.

### Re-equipping

In b137 from b133/Cold, took the 13h Market District route to
A Fighting Chance. Rohssan repaired the raiment, helmet, claymore
and silver dagger for 1, 32, 7 and 24 gold. Two waypoints timed
out where two actors were walking through the arch to the Gilded
Carafe. Advanced to the following point. Claudette's chest still
lacked the earlier purchases. Bought one 009311 and two 00931a for
268 and 132. Back at 17h, `Blades` showed 43 gold and condition
2000/400/168/162 respectively. Equipped the silver dagger. 02b1e7
booked all three again. Process exited 143 on the climb after saving
`Retry16` and `Blade16`.
All three named saves matched live state. b138 loaded Blade16
(`d7fa7f9db05a`) with the dagger equipped at 162, all repaired
conditions, the three purchased potions and 43 gold.
Three Flares hit and the healing potion restored 50. One dagger hit and
30 misses. Defeat. Verified b138/Quicksave (`ee9f0ee5170d`) put
the player at 2036,2032, 128 units from 18ae70. The player stayed
there despite forward input and Athletics use. At the fresh load
in b139, delaying swings let the player approach within 76. Died
again. From Blade16, b140 drove forward with 17 taps in the empty
entrance hall. All 14 selected attacks committed misses, as expected,
while Y advanced from -551 to 393. No general locomotion lock.
Keep the crowded case with F5. No change to animation priorities.

b141 tried continuous strafing and steering toward the selected
opponent via normal movement controls from Blade16, starting on
the east side. Switched to the repaired claymore. All nine swings
landed on 18ae70 for 38 total damage. Four projectiles connected.
The three opponents landed 29 hits for 200.4 damage. Defeat,
death menu timeout, exit -9. The slow ramp run in b140 is consistent
with the three native substeps per frame at about eight frames a
second on this save. The installed walk, run and load settings
match the implementation. No tuning changes.

### Saving after dropping scripted armor

b142 from Blade16 at 313629074d. Equip the iron claymore and
Shift-click four spare Imperial Dragon pieces in Apparel, then the
rusty iron cuirass and greaves. Keep the helmet and Heavy Raiment
equipped. Saving `Light16` failed with **Dangling inventory script
instance**. See `b142/failed-save.png`, process.log and do000–002.
The observer printed a save acknowledgement, with no save-complete
event or save file. Dismissed the modal and quit. Only the two
unenchanted pieces had logged native drops.

ARMO 0add4e, 0addaa, 0add51 and 0add52 each carry SCRI 0be32c,
which has an OnAdd and no locals. The enchantment on the winning
base prevented the native loose-object transfer. The shared stack
move debited those items without moving their inventory script
instances. Permit base enchantments on unequipped singleton armor,
retaining the existing charge, quest, ownership, script and binding
checks. When neither native path can move an inventory script, keep
the item and its owner together and log the refusal. No changes to
the shared inventory, save validator or save format.

`armor-drop-01` passed 70 engine tests including the new transfer
refusal check and built runtime `981cee6920ad`.

b143 repeated do000–002 on the same save. All six transfers logged.
`Light16` (`866f6e6d7572`) dropped carried weight from 290.7 to
158.7. b144 loaded it in a new process and saved `Cold`. Four scripts
moved to the four dropped references (44 through 47 hex) and only
the equipped helmet retained its inventory context (3b). Conditions
375, 775, 400 and 575, no extra ownership, player as dropper.
The pieces slid down the ramp to the door (`Floor`). Faced the
greaves in first person and pressed Space. 0add52 returned to the
inventory with condition 575 and a new inventory script owner 4a.
One OnAdd called SetStage 30 again, leaving the armor quest completed.
b145 loaded `Picked` (`ffb2ad8e75ea`) with the two inventory and three
world contexts unchanged. See `dropcheck-144.log` and `pickup-check.log`.
Both b143 and b144 quit cleanly. All four named saves passed disk/live
comparison and the eight coverage checks passed. This confirms recovery
for the heavy set, leaving other scripted types and the light reward open.
B2 still has six pre-title bouts. The save blocker is closed.

### Three Gladiators at level 4

* b145 put the greaves back down and saved `Rally`
  (`2d5de3957275`). Hit 18ae6c for 78.2 with eleven claymore
  attacks including standing power strikes. At `Quicksave`
  (`25d047ede617`) the player had 74.12 health and 1.64 fatigue,
  18ae6c had 18.47 health and two others were fresh. At 2662,2018
  the player remained still during repeated attacks with all three
  opponents to the west. Defeat, clean exit.
* b146 from Light16. `Edge` (`98be6b2eaa23`) before contact. Kept moving
  and casting until the three trapped the player on the east side.
  `Quicksave` (`96021571040c`) at 2687,2467, distances 47, 56 and 46.
  Changed direction and broke free. Seven hits from ten Flare casts for
  39.9. Lost to 27 hits, death modal and driver timeout (-9). All four
  named saves matched live state across these two processes.
* b147 from Light16. `Grate` (`afb14903e735`) just after StartCombat,
  back to 2046,865 at the ramp lip. Cast too early. One of seven
  projectiles hit. `Quicksave` (`42bb1ed610f8`) has all three still
  approaching. All reached the ramp. The claymore connected three
  times on 18ae70 and 28 times on 18ae6d. One healing potion.
  The player killed 18ae6d at 00:29:06 local. The death callback
  logged handled=false, as expected for GameMode script 022ca4.
  `Left2` (`9c6afe5db6fb`) had **17** kills, fight active,
  player health 62.6 and 80 magicka. 18ae70 had 86.16 health and
  18ae6c was still standing. Lost to the pair, clean exit.
  All three named saves passed disk/live validation.
* b148 loaded Left2. `leftcheck.log` compares seed hash, distinct
  processes, player and three opponent health, deaths and the Arena
  script including credit. 18ae6c had 92.3 health. Backpedaling down
  the ramp, missed with Flare and landed two sword hits. Defeat again,
  death modal and timeout (-9).

**B2 partial.** One more opponent and its credit verified, still 15
completed bouts. No evidence yet of broken fight completion. A level
4 player with one healing potion and an iron claymore lost the
three-on-one matchup. Return after training or stronger equipment,
keeping `b137/Blades` before booking and `b147/Grate` for diagnostics.
Do not tune difficulty to force a win. Review stationary attacks and
navigation in E1/F5 if they also block a better equipped player.


### Bartering scripted inventory

b156 from [MS52](GRAY-PRINCE-PLAYTHROUGH.md#gray-princes-training).
Waited five hours and visited A Fighting Chance at 13h. At
01d15a, Barter → player → Apparel showed an empty sale list.
`b156/no-armor.png`, `Training` (295971b30f0e), `Merchant`
(ff847fd3fc11). 67 gold. Both saves matched disk/live.
Rohssan trades armor. All six spare pieces have scripts.

The trade filter excluded all attached scripts and all script
owners. Allow a singleton with its existing inventory script
identity if only OnEquip or Player-filtered OnAdd can run.
Keep the owner when moving to the linked chest. Fire Player
OnAdd after buying back and rechecking the inventory after
notifications. Keep unowned script instances, bound, poisoned
and quest items out of sale. Scripts
requiring OnSell still need D1. No changes to shared trading.

`armor-trade-01` passed 74 engine tests, runtime 8b9ada3404ec.
b157 from Merchant. Sold rusty greaves 0661c3 for 2 (0661bf,
OnAdd Player and OnEquip Player) and spare Dragon boots,
cuirass, gauntlets and greaves for 219, 405, 56 and 239
(0be32c, OnAdd Player). A click below the Yes button timed out.
Confirmed without a duplicate transfer. `Sold` (9b95a73aef64)
at 988 gold. Separately sold the equipped Dragon helmet,
`Bare` (4862a826e608), 1,182 gold, helmet slot cleared.
Chest 037cd2 acquired the same six identities and conditions
including helmet 354.3. `b157/armor.log`. Both disk/live checks
passed. Continue from Sold to keep the helmet.

`armor-trade-02` on 1601d5e1ed plus these changes passed 74
engine tests, runtime 03c8ef13b4cb. b158 reloaded Sold at 988
gold. Same eight script owners and conditions. Bought back the
rusty greaves for 36, one OnAdd dispatch to the original script
instance ending in 0003 (sequence 26783216), cleared merchant
ownership. Sold again for 2. Repaired the heavy raiment, Dragon
helmet and claymore for 1, 13 and 8. See `b158/coldsale.log`,
`b158/armor.log`, `b158.review` (ColdSale, Returned, Funds
all passed disk/live). b159 reloaded Funds (14b52ac577f4),
932 gold, all eight owners and conditions preserved.

### Returning with training and potions

b159 bought two strong healing potions 009311 for 542 and
one strong frost shield 09847c for 358 at the Gilded Carafe.
Returned by map at 15h. `Carafe`, `Equipped`, `Book16` and
`Stronger` passed live/disk checks. The process ended with
signal 15 on the ramp. b160 fresh from `Stronger` (1f2acb31b4ab)
matched the gear, clock, 16 kills, three enemies at 98 HP each,
player at 146, 32 gold, three strong healing potions and one
strong frost shield. See `b159.review` and `b160/check16.log`.

b160 used the frost shield (09847c applied), all three healing
potions (+50 health each) and standing power attacks (e.g.
15.71 damage, 46 fatigue). `Down1` (d767dbbfb7e5) passed
disk/live. 18ae6d dead, 18ae6c at 38.43, 18ae70 at 93.92,
player at 82.75 with 80 magicka. Defeat, death dialog timeout
and forced shutdown after the save.

b161 restarted from Down1. Five Flare impacts (28.5 total)
and two hits killed 18ae6c. `Down2` (3656e7a6c483) passed
disk/live, 18 kills and 37.38 HP. Lost to 18ae70. Forced
shutdown on the death dialog.

b162 reloaded Down2 with two dead. See `check16.log` in
b161 and b162 for the two fresh comparisons. The inventory
clicks missed. Healed once while retreating down the ramp.
18ae70 followed, defeat and another forced shutdown.

b163 from Stronger concentrated on one opponent at a time.
`Left2` (d37c3bf47ed2) and `Left1` (979bb33c30da) passed
disk/live. Reached the swordsman with 81 HP, dealt 86.5 in 17
hits, took 83.4 in 14. Defeat and forced shutdown. Review
moves the high water mark from 17 to 18 of 26 rank opponents.
Still 15 paid fights. No demonstrated quest failure. Use
`Left1` for the final duel, preserving the pre-bout branch.
Move to independent betting before revisiting this fight.

## Spectator betting

Independent B4 branch before the championship. b164 on
e891618626 runtime 03c8ef13b4cb, from b159/Equipped with 32
gold. At 15h Hundolin 127673 was at his work marker 037875.
Selected Yes, Blue, 25 gold (028273, 01e666, 02a99b, 02a99d).
Seven gold left. Both fighters moved. Door 037874 took the
player to ChorrolArena 01c60f. Door 0273e2 blocked exit with
a message mid-match (`during.png`). Announcements 04216e
and 047c62, gates 027315 and 027359 opened and the fighters
started combat at 01:58:41. Blue 02acd8 had 140 health plus
5 for Luck. Yellow 02acd9 had 140. `Duel` preserved damage
29.23 and 35.60 respectively.

Yellow won. INFO 047c64 unlocked the gallery. After departure,
Hundolin 02c4eb ran both stage 10 results. `Lost` had seven
gold, no Luck boost or match flags, both fighters alive with
140 health, disabled, and both gates locked at 100, closing
animation complete. `b164/sgcheck.log` compares that with
`Blue25` (initial locks 1) and `Duel` (both open at -1).

All seven b164 saves passed live/disk including `Outcome`
(442571b19ed2) and `Lost` (d1c9b7c4f804). Clean shutdown.
ArenaSpectator 028278 ran. Helper 01e691 was stopped with
no script instance at Duel. Keep its reachability open.
Loss reset covered. A payout and another match after time
passes still need verification.

### Payout and a second match

b165 restarted `b164/GallerySteps` (d5cafed35232), selected
Yellow and 25 (02a99c and 02a99e). Seven gold remained in
`Yellow25`. Yellow got the Luck bonus and won (`Outcome`,
4b49639be2a3). Returned normally. Hundolin 02adde paid 50,
both stage 10 results ran, 57 gold in `Settled` (56a891003dbb).
All four saves passed disk/live. b166 reloaded Settled. Both
fighters alive with 140 health, disabled, gates closed at 100.
The gold, quest, time, actor and gate states matched on both
restarts with distinct processes (`b165/sgcheck.log` and
`b166/sgcheck.log`).

Waited 18 hours to 10h the next day. The returning greeting
02a999 skipped the first question. The input driver chose 50
on Yellow (02a99c, 02a9a1) and timed out waiting for a 25
deduction. Continued the actual match without another purchase.
`NextDay` had 57 gold and the reset intact. `Again50` had
seven gold, team and bet both 2, both fighters alive, enabled
and undamaged. `Gallery2` had one new +5 for Yellow.

Blue won (047c63). `Outcome2` preserved the reversed kill
and both open gates at -100. Hundolin 02c4ea paid nothing,
stage 10 ran both results again. `Settled2` confirmed seven
gold, stopped quest, both alive at 140 health and disabled,
both gates closed at lock 100. See `b166/sgcheck.log`.

Six b166 disk/live checks passed including `Outcome2`
(31ff41ca5b4b) and `Settled2` (6a3075118b3f). Both processes
exited cleanly. Three observed matches, both winners and two
stake amounts. This establishes a repeatable pre-title cycle.
Post-title access and recurring champion fights remain open.

### Sixteenth payout

b167 (7c8d39e7d7) reloaded Left1 at 81.31 HP with two dead
(`check16.log`). Used the remaining weak respite and sorcery
potions, seven Flare hits for 39.9 and eight claymore hits
for 66.5. No difficulty change. Final power strike at 02:09:15,
18ae70 OnDeath and victory call 04667b. `Won16` had 17.94
health and 19 kills. Used the Basin (092282). Owyn 01c0cb
paid 300 and reset 091b46. In `Paid16`, 146 HP, 332 gold,
Fame 34, helper quests stopped. 02b1e6 then moved 18ae6f for
the next fight.

`Won16` (9118b7c7fb29), `Paid16` (04993f851b7c) and
`Book17` (0c500611afd0) passed live/disk, clean exit.
b168 fresh from Book17 matched rank, Arena variables, gold,
reputation, stage, equipped conditions and killers for all 19
dead opponents (`booking.log`). Now 16 paid and two more bouts
to Hero. The earlier losses did not require a quest change.

### Elven sword and shield

Opponent 18ae6f at 117 health equipped 0977cd. b168 faced
the opponent on the ramp. Five Flares and 11 sword hits,
defeat. b169 from Book17 saved `Entry17` (86b55b72f1a2)
and circled. Six Flares and 16 hits. Defeat again. Forced
shutdown from both death dialogs. Entry17 passed disk/live.

Little movement during melee in b169. Nine shield recoils and
two staggers at 02:16:04–32. b170 from Entry17 held A in the
empty entry hall before and during ordinary and power strikes.
Y advanced from -538 to -487 before the first swing and to
-298 at the last, about 26 units per second both ways. This
and the b140 forward control do not show a general movement
lock. Keep the crowded collision case separate.

b170 backed away during combat. Five Flares, 23 hits with
79.7 physical damage. Fatigue depleted, defeat with the
opponent about nine HP from death. Death dialog timeout.

b171 from Entry17 backed off farther, spaced power attacks
and took casting breaks. Nine Flare hits, 17 claymore hits,
eight enemy swings missed and five connected. Victory 04667b
at 02:23:14. No difficulty or engine change for this duel.

The Basin restored health, 01c0d1 paid 300 and reset the
cell. 02b1e5 moved 18ae6e for the last Gladiator fight.

b171 exited cleanly. `Won17` (387af4dd394d), `Paid17`
(e17f72ca82da) and `Book18` (6541960ba70f) passed disk/live.
b172 reloaded Book18 at 632 gold, Fame 35, with all 20 kills
and the booking intact (`booking.log`). One bout remains to Hero.

## Hero

b172 (0077746d64) loaded Book18 and faced 18ae6e at 109
health. Continued the backpedal and cast strategy at normal
difficulty. Five Flare hits and 16 claymore hits. Death at
02:27:21. The player survived seven hits with 62.24 HP.
The Basin restored 146 HP total. Owyn 01c0d7 advanced
ArenaCombatants to rank 6, paid 350 and reset 091b46.

`Entry18` (2a3c1380829d), `Won18` (ab994e026c84) and
`Paid18` (c50999f12b69) passed live/disk, clean exit.
b173 `Cold` matched the save chain, rank, 21 kills and
killers, equipment condition, Fame 36 and 982 gold
(`check-rank6.log`). Wait reported airborne on the raised
spot at 1530,2270,6064 beside Owyn. Stepping back to
1559,2232,6060 gave solid ground and allowed a 15-hour wait.
At 10h 02b1e4 moved 18ae5d into place (`Book19`).
Hero passed. Three bouts with five opponents remain for
Champion. Title and post-title fights are separate.

### First Hero fight

b173 from Paid18. 18ae5d at 131 HP. Nine Flare hits and
26 claymore hits. Ten incoming hits. Victory at 02:32:52
with 34.99 HP. Used the Basin. Owyn 01c0dd paid 350, then
02b1e3 moved 18ae58. `Cold`, `Book19`, `Entry19`, `Won19`
(94917a85579d), `Paid19` (4b2a5842383d) and `Book20`
(4ebcfe2c4da4) passed disk/live, clean exit.
b174 fresh from Book20 matched rank, 22 kills and killers,
equipment condition, 1,332 gold, Fame 37 and the booking
(`booking.log`). Two Hero bouts left.

### The Gray Aegis

b174 on 34a754d560. 18ae58 entered with 77 HP, wearing
shield 02996a (slot 8192, condition 375, ENCH 0977bb,
RSMA 100). Six ordinary Flare hits for 5.7 each removed
34.2 HP before melee. The shield was still equipped and
intact. See `Entry20` (53d29e62dbc5), `AfterFlare`
(261348aa4bd5), `shield.log` and `process.log`. All four
saves checked, clean exit. Discarded this victory for progression.

Active NPC resistance queries now include worn TES4
apparel. Equipment owns the increase. Low process and
unequipped items leave the underlying values alone.

Fix bfab22dee4. `aegis-01` failed to compile using RefData
for count. Corrected to CellRef. `aegis-02` passed all 232
engine tests including four installed magic cases and
`ActiveNpcUsesOnlyWornIntactApparelForMagicResistance`.
It combined Resist Magic 100 with a weakness of 10 and
Resist Frost 20, checked a binary round trip and both
removal and breakage. Runtime a667b4f8d616.

b175 loaded b174 Entry20 with unchanged equipment, 22
prior kills, 1,332 gold and Fame 37 (`booking.log`). Five
Flare hits for zero, one miss. Saved before the first swing.
77 HP, shield still at 375, no saved AV64 modifier. Compare
`b175/resist.log` with `b174/shield.log`. This checks one
of 50 apparel sources for RSMA. Other sources, off-cell
queries, reflected spells and absorption remain separate.

20 claymore hits, 12 incoming. Opponent killed at 02:52:47
with the player at 125.33 HP. Used the Basin. Owyn 0176be
paid 350 and reset 091b46. `AfterFlare` (ed09fcc8cb43),
`Won20` (2f33cc4a6ba4) and `Paid20` (0da3548bc375)
passed live/disk checks. Clean exit. b176 fresh from Paid20
matched rank 6, equipment condition, 23 kills and killers,
Fame 38 and 1,682 gold (`booking.log`). One rank bout left.

### Champion booking

b176 from Paid20 travelled to Chorrol North Gate. Interrupted
by signal 15 outside the guild. Recovered from the arrival
Autosave afdb4c54db42. Checked separately with `lastauto.py`
since the named checkpoint verifier excludes autosaves.
b177 matched at load, waited nine hours and entered 0008a8.
Opened the interior wooden door 000de3 and traded with
Angalmo 023508. Bought three each of 009311 for 717, 00931b
for 432 and 098496 for 453. The first two stacks sold out.
Two regular healing potions remained in 024a26. Returned to
the Arena and waited 12 hours. `Guild`, `Supplies`,
`Prepared` (ec8f52f4bc71) and `Book21` (57630df57bbf)
passed, clean exit. 02b1e2 moved 18ae5a, 18ae59 and 18ae57
to 091b7d, disabled 146840 and moved Porkchop 146842 to
064d32. SetEssential 14683e 0 succeeded.

b178 fresh matched 23 kills, equipment and rank 6, Fame 38,
80 gold, all four actors in 091b46 and both inventories.
See `booking.log`, `book-stock.log`, `check-potions.log`
and b177's checks. At entry the archer had 80 HP, the
shield fighter 136, the mage 63 and Porkchop 150.

### Silver arrows

b178 `Entry21` e8a5aa2ce9f0. The player and Porkchop
against three. On 04666f the boar started combat against
18ae57, killed him and then 18ae59. A player swing hit the
boar for 6.31 and he turned on the player at 03:06:49.
The player survived and killed 18ae5a. 26 kills counted.
Used the Basin. 0176c4 paid 500, rank 7, stage 40.
`Entry21`, `Left1`, `Won21`, `Paid21` passed, clean exit.
Diagnostic only. Review allied melee retaliation under E1
before changing it. 18ae57 punched the boar. No spell
release. NPC casting including LVSP remains E1.

18ae5a owned ebony bow 0977d0 and one Silver Arrow 01efd4
but struck barehanded 19 times and fired no arrows. The
NPC selection filter rejected resistance bypass (bit 0)
even though playback, restoration and impact handle it.
Now accept that flag on bows and ammunition. Other ammunition
flags, enchantments and attached ammo effects remain out of scope.
`silver-01` passed 38 engine tests. Runtime d2c16dae45dd.

b179 with 824fc0de0e loaded the same Entry21. The archer
equipped the ebony bow and released 31 silver arrows where
previously the archer used only fists (`silver.log`, `silver.py b178 b179`).
The first three hit the player for about 9.5 apiece. Porkchop
killed the mage. He again turned on the player after being
struck. The archer killed Porkchop, teammate 18ae59
and finally the player. Exit -9 after defeat. Recovered
`Left1` (9c1eaa78b7af), checked live/disk before the defeat.
No healing left, one strong sorcery potion, 73.25 HP against
35.36. Archer still had bow and silver ammunition equipped.

b180 from Left1. Silver arrow 169 as in b179, 9.38 damage.
Six Flare hits for 34.2, unable to close straight across
the ring. Defeat, exit -9. b181 loaded the same save with
25 counted, same killers, bow, ammunition and health
(`booking.log`, `final.log`). Moved west first past
1574,2575. Three arrows struck scenery. One Flare, last
sorcery potion, six more Flare hits. Death at 03:17:53.
Survived with 26.56 HP.

## Champion

b181 `Won21` c545d395ef68. Used the Basin, returned to
Owyn at 03:19:00. 0176c4, 500 gold, 091b46 reset,
ArenaDialogue stage 40. `Paid21` ca8d508eddeb. Both
saves checked, clean exit. b182 `Cold` matched 26 deaths
and killers, faction rank 7, stage 40, equipment condition,
580 gold and Fame 39 (`check-rank7.log`). Agronak greeted
the player with 03a907 and both challenge choices
(`b182/champion.png`).

**B2 passed.** Seven promotions, 21 of 21 ordinary matches
and 26 of 26 rank opponents accounted for. The Grand
Champion fight and repeat bouts are separate. Keep
`b181/Paid21` before the challenge.

## Weekly challenge

B4 on the [Grand Champion](GRAY-PRINCE-PLAYTHROUGH.md#championship-after-training)
route, runtime d2c16dae45dd, same official profile. b186 reloaded
`b185/Valor` at level 4. Ysabel 03d62b advanced ArenaDialogue to
100. The Ready topic opened three options in 02c338 (`menu.png`).
One boar, 02c339, set FightType 1 and ReadyMatch, unlocked the
gate, enabled and moved 03d7a1. Saved Boar, then Den inside 03d7b2.
Two announcements and both gates opened at 03:38:28.

Boar closed from the far side and landed five power hits for
99.84 damage. E1 should check the timing of power-only attackers.
There were 18 unavailable ordinary left selections and ten available
power selections. The official boar directory contains three power
strike clips and no ordinary strike. This did not prevent attacks.
Five Flare hits and 15 melee hits killed it at 03:39:00. OnDeath
03cc0c counted one, FightOver reached 2 and 093cdb played.
BoarDown retained the killer and 56 health (`b186/check.log`).
Returned via 03d78f. Basin 092282 restored health to 156.

Ysabel 03cc0d paid 90 gold from 047c7f. That is a lower
eligible entry in the fork's interpretation of LVLD 80.
Exact native selection unverified. Stage 10 locked the gates at
100, reset the interior and left the boar alive and disabled.
Saved Winnings (`18902163b1db`) with 1,670 gold, ReadyMatch 0,
FightOver 0, KillCount 0, Victory 1 and OneWeek 54. Immediate
refusal 03d7b6 (`early.png`). Clean exit. All six named saves
checked against disk. b187's fresh Banked matched these values
and both quest stages (`b187/reload.log`).

### Seven-day reset

b187. Used Wait six times for 24 hours each. DaySix
(`af724c0c74fd`) still had Victory 1 on Frostfall 18 at
18h. Ysabel refused again with 03d7b6. Waited 16 hours
into Frostfall 19. The script tests GameDaysPassed.
Victory cleared at the calendar boundary by 10h, before
168 elapsed hours. Week (`32e6dd6fc4f9`). Both gates
locked and opponent alive but disabled. 02c338 offered
all three options again. Rebooked the same boar in
Rematch (`5f17269e2f81`). ReadyMatch and FightType 1,
live opponent enabled, entrance unlocked, 1,670 gold.
See `b187/six.png`, `renewed.png`, `check.log`. All four
named saves matched disk, clean exit. b188 loaded Week
on a separate branch. Reset matched gold, quest, gates,
opponent and controller state (`b188/reload.log`).

Hundolin still accepted bets. Blue for 25 (02a99b and 02a99d),
then 037874 into ChorrolArena. Legacy local script warnings for
02ade2/02ade3 on entry. Both contestants engaged, Yellow killed
Blue at 03:49:54 and 047c64 announced the outcome. Returned
via 0273e2. Loss 02c4eb, stage 10. Gold 1,670 → 1,645 with
no payout. Both alive with 140 health, disabled in Settled
(`b188/sg.log`). See [the separate win](#payout-and-a-second-match).

**B4 passed.** Arena integration at `0e2d894c04`,
`arena-integration-01/verification.json`. Component 3,585,
engine 2,640 including installed tests with OBLIVION_UI_DATA
and OBLIVION_COVERAGE_DATA, sanitized ESM4 suites 1,231
(ASan/UBSan, no leak check), Python 1,212. The rebuilt
runtime used for b188 has SHA-256 prefix e08050107e13.
The untracked plan and existing local Star verifier edits
were present. D3 retains disqualification, light reward and
the other challenge route. E2 owns higher-level encounters.

All six b188 saves matched disk, clean exit. b189 reloaded
Outcome (`7c7ecb4e7601`) before leaving, matching open gates,
bet, gold, damage, killer and both enabled actors in a new process
(`b189/sgcheck.log`). Keep Week for independent play without
a bet or new booking.

## Thieves Den reset

C3, runtime cab8ec3b561e, [all official plugins](HORSE-ARMOR.md#adding-the-full-set).
This override caused the load failure fixed in c900acefb7.
Checked execution as well as migration. Kept b181/Won21
before payment. c012 loaded with 26.56 HP. Dismissed
the seven notices, left via 091b75, used the Basin and
returned to Owyn. At 09:33:42 INFO 0176c4 paid 500,
promoted the player to rank 7, reset 091b46, set
ArenaDialogue 40 and Arena 10. Dispatch 28650381
used 02991f@dlcthievesden.esp/quest-result/stage=10/entry=0/unit=0.

Paid 6516ac4120a1. `dlc/reset.py` and `c012/test.log`
compare b181/Paid21. Same 580 gold, Fame 39, rank,
26 defeated opponents and killers, gear and first
ten controller variables. Both quest records identical.
091b7e, 091b7f and 127670 locked at 100. No crew
journal in the controller. Selected The Arena at
the promotion. Same challenge objective in the active
journal and a single green local marker, no redirect to
the cove. See `champion.png`, `journal.png`, `target.png`.

Fresh c013/Rank 917ceb9f47f2 still matched (see
`rank.log`). Direct steering stalled, walked around
through (1709,2022) as in b182. Agronak offered both
challenge options at 09:36:13, 03a907, `champion.png`.
Both named saves matched live. Clean c012 exit. c013
ended with driver timeout and exit -9 on quit with
the choice open, after Rank and the dialogue check.
No clean exit claimed for c013. Crew purchases and
their journal and target effects remain open for C2.

### Adoring Fan

Separate B4 continuation from b235 Gate, on
ede292fca9bd. b236 met the Fan (0aed41) in the
Arena District. Follow INFO 0aed46 set ArenaIC
FanFollow. Follower 0b505d5da041 and Followed
9682f0452ffa show package 0aed47. As the player
moved about 800 units, the Fan moved with them
and closed to within 47 units. Cold b237 WithFan
3720d7b3e4a8 kept the package. The Fan crossed
the exterior cell boundary and resumed following.
See `fan-course.log` and the b236 and b237 reviews.

Wait INFO 0aed4e cleared FanFollow and set FanHold.
Stay 25a494261bf1 verified both local values. After
the player left, Stayed 5879ddfbe33f still had the
Follow package. The Fan moved another 492 units.
This reproduces from a saved quest-variable change.
The bounded AI package recheck watched object
script variables. It now also watches quest locals
for conditional followers and their waiting packages.
See `fan-locals.log`, `b237/process.log` and `control.png`.

On runtime 55721f27528d, b238 started from b237
StillHere and replayed Wait. At 13:36:16 the AI
selected 0aed50. WaitHere 83c2af20fba9 and
Stationary 327ec4012938 show identical Fan positions
as the player moved away. The final walking waypoint
timed out near a wall. The intervening player and Fan
positions still establish that the Fan stayed.
Talked again and chose Follow. The AI selected
0aed47 at 13:37:21. Resume e30f6a27aa33 and
Rejoined d7193b138486 show the Fan following again.
See `b238/replay.log`. Focused gate `arena-fan-ai-01`
passed 64 engine tests. B4 follow, wait and resume
verified. The separate dismissal branch stays open.

#### F6 Fast travel to the Market District

From the earned `b238/Rejoined` save (`d7193b138486`), Bendu used
the world map at normal difficulty to travel from the Arena
District (01BD49) to the Market District (01BD1E). The same Fan
reference 0AED41 arrived 92 units away, still in Follow package
0AED47 with Bendu as leader and target. Keep
`f022/FanAfterFastTravel` for the restart case.

The fresh process restored the Fan at his saved position. Bendu
walked south along the Market District street and the Fan closed
to within about 125 units. `f023/FanMarketFollowCold` retains the
same actor, package and companion group. Find the matched live
and save observations in `fan-fast-travel-review.jsonl` and the
18 focused AI and map checks in
`fan-fast-travel-focused-01/verification.json` under
`build/evidence/b-01b1e0a2d8`. Waiting followers, long separation
and horse transitions were outside this trial.

### Two Trolls contact

At earned level seven after the weekly reset, Ysabel offered the
two-Troll bout (02c340). Both moved into the pit (02c342 and
03d7a7). Before the fix, four Flare hits registered and melee
registered in neither direction. Both Trolls stayed alive in the
two post-combat diagnostic saves. Use `b252/TwoTrollPit`
c2577cadc096, before opening the gate, for a clean replay.

The authored Troll ability 02b545 combines weakness to fire and
continuous health restoration. The latter now runs through the
resident health update while the weakness stays in its existing
passive actor-value slot. This admits ordinary creature melee
with both effects present and also applies to the medium
Tidewater Troll. The `arena-troll-regeneration-01` gate passed
138 cases, including the paired-effect regression. Runtime SHA-256
prefix 3e41da2eb51f. Fresh `b253` loaded the same pit
save. On normal difficulty the player landed five melee
hits, and the two Trolls landed 20 between them before
killing the player. See `b253/process.log` and `b253/TrollGateOpen`.
The character had 194 health and a worn iron claymore.
The two-Troll victory and payment remain open.

On the separate earned level-seven branch, Ysabel refused a
rematch before seven days and offered both Trolls after the
reset. `b254/FreshClaymoreTrollPit` 9312bb58ada9 has a
full-condition iron claymore, 194 Health, and 291 gold.
An interrupted movement sequence stopped the first attempt
at the opening gate until the Trolls killed the player.
The normal load menu restored this checkpoint. The second
attempt registered seven Flare impacts, 16 player melee
hits and 20 incoming melee hits. The first Troll (02c342)
died and its authored death script played the crowd cheer.
The second Troll (03d7a7) killed the player. See
`b254/process.log` at 16:42:34–16:42:58. Resume from the
pre-bout save with a stronger loadout for the two-Troll
victory and purse.
