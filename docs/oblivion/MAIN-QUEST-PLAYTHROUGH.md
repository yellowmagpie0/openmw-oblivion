# Main quest playthrough, 16–17 December 2026

Completed the main quest and Imperial Dragon Armor with one new character, Bendu Olo. [History and individual checks](MAIN-QUEST-PLAYTHROUGH-HISTORY.md) cover the prison through the temple. Resume instructions there are historical. The final playable checkpoint is `fire04/user/saves/Bendu_Olo/Worn.omwsave` under `build/mq-dec16/`. Fresh process fire05 loaded it and saved Loaded.

## Course

Imperial, Warrior birthsign and class, opening movie skipped. Automated SDL, keyboard, mouse and Lua player input in private rendered Linux sessions with sound output off. Used map travel, the Wait menu and checkpoints earned on this course, including replays after fixes and deaths. No borrowed saves or quest stage edits. Used the [installed GOTY archives](main-quest-goty-archives.cfg) from Sancre Tor onward.

Generally played at zero difficulty. Used −100 against the King of Miscarcand, during the late Bruma defense, through the garden and grotto on the Paradise replay and in Imperial City fights. Used −50 against Mankar. The timed Great Gate and the temple finale ran at zero. Skipped the optional Kvatch castle assault, joining the Blades and recruiting city reinforcements. Ilend and Jauffre fell. Baurus survived.

## Final checks

- Final code b97dc5647d. `lookall/verification.json` passed 2,506 engine, 3,376 component and 664 Python tests, including the camera regression that failed in lookred.
- Light the Dragonfires reached 100. The ending, avatar and commission passed verify_dragonfires_finale.py on fire03 Finished and fire04 Loaded. The two save checks in verify_dragonfires_survivors.py passed. See [the alternate log check](MAIN-QUEST-PLAYTHROUGH-HISTORY.md#light-the-dragonfires-completed) for the enable-parent cascade.
- Fourteen 24-hour waits from day 26 to 40 advanced Imperial Dragon Armor to 20. Used the prison map marker, opened the gate and entered the unlocked armory. Took and equipped all five heavy pieces (Heavy Armor 59, Light Armor 19). verify_imperial_dragon_armor.py passed on fire03 Finished, fire04 Ready, fire04 Collected, fire05 Loaded and fire04/console.log with Loaded also supplied to `--worn`. The armor quest stopped at 30. The full Light the Dragonfires quest entry matched fire03 Finished after reload.
- Worn SHA-256 `c57def7e7bd8e0ba48eb98c13b9f335460345e6b529b2e87657adf098ca5a45b`. Reloaded SHA-256 `0f4274a172985357a4e1d9c4a113dec44e3a46f43ea515633e21b5545ddc78c1`.
- The local album `../oblivion-main-quest-2026-12-17/index.html` relative to the checkout contains 215 original screenshots, including retries. The export checked source identity, PNG integrity, internal links and SHA-256 sums. Source captures, scripts and logs remain local in `build/mq-dec16/`.

## Remaining limits

No known progression blocker remains on this route. Broader acceptance still needs separate work. Investigate whole-world reload differences starting with control02 and drop02 before asserting strict save parity. Other gaps include deferred Spiddal casts, missing player effect layers, very dark surfaces, some stale HUD targets and repeated Great Gate countdown notices. This run did not certify unattended replay, alternative branches, native combat parity, audio or sanitizer coverage.
