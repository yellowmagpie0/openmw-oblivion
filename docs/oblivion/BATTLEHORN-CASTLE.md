# Battlehorn Castle

[Campaign controls and evidence root](HORSE-ARMOR.md).
Oblivion.esm, then DLCBattlehornCastle.esp f8bd2baa13f1 and its
BSA a3ad9b25b354, then the two observer scripts. Normal
difficulty on runtime 57dabe282ce1.

## Siege approach

C1 from the earned Arena autosave b176/Autosave
afdb4c54db42. The save arrived by ordinary fast travel
at Chorrol North Gate. In c079 the original quest
00b089 reached stage 10 at 01:23:29 and revealed
marker 00b08b with flags 1. Dismissed the notice
and used Space on 06a805 to leave Chorrol at
01:24:44. Followed the exterior path grid west.
See `c079/battlehornNotice.png`, `c079/battlehornNorthGate.png`
and `c079/process.log`.

The dog Hjalti 00c515 killed melee marauder 013424
at 01:28:55. Its native OnDeath callback was handled.
At 01:29:01 the approach reached stage 18. The original
result ordered knights 00ca2c and 00ca3f into combat.
`battlehorn-north-gate.json` covers the base approach.
The last leg uses `battlehorn-final-approach.json` from
the official plugin's exterior path grid overrides.

BattlehornSiegeIsolated 2e4626635c50 matched the live
snapshot. The three other marauders were alive and the
marker remained revealed at flags 1. At (-88511, 97339,
16949) the player had 146 HP. Fresh c080 restored the
dead marauder with Hjalti as killer. BattlehornSiegeCold
cae85bae725f retained stage 18 and the three living
marauders. See `battlehorn-siege-isolated.review`,
`battlehorn-siege-cold.review` and
`c080/battlehornSiegeCold.png`.

C1 covered isolated discovery and siege initiation while
approaching the castle. C2 remains to cross the gate
threshold, defeat the remaining marauders, accept the
castle and verify ownership across a fresh launch.

## Opening the portcullis

C2 from BattlehornSiegeCold. At stage 20 on the original
runtime, marauder 013423 selected Find package 01342b
and stalled at the closed gate. The path grids 0c01a6
and 0cc483 had no open crossing. Keep
`c080/BattlehornGateStage20` and `c081.ai.jsonl`
for the reproducer. A separate c083 branch reached 25
by opening the gate with Space. That branch confirmed
the gate script and linked path points. It ended in a
player death before the rest of the siege.

e580df2192 lets eligible exterior Find packages
approach a placed activator from their side of the
boundary and evade obstacles while keeping ordinary
reach and collision checks. All 65 OblivionAiTest cases
passed in `exterior-activator-find-04/verification.json`.
On runtime 14fac6be6203, c087 reached 20 at 01:51:06.
The marauder followed its linked approach, recovered at
a corner and activated 010b35 at 01:51:25. The original
script advanced to 25, played the forward animation
and enabled its linked path points. See `c087.ai.jsonl`
and `c087/process.log`. No player gate activation.

BattlehornGateNpc25 a4a84fa64389 and fresh c089
BattlehornGateCold25 636912b8bdec matched their live
snapshots. The resave retained stage 25, the original
marauder as the activator, the forward animation and
the gate's open flag. Hjalti's kill still persisted.
See `battlehorn-npc-gate-cold.review`. The siege
deaths and castle ownership remain separate C2 checks.

## Castle ownership

C2 from c089/BattlehornGateCold25, normal difficulty.
Hjalti's earlier kill counted. The player defeated the
archer 013425 at 01:55:01, mage 013426 at 01:56:49 and
boss 013423 at 01:57:29 with ordinary melee. The
boss fight crossed the open portcullis. Four deaths
advanced the quest to 28. Man-at-arms 00ca2c approached
and offered the ownership greeting. Its original result
advanced 30 and nested 90, added Lord Kelvyn's Will
00b08c and set Battlehorn faction 00b09e to rank 0.

BattlehornCastleEarned 370d418254cb at the courtyard
retained the four kills and the deed journal. Walked to
00816f and entered the Great Hall 001197 with Space
at 01:59:17. BattlehornGreatHallOwned 01f6b956ab0d
and fresh c091 BattlehornGreatHallCold e4aa35083510
retained ownership, the same faction rank, one will
and the interior cell. All three saves matched live.
See `battlehorn-ownership-cold.review`,
`c089/battlehornOwnershipDialogue.png`,
`c089/battlehornGreatHallEntered.png` and
`c091/battlehornGreatHallCold.png`.

C2 siege, ownership and Great Hall entry passed.
Next C2 is one furnishing purchase from Nilphas in
the Merchants Inn and a cold verification of the
receipt and the installed furnishing.

