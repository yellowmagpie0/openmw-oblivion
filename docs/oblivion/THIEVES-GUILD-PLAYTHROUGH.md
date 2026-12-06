# Thieves Guild playthrough

Carry Bendu Olo's earned save from recruitment through the guild commissions,
the fencing thresholds, the Gray Fox's jobs, and the final guildmaster
handoff. The campaign uses the installed Oblivion master at difficulty −100.
Bendu chose Thief through the sewer exit's class review. He uses sneaking,
lockpicks, and pickpocketing during burglaries and avoids killing witnesses.

## Finding the Thieves Guild and May the Best Thief Win

Bendu read the wanted poster on the Waterfront (0513C8), which taught the
Gray Fox topic. Armand, Methredhel, and Amusei converged at the Garden of
Dareloth after midnight. Voice of the Emperor raised Armand's disposition
enough to reveal Join the Thieves Guild. After Bendu selected it, the original
briefing ran and stage 10 stocked one diary (0355ED) in Amantius Allectus'
desk (035E7D).

In `build/bruma-integration/replay/thieves-class-review-02`, Bendu picked the
level-10 front door, sneaked inside, and opened Caula's pockets. Her key and
five gold remained in her inventory after the attempt. Bendu took the diary
from the desk while sneaking, reached stage 40, and returned to Armand with
zero bounty. `ThievesBeforeDiaryReport` preserves the blocked turn-in. The
menu offered Gray Fox only despite Armand being at the meeting marker.
The stage-10 result also deferred `SetQuestObject Methredhel 1`.

Armand's final spoken response (05143F) carries NAME links for Thieves Guild
Test and Amantius Allectus. The original executable identified in
`build/oblivion-compat/thieves-guild/original-exe.json` calls response
006B7C30 from ScriptSay at 0062AD7E. The response calls 005308D0 before its
result. That helper supplies the INFO topic list at offset 28 hex to the
Player at 0066C6A0. The verified shared response oracle is
`build/oblivion-compat/m15/S4/native-dialogue-result-history-oracle-01/verification02.json`.
Scripted speech now teaches the original INFO links through the player's
dialogue knowledge.

The original SetQuestObject path dispatches through the NPC base vtable
00A53DD4 to 0046AA80. Eight instruction cases confirmed that positive flags
set bit 0400 hex, while zero and negative flags clear it and preserve
unrelated bits. The probe supplies the decoded arguments and records the
change notification at 0046ABF0. The fork accepts NPC bases in the existing
save-backed quest flag store.

In `thieves-recruitment-fixed-03`, the rebuilt game taught both topics during
the briefing and set Methredhel's quest flag at stage 10. Bendu picked the
house lock again, crouched past the dining table, took the diary, and
returned to Armand. Thieves Guild Test opened response 01811E. Armand took
the diary and granted the Pickpocket rank and one Infamy. The contest
completed at stage 100, cleared Methredhel's flag, and opened Untaxing the
Poor and Independent Thievery. The independent `thieves-recruitment-cold-04`
process loaded and resaved the enrollment.

`scripts/verify_thieves_guild_recruitment.py` checks the baseline, corrected
and reloaded saves. The game binary SHA-256 was
`4a36e296ecbc7ed4711d796063439c88940bc6f226e24911a08e1e86d0616965`.
Under `build/oblivion-compat/thieves-guild`, the focused engine run passed 40
tests, the full engine inventory passed 2,431, and the Python run passed 643.
The reports are in `recruitment-engine-02`, `recruitment-integration-03`, and
`recruitment-python-04`.

## Independent Thievery and the first commission

The recruitment build let Bendu accept Untaxing the Poor with zero fenced
gold, preserved in `thieves-recruitment-cold-04/ThievesUnfencedTaxJob`.
Independent Thievery stopped on `GetAmountSoldStolen`, and Armand's
commission dialogue skipped the below-50 response (034877).

In the previously identified Oblivion executable, the condition at
004F80A0, the script adjustment at 0050BB66, and the sale at 0059AB0C share
the signed 32-bit Player field at offset 0614 hex. The sale adds the
completed price. The verified records put all five guild fences in the
Fences faction (0A9689). The fork now uses that membership for stolen-goods
sales through the existing merchant transaction. The counter persists with
the player and supplies the script command and dialogue condition.
Disassembly is under `build/oblivion-compat/thieves-guild/fencing-*.asm`.

In `thieves-fencing-low-06`, Armand directed Bendu to Ongar at zero fenced
gold. The original response reported the total and advanced Independent
Thievery to stage 20 with the commission still at stage 0. In
`thieves-fencing-baseline-05`, Bendu picked the level-40 lock at A Fighting
Chance, pickpocketed Rohssan's key, and crouched while taking three weapons.
The save retains Rohssan as the owner of each weapon and records no crime.

In `thieves-fencing-trade-07`, Bendu found Ongar at home in the afternoon
and sold the stolen weapons for 13, 14, and 26 gold. Independent Thievery
advanced to stage 25 at 53. On the pre-fix executable, the corresponding
14-gold offer was refused in `thieves-fencing-refusal-10`, using the
13-gold checkpoint as the shared input. The cold
`thieves-fencing-cold-09` process retained the total and accepted the
commission through Armand's original dialogue (01EE44 and 034873).
Stage 10 stocked one ledger and 53 gold in Lex's desk.

`scripts/verify_thieves_guild_fencing.py` checks the seven earned saves.
The rebuilt game binary SHA-256 was
`43b4bc39f8b52922d6b88fb40e11bffea54f10d1869108365c3a9a3162d3a8fb`.
Under `build/oblivion-compat/thieves-guild`, `fencing-engine-05` passed 37
focused checks and `fencing-integration-06` passed all 2,431 engine and 643
Python checks.

At this checkpoint, the guild expulsion script reported unsupported
`GetPCFactionAttack`. The trade screen uses the fork's existing
single-item offers and does not run the original fence-specific barter
message. Armand's own response reports the fenced total. The alternate
diary recovery route, commission quests, later fences, and Gray Fox
assignments remain open.

## Untaxing the Poor

Bendu entered the South Watch Tower from the Temple District and climbed the
two barracks ladders to the captain's quarters. He pickpocketed the South
Watch Tower Key (053FF2) from Lex, crouched behind the desk, and picked its
level-20 lock. He took only the Waterfront Tax Records and the 53 gold.
The original ledger's OnAdd script (034876) advanced the quest to stage 20.
The stolen key opened the locked hatch out of Lex's quarters.

Bendu returned to Armand at midnight. The turn-in response (0165F3) took
the ledger, let Bendu keep the taxes, awarded Footpad and two Infamy,
completed the quest at stage 100, and started The Elven Maiden at stage 0.
The fenced total stayed at 53 and the burglary produced no reported crime.
`scripts/verify_thieves_guild_taxes.py` checks the four earned saves in the
same `thieves-fencing-cold-09` run. This quest completed on the fencing
build with a documentation and replay-check change.

## Jewelry and the 100-gold threshold

The cold `thieves-elven-baseline-11` run used the completed taxes save.
Armand's response (034E96) reported 53 fenced gold and deferred The Elven
Maiden. Bendu picked the shop and private quarters locks at Red Diamond
Jewelry, took the display key from the sleeping Hamlof Red-Tooth, and
unlocked the display case. He took the necklace and amulet while crouched,
using first-person aim on the exposed jewelry. Both pieces retained
Hamlof's ownership in the save and no crime was reported.

The winning necklace and amulet are CLOT records (03802C and 038032).
Ongar's AIDT includes the clothing service, which the previous trade
filter excluded. The merchant transaction now admits unscripted clothing
and uses the existing live quest-item flag when validating the offer.
The winning records are in
`build/oblivion-compat/thieves-guild/jewelry-winning-records.txt`.

`thieves-elven-refusal-13` and `thieves-elven-trade-12` cold-loaded the same
save at Ongar's house. The previous build kept the amulet out of the
offer. The rebuilt game sold it for 66 gold, transferred it into Ongar's
stock, and advanced Independent Thievery to stage 35 at 119 fenced gold.
The necklace is available for a later threshold. Armand offered The Elven
Maiden (01EE45) and accepted the commission (034E9B).
`scripts/verify_thieves_guild_jewelry.py` checks both trade outcomes and
the handoff through stage 10.
`jewelry-engine-07` under `build/oblivion-compat/thieves-guild` passed all
731 selected engine tests. The rebuilt game binary SHA-256 was
`b40a330d150a51ee7a1585f3dfdefff4aaa1bb419a153ef9f57ae11c11973ec4`.

## The Elven Maiden and Llathasa's bust

The pre-fix replay in `thieves-elven-preattempt-14` saved immediately before
and after accepting Armand's offer. Stage 10 enabled the chapel guard
(0092A9), then stopped at `CompleteQuest TG02Taxes`. Llathasa's bust and
tomb (03362A and 00A06A) stayed disabled, and the result never set the
quest flags on Lex and Myvryna. The same build reached the empty recess
in `thieves-elven-trade-12`, captured in
`ThievesElvenEmptyUndercroft.omwsave` and `elven-baseline-empty-tomb.jpg`.

In the hash-identified original Oblivion executable, command 1071 executes
at 00502DD0 and calls 00529840. The latter sets bit 02 of the quest flags
at offset 3C hex and reports modification mask 04. Twelve instruction
cases preserved the running bit, prior stage, and unrelated flag bits.
The probe is `build/oblivion-compat/thieves-guild/completequest-native-oracle.py`.
The fork stores completion independently of stage and running state and
includes it in the journal's finished status. Version 122 saves persist
that state and older saves retain their recorded stages and journal.

In `thieves-elven-questfixed-15`, the rebuilt game cold-loaded the same
pre-acceptance save. Armand's result marked Untaxing the Poor complete
with its existing stage and running state, enabled the bust and tomb,
and set both actor flags. Bendu entered the chapel undercroft and
crouched past the guard to take the bust in first person. Its own OnAdd
script reached stage 20 and sent Lex and his patrol to the Waterfront.
The rebuilt game binary SHA-256 was
`3d5bcaba6e4cb45da964ac7e86b4a9c805936d9dd5346b0cc06637ea3ed646aa`.
`scripts/verify_thieves_guild_elven_opening.py` checks six earned saves
for the baseline failure, the corrected stage result and the theft without
a reported crime. The fresh `thieves-elven-bust-cold-16` process loaded and
resaved the inventory and quest flags after the theft.

