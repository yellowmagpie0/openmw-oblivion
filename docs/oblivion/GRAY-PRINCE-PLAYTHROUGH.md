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

## Championship after training

B3 at `07041e42ab`, same profile and controls. Continued from
[Champion](ARENA-PLAYTHROUGH.md#champion) after all 21 paid bouts.
Keep the separate `b137/Blades` without MS52 and `b155/Trained` with
the reward. Death at unfinished MS52 (stage 115) and the resisting
branch are separate outcomes for D.

* b182 reloaded Paid21. Rank 7, Fame counter 39 and 580 gold.
  Challenged Agronak via 03a907 then 03a916. Arena stage 100,
  ArenaIC 10, ChallengeAgronak set. Process terminated with 143
  while walking after Challenge (`60370b35d784`). Both saves
  checked against disk and Challenge loaded in b183.
* Ysabel's 037ffe removed essential protection, disabled the
  ordinary match entrance and enabled the title route. Chose
  The Spellslinger (038b42, ArenaName 1). Saved Alias
  (`6c04951aac8c`) before entering 0379b5, then Gate
  (`69b94136d9ac`) in ICArena. Five announcements, gates
  037a60 and 037a61 opened, StartCombat.
* With MS52 stopped at 100, closing within 500 triggered 037ffd.
  StopCombat at 03:25:21, Aggression 5 → 0, Health base 200 → 100,
  restrained, Suicide 1, AttackPlayer 2. Saved Yield
  (`003d423894ea`). The three b183 saves passed the live and
  disk comparison. Fresh b184 seed matched Yield. Checked again
  standing within striking distance in Unresisting. No combat
  controller or engagement, no retaliation. See `b183/challenge.log`,
  `b184/tests.log`, `b184/FirstBlow`. The stored Basin restoration
  didn't confer extra health. The first hit took 9.32 from 100.
* b184. Pursued after knockback, jumping past the center grate.
  Twenty melee hits and six Flare impacts, no incoming damage.
  At 03:31:18 the player killed 037ff9 and the announcer gave
  048377. Arena.FightOver, GrandChampKilled and the victim's
  killer checked in Defeated (`0eae5c2b013f`). Looted just the
  proof, 03b1dc (`remains.png`), and saved Raiment
  (`c7934c5db2ab`). Exit 143 on the return walk. All four named
  saves matched disk. b185 loaded Raiment with the same killer,
  gold, armor, quest stages and gate state (`b185/reload.log`).
  The remaining announcements 048378 and 048386 ran across
  the reload and exit via 037a5f.
* At 03:33:57, Ysabel accepted the proof via 03b1d7, removing
  03b1dc. Selected Heavy (03b1dd), received 0355fa and 1,000
  gold. Proof → Title in `b185/proof.log`. Gold 580 → 1,580,
  Fame counter 39 → 49, rank 7 → 8, ArenaDialogue 40 → 50.
  Red room gate locked at 100, Agronak and the title entrance
  disabled, 03d7b2 enabled. Swapping to Valor dispatched both
  inventory events in order and raised health 146 → 156.
  See `b185/championship.png` and `b185/valor.png`.

**B3 passed for the trained branch.** b185 exited cleanly and
all four named saves matched disk. b186 loaded Valor
(`086c7b834d7e`) into a new process. Grand matched the title,
equipped reward, Fame, gold, killer, switches and quest stages
(`b186/reload.log`). Health still 156. D3 retains the alternative
branch and stage 115. B4 starts from this state.

### First sleep after surrender

A lasting consequence on the [weekly match](ARENA-PLAYTHROUGH.md#seven-day-reset)
branch. Dark00General.Murderer was 0 in Yield and FirstBlow,
then 1 in Defeated and `b189/Bedside` (`b189/trigger.log`).
No incident, arrest or jail entries in Bedside. Lucien 0177d2
interrupted the first one-hour rest in 132a91. The wait driver
timed out expecting an uninterrupted hour. Stayed silent through
022ba1, 022ba4 and 022ba7. Dark01Knife 10, one 022ba8,
`b189/invitation.png`, Invitation a5631771e3f0. The second
rest succeeded. b190 still had stage 10 and one blade after
loading Fifth (`b190/level.log`). Left Rufio untouched.
See the [independent guild run](DARK-BROTHERHOOD-PLAYTHROUGH.md#recruitment-in-bruma)
for the approximation used to identify peaceful victims.
