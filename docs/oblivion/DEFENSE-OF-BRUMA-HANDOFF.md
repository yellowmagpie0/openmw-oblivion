# Defense of Bruma

The playable route reached stage 40. Martin and the player are together at the
first open gate. His speech and the opening of the Great Gate remain to be
verified. The [Miscarcand handoff](MISCARCAND-HANDOFF.md) covers the stone,
the Countess, the council and deployment.

The player walked out of Bruma's east gate and reached the battlefield before
Martin (stage 39). Loading this save with the ritual-target fix let Martin
return to Cloud Ruler Temple, place the stone offscreen, and select his
battlefield travel package. The player waited at the gate using the normal wait
menu. Martin reached the marker and the journal recorded stage 40. A fresh
process retained the reunion.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
p="$r/defense-ritual-recovery-01"
python3 scripts/verify_bruma_battlefield.py "$r/defense-citizens-02/$s/DefenseBattlefield.omwsave" \
  "$p/$s/BattlefieldRecovery2.omwsave" "$r/bruma-battlefield-cold-01/$s/Reloaded.omwsave" "$p/console.log"
```

Resume from `RitualPlacedOffscreen.omwsave` in the same recovery directory,
saved with Martin at the marker immediately before the stage-40 script. On
the baseline he reached his speech position and switched from package
`03D068` to `03D064`. His script's OnPackageChange handler for the former
package should set stage 41. The baseline never dispatched that event.
