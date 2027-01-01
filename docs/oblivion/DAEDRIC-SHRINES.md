# Daedric shrines

## Eligibility

B5 starts at `8bf1de7198` from the [Arena](ARENA-PLAYTHROUGH.md#seven-day-reset)
branch of the earned main-quest character. Same Oblivion.esm,
normal difficulty, player controls and local evidence root
`build/evidence/b-01b1e0a2d8`. Counts and alternate results belong
to the [quest inventory](../../scripts/data/oblivion_compat/coverage/Oblivion.esm.tsv).

These are entry checks from the installed statue scripts, read via
the ACTI SCRI link. Each higher level or missing item is a separate
prerequisite for B5. No unrelated quest completion assumed. Script
requirements alone give no gameplay credit.

| Shrine | Script | Level | Entry or item to obtain |
| --- | --- | ---: | --- |
| Azura | 01ebe7 | 2 | Glow dust, 05–07 or 17–19 |
| Boethia | 01ec8e | 20 | Daedra heart |
| Clavicus Vile | 026b23 | 20 | 500 gold |
| Hircine | 01ec54 | 17 | Wolf or bear pelt |
| Malacath | 01ec30 | 10 | Troll fat, also check Orc response |
| Mephala | 01ecd9 | 15 | Nightshade, midnight to before 06h |
| Meridia | 01ebfd | 10 | Ectoplasm, bonemeal or mort flesh |
| Namira | 01c10b | 5 | Personality at most 20 |
| Nocturnal | 026ac8 | 10 | No item for initial request |
| Peryite | 01ec95 | 10 | No item for initial request |
| Sanguine | 01c141 | 8 | Cyrodilic Brandy |
| Sheogorath | 026ae3 | 2 | Lettuce, either yarn, lesser gem empty or with petty or lesser soul |
| Vaermina | 01ec11 | 5 | Black soul gem, empty or filled |
| Hermaeus Mora | 01ef79, 01ef7b | indirect | 14 counted completions, MQ08 at least 10 and sleep. Brotherhood visit can take precedence |
| Molag Bal | 026b3f | 17 | Lion pelt |

## Azura

Reused [offering](MAIN-QUEST-PLAYTHROUGH-HISTORY.md#azura-at-dawn),
[mine](MAIN-QUEST-PLAYTHROUGH-HISTORY.md#gutted-mine),
[reward](MAIN-QUEST-PLAYTHROUGH-HISTORY.md#the-star) and
[Martin](MAIN-QUEST-PLAYTHROUGH-HISTORY.md#blood-of-the-daedra-complete).
Independently checked the two retained saves from chapter star
and ritual in `build/evidence/campaigns/ctest/campaign-tests/main-jnydrisy`.
Both hashes match `main-journal-69/results.json` at difficulty 0.
In `da/star.log`, Star d28ce4b40235 → Ritual 1b37363c1879,
DAAzura 100 throughout, MQ08 20 → 100, 000193 one → zero.

Separate [installed menu checks](M19-UI-EVIDENCE.md#additional-installed-menu-checks)
show a rat filling the Star, recharge emptying it, a second capture
and a human instead filling a black gem after load. That establishes
reuse in the menu course. D6 still needs a connected earned route
with another artifact given to Martin, the Star retained and the
effect on later availability checked. The Arena branch already
surrendered its Star.

## Namira

### Level and supplies

From b188/Outcome, picked up four player-owned Cheap Wines in
the gallery (0a7048, 0a7037, 0a7047, 0c49d4), settled the loss
and returned to the Bloodworks with 1,645 gold. No crime
incidents. Bedside 76741e53e295, Warrior level 4 with 12
major advances and Personality base 50. After [Lucien's
visit](GRAY-PRINCE-PLAYTHROUGH.md#first-sleep-after-surrender),
slept an hour. Chose Strength, Speed and Endurance to 64, 55
and 67. Fifth 9b8800a15c28, level 5, two advances left.
b189 terminated with 143 walking out. All five named saves
matched disk. b190 reloaded Fifth, checked again in Departure.
Health 168 with Valor, four bottles, Namira unstarted. See
`b189/preflight.log`, `level5.png` and `b190/level.log`.

### Shroud

From Wildeye Stables walked to the shrine, b190/Approach.
At Personality 45 Hjolfrodi's shrine topic and first answer
(01ce98 → 01ce9a) gave stage 10. Pressing Space at the
statue refused the player (`statue-check.png`). Drank four
Cheap Wines. Unappealing had zero wine, Personality 5
and 40 magicka. Her new greeting 01ce95 gave stage 20.
From (47047,141144,22284) look up at the statue, Space.
All five speeches played. Control returned, door 01759a
enabled, stage 30 and spell 01cea4 granted. See b190
`pregate.log`, `checkwine.log`, `accepted.png`,
`stage30.png`, `stage30.log` and `process.log`.

On 3951602f53 F3 showed no cost (`selected.png`). After
the drain wore off, aim downhill and cast. Descent and
Tested both have 80 magicka and next projectile ID 271
(`casting.log`). The same input with Flare spent 13 and
launched 271. This isolates A4's no-delivery result from
the earlier magicka drain. E3 should also check waiting
with active potions. One hour of waiting before Shroud
left the wine effects active.

All 12 named snapshots matched the saves in `b190.review`.
Unappealing 3cef056991b6, Shroud eb1b9fce2020, Tested
329ca673489b. Quit and loaded Tested in b191. Continued
still had stage 30, the spell, no wine and Personality 45
(`reloaded.log`). Two eligibility responses and the grant
are covered. All four priest outcomes are still open.

### Anga

b191/Anga c64655002cce reached door 01759a on foot after
the focus test above. Journeyman Athletics en route. Gate
`shroud-02` at 33ce451c2c passed 94 including both installed
single-script targets, price versus school and mixed spell
rejection. Mora's trap has only a resolver check here.
b192 and b193 use 498b358c79bb.

* Entered cell 016640 and saved Priest b2278d269d9b before
  casting. Cost 67 (`b192/price.png`). C with the priest
  moving missed, 80 → 13, no target timer or quest flag
  (`Hit`, `miss.log`). Switched to first person with R and
  aimed down the passage. 01ceb7 alone received the effect
  (Struck 66cd4eb7a1ca). His script saw IsSpellTarget,
  swapped 02cf9f for 084aa2 and set priest4. Three
  Forgotten started combat. The effect's own assignment of
  GetSelf to a short raised OBSV003, sequence 31383506.
* Quit and reloaded Struck. Timer 119.85 → 118.89 seconds
  on the same actor, source and caster, no repeat start
  (`b192/struck.log`, `b193/reload.log`). 05dca7 killed
  the priest. His death counted once. The timer continued
  on the body to 3.20 seconds in Forgotten and was gone in
  Expired (`b193/outcome.log`, `b194/expired.log`).
* Next to 01cea6 at (1390,1128,-614), Dark → Lit → Unlit.
  Equipped one of three torches, then put it away. Left
  slot 0 → 262144 → 0. His response flag went 0 → 1 → 0.
  Four PickIdle calls for that actor, all during the lit
  interval, including onehandyield 084ab6. See b193
  `torch-check.log`, `cower.png` and `process.log`.
  This exercises the proximity response. The separate
  combat confidence branch remains untested.

### Killing a Forgotten

In a separate branch from b193/Unlit attacked 01cea6 with
Flare and claymore. Player credited with kill, stage 110
and explicit failure journal (`b193/failure110.png`).
Shroud removed and Hjolfrodi lost essential status. Quit
after Expired 970f81eb5ed7. b194/Failure110 700d067aacbe
confirmed the death, 110, no spell in F3, no ring and
Mora's count still one (`b194/check.log`, `absent.png`).
All 17 named saves across b191–194 matched their live
snapshots. One of three journal endings now covered.

### Numeric quest member on impact

`shroud-03` b85a5254bf0e passed 84 focused tests. Replayed
from Priest, R for first person, aim at 01ceb7 down the
corridor, C. In `b195/process.log` start sequence 31261465
ran without OBSV003. Fourth has one timed instance, the
fourth priest flag, changed torch and a numeric value in
the quest's last local (`fourth.log`).
For a ref written to a numeric external member, use the
resolved FormId with the VM's existing destination limits
(32767 in this short). An approximation. This member's
only subsequent reads in the installed quest are comments.
Priest identity comes from IsSpellTarget on the individual
references. Ref-typed members still use stable keys.

### Four allied kills

From b192/Priest in `shroud-03`, used the narrow passages as
cover, restored magicka between casts and let the Forgotten
fight. In b195, four direct hits changed all four torches and
the scripts issued 12 StartCombat calls. No OBSV diagnostics.

| Priest | Hit save | Killer |
| --- | --- | --- |
| 01ceb7 | Fourth | 01ceb6 |
| 01cea0 | First | 05dc9a |
| 01ceae | Second | 05dc9e |
| 01ceb2 | Third | 01ceb4 |

Priests killed 05dc9b and 05dca3 without triggering player
failure. `Objective` 12d3064b01c0 at 40 has the four flags and
four deaths. See `b195/{process,objective,requirements}.log`.
Opened gate 04d121, operated button 04d12f and crossed plate
04d149 to pass walls 04d147 and 04d148. Escaped the undead
with Heal Minor Wounds. `Return` 4860646897de outside Anga.

The first trip back failed. Travel refused, then a road bandit
killed the player. Reloaded Return in b196. Engaged exterior
0a7030 on the slope, won using Flare and claymore, and could
travel normally despite leaving two undead in the ruin. Used
Space facing 01e70b at (47085,141146,22284). Two speeches,
stage 100 and reward journal (`b196/success.png`). Hjolfrodi
lost essential status, Shroud removed, one Ring of Namira.
Both the artifact statistic and Mora local 12 went from one
to two. See `b196/ending.log`.

Equipped through F2. Ring e6233c0542a3 → Worn f959c2eeb690
(slot mask 64). F3 Active Effects showed Reflect Damage 12
and Reflect Spell 10 (`reflections.png`). These are equipment
effects. Saved raw AV 59 and 53 stayed zero. Later
[melee contact](#reflect-damage) checks the live modifier.
Spell reflection on impact remains open for E3.

### Killing a priest

Separate b197 from Priest, Flare and claymore against 01ceb7
instead of Shroud. Player credited. Stage 105, failure text
(`failure105.png`), Hjolfrodi no longer essential, no spell
or reward. The journal blocked the observer's idle request
until Continue. Quit after PriestKill 9b0bf7af1463. Fresh
b198/Failure105 70997fb59052 confirmed one death and no
increment in either counter (`b198/check.log`, `absent.png`).
All 14 named saves across b195–198 matched live snapshots.

### Namira review

Fresh from Worn, `b199/Reward` f5aa820bf8d8 confirmed stage
100, four killers, ring worn, both counters at two, Shroud
absent and both displayed effects. See `b199/initial.review`,
`check.log` and `ringcheck.png`. B5 now has all three Namira
endings, up from one. Two of 15 shrines have a demonstrated
reward. Next check the offerings for Sheogorath.

## Sheogorath

### Gathering the offerings

From b196/Worn in b199 (`shroud-03`, normal difficulty,
level 5). The opening checkpoint starts at `d58b75579b`.

* Mystic Emporium. Waited eight hours outside. Calindil's
  package unlocked the door. Bought one empty Lesser Soul
  Gem 023d69 from 01d214, chest 038007. Gold 1645 → 1603.
* Waterfront. Boarded the Bloated Float and went below deck
  via 03531a. Took yarn 025205 from shelf 0365f0 with Space
  at (-409,-25,-51). Lettuce on this deck was behind locked
  storage door 0353d7. Left the storage room alone. No
  overnight stay. See `b199/yarn.log`.
* Applewatch. At (4433,150367,27027), Space on 05464a
  harvested lettuce 033681. `b199/Offerings` at stage zero
  has one of each (`sheo-stock.log`, `pickresult.png`).

Travelled to Five Riders Stables, then north on foot via
Undertow Cavern. On the diagonal up to (75008,-113920,2064),
the driver timed out after 21 seconds. Arrived two seconds later
(`b199/process.log`, course 144). H7 can compare the slowdown
from the long run against the fresh approach. All four named
saves matched live snapshots, including Hillside 04eadab2be66.
Quit and continued from Hillside in b200. `Village` at
(72263,-112735,2186) has Border Watch marker 01779f discovered
(3), all three offerings intact, five sheep enabled, no rats or
dogs active, zero recorded quest deaths (`sheo-village.log`).
B5 review — all three prerequisites acquired and persisted.
Still stage zero. Next reach the shrine and try the offering.

### Altar and missing speech

Walked north from Village. Pilgrim in b200 has both map
markers discovered (3). At dusk Gregory Arne was out of
reach. Spoke with Beewos (INFO 026add, stage 10), then
asked Ferul Ravel about the shrine and requested an
audience (026ae1, 20). See `hint.png`, `instructions.png`,
`sheo-asked.log`. From Asked near (75609,-87772,3371),
face the pedestal of 026ae6, Space, Yes.

* At `c6aa9d2960`, b200 removed each item once and reached
  30, but five Say calls all returned zero seconds (097612
  through 09760e). See `b200/process.log`, `silent.png`,
  b200/Silent and `b201/sheo-silent.log`.
* The expanded master selects these specific INFOs outside
  the Isles. All five matching MP3s are in the installed
  Isles Voices BSA (`sheo/archives`). Normal automatic
  discovery already includes it. The campaign's explicit
  archive list bypassed discovery. Its base profile had
  just meshes and textures from that expansion.
* Mounted both audio archives for the expanded master in
  the common GOTY campaign profile. No extra plugin,
  substitution or change to ordinary engine discovery.
  The manifest test caught both missing base profiles,
  then 35 campaign, runtime and map tests passed
  (`sheo/voice-{before,after}.log`).
* Replayed from b200/Asked 6e84d22d1246 in b201 on the
  same runtime. Voice index 14,467 → 19,340 INFO keys.
  Five of five selected responses matched, playback
  logged for each. About 55 seconds to return control,
  stage 30, Border Watch still discovered. OpenAL null
  device, no audible-output claim. Compare
  `b201/process.log`, `accepted.png`, `sheo-offer.log`.

The stage 105 result has a comment about entering the Isles
first. No corresponding SetStage call in a plain-text scan of
the installed base master. Reachability remains open. Do not
equate this with Haskill's conditional reward text at 100.

B5 review — segments through 30 now pass. All five named
saves across b200–201 matched snapshots. Fresh from b201/Quest
2e927d96eb6a, b202/Reload retained both markers and 30, no
remaining offerings or repeated speech (`sheo-cold.log`).
Next check the prophecy dialogue with Ri'Bassa at Border Watch.

### Prophecy and theft

B5 from `10cc2838fa`. After travel from the shrine, found
Ri'Bassa 026aee outside at night. In b202 chose the scholar
answer to K'Sharra Prophecy, then Three Signs and asked about
the third sign (026af7, stage 40). Border Watch topic gave
45 (0b122c). Both journal pages after leaving the dialogue
(`prophecy.png`, `suggestion.png`). Signs 0520cd543551.

In a separate attempt accidentally took mead from the counter
and tried to pickpocket Display Case Key 08dd5f. S'thasa
voiced a warning and remembered the attempt. No transferred
key or bounty (`b202/Attempt`, `inn.log`, `pocket.png`).
All three b202 named saves matched.

Cold from Signs, b203 used Space in sneak at the case 08c269
from (262,-58,-116). Set pins 1–5 manually, Up then Return
on each logged click. Took 115eda with Space. Olroy saved
eight picks, unlocked case, one cheese with S'thasa's owner
key, empty world stack and no bounty. See `case.log`,
`pins.png`, `open.png`. No claim about witness detection.

### Infestation

At (70611,-113079,2629) aimed into pot 03e203. Space, Yes.
One 08c26a removed, stage 47, 11 rats enabled through
08dfea. Five reached marker 08dfe7 for 50, enabling the
sixth sheep. See b203 Cheese, Vermin and `sheo-*.log`.
Ri'Bassa completed delivery 03e20d. Delivery save has one
dose on the ground at (70826,-112805,2630) and one still
carried. Took the first with Space. Powder has one 026b08,
world stack 45 deleted (`drops.log`, `poison.png`).

All five b203 saves matched. Fresh from Powder 765355db0988,
b204/Reload retained the collected dose, deleted stack, seven
rats counted and 50 (`drops.log`, `cohort.log`). The first
sign passed. Second delivery 03e20f remained in phase 2
around (71203,-112845,2545) among rats on the steps to the
square (`b203/stuck.png`, Delivery and Powder). Check for
movement and the package-end conversation separately. The
first dose suffices to try the feeding trough.

### Feeding trough

In b204, Ri'Bassa remained near the steps after loading.
A normal four-hour wait by the pen completed 03e20f. The
package-end script set its quest flag. The player was outside
BorderWatch and saw no automatic conversation. Trough has
ground stack 46 at (72087,-112786,2223), 45 still deleted,
one dose held and none left with the shaman (`drops2.log`).
All 11 rats had reached the marker. Retain live crowding on
the steps for F5 and the in-cell conversation for D6.

Opened gate 093e85, approached 026b03 at (71972,-115919,2265),
Space, Yes, Done. One poison consumed. Feed f725ed4b7a6d
retained poisonVAR 2 and six feeding timers at 3.42 seconds.
The runner exited 143 before the result. All three named
saves matched snapshots. Fresh b205/Reload retained all six
assignments with timers at 4.68 (`b204/timers.log`,
`b205/reload.log`). Death callbacks 309–314, six livestock
deaths and 60. Speech 09760c played, then 65. Center retained
all six deaths, all rats disabled, and no dogs active
(`b205/second.png`, `center.log`). Second sign passed.

### Rain over Border Watch

Keep b205/Storm c2ee3ef5852f just west of the town square.
On b85a5254bf0e walk to (71618,-112756,2413). Quest 0146ad
disabled controls. After 30 seconds it enabled parent
026b86. Stranded f762e407d272, 41 seconds later, retained
stage 65 and zero deaths. Twelve dogs landed alive and 18
were still at their original altitude. All 30 enabled.
The required 14 OnDeath calls were impossible. See
`b205/stranded.png`, `b205/sheo-dogs.log`, `fall/before`
and the four matching save comparisons in `b205.review`.

The Oblivion movement pass now includes actors overhead
within horizontal range. AI and visibility retain their
distance checks. On ground contact, native health takes
one environmental debit even without a jump animation.
No quest, species, NPC or location test.

The original 1.2.0416 image (SHA-256 a8f313845c15…,
`fall/metadata.json`) initializes six fJumpFall settings at
009EAF50–009EB05F. 00535297 sets the speed gate and
00890740 accumulates time above it. 005EFD57–005EFE7B
clears the timer and applies the minimum time and linear
time and skill terms. 06ee1f overrides TimeMult to 80.
We estimate the elapsed interval from the shared physics
descent under constant gravity. Treat interrupted drops,
speed at a scripted reset, mounted impacts and Acrobatics
advancement as separate E/F checks. No exact parity claim.

At 6bd7e9dcdd, 64 component and 123 engine checks passed
(`fall-01/verification.json`). Fresh b206 from Storm with
869fffc66c04. Same coordinates. Storm 067199, parent enabled
after 30 seconds, callbacks 315–340 with no killer.
The 14th gave 70 and restored controls. Clear 038eee and
sound 0b1222 disabled. Sign 6f0a656fcb38 retained 26 deaths
and 26 increments. Save matched the live snapshot. See
`b206/fear.png`, `clear.png` and `sheo-drop.log`.

Four shorter drops still landed alive. First placement
searched a whole exterior cell for ground. a11953a46d limits
that check to step range for non-forced Oblivion actor
placement. 76 engine checks passed (`fall-02`). Fresh
b209 from Storm, d90d529dd961, same walk. Callbacks
315–344, controls back at the 14th, all 30 dead in Plague
c1664d2697c6 and 30 counted. See `b209/falling.png`,
`fear.png` and `sheo-drop.log`.
Fresh b210/Aftermath retained 70 and 30 of 30, with no
repeat death events and a successful walk away (`b210/sheo-cold.log`).

### Wabbajack

Fresh from Sign, b207/Resumed retained 70, 26 counted and
26 dead. Walked west with controls restored. Travelled to
Sheogorath's Shrine and used Space at (75608,-87784,3370).
Speech 09760b, controls restored, 100 and the completion
journal. Essential flags cleared on 026aed and 026ad6.
Staff e59665bb472c retained one 0228f0 (3000 charge, 100
condition), Fame 49 → 50, artifacts and Mora counter 2 → 3.
Both saves matched. See `b207/complete.png`, `wabbajack.png`,
`sheo-cold.log`, `sheo-award.log` and `fame`.

Fresh from Staff, `b208/Earned` retained 100, one fully
charged staff, Fame 50, three credited artifacts and three
toward Mora. No duplicate grant. See `b208/sheo-persist.log`
and `fame`. Third shrine with an outcome. Keep 105 open
until its trigger is established. E3 owns the staff's
transformation, reversion and death branches (026d72).

## Vaermina

### A Grand Soul Gem

At level five the statue (01ec11) needs 000192 or
0382e0. The Cheydinhal and Colossal quest gems have other
IDs. Installed acquisition paths include 0ca0df on a
necromancer boss (level five, 90% chance of nothing) or
using Soul Trap at a necromancer altar during the Shade.
The [guild campaign](MAGES-GUILD-PLAYTHROUGH.md#necromancers-moon)
includes an original-game observation of the latter.
Target the earned route with the Minor Soul Trap scroll
and an empty Grand Soul Gem. Bendu has Mysticism 5.

Travelled to the Market District from Earned. At
`b208/Counter` 9a42e94f3b24 Calindil 01d214 carried one
015b8e, signed count −1. Barter showed only the contents
of linked chest 038007. See `onlychest.png`, `chest.log`.
Counting non-gold negative CNTO on NPCs with nondeleted
ACHR.XMRC in the master gave 22 entries at 11 of 101
placements, including this gem at seven (`va/vendors`).
These are candidate goods, subject to service and item
restrictions.

Fresh from Counter on 558b4f0ff849, accepted the 332 gold
offer. Gem disappeared from the menu. Gold 1603 → 1271,
one ordinary unowned gem received. One signed entry
removed from the merchant and no other inventory delta.
See `b211/gems.png`, `price.png`, `sold.png` and
`va-stock.log`. F4 still owns the restock interval.

`carried-01` passed 38 engine checks together. The new test
initially missed container class setup in isolation. After
adding it, the isolated run (`va/only-carried`) and the
41-test `carried-02` selection both passed. Gem e37294027d95
matched its live snapshot.

Fresh from Gem, 847b3877dfa9, Purchase still had one gem,
1271 gold, no merchant copy and the same chest contents.
Reopened Barter. The gem stayed off the list
(`b212/restock.png`, `va-reload.log`). 6876477d90 keeps
carried stock distinct from an identical item in a linked
chest. The altar ritual and shrine remain ahead.

### Minor Soul Trap

B5 continued on e3e5c2b2cc, executable 847b3877dfa9.
Travelled to Chestnut Handy Stables, then ran west across
the bridge through Weye and north of Fort Nikel. The
placed scroll 0c46c4 sits on the stones near SackGold
00a96a. Got within reach despite the last jump timing
out. Keyboard activation at (-15518,71288,1877) took
08ad92. See `b213/stone.png`, `b213/process.log`
and `va-scroll.log` there. The rock obscured the view,
but the book icon and activation target matched.

Bridge cdd82ca3daef had one empty Grand Soul Gem and
no scroll. Scroll 12af065dfaf9 had both. Travelled to
Miscarcand, 14.26 hours. Ruin bdceb0c70a20 had both with
daytimer three. Save comparisons passed (`b213.review`).
Two launches ended with signal 15 during the bridge run
and while waiting. Continued from checked autosaves
b212 1df124edc566 and b213 2c28de0fae35, respectively.
The latter was on Frostfall 27 at 05:31 with daytimer four,
Halo off and both items (`b213/va-auto.log`).

### Shade of the Revenant

b214 was still running 847b3877dfa9 while the new
build was prepared. Four more 24-hour waits, returning
to play between them, reached Frostfall 31 around 05:36.
MGNecroAnchorites (0336fa) had Halo 1, daytimer zero.
Ran southeast past Rasava Camp to the altar by Fort
Istirus. Got onto the stone and activated 0835c7 with
Space at (-106904,-13243,5882). Transferred one 015b8e
from Stones. Selected Minor Soul Trap from Books,
aimed at the altar and saved Offering 257bd4087c69
around 08:06 (`b214/deposit.png`, `selected.png`,
`focus.png`, `va-offering.log`). C consumed exactly
one 08ad92, group casttouch, applied 1, magicka still
80. Impact kept 015b8e inside the altar with no black
gem. No scroll left. Halo still one.

198b8736d7 queues the direct non-actor contact for
each touch effect in the shared spell and scroll path.
After release, resolve the winning MGEF and dispatch
OnMagicEffectHit with the player and exact filter.
Does not enlist the object as a combatant. Projectile
and dedicated Damage Magicka scroll dispatch are unchanged.
`touch-01` passed 91 tests including a scripted switch
on shifted content, existing hostility and installed
scroll admission.

Fresh b215, e4758ab3aea8 from the same Offering. C again
consumed the one scroll, at 80 magicka. The altar's 0038ad
ran its STRP and empty catch-all blocks. Exactly one
015b8e removed and one 000192 added. Reopened and took
the Black Soul Gem (`b215/converted.png`, `va-impact.log`,
`va-black.log`). Its separate Dispel cast (0be5c0)
remains deferred. E3 owns that secondary effect, G the
flash. See also the [original altar probe](MAGES-GUILD-PLAYTHROUGH.md#necromancers-moon).
No claim here about the MG11 stage-50 branch or NPC ritual.

`b214.review` includes the failed Impact 7b199ba24e5b.
`b215.review` matched Impact 6cdee2cfdcd7 and Black
3123f0cd9859 with the gem taken. Fresh b216 from Black
still had one 000192 on the player, no 015b8e or 08ad92
and an empty altar (`va-cold.log`). Vaermina remains
at stage zero. Next offer the gem at Lake Poppad.

### Vaermina's request

198b8736d7. From b216/Reload 3b66af35a8ce with the Black
Soul Gem, travelled to Black Waterside Stables and ran
south via Ridge f760c3504efd to Shrine b4212fc73acc.
The marker was discovered. No quest stage yet. Reached
the pedestal near (104923,65084,1169) and used Space.
The initial attempt ended with signal 15 in the second
voice line. All three saves passed comparison.

From Shrine, b217 accepted the confirmation and spent
exactly one 000192. Player controls off for the five Say
lines (08ade3 through 08ade7, resolved voice paths),
then back on. Quest 0146ae reached 20. Acknowledged
the new quest. Tower 078b74542f29 matched, no gem,
entrance 089827 enabled, exit 08982a disabled, map
marker 08dc45 revealed but undiscovered (1).
See `b217/offer.png`, `start.png`, `marker.png` and
`va-opened.log`.

D6 reproducer on this post-main-quest branch. From
b216/Reload, travel to Black Waterside Stables.
OnLoad of gate 026f12 raised OBSV100 for
ForceCloseOblivionGate, 026eaf, sequence 35003298 in
`b216/process.log`. See the [97-gate
inventory](MILESTONE-A-FEATURES.md). Travel still worked.

Fresh b218/Marker kept stage 20, the spent gem, both
door states and both marker flags (`va-marker.log`).
No reward at this stage.

### To Arkved's Tower

Marker 48dbe2a7c84d is the b218 fresh shrine save.
Crossed west, went around by MuckValleyCavernExterior
and up the hill. Outside d63590f907db recorded map flag
3 for the tower. Entered 089827 on foot. Entry be73b2a7370f,
Hunt 4d7ced1281df after four animated hall doors. No
latch or scripted door override needed. Save comparisons
passed. The two leveled opponents 08dc46 and 08dc47
both drew Clannfear Runts 03e9cc at level five.

F7 and G should check local water. In b218 from Marker,
head toward (104751,65360) and west to (99515,66168).
At 07:07:54.546 in `process.log`, the character reached
(101653,65596,124) in cell (24,16). Observed Athletics
usage 0, no swimming use 1 in this crossing, despite
XCLW 550 (`va/lake` 005ec6, also 005ee5–6 and 005ec7).
Confirm the visual surface and physical water separately.

Idle 631de677cdbc was 85 units from 08dc46 with LOS
but score 30 and detected false. A claymore hit provoked
both and Bendu died. Replayed the last door from Hunt
with OPENMW_OBLIVION_AI_EVENTS. In b219 the two Runts
acquired him unaided on approach, awareness 1 and 22,
light 4, both moving samples with LOS. The first attacked
at 07:18:51, before Bendu cast Flare. Second death.
See `b219/ai.jsonl`, `process.log`, `va/idle`.
No basis to assume passive enemies or change detection.

From Hunt, crouched through the last two doors. Neither Runt
detected Bendu in b220. Void 4712a3747c2a. First attempt ran
off the walkway after a high Z waypoint. The engine reset to
the cell start (07:23:19.981). Corrected the leg in b220 and
reached Lost 636987909889 at full health, 168. Running past
08adc9 got him to Stairs f9c2829950e9, 142.5 health. 098be4
animated but he died by that door to 098a41. Reloaded Stairs
in b221, sneaking with an enemy already in pursuit, killed by
098be0. Reloaded Lost in b222 and crouched before the bridge.
08adc8 saw him in the light and killed him on the bridge.
These are combat losses. No evidence of a locked quest door.
Routes from stock path grids in `va/course.py`, `va/tower.json`,
and the per-session input requests in `doNNN`.

### Reflect Damage

At b218/Idle, hit 08dc46 with the claymore. Before
`98901178ac` that cost the Runt 3.92353 and its reply
cost the player 12.75. Neither the creature's 20 points
nor the ring's 12 did anything. Same save, same attacks
in b223. The Runt took 3.13883 and returned 0.784707.
Bendu took 11.22 and returned 1.53. The split uses
resolved physical health damage after mitigation. Arrows,
poison and enchantments are outside this path. This is
a practical placement of the split, without an assertion
of native armor ordering.

`b223/Returned` d401aa6a3379 → fresh `b224/Again`
82013de07e57. Both save comparisons passed. The two
health debits 4.66883 and 12.00471 survived, no repeated
strike on load, next contact 4705 also returned 1.53.
See `va/ring.py`, identical `va/returned` and `va/again`,
and both process logs. `redg-01` passed 96 engine tests
including installed 07c300, runtime 0547874bbe23.
E3 still needs a lethal return and Reflect Spell.

### Jone Stone

To get past the bridge with the same Warrior, from
b218/Outside travelled to Grateful Pass Stables, walked
north through the vineyards to the Great Forest.
See `va/north.json` and b225. After Road, approach
(-72340,17412,6946). Another OnLoad ForceCloseOblivionGate
OBSV100 at 07:47:34.487, this time 0572ee with random
gate script 084b06, sequence 35835786. D6, travel continued.

Road cb716e5954d7, North dac62149d926, Jone 3f269c706796.
At night, renown 50. Pressed Space facing 18a229
(-74616,38561,9202), first response and AddSpell from
06b6b2. Save Shadow 615c5fc511ca. Jone's Shadow 06b69e
listed under Greater Powers. Fresh b226/Known retained
the unused power and the stone's locals 1 and 50. See
`va/prior`, `va/shadow.py`, `b226/va-known.log`.
The fork's earlier ring build 0547874bbe23 was still
running for b225 and b226.

Separate test in b225. Cast with C, Veil ae86f38300f4,
one daily use, 120 seconds of Invisibility and +30 each
to Sneak, Acrobatics and Athletics. Activated the stone
with Space again, repeat response. Swung the claymore
and missed, then cast Heal Minor Wounds. Invisibility
remained after **all three** actions, 113.23, 107.87 and
103.11 seconds respectively. See Touched df6e1bc73e7c,
Swing 426131a897a9, Healed ec2418cf4e2d and
`b225/va-*.log`. Eight live/save checks passed.

### Breaking invisibility

`cb1d89ceab`. The earlier activation path checked shared
MagicEffects. TES4 timed INVI had its own owner which
continued to conceal the player. Retire that modifier
alone on activation, successful start of a spell or staff
cast, committed melee hit or miss, and arrow release.
E3 should check the staff and bow paths, creature
spellcasting and ordering with combat scripts in play.

`invi-01` passed 21 component and 116 engine tests,
including installed powers, build 2a014f07fe1b.
Reopened Veil in b227. Active 8a25dcfe9571 at 116.59
seconds. Space removed INVI before OnActivate, with
the power use at 1653.116 unchanged. Three FOSK effects
had 112.32 seconds left. After waiting 24 hours, recast,
missed with claymore. Waited another 24, recast and used
Heal Minor Wounds. The latter two results had all three
skills at +30, 114.46 and 113.21 seconds respectively,
INVI absent both times. All four save checks passed.
See Touched ff3faa48a817, Swing c1547175c719 and Healed
51df123676cf in `b227/va-{stone,swing,heal}.log`.
`invi-02` added the guard for permanent apparel, 21
component and seven focused engine tests passed.
Build 8b2c5a0f7268.

Meanwhile b226 from Shadow used the tower's discovered
marker. Walked from the hill to 089827, crouched through
the Runt room and crossed the Void without a fall.
Inner f29bfe190081, Void e703cd4b2909, Lost d7492c1746ba,
Bridge 5a76691fcece. Five save comparisons passed.

### Across the Lost Halls

b226 had a Stunted Scamp and a Runt at the first pair,
then Scamps at all three 098a41, 098be0 and 098a4d
(`b229/va-ready.log` from b228/Ready). The earlier branch
had two Runts in the first hall. See the detection traces
`ai.jsonl` and the actor bases before comparing branches.

b228 from Bridge. Cast Jone's Shadow at 08:10:16, ran
across and up the stairs past 08adc9, 08adc8 and 08adc7.
No detections. Crouched at 098be3. Opening it ended
invisibility. West 319e1cb7cb69, three bonuses with
77.64 seconds left. Waited 24 hours. Ready 5dfb2d2ea302,
next cast and round the west side at (-2250,-3996).
098be4 opened. 098a4d spotted Bendu going round the
central obstruction. Killed him at 08:13:43 despite
the ring returning just over one point per hit. Both
saves checked.

Retried from Ready in b229 with 8b2c5a0f7268.
Stayed crouched through 098be4, invisible until the
door opened at 08:15:34. Beyond 60dc0a058f3c.
Closed it behind at 08:15:55. Waited another day,
cast at 08:16:39. Scamp 098a4d blocked the passage at
(-2094,-5213) even without spotting Bendu. Skirted west
via (-2196,-5050), (-2280,-5174) and (-2230,-5343).
098a6d at 08:17:47, Changes 889e1f3cf10e at full health.

### Frost trap

After another daily recharge in the Hall of Changes,
Hall 56b2d48519dc. Opened 098b1b, cast Jone's Shadow,
passed stone 098c39 between two Daedra, crouched to
open 098b22, turned east. Passage 4eeaba09fa4b, still
168 health. Four deferred casts from 04f6f6 starting
08:19:03.215 without any projectile launches. All four
b229 save comparisons passed. See `va/paths`, `va/tower.json`
and the process log. The installed base has 42 nondeleted
placements across four activators with scripts referencing
the frost ranks (`va/frost.py`, `va/frost`).

`4679781634` allowed FRDG from placed sources through
spell selection and save validation. `frost-01`, runtime
c08a8c54aa85. Five component tests including in-flight
round trip and invalid source, 91 engine tests including
resolution of all five frost and five shock ranks.
b230 from Hall, same route and normal difficulty.
Four launches 279–282 of 0a97ea from 098c39 beginning
08:26:59.073. First missed, next three hit for 10 each,
no Destruction credit. Passage b94b746f76be at 138
health, matched its live state.
Fresh b231 from Passage, first reported player position
(1033,-2826,-47) at 08:28:48, 138 health. After 2eaa200f066c
before waiting. Active flight persistence has a component
test only.

### Shock and the Rending Halls

b231 continued at difficulty zero after After. Waited
24 hours before each of three new uses of Jone's Shadow.
Middle b67f6c68e175, past 098b23 and 098b26 to Turn
866b3c3f4038, Spark c8eab6e0faf2 before 098b27. Clannfear
Runt 098c0b obstructed the waypoint at (940,-4459) from
(1009,-4368). Went round via (802,-4260), (788,-4429).
Crouched through 098b2a. Seven launches 283–289 from
098c3a with 0a97f3, seven impacts at eight each, health
168 → 112. No Destruction use. No detections by 098c0d,
098c0e or 098c0b. Crossed 098aee to Arkved's Rending
Halls. Halls f745e65fff3d before waiting, Vault
0499dd4ae2bf after. Five Stunted Scamps and one Runt
in the passage (`b231/va-rending.log`).

Cast at 08:33:52. Ran past the first four, kept south
of 098c18 then north of 098c13. Crouched at 098c44,
activation broke invisibility at 08:35:27.767. 098c13
detected Bendu and landed 11 hits before he got away.
Crossed the bodies and took 098b08 with 85.10 health.
Route in `b231/do005`, detection and contacts in
`ai.jsonl` and `process.log`.

### Orb

Entering the Death Quarters triggered 01ec10 at
08:36:24.123. Arkved 098cec unconscious, rear exit
08982a enabled, quest local 0 now one. Quarters
c6143465017b. Through portcullis 098ce8 to the table.
Sleeping 0d0858b4c6a3. Activating from (1291,-54)
was out of reach. Stepped closer. Space at (1321,-139)
took 098ceb at 08:37:22.129, stage 30 at 08:37:22.137.
`b231/got.png`. Orb 3a49db7f2b73, one 01ec18
in inventory, reference count zero. See `va/orb.py`
and `b231/va-orb.log`.
All nine named b231 saves matched live captures.
Fresh b232/Again 5a121390e082 retained these changes
(`b232/va-again.log`). Opened the hall door 098ce9
with Space before using 098cea to exit to the hill
(100196,51646,6357). This door was missing in the
waypoint script, a driver error.

### Skull of Corruption

b232 Outside 888ab1316819. Fast travelled to Vaermina's
Shrine. Return 21ed806c359f. Space on 026b7a at
08:40:55, controls disabled, two voiced responses
08ade8 and 08ade9, then controls enabled, 100 and
the exchange at 08:41:18. See `b232/completed.png`.
All four b232 live comparisons passed. Skull
bedcc3e3be24 → fresh b233/Earned 382ea56e9d05.
Orb absent, one Skull 027116, condition 100 and
charge 3,000. Fame 50 → 51 and both artifact
statistic and Mora count 3 → 4. Actor unconscious and
rear exit enabled after reload. See `b232/va-skull.log`,
`b233/va-earned.log` and `va/counts`. Activated again
at 08:43:07, then walked away. Fourth 3bf5aac46928,
no duplicate. Four of 15 shrine quests with outcomes.
E3 owns actual staff use including clone creation and
cleanup, see 073a2d in the command sites inventory.

### Mora eligibility

B6, below the threshold. The installed quest 0146af,
script 01ef79, checks **questcount == 14** and MQ08
at least 10 in GameMode. MenuMode also requires sleep,
no earlier invitation, stage zero and no competing
Brotherhood visit. Dark01Knife is already 10. The
statue 01ef7b tests the same questsdone variable.

`va/gate.py` against the checked snapshots, `va/counts`
and `va/sleep`. MQ08 at 100 throughout. Slot 12 after
Azura was one (b189/Fifth), stayed one after either
Namira failure in b194 and b198. Two in b196/Worn,
three in b208/Earned and b231/Orb, four from b232/Skull.
Local 0 (questsdone) and 14 (initiate) zero throughout.

From b233/Fourth travelled to the Imperial City Arena.
Plaza 62dd6cc5e3d3 before the Adoring Fan 0aed41 approached (08:44:21,
0aed44). Declined the follower offer (0aed45), then
entered the Bloodworks normally. The driver timed out
during conversation. No door failure. Keep Plaza for
the alternate D3 branch. Before ed648f37e30f, used
bedroll 132a91. Slept one hour (08:46:15), 168 health,
no summons. Slept 6a6ce9299683, still four and stage zero.
Fresh b234/Rested d16ad51c9ccd confirmed four,
questsdone 0, initiate 0, no invitation. See
`va/reloaded`. On load the engine warned of dropping
Generated cells 14e, 14f, 150. Related warnings in
b177, b178 and b189. H1 should check for meaningful
world divergence. No loss seen in the tracked fields.

### Mora invitation and collection kit

Both Clavicus bargains brought their connected branch to
eight. Keep `b333/VileUmbraKeptCold` as the precursor
without any change to the count. Moved a copy to the
Arena Bloodworks bedroll 132a91. Sleeping one hour
left the count, quest stage and invitation unchanged.
Keep `b336/MoraEightBeforeThresholdProbe` 46affe580a43
and `MoraEightAfterSleep` df6557296373.

For the threshold check, copied the pre-sleep save twice
and changed only quest script local 12 from eight to
thirteen or fourteen. The save codec round-tripped each
copy. Keep `mora_count_probe.py` and
`mora-count-probe.review` in the run evidence. The original
character and counted quests remain available in b333.

One hour at thirteen left stage zero and the invitation
unset in `b338/MoraThirteenAfterSleep` bdcc2cb5d3c6.
At fourteen, the same bed triggered Casta Flavus 0a9489
with original greeting 0a9485. Keep
`b339/MoraFourteenBeforeSleep` 4eeb13b53910 at stage zero
and `MoraCastaInvitationDiagnostic` ee242a245371 at 10.
The saved qualification and invitation locals became 1
and 2 respectively.

After scoped travel to the stock shrine marker and a walk
to statue 01c13b, ordinary activation played the original
request. Stage 20 disabled Casta and granted Mora's Soul
Trap 01c10e and the quest gem 08b61e. Keep
`b339/MoraSoulTrapGrantedDiagnostic` 844fb9a6d103 and
`b336-b338-b339-mora-invitation.review` for the six
save and live snapshot comparisons. The connected
unmodified count remains eight. Boethia, Hircine, Mephala,
Meridia, Molag Bal and Nocturnal need replay on that branch
for a positive eligibility check without fixture changes.

At normal difficulty, targeting Norasa Adus 05d50e with
the granted spell launched a projectile and reached the
authored effect script. The script stopped at unsupported
`IsActor` in `b339/process.log` at 00:08:38 local.
Keep `MoraFirstCastUnsupported` and the pre-cast save.
Commit 935de98ed9 adds the general Oblivion script query.
Two focused engine cases passed in
`mora-actor-query-01/verification.json`.

### Mora's first soul

Fresh normal-difficulty b341 loaded the spell and gem
from the pre-cast save. The same projectile marked Norasa
without an unsupported command. The live and disk records
in `b341-mark.review` retained the player as caster, Norasa
as the quest target, and 119 seconds left on the effect.
Keep `MoraDarkElfMarkedDiagnostic` 916defa84acc.
The player defeated her with ordinary attacks before the
effect finished. The finish callback then advanced
the original gem script to stage 35. The journal identified
a Dunmer soul. `MoraFirstSoulCapturedDiagnostic`
37f524b42e48 has exactly one race flag and keeps the spell
and gem. See `b341-first-soul.review` and the timed events in
`b341/process.log`.

### Mora's first three souls and cold timer

The same normal-difficulty character captured Bruscius
Longus 05d50d and Rijirr 01c13f at the shrine using the
original spell and ordinary melee. Stages 33 and 34
were recorded after stage 35. The current stage remained
35 and the three race flags were distinct. Keep
`b341/MoraImperialCapturedDiagnostic` d35f854960f4
and `MoraThreeSoulsDiagnostic` 0e6b056fefc6.
An ordinary one-hour wait restored Health to 181 in
`MoraThreeSoulsRested` c46cf95fca04.

Fresh b342 loaded `b341/MoraKhajiitDefeatedDiagnostic`
after the Khajiit died while the timed script was still
active. Keep `b342/MoraKhajiitEffectCold` 154fa0299fa2.
The restored timer dispatched the original finish callback
and counted the Khajiit at 34 in `MoraThreeSoulsCold`
e67d37c63359. The two runs agreed on all three race flags
and retained the gem and spell. See
`b341-b342-mora-three-souls.review`.

### Mora's next six races

The rested b341 character used the world map to travel
to the discovered Clavicus Vile and Sheogorath shrines.
The player marked and defeated Anedhel and Gul gro-Burbog
at Clavicus Vile's shrine. `MoraFiveSoulsDiagnostic`
a99eba252ac2 retains their Bosmer and Orc flags at 32
and 39. See `b341-mora-fourth.review` and
`b341-mora-five-souls.review`.

Beewos, Gregory Arne, Angalsama and Ortis supplied the
Argonian, Breton, Altmer and Nord souls at Sheogorath's
shrine. The Altmer could be reached from the stock
pathgrid after the first approach failed to aim correctly.
A Blade Journeyman notice paused the Nord fight. After
dismissing the notice, ordinary attacks finished the fight
before the same mark expired. Stages 30, 31, 36 and 37
joined the existing race flags. `MoraNineSoulsDiagnostic`
15a472ed017a retains nine distinct souls. A one-hour wait
restored Health on the same branch. See
`b341-mora-six-seven.review` and `b341-mora-eight-nine.review`.
Keep `b341/MoraNineSoulsRested` before the last capture.

### Mora's tenth soul and Oghma Infinium

The live Mephala shrine approach found Rona 098249 in
the Flowing Bowl in Anvil. The first cast at the shrine
missed. A scoped move to her live reference reached the
inn, where the player marked and defeated her with the
original spell and ordinary melee at normal difficulty.
The finish callback recorded the Redguard at 38 and
advanced the quest to 40. The exact save and live records
in `b341-mora-ten.review` show all ten race flags and ten
distinct player kills. Keep
`b341/MoraTenSoulsDiagnostic` 8f557277ebaa.

The player walked to the inn door, used it, fast-travelled
to Mora's shrine and walked back to the statue. The
original voiced turn-in removed the spell and gem and
granted the Oghma Infinium 0228f1 at stage 100. Fame rose
from 54 to 55 and the artifact statistic from seven to
eight. Keep `b341/MoraOghmaRewardDiagnostic` b737cd6f2730.
See `b341-mora-oghma-reward.review`.

Fresh normal-difficulty b343 retained the reward in
`MoraOghmaCold` 73177a5c2dbc. The decline left the book and
all five tested base values in place at
`MoraOghmaDeclined` 759133c53a05. Opening the book again and
choosing Steel removed it and raised base Strength,
Speed, Blade, Heavy Armor and Blunt by ten each in
`MoraOghmaSteel` e8ade9333702. Fresh b344 retained those
changes and the consumed book in `MoraOghmaSteelCold`
56d781e7af9c. See `b343-mora-oghma-steel.review` and
`b344-mora-oghma-steel-cold.review`.

Fresh normal-difficulty b347 took Shadow from the same
untouched reward. `MoraOghmaShadow` c176e8eaddad consumed the
book and raised base Agility, Speed, Sneak, Security and
Light Armor by ten each. See `b347-mora-oghma-shadow.review`.

The first Spirit attempt in b345 stopped at the book
script's `ModPCSkill` call with a Willpower argument.
`MoraOghmaSpiritInterrupted` f4ba0846afe8 retained the
book and the first two increases. Conjuration and
Restoration had yet to change. See
`b345-mora-oghma-spirit-failure.review`. Historical evidence
for the original release describes the remaining skill
grants with Willpower unchanged.
[Original-game walkthrough](https://www.neoseeker.com/elder-scrolls-iv-oblivion/faqs/130172-oblivion-d.html)

811d9918c7 lets the authored Oblivion script continue past
the attribute operand. Direct console validation still
rejects it. Three focused cases passed in
`oghma-spirit-attribute-02/verification.json`, including the
console case exposed in the initial run.

Fresh b346 reopened the untouched reward and completed
Spirit through the original choice. Intelligence,
Destruction, Conjuration and Restoration each rose by
ten. Willpower stayed at its prior value and the book
was consumed. Keep `MoraOghmaSpirit` b7312ce78293.
Fresh `b348/MoraOghmaSpiritCold` a9ebd47804d5
and `b349/MoraOghmaShadowCold` b8483dad8c52
retained their respective rewards and book consumption.
See `mora-oghma-paths-cold.review`.

The collection, turn-in and book paths used original
content on the diagnostic eligibility branch. The
fourteen-shrine prerequisite still needs a connected
run without the count change. The closest unedited
save remains `b333/VileUmbraKeptCold` at eight.

### B review

Arena progression, title, betting, weekly match and reset
have linked outcomes. Keep the untrained alternative, fan
acceptance, disqualification and light equipment branches
open. See [Arena](ARENA-PLAYTHROUGH.md) and
[Gray Prince](GRAY-PRINCE-PLAYTHROUGH.md). Four of 15
shrines have a completion, two additional Namira failures.
Ten higher-level entries remain unplayed (see
[eligibility](#eligibility)). At level five this character
has six major skill advances toward level six. No eligible
level-eight character found.
The next direct threshold after five is eight (Sanguine).
At b213/Bridge, a header check of the build tree and this
course found 6,047 files with Oblivion.esm and PLLE, with
level five the maximum. Another 544 in the retained
campaigns were at most level two. File counts include
copies. See `va/levels.py`, `va/levels` and
`va/campaign-levels`. No basis to assume a level-eight
seed or start an unrelated questline.
Revisit Sanguine at eight. Recheck Mora at 14 counted
successes, including the invitation after sleep, statue
access, collection and book choices. No positive Mora
or complete M22/M23 claim. Preserve the Star surrender
in the main quest chain separately from E3 artifact use.

All five b233 saves and b234/Rested matched their live
captures. `shrines-integration-01` at 99a68d08cf passed,
runtime 2c079a190025. Components 3,588, engine 2,645
with installed data, ESM4 ASan/UBSan 1,233, Python
1,213. See `verification.json` for flags and provenance.
Next independent course is C1 Horse Armor.

The later `b-coverage-recheck-01` reports reconcile the
current host with command and condition inventory evidence.
The command scan found 22 missing commands across 132
authored sites. The condition scan found 46 GetPCIsRace
dialogue uses with an implementation branch. Two MS05
scripts no longer require a missing-command assignment
because the shared inventory visibility operation is now
implemented. The Dreamworld gameplay course stays D1.

### ResetHealth

The original 1.2.0416 command descriptor at `00b0fd40`
calls `005028f0`. After the actor check, it reads current
Health through virtual slot `+288` and integer base Health
through `005f1910`. It passes base minus current to
DamageFloat `+2a4`, with no aggressor. The existing damage
modifier rules handle bounds and god mode. The operation
preserves the base, script and maximum fields. It can
lower current Health when a modifier raised it above base.
See `reset-health-oracle-01` for the SHA-256 and local
instruction excerpts. Native live execution was outside
this check.

The shared Oblivion actor-value path now handles the
operation for the player and other actors. The
`reset-health-02` verification passed 108 engine tests,
including restoration, reduction after fortification and
god mode through the player command path. Runtime SHA-256
prefix a651ed4cc1c0. The first build wrapper stopped
before testing. Its build completed, and the second
invocation verified the resulting binaries and test inventory.
The installed
Molag Bal resurrection and Arena disqualification routes
still need gameplay and fresh-load checks.

## Earned level six

Resumed B from b234 Rested with four Daedric
successes. b235 on ede292fca9bd, Oblivion.esm,
normal difficulty. Start d896e477dc03, level five,
six major advances and 1,271 gold. Walked out of
the Bloodworks and travelled to the Market.
Rohssan 01d15a at A Fighting Chance sold four
Armorer lessons for 300, 310, 320 and 330.
Armorer 30 to 34, ten major advances, 11 gold.
Apprentice 56a678d702a4. See `training.png`,
`process.log` and `levels-b235.log`.

Returned to the Bloodworks and slept in 132a91.
The first driver call used the wait helper while
the bed menu was open. Reopened the bed and clicked
Rest. Selected Agility, Speed and Endurance.
Six bc56ca9d4da5, 181 health and level progress
reset. See `sleepOne.png`, `six.png` and `b235.review`.

### Level-six weekly fight

Booked the level-six one-goblin match with Ysabel
INFO 02c33f, slept to the morning and entered
03d61b. Pit 23d300511f47, one new Athletics advance.
The entrance and announcements worked. At 13:33:09
killed the berserker 03d7ad. It landed 19 strikes
for 48.63 damage, and the player landed 44 for
164.05 damage.
EarnedGold 72e5070c283f, 132.37 health and no new
skill rank from this bout. Used the Basin.
Ysabel's 03cc0d selected 290 gold. Bounty
7fa730d59a93, 301 gold. No repeated paid fight
is needed to verify this level bracket. See
`berserker-level.log`, `victory.png` and `process.log`.

The b235 launcher exited with 143 after the named
saves. The independent review passed 16 records
including the load and 15 named saves. Keep Six,
Bounty and AfterStock to continue.

## Sanguine's offering

b235 AfterStock e3ac95379294 on ede292fca9bd.
The Main Ingredient's barter list had neither a
potion row nor the bottle. The snapshot showed one
033569 in 0ca161, owned by Ogier's base 015e9a.
His placement 01d159 links 037cd3 through XMRC.
0ca161 is another persistent same-cell container,
with authored base editor ID VendorTheMainIngredient.
See `sanguine-supplies.log` and b235 `drinks.png`.
The original executable probe did not launch.
See `brandy-oracle/error.png` for the Steam error.
The [original game's walkthrough](https://www.gamebanshee.com/oblivion/walkthrough/sanguine.php)
also describes buying from this shop.

Added same-cell persistent authored vendor chests
to the secondary stock rules. Owner, enabled and
deleted checks still apply. An unmarked private chest
stays excluded. XMRC remains first and receives
sales. `sanguine-stock-02` passed 29 ownership tests.
The first test build tried a matcher unavailable in
the fixture and was rebuilt with ordinary assertions.

b240 on 83c2bb246cda loaded AfterStock directly.
The potion tab now showed exactly one bottle, price
126. Bought it at 13:47:30. Trace names 01d159,
0ca161 and 033569. Offering 5923b9294426,
301 to 175 gold, chest 1 to 0 and player 0 to 1.
See `vendor.png`, `offer.png`, `purchase.png` and
`process.log`.

Alternate earned branch b239 from b235 Temple.
Opened 07c25a and 00cd8a in the Great Hall, read,
closed and left both books in place. Block 33 to 34
and Athletics 53 to 54. ReadBoth da85ce7df5f8.
Via 03fe81, entered the West Wing and picked up
07032e at 13:48:43. TempleOffering retains the extra
two major advances and one bottle (fe54c99fc371). See
`b239.review`, `shelf.png` and `process.log`.

Cold b241 from Offering. Retained 353b0a930bc3
showed the same item, gold, empty chest and ownership.
Ogier still opened barter with his other stock and no
second bottle. See `persist.log` and `outOfStock.png`.

### Sanguine's eligibility

b242 used b240 Offering, the bought bottle, an ordinary
road approach from Skingrad and activation of statue
01c133. Keep Shrine d94994ea1847 before activation.
At level six, the statue asked for a more powerful
champion. After dismissing the prompt, Ineligible
677342847599 still held one bottle, 175 gold and had
no Sanguine quest state. See b242/denied.png,
b242.review and shrine_level.py under the evidence root.

### Scripted quest-item visibility

The TES4 command SetShowQuestItems hides retained quest
stacks when its flag is 1 and restores their visibility
at 0. It leaves the owned stacks intact. The filter runs
on the player inventory view. Schema 138 preserves the
flag and defaults to visible on older saves. The
[Construction Set reference](https://cs.uesp.net/wiki/SetShowQuestItems)
documents the flag convention.

The focused test hides three quest items as one stack,
round-trips the state and shows the same stack again.
The initial fixture lacked native container registration
and then a mechanics manager. See sanguine-visibility-01,
sanguine-visibility-02 and visibility-bt.log for those
fixture failures. The corrected sanguine-spell-01 gate
passed 30 ownership, 78 save admission and two installed
magic tests. The 232 Python state tests passed separately
in sanguine-state-python.log.

### Dinner party entry and casting reproduction

b244 cloned b242 Ineligible and used one level override
to eight. This branch diagnoses later quest behavior.
DiagnosticLevel8 2955fcfe8559 retained the real bottle.
The statue consumed it, played four dialogue lines,
restored controls, set stage 20 and taught 01c12c.
Request c5825b0fd78a. No stage or spell override was
injected by the driver. See acceptOffering.png and
requestNotice.png.

Used the world map to reach Leyawiin's northeast
gate, entered the County Hall through 033e21 and
waited until 19:00. The guard chose 01c108 on
disposition and permitted entry. Admitted
78682f26af56 (stage 25). Used 0b1236, stood just inside
the dining room and selected Stark Reality normally.
BeforeCast af33be0be9c6 before activation of the spell.
The baseline refused to cast both with and without a
drawn weapon, at full magicka. CastRefused 417ba28c71ec
remained at 25 with 50 carried stacks and both chests
empty. Ten live and disk checks in b244.review.

### Stark Reality

Learned mixed spells with a leading timed target script
and supported ordinary effects use the existing spell
projectile and effect dispatch. The leading script sets
the school for its manual cost. The new installed test
verifies both spell effects and the projectile and cost.
The combined sanguine-spell-01 gate passed 110 tests.

b247 cold-loaded BeforeCast with executable 3436979d1e1c.
ColdBefore cbea61513d11 retained stage 25, all 50 stacks,
175 gold and the selected spell. One ordinary cast aimed
at 01c16b hit the dinner and advanced to 30. Disrobed
660ba97ba9d2 retained two hidden quest stacks with 48
stacks transferred to shrine chest 01c13a. All five
guests lost their clothes. The Countess's nine stacks
went to 0b123c. The snapshot recorded both effect
families and the script timer. See b247/process.log,
starkSuccess.png and inventoryHidden.png. Return, recovery
and the alternative outcome remain open.

b248 reproduced a cold-load failure from Disrobed. The
validator still required a single-effect spell and reported
that the timed script effect no longer matched its source.
It now checks the leading script through the same spell
delivery resolver while keeping recipient, caster, script,
local layout and remaining-duration checks.

On 9a32f67485f5, b249 loaded the exact same source.
HiddenCold 125fbda69174 kept stage 30, all ten timed
owners, the 48 chest stacks, zero carried gold and both
hidden quest stacks. See b248/process.log, b249/process.log,
b249/hiddenColdMenu.png and dinner_state.py.
sanguine-reload-01 passed 79 tests. The two doorway
attempts ended in defeat by guard 01c165. Keep the
pre-cast save to test a nearer exit position.

### Sanguine escape and recovery

b250 returned to BeforeCast, stepped out of the open
dinner doorway and faced back toward the table. HallAim
13c74816655e. One cast reached stage 30. The guard landed
hits before the player reached the main hall. Followed
the hall to 024f74 and left with 162 health in Escape
80dfbd1535a4. This route uses the guard's existing admission
and the open door. Keep it for the earned replay.

Fast travelled to the shrine, activated the statue,
listened to both lines and reached 100. Rose 381a56517320
contains one 0228ef. The quest removed 01c12c. Opening the
shrine chest 01c13a restored quest-item visibility, then
Take All returned the gear. Recovered 064532ac0d3a and
fresh b251 RecoveredCold a6cf424fd00a show stage 100,
an empty chest, 175 gold, all pre-cast item counts and
condition and charge values, and one new Rose. Artifact
count is five. See returned_sanguine.py, b250/roseEarned.png,
b251/restoredInventory.png and both process logs.

The level override remains isolated to diagnostics.
No arrest or stage-105 outcome was observed.

### Firing the Sanguine Rose

E3 loaded `b251/RecoveredCold` at normal difficulty and equipped
the awarded Rose. In `e003/SanguineRoseBeforeShot` (`4ad2692ade8a`),
ordinary Attack input produced no projectile, no effect script and
no debit from the staff's 3,000 charge. Both baseline saves matched
their live snapshots.

The repaired staff releases the authored instant, aimed script
through the native staff controller. From the same save in `e004`,
Bendu moved closer and fired at Engorm (097009) on a separate test
branch. The shot cost 300 charge. The authored script placed one
Frost Atronach (01FF22) from list 07BAB7, directed it at Engorm and
held the quest's one-summon flag. The Atronach hit Engorm and later
killed him on the cold continuation. The original earned save
remains the branch point before this attack.

`e004/SanguineRoseActive` (`47cfe3184b90`) and the fresh
`e005/SanguineRoseActiveCold` retain the same actor, target,
running timer and 2,700 charge. The first expiry attempt waited
26 wall-clock seconds and saved with the timer at 9.29 simulation
seconds. `e006` loaded that save and waited for the authored
Disable event at 21 seconds. `SanguineRoseDismissed`
(`a46bef681e54`) has the same charge and a cleared one-summon flag.
There was no second placement on either reload.

The focused gate passed 72 engine cases with installed content,
including the original staff's effect and rejection of unsupported
duration and flags. The focused receipt, installed record
inspection and save comparisons are under
`build/evidence/b-01b1e0a2d8` in `sanguine-rose-focused-01`,
`sanguine-rose-installed.json` and `sanguine-rose-review.jsonl`.
The gameplay executable is `1768445e3106`. This compares installed
records with live OpenMW behavior. Spell
reflection, absorption, recast during the summon and other list
rolls remain open.

### Earned level seven

Continued from the earned level-six course with no stat overrides.
At Fort Nikel, passed the north gate and defeated the Marauder
(058a10) and Marauder Battlemage (0589fd) at normal difficulty.
Kept `b245/BossLoot` c4b80ea34473 with six major advances. Sold
surplus loot in Chorrol for 60 gold. Read *MidYear* (181cfc),
paid Rasheda 340 for the fifth Armorer lesson at level six
(Armorer 35), then read *Fighters Guild History, 1st Ed.*
(0a915d). Kept `b245/PaidRasheda` 968ec2cb51d1 with eight
advances and `b245/GuildHistory` 62127e6a5c4f with nine.
Read *Battle of Sancre Tor* (0c7975) in Bravil Castle's public hall,
raising Blade to 49. `b245/ReadyForSeven` 8888068422b5 had
11 major advances and 21 gold.

Paid Gilgondorin 20 for the Silverhome room (response 0b124a),
opened its door (053aff), and slept one hour in the entitled
bed (053b09). Chose Strength, Speed and Endurance.
`b245/Seven` 200235f45fa8 and fresh `b252/SevenCold`
924f5d7d8c2f show level seven, one remaining advance, 194
health, the same major skill bases and one gold. The six
selected b245 snapshots matched disk in `b245.review`.
See `b245/sevenSelected.png`, the two process logs and
`b245-earned.txt` / `b252-earned.txt`. Keep the fresh save
for the nine advances needed before Sanguine's earned threshold.

### Armorer practice and funding

Won the single Berserker bout again after the weekly reset,
at earned level seven and normal difficulty. Thirty player
melee hits and eight Flare impacts landed. Took 14 hits,
then used the basin. Ysabel paid 290, leaving 291 in
`b254/TrainingPurse` 005eb3910bce. Picked up the unworn
Iron Claymore 071028 from the public Bloodworks rack
(`FreshClaymore` ee74e3cc3a2f).

In the Cheydinhal Fighters Guild, read *The Armorer's Challenge*
at its placed reference 060902. `b254/Armorer36` cd7ffb0cf0b3
has Armorer 36, level seven, two major advances and 291 gold.
Four selected snapshots matched disk in `b254.review`.

On the separate merchant branch, Rohssan's authored chest
037cd2 contained twenty repair hammers. Oblivion's Misc
service now maps to the shared repair category. Purchased
six for 108 gold through ordinary barter. After quitting,
`b256/HammersCold` c82a0ea21374 retained the six hammers,
183 gold, fourteen in the shop and Wabbajack. It matches
`b255/SixHammers` a311148c96f5 in those fields. Both snapshots
matched disk. See `b255/hammerQuantity.png`,
`b256/fourteenCold.png`, `b256-stock.txt` and the 44-case
`repair-hammer-stock-01` gate.

## Malacath

The installed statue script 01ec30 calls `GetPCIsRace Orc`
before checking the offering. The two authored sets of five
request responses (0579ca–0579d3) also use condition 130.
The Oblivion script host, dialogue, AI and idle condition
resolvers now use the player's current race for this query.
The focused `malacath-race-01` gate passed 94 cases in the
ownership and AI suites, including matching and nonmatching
races and an absent dialogue target. Runtime binary SHA-256
prefix 15a9b20365c4. The non-Orc route below uses the
installed statue. The Orc responses remain open.

### Troll Fat and Drad's lead

On `b261` at diagnostic level ten, the Hard case 02d824 in
the Skingrad Mages Guild opened after setting four tumblers
by mouse. One pick broke on the earlier attempt, and
Security rose from 5 to 6. The reticle kept selecting the
case even with its open animation complete. The campaign
observer used the normal activation path to take the
placed ingredient 00c8d6. `BeforeGuildDisplay` e6cce1c4404c
has eight picks and no Troll Fat. `GuildIngredient`
446a645a9766 and `MalacathAnvil` fc503269f168 have seven
picks and one Troll Fat. All three matched their live
captures in `b261-case.review`. F5 owns the case reticle
check. This course used Oblivion.esm, normal difficulty
and runtime a651ed4cc1c0.

Crossed the Anvil Gold Coast gate and followed the exterior
path grid to the shrine. Activated 026b5b with Space and
accepted the offer. The statue recorded the non-Orc branch,
played all five responses 0579ca–0579ce and consumed
the Troll Fat. After dismissing the journal popup,
`MalacathRequest` e0925aa7ae31 has stage 20 and the
revealed estate marker. The script enabled the placed
mine key 098224. `MalacathShrineApproach` e8f8d7bc0efe
preserves the reagent before the offer. See
`b261-malacath-stage20.txt` and `b261-malacath-stage20.review`.

Opened the estate's iron gate with Space and entered the
house. Drad's cooperative response 01ec3a advanced the
quest to 30 and made the Bleak Mine topic available.
`DradStage30` 60dc6c6eb20f has no key. From downstairs,
took 098224 using Space. `BleakKey` dd2e19379e46 has
one mine key. Keep `DradsEstateDoor` for Drad's alternate
dialogue.

### Bleak Mine rescue and Volendrung

Bendu reached stage 35 by entering the mine with Space
and the Bleak Mine Key. Jone's Shadow gave enough cover
to reach the first pen. Both Hard pen locks were opened by
setting all eight tumblers through mouse input. The first
door 09db41 advanced the quest to 36, and the second
09db42 advanced it through 37 to 50. All six ogres were
alive and moved out of Drad's faction. The Malacath ogres
became friendly to the player. Security increased from
6 to 7 and Bendu took no damage in the mine.

Keep `b261/OgrePenOneFreed` 104baf3466c1 at 36 and
`b261/OgreRescue50` 00204f1462e2 at 50. Both doors were
unlocked at 50, with two pens recorded and no ogres
killed. The mine exit and the return to the shrine worked
through normal door activation and map travel.

Malacath played the three return lines and awarded one
Volendrung at completed stage 100. Fame increased from
52 to 53. The numbered artifacts and Mora's quest counter
each increased from five to six. `b261/Volendrung`
b48a7aaf6fcb and the fresh `b262/VolendrungCold`
158d2eb5d21b agree on the reward, stages, both locks and
all six ogres. The fresh run used runtime 2bf1a638231c.
Five b261 saves and the b262 save matched disk to live.
See `b261-rescue.txt`, `b261-rescue.review`,
`malacath-reward-chain.txt` and `b262-volendrung.review`.

### Lady Drad's lead

On the separate `b264` branch from `b261/DradsEstateDoor`,
“No creature should be a slave” ended the Lord's
conversation at 31. Lady Drad refused at disposition 51.
With her alone upstairs, Voice of the Emperor applied
30 points of Charm to her and exposed response 026b66.
The response advanced the quest to 34 and locked the
mine's exterior door 01752c at level 10.

`b264/DradRefused` 81433e6e6816 and `RefusalReloaded`
a6cd1b435a77 both retain 31 and the unlocked door.
`b264/LadyDradLead` 78add0e3520a and the fresh
`b265/LadyLeadCold` ed7e87c58a7f and in-game
`LadyLeadReloaded` 23c35d8f3790 retain 34 and the
level-10 lock. A stale observer talk request had replayed
after the first in-game load. With acknowledged requests
cleared, the native load left the player in control and
the earlier save unchanged. Runtime 2bf1a638231c.
See `malacath-alternate-chain.txt` and
`b265-alternate.review`.

On `b263/RescueBeforeLossBranch`, Bendu attacked a rescued
ogre with Flare after stage 50. The ogre killed Bendu
before any ogre died. See `b263-loss-attempt.txt`.
Stage 200, Orc speech and the earned level boundary
remain open.

## Mephala

### GetCrimeKnown

The original 1.2.0416 command calls the incident query at
`00675c40`. The query accepts crime codes 0 through 6
and matches a perpetrator, an optional victim and the
calling actor's membership in the witness list. See
`crime-known-oracle-01` for the executable fingerprint and
instruction excerpts. Four installed village scripts
query this during GameMode at 30 authored call sites.

The fork now retains each observer's identity and report
eligibility for observed crimes. Assault and murder
also retain the victim. The bounty is assessed once for
each incident with an eligible reporter. A witness can
know a crime even when they did not report it. The
existing native save contracts retain that knowledge
independently of the bounty balance.

`crime-known-components-02` passed nine contract tests.
`crime-known-engine-02` passed 49 tests across the command,
save restoration, ownership, bounty and dialogue.
Runtime SHA-256 prefix 2bf1a638231c. The first engine
build caught a missing include, corrected before the
passing run. Victim bindings for theft and pickpocketing
remain outside this attack-crime implementation.

### Nightshade and the midnight offering

On the level-15 diagnostic from `b262/VolendrungCold`,
harvested Nightshade 07416c near Vaermina's Shrine using
the ordinary activate input. `b262/MephalaNightshade`
cd26804bb79b kept one Nightshade. At Mephala's statue,
use at 13:10 produced “Nothing happens.” The offering
and stage zero remained in `MephalaDaylight` cfd11f8ee15e.
Waited through the ordinary menu until 1:12. At the
same statue, Mephala consumed the Nightshade, played
four request lines and advanced to 20 in
`MephalaRequest` fcdeb7fc34d0.

The stage 20 result revealed Bleaker's Way 017799.
The map refused fast travel to the newly revealed
marker and offered travel to previously discovered Anga.
All three pre- and post-offering saves matched disk to
live. See `b262-mephala-offering.txt`,
`b262-mephala-request.txt` and
`b262-mephala-request.review`. Runtime 2bf1a638231c.

### Witnessed assault

Reached Bleaker's Way on foot from Anga. Kept
`b262/BleakersDay` and `BeforeWitness` 5669b4f5502c
at stage 20 for independent routes. In the evening,
Hrol Ulfgar walked from his house toward the village
meeting spot while Ulrika was nearby. One ordinary
dagger strike on Hrol (01ecfc) posted the failure
journal at 90.

`b262/WitnessedAssault` c795561d29ce contains one assault
with Hrol as its victim. Ulrika (09824b) and Hrol both
observed it and neither reported it. Stage 90 therefore
advanced with no new bounty or guard response. Both
saves matched disk to live, and the process quit cleanly.
See `b262-mephala-witness.txt` and
`b262-mephala-witness.review`. Runtime 2bf1a638231c.

### Failed return

`b266/WitnessCold` 55f0bc073382 loaded the assault and
stage 90 intact. Hrol resumed fighting and blocked map
travel. Bendu retreated into the Goodwill Inn and waited
five hours. On leaving, travel to Mephala became available.
The shrine posted completed stage 105 with no Ebony Blade.
The statue script requested speech at local value 8.
The six installed topic responses cover 1–4 and 6–7,
so this branch had no matching voice line.

`b266/MephalaRefused` 329f55f280a5 and the fresh
`b268/MephalaRefusedCold` 1b490bec137a retain stages
20, 90 and 105 and the exact same witness incident.
See `mephala-return-chain.txt`, `mephala-voice-conditions.txt`,
`b266-mephala-return.review` and `b268-mephala-refused.review`.
Successful framing and stages 100, 110 and 115 remain open.

### Framing evidence pickup

In the separate `b267` branch, opened both Hard house
locks through their four tumbler inputs. In Nivan's house,
point-and-use did not select the ceremonial dagger.
The observer activated placed dagger 091413 from in
reach. Its Player OnAdd advanced to 40 and
`b267/DalviluDagger` de123c122e36 retained the item.

Ordinary use took the Ulfgar Family Ring 01ecfb, but
the ring's Player OnAdd did not run. Native item pickup
excluded TES4 clothing from script transfer.
11481a09fc gives clothing the same script transfer as
other supported biped items, including loose-item drop.
`scripted-clothing-01` passed 75 focused engine tests,
including a placed clothing OnAdd regression test.

On runtime d56e3e8fea14, a fresh load retained the
pre-fix ring at stage 40. Dropped and retook it through
ordinary inventory and use inputs. The ring's original
script advanced to 50 in `b269/UlfgarRingRetaken`
de44e56e3305. Three disk-to-live checks passed.
Beirir had entered and witnessed the pickup. The theft
record has no victim binding, so this save does not
establish a clean framing route. Fresh `b270` continued
from `b267/DalviluDagger` and took the original placed
ring before Beirir arrived. `PlacedRingApproach`
7d7bf4353b85 and `CleanEvidence` 06b3351f27c6 verify
stage 40 to 50 with both items and no recorded crime.
Three more disk-to-live checks passed.
See `ulfgar-stage-chain.txt`, `b269-ring.review`
and `b270-clean-evidence.review`.

Keep `b270/IsolatedNivan` 0c5e19bdf8e0 with both items
at stage 50 and Nivan alone. Volendrung swings finished
without committing contact in either tested view. A Silver
Dagger landed in the same position. The separate Rose
attempt established equipment and stance. The timed strike
fix below restored contact on the clean branch.

### Timed strike effects

Volendrung's installed enchantment 09db50 combines
three seconds of Paralysis with twenty seconds of
Drain Health. Melee preparation rejected the effects,
so a swing could finish without committing physical damage.

Timed, single-target weapon Paralysis and Drain Health now
use the existing Oblivion active-magic state. A committed
strike publishes the effects alongside damage and the charge
debit. A second strike refreshes the same source. Existing
magic and Paralysis resistances are applied independently.

The exact inventories passed 22 component cases in
`timed-weapon-magic-01` and 81 engine cases in
`timed-weapon-magic-02`. The first runner was interrupted
during the engine build. The second linked runtime f8b724d8bb2d
and passed the contact tests. The live encounter starts from
`b270/IsolatedNivan`.

### Scripted evidence transfer

The installed 1.2.0416 `RemoveMe` handler at 00500450
uses the current item and its container to remove one.
All seven installed base calls omit the optional
destination. See `remove-me-oracle-01` for the
executable fingerprint, instructions and call sites.

Native inventory transfers now run the receiving
actor's filtered OnAdd for the transferred singleton.
`GetContainer` resolves the current receiver and
argument-free `RemoveMe` consumes that exact instance.
The test uses a recipient that already holds another
copy and checks that copy and the saved script state.
The first two fixture runs exposed missing NPC race
and mechanics setup. The corrected targeted test and
the 54-case `native-item-transfer-04` gate passed.
Runtime d2cac2e9a84d. Putting the two pieces into
the actual bodies, and optional command destinations,
remain unverified.

### Nivan's defeat and the planted ring

A fresh load of `IsolatedNivan` on f8b724d8bb2d retained
stage 50 and both pieces of evidence. The first ordinary
Volendrung hit did 8.13 physical damage and reduced charge
from 2500 to 2344. `b277/VolendrungFirstHit` 24c588005cb3
captured both authored timed effects on Nivan. Eight total
charged hits defeated him. His original death script posted
stage 60 in `b277/NivanDefeated` 2d0f24c36548.

Ordinary Space opened Nivan's corpse. In the player's
apparel tab, selecting the Ulfgar Family Ring transferred
it to the corpse. The original receiving OnAdd posted stage
65 and RemoveMe consumed the transferred singleton.
`b277/NivanFramed` 6b04174c95f2 and fresh
`b278/NivanFramedCold` 09ffd1c933eb retain the death,
stage 65, the other dagger and no recorded crime.
Four warm and one cold disk-to-live checks passed. See
`b277-volendrung-impact.txt`, `b277-nivan-framing.review`
and `b278-nivan-framing.review`.

### Hrol, the feud and the Ebony Blade

Hrol left his house at 8 p.m. and reached the village lane
while his relatives were indoors. Keep `b279/HrolAloneOutside`
at full Health before the fight. Normal melee at night
defeated him and posted stage 70 in `HrolDefeated`
2956c7aa6133. The player's corpse inventory tab transferred
the Dalvilu Ceremonial Dagger. The original OnAdd 0bba9b
set 75, advanced to 80 and consumed the transferred dagger
from Hrol. Keep `BothLeadersFramed` d34202ae2fa5.

Ulrika's Hrol topic in the Goodwill Inn ran INFO 01ebd3,
posted stage 85 and switched the households to opposing
factions. The war package was selected and several actors
left their buildings with weapons drawn. Two offscreen
actors reported route failures. The full village fight and
its aftermath remain open. Keep `FeudReported` e542d7d4a0bd.

Normal map travel and statue activation awarded one Ebony
Blade at 100. Fame rose from 53 to 54, counted artifacts
from six to seven and Mora's counter from six to seven.
`b279/MephalaEbonyBlade` 14353dc169d9 and
`b282/MephalaEbonyBladeCold` 8928649df8c0 matched on the
reward, faction changes, both deaths, quest stages and no
recorded crime. Repeat shrine activation after the fresh
load left the count at one. Six selected disk-to-live
checks passed in `b279-b282-mephala-success-02.review`
on f8b724d8bb2d. This course inherited the level-15
diagnostic offering branch. Stages 110 and 115 remain open.

## Molag Bal

### Offering gates and the Cursed Mace

The overland pelt attempt from Wawnet Inn reached Ceyatatar
at full Health. The fixed lion 0641ed belongs to worldspace
02525f. Keep `b275/MolagCeyatatarTrail` 3015de509944.
The nearest candidate in the Tamriel leveled-list scan was
08b07f at 18.8k from the search point. Natural pelt acquisition
and ordinary shrine arrival remain open.

An isolated console move to 03b368 established the shrine
diagnostic. Ordinary walking and use reached the statue,
which refused level 15. Setting level 17 exposed a separate
missing-pelt refusal. After adding one official Lion Pelt
0228e4 to the diagnostic inventory, declining kept it at
stage 0 in `MolagOfferingDeclined` 9553450ca1c1.
Accepting consumed it, gave the Cursed Mace 026f98 and
revealed Brindle Home 01779d at stage 20. Keep
`b275/MolagRequest` 1a1140d25aec.

Three original voiced responses played. The installed script
changes its speech variable from 3 to 4 before the third
call, then from 4 to 5 before the fourth. The topic has a
response for 3 and none for 5. This accounts for the skipped
response and the logged missing fourth response.

`b276/MolagRequestCold` restored the stage, weapon and marker
in a fresh process on d2cac2e9a84d. The 43-weight mace raised
the carried weight to 350 against a 320 limit. The spare
Arena Heavy Raiment stayed in inventory when the drop hit
the scripted-item guard. Dropping Volendrung at the shrine
let the player travel. Keep `b276/MolagHammerAtShrine`
0423d2a10e7a and the pre-drop save. See `b275-b276-molag-opening.review`,
`b275-b276-molag-levels.txt` and `molag-speech-conditions.txt`.

### Brindle Home and Vena's grave

Walked from the shrine to Brindle Home. Torbal's first
response at disposition 50 was refusal INFO 026b48.
One normal 102-gold bribe and the persuasion wheel raised
disposition to 60. His next response (026b47) advanced to
30 and the Vena topic (026b49) advanced to 40. Keep
`b276/MolagGraveLead` 73c6f9631e9d before the walk.
`brindle-grave.json` records the official pathgrid route.
`b276/MolagVenaGrave` 0ddce5ae4e0a and
`b276/MolagGraveMidday` 75316d56c1f4 preserve the
ordinary approach and wait. Melus did not arrive.

At 10 a.m., the offscreen Melus (026fc0) selected his
grave package 026fbf and transitioned from travel to
`route-unavailable`. The midday save retains him in
Melus Petilus's house (025e28). His package destination
0579c1 resolves to Vena's grave exterior (007c7d).
Player traversal between the grave and the house succeeded
through normal door activation. The unloaded trace
`b280-melus-route.review` and a normal wait inside his house
(`b281/MolagResidentScheduleFailure`) both reproduced the
route failure. At home, Melus gave his ordinary request
to leave (INFO 026fc2).

The house has two disconnected PGRD groups beside one
load door. The closest door node is unreachable from
Melus's group. The planner now tries nearby reachable
nodes on the interior side and floor of the paired XTEL
arrival when the ordinary exit route fails. The exit must
land on a connected exterior route. The 65 focused engine
cases passed in `interior-door-approach-01/verification.json`.
On runtime 4391d6b3130b, `b284-melus-ai.jsonl` records the
unloaded house exit through 026fbb, promotion outdoors,
resident navigation to the grave and selection of the
grave wait package 0579c2 at 10:35 a.m.
`b285-melus-route.review` also repeats the exit after a
native wait inside the house. The wait itself routes the
actor at low process.

### Grave challenge and refusal without the mace

Normal activation beside Vena's grave gave INFO 026aaa.
Keep `b284/MolagGraveMeeting` 1519d1acd272 with the Cursed
Mace and full Health. A native drop debited the mace but
produced no native loose reference in this build. A dagger
hit ran the named OnHit, the grave challenge INFO 026aae,
and ordinary combat. Melus fought barehanded.

After Melus reduced Health below 20 in normal combat, the quest stopped combat,
restored Health to 171 and returned the player to 026fc4.
Keep `b284/MolagRestoredWithoutMace` 8d28680637b2 at 60.
Normal shrine activation and the refusal line 03780c
posted 105. No artifact was awarded. Mora's counter rose
from six to seven on this branch. `b284/MolagMaceRefused`
b63ce5b3d526 and fresh `b287/MolagMaceRefusedCold`
8b85526138b1 agree, with Melus alive and player movement
working. Six selected observations matched disk to live
in `b284-b287-molag-refusal-02.review`.

### Cursed Mace pickup and the artifact

Equipped-only stateless scripts can now follow their
items between inventory and world. An unarmed combatant
can pick up a reachable unowned dropped melee weapon in
the same cell. The native pickup transaction transfers
the script instance, and the combat equip dispatches its
named OnEquip after publishing the equipment change.
Both focused runs passed 27 engine cases. See
`reachable-combat-weapon-02/verification.json`.

In `b288/MolagNativeGroundMace` 8b6300de462f, the
ordinary inventory drop and the cold load preserved the
native Cursed Mace and its script owner. Melus picked up
the same reference after the ordinary grave challenge.
The equipped item fired the authored 0b1679 OnEquip
with Melus as its container. The unfortified replay
restored 171 Health and reached stage 60 with Melus
alive, combat stopped and the Cursed Mace still equipped
in `b290/MolagRestoredWithMace` 1c35c4268f30.

At the shrine, both return lines played and stage 100
awarded one Mace of Molag Bal. Fame increased from 53
to 54 and the artifact and Mora counts from six to seven.
Fresh reload and repeat activation retained one mace.
Keep `b290/MolagMaceReward` 716a08856857 and
`b292/MolagMaceRewardCold` a1ca1d347fbe. Five selected
disk-to-live observations passed in
`b288-b292-molag-success-02.review`.
The level and pelt diagnostics used for the offering
remain part of this branch's provenance.

### Survival with enchanted apparel

The first armed course admitted player death while the
raiment's Fortify Health kept displayed Health above
zero. ResetHealth and the shrine move ran, but the
pending death event opened the load menu before stage 60.
Death admission now includes the same equipped Fortify
Health used by GetAV and the HUD. The 18 focused tests in
`fortified-apparel-survival-04/verification.json` cover
positive fortified Health and a subsequent lethal hit.
`b293/MolagFortifiedRestored` reached stage 60 through
ordinary combat wearing the same raiment and restored
Health to 171. The intentionally lethal restoration and
Melus's own death at 110 remain open.

## Boethia

### Offering and tournament entry

Ogier Georick sold one Daedra Heart (01ec8f) for 40 gold.
`b303/BoethiaDaedraHeart` ddb78408753d has 135 gold and
the heart. On the fresh `b307` branch, moved to the
installed shrine marker for a diagnostic approach and
walked up to statue 01ec8a. The level-15 refusal saved
in `BoethiaLevel15Refused` 4f3ee40a237a. After setting
level 20, declined the offering and kept the heart in
`BoethiaOfferingDeclined` bf4b1ad531a9. Accepting played
four lines, consumed the heart and enabled portal
09f98f at stage 20 in `BoethiaTournamentRequest` d436566ab6bf.

Declined transport in `BoethiaPortalDeclined` f15580aa1f80
and confirmed the player stayed outside. Accepted on the
next activation. The original script moved the player to
the Brood Cage. `BoethiaTournamentEntrance` efbc6ec3d286
has nine active opponents, the Imperial excluded for the
Imperial player and the Khajiit assigned first.

### Cage and right gate

Ordinary use opened the cage on runtime f9a3124fc40a and
the player walked out. The greeting resolved to a null
topic. The original script declares a numeric local named
`Salutation` and uses the same name for dialogue topic
09f983. The compiler now resolves named topic and voice
operands as forms while preserving reference locals.
The focused suites passed 35 ObScript cases and 67
dialogue and console cases. Evidence is in
`boethia-speech-components-01/verification.json` and
`boethia-speech-runtime-01/verification.json`.

Fresh `b310` on runtime dc278f836321 replayed the cage
from the entrance save. It played the original greeting
09f99e and retained the stage and opponent roster at
`BoethiaFirstLandingCold` efbafc12f678. The right-hand
route triggered 09ac9d, opened the first gate and enabled
its linked path points. The script announced the Khajiit
challenge and gave 025643 the approach package.
`b310/BoethiaFirstGateTrigger` 6e0442fbe1f6 preserves this
state. The Khajiit won the first attempt against the
silver dagger. Keep `b310/BoethiaRightPath7` before the
trigger. See `b303-b307-b310-boethia-entry.review` and the
`b310/process.log`.

### First champion

In b311, charged Volendrung brought down Khajiit 025643
at normal difficulty. The death handler advanced the
tournament's round local from one to two. The player had
19.63 Health in `BoethiaFirstChampionDown` 21c954a8e19a.
A one-hour wait restored 181 Health in
`BoethiaFirstChampionRested` acbb62d6c2d7. Looted the
champion's Daedric War Axe, two Strong Potions of Healing
and one Strong Poison of Illness, equipped the axe and
dropped the depleted Volendrung. Keep
`b311/BoethiaAxePrepared` efcaaf1973d6 as the first round
outcome. Death, round, equipment and loot persisted
in b312. See `b311-first-champion.review` and
`b311-b312-boethia-axe-reload-02.review`.

Immediately saving that loaded position failed because
the player stood on the legacy inventory drop. Native movement
capture now leaves that transient contact for physics to rebuild.
The dropped item still belongs to its cell save, and native
actor and object links keep their usual validation. The 28
focused movement, loose weapon and physical save checks passed.
Fresh b313 loaded the same input with runtime 8c0f2b616976
and saved at the starting position as
`BoethiaFirstWinnerRepaired` 4009a7e2d32e. Fresh b315
reloaded that save with the Khajiit dead, round two active,
and the loot and equipped items still present. See
`boethia-drop-standing-01/verification.json` and
`b313-boethia-standing.review` and
`b315-boethia-standing-cold-03.review`.

A separate recovery issue remains for H. In a fresh character
directory, b312's first failed save removed the empty directory.
After moving away from the weapon, the next save still failed
when opening the file. Recreating the sandbox directory allowed
`BoethiaFirstWinnerRetry` to write. The original failures and
recovery are recorded in `b312/process.log`.

### Second champion

The second trigger, 09ac92, opened gate 09c45f and started
the Nord challenge. Moving directly toward the Nord led off
the bridge into lava. The route along the installed path
grid crossed safely to `b317/BoethiaSecondBridge30`.
The normal-difficulty attempts reached the Nord, and shield
blocks reduced several hits. The Nord won those attempts.

On separate b324 at difficulty -100, crossed to the wider
landing and closed the distance after each retreat. The
trace records misses beyond reach and valid contacts within
reach. The axe killed Nord 025644, and the original handler
advanced the round to three in
`BoethiaSecondChampionDiagnostic` a10de6d1b376.
The live and disk records matched in
`b324-boethia-second.review`. Continue from
`BoethiaSecondChampionRested` 1d51ec58ca72.
The earned level threshold, overland shrine approach,
normal-difficulty second victory, seven further victories
and Goldbrand remain open.

### Tournament return and Goldbrand

The lower-difficulty continuation crossed the native bridges
and triggers. In round three the Orc fell into lava and died
with a null killer. The original handler advanced the round
in `b326/BoethiaOrcNorthRidge` 9ab52728237a. Keep that save
before the fourth gate. The player died on a later attempt
to reach the Orc's corpse. Keep the win against the Nord
separate from that environmental outcome.

Fresh b327 from the north ridge defeated the Redguard,
Wood Elf, Argonian, Breton, Dunmer and High Elf with
ordinary attacks. Along with the Khajiit and Nord, eight
deaths record the player as killer. The final round reached
stage 30 and enabled the original exit portal. Keep
`BoethiaNineOpponentsDiagnostic` 70bf50d54be0, with
quest locals 5 and 11. See `b327-boethia-nine.review`.

Declining the portal left the character in the tournament.
Keep `BoethiaExitDeclined` 4b3480b55e1e. Accepting at the
same portal returned directly to the original shrine
exterior in `BoethiaReturnedFromTournament` fac1ad9cdc26.
The player walked back to the statue and the original
reward dialogue granted Goldbrand 027105 at stage 100.
Keep `b327/BoethiaGoldbrandDiagnostic` ce4076a9561a and
fresh normal-difficulty `b335/BoethiaGoldbrandCold`
76573427e481. The artifact statistic and Mora count
each rose from seven to eight on this branch. See
`b327-b335-boethia-completion.review`. Earned eligibility
and a continuous normal-difficulty tournament remain open.

## Clavicus Vile

### Offering and Barbas warning

On the separate b309 branch, sold Volendrung to Rohssan for
1200 gold, bought the Fine Steel Longsword for 159 and paid 65
for repairs. `VileFunded` 907b0c8c32b4 retained Spell Breaker
and had 1111 gold. After scoped diagnostic arrival at the
installed shrine marker, walked to statue 026b23. The level-15
refusal in `VileLevel15Refused` 69aa587f72b3 left the gold
unchanged. Set level 20 for `VileOfferingDeclined` 8bf26c16e5ba.
On the next offer, heard three original lines, paid 500 gold,
received the small dog statuette 026b25 and reached stage 20
in `VileUmbraRequest` d38ecf7c85c9.

Walking toward Vindasel played Barbas's five original warning
lines and reached stage 30. Keep `b309/VileBarbasWarning`
ab16dab0e945 before the ruins. All five named saves agreed with
their live snapshots in `b309-vile-offering.review`. The earned
level threshold, overland shrine arrival, Umbra and both reward
branches remain open.

### Vindasel galleries

The b309 road branch reached the door and was killed by a
wilderness enemy while within sight of it. Fresh b314 resumed
`VileAtVindasel` and the course's door activation loaded
Vindasel cell 01664b. In the lower gallery, a falling rat
blocked movement updates and saving with an invalid actor
placement envelope. Keep `b314/VileVindaselGallery8` before
the trap. Its process log records both the frame exceptions
and the failed save from the far lip of the pit.

Placement queries now use box bounds for creatures whose
height cannot support an upright capsule. All 84 focused
placement, actor bounds and Oblivion AI checks passed in
`vindasel-short-actor-01/verification.json`. From the same
gallery save, b318 on runtime 20324af91b53 crossed the trap,
recovered fallen rat 02c401 and saved beyond the original
failure at `VileRecoveredGallery12` d99822fb1645. At the
next bend, `VileRecoveredGallery22` caad84968053 captured
the approach to further enemies. Fresh b320 reloaded the
gallery 12 save and resumed the encounter without a placement
exception. See the b318 and b320 process logs and
`b318-vindasel-placement.review`.

### Umbra and both bargains

The lower-difficulty continuation reached Umbra through the
stock galleries, doors and traps. A host out-of-memory kill
interrupted b321. Fresh b325 resumed the north gallery from
the retained save. The original Umbra and Pell's Gate
topics reached stage 45. Keep `b325/VileUmbraStage45`
8e27831a4c37 before the two choices. The peaceful choice
left Umbra alive, kept the sword out of the inventory and
recorded stage 47 in `VileUmbraPeaceful` 5df99c4bd1ad.
See `b326-orc-and-b325-umbra.review`.

Fresh b328 chose to fight from the same stage-45 save.
The player defeated Umbra with ordinary attacks. A close
assisted activation opened her corpse where it fell against
the rock, and selecting the sword in the inventory reached
stage 50. Keep `VileUmbraSwordAcquired` fb3eb4176c5c.
After scoped travel to the shrine marker and an ordinary
walk to the statue, Barbas repeated his warning. Keep
`VileBeforeArtifactChoice` 49f8e46a0c58 for both bargains.

Accepting the bargain used the original voiced exchange,
took Umbra and awarded the Masque at stage 100. Keep
`b328/VileMasqueDiagnostic` 0e164f7958b8. In fresh
normal-difficulty b332, `VileMasqueCold` 22aeb7689fa4
retained it. Equipping activated Fortify Personality 20.
Keep `VileMasqueEquippedCold` ecb017858905.

Fresh normal-difficulty b330 from the shared choice save
refused, reached 105 and kept Umbra. The sword resumed its
normal weight of 45 when it ceased to be a quest item. Keep
`VileUmbraKept` ac8c751a318f and fresh
`b333/VileUmbraKeptCold` 7524885722fe. Both outcomes added
one to Mora's count, from seven to eight. The refusal left
the artifact statistic and Fame unchanged.
`b328-b330-b332-b333-vile-outcomes.review` checked the seven
named save and live snapshot pairs. Earned eligibility,
continuous normal-difficulty travel and combat, and the
peaceful return from stage 47 remain open.

## Hircine

### Bear pelt and shrine request

In `b286`, bought one Bear Pelt (0228e3) from Nilawen
at The Fair Deal for 47 gold. `HircineBearPelt`
3da701960bae has one pelt and 128 gold. The overland
approach from Bay Roan Stables drew the Harcane guardian
00a3bd. A northern detour also ended in defeat after it
followed the player along the exterior path grids. Keep
`b286/PeltRoad073` and `b294/HircineDetour20`
503e9b6bcfad for those approaches.

In `b296`, moved the same character from the stables to
the official shrine marker with the console, then walked
to the statue. At level 15, ordinary activation refused
the offering. `HircineLevel15Refused` f8cec2179856
keeps the pelt and stage zero. After setting level 17
for the diagnostic, selected **Do Nothing**. The pelt and
stage zero persisted in `HircineOfferingDeclined`
bc4608869d70. Then offered the pelt through the same
menu. Four lines played, the pelt was consumed and the
journal requested the Unicorn Horn at stage 20.
`HircineRequest` f11ffd0ddfa6f retains 128 gold and
the request. See `b296-hircine-offering.review`,
`b296-hircine-request.review` and `b296/hircineRequest.png`.
The authored quest targets the unicorn at stage 20.
Harcane Grove's separate map marker remained undiscovered.

The earned level threshold, overland arrival, unicorn
hunt, pre-quest horn branch and reward remain open.

### Mounting and the exterior boundary

From `b296/HircineHuntTrail18`, walked through Harcane Grove
with the Ebony Blade sheathed and passed between the three
guardians. `b300/UnicornArc9` a120c1f17ce4 has 181 Health
and the unicorn (01ec59) in reach. Ordinary activation
mounted it. `b300/HircineUnicornMounted` d67ce9af195d
records the reciprocal mount relation. The Minotaur
00a3bd reached the rider during the stop and defeated
the player after dismount.

The immediate ride east on runtime a80a20e8bcd2 crossed
x49152. The engine detached the player when the horse
entered the next exterior cell. The final save
`b302/HircineUnicornRiddenEast` 4b8de97e808a records the
unicorn as last ridden and the player on foot. Two later
attempts to fight the pursuing guardian ended in defeat.
The shorter attack inputs committed two misses.

The mount attachment now carries a nearby player across
a continuous exterior cell boundary in the same world.
All 65 `OblivionAiTest` cases passed in
`mounted-exterior-boundary-01/verification.json`.
On runtime f9a3124fc40a, the same approach retained the
mount beyond x49152. `b306/HircineMountedBoundaryFallback`
e616576270e2 records both references in cell 00650e, the
same horizontal position and a 48-unit saddle offset.
The fresh load in `b308` matched that mounted state.
See `b306-unicorn-boundary.review` and
`b308-unicorn-mount-load.review`. The guardian is still
active. The horn and reward remain open.

### Horn and Saviour's Hide

In b334, the weapon trace reached a valid hit on the Unicorn.
The charged Ebony Blade's mixed instant Absorb Health and
timed Silence was unsupported. The whole attack was lost.
Switching to a silver dagger restored hits, and the player
died during that fight.

Commit 251c447582 resolves both effects in the same melee
contact. It uses the existing resistance, Health transfer
and charge transaction. All three selected engine tests
passed in `ebony-blade-contact-02/verification.json`.
Fresh b337 on runtime 4beede527660 repeated the Harcane
approach from the mounted boundary save at lower difficulty.
Four ordinary Ebony Blade contacts recorded physical and
enchanted damage, five seconds of Silence after Resist Magic,
and one 82-point charge deduction per contact. The Unicorn
died with the player as killer. Keep
`HircineUnicornDefeatedDiagnostic` d3e35d33e4d3.

Close assisted corpse activation was needed on the slope
under the tree. Taking the original Unicorn Horn 01ec5b
from the inventory advanced to stage 30 in
`HircineHornObtainedDiagnostic` 8be2129a1594.
A scoped return to the stock shrine marker bypassed the
previously unsafe overland path. The player walked to the
statue, activated it and heard the original reward dialogue.
The horn was removed and Saviour's Hide 027107 was added at
100 in `HircineSaviorsHideDiagnostic` 1991c346f64a.
The artifact statistic and Mora count both went from seven
to eight on this branch.

Fresh normal-difficulty `b340/HircineHideCold` 9440ba675de0 retained
stage 100, the hide and the Unicorn's death. Equipping the armor
showed Resist Magic 25 in Active Effects. Keep
`HircineHideEquippedCold` b303c739ca63, the screenshot
`b340/hircineHideResistMagicShown.png` and the five checked save
pairs in `b337-b340-hircine-reward.review`. Earned eligibility,
the normal-difficulty hunt, continuous overland travel and the
pre-quest horn branch remain open.

## Peryite

### Frozen worshippers and plane entry

The level-15 diagnostic branch kept its earned equipment.
The route from Arkved's Tower stalled twice on the ridge.
Keep `b272/PeryiteRouteBlocked` and the installed-grid
`arkved-peryite.json` for overland follow-up. Used an
isolated console move to the shrine's official marker to
check the quest itself.

All five worshippers were unconscious when the player
arrived. Walking to the statue posted stage 10 in
`PeryiteFrozen` 24074713dd4a. Ordinary use played five
request lines and advanced to 20 in `PeryiteRequest`
668d8bdad9c3. Declining retained stage 20 outdoors
in `PeryiteDeclined` 8ba10f5faeb4. Accepting on the
next activation moved the player to marker 0e7a91,
with the quest's door flag set and all five souls enabled.

`b272/PeryitePlane` b6d07f5149bc and the fresh
`b273/PeryitePlaneCold` fac2cace9cbc retain the same
quest state in the plane. Five disk-to-live checks passed.
The request used runtime d56e3e8fea14 and the fresh
load used d2cac2e9a84d. See `b272-peryite-entry.txt`,
`b272-peryite-entry.review` and `b273-peryite-plane.review`.
All five soul recoveries, return, reward and earned
eligibility remain open.

### Route to Ilvel

The direct path stopped at the lava edge. From
`b273/IlvelLavaEdge` 98d2c74217de, a north-ridge detour
reached the original trail without changing the player's
position through the console. Keep `b273/IlvelValley`
b076256e065f and `b273/IlvelTrail36` 78c0e36cf6c3.
All three saves have stage 20 and all five souls still enabled.

The leveled pack killed the player beyond trail point 46.
On a fresh load of `IlvelTrail36` with 80.7 Health, a native
Jone's Shadow cast applied successfully. The same pack
killed the player about nine seconds later during a pause
between movement requests. The log establishes the cast
and the attack. Whether the enemies retained an existing
target despite the effect remains open.

Use `peryite-ilvel.json` and `b273-b274-peryite-approach.txt`
under the evidence root. The turn toward Ilvel remains open.
Resume from the full-health lava-edge save with preparation
for the pack, or approach via another soul. Both passes used
runtime d2cac2e9a84d on normal difficulty.

### Souls, return portal and Spell Breaker

On runtime a80a20e8bcd2, the first Er-Teeus approach stopped
at the same lava edge. Keep `b295/ErTeeusLavaEdge`. From
the far side of the detour, the foot route toward Mirie
reached trail point 22. A Daedric beast (090d6d) defeated
the player, with 090d6b also landing blows. Keep
`b273/IlvelValley` and use `peryite-mirie.json` to
reproduce the approach.

The continuation isolated the quest interactions with
console moves to the installed soul references. Each
soul was released by walking within reach and using the
ordinary interaction. Er-Teeus disappeared after the
script delay. Er-Teeus and Mirie were disabled in
`b298/PeryiteMirie` 55015eae6404. Mirie fought the Daedra
that attacked the player before she disappeared. That
Daedra defeated the player after the save.

After quitting, `b299/PeryiteTwoSoulsAtEntry` 79cdc5391f3c
retained both releases. A normal one-hour wait near the
plane entrance restored Health to 181. Kewan, Ilvel and
Maren then supplied stages 30, 50 and 40. All five souls
were disabled and all five worshippers awoke. At stage 80
the authored script enabled the return portal.
`b299/PeryiteAllSouls` b89f1787377a captures those changes.

Moved near the portal to isolate the exit. Walked back
from the arch and activated 0e7a92. The native door carried
the player to the shrine, where stage 90 posted in
`PeryiteReturned` e74fd60c74de. Walked to the statue and
activated it. Two reward lines played and granted one
Spell Breaker (0897c2) at stage 100. Fame increased from
53 to 54 and both artifact counters increased from six to
seven. `b299/PeryiteSpellBreaker` e1bc5ce31aef and
`b301/PeryiteSpellBreakerCold` f4f990fe95a6 retain these
changes, including after another statue activation.
See `b298-b299-peryite-reward.review`,
`b301-peryite-cold.review` and `b299/peryiteRewardJournal.png`.
Equipped the shield through the inventory in
`b301/PeryiteSpellBreakerEquipped` 94e296b31e7b. The saved
shield slot matched the live state and the displayed armor
rose from 12 to 24. The tooltip lists Reflect Spell 30%.

The continuous overland and plane routes and the earned
eligibility threshold remain open. E3 owns incoming spell
reflection with the shield.

## Nocturnal

### Overheard clue and cave entry

On the independent level-ten diagnostic branch `b246` from
`b244/Leyawiin`, travelled to shrine 026ac8's placed statue
on foot and heard the five request lines. Stage 20 in
`NocturnalRequest` 12151f4a0259. Returned to Leyawiin and
asked Weebam-Na (0359bf) about the Eye. Response 026ac7
advanced to 40 in `EyeDenied` eccd27598151.

The thieves deferred their conversation while the player
was visible, including while crouched at the door. Left
the house and waited until Jone's Shadow was available
again. Re-entered and cast the power, then held position in
the entry hall. Bejeen and Weebam-Na started their
conversation at 51. Stage 50 posted the journal clue and
revealed the cave on the map. `HeardTidewater` ea0515caf48c
records completed stages 20, 40, 50, 51 and reveal 1 on
marker 04fae1. See `b246/nocturnalTip.png` and its process log.

Walked south from Leyawiin's northeast gate, discovered
Tidewater Cave and entered via 04fae2. `TidewaterCave`
82662153a3f3 retains the journal and marker reveal 3.
The reproducible routes and state checks are
`tidewater-waypoints.json` and `nocturnal_state.py` under
the evidence root. The direct discovery branch, earned
level ten, Eye retrieval and reward still need evidence.

### Recovering the Eye

A black bear blocked the lower fork. Waited for Jone's
Shadow, then followed the west side of the turn via
(-665, 5140, -30) and (-675, 4932, -34). Saved before
diving below (-588, 3785, -110). From the bottom of the
pool, aimed at Eye reference 026acf and activated it with
Space. `b246/eyeJournal.png` shows stage 60. The earlier
bear defeat and long dive are retained in the process log.

The character drowned after saving on the first ascent.
Reloaded that save and surfaced immediately with the Eye.
`EyeAir` dfd2b1e868ca shows 25 seconds of breath restored,
153.5 health, one Eye and stage 60. Waited on the dry side,
renewed Jone's Shadow and reversed the west bypass to
the exit (0150a6). `EyeOutside` 68be92a3da8e preserves
the Eye and objective.

Fast travel was blocked by nearby enemies. Defeated
wolves 06ddf5 and 06ddfc. The later `NorthRidge` save
93c92647de43 shows both surviving Trolls (084a47 and 084a48)
still in combat within 190 units. Continued on foot. Five
selected saves matched live snapshots in
`b246.progress-review`. Keep `EyeAir` and `EyeOutside`
for reproducible return attempts.

### Returning the Eye

Walked the rest of the way along the authored exterior
path grids while the Trolls pursued. `b246/EyeAtShrineOnFoot`
7a3b54aae255 has the Eye and stage 60. Activated statue
026acd, heard both return lines and received the Skeleton
Key at completed stage 100. The Eye was consumed and ability
0c45aa raised Security from 5 to 45.

After quitting, `b257/SkeletonKeyCold` cb7706d785eb loaded
`b246/SkeletonKey` 9033a1ab825a on the current binary
233209422854. Both saves have one key, no Eye, the same
completed stages, Security 45 and five counted artifacts.
The fresh save was taken before the pursuing Trolls defeated
the player. The wrapper exited with -9 after that defeat.
Its named save still matched the captured snapshot. See `nocturnal-reward-chain.txt`,
`b246-reward.review` and `b257.review`.

This is the level-ten diagnostic branch. The earned eligibility
boundary, direct discovery route and opening a lock with the
key remain separate checks.

## Meridia

### Bonemeal and first request

On `b258`, the same level-ten diagnostic used to prepare
Malacath, Skingrad's Troll Fat was behind a locked display
case. Felen Relas in Anvil had no Troll Fat and
sold one Bonemeal for eight gold. `PurchasedBonemeal`
efdf5a54cfd1 had 167 gold and the reagent. See
`felenScrollIngredients.png` and `bonemealPrice.png`.

From Grateful Pass Stables, followed the exterior path grids
to Meridia's shrine. The Ring of Namira killed the road wolf
by reflecting damage. After a one-hour wait, activated
the statue 02710b and offered the purchased Bonemeal.
Four voice responses played. `MeridiaRequest` 040468897dc5
has stage 20, no Bonemeal, controls available and the
revealed Howling Cave marker. `MeridiaShrineApproach`
3c839e31e840 has one Bonemeal and no journal stage.
All three named observations matched disk in
`b258-meridia-stage20.review`. See also
`b258-meridia-stage20.txt`, `meridiaOfferPrompt.png`
and the `b258/process.log`.

### Lower galleries

Entered the lower galleries and defeated the leveled undead
059d2a with the silver dagger. A one-hour wait in the entrance
corridor restored 161 Health. The rest left the disease in
place. Bendu dropped the broken Rusty Iron Cuirass and worn
Iron Claymore at the entrance to get below the carry limit.

In `b258`, Flare, dagger attacks and Namira's ring brought
down 01ec07. The native death callback dispatched the authored
handler. `FirstNecromancerDown` 0c18ae3b6861 has one of five
deaths recorded and the quest at stage 20. Keep
`FirstNecromancerRested` b568b7b9acb6 for the next targets.

Used Jone's Shadow to get to the unowned Troll Fat, 06b2a8.
At the table, stepped to (1434, 863, 21) and took it with
Space. The original `TrollFatCollected` d663e81fd292 showed
one Troll Fat and the same first kill on disk and at load
(`b258/events.jsonl` 72–73). The closer position is in range
of 01ec0b's Staff of Fire. The original pickup, loaded retreat
and a faster pickup-and-retreat all ended in defeat. The
observer replayed its last save request after an in-game load
and overwrote the named slot. For a reproducible approach,
keep `MeridiaTrollFat` 2b43aba79b14 with 161 Health under
Jone's Shadow on the near side of the table. Keep
`FirstNecromancerRested` for a safer position in the corridor.

`b283` reached the second Necromancer (01ec0b) with the
same level-ten kit. Before the player could close enough
for sustained dagger strikes, four native Staff of Fire
hits exhausted 161 Health. Keep `b258/FirstNecromancerRested`
for a route with cover or equipment to withstand the staff.

### Second and third necromancers

On b323 at difficulty -100, crossed the Staff of Fire's line
of sight with the silver dagger drawn and killed 01ec0b in
close combat. The stock death handler counted two at stage
20 in `MeridiaStaffNecromancerDiagnostic` 8eb2bb038c76.
Looted the Staff of Fire and healing and sorcery potions.
Keep `MeridiaFireStaffLooted` 8759c4b139c6.

Followed the northern passage and killed 01ec09. The
original death handler counted three in
`MeridiaWesternNecromancerDiagnostic` 465131e860d5.
Both named quest states matched their disk saves in
`b323-meridia-second.review` and `b323-meridia-third.review`.
Keep `MeridiaWesternHealed` 8a83caf5d348 before the east
galleries.

### Ring of Khajiiti

Killed 01ec0a in the east gallery. The two routes toward
the last Necromancer stalled around the south fork. Used
a scoped MoveTo beside 01ec08, then ordinary dagger strikes
to defeat him. All five player kills and the original
stage 30 journal are recorded in
`b323/MeridiaLastNecromancerDiagnostic` 5cea676e7d08 and
`b323-meridia-all-five.review`.

After another obstructed return attempt, used a scoped move
to the lower exit and opened the original door with Space.
The upper route also stalled with Health at 3.72. Returned
by a scoped move to the previously walked shrine approach,
then walked to the statue and activated it. The original
voice and quest script awarded 027110 and posted stage 100
in `MeridiaRingOfKhajiitiDiagnostic` 44e975383a11. Fame
rose from 52 to 53, and the artifact and Mora counts rose
from five to six on this branch.

Fresh b329 at normal difficulty retained stage 100 and one
ring in `MeridiaRingCold` 5397972efd44. Equipping it raised
the Speed modifier from −10 to 0 and showed Chameleon 35
in Active Effects. Keep `MeridiaRingEquippedCold`
eaec92d7ea5c. See `b323-b328-b5-rewards.review`,
`b329-meridia-cold.review` and `b329-meridia-ring-equipped.review`.
Earned eligibility, a continuous normal-difficulty cave
course, offering alternatives and Chameleon's effect on
detection remain open.
