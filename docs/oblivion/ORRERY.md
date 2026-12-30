# Repairing the Orrery

Normal difficulty. Same [controls, profile and evidence
root](HORSE-ARMOR.md) as Horse Armor. Isolated load
Oblivion.esm then DLCOrrery.esp b1533ce31acd with
DLCOrrery.bsa. Observers and the usual stock archives.
Runtime cab8ec3b561e. Save IDs below are local SHA-256
prefixes. Reuse the [prior combined run](M19-UI-EVIDENCE.md#guard-dialogue-quest-markers-and-saves)
for the independent opening and dialogue check.

## Bothiel's note

C1 from b234/Rested. Level 5, MQ01 at least 88, out of combat.
At 09:37:33 c014 added 11b9fd, set 11b9fb to 10 and
revealed Camp Ales. At 09:37:36 all five carriers had
run through Enable and PosWorld. Read and scrolled
the note in Books. See `notice.png`, `bothiel.png`,
`footer.png` and `signed.png`. Letter 78ea7032972d.
Independent [combined opening](HORSE-ARMOR.md#adding-the-full-set)
from the same seed in c010/Bundle. `dlc/orr.py` reports
matching variables, inventory, marker, doors and
positions (rounded units) in `c014/stage.log` and
`c010/orr.log`. Installed names and local IDs:

| Camp | Carrier | Cargo |
| --- | --- | --- |
| Ales | 129c3e | Undelivered Letter 11c3d2 and cog 11bee8 |
| Brotch | 129c40 | Cog 11bee9 |
| Dagny's | 129c41 | Coherer 11bee5 |
| Bodean | 129c42 | Cylinder 11bee7 |
| Varus | 129c43 | Tube 11bee6 |

Left through 0379af. Plaza db981497d9cd. Camp Ales
visible, unavailable for travel (`campmap.png`,
`chosen.png`). The winning plugin resets FNAM from
02 to 00 on 0175f3, 0175e1, 0175f5 and 0175f9.
0175e3 already has 00. ShowMap here only supplies
visibility. No travel bypass. Both c014 saves matched
live. Fresh c015/Course 6a3d88c6ddae retained the
stage, note, marker, all five carriers with their
cargo and the doors (`start.log`). C1 passed. A
single combined recovery will check play beyond entry.

## Dagny's Camp

C2 from c014/Plaza on cab8ec3b561e. Fast travel to
Miscarcand then north on foot. c015/Ruin 01c44dc858a7,
South a9433028d543. Two enemies, death on the slope.
First four Flares hit the hillside. c016/Slope
820af631afea. Driver terminated with signal 15 in
combat. Retained saves passed live comparison.

c017 from Slope. Approached over the crest, six Flare
hits and six melee hits. 129c41 killed by the player
at 10:01:35. Took 11bee5 and the gauntlets. See
`pockets3.png`, `coherer.png`, `part.log`, `later.log`.
Stage 10. Coherer f74bcae82db3 and Carry 079cd8ac3302
both matched live. Death to 18ba09 north of the camp.
c018 from Carry. Held 70dcbdadb265 retained the loot,
death and marker (`held.log`). Killed 18ba09 at
10:07:31. Waited one hour at the camp.

All three saves still had zero in slot three of
11b9fb. 11bee5 has only a GameMode entry (11e641)
to set this flag. Each of 11e63f–11e643 sets one
flag. Stage 30 requires all five. Loot had no OnAdd
or OnDrop to allocate a script identity. The frame
loop used to skip the item indefinitely, including
after loading. Keep c017/Carry as the reproducer.

Separate D6 issue in this post-crisis save. On the
approach, 084b06 OnLoad reported OBSV100 for
ForceCloseOblivionGate in both c016 and c017. It
did not prevent the pickup.

c018/Clear cd5d19e12e7d north to Brotch Camp via
Highlands adbaece4cab5. All four c018 saves matched
live. Ridge ebcda6d55877 still has no script owner
for 11bee5 and flag zero. Fresh load of Ridge on
b8830f89b11b, c021/Started 24d7ea5ef73e, gave the
Coherer a single inventory identity 47 (hex) and
script 11e641. Flag one, still one item. Compare
`c018/before.log` and `c021/begun.log`.

The player inventory pass now binds unowned
singletons of type MISC with GameMode or MenuMode
entry points. It retains each item's locals and
dispatches by identity after traversal. No pickup
replay. Does not split or invent locals for stacks.

Exclude c019 and c020. During incremental development
the stale codec object in 4e271dc91a79 omitted the new
map despite the version bump. Independent save reading
caught this in c019.review. Recompiled, relinked and
replayed from the unchanged v136 c018/Ridge.

## Brotch Camp

C2 on b8830f89b11b from c018/Ridge after the
frame-script fix eac2eca361. Six Flares, ten claymore
hits. Player killed 129c40 at 10:24:06. Took just
the cog 11bee9. See `c021/pockets2.png`, `cog.png`
and `picked.log`. Slot two became one. Separate
owner 48 (hex) for 11e640. Both c021 saves matched
live. Fresh load from c021/Cog 19bca96155a2 to
c022/Held eacf9003e408. `kept.log` retained both
deaths, markers, flags, items, owners and remaining
cargo. Stage 10 as expected before the letter.
Two of five parts. Next west to Camp Ales.

## Camp Ales

C2 west on foot from c021/Cog. c022/East
6745a4c4bf12 before combat. On the slope the first
swings missed. Closed the distance and aimed higher.
Nine Flare impacts, five melee hits. Player killed
129c3e at 10:42:15 with 54.8 health left. Took
11c3d2 and 11bee8 (`pockets1.png`, `letter.png`).
Journal 20 (`map-note.png`). All six c022 saves matched
live on b8830f89b11b. Fresh load of Ales bbad19d65794
on e8475bf7a81d, c023/Retained 75c119413c94.

Compare `c022/third.log` and `c023/kept.log`. Three
distinct items and flags. New owner 49 hex runs 11e63f.
All three carriers dead. 0175e1, 0175f3, 0175f9 discovered.
0175e3 and 0175f5 visible. Eight hours of waiting restored
full health. Next west to Varus, then south to Bodean.

## Varus Camp

C2 from c022/Ales. Walked west. c023/Road 915f65010176,
Bend 8342f264b709, Varus d3d254c5d27a, Tube cb75e12a8fb0.
All six manual saves matched live. Stage 20 with four
flags in `c027/trial.log`. Keep as a regression case.
GameMode 05a018 failed on the way in at 10:55:02 with
OBSV999. The second PlaceAtMe call from 097c88 had
published dynamic actor 4b (hex) but left inventory
initialization pending. The script tried again. Nine
actors instead of eight. Separate OnLoad failure on
05a016 for ForceCloseOblivionGate remains D6. This
post-crisis encounter itself is suspect. In c026,
097ca8 moved to 100 then 90 at 11:03:15, then 55
at 11:04:19. Captain 05466e and gate 05403e share
enable parent 097c88. Direct Disable on the captain
does not override that link. See `dlc/gate.log` and
`dlc/visitor.log`. The placement fix covers publication
once the script runs, leaving eligibility open.

971aab1c34 appends to the live reference list and looks
up the published actor again after lazy construction.
Binary search on the unsorted tail could miss an actor.
`placed-reference-01/engine.log` passed 49 tests.
Runtime 4454cb23c834. c026 from Bend on the same route,
Varus 8198f8078f70. Eight successful placements without
a pending one. Compare `spawns.log` in c023, c026, c029.

Approached south of the tents. Five Flare hits, one miss
and eight melee hits. Killed 129c43 at 11:06:23, took
11bee6 (`pockets5.png`, `tube.png`). Both manual saves
matched live. Tube d17cca5ea817 to fresh c029/Retained
f51ca18f156f. Stage 20. Four flags and items, four dead
carriers, 0175e3 discovered. Owner 52 hex runs 11e643.
Compare `part4.log` in c026 and c029. Next south for
the Cylinder.

## Bodean Camp

C2 c029. Left Varus via the south side. Used the slope
south of the rocks after two waypoint timeouts near
(-177500,21900). West 362b0c3a408b, South a93f86665f9a,
Crest 1ceebbd28654. Five Flare hits, one miss and nine
melee hits. Killed 129c42 at 11:17:24 with 84 health
remaining. Took the Cylinder 11bee7. See `pockets4.png`,
`cylinder.png` and `stage30.png`. Stage 30 at 11:17:45.
All five manual saves matched live.

Five a146b1641733 to fresh c031/Set 34a841bb4d8a.
`five.log` in each. Owner 53 hex runs 11e642.
Five cargo items, five flags, five dead carriers, five
discovered markers, letter and note. Still 1,271 gold
and original doors. Recovery passed. Continue at the
Arch-Mage's Lobby for payment and the repair.

## Repair and activation

C2 c031, runtime 4454cb23c834. From Set, travelled to the
Arcane University (+25.95 h) and walked the university path
to 003884. TurnIn 22baa41c44cb at level five, day 79,
stage 30. Bothiel 034eba selected 11e155 at 11:21:03.
The greeting played, removed five different parts, retired
their owners and paid 500 through 123015. Paid bfa936e42f4f
at 40 with 1,771 gold, the letter, note and day check 79.
See `bothiel.png`, `paid.png` and `handover.log`.

Fresh c033, runtime 0defcf5692a4. Account c0eb36830ed2
matched (`paid.log`). Waited five hours through midnight.
Update to 100 at 11:23:21 (`midnight.png`). Original
02c1d1 and 122648 off, replacement pair 11e156 and 11e157
on. Repair 01349d15435a. Used 11e156 from the lobby to
Gallery bc3843e5e018, cell 02c173. See `doors.log`.

Used 129270 at 11:25:09 to reach the lower floor and
took the east stairs (nodes 11, 24–32 and 34 in
`dlc/orrery.log`). Controls 6be07d76b5ac. The final walk
timed out within activation distance. Pressed Space at
121791 at 11:26:06. Completed stage 110, panel and gear
animation, Active ae33d687de2c (`title.png`). The other
script instance 11d292 is below the floor. Quest completion
is a journal flag, distinct from stopping the running script.
All three c031 saves matched live.

## Changing powers

C2 c033. Space again on 121791 at 11:26:40, day 80
phase two. Received Secunda's Will 11dc62 (`power.png`,
Moon bd7035edf1d6). Selected in Greater Powers and cast
with C at 11:27:18. Will f0fab026c099, +20 Willpower
and −20 Intelligence (`release.log`). All seven c033
manual saves matched live. The wrapper exited 143 on quit
after saving, so cold verification follows.

Fresh c036/Lunar 648b5a6f9b9b retained both effects and
40 current magicka. Waited 24 h. Next f09bb5bfa37a,
both modifiers cleared and magicka 80. Day 81, phase
three. Space, Yes on swap. Swap fcdf864ff38d. Exactly
one of eight power overrides true, now 11dc64. Selected
Secunda's Opportunity and cast. Luck 51de42d13bc8,
Luck +20 and Personality −25 (previously −5).

Fresh c038/Retained d00ecd8bb4cc. Same phase, console
refused repeat at 11:33:29. Same 36501164c5e0 kept
the spell and modifiers. Compare both `phase.log` files,
`c036/new.log`, `powers.png` and `c038/same.png`.
All six manual saves across c036 and c038 matched live.
Six other phases and declining the swap remain untested.

## Combined turn-in

C3 c039, full [official order](HORSE-ARMOR.md#adding-the-full-set)
from c031/TurnIn. Cleared the six new notices. Set
19d32f93aada still had the five script owners, five flags
and five parts. Bothiel's voiced 11e155 and stage 40 ran
from DLCOrrery.esp at 11:36:15. Paid 2dbf5d89f802,
same update and 500 gold, all five owners gone, letter
and note retained. Compare `before.log`, `after.log` and
`paid.png` with c031. The observer could not locate a
disabled replacement or the old door in another cell.
The saves show the expected state of all four doors.

Fresh c041/Account 7f7908722cbf. Same balance, items
and day check. Five hours later the update fired at
11:38:38. Repair 2dfead391a34, 100, both door pairs
switched as in c033. Entered via 11e156 again. Gallery
50276429d324. See `compare.log`, `update.png` and
`doors.log`. All five manual saves across both matched live.

## Review

C4 covers the single playable quest, all six installed
stages, all five recoveries, activation and a power
change. The full load matched payment and repair. No
remaining blocker observed on this route. Unexercised
cases include the two pre-turn-in greetings 11e154 and
11e158, different reward bands, six powers, declining a
swap and post-repair power use on the full load. Keep
`c031/TurnIn` and `c036/Next`. The nearby gate issue
remains separate under D6.
