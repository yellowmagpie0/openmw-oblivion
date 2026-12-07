# Shivering Isles playthrough

Follow the authored campaign from the Niben Bay rumor to the succession
and return to Cyrodiil. Bendu is an escaped prisoner who investigates
the door, lets the guard handle the disturbance, and hears Haskill out.
The playthrough uses normal difficulty, game controls for movement and
activation, and the in-game journal and map. The replay driver steers
through player controls and saves checkpoints through the game menu.

## Current checkpoint

Resume from `ShiveringIslesWaitingRoomReentered` in
`build/bruma-integration/replay/isles-niben-portal-roundtrip-07`.
A Door in Niben Bay is at stage 20. Next, sit across from Haskill and
verify the decision to defer, the return to the waiting room, acceptance,
and the transition into the Fringe. The Gatekeeper approaches, both
gates, both courts, and the remainder of the campaign still need runtime
coverage. The direct-discovery route and initially declining Gaius
also need separate replays. Compare the black portal surface after a
reload and the bright lines in the waiting room with the original game.

## The rumor and the Strange Door

The course uses the official GOTY `Oblivion.esm`, the Shivering Isles
archive-loader plugin, and the expansion's meshes, textures, sounds
and voices. Its input is the earned sewer exit from
`build/oblivion-compat/sewer-regression/focused-closure-01/exit/reload/course`.
The setup using the Knights finale lacked MQ01 stage 90. The sewer exit
had the required stage and an unstarted Niben Bay quest.

In `isles-niben-sewer-03`, Bendu waited 24 hours, read the rumor, selected
its quest marker and travelled to the Bay Roan Stables. Its
`ShiveringIslesNibenRumor` save contains stage 10 and the rumor journal
entry. The same entry and player position survived the cold load of
`ShiveringIslesBravilDeparture` in `isles-niben-bay-04`. The wait logged
nine base-game package diagnostics and still completed.
The crossing resumed from Bravil in `isles-niben-bay-05`. Bendu swam
to the island, discovered A Strange Door, and watched Gaius defeat
Belmyne. He asked Gaius what had happened and said he would go in.
The four parts of the gate speech played and the journal reached 20.

## Portal entry and return

The baseline stopped the door script at `SetPlayerInSEWorld`
when Bendu pressed Space at the ready portal. The stage-20 save
`ShiveringIslesPortalBlocked` retained Bendu in Tamriel, Belmyne dead
at Gaius's hand, and the realm flag clear.

The command now writes the existing saved realm flag and republishes
the associated bounty view. The original 1.2.0416 command at
`0050EA30` stores the truth value of the extracted integer in the
Player byte at `+0x116`. The pinned executable probe tested 14 cases
with the argument extractor stubbed. See `original-player-realm.json`
in `build/oblivion-compat/shivering-isles`.

`isles-niben-portal-fixed-06` loaded the blocked save. The same Space
activation crossed to Haskill in `SEGreetingRoom` and enabled the Isles
jail markers. `isles-niben-portal-roundtrip-07` cold-loaded that checkpoint,
returned through the opposite door and reentered the Isles. The realm
flag and five jail markers switched in both directions. The two bounty
balances, Belmyne's recorded death and the stage-20 journal survived.
The `portal-*.json` save audits are in
`build/oblivion-compat/shivering-isles`. Named replays are under
`build/bruma-integration/replay`.

The runtime matches the CMake-built game executable, SHA-256
`0d5933002404c94910051e62dad8cd8d238c602f63a5d499013f0817d9603925`.
All 2,441 engine tests passed in
`build/oblivion-compat/shivering-isles/player-realm-integration-03/verification.json`
on source fingerprint
`2063749e1bab84b064de376b9566ba875be86e3b705629fff09c122069b7d22b`.
