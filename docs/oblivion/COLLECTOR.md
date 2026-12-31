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
the clean Bravil save before the diagnostic acquisition. Culotte is the
next natural pickup candidate. A full ten-statue collection, Umbacano's
later jobs and early-death branches remain separate.

## Regression checks

At `ffd75f5f07`, all 99 focused engine cases passed, including
the closed-menu stock retention, exact RemoveMe identity and
script-local serialization checks. See
`/mnt/work/openmw/b-01b1e0a2d8/collector-trade-06/verification.json`.
The full Milestone C gate remains the latest combined integration run.