The exact component and engine inventories passed 213 and 731 selected
tests in `build/oblivion-compat/thieves-guild/completequest-engine-09`.
The initial Python run exposed an outdated upper bound and three recipe
targets in the fixture tools. With those updated for schema 122, the follow-up
`completequest-python-10` under the same directory passed 644 Python tests.

## The Elven Maiden and Methredhel's travel order

Bendu returned to the Waterfront with the bust. Lex's original search
line (03362D) reached stage 30, taught Where is Armand Christophe?, and
reevaluated Methredhel's package. She stayed in Amantius Allectus's house
with the diary contest's completed scripted Travel (00550D) still
selected. `ThievesElvenLexSearch` and `ThievesElvenMethredhelStalled` in
`thieves-elven-bust-cold-16` preserve the same selection and location
several real minutes apart.

In the isolated original game, the numeric `AddScriptPackage 0000550D`
selected the winning Travel package. `GetIsCurrentPackage 0000550D`
returned 1 immediately and 0 after the original resumed simulation.
Forcing the stage 30 condition in the independent probe then selected
Methredhel's authored Find package (009187). The fork now retires a
completed scripted Travel when reevaluating the actor, including actors
restored with the completed order in their saves. The original-game
captures are under `build/oblivion-compat/thieves-guild/methredhel-original-01`.

`thieves-elven-methredhel-fixed-17` cold-loaded `ThievesElvenLexSearch`
and selected the Find package with no scripted override.
`scripts/verify_thieves_guild_elven_travel.py` checks both baseline
saves and the rebuilt game's `ThievesElvenMethredhelReleased` save. The
`methredhel-engine-11` run passed 104 selected engine tests, including
save restoration with a completed scripted Find and Travel. The game
binary SHA-256 was
`6bcb9b51fd6955f3b824bdca3537abec74523702a30576ed74aceef38745f734`.

## The Elven Maiden and Methredhel's warning

In `thieves-elven-methredhel-fixed-17`, the released Find package
completed in Amantius's house while Bendu stood on the Waterfront.
Bendu returned to the Temple District, picked Amantius's front-door
lock, and spoke to Methredhel directly. Her authored responses reached
stage 50 and explained how to plant the bust. `ThievesElvenAmantiusSearch`
and `ThievesElvenMethredhelWarned` preserve the before and after states.

An independent run of the original executable staged Methredhel in
Myvryna's interior and Bendu in the Garden of Dareloth. She held her
position while the player waited two game hours. She opened the warning
when the player joined her inside. Captures are under
`build/oblivion-compat/thieves-guild/methredhel-find-original-02`.
The released Find package targets Player with Current Location and
zero search radius. The fork now keeps that local greeting pending
offscreen and approaches the player within the same cell.

The first recovery attempt kept the remote greeting pending, but the
save taken after entering Amantius's house retained an obsolete
destination above the settled actor. The follow-up restores the pending
greeting from its completed phase even after the actor has settled.

The final build cold-loaded both stage-30 checkpoints. Methredhel waited
in Amantius's house in `thieves-elven-find-remote-21`, then initiated
her original warning on room load in `thieves-elven-find-reload-22`.
Bendu followed all four dialogue choices through the instructions and
reached the same stage 50 as in the manual conversation.
`scripts/verify_thieves_guild_elven_warning.py` checks the five earned
saves. `methredhel-find-engine-13` passed 104 selected engine tests.
The game binary SHA-256 was
`9299da2184ad091f43c53b802e8e67c5414995c92c5f7b10f37ac3f794b6cf51`.

## The Elven Maiden and Lex's escort

Bendu picked Myvryna's level-20 front-door lock and crouched beside the
bed while she slept. Activating her cupboard ran its own result and
transferred the bust from Bendu to the cupboard at stage 60. He left
without a reported crime. Voice of the Emperor raised Lex's disposition
to 72, enough to pursue the accusation and bring the commission to stage
70. The original result made Myvryna's house public for the investigation.

Lex entered the house on his Escort package (0092A4), then stopped
beside the inside door as the cupboard script suspended player controls.
In `thieves-elven-find-reload-22/ThievesElvenLexDoorStall`, the zero-radius
endpoint was the door's model origin, 72 units above Lex's feet. The
paired exterior door's authored landing is on the reachable floor.
The isolated original replay staged Lex at the equivalent threshold.
Lex completed the escort and search, removed the bust, and selected
the package for speaking to Myvryna. See `lex-escort-original-03` and
`lex-escort-winning-records.txt` under `build/oblivion-compat/thieves-guild`.

A zero-radius escort to a reciprocal load door now uses its inbound
landing in the destination cell. Saved escorts retain their progress
and use the same landing on restore. Both the trapped-save replay in
`thieves-elven-lex-stall-fixed-23` and the ordinary escort in
`thieves-elven-lex-escort-fixed-24` ran Lex's package-end result and
selected the cupboard search (0355DD). The four-save verifier is
`scripts/verify_thieves_guild_elven_escort.py`. The
`lex-escort-engine-14` run passed 104 selected tests. The game binary
SHA-256 was
`7bb75e16dfcb1e1041f079c6731cbf4c5b9f373bf78350bddc7744811039fd2d`.

## The Elven Maiden and the cupboard search

After the doorway fix, Lex accepted the cupboard as his Find target
but stopped at its face. The old checkpoint in
`thieves-elven-lex-stall-fixed-23/ThievesElvenLexStartedSearch` places
him about 47 units horizontally from the cupboard's origin and 53
units below it. The original engine comparison for the preceding
escort also shows the original search removing the bust. A zero-distance
Find targeting a container now finishes within activation range when
the container can be reached from the actor's standing position.

The cold `thieves-elven-cupboard-replay-27` process loaded the stall
and completed the cupboard search. In the ordinary
`thieves-elven-investigation-tail-28` replay, Bendu followed Lex through
the door. Both runs heard the original conversation, removed the bust,
advanced to stage 75, restored the house's privacy, and returned player
controls. `scripts/verify_thieves_guild_elven_cupboard.py` checks the
three saves. `lex-cupboard-engine-15` passed 104 selected engine tests.
The game binary SHA-256 was
`50828cf3199953e97cbe6bf61494f7b720e1cfe1bba8177570db2dd9c334d278`.

Bendu can also enter ahead of Lex. The cold baseline stayed at stage 70
with the cupboard search active and controls suspended. The first
pathgrid waypoint (node 2) lay inside Bendu's footprint at the door
landing. Obstacle evasion alone repeatedly rebuilt the same route.

An interior Find route to a reference can now steer past an occupied
entry waypoint to the next waypoint on the same pathgrid. Movement
continues through the normal collision and arrival checks. The saved
stall recovered in `thieves-lex-occupied-recovery-127`. In the ordinary
replay `thieves-lex-occupied-approach-126`, Bendu used the front door
before Lex completed his door transition. Both searches removed the
bust, reached stage 75, restored the house's privacy, and returned
player controls. `ThievesElvenPlayerFirstEvidence.json` records the
entry order, the occupied waypoint, and the earned saves. The game
executable SHA-256 begins `87f97d8fc90d`.
`lex-player-first-engine-126/verification.json` records all 105 selected
engine tests passing.

## The Elven Maiden and Armand's turn-in

Bendu returned to the Garden of Dareloth at midnight. Armand's greeting
(034E9A) granted the Bandit promotion, 100 gold, and two Infamy, then moved
Myvryna to prison. In `thieves-elven-armand-cold-29/ThievesElvenTurnInBlocked`,
the stage-100 result stopped at PlaceAtMe because the marker was in the
inactive Cheydinhal Chapel Undercroft. The quest remained running, its
protection flags stayed set, and Ahdarji's Heirloom did not start.

On the original executable, the isolated stage-100 result stopped The Elven
Maiden and started Ahdarji's Heirloom while the player was still remote.
The original debug save identifies a new bust (FF000800) alongside the
disabled original (03362A). See `elven-turn-in-original-04` under
`build/oblivion-compat/thieves-guild` for the stock screenshots, save record
dump, and winning stage script and placements.

PlaceAtMe now creates a single loose item at its anchor even when the cell
has no active scene. In `thieves-elven-armand-fixed-31`, Bendu repeated the
greeting from the earned stage-75 save. The new bust was placed at the
undercroft marker (008044), Lex's and Myvryna's quest flags cleared, and the
commission stopped with Ahdarji's Heirloom running at stage 0. The independent
`thieves-elven-complete-cold-32` process reloaded and saved the same result.
`scripts/verify_thieves_guild_elven_turn_in.py` checks all four saves.
`elven-turn-in-engine-16` passed all 1,170 selected `Oblivion*` engine tests.
The replay and regular build both produced game binary SHA-256
`69eed483d08456042d3639b036aa61cf160b3258afa046e57a10ea1bfc95c028`.

## Ahdarji's Heirloom and the 200-gold fencing gate

Armand's referral sent Bendu to Bravil. S'krivva withheld the commission
at 119 fenced gold (response 035DD9). Bendu picked Red Diamond Jewelry's
level-38 shop lock after midnight, sneaked to the second display case, and
used the key he had pickpocketed from Hamlof. The display's Jeweled
Necklace (00C497) joined the one from the earlier burglary. Dar Jee bought
each necklace for 59 gold in Leyawiin, advancing Independent Thievery to
stage 45 at 237 fenced gold. Bendu bought nine lockpicks for 45 gold, and
the fencing total held. No crime was reported.

After a fresh load in `thieves-ahdarji-qualified-cold-33`, Bendu returned
to Bravil and spoke to S'krivva in her unlocked house. He accepted the
commission. Stage 10 equipped the ring on Alessia, stocked her jewelry
box with the book, and sent Amusei to the Leyawiin jail in prison
clothes. The result also set the Countess's and Hlidara's quest flags.
`scripts/verify_thieves_guild_ahdarji_commission.py` checks the refusal,
the second burglary, both sales, the cold load, and the commission.

Dar Jee remained available for trade in the street after his evening
wander package exhausted its route retries. The movement state is in
`thieves-elven-complete-cold-32/ThievesAhdarjiBeforeDarJeeTrade`.

## Ahdarji's Heirloom and the jail visit

Bendu met Ahdarji at the Three Sisters Inn, declined her request to kill
Amusei, and took the public route through County Hall to the dungeon.
He paid the jailor 20 gold. The jailor reached his prescribed marker
but stopped before unlocking the corridor. The earned stall is in
`thieves-ahdarji-dungeon-34/ThievesAhdarjiBribedDoorStall`.

