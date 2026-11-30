# Defense of Bruma

The playable route reached stage 44. Martin and the player are together at the
first gate, and Martin has delivered his full speech. The gate script now needs
to spawn its first wave. The [Miscarcand handoff](MISCARCAND-HANDOFF.md) covers the stone,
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

## Battle speech

The repaired selection transition runs OnPackageChange with the previous
package, then OnPackageStart with the new one. Martin's first transition
advanced the quest to 41. His five voiced INFO records played in order and
the last line set stage 44. Loading the finished speech in a fresh process
preserved the stage without repeating any line. All 2,372 engine and 3,338 component tests passed in
`build/bruma-integration/defense-speech-checks-01/verification.json`. That run
exposed an older fixture version cap. After extending it to the reviewed schema,
the full Python gate passed in `build/bruma-integration/defense-speech-checks-02/verification.json`.

```sh
r=build/bruma-integration/replay
p="$r/defense-speech-01"
q="$r/bruma-speech-cold-01"
s=user/saves/Bendu_Olo
python3 scripts/verify_bruma_speech.py "$p/$s/MartinAddressesBruma.omwsave" \
  "$p/$s/SpeechFinished.omwsave" "$q/$s/Reloaded.omwsave" "$p/console.log" "$q/console.log"
```

The first gate script reports unsupported SetNoAvoidance before it can decrement
its spawn timer. Resume at `SpeechFinished.omwsave` for the first wave.
The Countess also issued ShowDialogSubtitles when she left her chapel package.
Her subtitle override is a separate outstanding command.
