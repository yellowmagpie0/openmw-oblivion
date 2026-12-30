# Repairing the Orrery

Normal difficulty. Same [controls, profile and evidence
root](HORSE-ARMOR.md) as Horse Armor. Isolated load
Oblivion.esm then DLCOrrery.esp b1533ce31acd with
DLCOrrery.bsa. Observers and the usual stock archives.
Runtime cab8ec3b561e. Save IDs below are local SHA-256
prefixes. Reuse the [prior combined run](M19-UI-EVIDENCE.md#guard-dialogue-quest-markers-and-saves)
for the independent opening and dialogue check.

## Bothiel's note

C1 from b234/Rested. Level 5, MQ01 at least 88, out of combat.
At 09:37:33 c014 added 11b9fd, set 11b9fb to 10 and
revealed Camp Ales. At 09:37:36 all five carriers had
run through Enable and PosWorld. Read and scrolled
the note in Books. See `notice.png`, `bothiel.png`,
`footer.png` and `signed.png`. Letter 78ea7032972d.
Independent [combined opening](HORSE-ARMOR.md#adding-the-full-set)
from the same seed in c010/Bundle. `dlc/orr.py` reports
matching variables, inventory, marker, doors and
positions (rounded units) in `c014/stage.log` and
`c010/orr.log`. Installed names and local IDs:

| Camp | Carrier | Cargo |
| --- | --- | --- |
| Ales | 129c3e | Undelivered Letter 11c3d2 and cog 11bee8 |
| Brotch | 129c40 | Cog 11bee9 |
| Dagny's | 129c41 | Coherer 11bee5 |
| Bodean | 129c42 | Cylinder 11bee7 |
| Varus | 129c43 | Tube 11bee6 |

Left through 0379af. Plaza db981497d9cd. Camp Ales
visible, unavailable for travel (`campmap.png`,
`chosen.png`). The winning plugin resets FNAM from
02 to 00 on 0175f3, 0175e1, 0175f5 and 0175f9.
0175e3 already has 00. ShowMap here only supplies
visibility. No travel bypass. Both c014 saves matched
live. Fresh c015/Course 6a3d88c6ddae retained the
stage, note, marker, all five carriers with their
cargo and the doors (`start.log`). C1 passed. A
single combined recovery will check play beyond entry.
