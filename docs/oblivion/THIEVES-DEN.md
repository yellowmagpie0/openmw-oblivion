# Dunbarrow Cove

[Campaign controls and local evidence root](HORSE-ARMOR.md).
Runtime 3c18c21619fb. Same [earned Listener stipend](FROSTCRAG.md)
as Frostcrag, Repeat 7e0cf651b400, originally at −100.
Normal difficulty for this course. Isolated order
Oblivion.esm and DLCThievesDen.esp bade981f2c66,
stock archives plus DLCThievesDen.bsa and usual observers.
Save hashes below are SHA-256 prefixes. See the named
runs in the corresponding `.review` files for disk
versus live checks.

## Finding the cove

C1 c055. After character generation and out of combat,
003e84 set stage 10 and showed 01a4f3 with flags 3
at 11:58:48. Selected the quest (`start.png`).
Rumor 036d0dd6bc91 with 4,019 gold and no upgrades.
Left the sanctuary as in the Brotherhood course.
Cheydinhal b272a5f06b5b. Visited Castle Anvil and
Anvil Castle Gate. The castle courtyard and city are
separate worldspaces. Gate 8726f734531f retained 10.
See `start.log` and `c055.review`. Status 143 during a
later trip to the lighthouse. Disregard the autosave.

Cold c058 from Gate. Chose the new travel marker directly.
Dunbarrow Cove at 12:07:37, proximity advanced to 11
at 12:07:46 and ran the entrance unlock result.
Coast 2e9d0b438206. See `port.png`, `cove.png`,
`unlock.png`, `ashore.log` and `c058.review`.
Exit 143 during the subsequent swim.

Cold c061 from Coast. Swam to the entrance and used
02c385 at 12:12:14 to enter AnvilCastleSmugglersCave
02c37e. No lockpicking or key needed.

## Combined marker

C3 c060 from the same Gate, with [all eleven
files](HORSE-ARMOR.md#adding-the-full-set). After the six
other notices, the same marker remained available.
Travel at 12:11:04, same quest update at 12:11:12.
Compare `gate.png`, `cove.png`, `unlock.png`, `ashore.log`.
Coast 378ed8677a2c at 6.93h in 00ac89, stage 11, 90 HP,
4,019 gold and both counters zero, matching isolation.
No crew rewards due. See `c060.review`. This compares
arrival only. See also the [Arena override](ARENA-PLAYTHROUGH.md#thieves-den-reset).

## Pirate captain

C2 c061. Grotto 441c0d6a210b, followed the submerged
ramp south to Knock 065bdbdc9a1f. Selected Flare,
entered via 001398. At 12:13:12 stage 15, Haven
347a8e76e632 with six enabled skeletons. Followed the
pier to 00eded, the captain's cabin. See `entry.log`,
`undead.png`, `cabin.png`, `c061.review` and commands
`do001`–`do006`.

**Reproduction before the fix.** Captain 2b918a13fb0b
and First 897c25c6dd08 are both mid-fight in 03347a.
At 12:15:43–12:16:44 the player was in front of 0178bb
at 89 units, equipped with silver dagger 025224, against
steel cutlass 03aa82. Both kept attacking. No melee hits
or misses committed during that exchange. Ten Flare
impacts over the whole fight dealt 60. First has Health
161 minus 60, empty passive ownership, player still
90, no deaths or quest increment. See `c061/process.log`,
`melee.log` and `dlc/oldFight.log`.

Base 011ada carries 02b532 plus 0c7694. The latter
runs 0c768b with only comments in both script events.
Rejecting it as an unknown effect dropped even the
companion resistances and blocked physical hits in either
direction. The creature visual check now recognizes an
empty start/finish pair after parsing. Active gameplay
commands still need a supported effect handler.

**Contact review.** e1d5ca9e17, runtime ad2063738628,
`den-passive-01`. 61 engine tests passed including
the commented shader regression and the installed
winning inputs. Compared `creature_inputs` to the
shrines integration XML. Only the 15 skeletons using
the three inactive shader abilities 0c7692, 0c7694 or
0c7696 changed. All resolve one passive ability and
no leveled contact spells. Rejections fell from 76 to
61 of 992 creatures. Filtering the A3 `contact-risk.tsv`
leaves 31 of 39 direct exposures and 3,500 of 3,722
possible leveled placements. See `resolution.log` and
`dlc/compare.py`. This measures resolver coverage. Only the captain was replayed here.

Cold c064 from c061 First confirmed contact both ways.
5 dagger hits for 24.64 and three Flare impacts.
18 cutlass hits killed the player at 12:28:05.
See `process.log` and `failure000.png`.