## Furnishing quote

From c091/BattlehornGreatHallCold, left the hall with
Space and fast travelled to the Imperial City Market
District using the world map. Walked to the Merchants
Inn. The campaign driver's within-reach activation
opened 02c3dc after the ordinary focus was interrupted
by a passerby. BattlehornMerchantInn 3fa97b0536c1 is
inside at 1682 earned gold, before talking to Nilphas.

A normal greeting with Nilphas 00b094 ran INFO
01391c and gave the Battlehorn Castle Upgrades List
0147d7. Opened barter and viewed furnishings. Each
of the six visible receipts, including the bedroom,
was quoted at 2344 gold. The bedroom requires
662 more gold at that quote. See
`c091/battlehornNilphasGreeting.png` and
`c091/battlehornFurnishingBooks.png`. The purchase
and furnishing persistence are the next checkpoint.

## Bedroom furnishings

C2 at normal difficulty. Kept the earned merchant save
intact. On the separate c095 branch, added 1000 gold
through the console to cover the 662-gold gap. All
purchasing and travel used ordinary player input.

In Nilphas's barter menu, bought the 00b097 bedroom
receipt for 2344 gold. The balance fell from 2682 to
338. The original OnAdd script set the receipt value
to 0, enabled bedroom parent 004e55 and incremented
TotalBought to 1. Ownership stayed at stage 90.

Walked out of the Merchants Inn, fast travelled to the
castle, entered the Great Hall, and used door 003307
into the Private Quarters. Walked to the new table
004e26 and checked the visible furnishings.
c095/BattlehornBedroomFurnished 445cb9147d73 and
fresh c097/BattlehornBedroomCold a1c15596049e matched
disk and live. Both retained the receipt, gold, counter,
parent and all 123 direct enable-parent children. The
number of enabled children changed from 34 to 89.
See `battlehorn-bedroom-cold.review`,
`c095/BattlehornBedroomPurchaseConfirm.png`,
`c095/BattlehornBedroomFurnished.png` and
`c097/BattlehornBedroomFurnishedCold.png`. The other
eight purchases, staffing and hidden rooms remain open.

## Combined bedroom purchase

C3 from the same c095 funded pre-purchase save
3c09d81b34ad with all 11 installed official files in the
campaign load order. Dismissed the other add-on notices.
Nilphas gave the same six visible quotes, 2344 gold
each. The ordinary bedroom purchase again left 338 gold,
one zero-value receipt, TotalBought 1, stage 90 ownership
and the same state for all 123 bedroom enable-parent
children. The furnishing parent was enabled as in isolation.

c098/BattlehornBedroomCombined 3f7257bedd34 and fresh
c099/BattlehornBedroomCombinedCold e6354b9f17a4 matched
their live snapshots. See `battlehorn-bedroom-combined.review`,
`c098/BattlehornCombinedBooks.png` and
`c098/BattlehornCombinedTrade.png`. This comparison checks
the purchase and the persisted furnishings from the inn.

## All nine furnishings

C2 continued from c095/BattlehornBedroomPurchased.
Added 25000 gold to the separate funded c100 branch.
After a normal wait for Nilphas to return from his room,
bought the other seven standard receipts through barter.
Each cost 2344 gold. c100/BattlehornEightFurnishings
cf4fdd14ac05 retained eight receipts and 8930 gold.

Returning to Battlehorn ran stage 40, stocked the Dwemer
Forge receipt, and started the knight's delivery package.
After the player approached through the Great Hall,
knight 00ca2c greeted the player and delivered the forge
offer 00d433. The authored action set stages 45 and 50.
See c100/BattlehornForgeOffer a64a3681361b and
`c100/failure014.png` for the offer notice.

Returned to Nilphas and bought the forge receipt 00b0ac
for the displayed 2344 gold. The original OnAdd enabled
the forge and raised TotalBought to 9 and the quest to
stage 100. The player saw the completion notice.
c100/BattlehornAllFurnishings a7bbeec52da5 and fresh
c106/BattlehornAllFurnishingsCold b48c2eb4fbd3 matched
disk and live. Both retained 6586 gold, nine zero-value
receipts with their script state, nine enabled furnishing
parents, and the expected state of all 803 direct
enable-parent children. 716 were enabled. Evidence is
`battlehorn-furnishings-cold.review`,
`c100/BattlehornDwemerForgePrice.png` and
`c100/BattlehornAllFurnishingsJournal.png`.
Staff interactions, the forge effect and the hidden wing
remain separate checks.

## Hidden Grotto

After furnishing the castle, c106 opened the Great Hall's
Movable Pillar 0033d1 with Space. The original script 0033d2
animated its panel 0033d0. The player walked through and used
door 001e1d to reach the basement, saving
`c106/BattlehornHiddenBasementEntry` 63256c44b96b. The
ordinary wooden door 003b51 initially blocked the player
during its swing. Stepping back and using the opened doorway
allowed passage at normal difficulty.

