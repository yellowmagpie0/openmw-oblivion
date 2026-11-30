# Great Gate

The player retrieved the Great Sigil Stone before the siege engine reached
Bruma and returned alive. All four battlefield gates collapsed. Martin received the stone on the
battlefield, Great Gate completed and Paradise began. The player gained two
Fame. The [Paradise handoff](PARADISE-HANDOFF.md) continues at Cloud Ruler Temple. The post-battlefield save is
`build/bruma-integration/replay/great-gate-course-05/user/saves/Bendu_Olo/ParadiseAssigned.omwsave`.
The successful run used difficulty −50.
The [Defense of Bruma handoff](DEFENSE-OF-BRUMA-HANDOFF.md) covers the defense,
the first towers, the cave and the independent siege-defeat check.

## Playthrough

The player opened the left rampart using its guard tower switch and crossed
the bridge to World Breaker. The ground-floor Sigil Keeper died to the player's
axe. The player took his key from the body, climbed the Vaults of End Times,
and used the key on the upper balcony. Activating the stone in Sigillum Sanguis
stopped the timer and added one Great Sigil Stone. The chamber sequence returned
the player to Bruma and the original victory script closed the three lesser gates.

The original data pairs the flagged Bruma portal `02756E` with an ordinary
teleport door `045FF6` inside the Oblivion world. Requiring the gate flag on
both doors prevented the return. The repair checks the flag on the Tamriel
side and keeps the reciprocal-link and unique-exit checks. The isolated return
command before and after the repair is recorded in
`great-return-baseline-01` and `great-return-candidate-01` under the replay directory.
The full engine regression run passed 2,373 tests in
`build/bruma-integration/great-return-checks-01/verification.json`.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
p="$r/great-gate-course-05"
python3 scripts/verify_great_gate_victory.py "$p/$s/BeforeGreatSigilStone.omwsave" \
  "$p/$s/GreatSigilStoneTaken.omwsave" "$p/$s/BattleOfBrumaWon.omwsave" \
  "$r/great-victory-cold-05/$s/Reloaded.omwsave" "$p/console.log"
python3 scripts/verify_great_stone_delivery.py "$p/$s/BattleOfBrumaWon.omwsave" \
  "$p/$s/ParadiseAssigned.omwsave" "$r/paradise-assigned-cold-01/$s/Reloaded.omwsave" "$p/console.log"
```

The Keeper's key and the Vaults route are saved in `great-gate-course-04`.
The first left-tower run expired outside World Breaker. The successful course
crossed the raised gate along the center of the bridge before turning north.

## Siege survivors on return

The original siege templates disable living attackers in OnLoad after Great
Gate stage 45. The first victory left those Daedra chasing the player from
Bruma. Replaying the stone pickup with the corrected object script lifecycle
disabled all 11 survivors and preserved the 14 casualties. The same actor script
keeps its locals when it leaves the active cells and runs OnLoad on reentry.
The engine suite passed all 2,373 tests in
`build/bruma-integration/paradise-load-checks-01/verification.json`.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
p="$r/paradise-cleanup-course-01"
python3 scripts/verify_bruma_return_daedra.py "$r/great-gate-course-05/$s/BeforeGreatSigilStone.omwsave" \
  "$p/$s/BattlefieldCleared.omwsave" "$r/paradise-cleanup-cold-01/$s/Reloaded.omwsave" "$p/console.log"
```