In the isolated original-game probe under `ahdarji-packages-original-05`,
the guard's Find package opened the corridor door (02730D) and left
Amusei's cell (0256EE) locked. The fork now measures a hinged door's
reach from the actor's body height and retries the interrupted action
when that door is within reach. The same paid bribe recovered on cold
load in `thieves-ahdarji-jail-fixed-35`. The jailor used his own key
and opened the corridor once. Bendu sneaked through, spoke to Amusei
through the bars, and traded one lockpick for the Countess's identity
at stage 40. The fencing total stayed at 237 and no crime was reported.

`scripts/verify_thieves_guild_ahdarji_jail.py` checks the four saves.
`ahdarji-jail-door-engine-17` passed 104 selected engine tests. The
game binary SHA-256 was
`0c51719b1cccbd48339dbe30c4a37eb224425d906bb64290cbed7d58ebda4902`.

## Ahdarji's Heirloom and the nightly ring transfer

The original game held Alessia's evening package through 11 p.m. and
deposited the ring at midnight. It kept the ring in the box during the
6 a.m. package and retrieved it after 7 a.m. The isolated natural clock
rollovers are in `ahdarji-packages-original-05`. A fixed starting hour
with duration zero now lasts for that hour. The wildcard schedule
continues to support all-day packages.

The first corrected schedule exposed a second fault. The package
callback could find the Countess in an inactive cell but inventory
removal required her to be in the active registry. Prepared removal
now accepts the same resident actor in an inactive cell. On the
following night, low-process package conditions read her authored
inventory and missed the ring restored by the morning callback.
GetItemCount now reads saved actor inventory before consulting the
actor base.

`thieves-ahdarji-ring-recovered-39` loaded the original midnight
stall, deposited one ring, and restored it to Alessia after 7 a.m.
`ThievesAhdarjiSecondNightMissed` preserves the second-night failure
at 11:50 p.m. The complete candidate cold-loaded that save in
`thieves-ahdarji-ring-repeat-40`, then the regular CMake binary repeated
the course in `thieves-ahdarji-ring-canonical-43`. The Countess selected
the intended 11 p.m. package, transferred one ring at midnight, and
wore it after 7 a.m. `scripts/verify_thieves_guild_ahdarji_ring_schedule.py`
checks the saved timing, package identities, and ring ownership.

Bendu earned the 200-gold offer from Ahdarji and offered Rancid Ra'dirsha
10 gold for the castle lead in the original campaign branch. The
older game binary had already left two copies of the ring in that
branch, so the main course resumed the earned jail checkpoint and
repeated Amusei's lockpick exchange using the corrected game.

`ahdarji-ring-integration-25` passed 1,154 selected ESM4 component
tests and 1,170 selected Oblivion engine tests. The CMake game binary
SHA-256 was
`4a2c7f011e9888476100e50defa7c2e716e47f7d2c5e1aefa5a6419e12af182e`.
The gameplay candidate in `ahdarji-ring-isolated-link-24` used the
same changes and had SHA-256
`c9f8a15e8ffc36d1c44769eaf4b964c7d61aec70ab0bfe197e5af9acb4c42fd8`.

## Ahdarji's Heirloom and the castle burglary

Bendu used the basement lever (048E8F), picked the two passage locks
(048E2F and 048E85), and opened the hidden wall in the private quarters
with its own lever (048E90). He picked the inside hall and bedroom
doors, then opened the bedside jewelry box (00A0EF) with a lockpick.
The Countess's 11 p.m. package had deposited one ring while he was
in the basement.

Bendu crouched past the bed and stole Ahdarji's ring, a Bronze Amulet,
and a Bronze Necklace. The ring's inventory-add script advanced the
quest to stage 60. He left through the passage and the County Hall.
`ThievesAhdarjiBeforeBasementClean`, `ThievesAhdarjiBeforeBedroom`,
`ThievesAhdarjiRingTaken`, and `ThievesAhdarjiEscapedCastle` trace the
single ring from the Countess to the box to Bendu's inventory. Both
bronze items retained the Countess's ownership, the fencing total
stayed at 237 gold, and the game recorded zero reported crimes.

## Ahdarji's Heirloom and the two rewards

The earned `ThievesAhdarjiRingReturned` save in
`thieves-ahdarji-clean-course-42` reached stage 70 with the ring still in
Bendu's pack and his gold at 325. The master's compiled stage result binds
both `PlayerRef` commands to reference (000014). ObScript now resolves that
spelling to the live player, so the result takes the ring and pays the
200 gold agreed at stage 45.

In the same baseline run, S'krivva's report moved Amusei to Skingrad and
then aborted at his `AddItem Gold001 -3`. The save
`ThievesAhdarjiFinalReportBlocked` remained at stage 80. The original
executable accepted that signed operation and gave Amusei a count of
three. Its isolated stage-80 result also paid the player 200 gold and
opened Misdirection. See `ahdarji-packages-original-05` for the original
screenshots and `OriginalAhdarjiSignedGold80.ess`. The fork now allows
gold through the existing signed stock handling for an NPC with no
authored stock of that item.

Bendu returned the ring at the Three Sisters Inn, then gave his final
report to S'krivva at the Lonely Suitor Lodge. Both exchanges paid 200
gold, bringing his cash from 325 to 725. S'krivva promoted him to Prowler
and increased his Infamy by two. Stage 100 switched Amusei's bed to
Skingrad, cleared the Countess's and Hlidara's quest flags, and started
Misdirection. The fencing total stayed at 237 and no crime was reported.

`scripts/verify_thieves_guild_ahdarji_turn_in.py` checks the baseline,
fixed course and independent cold resave. `ahdarji-turn-in-engine-27`
passed 1,170 Oblivion engine tests and `ahdarji-turn-in-obscript-28`
passed 31 ObScript component tests. The CMake game binary SHA-256 was
`734f77b5537d6d991fb6e100e3596086bb78d8ca9163dc3e80328bef9cd54034`.

## The Fair Deal's opening hours

S'krivva withheld Misdirection at 237 fenced gold. Bendu went to the
Fair Deal in Bravil to look for more loot. In
`thieves-ahdarji-complete-cold-47/ThievesMisdirectionFairDealDaytimeLocked`,
Nilawen's 8 a.m. Travel package (023637) unlocked both halves of the
shop entrance at arrival and immediately locked them again on completion.

In the isolated original executable, both door references (02FF9A and
02FFD5) were locked before 8 a.m., open shortly after 8 a.m., and locked
again once Nilawen had left after 8 p.m. The observations are in
`ahdarji-packages-original-05/original-fair-deal-*.png`. Merchant Travel
packages with scheduled service hours now wait at the destination until
closing. Ordinary Travel retains its arrival result.

The repaired opening in `thieves-misdirection-fair-deal-48` took Bendu
through the public front door during the service package. The regular
build in `thieves-misdirection-fair-deal-50` cold-loaded the opened shop,
kept both doors unlocked into the afternoon, then relocked them at the
end of the shift. `scripts/verify_thieves_guild_fair_deal_hours.py` checks
the two door halves and the package across all five saves. The regular
build's SHA-256 was
`9b2d1caaa48537b53f9d268073e8890c9884e1d2557d5072bb9d7c8ac2fc4445`.
`fair-deal-components-32` passed all four package phase tests, and
`fair-deal-engine-34` passed 1,170 Oblivion engine tests.

## The Fair Deal's stock and inherited ownership

Bendu failed twice to lift Nilawen's key, drawing a 25-gold bounty on
each branch. From the clean checkpoint he tried the level-60 shop lock
and broke four picks. He returned when the shop opened and crouched behind
the counter to take Provinces of Tamriel, The Wolf Queen, Book Eight,
Thief of Virtue, and an Absorb Speed scroll. In
`thieves-misdirection-fair-deal-50/ThievesMisdirectionFairDealLoot` all
four transferred without an owner, even though Nilawen owns the shop.

The original game shows a red book icon when aiming at Provinces of
Tamriel and a red hand for the loose soul gems on the same shelf. A Bravil
guard responded after the isolated player took a gem. See
`ahdarji-packages-original-05/original-fair-deal-book-red-hand.png` and
`original-fair-deal-theft-aftermath.png`. The hash-identified ownership
query at 004DB6B0 falls back to the current cell for loose items. The
winning book references have no direct owner and the Fair Deal CELL has
Nilawen as owner.

The pickup path now retains the cell owner on authored loose items when
Bendu lacks a claim to that cell's contents. The four matching pickups in
`thieves-misdirection-owned-loot-52` retained Nilawen's ownership and left
no bounty. Bendu also took a filled Common Soul Gem from the shelf.
`fair-deal-ownership-engine-35` passed 1,170 selected engine tests. The
game binary SHA-256 was
`91db1a179afc4e1f72afb58183a23275b03b45231eb602226a0cfa3edd686961`.

The independent `thieves-misdirection-ownership-cold-53` process
retained the shop ownership on reload. The save comparison is in
`scripts/verify_thieves_guild_fair_deal_loot.py`.

## Fencing stolen books and soul gems

Luciana's trade screen refused the book and the gem in
`thieves-misdirection-owned-loot-52/ThievesMisdirectionLucianaShopStockRefused`.
The native NPC service projection dropped the Books flag. The transaction
also rejected Books and Soul Gems. Both item types now use the existing
trade path for unscripted goods, and the service projection retains Books.
The original game offered both items for sale to Luciana at rank four in
`ahdarji-packages-original-05/original-luciana-rank4-sell-misc.png`.

In `thieves-misdirection-luciana-fixed-54`, Bendu took his loot to
Dar Jee in Leyawiin. Dar Jee paid 8 gold for Provinces of Tamriel and
45 for the filled Common Soul Gem. The stock passed from Nilawen's
ownership to Dar Jee's chest, and each payment raised the fencing ledger
by the same amount. Bendu finished at 778 gold in his purse and 290 fenced
with no reported crimes. `scripts/verify_thieves_guild_fair_deal_sales.py`
checks the failed baseline and both sales. `luciana-barter-engine-38`
passed 1,170 Oblivion engine tests. The binary SHA-256 was
`077fd2a4cc6904ae79ca4c33b1967dd9fad07e609478e8aaf7ee317f0475a3ce`.

## Fence service and guild rank

