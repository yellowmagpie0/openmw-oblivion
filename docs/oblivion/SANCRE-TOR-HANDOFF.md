# Blood of the Divines

Resume the corrected playthrough from `ValdemarGhostDoor.omwsave` in
`build/bruma-integration/replay/sancre-faction-door-course-01/user/saves/Bendu_Olo/`.
Return to the hub, take the Hall of Judgement entrance to the Catacombs and
free Alain. All four ghosts must reach the Tomb before the final barrier
falls. Retrieving the armor and delivering it to Martin remain open.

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
