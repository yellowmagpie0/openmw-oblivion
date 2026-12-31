# Waterfront house

## Purchase on the original runtime

An earned Arena branch reached Vinicia Melissaeia through the Market
District and the Office of Imperial Commerce. At 1,670 gold her offer
had the two original decline choices and no purchase choice. The
player declined, then a diagnostic branch added the 330-gold shortfall.
The exact 2,000-gold balance exposed the purchase reply.

Ordinary acceptance reached HouseImperialCity stage 10, spent 2,000 gold,
granted the original house key and assigned the shack to the player.
The stage result stopped at unsupported SetCellFullName. The normal save
retained Houses Owned at zero and no display-name override. The separate
GameMode initializer still assigned the furnishings stock. From the
Waterfront marker, the normal walk and front door reached stage 20.
The door still displayed “Shack for Sale”.

Evidence in `/mnt/work/openmw/b-01b1e0a2d8`. Keep the 1,670-gold
`d007/WaterfrontDeclinedAt1670` (`2a56147f939f`), exact-threshold
`d007/WaterfrontBeforePurchaseDiagnostic` (`86ee46800350`), and
`d007/WaterfrontPurchaseBaselineIncomplete` (`765d9c8a1a76`).
The before/after menu images and failed original result are in d007.
`d008/WaterfrontBaselineDoorFocused.png` and
`d008/WaterfrontBaselineShack.png` show the old label and the first
native entry. `waterfront-state.py` reads the saved purchase boundary.

## Replayed purchase

The native SetCellFullName command stores a display-name override under
the original cell key. The Oblivion profile supplies it to the game's
cell name query, so the door, map and location header use the saved
title. Schema 139 preserves that name and keeps older saves readable.
The binary and Python codecs validate the same map.

The fixed runtime (`889598bd7642`) opened the same schema 138 pre-sale
save. Accepting the original reply reached stage 10 again. A normal
save now held zero gold, one house key, player ownership, Houses Owned
one, “My Imperial City House”, and the furnishing script's one-second
quest delay. The exact pre-sale balance made the 2,000-gold debit
directly observable. Keep `d009/WaterfrontPurchased` (`7cfc64ec1147`).

The same native route opened the door labeled “My Imperial City House”
and reached stage 20. After quitting, a fresh process loaded the house
interior and saved it again. Both saves preserved the title, player cell,
ownership, one key, zero gold, Houses Owned one and stages 10 and 20.
Keep `d009/WaterfrontInside` (`c5ef01d693ab`) and
`d010/WaterfrontInsideCold` (`ff18565155fd`). The door and map
captions are visible in `d009/WaterfrontRenamedDoor.png` and
`d010/WaterfrontColdMapName.png`.

## Storage and return

From the cold entry save, a separate diagnostic branch added 1,000 gold
for furnishings. The player left through the front door, fast travelled
to the Market District and returned to Sergius Verus during trading
hours. Ordinary barter bought one House Storage Area receipt (092023)
for 667 gold, leaving 333. The original receipt event enabled the storage
furnishings. The player returned to the house and used its original
chest (032f60) to deposit one Iron Dagger (019171).

The player walked out through the front door, entered again, and opened
the chest. After a clean quit, a fresh process loaded the save and the
player reopened the same chest. All three saves have the same enabled
chest with the dagger and the two other contents visible when first
opened, zero carried Iron Daggers, one receipt, 333 gold and HouseImperialCity
stage 20. House name, ownership, key, Houses Owned and furnishing quest
locals also matched. The evidence root holds
`d010/WaterfrontDaggerDeposited` (`24e7c6a86bbc`),
`d010/WaterfrontStorageReturned` (`debc67c383e7`),
`d012/WaterfrontStorageCold` (`0202a76e7c5a`), chest screenshots and
`waterfront-storage-final.jsonl`. The other four furnishings and stage
30 remain open.

## Regression checks

At `3924e23cd7`, 232 component and 100 focused engine cases passed,
including native cell naming, exact state round-trip and rejection of
a present override on schema 138. The full Python suite passed 1,218
cases with installed official data. The inventories and logs are under
`waterfront-native-01/verification.json` and
`waterfront-python-02/verification.json` in the evidence root.

The full integration gate at `ff154ad1c4` ran 3,592 component and
2,669 engine tests with official data. All passed with matching test
inventories and identical source fingerprints. See
`waterfront-integration-01/verification.json`.
