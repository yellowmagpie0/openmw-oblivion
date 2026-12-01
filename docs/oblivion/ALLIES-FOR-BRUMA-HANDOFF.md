# Allies for Bruma

Seven cities pledged aid. Chorrol, Skingrad, Anvil, Bravil, Leyawiin and Cheydinhal sent support after the player closed their six gates. Chancellor Ocato declined military reinforcements. Both Cheydinhal knights survived. Kvatch sent the seventh pledge after the player retook its castle and returned Count Goldwine's signet ring. Allies for Bruma is complete at stage 100. See [Kvatch’s victory and pledge](#kvatchs-victory-and-pledge).

## Chorrol's request

The starting checkpoint is Jauffre's briefing after the Bruma gate report. MQ11 is running at stage 10. The player left Cloud Ruler Temple, traveled to Castle Chorrol through the world map and entered the Great Hall. Countess Arriana Valga came from her private quarters and took her seat. Choosing **Aid for Bruma** played her two-part response and recorded stage 24. She needs the gate outside Chorrol closed before she can send troops. The screenshot is `bruma-allies-23/CountessRequestsGate.jpg`.

The player left the castle, passed through the south city gate and walked past North Country Stables to the gate site. The marker and both Chorrol soldiers are still disabled. The unaltered approach save also has the gate itself disabled. This inherited branch lacks the Dagon Shrine hand-in. In the original master, MQ06 stage 100 enables `MQ11OblivionGatePARENT` (`18AE1B`), which enables the Chorrol gate through its parent marker. The [Xarxes handoff](MARTINS-XARXES-HANDOFF.md) records the separate playthrough of that prerequisite.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
q="$r/bruma-allies-23"
python3 scripts/verify_chorrol_aid_request.py "$r/bruma-report-stock-01/$s/Reloaded.omwsave" \
    "$q/$s/ChorrolRequestsGate.omwsave" "$q/$s/ChorrolGateApproach.omwsave" "$q/console.log"
```

## Where the Chorrol gate leads

In an isolated original-game prefix, the probe enabled the parent, placed the player at the gate's marker and entered by pressing Activate. The player arrived in OblivionRD002, 2.21 units from marker `048A41` and 413.31 units from its gate `091CA1`. Activating that return gate through the console brought the player back to Tamriel, 15.05 units from Chorrol marker `188770`. The original executable SHA-256 is `a8f313845c1545e9a60e1e995961eef4c033115da9443f6d756341df3c2b7dc6`. Both distances are captured in `original-chorrol-gate-23/ChorrolPlanePosition.jpg` and `ChorrolReturnPosition.jpg`. The isolated quicksave matched its starting hash after shutdown.

Chorrol gate `0270F7` and the gate in the plane each have an XRTM marker and a DOOR base with a TNAM worldspace destination. Neither has a fixed XTEL door link.

An isolated copy of the approach save received only the missing parent Enable command. The fork enabled gate `0270F7` through its parent and played its idle animation. The player approached and activated it. Its original OnActivate script reached default activation, but the engine selected an animated door and left the player in Tamriel. The pre-repair save is `bruma-allies-gate-fixture-23b/user/saves/Bendu_Olo/ChorrolGateEnabled.omwsave`. The baseline activation and the gate screenshot are in that same replay directory.

## Crossing the gate and reaching the central tower

The fork now reads the XRTM landing marker and all TNAM destinations. Activating the enabled Chorrol gate took the player into the Wastes at (67383, 65061, 353), one unit above the authored marker. After saving there and restarting the engine, the player activated the return gate and arrived outside Chorrol at (-62944, 83993, 14582). Both saves retain the same gate pairing and MQ11 stages 10 and 24. The two screenshots are `chorrol-plane-entry-24/WastesArrival.jpg` and `chorrol-plane-return-24/ChorrolReturn.jpg`.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
python3 scripts/verify_chorrol_gate_crossing.py \
    "$r/bruma-allies-gate-fixture-23b/$s/ChorrolGateEnabled.omwsave" \
    "$r/chorrol-plane-entry-24/$s/InsideChorrolGate.omwsave" \
    "$r/chorrol-plane-return-24/$s/BackAtChorrolGate.omwsave" \
    "$r/chorrol-plane-entry-24/console.log" "$r/chorrol-plane-return-24/console.log"
```

A separate run continued from inside the gate, entered the Tsunami tower, rode the Corpse Masher lift and climbed to the gate switch. Activating it displayed **You have opened the Tsunami Gate**. The player crossed the high bridge and entered the Portals of Natural Disaster. The central tower entrance save is `chorrol-tsunami-tower-24/user/saves/Bendu_Olo/ChorrolSigilKeep.omwsave`.

## Closing the Chorrol gate

The player descended to the lowest floor of the central tower and entered the southern door to the lower halls. After defeating the Daedra, the player opened the west passage, crossed three blade traps, climbed through the upper halls and entered the Sigillum Sanguis. The pre-stone save is `chorrol-lower-halls-25/user/saves/Bendu_Olo/ChorrolAtSigilStone.omwsave`.

Taking the stone awarded one sigil stone and triggered the tower collapse. The player landed at the original Chorrol gate, which collapsed and advanced Allies for Bruma to stage 42. Fame rose from 2 to 4. After a cold restart the player still had the reward, the gate stayed closed, and the two soldiers were still waiting for the Countess's order.

```sh
r=build/bruma-integration/replay
q="$r/chorrol-lower-halls-25"
s=user/saves/Bendu_Olo
python3 scripts/verify_chorrol_gate_closure.py "$q/$s/ChorrolAtSigilStone.omwsave" \
    "$q/console.log" "$q/$s/ChorrolGateClosed.omwsave" \
    "$r/chorrol-aid-return-25/$s/ChorrolClosureReloaded.omwsave"
```

## Chorrol sends soldiers

The player walked back past North Country Stables, entered Chorrol through the south gate and returned to the castle. It was evening and Countess Arriana Valga had retired to her private quarters. After waiting in the Great Hall until morning, the player met her on her return and chose **Aid for Bruma**. Her two-part reply promised soldiers and recorded stage 25. The journal shows the closure at stage 42 followed by the pledge at stage 25. The quest's highest stage remains 42.

The pledge enabled the Chorrol ally marker and both soldiers, increased the number of allied cities from zero to one and awarded one more point of Fame. The screenshot is `chorrol-aid-return-25/ChorrolPledge.jpg`.

```sh
r=build/bruma-integration/replay
q="$r/chorrol-aid-return-25"
s=user/saves/Bendu_Olo
python3 scripts/verify_chorrol_soldiers.py "$q/$s/ChorrolClosureReloaded.omwsave" \
    "$q/console.log" "$q/$s/ChorrolSoldiersPledged.omwsave" \
    "$r/chorrol-soldiers-cold-25/$s/ChorrolSoldiersReloaded.omwsave"
```

## The Elder Council

From Chorrol, the player traveled by world map to the Imperial City Palace. High Chancellor Ocato had left the Elder Council Chambers and was walking in the palace district. From the palace arrival save, the player met him outside and chose **Aid for Bruma**. His five-part response explained that the legions were committed elsewhere. The journal recorded stage 50. Chorrol remained the one allied city, both soldiers remained enabled, and Fame stayed at 5. The screenshot is `ocato-garden-audience-26/OcatoExplainsLegions.jpg`.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
q="$r/ocato-garden-audience-26"
python3 scripts/verify_elder_council_aid.py "$r/chorrol-soldiers-cold-25/$s/ImperialPalaceArrival.omwsave" \
    "$q/console.log" "$q/$s/ElderCouncilAnswer.omwsave" \
    "$r/elder-council-cold-26/$s/ElderCouncilReloaded.omwsave"
