# The Collector

## First sale

Nilawen's Misc list at The Fair Deal omitted the original Ayleid Statue
even though the player's inventory held it and its pickup script had
recorded the find. The baseline was a normal-difficulty, level-seven
Bendu Olo save from the Arena and shrine courses. An inventory command
supplied one original statue on this branch. The sale, clock changes,
travel between the street and shop, and save and reload used ordinary
inputs. The Fanacas course below preserves the independent earned branch.

The fix sends OnSell to the exact singleton after the transaction
publishes its inventory and gold changes. The item's action reference
identifies the seller. The script can find its own item under the
same identity in the merchant chest. The chest-held GameMode handler
runs after the menu closes and removes only that item if the script
requests it. Merchant stock survives via the existing reference
inventory and item-local encoding.

The first quote was declined. The second sold the only statue for
109 gold and ran the player-seller block once. Stock offered its
same-menu buyback for 391. Closing the menus advanced MS21 to stage 5,
removed the stock item and retired its script instance. The normal
save and the fresh-process save both contained 110 gold, stage 5,
one completed stage, one find, one sale and an UmbacanoCount of one.
Neither inventory contained an Ayleid Statue. The purchase itself
and delivery to Umbacano remain open.

| Evidence | Location beneath the evidence root | SHA-256 prefix |
| --- | --- | --- |
| Missing offer and pre-sale state | `d002/CollectorBeforeSale`, `d002/CollectorStatueMissingFromSaleBottom.png` | `825c04f77035` |
| Normal sale and journal | `d003/CollectorFirstSale`, `d003/CollectorStatueSaleQuote.png`, `d003/CollectorFirstSaleJournal.png` | `707e5284d4c8` |
| Fresh-process result | `d006/CollectorFirstSaleCold`, `d006/collector-state.json` | `ee0ac3e7a4c3` |
| Same-menu offer | `d003/CollectorStockStillOffersBuyback.png` | Runtime `2ed9b81fcdf4` |

Evidence root `/mnt/work/openmw/b-01b1e0a2d8`. The normal saves,
input scripts, event traces and the exact-state reader
`collector-state.py` live there. The reader uses the repository TES4
save codec.

## Earned Fanacas branch

The connected level-seven save reached Fanacas on foot from Lake Arrius
Caverns and opened the original exterior and central doors. The first
Timber Wolf killed the player. The reload fought it with the same
Iron Claymore, survived, and recovered to 194 Health after waiting.
The player crossed the moving blades and reached the southeast Iron Gate
at `04f39f`. Its linked pressure plate is across the gate. The attempted
underpass passed one submerged wall and became blocked at roughly
`(4120, -1378, -370)`. The player drowned. This establishes the route
limit and preserves a reproducible save. The intended path and any
movement defect remain to be verified.

Keep `d001/CollectorFanacasEntry`, `d004/CollectorFanacasWolfDefeated`,
`d004/CollectorFanacasAcrossBladeHall` and
`d004/CollectorFanacasLastCorridor`. The second branch started from
the clean Bravil save before the diagnostic acquisition.

## Earned Culotte statue

The level-seven branch traveled through Arkved's Tower marker, walked
the original road past Cropsford and opened Culotte's original door.
The closed return gate at the lower crossing opened from its linked
pressure plate after the western stairs. The player crossed the upper
bridge and reached the lower vault after its original collapse sequence.
At 194 Health the player took the placed Ayleid Statue `08440b` with
ordinary activation. The original trigger enabled the zombie encounter
as the player approached.

The normal save and a fresh-process save each held one statue with the
same script owner and pickup locals. The original script started MS21
at stage 0 and counted one find. Both saves held the same one gold and
no sales. Keep `d005/CollectorCulotteBeforeTake`,
`d005/CollectorCulotteStatue` (`8f30a662850f`), and
`d011/CollectorCulotteStatueCold` (`d432355dd958`). The waypoint
routes and trace are in the evidence root. From the cold pickup save
the player used Jone's Shadow to return through the lower hall and
jumped across the collapsed bridge. The east ramp reached a balcony
over the entry route. An ordinary drop to that corridor, a walk up
the original stairs, and the stone door (016898) led outside. Keep
`d011/CollectorCulotteEscaped` (`54a279902115`).

After defeating the creature that followed outside (06de7e), the player
fast travelled to Bravil and sold the earned statue to Nilawen for 109
gold. OnSell received the same inventory script owner
`dynamic:inventory-script:0000000000000047` recorded at pickup. Closing
the menus advanced the journal to stage 5 and removed that exact item
from her stock. `d011/CollectorCulotteSold` (`0830969b30b9`) and
`d014/CollectorCulotteSoldCold` (`3c552adcdd7e`) each retain one statue
found, one sold, 110 gold and no remaining copy of the sold statue.
See `collector-earned-sale-final.jsonl` and `d011/process.log` in the
evidence root. This connects the original placed statue to its first
paid sale and cold persistence. The remaining nine statues, repurchase,
Umbacano's later jobs and early-death branches remain open.

## Regression checks

At `ffd75f5f07`, all 99 focused engine cases passed, including
the closed-menu stock retention, exact RemoveMe identity and
script-local serialization checks. See
`/mnt/work/openmw/b-01b1e0a2d8/collector-trade-06/verification.json`.
The later [Waterfront integration gate](WATERFRONT-HOUSE.md#regression-checks)
covered this change.