The original game refused Luciana's service at Prowler and opened her
shop at Cat Burglar. See `ahdarji-packages-original-05/original-luciana-rank3-barter.png`
and `original-luciana-rank4-barter.png`. The fork opened her shop at
Prowler in `ThievesMisdirectionLucianaRankBypass`.

Clicking Barter now evaluates the winning ServiceRefusal topic (00010E)
with the native barter menu value. Its original rank check (03D800)
used Bendu's live rank of three, spoke Luciana's refusal, and kept him
in dialogue in `thieves-fence-refusal-clean-57`. His purse, inventory,
and 237-gold fencing total were retained. Bogrum's ordinary shop opened
in the separate `thieves-fence-refusal-cold-56` run. The refusal evidence is in
`original-luciana-rank3-barter.png` and `luciana-patch-refusal-verified.jpg`.
`fence-service-refusal-engine-39` passed 1,170 Oblivion engine tests.
The runtime binary SHA-256 was
`78fbc038e9d203d0efc66cd49494ad1adab54b4a10913dfc5af8ed17df2b462e`.

Bendu subsequently sold two more books for 11 gold and reached 301 fenced.
S'krivva granted Misdirection and sent him to find Methredhel. No-Coins
Draninus sold him the location for 15 gold, and Bendu picked Dynari
Amnis's lock and received the Gray Fox's note.

## Misdirection and the Arcane University burglary

Bendu broke nine picks before he opened Dynari's front door on the tenth
attempt. After Methredhel gave him the note, he entered the public
Arch-Mage's Lobby and crouched to both teleport pads. He took the Icestaff
from the table and planted the note next to the sleeping Arch-Mage.
The baseline `ThievesMisdirectionIcestaffPickedUp` in
`thieves-misdirection-dar-jee-cold-55` had the staff but stayed at stage 15.

The winning staff weapon (002DDF) uses script 00A1B4. Its `OnAdd Player`
sets the staff-stolen flag and advances Misdirection to stage 19. The
pickup path now transfers script ownership for placed singleton weapons
with an inventory-add event, alongside the existing armor and miscellaneous
item cases. The corrected replay began from the save named
`ThievesMisdirectionIcestaffTaken`, recorded just before the pickup.

In `thieves-misdirection-staff-fixed-58`, the pickup now recorded stage 19.
Activating the nightstand then moved the note into it and advanced to
stage 20. The nightstand was still locked, the staff was in Bendu's pack,
and he had no bounty. `scripts/verify_thieves_guild_misdirection_heist.py`
checks the baseline and the repaired saves.
`misdirection-staff-engine-40` passed 1,170 Oblivion engine tests.
The binary SHA-256 was
`107c3f07711be9e0598aacff3379229c50e8626a62bffbf4a097f787e8985614`.

## Misdirection and Lex's dropped letter

Methredhel took the Icestaff and sent Bendu to watch Lex. He crept
close enough to trigger the Dremora's arrival. Both of its packages ran,
and Lex delivered his lines. In `ThievesMisdirectionLexDropBlocked`
from `thieves-misdirection-staff-fixed-58`, Lex's script (0355DA)
stopped at stage 29 on the unsupported `Drop TG05MagesNote 1`. Lex still
had the only letter. The isolated original engine removed that letter
from Lex and placed it in the world in
`ahdarji-packages-original-05/original-lex-drop-counts-confirmed.png`.

Native `Drop` now consumes the inventory stack as it publishes the
placed reference. `thieves-misdirection-drop-fixed-59` cold-loaded the
stage-29 save, reached stage 30, and cleared all ten guard force-run
flags. Bendu read and took Raminus Polus's note. An independent
`thieves-misdirection-letter-cold-60` run retained the same dropped
reference through reload and recovered it again. It took one copy and
removed that reference from Lex's dropped-items list. Both runs passed
`scripts/verify_thieves_guild_misdirection_letter.py`. The game binary
SHA-256 was
`7a8c3747558e1e9711a4d71571866ebbb679e2d3d2afc550513ed4ed14cbed5a`.
`misdirection-drop-committed-engine-43` passed all 1,170 selected
`Oblivion*` tests on the committed letter fix.

## Misdirection and Ontus Vanin's chest

Methredhel gave Bendu the Icestaff at stage 45. He broke his last two
lockpicks on Ontus's front door and bought sixteen from Dar Jee for 80
gold. Back in Talos Plaza, he picked the front door (02C3B5, level 30)
and the private quarters door (03D9C6, level 7), then planted the staff
in the bedroom chest (0910F0) while sneaking. `ThievesMisdirectionOntusStaffInChest`
records stage 50, one staff in the chest, and no bounty.

S'krivva's Hieronymus Lex response (01C4E2) paid 300 gold, granted Cat
Burglar and two Infamy, and closed Misdirection at stage 100. The result
removed the staff from Ontus's chest, reenabled its Arcane University
reference (071043), and started Lost Histories. The report and an
independent cold resave passed `scripts/verify_thieves_guild_misdirection_turn_in.py`.
S'krivva then withheld the next commission at 301 fenced gold (002DE1),
preserved in `thieves-misdirection-drop-fixed-59/ThievesLostHistoriesBelowGate`.

## Lost Histories and the 400-gold fencing gate

Bendu reloaded the completed Misdirection save and met Luciana at the
Lonely Suitor Lodge. Barter opened at his earned Cat Burglar rank. She
bought the bronze amulet stolen from Castle Leyawiin for six gold and
took ownership of it in her merchant chest. Bendu then picked Red
Diamond Jewelry's front lock after hours and took two Gold Emerald Rings
(07C188 and 07C189) from the open display while crouching. Both retained
Hamlof's ownership until Luciana paid 45 gold apiece. The final bronze
necklace from Leyawiin sold for three gold and brought the ledger to
exactly 400. The burglary and sales left zero bounty.

Bendu caught S'krivva near the Bravil chapel and accepted Lost Histories
(002DE2). Stage 10 moved Amusei to the castle wine cellar, enabled
Larthjar and the blood trail, and protected Amusei as a quest actor.
`scripts/verify_thieves_guild_lost_histories_commission.py` checks the refusal,
the four Luciana sales, and the accepted commission.

## Lost Histories and the Skingrad dungeon

Foul Fagus took twenty gold and explained that Captain Dion arrested
Theranis at the Two Sisters Lodge. Bendu reached the dungeon through the
castle courtyard, crouched beside the seated day jailor (02C0B8), and lifted
one Skingrad Dungeon Key (035F8D). He used it to unlock the cell block door
(020095). The tip, key transfer and unlocked door survived successive
saves with zero bounty and no lockpicks spent.

Larthjar explained what the Pale Lady had done to Theranis and mentioned
the blood left by his cellmate. His response (00BD5A) advanced the journal
to stage 40. Bendu also kept his promise to unlock Larthjar's door, setting
the escape flag. `scripts/verify_thieves_guild_lost_histories_jail.py` checks
those saves and the flag.

## Lost Histories and Amusei's rescue

Bendu pulled the Strange Candle (083434) and passed the sliding wall before
it closed. He reached the wine cellar, opened the second wall with its
turn handle (056132), then opened the secret barrel with the other candle
(02E8D8). Approaching the blood beyond the barrel brought out the Pale Lady.
She detected Bendu even after he used the Chameleon scroll. He found
Theranis's body at stage 45 and used a lockpick to open Amusei's portcullis
(08343E). The first attempt succeeded and he left the Pale Lady alive.

Amusei's dialogue advanced the quest to stage 50 and sent Larthjar to his
new bed. Amusei followed Bendu through the barrel passage and crossed the
wine cellar door into the dining hall. The Pale Lady stayed behind.
`scripts/verify_thieves_guild_lost_histories_cellar.py` checks the secret
barrel, the picked portcullis, the clean crime record, and the escort.

## Lost Histories and the escape bounty

Amusei followed Bendu across the County Hall and the courtyard after Bendu
picked the courtyard lock. The road outside the castle led to a rendezvous
where Amusei identified the book's hiding spot. The first pass hit unsupported
`ModCrimeGold` in Skingrad's guard script (0174B7) and in the stage-52 dialogue
result. The interruption also kept the guard script from setting its flag
that prevents repeat charges.

In the hash-checked original executable, opcode 1076 hex enters 00504D00.
The instructions at 00504D66–00504D79 pass a signed integer converted to
float to the actor's bounty mutation slot. The slot resolves to 0060FC20 in
both checked actor vtables. The fork now routes the relative amount through
the existing bounty storage and actor projection. The separate accumulation
of Infamy and highest bounty for positive increments remains open in the
shared crime system. Instruction evidence is in
`build/oblivion-compat/thieves-guild/lost-histories-bounty-original-01/command-proof.json`.
The regression covers positive and negative amounts, normal and Shivering
Isles routing, and saved fractions. All 1,170 `Oblivion*` engine tests passed
with the patch in `lost-histories-bounty-engine-44/verification.json`.

On the rebuilt game, the crouched courtyard route initially passed undetected.
Bendu returned to the barracks to test detection while Amusei still followed
him. One guard added 500 bounty and set `PCSpotted`. Both escaped and Amusei's
book dialogue subtracted exactly 500. Bendu still had 1,033 gold and seven
lockpicks. The matched saves and command traces are in
`build/bruma-integration/replay/thieves-lost-histories-bounty-fixed-62`.

## Lost Histories and the handoff to Taking Care of Lex

Bendu took the book (00BF8D) from under the bush behind Nerastarel's house.
That advanced Lost Histories to stage 60. S'krivva took the book at her house
in Bravil and paid 400 gold and two Infamy (0174B9). The result disabled the
blood trail and Theranis's body, cleared Amusei's quest flag, closed Lost
Histories at stage 100 and started Taking Care of Lex at stage zero.
`scripts/verify_thieves_guild_lost_histories_turn_in.py` checks the bounty
and clue sequence, book pickup, turn-in, and fresh-process handoff.

## Taking Care of Lex and the Mystic Emporium key

Bendu crouched around the counter and lifted the Mystic Emporium Key
(01D1FE) from Calindil. The save records the transfer and zero bounty.
After closing time the exterior door (02C3D0) locked at level 42 and
offered lockpicking even with the key in Bendu's inventory. Its reciprocal
interior door (02C252) carries the authored lock and key.