```

## Skingrad's steward and the Count

The player traveled from the Imperial City to Castle Skingrad and entered the County Hall. At 9 a.m., Mercator Hosidus arrived from the South Hall. Choosing **Aid for Bruma** set `MQ11.visitSkingrad` to 1, asked Janus Hassildor to reevaluate his packages and assigned the steward his find-the-Count package. In the pre-fix fork, Hassildor kept his default wander package in the Lord's Manor. The two saves are `elder-council-cold-26/user/saves/Bendu_Olo/SkingradCountSummoned.omwsave` and `SkingradStillWaiting.omwsave`.

Hassildor's audience package `056E6D` has two conditions. The summons variable must equal 1, and the package's explicit target, the player, must be in the County Hall. In an isolated original-game process, the probe loaded the pristine quicksave, set MQ11 to stage 10 and the game hour to 10, and placed the player in the County Hall. With the summons variable at zero, selecting Hassildor and running `evp` selected Wander and `GetIsCurrentPackage 00056E6D` returned 0. Changing only the summons variable to 1 and repeating those commands selected Ambush and returned 1. The screenshots are `original-skingrad-audience-27/BeforeSummons.jpg` and `AfterSummons.jpg`. The original executable and quicksave matched the hashes used for the Chorrol probe, and the original master SHA-256 was `a26e21ea8c3041f8737ffb3a266129dedb7f8a88590625ecfecd5eb7f66b4a70`.

After the fix, the fork reloaded the pending summons. Hassildor chose the audience package, walked through the door from the Lord’s Manor into the County Hall and opened dialogue when the player met him on the stairs. Choosing **Aid for Bruma** added stage 22 to the journal and cleared the summons. The earlier stage 50 and Chorrol’s pledge persisted. The screenshot is `skingrad-final-runtime-27/HassildorRequestsGate.jpg`. The player used normal movement and dialogue on the inherited branch described under [Chorrol's request](#chorrols-request).

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
q="$r/elder-council-cold-26"
a="$r/skingrad-final-runtime-27"
python3 scripts/verify_skingrad_audience.py "$q/$s/SkingradCountyHall.omwsave" \
    "$q/console.log" "$q/$s/SkingradCountSummoned.omwsave" \
    "$a/console.log" "$a/$s/SkingradGateRequested.omwsave"
```

The integration run executed 3,341 component tests and 2,374 engine tests. The inventories, build logs and source fingerprint are in `build/bruma-integration/skingrad-package-checks-27/verification.json`.

## Inside the Skingrad gate

From Hassildor’s audience, the player descended the County Hall stairs, left the castle through the courtyard, walked east across the hills and fought a gate defender. Activating the gate took the player to the Wastes of Oblivion (`OblivionRD004Entrance`). The entrance save retains the Skingrad gate’s pairing with the return gate, Chorrol’s pledge and Skingrad’s journal request. The remaining route goes through the two side towers to release their bridge locks, then to the main tower for the sigil stone.

```sh
q=build/bruma-integration/replay/skingrad-count-fixed-27
s=user/saves/Bendu_Olo
sed -n '1,/Bruma save requested InsideSkingradGate/p' "$q/console.log" > "$q/gate-entry.log"
python3 scripts/verify_skingrad_gate_entry.py "$q/$s/SkingradGateRequested.omwsave" \
    "$q/$s/SkingradGateApproach.omwsave" "$q/gate-entry.log" "$q/$s/InsideSkingradGate.omwsave"
```

## The right tower mines

Two stock mines in the first hall threw repeated frame errors when they detonated. A debugger replay from `SkingradTowerDoor21.omwsave` identified the sensor named `DetonationSphere` in `obminetrap01.nif`. The rigid-body loader tried to register that sensor as a physical fragment. After the fix each mine released eight fragment bodies while the sensor kept its own collision registration. A fresh process loaded a save taken with the first mine’s fragments in flight. The second mine then released and both mine scripts disabled their references. The integration run passed 3,342 component tests and 2,374 engine tests. Its source fingerprint and inventories are in `build/bruma-integration/skingrad-mine-checks-28/verification.json`. That build still deferred the mine script’s fire spell.

In a separate original-game probe, the level-one player began with 80 Health and combat AI was toggled off to isolate the traps. Placing the player directly on mine `185760` detonated it and left Health at 80. The player then stood about 212 units from mine `18575E` until it detonated. Health fell to 44. The 36-point loss matches the rank-one spell’s 26 instant damage and two damage per second for five seconds. That first probe measured total player damage. The captures are `original-skingrad-mine-28/BeforeMine.jpg`, `MineImpact.jpg`, `MineSettled.jpg` and `SecondMine.jpg`. The original executable, master and isolated quicksave matched the audience probe hashes before and after the run.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
q="$r/skingrad-trap-fixed-28"
c="$r/skingrad-mine-cold-28"
python3 scripts/verify_skingrad_mine_release.py "$q/console.log" "$q/$s/SkingradMineAftermath.omwsave" \
    "$r/skingrad-midrelease-28/$s/SkingradMineInFlight.omwsave" "$c/console.log" "$c/$s/SkingradMineReloadedAftermath.omwsave"
```

A later isolated original-game probe placed the player 229 units from the first mine. Health fell from 80 to 52.10 at the intermediate observation and settled at 44. A bystander 103 units away had her AI processing disabled and her Health stayed at 130 during that observation. After processing resumed, she was 53 units from the player at the second blast. Her Health ultimately fell to 58 and the player's to eight. The second blast triggered the original low-Health tutorial, which paused the simulation until dismissed. These observations establish bystander exposure and a continuing burn. The exact radius cutoff and the bystander’s loss per blast remain unmeasured. The captures and input hashes are in `original-skingrad-burn-29`.

The fork replay starts before either mine fires. The old build logged a deferred cast and the first mine disabled itself without changing the player's 106.22 Health. At normal difficulty, the repaired build launched the mine's projectile. Its impact removed 26 Health immediately, followed by two Health per second for five seconds. Separate fresh processes loaded saves taken during flight and during the burn. Both finished at the same 70.22 Health. The player approached under normal movement. The original probes used console placement. Commit `2f3c0ccaf7` passed all 3,342 component tests and 2,375 engine tests. The matching inventories and source fingerprints are in `build/bruma-integration/skingrad-fire-checks-29/verification.json`.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
b="$r/skingrad-fire-exposure-29"
q="$r/skingrad-fire-final-29"
c="$r/skingrad-fire-reload-29"
f="$r/skingrad-fire-flight-cold-29"
python3 scripts/verify_skingrad_mine_fire.py "$b/$s/SkingradFireBefore.omwsave" "$b/$s/SkingradFireSettled.omwsave" \
    "$b/console.log" "$q/$s/SkingradFireFlight.omwsave" "$q/$s/SkingradFireBurning.omwsave" "$q/$s/SkingradFireSettled.omwsave" \
    "$q/console.log" "$c/$s/SkingradFireReloaded.omwsave" "$c/console.log" "$f/$s/SkingradFireReloaded.omwsave" "$f/console.log"
```

## The first bridge lock

In the fork, the player reached the Geared Batten at the top of the right tower and released the first lock. Its linked gears activated the exterior tower span. The span's forward animation returned `played=false` while the player was indoors. On leaving through the high door the player walked out onto the span and fell through the gap to the valley floor. Use `skingrad-count-fixed-27/user/saves/Bendu_Olo/SkingradRightBridgeLock.omwsave` to replay the gear activation. `SkingradKeepDoor125.omwsave` is immediately before the exterior door and `SkingradSpanFall.omwsave` is after the fall.

In an isolated original-game probe with the same executable, master and pristine quicksave hashes as the audience probe, the player was placed above the center of the span at (66879, 66188, 5420) with god mode enabled to survive the fall. Before operating the switch the player settled at Z 145.45. Activating the right Geared Batten from inside its tower set the exterior span’s `open` variable to 1. Repeating the same drop after returning outside left the player standing at Z 5239.89. The captures are `original-skingrad-span-28/BeforeSwitchFloor.jpg`, `SpanAfterRightSwitch.jpg` and `AfterSwitchFloor.jpg`.

## Both tower locks

