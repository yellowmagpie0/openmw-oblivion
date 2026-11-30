# Paradise

The player turned in the Great Sigil Stone on the Bruma battlefield, entered Bruma through the city gate and fast travelled to Cloud Ruler Temple. After waiting for Martin in the Great Hall, the player asked him to open the portal. The original dialogue advanced Paradise to stage 15 and assigned his ritual package. The course uses difficulty −50. The battlefield hand-in and its cold reload are in the [Great Gate handoff](GREAT-GATE-HANDOFF.md).

## Martin’s ritual

The winning package `0872D6` sends Martin to `0872D3` to cast Open Portal (`088B62`) on himself. The spell has one point of Weakness to Fire for ten seconds. Martin’s package completion activates the floor drawing. Its script activates the portal door `0653D7`, removes the two stones from the altar and turns on the ritual light.

In an isolated copy of the original game, Martin raised one hand once and a red effect appeared. The floor lit up and the portal opened. During the effect, the console reported fire resistance −1, an active Open Portal spell, and a finished ritual package. The observation and screenshots are in `build/bruma-integration/replay/original-paradise-ritual-01`. The executable SHA-256 starts with `a8f313845c1545e9` and the master with `a26e21ea8c3041f8`. The original-game probe placed Martin at the marker to isolate the cast.

Before the repair, the fork looked for the spell in Martin’s inventory and interrupted the package at the marker. Reloading also exposed a separate error in Martin’s OnLoad script. The script creates a copy of the player for the statue at Bruma. The compiler treated CreateFullActorCopy as a variable read, and commands on the resulting empty reference moved Martin to the statue site, made him unconscious and gave him the statue’s AI package.

The repaired fork resumed the interrupted ritual from the original stage 15 save. Martin cast once, the original scripts animated the door and drawing, both stones disappeared, and the player used the portal. Paradise stage 20 and the closed entrance survived a fresh process. The mid-cast save retained one point of weakness with 9.79 seconds left. Another save and restart preserved the partially elapsed effect, which expired in the hall and restored Martin’s resistance. The statue remained in Bruma with the player’s gear, minus the torch removed by the original script. The recorded character uses the authored male Imperial appearance. Customized player appearance and other actor-copy uses have not been verified.

## The Savage Garden

The player followed the road to Kathutet’s bridge. In the first run a deer killed Kathutet before his greeting. Its authored aggression is 100 and its confidence is zero. The fork checked confidence when an actor retaliated, but ignored it when an actor initiated melee.

In the original game the same doe base stayed out of combat with Kathutet at the bridge. He retained all 84 health. Raising the deer’s confidence to 100 made it engage and reduced his health to 80.56. The paired captures are `active-passive.jpg` and `active-confident.jpg` in `build/bruma-integration/replay/original-paradise-deer-01`. Kathutet was enabled and restrained throughout both observations. The candidate excludes actors with zero confidence from voluntary melee acquisition.

On replay from SavageGardenHill, Kathutet greeted the player. The player asked about Mankar, chose battle, defeated Kathutet, took the Bands of the Chosen from his body and equipped them. The original item script advanced Paradise to stage 45 and showed the wrist-lock message. A cold reload preserved the equipped bands and their script identity. The player crossed the bridge and entered the Flooded Grotto.

On a separate replay from SavageGardenHill, the player chose service. Kathutet sent the player to the Lair of Anaxes. The player removed both logs holding back the boulder. It moved, the path opened, and Anaxes walked out alive. At the bridge Kathutet honored the bargain and gave the player one pair of Bands. The handover advanced stages 40 and 45. Both participants remained alive. The screenshot is `paradise-anaxes-service-19/AnaxesIsFree.jpg`.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
q="$r/paradise-anaxes-service-19"
python3 scripts/verify_paradise_service.py "$q/$s/KathutetsService.omwsave" "$q/$s/AnaxesFreed.omwsave" \
    "$q/$s/KathutetsPromisedBands.omwsave" "$r/paradise-anaxes-cold-19/$s/ServiceRewardReloaded.omwsave" "$q/console.log"