The hash-checked original game opened 02C3D0 in a separate master-only
probe after confirming the key count and locked state. The original
screens and inputs are in
`build/oblivion-compat/thieves-guild/mystic-scheduled-key-original-06/verification.json`.
The fork now resolves an exterior entrance's missing key from its
reciprocal interior lock. Player and AI door checks use the same key.
All 1,170 `Oblivion*` engine tests passed in
`build/oblivion-compat/thieves-guild/mystic-key-engine-45/verification.json`.
The cold replay `thieves-lex-mystic-key-fixed-64/ThievesLexMysticKeyUsedFixed`
entered the shop from the original locked-door save with the stolen key,
all seven picks still in the bag, and zero bounty.

## Taking Care of Lex and the 500-gold fencing gate

S'krivva refused the assignment at 400 fenced gold (01EE3D). Bendu used
a lockpick on the first Mystic Emporium run and took three Lesser Soul
Gems and one Petty Soul Gem while crouched. Luciana paid 22 gold for each
Lesser gem and 11 for the Petty gem, raising the ledger to 477. Bendu
then took two Common Soul Gems from the Fair Deal and fenced both with
Luciana for 22 apiece. All six gems retained their original owners until
the sales, and the ledger reached 521 with zero bounty.

S'krivva offered the Lex commission (00C011) and accepted Bendu's agreement
(00C019). The journal reached stage 10 and Dairihill's desk received one
List of Candidates. `scripts/verify_thieves_guild_lex_commission.py` checks
the refusal, both burglaries, the six sales, and the accepted commission.

## Taking Care of Lex and Orrin's secret passage

Penniless Olvus directed Bendu to Orrin in Castle Anvil. Orrin's greeting
(0982D9) queued his Find package (0983B2). Its stand marker put Orrin
about 172 units from the movable pillar, beyond the fork's 150-unit
player reach but within the package's 256-unit target distance.
The old build interrupted the package before the pillar activation and
left Taking Care of Lex at stage 12. The original game reached stage 13
after Orrin's greeting in the isolated master-only probe
`anvil-orrin-original-07/original-orrin-stage13.png`.

Find actions now honor their authored reach and can retry a reachable
placed activator after restoring an interrupted package. The regression
checks interruption recovery and one-time dispatch across save and load.
All 1,170 Oblivion engine tests passed in `orrin-package-engine-46/verification.json`.
In the earned replay from the Anvil checkpoint, Orrin used the pillar,
disabled the passage blocker, opened the wall panel, and advanced the
journal to stage 13 through his package completion script.

## Taking Care of Lex and Dairihill's desk

Bendu followed Orrin's passage into the private quarters, opened the
second movable pillar (02D6FE), and reached Dairihill's office while she
was in the dining hall. He picked the office door and the desk while
crouched and took only the List of Candidates. Its inventory script
advanced the journal to stage 20. The before and after saves confirm
both picked locks, the transfer of one letter owned by Dairihill, and
zero bounty or reported crimes.

## Taking Care of Lex and the forged letter

Bendu left Castle Anvil through the Great Hall and met the Stranger in
the Abandoned House. The Stranger took the original letter at stage 30.
After Bendu waited 24 hours through the regular menu, the Stranger offered
the finished letter. Bendu paid 500 gold, received one Forged List of
Candidates, and advanced the journal to stage 40. Reinspection of the
two saves confirmed the date change, the payment, and the Imperial Seal
becoming available.

## Taking Care of Lex and the Imperial Seal

Bendu entered the Imperial Legion Offices and found the commander's
inner door locked at level 90. He followed Adamus Phillida to the barracks
and pickpocketed the Imperial Watch Office Key. The first attempt raised
a 25-gold bounty. After an ordinary reload of the earlier barracks save,
the second attempt transferred the key with zero bounty. The earlier
attempt remains in `ThievesLexPhillidaOfficeKey.omwsave`.

The stolen key opened the inner door without using a lockpick.
Bendu used the Imperial Seal (00AA3D) at the commander's desk while
crouched. The seal stayed in place and its script turned the forgery
into one sealed letter, advancing the journal to stage 50. The earned
save confirms seven lockpicks, zero bounty, and no reported crimes.

## Taking Care of Lex and the Countess's orders

Bendu returned to Castle Anvil and waited for the Countess's public
audience. He took the sealed letter directly to Millona Umbranox.
Her New Guard Captain response (098399) took the sealed letter and
issued one set of Transfer Orders at stage 80. The save confirms
the exchange, 1,054 gold, and zero bounty.

## Taking Care of Lex and the Shadowfoot promotion

Bendu met Lex near the Waterfront bridge and delivered the transfer
orders through the New Guard Captain topic (09839E). Stage 85 removed the
orders, assigned Lex his travel package to Anvil, removed the Imperial
City and Imperial Watch faction memberships, and added the three Anvil
memberships. The save confirms the new faction ranks and that Lex began
the trip.

S'krivva's Hieronymus Lex reassigned response (098390) paid 1,000 gold,
raised Infamy to 13, and promoted Bendu to Shadowfoot with access to Orrin
as a fence. The save confirms stage 90, 2,054 gold, and zero bounty.
The fencing ledger remains at 521, and Turning a Blind Eye is at stage zero.

## Fencing stolen armor with Orrin

Bendu took a Silver Claymore and Steel Cuirass from Morvayn's Peacemakers
while crouched. Both items retained Morvayn's ownership and Bendu incurred
zero bounty. Orrin paid 28 for the claymore, bringing the ledger to 549, but
the fork's barter screen refused the cuirass. Orrin's authored services
include Armor. The native service projection dropped that bit and the
transaction also omitted the armor record type.

Orrin accepted the same stolen cuirass in the isolated original-game
probe `orrin-armor-original-08`. The sale moved the displayed purse from
1,200 to 1,260 and the original stolen-goods ledger from zero to 60.
With both paths fixed, the cold replay from
`ThievesLexOrrinArmorRefused` sold Bendu's existing cuirass for 39.
Orrin's chest received one cuirass at its saved condition, the purse and
fencing ledger each increased by 39, and the bounty stayed at zero.
All 1,171 Oblivion engine tests passed in `orrin-armor-engine-47/verification.json`.

## The Castle Anvil jewelry burglary

Bendu returned through Orrin's passage after a cold load. Both panels were
still open. He picked the door to the Royal Quarters and opened the locked
display case (033BE7) while crouched. The before and after saves confirm
one Ebony Emerald Ring, one Jeweled Necklace, and one Gold Necklace taken
from the display, all owned by the Anvil Castle faction. The burglary
left the bounty and reported crimes at zero.

Orrin paid 22 gold for the Gold Necklace and took it into his merchant
chest. The payment brought the fencing ledger from 588 to 610 and the
purse to 2,143. The earned save confirms Taking Care of Lex at stage 100,
Turning a Blind Eye active at stage 1, and the other two pieces of jewelry
still in Bendu's inventory.

## Turning a Blind Eye and the Bruma departure

Methredhel found Bendu at the Imperial City Waterfront and directed him
to Helvius Cecia's house in Bruma. The Gray Fox accepted his help,
revealed the Temple of the Ancestor Moths, and made Savilla's Stone
available. Leaving the house in the old build kept the quest at stage 20.
Helvius was still indoors because his exterior Wander package (025CFB)
had interrupted. Its marker has a 128-unit radius, and its nearest
enabled pathgrid point is about 208 units away.

The isolated original replay in `helvius-leaving-original-09` shows
Helvius outside and normal exits advancing both stage 20 to 25 and a
separately staged stage 40 to 50. Exterior Wander packages centered on
position markers now fall back to the nearest enabled pathgrid point
when the authored radius has no candidate. They also retry that
destination when restoring an interrupted package.

The cold fork replay from `ThievesBlindMethredhelSummons` preserved the
earned message and 610-gold fencing ledger. Helvius walked out on his
package. Bendu accepted the assignment through dialogue, exited the
house, and reached stage 25 with the Gray Fox disabled. All 1,172
Oblivion engine tests passed in `helvius-wander-engine-51/verification.json`.

## Turning a Blind Eye and Holger's key

On the earlier earned commission branch, Bendu walked north from
Cheydinhal and discovered the temple. He picked the level-10 door to
the monks' quarters and waited for Brother Holger to return. Holger
dismissed the question about Savilla's Stone. Bendu picked Holger's
pockets for one Ancestor Moth Temple key and left his two gold alone.
The before and after saves confirm the transfer with zero bounty and
zero reported crimes.

The stolen key opened both the level-50 exterior crypt door (08FFE9)
and the level-10 inner door (090111). Bendu still had seven lockpicks.
The inner door and entrance marker ran their authored scripts and
recorded stages 4 and 28. The separate cold replay above verifies the
earlier stage-25 departure after the Wander fix.

## Turning a Blind Eye and the monks' detection

Two attempts in the Temple of the Moth Halls ended when the blind priests
detected Bendu and killed him. Their script had set the Blindness actor
value to 100, which was present in the entrance save. The fork's
detection code read the magic effect without reading the scripted
actor value. The original caller reads actor value 45 at 005F68C4.
At fixed distance, light, posture, and skills, the original scorer
returned +42 at zero Blindness and −19 at 100. The inputs and results
are in `moth-halls-original-10/detection-blindness-oracle.json`.

Detection now combines the native actor value with the existing Blind
magic effect. The regression calls the script command and confirms
that it reduces awareness without removing its nonvisual terms.
All 1,172 Oblivion engine tests passed in
`moth-blindness-engine-52/verification.json`. The fixed cold replay
from `ThievesBlindCatacombsEntry` passed through the earlier encounters
and reached the west stairs crouched, at full health and without combat.

The west stair obstruction came from a live rat (09833C) occupying the
opening. The movement trace identified it in
`thieves-blind-stair-obstruction-74/console.log`. Bendu jumped over it,
picked the door to the second floor, and escaped a pursuing prelate
through two more locks without attacking. The third-floor save records
four lockpicks, zero bounty, and the same death counts as the stair save.

On the third floor, the direct path crosses several overlapping spike
traps. The contacts cost 11.5 health apiece and drove Bendu back. The
isolated original game also recorded an 11.5-health hit and moved the
test character about 102 units sideways in
`moth-spikes-original-11/original-spikes-after-walk.png`. Bendu reloaded
the cavern entrance and took the western passage around the spike room.
He jumped the swinging log, picked the level-40 shrine door with his
last successful attempt, and crouched past the final prelate. Taking
Savilla's Stone triggered stage 30. He reached the altar and picked up
the stone without a hit or a fight in the shrine.

