# Frostcrag Spire

[Campaign setup and local evidence root](HORSE-ARMOR.md).
Runtime e8475bf7a81d (merchant changes 981bed2fdf).
Isolated Oblivion.esm, DLCFrostcrag.esp ade513328290,
then the usual observers. Stock archives plus DLCFrostcrag.bsa.
The verified Brotherhood stipend under
`/mnt/work/openmw/campaigns/ctest/campaign-tests/brotherhood-iazmkpvp/stipend`
supplied Repeat 7e0cf651b400, with 4,019 earned gold.
The original checks used difficulty −100. Rechecked that
save against verified.json and the Listener verifier
(`dlc/seed.log`). New play at normal difficulty (0).

## Inheritance

C1 c024. Outside combat in the Sanctuary at 12h,
000d53 advanced to 10 at 10:49:26. Selected the quest,
opened and scrolled the deed. See `start.png`, `deed.png`
and `right.png`. Deed 7b3eb6d23e0c. `dlc/spire.py` in
`inherit.log` shows the key 000d50, deed 000d52, rank
zero in 00173e and marker 000d51 revealed for travel.
No new cell ownership yet. Chest 00124f disabled and
unowned, four receipts and two candle sets.

Walked out through 02504f, 0362d4 and 030444. Used
the world map in Cheydinhal. See `markers.png` and
`confirm.png`.
Mounted DLCFrostcrag.bsa. Cheydinhal b453d6a9e8be to
Mountain 41274fff4f6b by fast travel (10.8 game hours).
All three c024 saves matched the recorded live states.
Fresh c025/Snow 22f8f5c53560. Compare `c024/slope.log`
and `c025/fresh.log`. Same items, rank, stage, quest
variables, marker, vendor and stock. C1 passed. Walk
from the marker to the arrival trigger for C2.

## Taking possession

C2 c025, runtime e8475bf7a81d. Climbed from the travel
marker. Bridge 919960ff75de. At 10:55:51 the proximity
test advanced to 20 and assigned the player three cells
01540d, 018093 and 01b836. Entrance a335ccadf3fa.
Entered 003ef3, approached the book. Stage 30 at
10:56:46. Memoirs cb867771353b before activation.
Read 00efbf including the last page. At 10:57:11
stage 40 enabled the chest and set the owner to
Aurelinwae 001246. Took the book. Property 3b167ed38700.
All five c025 manual saves matched live. The driver
ended with signal 15 after the blocked walk to 00efc8.

Fresh c027/Owned efac91360b01 on 4454cb23c834 matched
live. Items, three owners, quest state, chest owner,
four receipts and two candle sets persisted. Compare
`c025/upgrade.log` and `c027/retained.log`. But the wall
still blocked the path to 00efc7 as well. The four
second timer on the deleted book never advanced.
`c025/traps.log` records 000d58 with init one and all
eight 000d17 instances dormant.

### Leaving the book

Control c028 from c025/Memoirs on 4454cb23c834. Chose
Exit. Wall retained a running timer. Chain 9f640c7329b7
after all eight activations. See `early.log`, `chain.log`
and `visit.log`. At 11:05:42 wall 00efc4 played forward
and fired the dust sequence. Walked through. Used
00efc8 to Rooms 216e2380b648 and 00f0b4 back. Used
00efc7 to Vault ab1195b67080 and 00f169 back.
All four upgrade parents still disabled. Climbed the
east stairs to Altars c603b30c0731. Selected Flame
at 00efb6. Refused for lack of three Fire Salts.
00ee2f refused for lack of Magetallow Candles.
See `summon.png`, `without.png` and `process.log`
at 11:09:08–12. No positive summon or enchantment
claim.

### Taking the book

783a8e25b4 transfers placed singleton BOOK scripts with
GameMode or MenuMode to the inventory item, including
existing locals and OnLoad state. No OnAdd required.
`book-frames-02/verification.json` passed 55 engine tests.
Earlier saves that already lost the link cannot safely
associate a deleted source with an unowned copy.

c032, runtime 0defcf5692a4, same starting Memoirs as the
control. Take at 11:21:58. Taken 52bd48e8c312 retains the
parent, init one and 2.192 seconds on inventory owner
24 hex (`timer.log`, `early.log`). Wall played at 11:22:24.
Chain f5080f8e5180, Rooms e9d85dfa21f1 via 00efc8.

Fresh c034 from Taken, relink 3c18c21619fb. Timer finished,
wall played at 11:24:35. Walked through, used 00efc8 again.
Garden 314e4e1bf2e3. Compare `c032/chain.log` with
`c034/reload.log`. All eight activators ran. Owner 24,
init two, nextTrap one. No second book or activation.