Space on basement Candelabra 00f21f ran script 006393. It
animated the Candelabra and panel 00638f and enabled the
panel's linked path points. The player walked through the
opening and down the original stairs, then used door 00638c
to enter the Grotto 00605c. The head of the route inherits
the diagnostic funding described above. The hidden switches
and doors used ordinary input at normal difficulty.

`c106/BattlehornGrottoEntry` c9fd21b055f9 and fresh
`c111/BattlehornGrottoEntryCold` ac9cabd8042c matched their
independent save decodes. Both retained the Grotto cell
and the activated state on Great Hall switch 0033d1, basement
switch 00f21f and basement panel 00638f. Evidence includes
`battlehorn-grotto-cold.review`,
`c106/BattlehornGrottoPanelOpened.png` and
`c111/BattlehornGrottoColdView.png`.

### Lord Kain and Arielle Jurard

From c111, c141 followed the installed Grotto pathgrid to
Movable Pillar 006278. Space ran 00627b and opened a third
secret panel, 006277. The open route and 146 health are in
`c141/BattlehornGrottoBeforeEncounter` 839619d22d2a. This
run supplied one official Torch for visibility. The player
killed Lord Kain 012e15 with normal melee at normal
difficulty, then used Space and Take All to loot the
Dragonsword of Lainlyn 012e13 and Lord Kain's Shield 0156c9.
`c141/BattlehornKainSpoils` 1d0521e6cb08 and fresh
`c143/BattlehornKainSpoilsCold` 6ddb24dd136f matched
live and saved state for the pillar, death attribution,
empty corpse and both items. Evidence is in
`addon-service-part1.review` and `c141/BattlehornKainLoot.png`
under the add-on evidence root.

The same run reached Arielle Jurard 00e338 on the western
stair. Her staff delivered three 40-health hits and consumed
charge. The player landed two contact hits before stopping at
26 health. The cold spoils save is the pre-fight branch. Return
with better gear or spell protection for the key, Decrepit
Note and locked Grotto chest. The observed exchange
established working attacks in both directions.

## Forge Armorer bonus

In c106 the furnished forge's original radius script showed
the +15 Armorer message while the actual skill stayed at 30.
`c106/BattlehornForgeInRadius` 73f618bdd92e recorded the
script's BuffedOn flag at 1 with neither the passive effect
nor its controller installed. Ability 00c512 combines an
untimed Armorer modifier with update-only script 01743e.

The TES4 runtime now admits one supported untimed script
controller alongside native passive actor-value effects.
AddSpell and RemoveSpell update both owners. The existing
snapshot fields preserve the modifier and the script across
reload. No new save schema is needed.

On runtime 4224632c28b8, c113 started outside the radius at
Armorer 30 and walked to the original forge at normal
difficulty. `c113/BattlehornForgeSkillActive` 9abf9ab89c73
recorded Armorer 45, one passive effect, one scripted controller
and BuffedOn 1. Walking away returned Armorer to 30 and
removed both owners in `c113/BattlehornForgeSkillRemoved`
553fe2f1d1c1. Fresh `c114/BattlehornForgeSkillCold`
1b334bd6ac53 retained the full active state. The ordinary
world map then took the player directly to Chorrol North
Gate. The update controller removed the skill bonus after
the cell change and reset BuffedOn. See
`c114/BattlehornForgeFastsafeRemoved` 86875f4f8610.

The live snapshots and independent save decodes are recorded
in `battlehorn-forge-normal.review`, `battlehorn-forge-cold.review`
and `battlehorn-forge-fast-travel.review`. All 13 focused
engine cases passed with the exact inventory in
`mixed-passive-ability-01/verification.json`.

## Blacksmith repair

After the fast-travel forge check, c114 returned to the castle
at normal difficulty. Niels 00c517 was working outside by the
gate. The player spoke to him with Space and chose Repair using
the dialogue keys. The ordinary Repair All confirmation quoted
75 gold for five damaged items. The player paid that amount,
reducing the balance from 6,586 to 6,511. The balance comes
from the diagnostic-funding branch used for the furnishings.

`c114/BattlehornBeforeRepair` 7cc404eacd1a,
`c114/BattlehornNielsRepaired` 6b8cd644fe37 and fresh
`c119/BattlehornNielsRepairedCold` d0c9e30c42d7 matched
their independent decodes. The five condition changes include
the broken Rusty Iron Cuirass at 0 → 250. Every repaired
item and the new gold balance survived cold load. See
`battlehorn-niels-cold.review` and the confirmation and
receipt screenshots under c114. Other staff and trophies
remain open.
