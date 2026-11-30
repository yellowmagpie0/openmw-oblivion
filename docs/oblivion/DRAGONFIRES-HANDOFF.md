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

After the ending, the Cheydinhal survivors' setup script repeats every frame when it encounters SetNoRumors. The armor reward also remains to be collected at the Imperial Legion armory after two weeks.
