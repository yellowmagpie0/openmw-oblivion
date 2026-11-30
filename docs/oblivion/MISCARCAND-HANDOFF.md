# Miscarcand

Resume from `miscarcand-guardians-course-01/user/saves/Bendu_Olo/KingsPassage.omwsave`
under `build/bruma-integration/replay/`. The player carries the Great Welkynd
Stone at stage 30. Both zombie guardians died fighting the player. The King
carries the key to the locked passage. Return the stone to Martin after
escaping Morimath.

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