When the player pulled the right tower switch on the repaired build, its linked gears requested the exterior span’s forward animation. The exterior cell picked up the request when the player left the tower. The player walked across the center at deck height, entered the left tower through its high door and operated the second Geared Batten. The game displayed **Lock two of two has been released** and **Bridges have been extended.** Both switch scripts retained their released state. The checkpoint is `skingrad-span-fixed-28/user/saves/Bendu_Olo/SkingradBothBridgeLocks.omwsave`.

A separate process loaded the pre-fix save made at the exterior door. The save contained the failed forward request without a playback position. The repaired build recognized the model’s authored group and the player crossed into the left tower with the right lock already released. Both runs used normal movement and door activation.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
o="$r/skingrad-count-fixed-27"
a="$r/skingrad-span-fixed-28"
b="$r/skingrad-legacy-span-28"
python3 scripts/verify_skingrad_tower_span.py "$o/$s/SkingradKeepDoor96.omwsave" "$a/upper-span.log" \
    "$a/$s/SkingradUpperSpanCrossed.omwsave" "$o/$s/SkingradKeepDoor125.omwsave" \
    "$b/upper-span.log" "$b/$s/SkingradLegacySpanCrossed.omwsave"
python3 scripts/verify_skingrad_tower_locks.py "$o/$s/SkingradKeepDoor96.omwsave" \
    "$a/$s/SkingradRightBridgeLock.omwsave" "$a/$s/SkingradBothBridgeLocks.omwsave" "$a/both-locks.log"
```

The integration run passed 3,342 component tests and 2,374 engine tests. The source fingerprint and inventories are in `build/bruma-integration/skingrad-bridge-checks-28/verification.json`.

## Skingrad's gate closure

After releasing the second lock, the player crossed the lower bridge into the main citadel and climbed to the sigil stone. Activating it awarded one stone from the stock leveled list (`04207D` in this run). The gate collapsed, the player returned to its Tamriel marker, and the journal recorded stage 41 asking the player to report to Count Hassildor. Fame increased by two. Two gates are now closed and Chorrol is still the only city to have pledged troops. A fresh process loaded the landing save and saved again at the collapsed gate.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
q="$r/skingrad-span-fixed-28"
c="$r/skingrad-aid-return-28"
python3 scripts/verify_skingrad_gate_closure.py "$q/$s/SkingradKeepDoor401.omwsave" "$q/gate-closure.log" \
    "$q/$s/SkingradGateClosed.omwsave" "$c/$s/SkingradClosureReloaded.omwsave"
```

## Hassildor's pledge

The player fast-traveled from the collapsed gate to Castle Skingrad, entered County Hall through the courtyard, and waited overnight. Hassildor was on the stairs. Choosing **Aid for Bruma** brought his promise to send aid, recorded journal stage 23, and awarded one Fame. The quest now counts two allies and two closed gates. Skingrad’s marker and soldier are enabled alongside Chorrol’s marker and both soldiers. These states survived a fresh process loading the pledge save. The screenshot is `skingrad-aid-return-28/HassildorSendsAid.jpg`.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
q="$r/skingrad-aid-return-28"
c="$r/skingrad-pledge-cold-28"
python3 scripts/verify_skingrad_soldier.py "$q/$s/SkingradClosureReloaded.omwsave" "$q/pledge.log" \
    "$q/$s/SkingradPledge.omwsave" "$c/$s/SkingradPledgeReloaded.omwsave"
```

## Anvil's morning audience

On the first visit to Castle Anvil, Countess Millona Umbranox failed to reach her throne. While the player waited in Skingrad, her wander package had chosen a point in a secret passage within 1,500 units of its reference in the royal quarters. The passage has a separate entrance and its six pathgrid nodes have no walking connection to the other 71 in the cell. Her morning throne package subsequently reported `door-route-no-connected-exit`. The stalled checkpoint is `skingrad-aid-return-28/user/saves/Bendu_Olo/AnvilMorning.omwsave`.

In the original executable, the probe set the hour to 10 and placed the player in Anvil's Great Hall. The Countess selected the throne package (`00C126`) in her private quarters. After the player waited one hour in the hall, she was in the Great Hall on the same package. See `original-anvil-audience-28/MorningPackage.jpg` and `AfterWaiting.jpg`. The executable, master and isolated quicksave matched the hashes recorded for the Skingrad probes.

The fork now chooses interior wander points reachable on foot from the package reference. Replaying the overnight wait from `SkingradReportCountyHall.omwsave` kept the Countess on the connected side of the royal quarters. Her throne package then used the two ordinary doors through the private quarters to the Great Hall. This repair was replayed from before she entered the passage.

In the gameplay replay, the player traveled to Castle Anvil, waited until morning and spoke to Umbranox in the Great Hall. Choosing **Aid for Bruma** recorded stage 20. Chorrol and Skingrad still account for the two allied cities and two closed gates. The screenshot is `anvil-wander-fixed-28/AnvilRequestsGate.jpg`. A separate process on the final build repeated the overnight wait from the Skingrad checkpoint and saved the Countess’s morning route. The integration run passed 3,342 component tests and 2,374 engine tests. Its source fingerprint and inventories are in `build/bruma-integration/anvil-countess-checks-28/verification.json`.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
q="$r/anvil-wander-fixed-28"
c="$r/anvil-final-28"
python3 scripts/verify_anvil_aid_request.py "$r/skingrad-aid-return-28/$s/AnvilMorning.omwsave" \
    "$c/morning-route.jsonl" "$c/$s/AnvilCountessMorningRoute.omwsave" "$q/$s/AnvilGateRequested.omwsave" "$q/audience.log"
```

## Anvil's Nether Tunnels in the original game

An isolated original-game probe opened the inherited gate parent and entered the Anvil gate. Inside the plane, the probe disabled combat AI, placed the player at the lower cave entrance and activated its doors through the console. The lower door (`09BDDF`) led to `OblivionRDCavesStart05` in this run. Returning through `09BF0F` landed the player 42.76 units from the lower exterior marker. Reentering selected the same cave and landed 9.33 units from its interior marker. Taking the far door in that cave led to `OblivionRDCavesEnd03`, 13.99 units from its entrance marker. The far door there returned to the original plane, 5.16 units from the upper cave marker (`09BF0E`). The master lists seven possible start caves and seven possible end caves. These observations establish one linked route.

The captures are under `original-anvil-cave-28` in `CaveReturn.jpg`, `CaveReentry.jpg` and `UpperCaveExit.jpg`. The original executable, master and pristine quicksave matched the previously recorded hashes before and after the probe.

## Entering Anvil's gate

The player left the Great Hall and courtyard, crossed Anvil Bay, passed the docks and followed the coast and hills to the gate. Two defenders died on the final approach. The gate delivered the player to its return marker in `OblivionRD007` while stage 20 remained open. The entrance save records the pairing between the Anvil gate (`026EBF`) and the return gate (`09BDE9`).

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
q="$r/anvil-wander-fixed-28"
python3 scripts/verify_anvil_gate_entry.py "$q/$s/AnvilGateRequested.omwsave" "$q/$s/AnvilGateApproach.omwsave" \
    "$q/gate-entry.log" "$q/$s/InsideAnvilGate.omwsave"
```

## The lower Nether Tunnels door

In the fork, activating `09BDDF` at the lower entrance animated the door and left the player in the Wastes. The placement uses a return marker and its door base lists possible destination cells. On the repaired build, the player entered `OblivionRDCavesStart04`, returned to the exterior marker through the cave entrance, and reentered the same room. A fresh process loaded that save, retained both the cave pairing and the Anvil city gate pairing, and continued from the interior marker. The city gate owns the dungeon links for its visit. Closed gates release their claims on those rooms. The integration run on commit `916791fc9b` passed 3,342 component tests and 2,374 engine tests. Its source fingerprint and test inventories are in `build/bruma-integration/anvil-cave-final-checks-28/verification.json`.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
o="$r/anvil-wander-fixed-28"
q="$r/anvil-cave-fixed-28"
c="$r/anvil-cave-reload-proof-28"
python3 scripts/verify_anvil_nether_tunnels.py "$o/$s/AnvilFirstCaveActivated.omwsave" "$o/stalled-cave.log" \
    "$q/$s/AnvilLowerCave.omwsave" "$q/$s/AnvilCaveReturned.omwsave" "$q/$s/AnvilCaveReentered.omwsave" \
    "$q/cave-roundtrip.log" "$c/$s/AnvilCaveReloaded.omwsave"
```

