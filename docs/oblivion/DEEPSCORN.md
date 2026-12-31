# Deepscorn Hollow

[Campaign controls and local evidence root](HORSE-ARMOR.md).
The [Listener save](FROSTCRAG.md) Repeat 7e0cf651b400
supplied 4,019 earned gold. New play at normal
difficulty. Oblivion.esm followed by DLCVileLair.esp
fa174924ff2b and the usual observers. Base archives
plus DLCVileLair.bsa. SHA-256 prefixes and live
comparisons in the per-run `.review` files.

## Inheritance

C1 c062 on 3c18c21619fb. Out of combat beyond
character generation and the starting dungeon, 0041c4
set stage 10 at 12:20:44. Selected the quest. Deed
63af89ed08de, one key 0046ad, one note 00dc0a,
travel marker 001342 with flags 3. Left Cheydinhal
Sanctuary on foot. Selected Deepscorn Hollow on the
map, travelled at 12:22:44 and advanced to 20 at
12:22:52 within 500 units of the marker. Hollow
c3437f6571ae in 00627b, 21.23h. Same items and gold,
Arrived 1, Book and TotalCount zero. Underwater
entrance enabled, surface door 009213 disabled.
See `open.png`, `deed.log`, `south.png`, `confirm.png`,
`hollowNotice.png`, `shore.png`, `arrived.log`.

Cold c063 from Hollow. Swam southwest of 001319 and
dived to the entrance. At 12:25:14 went through into
000ce6. Lair f8ef8705e79b, still 20 with both items
and 90 HP (`surface.png`, `inside.png`, `entry.log`).

## Journal

C2 swam north, approached 005098 within 200 and
reached 30 at 12:25:36. Journal 0bb4097bbed7 shows
0065b0 enabled with owner 003286 before reading.
Activated at 12:26:02. OnActivate 0065ac invoked
the ordinary book reader and advanced to 40. Marker
0ac546 became available. Paged through all ten pages
and took 0046ac at 12:26:24. Read 28e597d2e332.
See `desk.log`, `read.png`, `last.png`, `taken.png`
and `acquired.log`.

Cold c065 on ad2063738628. Carried b275dc3156c4
retained stage, owner, one journal instance 0024 and
no purchases. Took 00166d into 0013c8, climbed ladder
00920a at 12:29:19. Outside 9be5413e299a shows the
other exit 009213 enabled. Used the journal's travel
marker to reach Wawnet Inn at 12:30:36. See
`carried.log`, `ladder.png`, `exit.log` and `stop.png`.

## Rowley

C2. Entered 031386. The c065 launcher exited with
143 after Inn 204ba3954c65. The new process c068 on
the integration relink ede292fca9bd
loaded that save. Return 60d328bee820, 6.69h,
stage 40, same journal instance, 4,019 gold.
Rowley 003288 offered all seven books at 2,993 each.
Confirmed Dark Minion at 12:35:43. Merchant trace
names chest 0065b0 and one 0046b2. OnAdd on new
instance 0025 set the base value to zero. Minion
42758ac7600a after closing barter and dialogue,
1,026 gold, Doonce3 and TotalCount both one.
Boxing marker 000e1d and actor 000e1c enabled.
Prison marker and prisoner still off. See c068
`merchant.log`, `rowley.png`, `stock.png`, `choices.png`,
`offer.png`, `paid.png`, `process.log` and `bought.log`.

Cold c069 from Minion. Hired e79c0e0952e2 kept
both inventory script owners, stock owner 003286,
gold, actor, marker and count. See `again.log`.
Travelled back to the Hollow in 32 hours.

## Combined shop

C3 c071 from the same c065 Inn, [all official
plugins](HORSE-ARMOR.md). Two of the six additional
quest notices needed manual clicks after the driver's
clock check timed out. Continued through the Orrery
and Dunbarrow notices. No duplicate inheritance.
Store 6262611ee951 at 40. Bought the same book
from the same merchant and chest at 12:44:38.
Minion caae94b12054 matches price, remaining gold,
receipt and journal script identities, SetItemValue,
quest flags, count, ownership and enables. See
`combined.log`, `books.png`, `offer.png`, `paid.png`,
`process.log` and `c071.review`. Isolated c069 is
the fresh post-purchase check.

## Dark Minion

C2 continued on c069. Entered via 001319, found
the minion in 000ce6. Servant da7eef3a0d4e before
the order. Selected the murder topic 007973.
INFO 007974 set Slay and ended dialogue. Package
007976 carried 000e1c through 00166d. Compare
Order 1c07beb1ca82 to Leaving eae86ac8a824 in
0013c8. OnPackageEnd at 12:43:50 disabled the
minion, cleared Slay and started KillCheck.
See `options.png`, `order.png`, `staff.log`,
`dispatch.log`, `ai.jsonl` and `process.log`.

