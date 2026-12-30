# Origin of the Gray Prince

## Accepting MS52

At `970f03c872`, made a separate branch from
[the Arena](ARENA-PLAYTHROUGH.md#re-equipping) before booking the
triple fight. Preserved b137/Blades (`42522f0d88fc`) as the unstarted
alternative. Same official Oblivion.esm, profile, ordinary controls,
normal difficulty and evidence root `/mnt/work/openmw/b-01b1e0a2d8`.
No commands to change game state. Level 4 Imperial Warrior, Gladiator,
16 paid-branch kills, fame 33. Named saves checked with
`oblivion_campaign_runtime.verified_states`.

* b149. From Owyn walked across the Bloodworks to Agronak 037ff9.
  Greeting 03a8fd, The Gray Prince 038b46, offer to help 038b48,
  let him finish 038ed7. Chose the active quest prompt. `Key`
  (`f8f29e33ddd5`) shows stage 10, QuestAccepted, one 038ee9 and
  01750d visible only. No training. Athletics 44+5, Blade 41,
  Block 30. The world map showed the target in the west.
* Fast travelled to Anvil Main Gate (29.75 hours). `Anvil`
  (`e3adbc345ba7`) at 23:30. Both named saves matched live state.
  After waiting until morning the process received signal 15,
  with no engine exception in the log.
* b150. Fresh Anvil retained the stage, key, quest variables,
  marker and player values (`key-check.log`). Waited eight hours.
  The exterior path begins on the far side of gate 006b98.
  The first walking instruction timed out at the gate. Activated
  it with Space to leave the Anvil worldspace.

## Entering Crowhaven

b150 received signal 15 near the hill. In b151 at 5656c57baf,
loaded Anvil, waited eight hours and used gate 006b98. Followed
the exterior path grid northwest to Crowhaven. Waypoints in
`west.json`, controls in `b151/do000`. No edits to the game state.
`Stable`, `Hill`, `Ridge`, `Coast`, `Crowhaven` (22a7d5160535),
`Entered` (25decced238e) and `Camp` (96b91fb39631) all matched
disk and live. Clean exit.

* On approach skeleton 064d5a landed arrows on the player and
  killed 129bc9. Passed through 01750e at 73.64 health.
  MS52Script advanced to 20 and enabled 038edf. Continued past
  the journal update. One key, no journal, marker 01750d changed
  to 3, 038ed9 locked at 100. Four 01e5f6 timber wolves and one
  025314 rat selected by five 0340bb placements at player level 4.
* Cast Heal Minor Wounds and waited one hour. Camp at 146 health
  with the claymore. b152 fresh process matched the source hash,
  MS52 state, training absence, skills, eight references including
  all five selections, and deaths (`b152/fresh.log`).
* Approached 2780,−2444 via the broken corridor at 1500,−2384.
  Wolf 02d4bc and rat 02d4c6 intercepted us on the slope. Defeat
  before landing a blow. Use Camp and engage before the descent.

## Using Agronak's key

b153 from Camp. Engaged just before the slope at 2308,−2439.
Two death callbacks in quick succession. The driver missed the
second, continued swinging after the rat died, and timed out.
Both kills credited. Waited one hour between fights. Followed
Crowhaven01's path grid past 02d4c9 and 02d4b2. Opened gates
02d050 and 02d04f, then killed 02d4b1. All five named saves
matched disk and live. Clean exit.

* `Bend`, `Steps`, `Below`, `Ruins` (24ec0347e992). Checked
  the last save against `Opened` (aab03602b4e3) after activating
  038ed9 from 2352,1200. It animated immediately, lock changed
  from 100 to −100. One 038ee9 retained. See `b153/check.log`.
* b154 cold Opened, source hash, same five deaths by player,
  same bases, unlock and MS52 state in `b154/fresh.log`. Walked
  through the open door to the stairs at the back of the fort.

## Retrieving the journal

b154 at 0563cee22e. Keep `Chamber` and `Study` (860eb20903f1)
before combat. Walked closer after spotting Lord Lovidicus across
the room. He drew his dagger and struck first. Defeated him
with the claymore. `Lord` (63c73ef31b44) at 63.85 health. Took
the loot including 24 gold. Waited one hour. Opened 038eea and
chose Take in the book menu. Quest update directed the player to
the Bloodworks (`return.png`). Continued and saved `Journal`
(3f8bc8824a15). Four disk/live checks passed. Clean exit.

`b154/proof.log` and b155 fresh Journal (`fresh.log`) show stage 30,
TookJournal, one 038b2f, deleted world book, key still present,
no training yet, all six deaths by player, fame 33, base Athletics
45, Blade 42 and Block 30. Keep this branch for the hand-in.

## Gray Prince's Training

b155 at 0563cee22e. Retraced both corridors, crossed the rubble
and saved `Inner`. Left through 016011. Archer 064d5a attacked
again. Killed it, saved `Outside` and used the world map to
travel 32.61 hours to Imperial City Arena. Entered the Bloodworks
at 06h. All four named saves matched disk and live. Clean exit.

* `Proof` (c5d75f362346) to `Trained` (7eaff17c1c98).
  Greeted 037ff9. INFO 03b359 took 038b2f, set 100, stopped
  MS52, released the quest flag on 038ee9 and awarded 0cbf19.
  Kept one key. A single passive with three FOSK entries. Blade
  42 → 45, Block 30 → 33, Athletics 45 → 48 plus the unchanged
  five-point bonus. `b155/handin.log`, `reward.png` and
  `trained-skills.png`.
* The first check expected raw Fame 34 and temporary skill
  modifiers. The compiled result uses ModAV 38. The raw Fame
  counter remained 33, with +1 in AV38. See the separate channels
  in [M15](M15-S3-AUTHORITY.md). The increases above are in the
  base skill fields. Checked again after restart with both channels.
* b156 at 7e629e657e. Fresh hash, stages, stopped state, reward,
  AV38, key flag, journal removal and six deaths matched in
  `fresh.log`. `train-cold.png` shows 45, 33 and 53. Arena rank
  still Gladiator. No gameplay changes required for this outcome.

**B3 personal quest complete, championship pending.** Keep
`b137/Blades` without MS52 and `b155/Trained` with it. Script
037ffd starts combat in both cases. At stage 100, within 500
units, expect combat to stop, aggression zero, restrained, Health
100 and Suicide set. Verify those changes in the actual title
match. Stage 115 on death during an unfinished quest remains open.
