# Knights of the Nine playthrough

Follow the official `Knights.esp` campaign from the Anvil chapel attack
through the pilgrimage, the Crusader's relics and the defeat of Umaril.
Use the Prophet's map and ordinary travel to visit the shrines. Play Bendu
as a pilgrim who helps the chapels, speaks humbly to the Prophet, and uses
the relics as he earns them.

## Installing Knights on an existing save

The base-game checkpoint `MagesGuildMageAnvilArrival` failed to load in
`knights-entry-01`. Knights replaces the chapel altar at 010491 and
deletes several placed objects, including 0354AB. The first rebuilt
run passed reference admission and then rejected the old Altar of Mara
script revision in `knights-entry-fixed-06`.

Save admission now uses the content override history to retire saved
object state for confirmed replacements and deletions in newly added
plugins. When such a plugin overrides a script, the loader checks its
previous compiled declaration and carries matching locals into the
winning revision.

`knights-entry-fixed-10` loaded the original save and wrote
`KnightsAdmittedBaseSave`. The independent `knights-entry-cold-12`
process loaded that save and wrote `KnightsAdmittedCold`.
`scripts/verify_knights_save_admission.py` verifies both resaves against
the original, including the changed and deleted objects, the altar
locals, player inventory, class, reputation and completed base-game
stages. The game binary SHA-256 was
`c67b1b17f8f6f6bf49d9fbbf997029085766d20accf2680790c75f069f262725`.

## Anvil chapel and the Prophet

The clean entry probe started on the road outside Anvil with the official
plugin and archive installed. In `knights-fresh-road-05`, the quest detected
the arrival outside Anvil and activated the chapel attack at stage 5.
Bendu travelled to Anvil and saved at `AnvilPilgrimageRumors`. In
`knights-prophet-clean-07`, he reloaded that save, entered the chapel
through the north door (030970), saw the desecration, and asked the Anvil
guard about the attack and the Prophet.

Outside the chapel, Bendu asked the Prophet about Umaril and Pelinal,
volunteered to seek the relics, and made no claim to fame. The final reply
(Knights 002ADB) advanced Pilgrimage to stage 10, granted one map
(Knights 000EDD) and set the Nine Divines rank to 0. Bendu opened the
map from his inventory. `AnvilBeforeProphet` is the dialogue branch point
and `KnightsPilgrimageAccepted` is the accepted checkpoint. Logs, saves,
and captures are in these named directories below
`build/bruma-integration/replay`.

In `knights-prophet-branches-08`, Bendu asked directly about the chapel,
initially declined the quest, then claimed worthiness. The Prophet
refused that claim and left the quest at stage 9. Bendu ended the
conversation and reopened it. Quest for the Relics was still offered,
and the humble answer led to stage 10 and one map. The two saves are
`KnightsProphetPrideRefused` and `KnightsProphetRecovered`.

In `knights-entry-penitent-11`, Bendu carried 11 earned Infamy from the
Taking Care of Lex checkpoint. Travel outside Anvil started the quest.
On returning to the chapel district, the Prophet used the penitent
greeting (Knights 00290A). The humble reply (002ADD) opened the same
Pilgrim's Way assignment. `KnightsPenitentAccepted` retains stage 10,
one map, 11 Infamy, and zero bounty.

## Pilgrimage

From the clean acceptance save, Bendu travelled to Whitmond Farm and
walked uphill to Arkay's wayshrine (175F0D). The prayer set stage 12
and left his Infamy at zero. `KnightsBeforeArkay` and
`KnightsArkayPrayer` preserve the two states. The shrine displayed its
clean-player message and OpenMW deferred its authored blessing spell.
In the isolated original game, the same prayer took Health from 80 to
90, with base Health at 80 and no additional increase on a second
prayer. The original probe and hash checks are in
`original-knights-arkay-09`.

The scripted wayshrine cast now applies the winning spell's timed Fortify,
restoration and disease cure effects. A second cast refreshes the effect.
`knights-arkay-fixed-14` records two ordinary prayers at Arkay, one journal
stage 12, and Health 90 with base Health 80. `knights-arkay-cold-15` loaded
the second prayer's save with the effect active and expired it after a
one-hour wait. `scripts/verify_knights_arkay.py` compares those saves with
the original fork baseline and the penitent's save. The live binaries have
SHA-256 `ed7a5b7ae751ca62b69936fa15c893f1f6be70c3c7fe0bf593c7dbae159d3789`
and `edb0984bd67d55f3b1c5de28ce7f2882e819ea65385f580cc2652fa403d985bf`.
The 215 focused component checks and 646 Python checks passed under
`build/oblivion-compat/knights/blessing-components-01` and `blessing-python-02`.
The original blue glow in the basin was absent from the fork captures.

The penitent visited Arkay by the road north of Anvil. The altar gave
the penance response and counted the prayer once. `KnightsPenitentArkay`
retains stage 12, 11 Infamy and 100 Health with a base of 100.

## Remaining acceptance

Continue both pilgrimage routes from the earned saves. Verify each remaining
prayer, Pilgrim's Grace, the shrine casting presentation and the Gray Cowl
branch. Then verify the vision, the relic quests and their alternative
orders, the final battle and the post-completion state.
Check save and reload at each transition that changes the active route.
