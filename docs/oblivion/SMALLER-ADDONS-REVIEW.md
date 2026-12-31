# Smaller official add-ons

C1–C4 cover the eight smaller official add-ons in the installed
English game. The A3 audit has seven playable quest records, two
overridden helpers in Thieves Den and no Spell Tomes quest. The Knights
and Shivering Isles playable records belong to Milestone D. The editable
[coverage inventory](../../scripts/data/oblivion_compat/coverage/)
keeps the record-by-record results and next assignments.

| Add-on | Isolated gameplay | All 11 official files | Remaining verification |
| --- | --- | --- | --- |
| [Horse Armor](HORSE-ARMOR.md#review) | Free armor on an earned horse, free Old Nag, paid Elven replacement and mounted reload | Free Old Nag and mounted ownership matched | Other material and refusal paths, death and stolen mounts |
| [Orrery](ORRERY.md#review) | Five parts, repair, 6/6 stages, two powers, swap and cold reload | Paid repair and repaired doors matched | Six additional powers, refusal and combined power use |
| [Frostcrag Spire](FROSTCRAG.md#review) | Ownership, both transport pairs, garden, alchemy bonus, two powered menus, four receipts and both candle sets | Two purchases and the stage-50 reward, powered altars and dismissed familiar survived combined reload | Natural resource acquisition, Storm and Flame familiars and detailed room contents |
| [Thieves Den](THIEVES-DEN.md#repeatable-plunder) | 7/7 skeletons, 6/6 upgrades, three pirates, paid fletcher purchase, 100-gold payout and a second dispatch after cooldown | Entrance marker, Arena match reset and second order matched | Stolen-lot fencing, other crew services, crew travel and second payout |
| [Mehrunes' Razor](MEHRUNES-RAZOR.md#using-the-razor) | Both bezoars, original gates, Drothan, heart and successful Force branches, altar award, ordinary exit and one charged Razor hit | Cold poison, death, gate and identical stage-100 award matched | Low-Strength victory, rare banish, timed armor wear, Waterfront travel and an uninterrupted normal dungeon course |
| [Deepscorn Hollow](DEEPSCORN.md#full-furnishings-and-stage-50) | Stage 50 with seven receipts and Ichor, minion payout, armoire, surface hatch, persisted tier-2 blessing, feeding and cure with diagnostic travel | Initial shop matched | Post-feed movement lock, initial underwater entry, two crypt door focus checks and other blessing tiers |
| [Spell Tomes](SPELL-TOMES.md#review) | One natural conjurer drop, learning and duplicate refusal with cold persistence | Independent natural tome drop, learning and cold duplicate refusal | 284/286 tomes outside natural checks, same-book natural duplicate and dungeon loot |
| [Battlehorn Castle](BATTLEHORN-CASTLE.md#lord-kain-and-arielle-jurard) | 4/4 siege kills, ownership, 9/9 furnishing receipts, forge, five repairs, three Grotto switches, Kain and both spoils | Bedroom purchase and enabled furniture matched | Arielle, key, Decrepit Note and chest, other staff and trophies |

All eight add-ons have isolated and combined gameplay evidence.
Seven of seven playable records have at least one primary outcome.
The combined results test the interactions listed above. They leave
other routes and plugin conflicts open. Diagnostic gold qualified real
purchases without testing whether the character can earn the full price.
The Razor evidence preserves the earlier reduced-difficulty and diagnostic
healing segments separately from the normal-difficulty finale. Original
resources and scripts supplied the game content throughout.

## Prioritized remaining gaps

1. F5 owns the persistent post-feed movement lock in
   `c145/DeepscornFedVampire`. The original feed and purification
   scripts ran with diagnostic travel between them. The lock
   persisted through restart and a placement experiment.
2. Verify that opening Deepscorn through its original underwater route
   is possible with ordinary input and sufficient breath. Retain the
   proven hatch as the surface route. Two interior crypt doors also
   needed observer activation while the ordinary ray selected scenery.
3. Keep Razor's blocked Waterfront package, Dunbarrow's stair and
   pose issues, and the remaining encounter and staff checks bounded.
   Arielle's working staff and the missing evidence for the rest of
   the Grotto are recorded separately in the Battlehorn report.

The next main assignment after the C review is D1. Start The Collector
by obtaining one Ayleid statue and selling it in ordinary barter.
An A3 script gap predicts the transaction will miss the player-seller
OnSell event. Preserve the same save before making any fix.

## Final integration gate

At `841737a469`, all 3,592 component, 2,667 engine, 1,235
ESM4 ASan/UBSan and 1,217 Python cases passed. The engine and
Python runs used the installed official data. The relinked
runtime SHA-256 begins `7025ec46e8c2`. The source fingerprint
matched before and after the run. Test inventories, XML and
logs are in
`/mnt/work/openmw/b-01b1e0a2d8/addons-integration-final-02/verification.json`.
An earlier retry exposed four fixtures targeting the old trailing
byte. The verified correction only changes the test fixtures.
