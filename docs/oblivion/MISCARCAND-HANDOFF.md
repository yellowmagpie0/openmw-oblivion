# Miscarcand

Resume from `miscarcand-depths-01/user/saves/Bendu_Olo/MiscarcandEntrance.omwsave`
under `build/bruma-integration/replay/`. The player entered Miscarcand through
its exterior stone door, and the quest journal advanced to stage 20. Continue
through Sel Vanua and Morimath and return the Great Welkynd Stone to Martin.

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

## Great Welkynd Stone pickup

An isolated diagnostic loaded MiscarcandAssigned and used MoveTo to place the
player beside the stone. Both runs then activated placed reference 01E6FC.
In the baseline the player acquired the stone, MQ12 stayed at 10 and the King
remained disabled. The candidate transfers a placed miscellaneous item's script
to the inventory singleton when it has an OnAdd handler. GreatWelkyndStoneScript
then advances MQ12 to 30, enables the King and both guardians, locks the two
pit gates at 90 and opens the hidden wall and stairs.

The save check also verifies the player owns the only stone and its script
retains the opened local through a fresh-process reload. Run from the checkout.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
c="$r/miscarcand-stone-probe-candidate-01"
python3 scripts/verify_miscarcand_stone.py "$c/$s/StonePickupProbe.omwsave" \
  "$r/miscarcand-stone-probe-reload-01/$s/Reloaded.omwsave" "$c/console.log"
```

The baseline is in `miscarcand-stone-probe-baseline-01`. All 2,371 engine
tests passed in `build/bruma-integration/miscarcand-stone-checks-01/verification.json`.