## The upper Nether Tunnels exit

Starting from the reloaded lower entrance, the player fought through Start04, descended its ledges and entered MiddleA05. The far door in MiddleA05 opened into End05. The player climbed its ramps and emerged in the upper Wastes, nine units from marker `09BF0E`. The exterior save records all four dungeon door pairs on the Anvil gate. MQ11's journal still ends at stage 20. The driver used collision queries to locate walkable drops in the first two caves, then moved the player through them under ordinary movement and gravity.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
c="$r/anvil-cave-cold-28"
python3 scripts/verify_anvil_upper_tunnels.py "$r/anvil-cave-reload-proof-28/$s/AnvilCaveReloaded.omwsave" \
    "$c/$s/AnvilMiddleCave.omwsave" "$c/$s/AnvilOblivionRDCavesEnd05.omwsave" \
    "$c/$s/AnvilUpperCaveExit.omwsave" "$c/upper-cave.log"
```

## Anvil's mountain passage

From the upper tunnel exit, the player followed the hillside to the cave door (`09BDE0`). A short climb around a rock face required jumping. Inside `OblivionRD007Cave01`, the player fought through the passage and climbed its ramps. The far door (`09BEFD`) returned the player to the high Wastes. The player followed the mountain path to the summit and opened `09BDDC`. On this visit it led into `OblivionRDCitadel03` at marker `053200`. The entrance save retains Anvil's tower pairing and its open request. It is the checkpoint for the ascent to the sigil stone.

```sh
c=build/bruma-integration/replay/anvil-cave-cold-28
s="$c/user/saves/Bendu_Olo"
python3 scripts/verify_anvil_mountain_pass.py "$s/AnvilUpperCaveExit.omwsave" "$s/AnvilMountainPass.omwsave" \
    "$s/AnvilHighWastes.omwsave" "$s/AnvilSigilCitadel.omwsave" "$c/mountain-passage-final.log"
```

## Anvil's gate closure

The player fought through all three citadel halls, climbed to the Sigillum Sanguis and took its stone. The tower awarded one stone from the stock leveled list (`041FC9` in this run). The player returned to the Anvil gate in Tamriel, the gate collapsed, and MQ11 recorded journal stage 40 asking the player to report to Countess Umbranox. Fame rose from eight to ten. The gate count rose from two to three. Anvil's troops were still disabled. A fresh game process loaded the exterior save and saved again at the gate.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
c="$r/anvil-cave-cold-28"
q="$r/anvil-return-28"
python3 scripts/verify_anvil_gate_closure.py "$c/$s/AnvilSigilStone.omwsave" "$c/tower-and-closure.log" \
    "$c/$s/AnvilGateClosed.omwsave" "$q/$s/AnvilClosureReloaded.omwsave"
```

## Umbranox's pledge

The player returned from the collapsed gate on foot, crossed Anvil Bay and entered the Great Hall before dawn. After the player waited until morning, the Countess came through the private quarters. Choosing **Aid for Bruma** brought her promise of two soldiers and journal stage 21. Fame increased by one. MQ11 now counts three allies and three closed gates. A fresh process loaded the pledge save with Anvil’s marker and both soldiers enabled alongside Chorrol’s and Skingrad’s troops. The audience screenshot is `anvil-return-28/AnvilTroopsPromised.jpg`.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
q="$r/anvil-return-28"
c="$r/anvil-pledge-cold-28"
python3 scripts/verify_anvil_soldiers.py "$q/$s/AnvilClosureReloaded.omwsave" "$q/audience-pledge.log" \
    "$q/$s/AnvilTroopsPledged.omwsave" "$c/$s/AnvilPledgeReloaded.omwsave"
```

## Bravil's request and gate crossing

From Umbranox’s pledge, the player left Castle Anvil and used the world map to travel to Castle Bravil. Count Regulus Terentius received the player in the Great Hall. Choosing **Aid for Bruma** recorded stage 26. The player left by the north city gate, walked to the Oblivion gate and activated it while under attack. Gate `026EBE` sent the player to landing marker `091CA3` in the Wastes (`OblivionRD001`). The save retains three prior pledges and three closed gates. Bravil’s gate is open and its ally marker is disabled. The audience and arrival captures are `BravilRequestsGate.jpg` and `BravilWastesArrival.jpg`.

```sh
q=build/bruma-integration/replay/bravil-castle-road-29
s="$q/user/saves/Bendu_Olo"
python3 scripts/verify_bravil_aid_request.py "$s/BravilAudienceArrival.omwsave" "$s/BravilGateRequested.omwsave" \
    "$s/BravilGateApproach.omwsave" "$s/InsideBravilGate.omwsave" "$q/console.log"
```

## Bravil's western caverns

The player climbed the western ridge to the upper cave entrance. On the first visit, a stunted scamp killed the player. Reloading the interior save preserved the scamp. The player defeated it with the equipped axe and survived with 63.86 Health. The onward run loaded the earlier exterior save. The same leveled placement rolled empty on that visit. The player followed the cavern to its middle door (`03E876`), emerging in the northern Wastes at (58440, 72794, 748). The gate still leads to the same plane and stage 26 remains open.

```sh
r=build/bruma-integration/replay
q="$r/bravil-castle-road-29"
n="$r/bravil-west-caverns-fresh-29"
f="$r/bravil-cave-scamp-29"
s=user/saves/Bendu_Olo
python3 scripts/verify_bravil_caverns.py "$q/$s/BravilWesternCaveDoor.omwsave" "$n/$s/BravilMiddleCaveDoor.omwsave" \
    "$n/$s/BravilNorthernWastes.omwsave" "$f/$s/BravilCaveScampDefeated.omwsave" \
    "$q/console.log" "$n/console.log" "$f/console.log"
```

## Spindle Shrine

The player fought around the northern rim of the Wastes to reach Spindle Shrine. Enemies that had followed the player gathered on the eastern shore and killed the player on two attempts. Starting again from the cavern exit, the player fought the pursuers along the way. Twelve enemies fell before the player reached the tower's lower door (`03E710`).

A fresh process loaded the tower entrance save. The player rode the Corpse Masher from the lower floor, stepped onto the landing, climbed the spiral ramp and defeated the scamp near the summit. The gate control (`03F7EC`) activated its latch and displayed **You have opened a gate.** The control's saved `opened` and `GatesOpen` locals both changed from zero to one. Bravil’s Oblivion gate still leads to the same plane, and MQ11’s latest journal entry is stage 26.

```sh
r=build/bruma-integration/replay
n="$r/bravil-north-combat-30"
q="$r/bravil-east-tower-cold-29"
s=user/saves/Bendu_Olo
python3 scripts/verify_bravil_eastern_tower.py "$n/$s/BravilNorthernRidge.omwsave" "$n/$s/BravilEasternTower.omwsave" \
    "$q/$s/BravilEasternTowerReloaded.omwsave" "$q/$s/BravilEasternLiftLanding.omwsave" "$q/$s/BravilEastGateControl.omwsave" \
    "$q/$s/BravilEastSwitchOpened.omwsave" "$n/console.log" "$q/console.log"
```

## Through the eastern war gate

The player rode the Corpse Masher down and returned through Spindle Shrine’s lower door. Its exterior trigger activated the southern war gate. That gate opened the eastern gate, which in turn opened the western gate. The player skirted a rock outcrop on the shore and crossed the eastern arch on foot. The saves on either side have all three gates open. The player climbed the inner slope and entered the Gore Steeple. Its door is paired with return door `04CD9D`. MQ11 still has three pledges, three closed Oblivion gates and Bravil’s outstanding request.

```sh
q=build/bruma-integration/replay/bravil-east-tower-cold-29
s="$q/user/saves/Bendu_Olo"
python3 scripts/verify_bravil_war_gate.py "$s/BravilEastWarGate.omwsave" "$s/BravilInnerWastes.omwsave" \
    "$s/BravilSigilCitadel.omwsave" "$q/console.log"
