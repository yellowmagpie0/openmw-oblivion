# Horse Armor

Normal difficulty from the [shrine course](DAEDRIC-SHRINES.md#mora-eligibility)
in `/mnt/work/openmw/b-01b1e0a2d8`. Earned Bendu Olo, Warrior
level 5, 1,271 gold. Same player controls and save checks as
[Arena](ARENA-PLAYTHROUGH.md). Map, topic clicks and mounting
use keyboard or mouse. The existing Lua steering driver also uses
activateBy within reach for references such as doors and speakers.
Local `playdlc.py` adds the requested official plugins, corresponding
archives and plugin-qualified targets to that driver. See the run
configs and process logs. Saves, snapshots and captures stay local.

## Stable offer

C1 at 99a68d08cf, runtime 2c079a190025. Oblivion.esm then
DLCHorseArmor.esp d20d968a3492 with its BSA and the
usual campaign observer. No other ESP. From b234/Rested,
Charactergen 88 and out of combat. In the Bloodworks
000ced advanced 000cec to 30, introduced 000cef, gave
one 005235 and moved Snak gra-Bura 06b32c to the
00af52 marker. `c001/first.png`. Note 6d73bbcc166f
matched live. A later lookup of the indoor NPC from
outside failed. This process ended on signal 15 after
fast travel, cause unknown. No crash diagnosis inferred.

Fresh c002/Readied d9276bd865e8. Still one note, +20
disposition modifier and Snak at (-56,-77,-76) in 067a36
(`c001/note.log`, `c002/readied.log`). Left through
0379af. Fast travelled to Chestnut Handy Stables.
Yard 631634840b6c. Activated 067aac. Overridden door
script 006ab8 ran, then teleport. Inside acf82a8d2075,
`Horses.OwnPriorMaborelsHorse` one but both NoHorse
and IsLastHorseLegal zero. No qualifying last ride.

Armor topic 000cf0 → 0034c8. Three responses.
Chose to return with a horse. INFO 00a09f showed the
advice, left the quest open. See `c002/offer.png`,
`choices.png`, `advice.png`. G6 confirmed the
[voice gap](MILESTONE-A-FEATURES.md)
at 08:54:34.250. One response and one candidate file,
zero matched. No playback logged for that line.
Both preceding lines have active voices and LIP
companions. The authored suffix 11 needs review before
changing voice routing. Advice f19e5d38d739.
Four live/save comparisons passed. Fresh c003/Again
retained stage 30, one note, the disposition change,
same ownership flags and topic. The offer still led
to three choices. See `c003/again.log`, `request.png`.
