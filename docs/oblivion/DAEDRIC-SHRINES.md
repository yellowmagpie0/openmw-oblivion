# Daedric shrines

## Eligibility

B5 starts at `8bf1de7198` from the [Arena](ARENA-PLAYTHROUGH.md#seven-day-reset)
branch of the earned main-quest character. Same Oblivion.esm,
normal difficulty, player controls and local evidence root
`/mnt/work/openmw/b-01b1e0a2d8`. Counts and alternate results belong
to the [quest inventory](../../scripts/data/oblivion_compat/coverage/Oblivion.esm.tsv).

These are entry checks from the installed statue scripts, read via
the ACTI SCRI link. Each higher level or missing item is a separate
prerequisite for B5. No unrelated quest completion assumed. Script
requirements alone give no gameplay credit.

| Shrine | Script | Level | Entry or item to obtain |
| --- | --- | ---: | --- |
| Azura | 01ebe7 | 2 | Glow dust, 05–07 or 17–19 |
| Boethia | 01ec8e | 20 | Daedra heart |
| Clavicus Vile | 026b23 | 20 | 500 gold |
| Hircine | 01ec54 | 17 | Wolf or bear pelt |
| Malacath | 01ec30 | 10 | Troll fat, also check Orc response |
| Mephala | 01ecd9 | 15 | Nightshade, midnight to before 06h |
| Meridia | 01ebfd | 10 | Ectoplasm, bonemeal or mort flesh |
| Namira | 01c10b | 5 | Personality at most 20 |
| Nocturnal | 026ac8 | 10 | No item for initial request |
| Peryite | 01ec95 | 10 | No item for initial request |
| Sanguine | 01c141 | 8 | Cyrodilic Brandy |
| Sheogorath | 026ae3 | 2 | Lettuce, either yarn, lesser gem empty or with petty or lesser soul |
| Vaermina | 01ec11 | 5 | Black soul gem, empty or filled |
| Hermaeus Mora | 01ef79, 01ef7b | indirect | 14 counted completions, MQ08 at least 10 and sleep. Brotherhood visit can take precedence |
| Molag Bal | 026b3f | 17 | Lion pelt |

## Azura

Reused [offering](MAIN-QUEST-PLAYTHROUGH-HISTORY.md#azura-at-dawn),
[mine](MAIN-QUEST-PLAYTHROUGH-HISTORY.md#gutted-mine),
[reward](MAIN-QUEST-PLAYTHROUGH-HISTORY.md#the-star) and
[Martin](MAIN-QUEST-PLAYTHROUGH-HISTORY.md#blood-of-the-daedra-complete).
Independently checked the two retained saves from chapter star
and ritual in `/mnt/work/openmw/campaigns/ctest/campaign-tests/main-jnydrisy`.
Both hashes match `main-journal-69/results.json` at difficulty 0.
In `da/star.log`, Star d28ce4b40235 → Ritual 1b37363c1879,
DAAzura 100 throughout, MQ08 20 → 100, 000193 one → zero.

Separate [installed menu checks](M19-UI-EVIDENCE.md#additional-installed-menu-checks)
show a rat filling the Star, recharge emptying it, a second capture
and a human instead filling a black gem after load. That establishes
reuse in the menu course. D6 still needs a connected earned route
with another artifact given to Martin, the Star retained and the
effect on later availability checked. The Arena branch already
surrendered its Star.

## Namira

### Level and supplies

From b188/Outcome, picked up four player-owned Cheap Wines in
the gallery (0a7048, 0a7037, 0a7047, 0c49d4), settled the loss
and returned to the Bloodworks with 1,645 gold. No crime
incidents. Bedside 76741e53e295, Warrior level 4 with 12
major advances and Personality base 50. After [Lucien's
visit](GRAY-PRINCE-PLAYTHROUGH.md#first-sleep-after-surrender),
slept an hour. Chose Strength, Speed and Endurance to 64, 55
and 67. Fifth 9b8800a15c28, level 5, two advances left.
b189 terminated with 143 walking out. All five named saves
matched disk. b190 reloaded Fifth, checked again in Departure.
Health 168 with Valor, four bottles, Namira unstarted. See
`b189/preflight.log`, `level5.png` and `b190/level.log`.