### Garden

C2 c034. Found 137 plant placements across 33 types in
the installed living quarters (`dlc/garden.log`). Harvested
00f049, 00f014, 00f01d in that order for one each of
08446b, 08529e, 03369d. Harvest b4083d63f3c4 to fresh
c035/Retained 0ffe2ec768cc. Tried 00f01d again, empty at
11:27:35. Picked 763535f3fa8b. No duplicate. Compare
`produce.log` in each. Regrowth and other seasons untested.

All seven manual saves across c032, c034 and c035 matched live.

## Merchant purchases

C2 from c028/Outside 89dc0c16dcd2. Fast travelled to
the Market District. Street f26e22cb3776, waited 13 h.
Trade e1b558201ddf. Hostiles 01d5b5 and 01d5b6 from
the Brotherhood route intervened (see `law.log`). Shop
still locked, no break-in. Driver exit −9 on quit.
c030 from Outside, waited before travel instead. Night
f6f0c64a5a4a to Trade 900f8057e418 at 10.71 without
the fight. Calindil still en route. Exit 143. All ten
saves across both matched live.

c037 on 3c18c21619fb. From the latter Trade, waited
in the street until Calindil 01d214 unlocked 02c3d0 at
11:30:23. Shop 35dc01974deb. Aurelinwae 00124a still
walking, arrived during package 001247. Present
06e42970d09f at 12.18, all four receipts and two
candle sets in 00124f, owner 001246 (`arriving.log`,
`stock.png`). Bought the bedroom for 1,580 at 11:33:40
and lab for 2,369 at 11:33:53. Both ran 0ca0fd OnAdd.
After closing trade, 00f0b3 and 00f0b2 enabled at
11:33:57. All three saves matched live.

Bought 2e135c26cac2 to cold c040/Kept 5f8a72972cf0.
Compare `c037/upgrades.log` and `c040/kept.log`.
70 gold, two purchases counted, stage 40. Receipts
000d5a and 000d5f on script owners 24 and 25 hex with
values zero. Chest still has library, vault and two
sets of candles. Parent and child enables survived,
ring box still off (`c040/before.log`). Use Present
for independent purchases. The balance cannot cover
every upgrade on one branch.

### Using the lab

C2 continued on c040. Fast travelled from the Market
District, climbed back, entered 003ef3 and walked through
the still open wall. 00efc8 to Furnished 7b4bc697ded0.
See `quarters.png` and `alchemy.png`. Approached marker
00f0b7 by the lab. Script 000d4e added 013131 at
11:39:54. Alchemy rose from 5 to 20. Elixir 01961b637805.

Fresh c043/Near 441d8911578e, still 20. Walked out
of range at 11:41:27. Far adb3cc21a486, back to 5.
Walked back at 11:41:42, Back 8d3e26c161cd, 20 again.
Both messages and spells fired once per crossing.
Compare `buff.log` in each run (`alchemy.base` in
the live projection) and `dlc/apparatus.log`. All six
manual saves across c040 and c043 matched live.

## Magetallow Candles

C2 alternative from Present on 3c18c21619fb. c042,
scrolled the merchant's last tab, bought one of two
000d44 from 00124f for 3,159 at 11:41:56 (`candles.png`,
`price.png`). 01312e ran once. Bought a71ad874cc82.
860 gold, one candle set on inventory owner 24 hex,
one left in stock, Candles one and TotalCount zero as
authored. See `purchase.log`. Returned to the tower
via the same marker and stairs. Altars 7960a4127026.

Activated 00ee2f at 11:46:17. Removed the set and
script owner, disabled 00ee2f, enabled 00efb1. Powered
24a3af544b40. Opened the enchanting menu at 11:46:29,
exited, tried 00ee2e at 11:46:48. No second use.
See `service.png` and `second.png`. Cold c046/Active
048e9e78b313 reopened enchanting (`menu.png`).
Compare `c042/candles.log` and `c046/active.log`.
All four saves matched live. This checks altar access.
[Creating enchanted items](M19-UI-EVIDENCE.md)
has separate prior evidence.

## Combined shop

