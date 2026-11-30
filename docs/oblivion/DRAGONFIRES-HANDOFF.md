# Light the Dragonfires

The player returned the Amulet to Martin, left Cloud Ruler Temple and used the world map to travel to the Imperial City Palace. Martin and the player entered the Elder Council Chamber. Ocato recognized Martin's claim. A wounded messenger interrupted them to report the invasion. The [Paradise handoff](PARADISE-HANDOFF.md) records the starting save and the two isolated corrections to its inherited quest setup.

## The Elder Council

ShowDialogSubtitles previously stopped the stage 14 result before it could clear the player's bounty and combat alarm. The same command also interrupted stage 21. The original executable handler at `0x5007D0` sets a process-local byte. The dialogue path at `0x626B11` reads that byte and also checks the user's subtitle preference. The fork can now display the authored response text during the council's voiced exchange when subtitles are enabled. Ocato's caption is visible in `dragonfire-council-14/council-caption.jpg`.

The replay started from the unmodified ElderCouncilChambers save. Ocato, the messenger and Martin delivered seven captioned responses. The script cleared the bounty, released the controls, switched off the scene captions and started both council attackers. In a separate continuation Martin died in the Palace District and the game displayed the authored failure message. The screenshot is `dragonfire-council-14/MartinSlain.jpg`.

```sh
r=build/bruma-integration/replay
q="$r/dragonfire-council-14"
python3 scripts/verify_dragonfires_council.py "$q/user/saves/Bendu_Olo/OcatoRecognizesMartin.omwsave" "$q/console.log"
```

## Temple District

On the surviving route, the player and the guards fought through the Temple District. Seeing Dagon advanced the journal to stage 30. Martin explained how he could use the Amulet and the player told him to follow. The stage 35 checkpoint is `paradise-rejoined-palace-12/user/saves/Bendu_Olo/MartinsLastHope.omwsave`. This continuation uses the earlier executable that could play the council audio. The separate replay above verifies the caption fix.
All 2,373 engine tests passed. The inventory and results are in `build/bruma-integration/dragonfire-council-engine-14/verification.json`.

## Temple of the One and the end of the crisis

The player entered the temple with Martin and heard his farewell. The original replay advanced from the sacrifice to the end of the fight in under three seconds. Both the entry model and the battle model contain named animation groups alongside a companion KF. The renderer loaded only the KF. Loading the models' embedded groups as well allowed the stock scripts to wait for Dagon's entrance and the battle.

A fresh process loaded the stage 40 TempleOfTheOne save. The entry played for about eight seconds, the transformation followed and the fight played for about 51 seconds. The shipped outro ran for about 58 seconds. Ocato asked what happened to Martin and offered the Imperial Dragon Armor. The save retains the completed journal, the enabled avatar and the armor commission. Stages 50, 54 and 58 and the fight are pictured in the replay directory. The camera was close to Dagon's feet. All 2,373 engine tests passed in `build/bruma-integration/dragonfire-finale-engine-16`.

```sh
q=build/bruma-integration/replay/dragonfire-finale-16
python3 scripts/verify_dragonfires_finale.py "$q/user/saves/Bendu_Olo/DragonfiresRelit.omwsave" "$q/console.log"
```

## The Cheydinhal survivors

Finishing the main quest starts MS13Alt. Its first update used to move Farwil and Bremman every frame because SetNoRumors interrupted the script before it could retire three siege guards and set PostMQSetup. Both NPC bases have the No Rumors flag. The original executable's setter at `0x50D7B0` compares the requested value with the base flag and stores a difference on the reference. Its getter at `0x5E1E30` checks the reference before the NPC base. The original Oblivion.exe SHA-256 is `a8f313845c1545e9a60e1e995961eef4c033115da9443f6d756341df3c2b7dc6`.

Loading the completed DragonfiresRelit save now finishes the interrupted setup. Farwil and Bremman can give rumors, and the three siege guards are disabled. A second process loaded that save and preserved both reference overrides and the completed script local.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
python3 scripts/verify_dragonfires_survivors.py "$r/dragonfire-aftermath-17/$s/CheydinhalSurvivors.omwsave" \
    "$r/dragonfire-aftermath-cold-17/$s/SurvivorsReloaded.omwsave" "$r/dragonfire-aftermath-17/console.log"
```

All 3,340 component tests and 2,374 engine tests passed. The inventories and reports are in `build/bruma-integration/dragonfire-aftermath-components-17` and `build/bruma-integration/dragonfire-aftermath-engine-17`.

## Imperial Dragon Armor

The player traveled to Imperial City Prison from the Temple District, opened the iron gate and found the armory locked at level 90 before the two-week deadline. The screenshot is `dragonfire-aftermath-cold-17/ArmoryBeforeCommission.jpg`. On the route from Ocato's commission, the player used the Wait menu until day 28. The quest unlocked the armory and enabled the five heavy pieces. The player's Heavy Armor skill was 53 and Light Armor was 5. This branch shares the earlier Temple District replay. The fresh process used for collection also ran the repaired Cheydinhal setup.

The player fast-traveled to Imperial City Prison, opened the iron gate, entered the unlocked armory and took the cuirass, helmet, gauntlets, greaves and boots off the table. Taking the cuirass completed the quest. A cold restart retained one of each heavy piece and the completed journal. The table before pickup is pictured in `dragonfire-armor-18/ArmorOnTheTable.jpg`.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
p="$r/paradise-rejoined-palace-12/$s"
q="$r/dragonfire-armor-18"
python3 scripts/verify_imperial_dragon_armor.py "$p/ImperialDragonArmorCommission.omwsave" \
    "$p/ImperialDragonArmorReady.omwsave" "$q/$s/ImperialDragonArmorCollected.omwsave" \
    "$r/dragonfire-armor-cold-18/$s/ArmorReloaded.omwsave" "$q/console.log" \
    --worn "$r/dragon-armor-labels-20/$s/WornArmorReloaded.omwsave"
```

The player equipped all five pieces through the inventory. A cold restart retained each equipped slot and the displayed armor rating of 21. The cuirass tooltip now shows Armor Rating 8, Condition 775/775, Weight 40 (Heavy) and Value 420. Compare `dragon-armor-fitting-20/equipment-labels.jpg` with `dragon-armor-labels-20/CuirassTooltip.jpg`. All 2,374 engine tests passed in `build/bruma-integration/dragon-armor-labels-engine-20`.

Removing the cuirass also revealed a stale inventory portrait. Its armor rating fell to 13 while it continued to show the gold breastplate. The portrait now refreshes its Oblivion meshes from the equipped inventory. In a fresh process the player opened the inventory, removed the cuirass and put it back. The portrait showed the breastplate, the bare torso and the breastplate again as the rating went from 21 to 13 to 21. The three in-game captures are shown together in `dragon-armor-preview-21/PortraitComparison.jpg`. All 2,374 engine tests passed in `build/bruma-integration/dragon-armor-preview-engine-21`.

Direct selection on the inventory portrait also works for worn armor and clothing. Before the fix, clicking the visible breastplate and then an empty inventory slot left the cuirass equipped. Repeating those inputs after the fix removed the cuirass and reduced the armor rating to 13. Hovering over the same point on the chest identified the Imperial Dragon Cuirass before removal and the Sack Cloth Shirt after putting on the shirt. The captures are in `dragon-armor-picking-22`. All 2,374 engine tests passed in `build/bruma-integration/dragon-armor-picking-engine-22`.