```

## The Gore Steeple sigil stone

The player climbed the Gore Steeple and reached the door to Sigillum Sanguis. Two stunted scamps and a Dremora killed the player on the first ascent inside. On the successful attempt, the player rested at the upper landing, defeated both scamps and passed the Dremora to reach the stone. Activating it awarded one leveled sigil stone (`04205F`) and returned the player alive to the road outside Bravil. The gate collapsed and the journal gained stage 43. The return save and its cold resave retain the stone, two additional Fame points, four closed gates and three pledged cities. Bravil’s ally marker is still disabled.

```sh
r=build/bruma-integration/replay
a="$r/bravil-east-tower-cold-29"
q="$r/bravil-sigillum-fresh-31"
n="$r/bravil-report-cold-31"
s=user/saves/Bendu_Olo
python3 scripts/verify_bravil_gate_closure.py "$q/$s/BravilSigilStone.omwsave" "$a/console.log" "$q/console.log" \
    "$q/$s/BravilGateClosed.omwsave" "$n/$s/BravilClosureReloaded.omwsave"
```

## Captain Viera Lerus

The player returned through Bravil’s north gate, walked to the castle and chose **Aid for Bruma** with Count Regulus. His answer (`026E96`) recorded stage 27, enabled Bravil’s ally marker and gave Captain Viera Lerus rank 1 in the Bruma battle allies faction. The pledge added one Fame point. The castle save and a fresh process’s resave retain Viera’s faction assignment, the four pledges, the four closed gates and the earlier cities’ enabled troops. The screenshot is `bravil-report-cold-31/BravilCaptainPromised.jpg`.

```sh
r=build/bruma-integration/replay
q="$r/bravil-report-cold-31"
n="$r/bravil-captain-cold-31"
s=user/saves/Bendu_Olo
python3 scripts/verify_bravil_captain.py "$q/$s/BravilReportArrival.omwsave" "$q/console.log" \
    "$q/$s/BravilCaptainPledged.omwsave" "$n/$s/BravilCaptainReloaded.omwsave"
```

## The Leyawiin County Hall door

From Bravil the player fast-traveled to **Leyawiin - Castle**, walked to the castle and activated door `033E21`. Its authored XTEL point has X 1225.46. In the fork, the room-facing surface of the return door (`024F74`) is at X 1222.55. The arrival capsule overlapped the door. Forward input pushed the player deeper into it, and trying to walk away sent the player behind the doorway and below the hall. Downward collision probes found the entrance floor (`0247DB`) beneath the marker and the carpet along the route into the hall.

In an isolated copy of the original game, the probe positioned the player at the exterior door and activated it. The player settled at (1197.73, -657.29, -513.32). Two seconds of forward input brought the player to (971.73, -666.66, -554.88). The screenshots are `original-leyawiin-door-31/CountyHallArrivalPosition.jpg` and `CountyHallWalkPosition.jpg`. The original executable SHA-256 is `a8f313845c1545e9a60e1e995961eef4c033115da9443f6d756341df3c2b7dc6`. The probe’s initial quicksave hash matched after shutdown.

The fork now checks the paired destination door when placing the player after a fixed TES4 door transition. If its face intersects the player’s radius, placement checks for a free capsule and walkable floor on the room side. Reentering from the same exterior door placed the player at (1192.27, -658.63, -510.10). A fresh process loaded that arrival and ordinary forward input carried the player onto the carpet at (906.39, -677.23, -570.53). On the quest branch the player crossed the hall and selected **Aid for Bruma**. Caro’s answer (`026EA5`) recorded stage 28 with four pledged cities and four closed gates.

```sh
r=build/bruma-integration/replay
q="$r/leyawiin-repaired-game-31"
n="$r/leyawiin-clear-cold-31"
s=user/saves/Bendu_Olo
python3 scripts/verify_leyawiin_hall_arrival.py "$q/$s/LeyawiinClearArrival.omwsave" \
    "$n/$s/LeyawiinColdForwardWalk.omwsave" "$q/$s/LeyawiinGateRequested.omwsave" "$q/console.log" "$n/console.log"
```

## Leyawiin’s Hate Tunnels and Mire of Ash

From County Hall the player returned through Leyawiin’s east gate and followed the road to its Oblivion gate. The gate paired with `053201` in the Wastes. The lower cave door led into the Hate Tunnels, whose far door led directly to the Mire of Ash. Its exit brought the player to the upper Wastes near marker `0531F5`. That save retains all three cave door pairs, the original gate pair and the outstanding stage 28 request.

The player then approached Spindle Shrine. Creatures killed the player outside on the first attempt. A fresh process loaded the tower-door save, and the player entered, climbed the spiral ramp and emerged onto the high bridge. The approach save is `LeyawiinRightTowerDoor.omwsave`. The fresh run is `leyawiin-tower-door-cold-31`.

```sh
r=build/bruma-integration/replay
q="$r/leyawiin-repaired-game-31"
s="$q/user/saves/Bendu_Olo"
python3 scripts/verify_leyawiin_tunnels.py "$s/InsideLeyawiinGate.omwsave" "$s/LeyawiinBloodCavern.omwsave" \
    "$s/LeyawiinCaveLanding1.omwsave" "$s/LeyawiinUpperWastes.omwsave" "$q/console.log"
```

## The Blood Well war gate

The player climbed Spindle Shrine, crossed the high bridge, and operated switch `04F672` in the Blood Well. Back outside, trigger `00CCE8` opened the two linked gate halves. The player crossed the bridge at elevation 3621 and entered Gore Steeple. Leyawiin selected the same citadel Bravil had used. The final chamber still had Bravil’s `gotSigil = 1`. Stepping inside triggered stage 44 before activation and without a second sigil reward. The failed return is saved as `LeyawiinPrematureClosure.omwsave`. Resume from `LeyawiinCitadelApproach.omwsave` to replay the dungeon assignment.

```sh
q=build/bruma-integration/replay/leyawiin-tower-door-cold-31
s="$q/user/saves/Bendu_Olo"
python3 scripts/verify_leyawiin_war_gate.py "$s/LeyawiinRightWarGate.omwsave" \
    "$s/LeyawiinThroughWarGate.omwsave" "$q/console.log"
```


## Count Caro's pledge

Starting from the approach to the inner citadel, a second dungeon assignment led to Citadel 02. The player took its stone, received leveled item `041FD5` and two Fame points, and returned outside Leyawiin. Reloading preserved the reward and report objective at stage 44. The player returned to County Hall before sunrise and waited six hours. Count Caro answered **Aid for Bruma** with INFO `026EA3`. Stage 29 enables Leyawiin’s ally marker and soldier `03E472`. The pledge screenshot is `leyawiin-reset-report-31/LeyawiinSoldierPromised.jpg`.

```sh
r=build/bruma-integration/replay
q="$r/leyawiin-reset-replay-31"
n="$r/leyawiin-reset-report-31"
s=user/saves/Bendu_Olo
python3 scripts/verify_leyawiin_gate_closure.py "$q/$s/LeyawiinSigilStone.omwsave" "$q/console.log" \
    "$q/$s/LeyawiinGateClosed.omwsave" "$n/$s/LeyawiinClosureReloaded.omwsave"
python3 scripts/verify_leyawiin_soldier.py "$n/$s/LeyawiinClosureReloaded.omwsave" "$n/console.log" \
    "$n/$s/LeyawiinSoldierPledged.omwsave" "$r/leyawiin-pledge-cold-31/$s/LeyawiinPledgeReloaded.omwsave"