The eastern passage led to the chest with the Gray Cowl note and the
exit ladder. Bendu took the note, escaped through the ladder, and told
the Gray Fox what he had found. The stage-40 turn-in removed the stone
and granted 500 gold and two Infamy. The saves summarized in
`BlindTurnInEvidence.json` preserve the fencing ledger, zero bounty,
and the same death counts.

Helvius returned indoors before Bendu left on the first turn-in. The
quest stayed at stage 40. The isolated original-game replay in
`helvius-slow-return-original-13/slow-original-proof-after-actual-exit.png`
also stayed at 40 when the player used the door with Helvius inside.
The earlier original replay with Helvius outside reached stage 50. In
the earned game, Bendu waited outside until Sunday morning. Helvius
left on his chapel package (00346D), and his script advanced the
quest to 50 and started Arrow of Extrication.

The western shrine stair (094DC2) blocked a straight walk near
y=−1151 and z=−359. An isolated original walk reached y=−1263 and
z=−290. The blocking face has a 47.6-degree pitch. Oblivion
character movement now allows a 50-degree slope, and the save-loading
backend passes the game profile when it creates the replacement physics
scene. The cold fork replay reached y=−1268 and z=−287, with successful
steps on the previously blocking face. The original capture is in
`moth-shrine-original-12/original-shrine-correct-stair-after.png`, and
the fork replay is `thieves-blind-shrine-slope-reloaded-79`.
All 1,185 Oblivion and actor-bounds engine tests passed in
`moth-shrine-slope-engine-54/verification.json`.

Ongar paid 63 gold for the Ebony Emerald Ring and 70 for the Jeweled
Necklace at Olav's Tap and Tack. Both pieces came from the Anvil Royal
Quarters burglary. The two transactions raised the fencing ledger
from 610 to 743. Bendu bought twenty lockpicks for five gold apiece.
The earned save contains 21 picks and 2,676 gold, and records Turning a
Blind Eye closed at stage 100 and Arrow of Extrication active at stage 1.

After Bendu traveled to the Waterfront, Amusei's Find package kept
Olav's Tap and Tack in Bruma as its destination. He walked away from
Bendu toward the door on that route. The winning package (01474C)
targets the player without a fixed search area. An isolated original
probe measured Amusei changing course in response to a relocation
across the Waterfront. See `amusei-moving-original-14/original-found-pursuit.png`
and `original-redirect-measurement.png` in the same directory.

Find packages with specific moving targets now refresh their destinations
while walking, even when the old route includes a door. Active door and
exterior transitions finish before rerouting. In the cold replay
`thieves-arrow-moving-messenger-fixed-82`, Amusei replaced the Bruma
destination with Bendu's Waterfront position and then updated it as Bendu
walked. He initiated conversation at the Waterfront stairs. Bendu asked
for the message and started the Chorrol meeting at stage 10. All 1,172
Oblivion engine tests passed in `arrow-moving-messenger-engine-56/verification.json`.

Bendu found Fathis Aren on his afternoon visit to the Bravil Mages Guild.
He crouched behind Fathis and opened his pockets. The first transfer
failed and left both keys in place. In the second attempt Bendu took
Aren's Strange Key and the Castle Bravil Interior Key. The
`ThievesArrowFathisKeysLifted` save records both transfers and zero bounty.

At Malintus Ancrus's house, the Gray Fox commissioned the theft at
stage 20. The scripted result placed one Key-Shaped Arrowhead in
Fathis's tower chest. Bendu kept both pickpocketed keys and advanced to
stage 22 by leaving the house through its front door.

Wretched Aia took 20 gold for the secret-passage lead at Bravil's north
entrance. Bendu used the stolen interior key on the North Wing route and
Fathis's room door. He picked both level-30 chests on the first attempt.
Reopening the unlocked chests let their scripts record both searches and
advance the quest to stage 27. `ThievesArrowFathisChestsLooted` records
Fathis's ownership on the loot, 21 lockpicks, and zero bounty.

Bendu activated the movable pillar. The script played the opening
animations for the pillar and the stone wall. He crouched through the
opening and used Aren's Strange Key to enter the Wizard's Grotto.

Bendu crouched past the first Dremora and opened the level-20 grotto gate
with Aren's Strange Key. `ThievesArrowGrottoPastDremora` records the next
cave with full health. A conjurer spotted him during the crossing farther
in. Bendu reached the flooded shaft without attacking.

The grotto (0863F8) sets the water flag and omits the height subrecord.
The old game saved −200000 as the height, and Bendu fell onto rocks
instead of swimming. In the isolated original replay, the player could
swim with a draining breath meter below z=−400 and settled at z=−5 when
placed above the surface. The measurements are in
`arrow-grotto-water-original-15/original-underwater-position.png` and
`original-water-surface-position.png`.

Flooded Oblivion interiors now default to a surface at z=0 when the
height is missing. Loading an older save replaces the missing-height
sentinel with the cell's resolved height. The cold run
`thieves-arrow-grotto-water-fixed-83` resaved the same grotto state at
z=0 water height and let Bendu swim and dive with the breath meter visible.
The first dive ran out of air while looking for the passage. The next
attempt starts from `ThievesArrowGrottoPastDremora` and retrieves the
Potion of the Sea placed in the conjurer's room (009B1E).
All ten selected component tests and 1,172 engine tests passed in
`arrow-grotto-water-57/verification.json`.

Bendu took the Potion of the Sea, evaded the conjurers and returned to
the shaft. The fork did not consume the dose using the inventory avatar.
The isolated original game consumes one dose, raises current Water
Breathing from 0 to 1, and leaves base Water Breathing at 0. A second
dose raises the current value to 2. The original observations are in
`arrow-grotto-water-original-15/original-potion-after.png` and
`original-potion-overlap.png`. Both the actor value and the effect query
returned to zero after the doses expired. The potion's winning effect
lasts 45 seconds.

The rebuilt game consumes one dose through the inventory and saves its
timed effect. At z=−392, Bendu still had all 19 seconds of breath with
29.24 seconds of Water Breathing left. A separate process loaded that
underwater save, swam farther west, and resaved at z=−478 with 19 seconds
of breath and 21.60 seconds of Water Breathing left. Both saves have zero
doses and zero bounty. All 1,172 selected engine tests passed in
`arrow-grotto-potion-58/verification.json`.

Bendu swam down the west side of the shaft, turned north into the lower
opening, and followed the submerged ramps. The potion expired by the
eastward turn, where he still had 13.08 seconds of breath. He surfaced
on the far side with the same 39.93 health he had before the dive.
`ThievesArrowGrottoTunnelTurn` and `ThievesArrowGrottoSwamExitRamp` record
the turn and the crossing.

Bendu crouched through the grotto's first dry gate and ran around the
Dremora when it blocked the second. In the lair he jumped onto the
staircase to evade two conjurers. Aren's pickpocketed Strange Key opened
both lair gates and the exit to the tower. The tower arrival save
records all three locks open, zero bounty, and Fathis, the Dremora, and
both conjurers alive.

Bendu climbed the tower and took the Key-Shaped Arrowhead and Aren's
Tower Key from Fathis's chest. Scamps spotted him in the upper tower.
After one fatal escape attempt, he resumed from the chest save and
killed two Scamps to clear the stairs. The Tower Key opened the lower
exit to Tamriel. `ThievesArrowEscapedArenTower` records Fathis alive,
both stolen quest items, and zero bounty.

The Gray Fox took the arrowhead at Malintus Ancrus's house in Chorrol,
paid 500 gold, and promoted Bendu to Master Thief. Bendu left through
the front door, advancing the quest from stage 40 to 50.
`ThievesArrowBrumaForFence` records the completed turn-in and 743
fenced gold. Ongar paid a total of 18 gold for the ring, necklace,
and shield from Fathis's room, increasing the ledger to 761.

At Nord Winds in Bruma, Bendu pickpocketed Skjorta's key and took the
iron cuirass while crouched. Ongar paid 30 gold for the cuirass and
nine for the axe, scales, two pitchers, and topaz from Fathis's room.
The final sale brought the ledger to 800 and advanced Arrow of
Extrication to stage 100 and Boots of Springheel Jak to stage 1.
`ArrowTurnInFenceEvidence.json` checks the earned saves for the
500-gold payout, the promotion, stolen ownership, stock transfers,
the fencing ledger, and zero bounty.

`ThievesBlindOngarVisit` places Lex in Castle Anvil's Private Quarters
on his Anvil schedule.

## Boots of Springheel Jak and the Imbel burglary

Amusei followed Bendu from the Waterfront landing to the stairs,
initiated the original greeting, and delivered the message at stage 10.
Bendu accepted the Gray Fox's commission in Ganredhel's house in
Cheydinhal. Stage 20 stocked one genealogy in Jakben's desk and one
diary in his coffin.

The outdoor stage-25 handoff ran when Ganredhel left for her morning
visit to Borba's shop (0389AE). The initial exit had left the quest at
stage 20 while she was inside. This quest uses Ganredhel's attached
GameMode script to detect the player's departure.

Bendu entered Imbel's house through the street door, used the southern
stairs, and picked the level-30 study hatch and desk. Taking the Imbel
Genealogy advanced the quest to stage 30. Five attempts on the
level-50 jewelry box used five lockpicks. Bendu left the box unopened.

He descended to the private quarters and pickpocketed the Imbel House
Key from Gemellus Axius. The saved inventories show the key transferred
from Gemellus and the genealogy transferred from the desk, with zero
bounty and twelve lockpicks remaining. Jakben had gone to Umbacano's
garden on his nighttime package. Bendu caught up with him there,
asked about Springheel Jak's tomb, and received the Imbel Family Crypt
Key at stage 35.

The pickpocketed house key opened the basement entrance and the inner
basement door. The crypt key opened the last door to the catacombs
(091C20). `BootsImbelEntryEvidence.json` checks the six earned saves
through stage 35, the original placement of the books, the key and
genealogy transfers, and the unchanged 800-gold ledger and zero bounty.

Bendu crouched through the catacombs and picked both level-40 doors.
The vampire at the second door spotted him. He kept moving and opened
Springheel Jak's coffin (09DB18), which advanced the quest to stage 37
and moved Jakben into the catacombs. Bendu took the diary.

In the isolated original game, reading the diary from inventory kept
stage 37. Reading the dropped diary advanced to stage 40 and revealed
Jakben's identity. The observations are in
`boots-diary-original-16/original-diary-after-read.png` and
`original-diary-world-stage.png`. The previous fork build dropped the
diary as a legacy book. Reading that copy left stage 37 because the
legacy reference did not run the diary's OnActivate script.

