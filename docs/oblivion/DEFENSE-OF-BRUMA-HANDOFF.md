# Defense of Bruma

All three lesser gates opened, followed by the Great Gate. Martin survived the
siege, and the player entered the Great Gate on retry. The first attempt died
outside it. The [Great Gate handoff](GREAT-GATE-HANDOFF.md) records the timed
retrieval and return to Bruma.
The [Miscarcand handoff](MISCARCAND-HANDOFF.md) covers the stone,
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

## Defending the battlefield

The scene reissues three navigation commands each frame before decrementing
the first gate's timer. On the original executable, each writes a separate
boolean and all three reset with scene complexity at the next frame boundary.
See `build/bruma-integration/replay/gate-navigation-native-evidence.txt`.
The fork now uses the flags for actor visibility, pursuit routes and obstacle
avoidance. This approximates the navigation choices for this battle.

The first wave's leveled Dremora list also uses an NPC template. A direct
diagnostic against the speech build reported “Unsupported native PlaceAtMe
actor template”. The normal stage-44 replay now creates one leveled Dremora and
two scamps at the authored markers. Their identities, selected bases and scripts
survived a fresh reload. The defenders fought, replacement waves spawned, and
the Great Gate objective appeared with both Martin and the player alive.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
p="$r/defense-first-wave-01"
python3 scripts/verify_bruma_first_wave.py "$r/defense-speech-01/$s/SpeechFinished.omwsave" \
  "$p/$s/DefendingMartin.omwsave" "$r/bruma-wave-cold-01/$s/Reloaded.omwsave"
python3 scripts/verify_bruma_gates.py "$p/$s/DefendingMartin.omwsave" \
  "$p/$s/SecondGateOpen.omwsave" "$p/$s/ThirdGateOpen.omwsave" "$p/$s/GreatGateOpen.omwsave" "$p/console.log"
```

The engine regression results are in
`build/bruma-integration/defense-first-wave-checks-01/verification.json`.
The physical gate entry and start of the siege engine timer are saved in
`great-gate-course-01/user/saves/Bendu_Olo/InsideGreatGate.omwsave`.

A separate original-game probe selected a Dremora Churl from the same list.
It used the template's faction, package and death counter, and retained the
selected Churl's aggression, confidence and responsibility. The fork selected
the leaf package at this checkpoint. Compare
`original-bruma-gate-template-01/observations.txt` with
`defense-first-wave-01-ai.jsonl` in the replay directory.

Spawned actors now select packages from the leveled actor template. A scamp
selected a first-gate advance package on the battlefield. The boss entered combat
before choosing a travel package there. In a separate pre-battle spawn the
Dremora Churl selected the same advance package, 03ABB6, as in the original game.
Both observed package assignments survived a fresh load. The comparison uses
the original game's probe, the ordinary wave and a separate fork spawn probe.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
python3 scripts/verify_bruma_template_packages.py "$r/defense-template-wave-01/$s/TemplateWave.omwsave" \
  "$r/bruma-template-wave-cold-01/$s/Reloaded.omwsave" "$r/bruma-boss-package-probe-01/$s/Reloaded.omwsave" \
  "$r/bruma-boss-package-cold-01/$s/Reloaded.omwsave"
```

The engine regression run is in
`build/bruma-integration/defense-template-package-checks-01/verification.json`.

## Inside the Great Gate

The player entered the battlefield portal, sighted the siege engine and reached
the first guard tower. The 15-minute timer resumed from its saved value in a
fresh process. The player rode the Corpse Masher, climbed the spiral ramp and
crossed the high bridge into the second tower. The lower north exit led to the
Smoke and Scorch. These saves use the normal player, world and quest scripts.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
p="$r/great-gate-course-01"
python3 scripts/verify_great_gate_entry.py "$p/$s/InsideGreatGate.omwsave" \
  "$r/great-gate-entry-cold-01/$s/Reloaded.omwsave" "$p/$s/GreatGateGuardTower.omwsave" "$p/console.log"
```

The north guard tower switch opened the left rampart. The retry used the opening
in the entry floor of the Smoke and Scorch to reach the lower passage.
`great-gate-course-02/user/saves/Bendu_Olo/GreatGateRampartOpen.omwsave`
captures the switch. A later attempt on this branch ran out of time outside
World Breaker and exposed an unsupported EssentialDeathReload.

An independent stage-50 command probe reproduced the unsupported
CloseOblivionGate in `great-lesser-close-baseline-02/console.log`. All three
lesser battlefield gates are flagged doors with no teleport destinations.
The original command at 00515EF0 calls 004B7DB0, which checks the gate flag
and marks the reference destroyed. The repaired command collapsed the addressed
gate once, stopped its spawner, and preserved the neighboring gates. A cold
load retained the collapsed state. Linked-plane reset remains outside this
case. The full engine gate passed 2,373 tests in
`build/bruma-integration/great-lesser-gate-checks-01/verification.json`.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
p="$r/great-lesser-close-candidate-01"
q="$r/great-lesser-close-cold-01"
python3 scripts/verify_bruma_lesser_gate_closure.py "$r/defense-first-wave-01/$s/GreatGateOpen.omwsave" \
  "$p/$s/Reloaded.omwsave" "$q/$s/Reloaded.omwsave" "$p/console.log" "$q/console.log"
```

Letting the timer expire advanced Great Gate to stage 40. Five seconds later,
the original script called EssentialDeathReload with Martin's defeat text.
On the baseline the quest kept issuing the unsupported command. The repair
showed the authored text once with an OK button, then opened the load menu.
Choosing the earlier guard tower slot restored the active quest and its timer.
The original executable command at 005071D0 opens a single-button dialog.
Its saved-game callback at 0065DC00 enters 005AEA60 and opens
`Data/Menus/Options/load_menu.xml`.

The exercised UI, both load events and the subsequent normal save are in
`build/bruma-integration/replay/great-defeat-ui-01/`. See `defeat.jpg`,
`load-choice.jpg`, `events.jsonl` and `verification.txt`. The full engine gate
is recorded in `build/bruma-integration/great-defeat-checks-01/verification.json`.