```


## The Forbidden Grotto

At door `0391B6` the player received the smooth-and-featureless-door message despite wearing the bands. The old build admitted the same character immediately after reloading the save taken at the denied door. The script had been reading the player’s saved equipment snapshot. It now checks the live equipped slots.

A continuous replay started with the bands unequipped in the player’s inventory. The player equipped them, crossed the bridge, traversed the Flooded Grotto and activated the same door. The bands glowed, the door opened, and the player received the stage 50 journal entry inside the Forbidden Grotto. In the onward run Eldamil explained his plan and the player agreed to pose as a prisoner. The stage 56 checkpoint is `paradise-forbidden-course-06/user/saves/Bendu_Olo/EldamilsOffer.omwsave` under the replay directory.

The five prisoners run the same script. Their cell uses water type `039D98` with the Causes Damage flag and a water level of −512. In an isolated original-game probe the prisoner at Z −517 returned 1 for IsInDangerousWater and the prisoner at Z 53.53 returned 0. The paired console readings are in `original-grotto-water-01/prisoners.jpg` under the replay directory. In the fork, the three prisoners below the lava surface played the authored OnFire animation and received the fire shader. The two dry prisoners kept their inLava flag clear. The saved flags and shaders can be checked with `python3 scripts/verify_paradise_prisoners.py "$r/paradise-prisoners-idle-cold-09/$s/Reloaded.omwsave" "$r/paradise-prisoners-idle-cold-09/console.log"` after setting the variables below.

## Orthe’s inspection

Orthe previously spoke his opening line and Eldamil replied, but their package skipped the Run Immediately result scripts. Paradise stayed at stage 56. In the original game, after placing the player near the escort marker and enabling the scene via the entrance portal’s enable parent, the inspection advanced to stage 57 with conversation counter 6, then stage 58 with counter 7. The captures are `original-grotto-water-01/inspection-mid.jpg` and `inspection-late.jpg`.

The repaired fork played all eight turns, recorded their dialogue history and advanced the journal. The player walked into the cage at stage 60. Eldamil operated the lever and the cage descended, but the player fell through the floor on the return trip. The pre-descent save is `paradise-inspection-10/user/saves/Bendu_Olo/CageEntry.omwsave`. The baseline reached stage 67 with the player still in the lava below the raised cage.

## The cage ride

The physics solver now carries a grounded actor upward when the animated collision shape beneath their feet rises vertically. Replaying from CageEntry, the player rode down to Z −507.59 and returned to Z 73.26. The save and a fresh-process resave both identify the cage floor as the player's support. The player walked out through the opposite gate and entered the next grotto. The stage 68 script resurrected Eldamil after Orthe killed him. Eldamil then removed the bands, and the player accepted his offer to help defeat Mankar. The stage 72 checkpoint is `paradise-cage-11/user/saves/Bendu_Olo/EldamilRemovesBands.omwsave`.


## Terrace of the Dawn and Carac Agaialor

The player left through the grotto exit, climbed the Terrace of the Dawn, heard Ruma's invitation at stage 75, entered Carac Agaialor and walked to the throne. It was empty. In the inherited Bruma checkpoint, Dagon Shrine has completed stages 10 and 100. Mankar was still preaching in Lake Arrius. The unmodified arrival is preserved in `paradise-cage-11/user/saves/Bendu_Olo/AtTheThrone.omwsave`.

An isolated original-game probe also reached an empty palace after setting Dagon Shrine to 100 and Paradise to 72. Mankar remained at shrine elevation −492.77. Moving him to the shrine portal's palace exit and reevaluating his package brought him within 510 units of the player and triggered the speech at stage 78. The captures are `original-grotto-water-01/palace-arrival.jpg` and `palace-reconciled.jpg`. The [separately played shrine ceremony](DAGON-SHRINE-CEREMONY.md) verified his arrival in palace cell `01FB1E` through his owned portal.

The onward replay starts from an isolated copy of the stage 72 Terrace save. Two setup commands moved Mankar to the portal exit `01FB1F` and reevaluated his package. The saved actor and AI state both place him in Carac Agaialor with throne package `08ADC1`. This reconstructs one missing prerequisite. The source save and its quest history are preserved. The restart checkpoint is `paradise-shrine-fixture-12/user/saves/Bendu_Olo/ReconciledShrineExit.omwsave`.


## The Amulet returns to Martin

Mankar sat on his throne, rose as the player approached, and delivered eleven voiced responses. His last line advanced Paradise to stage 79 and the journal then reached 80. The player defeated him in melee. The first collapse stopped after one falling brick because its activation script could not execute TriggerHitShader. The reception at Cloud Ruler Temple also skipped the Blades' remaining directions when PickIdle encountered an actor without a loaded animation.

In the original executable, TriggerHitShader at `0x506450` defaults its argument to one and passes the strength to the screen effect at `0x7EB080`. The isolated strength-four probe shows radial scene blur with the journal overlay sharp in `original-grotto-water-01/palace-hit-immediate.jpg`. The fork approximates this effect through the Oblivion post-processing shader. Each falling brick can now activate the next. At the temple the Blades finish turning toward the player, including after an unavailable idle.

The inherited player also had an Amulet before the duel. The isolated `paradise-amulet-fixture-13` preparation removed that copy and saved at stage 80. From a fresh process the player defeated Mankar again, saw the palace collapse and returned without looting him. Stage 90 granted exactly one Amulet. The player handed it to Martin through his dialogue. He wore it, completed Paradise and assigned the escort to the Elder Council. Another fresh process preserved the hand-in. The collapse screenshot is `paradise-collapse-13/falling-bricks.jpg`. All 3,340 component tests and 2,373 engine tests passed in `build/bruma-integration/paradise-collapse-checks-13`.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
q="$r/paradise-collapse-13"
python3 scripts/verify_paradise_return.py "$r/paradise-amulet-fixture-13/$s/PalaceWithoutAmulet.omwsave" \
  "$q/$s/AmuletRecovered.omwsave" "$q/$s/DragonfiresAssigned.omwsave" \
  "$r/paradise-assigned-cold-13/$s/Reloaded.omwsave" "$q/console.log"
```