The native transfer now admits stateless book scripts with OnActivate
and preserves their identity when the book is dropped or picked up.
The rebuilt game dropped the diary from the earned inventory, saved the
native book and its script, and reopened that save in a separate
process. Activating the dropped copy advanced to stage 40 and added the
Gray Fox topic. Taking it returned a single diary to the inventory
with its script instance and removed the loose world body.
`BootsNativeDiaryReplayEvidence.json` checks both outcomes and zero
bounty. All 1,172 selected engine tests passed in
`boots-diary-native-drop-60/verification.json`.

Jakben engaged Bendu before a crouched activation could open his
pockets. The skeleton killed the Vampire Matriarch, and Jakben killed
the skeleton. Bendu killed only Jakben with one bow shot and took only
the boots, advancing to stage 45. Equipping them occupied the feet slot
and left displayed Acrobatics at 38 despite the authored Fortify
Acrobatics enchantment (0055AD). The saved checkpoints are
`ThievesBootsRecoveredFromJakben` and `ThievesBootsEquippedInCrypt`.

Bendu retraced the crypt and basement route to the street, then returned
to Ganredhel's house in Cheydinhal. The Gray Fox's response (01CF37) took
the boots, paid 500 gold, awarded two Infamy, and set stage 50. Bendu
left the house and waited outside for two hours. Ganredhel left for
Newlands Lodge (0389AD), and her script set stage 55, advanced Independent
Thievery to stage 110, and started The Ultimate Heist at stage 0. The
earned saves show rank 6, 800 fenced gold and zero bounty throughout.

## The final fencing threshold

Bendu opened the western display at Red Diamond Jewelry with the
pickpocketed key. He took the Jade Ruby Ring, Silver Necklace, and two
Brass Topaz Rings while crouched. Five unsuccessful Auto Attempts left
the level-90 cabinet locked. At Rindir's Staffs, Bendu picked the front
door and crouched around the counters to take three Lesser Staffs of
Telekinesis and a Staff of Light.

Ongar bought the eight items at Olav's Tap and Tack for 212 gold. The
fenced total rose from 800 to 1,012 with zero bounty. The Boots quest
closed at stage 100, Independent Thievery advanced to 115, and The
Ultimate Heist reached stage 1. `HeistFinalFencingEvidence.json` checks
the payouts, ledger, and transfer to Ongar's stock across the earned
saves.

## Boots of Springheel Jak enchantment

In the isolated original game, equipping the boots raised current
Acrobatics from 5 to 55 while base Acrobatics stayed at 5. Unequipping
returned the current value to 5. The winning apparel enchantment
(0055AD) grants Fortify Acrobatics 50. The original observations are in
`boots-diary-original-16/original-boots-equipped-verified.png` and
`original-boots-unequipped.png`.

The fork now derives the player's constant Fortify Skill effects from
equipped apparel. The same contribution applies to native current-value
queries and the skill projection used by movement and the character
sheet. Equipped inventory supplies the contribution on each reload.

The rebuilt candidate loaded the older crypt save at 88 Acrobatics,
returned to 38 when Bendu took off the boots, and restored 88 when he
put them back on. A fresh process loaded the new save at 88. The saved
base was 38 throughout and the native modifier ledger was unchanged.
`BootsFortifyApparelReplayEvidence.json` checks all five saves. The
candidate SHA-256 begins `b9547ab1fc5c`. The engine build and all 1,172
selected tests passed in `boots-apparel-fortify-64/verification.json`.

## The Ultimate Heist commission

Bendu bought fifteen lockpicks from Ongar. Amusei followed him to the
Waterfront and opened the heist briefing with his original response
(01FB61). Bendu met the Gray Fox at Othrelos's house and went through
the briefing. At stage 30 he had one written plan (022DB4), one Arrow
of Extrication (022DB5), one Imperial Sewer Key (027477), and the boots.
Independent Thievery advanced to 120.

Bendu reopened that earned save in the rebuilt game, read the written
plan from inventory, and equipped the boots. The saved skill projection
shows 38 base Acrobatics and a 50-point bonus. He entered the Elder
Council Chambers by the front door with 20 lockpicks, 1,012 fenced gold,
and zero bounty. The lower stage-15 exit result ran once and deactivated
the Gray Fox while the current stage remained 30.

Bendu crouched around the Council Chambers and down to the basement.
He passed the guard, activated the Glass of Time (129BEA), and waited
for its effect to finish. The journal advanced to stage 40 and the
Strange Door (09EA63) was enabled and unlocked in the saved state.
`HeistGlassOfTimeEvidence.json` verifies the door, the sewer key and
arrow, and zero bounty. The Glass's separate OnLoad script logged an
unsupported `SetRigidBodyMass` for its props. Its activation completed.

## The sewer route to the Old Way

Bendu entered the southeast sewer from the Arboretum, picked its upper
grate, and turned the wheel that opened the lower one. In the Bloodworks
he turned the upper wheel to open two linked grates and slipped around
the figure blocking the passage. A vampire killed him during his first
attempt to reach the Slough Gate wheel. He reopened his earned Bloodworks
save, took the upper passage to the wheel, and passed both Slough Gates
after they opened. He escaped the sewers without killing a pursuer.

The Imperial Sewer Key opened the final Bloodworks gate (09EA55). Bendu
used the palace manhole (09E6D5) and advanced to stage 50. He stayed
crouched through the palace sewers and activated the Strange Door
(09EA63), reaching the Old Way at stage 55. `HeistOldWayEntryEvidence.json`
checks both linked wheel sequences, the two transitions, and seven earned
saves. Bendu still had the sewer key, the Arrow of Extrication, 20
lockpicks, 1,012 fenced gold, and zero bounty at the Old Way entrance.

## The Old Way annexes

Bendu edged past the swinging-mace plate, then used his bow on two
skeletons that blocked narrow passages. He entered the upper annex
through 00CB30, picked its level-20 lock (00C8DC), and crossed the
short connecting room to the lower annex. He evaded the creatures
there and entered the Lost Catacombs through the wooden door (00C8DE).

`HeistLostCatacombsEntryEvidence.json` checks the four earned saves and
door transitions. The heist remains at stage 55. Bendu has the boots,
the Arrow of Extrication, 20 iron arrows, 20 lockpicks, and zero bounty.

## The Lost Catacombs balcony jump

Bendu slipped around the first skeleton, drew a second one out of the
ramp, and ran from the pursuers through the connecting tunnels. He
reached the broken stair with 90 Acrobatics from the boots. The original
game cleared its lip in one forward jump at 90 Acrobatics and 85 carried
weight. Bendu carried 85.2. A direct forward jump in the fork stalled
below the lip because the movement code scaled the vertical launch by
the same factor as the horizontal impulse.

An Oblivion player's forward jump now keeps its vertical launch velocity.
Two fresh processes used the same earned save and keyboard input. The
baseline peaked at Z −1,583 and landed back at the foot of the stair.
The rebuilt game landed on the upper stair at Y 7,759, Z −1,421 in one
jump. `HeistForwardJumpEvidence.json` records both runs and the original
comparison. The runtime build and all 1,172 selected engine tests passed
in `heist-forward-jump-67/verification.json`. The game executable SHA-256
begins `48a8938c80d6`.

Bendu crossed the balcony to the push block (09EA68), which opened the
iron gate (09EA67). He dropped to the lower floor, ran from the pursuing
skeletons, and used the stone door (09EA66) into the Hall of Epochs.
`HeistCatacombsGateEvidence.json` checks the switch, transition, and
three earned saves. Stage 55, the boots, the special arrow, 20 iron
arrows, and zero bounty carried through. The Catacombs added no kills.

## The Hall of Epochs keyhole

Bendu examined the pillar, picked the level-50 gallery gate on the
fourth attempt, and used its block to open the secret wall. The annex
block opened both gates to the firing platform. Returning through the
secret wall, he stepped on the plate and reached stage 72.

An iron practice arrow found the keyhole (06BDD3). The Arrow of
Extrication hit the same target and was consumed, but the baseline
game stayed at stage 72. Its bow code dispatched hit scripts only for
actors. It also deferred the heist script's ammunition quest flag.

The rebuilt game dispatches ammunition hit events to scripted scenery
after resolving the projectile, and applies the quest flag to
ammunition weight and inventory handling. It loaded the same earned
save and repeated the shot. The scripted target played the pillar's
opening animation, disabled itself, and advanced the heist to stage 73.
The pressure-plate script cleared the arrow's quest flag as authored.
`HeistKeyholeEvidence.json` checks seven earned saves and the recorded
impacts. Bendu opened the pillar again from the firing-plate save and
kept that stage-73 checkpoint with zero bounty.
The runtime build and all 1,172 selected engine tests passed in
`heist-arrow-68/verification.json`. The game executable SHA-256 begins
`fd8805188030`.

## The Imperial Guard Quarters

Bendu ran past the awakened guardians, crouched through the opened
pillar, and entered the Guard Quarters from the Old Way. He lifted the
Imperial Palace Key (115E05) from a sleeping guard (0666EE) and took the
outer passage to the library stairs. The key unlocked the library door
(0B9888), preserving all 17 lockpicks. `HeistPalaceKeyEvidence.json`
checks the transfer and the four earned saves.

This door preserves stage 73. Stage 75 is scripted on a separate door
in the Guard Quarters, and the hearth back to the Old Way was already
locked. The key theft produced no bounty or recorded crime incident.
Near the library door, the heist script tried to assess the trespass
bounty and hit an unsupported `GetGameSetting` command. The entrance
save preserves that pending penalty for replay.

The original command (1100 hex, handler 00513FC0) returns the setting's
integer or float as a number. The rebuilt game reads the winning native
setting and applied the 500-gold trespass bounty from iCrimeGoldAttackMin
(0C4A27) exactly once after reopening the entrance save.
`HeistTrespassEvidence.json` verifies that the pending flag advanced and
the bounty stayed at 500 in a second save. The runtime build and all
1,172 selected engine tests passed in `heist-gamesetting-69/verification.json`.
The executable SHA-256 begins `0fa8d19f564d`.

## The library switch and reading chair

Bendu circled the outer library, reached the lower room, and activated
the switch (06452E). It opened the linked inner door (188F0E) and advanced
the heist to stage 80. He went around the outer ring to the open door
and crouched to the reading chair (1778BC).

