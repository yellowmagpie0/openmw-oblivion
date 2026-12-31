# Battlehorn Castle

[Campaign controls and evidence root](HORSE-ARMOR.md).
Oblivion.esm, then DLCBattlehornCastle.esp f8bd2baa13f1 and its
BSA a3ad9b25b354, then the two observer scripts. Normal
difficulty on runtime 57dabe282ce1.

## Siege approach

C1 from the earned Arena autosave b176/Autosave
afdb4c54db42. The save arrived by ordinary fast travel
at Chorrol North Gate. In c079 the original quest
00b089 reached stage 10 at 01:23:29 and revealed
marker 00b08b with flags 1. Dismissed the notice
and used Space on 06a805 to leave Chorrol at
01:24:44. Followed the exterior path grid west.
See `c079/battlehornNotice.png`, `c079/battlehornNorthGate.png`
and `c079/process.log`.

The dog Hjalti 00c515 killed melee marauder 013424
at 01:28:55. Its native OnDeath callback was handled.
At 01:29:01 the approach reached stage 18. The original
result ordered knights 00ca2c and 00ca3f into combat.
`battlehorn-north-gate.json` covers the base approach.
The last leg uses `battlehorn-final-approach.json` from
the official plugin's exterior path grid overrides.

BattlehornSiegeIsolated 2e4626635c50 matched the live
snapshot. The three other marauders were alive and the
marker remained revealed at flags 1. At (-88511, 97339,
16949) the player had 146 HP. Fresh c080 restored the
dead marauder with Hjalti as killer. BattlehornSiegeCold
cae85bae725f retained stage 18 and the three living
marauders. See `battlehorn-siege-isolated.review`,
`battlehorn-siege-cold.review` and
`c080/battlehornSiegeCold.png`.

C1 covered isolated discovery and siege initiation while
approaching the castle. C2 remains to cross the gate
threshold, defeat the remaining marauders, accept the
castle and verify ownership across a fresh launch.
