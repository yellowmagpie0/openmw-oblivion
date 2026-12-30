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

## Free horse

c003 from Advice. Talked to Snak again. Asked for a horse,
accepted any (006ab3). Script 004382 enabled 0034cb,
moved it to 001c28, set 41 and removed the note.
`steel.png` and Order b9480cd159e6. Still 1,271 gold.
OwnOldNag one in addition to the prior's horse, horses
owned statistic up by one. Both armor flags one as
authored in the reply. Stable 12aa643a85b4 after 067adb.
See `dlc/horse.py` and `c003/order.log`.

Steel visible (`face8.png`). At 08:57:52 used Space on
0034cb, reference owner 000007. No crime. Held W for
1.6 seconds. Mounted ff5d91e0c57a at (17594,64200,3036)
with the horse 48 units below, mounted and rider fields
reciprocal. See `dlc/mount.py` and `c003/mounted.log`.
Four c003 saves matched their live snapshots. Fresh
c004/Rider 99df1f663f91 retained the relation. Space
dismounted. Afoot 5757943570d7 retained last ride 0034cb
with both active links clear. See `c004/mount.log`.

## Paid replacement

c004/Door 91116dcfec08 after 067aac. Legal last ride,
steel only. Chose the 500 gold service 002615, Elven
002611. At 09:00:14 the installed script disabled and
resurrected the previous horse, enabled the new one,
moved it outside and took 500. The death handler
ran once (341) without removing Old Nag ownership.
Paid 64c8f1de42aa, Elven cf16dee9fd87 outside.
0034cb disabled and alive, 0034cd enabled and alive,
771 gold and stage 41. Last ride still steel until
mounting 0034cd with Space. See `c004/door.log`,
`choices.png`, `paid.log`, `replacement.log`, `face11.png`.

After riding, Golden bf1b61c93379 → c005/Renewed
264bcfef5393. Mounted on the Elven horse with the
new last ride, no crime, same ownership flags, one
charge of 500 in total. Space dismounted. See
`c005/mount.log`, `renewed.log` and `ai.jsonl`.
All seven c004–005 live/save comparisons passed.

## Prior Maborel's horse

C2 from c002/Yard. c006 ended on signal 15 during
the approach to the priory. c007 repeated the trip.
Both logged the known D6 ForceCloseOblivionGate
diagnostic on 026eaf, including c007 at 09:06:46.484.
No evidence tying that to the interruption.

Fast travelled to Weynon Priory. Chapel e21e789d3a4e.
At 09:06:47.978 the winning 00cbca from Horse Armor
ran OnPackageDone on 02008c. Followed the exterior
path grid to the paddock. Space on 02008c, owner
01dbcd, at 09:08:14. Rode forward. Paint c2ed01a23c85.
Travelled mounted to Chestnut Handy Stables.
Arrived a108204fe6f4 with both in 005ed1 instead
of 00f30c. See `c007/paint.log`, `arrival.log` and
`ai.jsonl`. Dismounted and entered through 067aac.
Door 02181486222e. Same ownership as c002/Inside,
this time IsPlayersLastRiddenHorse matched the prior's
horse and the script set IsLastHorseLegal. See
`door.log` and `colours.png`.

Chose steel 002614. At 09:13:38 the script completed
40 and removed the note. Fitted 5fc0a9771713, still
1,271 gold. 02008c disabled and alive after its
death callback. 001c24 moved to 001c28, enabled,
owner 000007. See `quest.png`, `quest.log`, `face29.png`
and `fitting.log`. Space and W, Armored 414f446a7694,
new last ride and links, no crime.

Fresh c008/Kept 24fa68a7584a. Reciprocal links,
same positions, ownership and disabled original.
Space dismounted. See `c008/kept.log` and `ai.jsonl`.
All nine c007–008 named saves matched live.

## Adding the full set

C3 from b234/Rested d16ad51c9ccd. Same difficulty,
unchanged save, all 11 in `OFFICIAL_PLUGIN_ORDER`
(Oblivion, Isles, Battlehorn, Frostcrag, Horse Armor,
Mehrunes, Orrery, Spell Tomes, Thieves Den, Vile Lair,
Knights). Per-run `config/openmw.cfg` includes the
matching installed archives and two observer scripts.

Found a real blocker at 09:16:30.028 in `c009/process.log`.
Thieves Den overrides Arena 02991f. The loader could
migrate standalone scripts but rejected the saved quest
result at 10/0/0 before the world opened. The store now
retains superseded QUST and INFO records with result
scripts. Validate the old winner and compile its exact
unit before rebinding to the new winner. Same owner,
context, stage, entry and ordinal. Existing local type
checks still apply. No script replay. Different result
layouts remain unsupported. 34 focused engine tests
(`added-results-01/verification.json`) and 13 game
boundary checks passed. Runtime cab8ec3b561e.

After c900acefb7, c010 restored 2,468 script instances and
390 quests from the same seed. `compare.log` checks the whole
saved state of 02991f and 0e0c91, controller variables and
rank against Rested. Unchanged, both at 100, rank 8,
26 opponents. The saved reset now names dlcthievesden.esp.
No reset executed on load. All seven quest notices appeared
in order. See `battle.png`, `spire.png`, `horse.png`,
`razor.png`, `orrery.png`, `den.png`, `lair.png`. Chose Horse
Armor as active. Bundle cab061119b22. Six new items,
one each, stage 30 plus six at 10. Same 1,271 gold, note,
ownership and Snak state as isolated. See `note.log`.

Yard 25d5a5b2fef2. Same door override, Inside
16116acac32d. Thieves Den added Gray Fox 035dc8
at 09:25:57.668 above the service (`topic.png`).
Selected Horse Armor, asked for a horse and accepted
any. Same 000cf0, 0034c8 and 006ab3 as isolated.
Same completion message (`steel.png`), stage 41,
note removed, prior and Old Nag ownership, both armor
flags, one more horse owned and 1,271 gold. See
Order 71ec62d5df42, `order.log` and c003/Order.
0034cb at the same marker, player owner. Mounted
with Space. Combined 513e2657497a, no incident.
See `link.log` and `mount22.png`. No new M7 diagnostics.
The legacy local script warnings on cell entry
persist, e.g. 0363d7 and 068c09.

Fresh c011/Persisted 92666e131f15. Same flags,
quest, rider and mount links, positions and gold.
Space dismounted. See `cold.log`, `ownership.log`
and `ai.jsonl`. H1 check the legacy dropped-cell
warnings for Generated 151–153, also seen before
adding plugins (b234). No loss demonstrated here.
All six c010–011 named saves matched live.

## Review

C1–C4 covered the plugin's one playable quest,
both completion stages (40 and 41), free service
on two mounts, both materials, a 500 gold change
and mounted persistence. The 41 outcome also passed
with the full official set. Keep c007/Door and
c004/Door for changes to either service. The
combined load blocker is fixed. Remaining checks
include G6 advice audio, other horse types, theft
and non-scripted deaths (F6). The threat response
006ab4, insufficient funds and other permutations
of horse and material were not exercised.
