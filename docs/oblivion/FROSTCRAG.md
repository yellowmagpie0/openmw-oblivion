# Frostcrag Spire

[Campaign setup and local evidence root](HORSE-ARMOR.md).
Runtime e8475bf7a81d (merchant changes 981bed2fdf).
Isolated Oblivion.esm, DLCFrostcrag.esp ade513328290,
then the usual observers. Stock archives plus DLCFrostcrag.bsa.
The verified Brotherhood stipend under
`/mnt/work/openmw/campaigns/ctest/campaign-tests/brotherhood-iazmkpvp/stipend`
supplied Repeat 7e0cf651b400, with 4,019 earned gold.
The original checks used difficulty −100. Rechecked that
save against verified.json and the Listener verifier
(`dlc/seed.log`). New play at normal difficulty (0).

## Inheritance

C1 c024. Outside combat in the Sanctuary at 12h,
000d53 advanced to 10 at 10:49:26. Selected the quest,
opened and scrolled the deed. See `start.png`, `deed.png`
and `right.png`. Deed 7b3eb6d23e0c. `dlc/spire.py` in
`inherit.log` shows the key 000d50, deed 000d52, rank
zero in 00173e and marker 000d51 revealed for travel.
No new cell ownership yet. Chest 00124f disabled and
unowned, four receipts and two candle sets.

Walked out through 02504f, 0362d4 and 030444. Used
the world map in Cheydinhal. See `markers.png` and
`confirm.png`.
Mounted DLCFrostcrag.bsa. Cheydinhal b453d6a9e8be to
Mountain 41274fff4f6b by fast travel (10.8 game hours).
All three c024 saves matched the recorded live states.
Fresh c025/Snow 22f8f5c53560. Compare `c024/slope.log`
and `c025/fresh.log`. Same items, rank, stage, quest
variables, marker, vendor and stock. C1 passed. Walk
from the marker to the arrival trigger for C2.