```

## When a second gate reuses Gore Steeple

Bravil’s earlier visit left stone `0C47A2` destroyed with `gotSigil = 1`. Leyawiin’s first visit to the same Sigillum Sanguis closed the gate on entry, without awarding a stone. When a new gate claims a previously used interior, the engine now follows its fixed doors to find the connected rooms, clears spent poses and dispatches the placed objects’ authored `OnReset` blocks. An open gate retains its dungeon choices across exits and loads. The reset takes effect at dungeon assignment. The pre-assignment save for this reproduction is `LeyawiinCitadelApproach.omwsave`.

The two stock effects in the final chamber call `Reset3DState` before clearing their timers. Original executable command entry `00B0FBB0` points to handler `0050E320`, which updates the reference’s 3D and removes an extra-data entry. The fork handles the placed activators’ saved and live model poses. In the repaired run both effects reset on entry, played their forward groups after activation, and the ring closed Leyawiin’s gate. The player received exactly one new leveled sigil stone and two Fame points. Bravil’s gate stayed closed. The original failure, active gate, stock stone, chamber and landing were the same in both runs.

```sh
r=build/bruma-integration/replay
q="$r/leyawiin-gore-reuse-31-final-1"
s=user/saves/Bendu_Olo
python3 scripts/verify_leyawiin_reused_citadel.py \
    "$r/leyawiin-tower-door-cold-31/$s/LeyawiinCitadelApproach.omwsave" \
    "$q/$s/LeyawiinSigilCitadel.omwsave" "$q/$s/LeyawiinSigilStone.omwsave" "$q/console.log"
python3 scripts/verify_leyawiin_gate_closure.py "$q/$s/LeyawiinSigilStone.omwsave" "$q/console.log" \
    "$q/$s/LeyawiinGateClosed.omwsave" "$r/leyawiin-gore-closure-cold-31/$s/LeyawiinClosureReloaded.omwsave"
```

The full component and engine inventories passed with 3,342 and 2,375 tests respectively and zero skips. Build configuration, executable hashes and source fingerprint are in `leyawiin-reset3d-checks-31/verification.json`.


## Cheydinhal's west road

The player traveled from Leyawiin to Castle Cheydinhal, spoke to Count Andel Indarys in County Hall, and received his **Aid for Bruma** request at stage 30. Leaving through the city’s west gate led past Black Waterside Stables to gate `026F12`. Its fixed door leads into the dedicated *Wayward Knight* world at (-5240, -2410, 6923). The five earlier pledges remain recorded.

```sh
q=build/bruma-integration/replay/leyawiin-pledge-cold-31
s="$q/user/saves/Bendu_Olo"
python3 scripts/verify_cheydinhal_aid_request.py "$s/LeyawiinPledgeReloaded.omwsave" \
    "$s/CheydinhalGateRequested.omwsave" "$s/CheydinhalGateApproach.omwsave" \
    "$s/InsideCheydinhalGate.omwsave" "$q/console.log"
```

The inherited five-city save has MQ06 and MS13 both stopped at stage zero. In the original master, MQ06 starts MS13 as part of the [Xarxes handoff](MARTINS-XARXES-HANDOFF.md). The first crossing therefore tested MQ11 and the fixed gate only. `CheydinhalWestRoad.omwsave` preserves the baseline. The companion replay in `cheydinhal-wayward-road-31` starts from a separate copy and applies the missing `StartQuest MS13` command. The player encountered Amminus Gregori on patrol and asked about the gate, Farwil, and the Knights of the Thorn. Those dialogue choices recorded MS13 stages 20, 30, and 40 after the approach triggered stage 13. Crossing the gate then recorded stage 45. Farwil, Bremman, and the sigil stone remain ahead.

```sh
r=build/bruma-integration/replay
q="$r/cheydinhal-wayward-road-31"
s=user/saves/Bendu_Olo
python3 scripts/verify_cheydinhal_guard.py "$r/leyawiin-pledge-cold-31/$s/CheydinhalWestRoad.omwsave" \
    "$q/$s/CheydinhalWaywardStarted.omwsave" "$q/$s/CheydinhalGuardBriefing.omwsave" \
    "$q/$s/InsideCheydinhalGate.omwsave" "$q/console.log"
```

## The first Cheydinhal cave

The direct approach to ceiling Harrada `03B5DE` repeatedly knocked the player back and ended in death. In an isolated original-game probe, the player started at (472, -826, 1328) facing 309 degrees. With combat AI off, holding forward for three seconds reduced Health from 80 to 75. Five more seconds brought the player to (-208, -555, 1319) with 70 Health. The plant can hit on this approach in the original. The fork's repeated knockback on the direct line remains a possible discrepancy. The three screenshots and the executable, master and quicksave hash checks are in `original-cheydinhal-harrada-31`.

Reloading the fork's cave entrance save and following the south wall avoided the plant. The player descended the shafts, took door `03B5FA` and emerged on the middle trail with both quest journals intact. This uses the same isolated MS13 prerequisite described above. A hostile creature killed the player farther down the trail after this checkpoint.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
q="$r/cheydinhal-wayward-road-31"
n="$r/cheydinhal-cave-retry-31"
python3 scripts/verify_cheydinhal_first_cave.py "$q/$s/CheydinhalFirstCave.omwsave" \
    "$q/console.log" "$n/$s/CheydinhalHarradaPassage25.omwsave" \
    "$n/$s/CheydinhalMiddleTrail.omwsave" "$n/console.log"
```

## The middle trail and the Bowels

Reloading the middle-trail checkpoint, the player defeated the stunted scamp that killed them on the previous attempt and two more enemies before entering the Bowels through door `03AB05`. Two further fights led to the shelf near (-613, -1055, 1265). The rusty iron war axe had worn down to 5/56 condition, so the player equipped the club from their inventory. The screenshot is `cheydinhal-middle-trail-31/ClubEquipped.jpg`. All five kills are credited to the player in the ledge save. The Wayward Knight is still at stage 45 and all five prior pledges persist.

```sh
n=build/bruma-integration/replay/cheydinhal-middle-trail-31
s="$n/user/saves/Bendu_Olo"
python3 scripts/verify_cheydinhal_middle_trail.py "$s/CheydinhalSecondCave.omwsave" \
    "$s/CheydinhalSecondCaveLedge.omwsave" "$n/console.log"
```

## Finding the Knights of the Thorn

The player descended from the shelf, defeated the scamp obstructing the lower tunnel, and left the Bowels through door `026C41`. Approaching Farwil and Bremman on the lower trail recorded stage 50. Farwil initiated the conversation. Asking about the **Oblivion Gate** and choosing **Let's get you out of here** recorded stage 60. Farwil insisted on recovering the sigil stone before returning home. The screenshots are `FarwilFirstGreeting.jpg`, `FarwilExplainsGate.jpg` and `FarwilJoins.jpg` in the replay below.

Both knights joined the player's group. On the citadel road, Farwil was 369 units from the player and Bremman 419. Each had moved more than 1,800 units since the conversation, was alive and had the player as the target of his follow package. The gate was still open.

```sh
n=build/bruma-integration/replay/cheydinhal-middle-trail-31
s="$n/user/saves/Bendu_Olo"
python3 scripts/verify_cheydinhal_knights.py "$s/CheydinhalKnightsJoined.omwsave" \
    "$s/CheydinhalKnightsOnRoad.omwsave" "$n/console.log"
```

## Keeping Bremman alive in the citadel

Farwil caught up inside the citadel after Bremman had crossed the entrance with the player. Bremman killed a stunted scamp there, but three of its hits left him at 5.3 of 29 Health. In the next hall two more enemies hit him, and the second killed him. The first run preserves that outcome in `CheydinhalBremmanFallen.omwsave`.

The replay loaded the save after the scamp fight. The player used the ordinary Wait menu for one hour with both knights nearby before opening door `02AFD8`. Both recovered to 29 Health. They followed through the first hall, where the player fought alongside them, and were alive at its upper door `02B055` after a second wait. The knight rescue stayed at stage 60. Both runs used difficulty −50.

