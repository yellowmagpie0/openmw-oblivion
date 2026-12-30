# Post-campaign handoff

[Milestone A](MILESTONE-A.md) is the historical baseline. Update the
[editable inventory](../../scripts/data/oblivion_compat/coverage/) with new
evidence. Keep unrelated branches open.

**B1 and B2 through [Hero](ARENA-PLAYTHROUGH.md#hero) passed.**
Normal difficulty, 20 of 21 paid bouts, 23 of 26 rank opponents, 6 of 7 promotions.
Fixed activator restoration (`0fec75e242`), scripted Lock on open doors
(`91c81be56c`), allied arrow retaliation (`6e55fb0967`) and mixed Light
and elemental weapon hits (`a529a897b2`). Keep disqualification, light
raiment and the combined Thieves Den override separate. Held attack
timing remains open under E1 and cleanup under F5.

[NPC melee decisions](ARENA-PLAYTHROUGH.md#b2-dependency-for-the-three-gladiators),
[scripted armor drops](ARENA-PLAYTHROUGH.md#saving-after-dropping-scripted-armor)
and [sales](ARENA-PLAYTHROUGH.md#bartering-scripted-inventory)
supported the remaining Gladiator fights.
[Gray Aegis](ARENA-PLAYTHROUGH.md#the-gray-aegis) passed after bfab22dee4
fixed active NPC resistance from worn apparel. Keep `b174/Entry20`
for regression. Discard the diagnostic victory in that run.
Resume `b175/Paid20` under `/mnt/work/openmw/b-01b1e0a2d8`
for supplies, then 18ae5a, 18ae59 and 18ae57.

B3 [MS52](GRAY-PRINCE-PLAYTHROUGH.md#gray-princes-training) stage 100
and training passed. Championship effects and alternative depend
on B2. Keep `b137/Blades` without MS52. B4
[betting payout and reset](ARENA-PLAYTHROUGH.md#payout-and-a-second-match)
passed before the title, including a next-day loss. Confirm access
after the title and check recurring champion fights separately.
See `b122/Booked14` for E1 humanoid casting and `b130/Quicksave`
for stalled movement at the grate under F5.
