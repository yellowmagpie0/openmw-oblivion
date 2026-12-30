# Spell Tomes

[Normal-difficulty controls and evidence](HORSE-ARMOR.md)
in `/mnt/work/openmw/b-01b1e0a2d8`. Runtime 3c18c21619fb.
Start with the earned level 5 `b232/Outside` 888ab1316819
at Arkved's Tower. No supplied items or spells.
Oblivion.esm followed by DLCSpellTomes.esp 3146d1f39366
and the usual observers for isolated play.

## Encounter

C1 c047. Waited eight hours in Tamriel 005f42 from
Tower 9c9cf87b2efe at 1.76h. See `ai.jsonl` for the route
from the conjurer's placement near 110870,13229,589 to
the player. 0045d6 uses package 0045d5 for a distant
player outside in Tamriel. At Day 5a88f61bd998 it had
switched to the master package 00563b. Both positions round
to 100197,51646,6358 immediately after waiting. F5 should
check overlap at the end of simulated travel.

The conjurer attacked. After the fight at 11:50:39,
Fallen 1c0ce6b86685 showed one book on the corpse.
Took Minor Respite from the Books tab. Found 9f255c981dae
showed it on the player alone. See `approach.log`,
`dead.log`, `take.log`, `loot.png`, `tome.png`, `transfer.png`.
NPC 0040ee carries LVLI 0040ed with 0011db at this
level, then Restoration 002856 and BOOK 00231d.
See the installed lists, `dlc/tome-route.log` and
`official/tomes.tsv` in the A3 report.

## Learning

C1 fresh c050 Carried e79dad624848. One book, no script
owner yet, no added spell. C2 selected the book in
inventory at 11:53:10. Declining gave Declined ab3870f927b9,
script 001d3d on inventory instance 0047, locals −1 and 0.
No added spell. Reopened and accepted at 11:54:01.
Learned 35275671dc79, same book and instance, locals −1
and 1, master spell 027443 added. See `carried.log`,
`no.log`, `learn.log`, `question.png`, `retry.png`, `school.png`.
Cast 03c2548c13bf predates release. The standing cast at
11:55:25 applied one effect and spent eight magicka (72 left).
See `process.log` and `effect.png`.

Cold c053 from Learned. Memory f6a55e6a09b1 and
Read 156e1a1f0b88 bracket reopening at 11:57:01.
Same instance and spell, OnEquip without a second
prompt or AddSpell. See `memory.log`, `repeat.png`,
`reopen.log`.

## Combined run

C3 [all eleven files](HORSE-ARMOR.md#adding-the-full-set)
from the same Outside. After the opening notices, c054
Tower f182836b42f4. Cold c056 repeated the eight-hour
wait. Same attacker and overlap. Took Burning Touch
instead, via Destruction 002854. Fallen a00ba10270ce
and Found a653106738c0 show the transfer of a single
0022d9 at 12:03–12:04. See `c056/take.log` and
`c056/transfer.png`. Both processes ended with status
143 during later saves. Exclude c054 Day and c056
Learned, neither has a committed save event.

Cold c057 from Found. Same prompt mechanism at 12:06:34,
accepted at 12:06:36. Learned 26b69b66c78a with one
book, script 001cec instance 0047, locals −1 and 1,
master spell 04c91e. See `c057/yes.png` and `learn.log`.

Cold c059. Memory d2e62d550090, reopen 12:08:19,
Read 42fabd1708d6. Same item, owner, locals and spell.
No second prompt or grant. See `repeat.png` and
`repeat.log`. As in isolation, one tome transferred,
one grant and one reread after restart. Different random
draws, no claim that the exact same book was tested with
both load orders. Named saves above were checked with
`verified_states` against committed runtime snapshots.
See c047, c050, c053, c054, c055 (includes c056), c057
and c059 `.review` files beside the run directories.

## Review

C4. No QUST. Two of 286 BOOK revisions obtained through
one NPC and two school lists. The previous
[duplicate checks](M19-UI-EVIDENCE.md#spell-tomes-spell-icons-and-the-northern-patrol)
used supplied items. A second independently rolled copy
of the same book, random dungeon loot, other lists
(47 LVLI revisions total) and higher tiers remain open.

A different full-load approach stalled. After leaving a
shop and travelling to Chestnut Handy Stables, c045
Tamriel e25c94283509 and Road 1dabf5c5bb37 one hour
later. See `c045/ai.jsonl` for door-route-no-connected-exit,
`c045/offsite.log` for 0045d5 targeting the player at
17138,63460,2788 with the conjurer still near
113236,12521,637. A bounded PGRD walk also fell short
(`dlc/stables.log`). F5 should check the island crossing.
This does not establish a general failure to pursue.