```sh
r=build/bruma-integration/replay
n="$r/cheydinhal-middle-trail-31"
q="$r/cheydinhal-knights-retry-32"
s=user/saves/Bendu_Olo
python3 scripts/verify_cheydinhal_hall_rescue.py "$n/$s/CheydinhalCitadelDoor7.omwsave" \
    "$n/$s/CheydinhalBremmanFallen.omwsave" "$q/$s/CheydinhalHallRest.omwsave" \
    "$q/$s/CheydinhalCitadelDoor20.omwsave" "$n/console.log" "$q/console.log"
```

## Closing Cheydinhal's gate

The player opened all three ordinary doors in the second hall. Its two middle-level exits lead to the same isolated balcony. Crossing the balcony and re-entering the hall through `02AFD6` gave access to its upper passage. Door `02B249` opened onto the higher balcony. The ramp there led to `02AFDA`, the entrance to the Sigillum Sanguis. The highest hall save has both knights physically beside the player. They were still in that hall in the pre-stone save. Their arrival in Tamriel came from the stone's stock script, which moved each to the patrol marker.

The player took one leveled sigil stone (`041FFF`) and returned to the fixed Cheydinhal gate. Fame rose from 17 to 18. Allies for Bruma recorded stage 45 and six closed city gates. The Wayward Knight recorded stage 80 with the journal entry directing the player to speak with Farwil. After restarting, the player met both living knights by the ruined gate. Farwil awarded honorary knighthood at stage 90. Asking about the Knights of the Thorn gave one medallion (`06B676`). The screenshots are `KnightsReturn.jpg` and `ThornMedallion.jpg` in the cold replay.

```sh
r=build/bruma-integration/replay
q="$r/cheydinhal-knights-retry-32"
c="$r/cheydinhal-closed-cold-31"
s=user/saves/Bendu_Olo
python3 scripts/verify_cheydinhal_gate_closure.py "$q/$s/CheydinhalSigilStone.omwsave" "$q/console.log" \
    "$q/$s/CheydinhalGateClosed.omwsave" "$c/$s/CheydinhalClosureReloaded.omwsave" "$c/console.log" \
    "$c/$s/CheydinhalKnightReward.omwsave"
```

### Taking both knights to the stone

A second run from the highest hall waited for the knights to finish their fight before opening the balcony door. Bremman killed their remaining opponent. Both followed the player across the balcony and into the Sigillum, where Farwil and Bremman each defeated an enemy. In the pre-stone save both were alive and within 130 units of the player. Taking the stone returned all three to Tamriel and recorded the same stage 80 rescue entry.

```sh
n=build/bruma-integration/replay/cheydinhal-balcony-escort-32
s="$n/user/saves/Bendu_Olo"
python3 scripts/verify_cheydinhal_upper_escort.py "$s/UpperBalconyParty30.omwsave" \
    "$s/TogetherInsideSigillum.omwsave" "$s/PartyAtCheydinhalStone.omwsave" \
    "$s/CheydinhalPartyReturned.omwsave" "$n/console.log"
```

## Count Indarys’s pledge

The player waited seven hours for the Count’s daytime schedule and walked to his throne in County Hall. The public audience save puts them 106 units apart. An earlier driver attempt opened dialogue while the Count was in his private quarters. This replay starts before that interaction. The Count thanked the player for rescuing his son and offered a choice of two family heirlooms. Choosing Thornblade awarded the sword and two Fame and completed The Wayward Knight. Asking for aid in a second conversation recorded MQ11 stage 31, added one Fame, enabled Cheydinhal’s soldier and marker and assigned Ulrich Leland his battle rank. The six pledges, the medallion and the sword survived a fresh engine launch. The profile inherits the gate-parent and MS13 prerequisite repairs documented above.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
b="$r/cheydinhal-public-count-32"
f="$r/cheydinhal-pledge-cold-32"
python3 scripts/verify_cheydinhal_pledge.py "$b/$s/CheydinhalCountBesidePlayer.omwsave" \
    "$b/console.log" "$b/$s/CheydinhalThornblade.omwsave" "$b/$s/CheydinhalPledge.omwsave" \
    "$f/console.log" "$f/$s/CheydinhalPledgeReloaded.omwsave"
```

## Savlian’s request and the Kvatch gate

From the six-city save, the player traveled to the Kvatch encampment and followed the road to the barricade. Savlian and the guards were fighting the gate’s creatures. Asking about aid recorded MQ11 stage 32. He needs the castle retaken before he can spare anyone. The siege remains at MS48 stage 30. Ilend killed the Sigil Keeper earlier on this branch. His body in Reapers Sprawl still holds the key.

Crossing gate `01E8A3` froze movement on the first replay. Every frame attempted to restore a corpse pose saved with the base game’s male skeleton onto the Shivering Isles replacement. Both archives supply `meshes/characters/_male/skeleton.nif` with 18 bodies. Their native file hashes are `68fa1720885ee9505caee976cda99556` and `d0ccd5ba0ae25617e5f03db2f93763d3` respectively. The failing run is `cheydinhal-pledge-cold-32`. Its gate-entry save reproduced the failure in a fresh process at `kvatch-physics-diagnostic-32`.

The engine now keeps the saved physics data for a dead actor whose skeleton file has changed and uses its ordinary death presentation. The original pose remains available when the matching file is installed. A replay from the barricade repeated Savlian’s request and the gate crossing. After a fresh load, the player moved over 600 units from the entrance. Both original corpse snapshots and their death states survived. Beyond the entrance a scamp killed Ilend on the first run. On the replay the player killed the scamp at the bridge, and Ilend survived. The full engine inventory passed 2,375 tests, including 344 selected physics tests. The test results are `kvatch-full-engine-32.xml` and `kvatch-corpse-tests-32.xml` under the replay directory.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
f="$r/cheydinhal-pledge-cold-32"
a="$r/kvatch-audience-repair-32"
c="$r/kvatch-movement-cold-32"
python3 scripts/verify_kvatch_aid_request.py "$f/$s/SixAlliesAtSavlian.omwsave" "$a/console.log" \
    "$a/$s/KvatchRequestsSiege.omwsave" "$a/$s/SixAlliesInsideKvatchGate.omwsave" \
    "$c/console.log" "$c/$s/KvatchGateMovementReloaded.omwsave"
```

## The Sigil Keep Key

The player crossed the Wastes, entered the Blood Feast through door `0220A0`, and climbed through the Rending Halls and the Corridors of Dark Salvation. The bridge from the corridors led to Reapers Sprawl. The Dremora Sigil Keeper still held the single key after Ilend killed him earlier. Using **Take All** on the body transferred the key and dispatched its stock OnAdd script once. Siege stage 40 recorded both journal entries. A fresh game loaded that save in Reapers Sprawl with the same inventory script owner and the key still in the player’s possession.

Ilend’s location differed across replays. On the six-city key run he remained alive outside, with a living summoned creature as his combat target. On a separate run he followed through the gate and died fighting a scamp inside. The gate crossing and combat evidence distinguish those outcomes. Both runs used difficulty −50.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
c="$r/kvatch-movement-cold-32"
k="$r/kvatch-key-cold-33"
python3 scripts/verify_kvatch_keeper_key.py "$c/$s/KvatchReturnedToKeeper.omwsave" "$c/console.log" \
    "$c/$s/KvatchKeeperKey.omwsave" "$k/console.log" "$k/$s/KvatchKeeperKeyReloaded.omwsave"
```


## Closing the Kvatch gate

The player used the Sigil Keep Key to pass through the far branch of the Corridors of Dark Salvation. Its exit returned to the upper middle balcony of the Blood Feast. The player climbed on foot to the lower Runed Portal, activated it and climbed to the locked entrance of Sigillum Sanguis. In the final chamber the player defeated the defenders and activated the stone. The stock script awarded one leveled sigil stone (`041FBD`) and one point of Fame. The original gate pair returned the player to the road outside Kvatch, where the gate collapsed. Ilend was alive outside the gate when the stone script moved him to the gate marker.

Stage 50 of Breaking the Siege of Kvatch added the journal entry directing the player to Savlian and cleared the Sigil Keep Key’s quest-item flag. The collapse, reward, landing and journal survived a cold restart. Allies for Bruma still has six pledges. Kvatch’s pledge requires clearing the plaza and retaking the castle. The replay inherits the prerequisite setup described above and uses the input harness for movement and combat.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
q="$r/kvatch-movement-cold-32"
c="$r/kvatch-closure-cold-34"
python3 scripts/verify_kvatch_gate_closure.py "$q/$s/KvatchAtSigilStone.omwsave" \
    "$q/console.log" "$q/$s/KvatchGateClosedForAllies.omwsave" \
    "$c/$s/KvatchGateClosureReloaded.omwsave" "$c/console.log"
```


