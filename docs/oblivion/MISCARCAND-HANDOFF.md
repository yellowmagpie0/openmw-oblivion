# Miscarcand

The playable course starts with Martin's assignment in the West Wing. See
[SANCRE-TOR-HANDOFF.md](SANCRE-TOR-HANDOFF.md) for the save and its verification.
From that save the player left through the West Wing exterior door, used the
world map to travel to Kvatch and followed the exterior pathgrid toward the ruin.
MiscarcandRoad140 in `miscarcand-course-01` is on this route. The remaining
course includes the descent through Sel Vanua and Morimath and returning the
Great Welkynd Stone to Martin.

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