**Timing limit.** Away 3a164d7cac98 and Later
30d9edbc60cd in 000ce6 still had zero CurrentDay.
Entered the ladder room 0013c8 to activate the
persistent actor's GameMode block. Absent
0786cd37fe0c in that room shows day 78 at 19.36h.
This course does not establish that time away
from the home counts. F5 should compare the same
order from outside the lair before treating that
as a defect.

Waited twice for 24 hours. Night 51b34993eb32
was still pending. Waited seven more. At 12:47:21
the success message paused the driver. Dismissed
it and saved Returned 5667ab98d566. RandomKill 48,
infamy 27 to 28, actor enabled. Followed his
return to 000ce6. After a three-hour wait,
package 007e62 completed at 12:49:06. Nine
AddItem calls to 01430d. Dawn 83f9316536eb
has nine list entries and Success reset. Opening
the chest resolved the lists to actual items
including an iron warhammer and 50 gold.
Take All left 1,076 gold and an empty chest in
Loot 7b8fd470a575. See `later.log`, `clock.log`,
`success.png`, `finish.log`, `chest.log`, `loot.png`,
`gold.png` and `gold.log`.

Cold c075 from Loot. Wages b2c041bc9a82 retained
the enabled minion, infamy 28, gold and completed
order flags. Reopened the empty chest. See `paid.log`,
`empty.png` and `c075.review`. Success branch passed.
Failure, refusal and a second order remain open.

## Cattle Cell

C2 independent purchase from c065 Inn on the same
relink. One stipend buys one book here. c072 at
12:46:56, same price via 0065b0. Cell 224e696e1ce6,
one 0046b3 with owner 0025 instead of the Minion
receipt, 1,026 gold, Doonce1 and TotalCount one.
Enabled 0015ed and 001410. The minion and training
marker remain disabled. See `offer.png` and
`cattle.log`.

Cold c074 from Cell. Captive 4c0658cf8323, unchanged
(`cold.log`). Retried travel from the world map after
the driver tried the local map. Resumed past the
now absent journal at the desk. Entered 0013c8.
At 12:52:55 the prisoner's sleep package triggered
SetUnconscious. Bars 6665142a5455. First approach
stopped at the closed door. Opened 001406, then
activated 001410. At 12:54:01 script 00a0e9 showed
the expected refusal for a non-vampire. Refused
3efa305cc2c0 retained the purchase, count and
stage 40. See `process.log`, `refusal.png`,
`prison.log` and `c074.review`.

**C4 partial.** A3's one playable quest now has
10, 20, 30 and 40. Two of seven book upgrades
verified on separate branches. No combined
furnishing set. Bedroom, dining, garden, storage,
study and the eighth trigger (Ichor of Sithis)
remain. C2 also owns vampire feeding, cure, altar
and the final armoire and stage 50. Keep c065 Inn
for another purchase and c074 Bars for the cell.

## Full furnishings and stage 50

c133 returned to Rowley at normal difficulty from
`c065/Inn`. Diagnostic funding added 20,000 gold for
the seven receipts and another 2,100 for the Ichor.
The native shop charged 2,993 per receipt and 5,131 for
the Ichor, leaving 37 gold. The seven receipts ran their
original OnAdd scripts and remained separate inventory
instances. After purchasing the Ichor and exiting
dialogue, the original quest counted all eight upgrades,
enabled the armoire (0060b2) and completed stage 50.

`c133/DeepscornSevenReceipts` ec095c86ca77 retains seven
purchases at stage 40, with the Ichor still in stock.
`c133/DeepscornFullyFurnished` a4a5343b2eef and fresh
`c135/DeepscornFullyFurnishedCold` 83756043dd97 retain
all seven receipts and their script owners, one Ichor,
eight enabled furnishings or staff references, the
enabled armoire and an empty upgrade stock list.
See `deepscorn-upgrades-cold.review` and
`c133/DeepscornFullyFurnishedNotice.png`. Physical
access to the armoire, shrine activation and use,
feeding and the Pool of Purification remain separate.

## Surface hatch, armoire and Shrine to Sithis

c142 approached the installed surface hatch 009213 from
the southwest after fast travel to the marsh. From
(116244, −178014, 98), ordinary Space selected the hatch
and reached LairVile02 with 90 health. The exact interior
save is `c142/DeepscornSurfaceHatchInterior` 7c9019980e52.
This route reuses the ladder unlocked earlier from inside.
The initial underwater entrance remains unverified with
ordinary input. An unassisted earlier dive lost the player
to drowning, and the input ray had selected adjacent scenery.

