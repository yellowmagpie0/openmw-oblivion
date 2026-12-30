# Post-campaign handoff

[Milestone A](MILESTONE-A.md) is the historical baseline. Update the
[editable inventory](../../scripts/data/oblivion_compat/coverage/) with new
evidence. Keep unrelated branches open.

**B1 and B2 through [Gladiator](ARENA-PLAYTHROUGH.md#gladiator) passed.**
Normal difficulty, 15 of 21 bouts and 17 of 26 opponents (16 on the paid branch), 5 of 7 promotions.
Fixed activator restoration (`0fec75e242`), scripted Lock on open doors
(`91c81be56c`), allied arrow retaliation (`6e55fb0967`) and mixed Light
and elemental weapon hits (`a529a897b2`). Keep disqualification, light
raiment and the combined Thieves Den override separate. Held attack
timing remains open under E1 and cleanup under F5.

B2 to Hero partial. [Mobile NPC decisions](ARENA-PLAYTHROUGH.md#b2-dependency-for-the-three-gladiators)
verified through b135/Guard16 and b136 after three-fighter losses.
[Scripted armor saves](ARENA-PLAYTHROUGH.md#saving-after-dropping-scripted-armor)
repaired after a failed save in b142. [One kill](ARENA-PLAYTHROUGH.md#three-gladiators-at-level-4)
persisted in b147/Left2, then defeat. Level 4, claymore, lightened
load and one healing potion insufficient. Revisit 18ae70, 18ae6c,
18ae6d with better equipment or training, then 18ae6f and 18ae6e.
B3 [MS52](GRAY-PRINCE-PLAYTHROUGH.md#gray-princes-training) stage 100
and training passed. Championship effects and alternative still depend
on B2. Keep `b137/Blades` without MS52. B2-6d
[scripted sales and buyback](ARENA-PLAYTHROUGH.md#bartering-scripted-inventory)
passed. Resume at `b158/Funds` under `/mnt/work/openmw/b-01b1e0a2d8`
with +3 Athletics, Block and Blade, 932 gold and repaired equipment.
Buy healing at the Gilded Carafe for bout 16.
See `b122/Booked14` for E1 humanoid casting and `b130/Quicksave`
for stalled movement at the grate under F5.