C3 c044 with the full [official order](HORSE-ARMOR.md#adding-the-full-set)
from Present. Cleared six new notices. Store 6570c6993940,
same 00124a in 02c163, stock, owner, stage, cell ownership
and 4,019 gold. Opened the same shop. At 11:44:27 and
11:44:32 bought 000d5a and 000d5f from 00124f. Same prices,
confirmations, master receipt scripts and enabled rooms.

Bought 58dda094f46e to cold c045/Kept 0933891c458a.
Two counted, 70 gold, no price reset or stock duplication.
See `c044/owner.log`, `stock.png`, `firstprice.png`,
`secondprice.png`, `paid.log` and `c045/kept.log`.
All five manual saves matched live, including two later
outdoor checks. 01d5b5 killed the player at Chestnut
Handy after Road. Keep Kept for the shop.

### Spellmaking instead

C2 c048 from Altars. Ready 76e893d7ba61 retained
000d44 and owner 24. Activated 00ee2e at 11:50:24.
Powered 0d574bcd46bb, no set or owner left, 00ee2e
off and 00efb2 on. 00ee2f still unpowered.
Opened 00efb2 at 11:50:36. Cold c049/Active
8a4f05aac208 opened the spellmaking menu again
at 11:52:23. Compare `c048/candles.log`,
`service.png`, `c049/active.log` and `menu.png`.
All three saves matched live. Both powered services
are verified on separate branches. Neither reaches
the two-purchase counter.

## Library and vault

C2 c051 from Present, same seller and stock. At 11:53:51
and 11:53:56 purchased 000d5e and 000d5d, each 1,580.
Both prices reset to zero. Enabled 00efcc and 00f168.
Bought 3ea870dab367 and cold c052/Kept 8eb34ea9e6f1
both matched live. See `c051/paid.log` and `c052/kept.log`.
859 gold, receipt owners 24 and 25 hex, two counted,
two other receipts and both candle sets in the shop.

## All purchases, the familiar and the ring

From `c037/Present`, c144 supplied 10,000 diagnostic gold and
three official Frost Salts 022e5b. Normal player movement around
the counter reached Aurelinwae behind it. The actual six barter
purchases reduced 14,019 gold to 765. Four receipts each retained
a distinct inventory script owner, the two candle sets had their
own owners, and the original quest script recorded five upgrades
and stage 50 at 11:12:59. `c144/FrostcragAllPurchases`
ad703a38f04d has all four room or furnishing parents and the
Pentamagic Loop box 00f0b1 enabled. Compare
`c144/FrostcragAfterAllPurchases.png` and `frostcrag-final.review`.

Back at the tower, ordinary Space activated altar 00efb6.
The original Frost option removed all three salts and placed
a Frost Atronach Familiar 000d26 beside marker 00efb5.
`c144/FrostcragFamiliarSummoned` e69b77ad900f retains its
dynamic reference and Atronach faction owner. The normal Follow
option selected package 00173b. After movement across the floor,
the familiar followed from x1479 to x1813. The original faction
owner, summoned flag, reference and Follow package survived in
`c144/FrostcragFamiliarFollowing` 6a8c6ff8d18a and fresh
`c148/FrostcragFamiliarFollowingCold` 6d3da9aeed9f.

In c148, Space reopened the familiar's command menu after
reload. Wait selected 00173c and saved
`c148/FrostcragFamiliarWaiting` adddf56528b0. Dismiss played
the original fade and disabled the familiar, resetting the
altar's summoned flag. Both normal candle activations then
consumed the two sets and opened enchanting and spellmaking
on that branch. `c148/FrostcragBothAltarsPowered` 9ce1d866869a
preserves both powered altars and the dismissed creature.

Normal Space teleported to the living area. The stage-50 box
opened and Take All granted one Pentamagic Loop 005e36.
`c148/FrostcragPentamagicLoopOwned` 366c84fc3ef4 retains
the loop, empty box, active altar replacements, four receipts
and the disabled familiar. Six save comparisons passed in
`frostcrag-final.review`. See `c148/FrostcragSameSaveEnchanting.png`,
`c148/FrostcragSameSaveSpellmaking.png` and
`c148/FrostcragRingBoxContents.png`.

## Combined completion save

c152 loaded the completed tower with all eleven official files.
After six other add-on notices, the original box opened again
with Space and stayed empty. The new save
`c152/FrostcragPentamagicLoopOwnedCold` 3f8301662df9
retains the Pentamagic Loop, stage 50, 765 gold, four receipt
owners, both active altars and the disabled familiar.
`frostcrag-combined-cold.review` independently decoded both saves.

## Review

C1–C4 cover one playable quest, stages 10, 20, 30, 40 and
50, ownership, the hidden passage, three harvests, both
transport pairs and all five upgrades on one branch. The lab
bonus reversed on leaving and survived reload while in range.
Both menus opened on the stage-50 branch, and both have
separate fresh menu evidence. Combined shop pricing, two room
purchases and the later completed tower matched. The Frost familiar was summoned, followed,
survived a restart, waited and was dismissed.

Earning the full upgrade cost, collecting the salts, the Storm
and Flame familiar variants, and detailed library or vault
contents remain open. Earlier saves give two powered menu
paths and a negative salt check. Later diagnostic supplies
enable the positive checks above.
