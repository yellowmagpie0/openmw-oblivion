# Blood of the Divines

Martin accepted the cuirass in Cloud Ruler Temple's West Wing, completing
Blood of the Divines. He asked the player to recover the Great Welkynd Stone
and revealed Miscarcand on the map. Resume from `MiscarcandAssigned.omwsave`
in `build/bruma-integration/replay/sancre-armor-course-01/user/saves/Bendu_Olo/`.
Miscarcand is at stage 10.

The player walked out of Sancre Tor with the armor. A pursuing skeleton
archer prevented fast travel until it died. The player then traveled to
Wildeye Stables, walked to Cloud Ruler Temple and spoke with Martin.

The fresh process in `miscarcand-course-01` saved MiscarcandAssignmentReloaded.
The following check reads all three binary saves and the original dialogue log.
It covers the inventory script owner, both quest stages, spoken responses
and the revealed map marker.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
a="$r/sancre-armor-course-01"
python3 scripts/verify_sancre_delivery.py "$a/$s/BeforeGivingMartinArmor.omwsave" \
  "$a/$s/MiscarcandAssigned.omwsave" "$r/miscarcand-course-01/$s/MiscarcandAssignmentReloaded.omwsave" "$a/console.log"
```

## Prison checkpoints

The movement driver follows the authored pathgrid and activates nearby
references. Looting and melee used the game window. Difficulty was −50.
The installed Oblivion.esm SHA-256 was
`a26e21ea8c3041f8737ffb3a266129dedb7f8a88590625ecfecd5eb7f66b4a70`.

- `scripts/verify_sancre_prison_key.py` checks the WardenDefeated,
  KastavKeyTaken and BeyondPrisonDoor saves and the activation log. The last
  two saves and the log are in the sancre-key-course-01 run.
- One player kill of the prison guardian brought Valdemar to its corpse.
  ValdemarFreed and the fresh-process resave in sancre-valdemar-cold-01
  retained stage 52, three freed ghosts and three disabled barriers.
- Valdemar's package 06452F sends him to the locked ghost door 0B12A5.
  The package callback activates it with Valdemar. Its owning faction is
  0E78E3 and Valdemar belongs at rank zero. Before the fix the callback
  reported a locked door. On replay the callback teleported him and the
  ValdemarGhostDoor save placed him within 5 units of the authored landing
  beside 0B12A4. The door remained locked at level 100. His shrine travel
  package 036659 started afterward.
- Runtime executable SHA-256 was
  `52a352876e33dfd8b7471fa254bc5f7f51083732c64c2871c98b44b7e81042ed`.
  All 2,371 engine tests passed in
  `build/bruma-integration/sancre-faction-door-checks-01/verification.json`.

## Catacombs and Tomb

From the Prison, the player returned to the hub and reached the Catacombs
through the Hall of Judgement. Killing its Undead Blade freed Alain at stage
53. The fourth barrier stayed up until all four ghosts reached their
individual markers. The Tomb then advanced through stages 55, 56 and 70.

Picking up the cuirass originally left the quest at stage 70. Its placed
script had a GameMode block and an OnAdd player block. The pickup now carries
the script instance into the inventory and fires OnAdd after the item is
committed. The replay advanced to stage 80. A separate process loaded and
resaved the single cuirass with its inventory script owner.

Run this check from the repository root:

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
d="$r/sancre-faction-door-course-01"
a="$r/sancre-armor-course-01"
python3 scripts/verify_sancre_shrine.py "$d/$s/AlainFreed.omwsave" "$d/$s/ShrineDispelled.omwsave" \
  "$a/$s/ArmorRecovered.omwsave" "$r/sancre-armor-cold-01/$s/Reloaded.omwsave" "$d/console.log" "$a/console.log"
```

The armor replay used executable SHA-256
`3a9dd5d5b95e00ce782a27f32396be2f6a64bd24d458852c78fbed023357e9ff`.
All 2,371 engine tests passed in
`build/bruma-integration/sancre-armor-checks-01/verification.json`.

## Revisiting Casnar's original cell

Casnar reaches his Tomb marker just over 133 units from the nearest pathgrid
node. Revisiting the Hall of Judgement used to reject this arrival and restore
his old physical position. He then had to travel to the Tomb again. Promotion
now validates the final stretch from the consumed pathgrid route to the
package destination.

Both comparison runs loaded PrisonEntrance, stayed in the Prison until Casnar
signalled his arrival, then walked through the hub and reentered the Hall.
In `sancre-casnar-revisit-baseline-02` the CasnarAfterHallRevisit save placed
him back in the Hall. In `sancre-casnar-revisit-candidate-02` the same save
placed him at marker 036655 in the Tomb. The runs and their AI traces are in
`build/bruma-integration/replay/`. The full engine run passed 2,371 tests in
`build/bruma-integration/sancre-final-leg-checks-01/verification.json`.