Savlian’s greeting at the barricade confirmed the collapse. The player chose to join the counterattack, walked back up the road and entered Kvatch through door `0147DB`. Savlian reached the plaza first and recorded stage 65. Speaking to him inside recorded stage 70. The checkpoint `KvatchEnteredSouthernPlaza.omwsave` is at the city entrance just before that conversation. That checkpoint starts the plaza battle replay below.

The stone script issued Disable during the collapse sequence. Both exterior saves carry the stone’s completed script state but serialize its reference as enabled. The closure check uses the destroyed exterior gate, the completed stone script and the absence of a replayed reward after restart.


## The southern plaza and castle briefing

After reloading at the city entrance, the player spoke to Savlian to begin the plaza fight. The player defeated the two attackers on the east and northwest sides. Savlian and Merandil defeated the other four. Ilend fell during the fight. Savlian and the player survived. The last defeat advanced the siege to stage 80, and a cold restart preserved the six defeated attackers and the journal.

Savlian's report added stage 90 and one point of Fame. The player entered the Chapel of Akatosh, where Savlian finished Breaking the Siege of Kvatch and started The Battle for Castle Kvatch at stage 10. The player accepted the assault at stage 20 and followed Savlian through the chapel's plaza door. Save `KvatchBeforeCastleMarch.omwsave` starts at that landing. The castle and Kvatch's aid pledge remain open.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
q="$r/kvatch-plaza-replay-34"
c="$r/kvatch-plaza-cold-35"
python3 scripts/verify_kvatch_plaza_clearance.py "$r/kvatch-movement-cold-32/$s/KvatchEnteredSouthernPlaza.omwsave" \
    "$q/console.log" "$q/$s/KvatchPlazaClearedForAllies.omwsave" "$c/$s/KvatchPlazaReloaded.omwsave" \
    "$c/console.log" "$q/$s/KvatchSurvivorsSafe.omwsave" "$q/$s/KvatchCastleBriefing.omwsave"
```


## The guardhouse and castle gates

Savlian sent the player back to the chapel to recruit Berich. Three Imperial Legion soldiers joined there. Berich led the group through the undercroft and crossed into the burned east district. A Daedra killed Berich and his death script recorded stage 45. One Legion soldier died after an accidental player strike during the fight. The player returned to Berich’s body and took the Guard House Key from his inventory.

The guardhouse trapdoor led to the castle passage at stage 50 and the quest released the key’s quest-item flag. The player climbed the far ladder and reached the lever from inside the gatehouse. The lever animated both halves of the gate, opened the linked path points and recorded stage 60. The player and Savlian then entered the courtyard.

The original exterior save `KvatchGateRaised.omwsave` failed to load because the courtyard creature `031E77` had movement state and lost its enable-parent on reload. The script had enabled an unresolved leveled placement. The live session retained that flag, but the save discarded it. The engine now retains unresolved placements across save/load and resolves them when their cells activate. When an older save has a missing leveled root and an enabled child with matching saved movement, the engine recovers the root before normalizing the child. The original failing save loaded on the rebuilt binary, restored its existing courtyard actors, selected the two missing placements, and saved again at the working lever.

All 2,375 engine tests passed with an exact inventory match and zero skips. Build evidence is in `build/bruma-integration/kvatch-levelled-gate-checks-36/verification.json`. The original failure log is `kvatch-raised-cold-36/console.log` under the replay root. The courtyard fight continued on the repaired build.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
q="$r/kvatch-plaza-replay-34"
c="$r/kvatch-raised-fixed-36"
python3 scripts/verify_kvatch_castle_gate.py "$q/$s/KvatchBesideBerich.omwsave" \
    "$q/$s/KvatchGuardHouseKeyLooted.omwsave" "$q/$s/KvatchCastlePassage.omwsave" \
    "$q/$s/KvatchGateRaised.omwsave" "$c/$s/KvatchGateRaisedReloaded.omwsave" "$q/console.log" "$c/console.log"
```


## Kvatch’s victory and pledge

The player and the defenders defeated all nine courtyard attackers. The last death requested a conversation with Savlian. In the baseline the dialogue checked `courtyardkilled` before the script changed it from 9 to −1. Savlian repeated the charge order. After closing that greeting, the player walked to Savlian and asked again. The correct reply advanced The Battle for Castle Kvatch to stage 70.

The default scripted greeting now selects its response after the outer script finishes. The original executable’s `StartConversation` entry at `00B0D630` uses handler `0050AE10`. Its Character dispatch reaches the player-target branch at `0060EFB7`, which constructs a conversation package and passes it to `005F1590` before returning. The fork preserves the script-to-greeting order. The executable hash and inspected instructions are under `original-startconversation-37.pe.json` and `original-conversation-*-37.asm` in the replay directory. The isolated regression `kvatch-greeting-probe-corrected-37` used the earned courtyard save and six scripted deaths to isolate the timing. Savlian’s first greeting selected `032D9F` and recorded stage 70. The full engine run passed 2,375 tests with zero skips and an exact inventory match. Its receipt is `build/bruma-integration/kvatch-greeting-checks-detached-37/verification.json`.

The player entered the Great Hall, reached the Count’s quarters and defeated the Daedra there. Activating the Count’s body recorded stage 90. The player took the ring with a second activation. Daedra killed the player twice on the way back. The successful return used the saved checkpoints in the Count’s quarters and the north passage and fought through the remaining blockers. Savlian recovered from a combat knockout, accepted the ring and awarded one leveled Kvatch cuirass (`0C49BF`). The castle quest stopped at stage 100. Choosing **Aid for Bruma** added stage 33, enabled Kvatch’s soldier and marker, brought the count to seven, and finished Allies for Bruma at stage 100. The castle victory and Kvatch’s pledge each added one Fame.

A fresh process preserved the reward, ring ownership, living captain, two completed quests and seven pledges. The player traveled to Bruma North Gate, opened the city gate and walked to the Great Hall. `kvatch-seven-cold-37/user/saves/Bendu_Olo/SevenAlliesAtCloudRulerTemple.omwsave` resumes there. Blood of the Divines is at stage 5. The inherited setup left Weynon Priory (MQ04) at stage zero, Martin at the Kvatch camp and Jauffre in Weynon House. The [Sancre Tor handoff](SANCRE-TOR-HANDOFF.md) records the separate run.

The next continuous run starts with the [earned post-sewer Amulet save](QUEST-ITEM-AMULET-HANDOFF.md#earned-amulet--quest-item-inventory-protection), cold-loaded with the current executable in `main-quest-shore-walk-38`. Follow the Weynon road, deliver the Amulet, and play the Kvatch rescue and Weynon escort on that character. The [quest guidance plan](SEWER-TO-KVATCH-QUEST-GUIDANCE-PLAN.md) lists the earned stage and reload checks for this connection.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
q="$r/kvatch-raised-fixed-36"
n="$r/kvatch-ring-retry-37"
w="$r/kvatch-ring-west-return-37"
c="$r/kvatch-seven-cold-37"
python3 scripts/verify_kvatch_pledge.py "$q/$s/KvatchFoundGoldwine.omwsave" \
    "$q/$s/KvatchGoldwineRingTaken.omwsave" "$w/$s/KvatchCastleWon.omwsave" \
    "$w/$s/SevenAlliesPledged.omwsave" "$c/$s/SevenAlliesReloaded.omwsave" \
    "$q/console.log" "$n/console.log" "$w/console.log" "$c/console.log"
```
