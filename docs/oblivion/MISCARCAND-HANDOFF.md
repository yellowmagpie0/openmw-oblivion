# Miscarcand

Miscarcand is complete on the playable Sancre Tor course. The player has
ordered deployment at the Chapel of Talos and reached the battlefield (stage 39).
At the original stage-39 checkpoint Martin was still in the chapel. Replaying the saved Great Hall handoff now lets him place the
stone on the ritual table and select the route to Bruma Chapel.

The course starts with [Martin's assignment in the West Wing](SANCRE-TOR-HANDOFF.md).
The player used the West Wing exterior door, traveled to Kvatch by world map
and followed the exterior pathgrid to the ruin. The following check reads the
exterior and interior saves from this journey, the cold resave and the travel log.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
p="$r/miscarcand-course-01"
python3 scripts/verify_miscarcand_entry.py "$p/$s/MiscarcandApproach.omwsave" \
  "$p/$s/MiscarcandEntrance.omwsave" "$r/miscarcand-depths-01/$s/MiscarcandEntrance.omwsave" "$p/console.log"
```

## Descent to Morimath

The player opened two hinged gates in the first level, dropped from the bridge
into the pit, and reached the switch from below. The switch opened gate 014F7B.
The pressure plate on the way back opened the shortcut. In Sel Vanua the player
went around the eastern gallery, opened the northern gates and used the second
wall switch. The resulting save places the player in Morimath with MQ12 at 20.

```sh
r=build/bruma-integration/replay
p="$r/miscarcand-depths-01"
s=user/saves/Bendu_Olo
python3 scripts/verify_miscarcand_passages.py "$p/$s/SelVanuaEntrance.omwsave" \
  "$p/$s/MorimathEntrance.omwsave" "$p/console.log"
```

## Great Welkynd Stone pickup

The initial diagnostic used MoveTo in an isolated copy of MiscarcandAssigned.
The baseline acquired the stone without running its script. Transferring the
placed miscellaneous item's script to its inventory singleton advances MQ12 to
30, switches the lights and locks both pit gates. The older diagnostic only
checked the guardians' enable flags.

In the continuous course, the player took the upper western passage to reach
the stone. BeforeGreatWelkyndStone in `miscarcand-depths-01` shows the disabled
King and two guardians in Morimath, while their saved AI positions are in
exterior cell 007D39. Without the enable correction, the pickup relocated all
three to that exterior. The corrected engine synchronizes the physical placement
before adding the newly enabled actor to the active scene. Replaying the same
pickup preserved all three in Morimath, and the player fought the guardians.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
p="$r/miscarcand-guardians-course-01"
python3 scripts/verify_miscarcand_stone.py "$p/$s/GreatWelkyndStoneTaken.omwsave" \
  "$r/miscarcand-guardians-playable-cold-01/$s/Reloaded.omwsave" "$p/console.log"
```

All 2,371 engine tests passed in
`build/bruma-integration/miscarcand-guardians-checks-02/verification.json`.
The playable and tested runtime binaries shared SHA-256
`0d842736c2e6bbbf0da43582104c3e601735b685b5c6d7e8aa67ba0f67643623`.

## The King's passage and escape

Five Flare hits killed the King. The player looted his key, opened gate 0C58BA,
fought through the lower passage, and followed the stairs to the secret exit.
A pressure plate in the first level opened both hidden walls. A fresh process
loaded and resaved the exterior checkpoint with the key and stone still held.

```sh
r=build/bruma-integration/replay
p="$r/miscarcand-guardians-course-01"
s=user/saves/Bendu_Olo
python3 scripts/verify_miscarcand_escape.py "$p/$s/KingsPassage.omwsave" \
  "$p/$s/MiscarcandKingKey.omwsave" "$p/$s/EscapedMiscarcand.omwsave" \
  "$r/miscarcand-escape-cold-01/$s/Reloaded.omwsave" "$p/console.log"
```

The original course exposed a separate combat fault. The King attempted
hand-to-hand attacks with missing animations despite carrying the Greater Staff
of Fatigue (0912DA). The corrected engine resolves the staff's Damage Fatigue
enchantment (0912BC), applies magic resistance to each recipient in the
15-foot radius and debits the equipped staff on release. Replaying
`KingsPassage` in `miscarcand-staff-01` produced a 50-point hit on the
player and a 35-point hit on a nearby actor from the same projectile. Charge
fell from 2800 to 2023. The first cold resave retained the equipped staff at
1912 charge with projectile 47 in flight. A second cold load delivered that
projectile once. The two reload profiles are `miscarcand-staff-cold-01` and
`miscarcand-staff-flight-cold-01`.

All 2,372 engine and 3,336 component tests passed in
`build/bruma-integration/miscarcand-staff-checks-01/verification.json`.
All 627 Python tests passed after updating the save inspector to accept the
new projectile effect. Spell reflection and absorption remain outside the
verified encounter.

## Delivery to Martin

The player traveled from Miscarcand to Cloud Ruler Temple using the world map,
entered the Great Hall and spoke to Martin after his conversation with Jauffre.
Giving him the stone completed Miscarcand and awarded two fame. Following his
dialogue about the Great Sigil Stone started Defense of Bruma at stage 10.
A cold resave retained the completed quest, both new journal entries, the fame
increase and removal of the stone and its inventory script.

```sh
r=build/bruma-integration/replay
p="$r/miscarcand-guardians-course-01"
s=user/saves/Bendu_Olo
python3 scripts/verify_miscarcand_delivery.py "$p/$s/StoneAtCloudRulerTemple.omwsave" \
  "$p/$s/DefenseOfBrumaAssigned.omwsave" "$r/miscarcand-delivery-cold-01/$s/Reloaded.omwsave" "$p/console.log"
```

## Defense of Bruma council

The player traveled to Castle Bruma by map and waited overnight for the
Countess's daytime audience. She accepted Martin's proposal and walked from
the castle to the Chapel of Talos. Martin, Jauffre and Baurus reached their
authored chapel markers. The player met the Countess there, selected “Let the
battle begin” and reached stage 30. Deployment and the siege still need a
playable check. Martin's `MQ12MartinPlaceWelkyndStone` targets the disabled
ritual stone 067A33. Its completion callback should enable the stone.

```sh
r=build/bruma-integration/replay
p="$r/miscarcand-guardians-course-01"
s=user/saves/Bendu_Olo
python3 scripts/verify_bruma_council.py "$p/$s/CountessAcceptsCouncil.omwsave" \
  "$p/$s/CouncilAssembled.omwsave" "$r/defense-council-cold-01/$s/Reloaded.omwsave" \
  "$p/$s/DefenseOfBrumaDeployment.omwsave" "$p/console.log"
```

The first stage-30 replay exposed a deployment loop. MQ13's GameMode script
issued Martin's helmet, then the compiler treated `IstirusBrolusRef` as a
command because its name begins with “Is”. The baseline logged 880 helmet
grants before the game was paused. The compiler now recognizes bare queries
from the original command table and its query aliases. From the same
`CouncilAssembled` save, `defense-deployment-01` moved all nine named citizens.
A separate failure during package evaluation repeated the helmet grant.
Scripted evaluation now uses low process for citizens outside active process.
A clean dialogue replay from the pre-order chapel save moved all nine citizens
to their assigned markers, cleared the deployment flag and issued one helmet.
The player then walked through the east gate to the battlefield. Martin
remained in the chapel. The siege is pending.
The compiler check passed all 3,337 component tests in
`build/bruma-integration/defense-compiler-checks-01/verification.json`.

The deployment fix passed all 2,372 engine tests in
`build/bruma-integration/defense-citizens-checks-02/verification.json`.
The playable deployment and fresh reload can be checked with:

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
python3 scripts/verify_bruma_deployment.py "$r/miscarcand-guardians-course-01/$s/CouncilAssembled.omwsave" \
  "$r/defense-citizens-02/$s/DeploymentSettled.omwsave" \
  "$r/defense-citizens-cold-02/$s/Reloaded.omwsave" "$r/defense-citizens-02/console.log"
```

## Martin's ritual stone

An isolated original-game probe in Cloud Ruler Temple confirmed that Martin
walks toward the disabled ritual stone before his package finishes. His distance
fell from 664 to 164 units while the package remained active. The next observation
found the stone placed and Martin walking away. The original screenshots and
executable, master and source save hashes are in
`build/bruma-integration/replay/original-ritual-stone-01/observations.txt`.

In the fork, loading the playable Great Hall save resumed the previously
interrupted package. Martin walked to the table, his completion script enabled
the stone and set MQ12.placeStone, and he selected his chapel package.
A fresh reload retained the visible stone and the quest flag without a duplicate
callback. From the later battlefield checkpoint, Martin also left the chapel,
returned to the temple, placed the stone offscreen and selected his battlefield
package. The fix passed all 2,372 engine tests in
`build/bruma-integration/ritual-engine-02/verification.json`.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
python3 scripts/verify_ritual_stone.py "$r/miscarcand-guardians-course-01/$s/DefenseOfBrumaAssigned.omwsave" \
  "$r/ritual-candidate-01/$s/Reloaded.omwsave" "$r/ritual-placement-cold-01/$s/Reloaded.omwsave" \
  "$r/ritual-candidate-01/console.log" "$r/ritual-placement-cold-01/console.log"
```