In the baseline, the chair seated Bendu while the heist stayed at stage
80. Furniture activation bypassed the shared native script dispatch.
The rebuilt game ran the chair's OnActivate script, seated Bendu, and
advanced the heist to stage 85. Bendu waited without speaking to the
priests. The priest finished his delivery package, and stage 87 enabled
the Elder Scroll on the table. `HeistReadingChairEvidence.json` checks
six earned saves. The runtime build and all 1,172 selected engine tests
passed in `heist-reading-chair-70/verification.json`. The game executable
SHA-256 begins `1fe2281f9265`.

## Taking the Elder Scroll

Taking the scroll from the reader put it in Bendu's inventory, but left
the script and its locals on the empty world reference. The heist stayed
at stage 87. Placed books with an OnAdd handler can now transfer their
existing script instance through the same pickup transaction as other
scripted inventory items.

The rebuilt game loaded the earned delivery save. Bendu took the scroll
while seated, and its OnAdd ran once under the inventory item's identity.
The heist advanced to stage 100. `HeistElderScrollPickupEvidence.json`
checks the world copy, item and script ownership, and journal in all
three saves. The replay executable SHA-256 begins `c9a0f8239755`.
The runtime build and all 1,172 selected engine tests passed in
`heist-scroll-pickup-71/verification.json`.

## The library alarm

Bendu climbed the library spiral without attacking the priests. Near the
top he entered the Scroll script's 128-unit trigger range, but the monks'
Aggression stayed at 10. The engine ran frames for placed scripts and
quests while leaving the Scroll's carried instance idle.

Player-owned native script instances now receive frame events under
their inventory identities. On reopening the earned save by the marker,
the Scroll set its alarm flag and raised the monks' Aggression to 100.
`HeistLibraryAlarmEvidence.json` checks the approach, baseline crossing,
and corrected reload. The runtime build and all 1,172 selected engine
tests passed in `heist-library-alarm-72/verification.json`. The executable
SHA-256 begins `5fe0b59d1c31`.

## Ocato's chambers

Bendu picked the lock at the top of the library spiral and the lock
between the private quarters and Ocato's chambers. He opened the
level-20 office lock and crouched through the northern passage. The
level-70 door (0B98D6) spent six picks without a chance of opening in the
baseline. Its lock record supplies no key.

The original Auto Attempt handler at 005B0260 calls the odds routine at
00548A60 with Security and the number of unset tumblers. The rebuilt
game uses those odds and the winning game settings. The original
difficulty thresholds give this lock four tumblers. From an earlier
earned save with 13 picks, Bendu opened the door on the first attempt
with a 5.9% chance. `HeistOcatoLockEvidence.json` checks both door
states, the saved odds, the pick counts, and the unchanged trespass
bounty. All 19 selected component tests passed in
`heist-lockpick-components-76/verification.json`. The replay executable
SHA-256 begins `94cbe1c09379`.

## The fireplace chute

Bendu activated Ocato's grate (0D3ACC) while wearing the Boots of
Springheel Jak. The baseline reached stage 102 and put him at sewer
floor height immediately, bypassing the standing platform and the
Boots' trigger. The installed grate's destination is at Z 2057.

Native interior arrival now checks only for nearby ground. On replay,
Bendu reached the platform, fell after its script disabled it, and
passed the Boots' trigger with 1,376 units of accumulated fall.
ResetFallDamageTimer cleared that accumulator during the fall and the
script consumed the Boots. The command uses the same fall accumulator
the original executable clears at handler 0050CFB0. Bendu landed at
44.14 health, with the Scroll and the 500-gold bounty. Those values,
stage 102, the consumed Boots, and the disabled platform survived a
fresh process reload without firing the reset again.
`HeistChuteEvidence.json` records the saved state and trigger evidence.
The replay executable SHA-256 begins `46effd400c5f`.

All 2,434 engine tests and 644 Python tests passed after the chute commit
in `heist-chute-integration-78/verification.json`.

## Escaping the sewers

Bendu crouched past the Old Way skeleton, returned through the palace
sewers, and used the ladder back to the Bloodworks (09EA5B). The earlier
return attempt died at the ladder. The replay used the ladder from close
range and jumped through the flooded passage. Bendu used Star of the West
and Flare when a mud crab and a bandit pinned him at the Bloodworks grate,
then jumped clear and healed. This added no crime incident.

He crouched through part of the lower corridor, climbed to the South East
Tunnel door (0674B6), and took the western branch to the surface gate
(0C50A5). He surfaced with 46.9 health and carried the Scroll to Othrelos's
house. `HeistSewerEscapeEvidence.json` checks five earned checkpoints,
stage 102, the Scroll, 1,012 fenced gold, and the unchanged 500-gold
bounty throughout the escape.

## The guildmaster handoff

The Gray Fox took the Elder Scroll at Othrelos's house. Bendu asked what
happened next and received the Stranger's Ring at stage 110. Leaving
Othrelos's house advanced the Fox's move to Anvil. Bendu waited nine
in-game hours for the Countess's audience, offered her the ring, and
watched her recognize Corvus. The NPC conversation reached stage 135.
Bendu asked what had changed. The reply advanced stage 140, returned
control, and awarded the Gray Cowl and Guildmaster's Key. Bendu reached
guild rank 7 and gained 10 Infamy.

Leaving Anvil Castle advanced stages 145 and 150 and enabled the Guild
Hall entrance. Bendu went back to the Waterfront and used that door
(062520). The teleport brought him into Dareloth's basement, reached
stage 160, and stopped the quest. The new rank, both rewards, 1,012
fenced gold, 500 bounty, completed Independent Thievery journal, and
stopped heist quest survived a fresh process reload.
`ThievesGuildmasterHallEvidence.json` checks five earned saves from
the Scroll turn-in through that reload. The replay executable SHA-256
begins `29f419888ef8`.

**Completed course save** — `ThievesGuildmasterHall.omwsave` in
`build/bruma-integration/replay/thieves-heist-river-exit-114/user/saves/Bendu_Olo`.
The fresh process save is `ThievesGuildmasterHallColdReload.omwsave` in
`build/bruma-integration/replay/thieves-guildmaster-hall-cold-115/user/saves/Bendu_Olo`.

## Guildmaster's rewards

From the fresh Guild Hall save, Bendu went upstairs and opened the
Guildmaster's Quarters (04BF4A) with the earned key. The quarters save
extends `ThievesGuildmasterHallEvidence.json`.

Equipping the Gray Cowl in the baseline stopped its script (03A82B) at
SetPCFame. Bendu kept his own Infamy of 29 while the Cowl was equipped.
The original Fame setter at 0050CA10 assigns the absolute value. Its
Infamy setter at 0050CB20 uses the shared delta update, including the
bounty accumulator reset. The engine now runs both commands and delivers
OnUnequip to the same script instance that held the two identities.

Bendu equipped the Cowl through the inventory, saved at Infamy 100, and
reopened that save in a fresh process. Removing the Cowl returned his
Infamy to 29. In a separate branch, Bendu paid Armand 250 gold to clear
his 500-gold personal bounty. Equipping and removing the Cowl changed
his bounty from zero to 500 and back to zero. The audit also checks rank
7, the Guildmaster's Key, the 1,012-gold fencing total, and the stopped
stage-160 quest in the reward saves. See `ThievesGrayCowlEvidence.json`.
The replay executable SHA-256 begins `dc40a73e6b36`.

Final integration passed 2,434 engine, 3,360 component, and 644 Python
tests. The revision and binary evidence is in
`build/oblivion-compat/thieves-guild/heist-final-integration-119/verification.json`.
Both entry orders are verified for Lex's investigation.

## Guild expulsion and readmission

The baseline stopped the active TGCastOut script (01E860) at
GetPCFactionAttack. A successful unnoticed pickpocket and an owned-item
pickup in Armand's house left TGExpelled at stage 0. With the updated
engine, a detected pickpocket attempt on Armand marked both the Thieves
Guild and the Waterfront Residents. The installed script then expelled
Bendu and recorded the theft at stage 10. In a separate run from the
same checkpoint, one nonlethal attack on Armand recorded assault at
stage 20. A separate Waterfront replay landed a lethal blow on Carwen
after removing the Gray Cowl. By that point the Cowl had cleared the
prior nonlethal offense flags. The kill recorded stage 30, and the
installed script consumed the murder flag into its count for the fine.

From a fresh launch of the stage-10 save, Armand offered the readmission
topic and quoted 200 gold. Bendu paid through dialogue. The stage-40
result removed 200 gold and cleared both factions' offense and expulsion
flags. A second fresh launch restored Armand's guild topics. When Bendu
wore the Gray Cowl and attacked Armand, TGCastOut cleared the assault
flags and left Bendu's readmission in place. He kept his Guildmaster
rank, 1,012 fenced gold, and completed stage-160 heist. The guild fine left his public bounty
unchanged. In the other runs Armand charged 500 for assault and
1,000 for murder. Both paid saves reached stage 40 with expulsion
cleared and their prior public bounty intact.

The original executable (SHA-256 begins `a8f313845c15`) intersects the
victim's factions with the player's effective membership at 00467F80.
Its incident producers update faction offense bits separately from the
public bounty. In a controlled original-game probe, setting the theft
flag led the installed quest to stage 10. Membership was false and the
effective rank was -1. Paying Armand reduced gold from 500 to 300,
advanced to stage 40, and restored rank 1 and membership. See the
`guild-expulsion-original-130` captures and original instruction excerpts
under `build/oblivion-compat/thieves-guild`.

Save schema 123 persists the mutable flags for each faction, including an
explicit clear. Older saves preserve their authored flags and held rank.
See `ThievesGuildExpulsionEvidence-final.json` for the playable saves.
The faction replay executable SHA-256 begins `2232ed275231`. A fresh
launch on the final executable (`74a03d5cc556`) reloaded the theft
penalty and repeated the 200-gold readmission through Armand.

The final executable also recovered Lex's occupied-entry save. The
cupboard verifier confirmed stage 75, the confiscated bust, restored
privacy, and cleared controls. See `ThievesElvenPlayerFirstFinalCheck.log`.

The integration runs passed 2,435 engine, 3,361 component, and 645 Python
tests. Both reports record the same tested source fingerprint, beginning
`20ee4808f864`. See `guild-expulsion-engine-137/verification.json` and
`guild-expulsion-component-python-137/verification.json`.