## Verification

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
p="$r/paradise-portal-course-04"
python3 scripts/verify_paradise_portal.py "$r/paradise-course-01/$s/PortalSpellInterrupted.omwsave" \
  "$p/$s/MartinCastsOpenPortal.omwsave" "$r/paradise-expiry-cold-04/$s/Reloaded.omwsave" \
  "$p/$s/PortalOpen.omwsave" "$p/$s/SavageGarden.omwsave" \
  "$r/paradise-portal-cold-04/$s/Reloaded.omwsave" "$p/console.log"
```

The runtime build and 2,373 engine and 3,340 component tests passed. The independent Python gate passed 628 tests. Build fingerprints, test inventories and logs are in `build/bruma-integration/paradise-portal-checks-02/verification.json` and `build/bruma-integration/paradise-portal-python-03/verification.json`.

The wildlife change passed all 2,373 engine tests. The inventory and results are in `build/bruma-integration/paradise-deer-checks-01/verification.json`. Replay the save checks with the same `r` and `s` variables as above.

```sh
p="$r/paradise-bridge-course-05"
python3 scripts/verify_paradise_bands.py "$r/paradise-portal-course-04/$s/SavageGardenHill.omwsave" \
  "$p/$s/KathutetDefeated.omwsave" "$p/$s/BandsOfTheChosen.omwsave" "$p/$s/BandsEquipped.omwsave" \
  "$r/paradise-bands-cold-05b/$s/Reloaded.omwsave" "$p/console.log"
```


The door repair passed all 2,373 engine tests in `build/bruma-integration/paradise-bands-door-checks-01/verification.json`. Verify the continuous replay with:

```sh
p="$r/paradise-bands-live-07"
python3 scripts/verify_paradise_grotto_door.py "$r/paradise-bridge-course-05/$s/BandsOfTheChosen.omwsave" \
  "$p/$s/BandsAdmittedWithoutReload.omwsave" "$p"
```


The inspection replay used the stage 56 EldamilsOffer save and the difficulty used throughout Paradise.

```sh
p="$r/paradise-inspection-10"
python3 scripts/verify_paradise_inspection.py "$p/$s/OverseersInspection.omwsave" "$p/console.log"
```


The cage repair passed all 2,373 engine tests. The test inventory and results are in `build/bruma-integration/paradise-cage-engine-11/verification.json`. Check the ride and the player's support after restarting the game with the same shell variables.

```sh
p="$r/paradise-cage-11"
python3 scripts/verify_paradise_cage.py "$p/$s/AfterCageRide.omwsave" "$p/console.log" \
  --reloaded "$r/paradise-cage-raised-cold-11/$s/Reloaded.omwsave"
```

The [Light the Dragonfires handoff](DRAGONFIRES-HANDOFF.md) continues the route with Martin at the Elder Council.