The ordinary ray on crypt door 0021bb selected doorway
scenery 001499 from the tested approach. Keep
`c142/DeepscornBedroomFocusRepro` f5e1fc1980d8. Observer
activation took the original teleport into LairVile03.
The player opened inner door 002148 and armoire 0060b2
with ordinary Space and took the Raiment of the Crimson
Scar 00be65. `c142/DeepscornCrimsonScarOwned` 37374082ea9f
has one raiment, the empty armoire, stage 50 and the Ichor.
Both saves match independent decoding in
`addon-service-part1.review`.

Observer activation of original door 0021bc entered
LairVile04 after two ordinary aim attempts selected its
doorway. The player walked down the ramp and stairs and
used Space on basin 005a87. The original script 00137a
consumed one Ichor, played the basin animation and set
IchorCount to two. Keep `c142/DeepscornShrinePowered`
4cdc10591579 before the blessing. On the earlier runtime,
a second activation displayed the blessing message and
set the day restriction, but logged a deferred Cast.
`c142/DeepscornBlessingDeferred` 47883c8613be has the
restricted day and zero applied blessing effects.

The updated runtime uses the native timed magic path for
scripted activator blessings that combine restoration with
Fortify Skill or Chameleon. 68 focused engine tests passed
in `deepscorn-blessing-01/verification.json`, including
skill and Chameleon application, expiry and save admission.
The relinked OpenMW binary begins 6ac7bb98749d.

In c146, Space on the powered shrine applied the original
tier-2 spell 00a5d6 for 900 seconds, with Fortify Health
15, Endurance 2 and Sneak 5 in one application. The original
script refused a second blessing that day. Saves
`c146/DeepscornBlessingActive` 203c16d9fe9a and fresh
`c147/DeepscornBlessingActiveCold` 4487e7e1121a
matched live state. The same three effects and the daily
restriction survived, and elapsed time advanced from 1.16
to 2.97 seconds. See `deepscorn-blessing-live.review` and
`deepscorn-blessing-cold.review`. The other reputation
bands remain open for separate runtime checks.

## Vampire feeding and the Pool of Purification

c145 began from the raiment save. It supplied the original
Porphyric Hemophilia spell 03db3d diagnostically. The installed
coffin 00217e opened normal Rest. One day of sleep and two
days of ordinary waiting incubated the disease. Another coffin
rest produced the original dream and transformed the player.
`c145/DeepscornVampireReady` c61d518564c7 retains PCVampire
1, Vampirism 25, the three passive vampire abilities and the
Hunter's Sight power. The first rest also gave the earned
level-two advancement.

The original bedroom exit was activated through the observer.
The Cattle Cell gate opened with Space, which then reached
prisoner 001410 from beside the bed. Choosing Yes played
the installed `vampirefeedbedroll_side` group and the hunger
satisfaction message. `c145/DeepscornFedVampire`
2e653a576136 retained one People Fed On, PCVampire 1 and
all three passive vampire abilities.

After feeding, ordinary movement and jumping left the player
at (−1524.93, −2705.86, −1503.50) with 95 health. The fresh
c150 load reproduced the lock. Diagnostic position changes
also failed to restore locomotion in a clear part of the lair.
c151 repeated the feed with a swept placement check and
a two-unit clearance correction. The saved position and
movement failure matched the earlier run. Keep
`c151/DeepscornFeedingPlacementRetest`,
`deepscorn-feed-placement-attempt.patch` and
`deepscorn-feed-placement-01` for F5. That experiment passed
seven focused tests and the runtime failure remained. The
cause of the movement lock is open.

In c150, diagnostic positioning reached the original salt rock
002089. Space opened its inventory and Take All transferred
one Purgeblood Salts 001372. A second diagnostic move reached
the original pool 001407. Ordinary Space and Yes ran its
original 001375 cure, consumed the salts, removed the faction
rank and set PCVampire to −1. Vampirism fell to zero,
the three passive abilities cleared and the People Fed On
count stayed one. The cure persisted in
`c150/DeepscornPurified` 8aa067dc77b2 and fresh
`c153/DeepscornPurifiedCold` 8face99b2b34. A second normal
use of the pool refused the cured, salt-free player.
See `deepscorn-purification.review` for the five exact
save comparisons and the per-run screenshots. The feed and
cure behavior is verified. A continuous ordinary route from
the feeding bed to the pool remains blocked on this branch.
