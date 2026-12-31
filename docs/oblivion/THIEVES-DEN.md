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

Cold c066 from the same First on ad2063738628.
Used two Weak Potions of Healing and a Potion of
Sorcery after trading hits. Recovered 98b616756c4a
at 57.67 HP. The driver's idle acknowledgement
timed out while the inventory was open. Resumed
after closing it. Over the encounter 24 cutlass
hits for 122.92 damage, 10 dagger hits for 40.30
and 10 Flare impacts. Death callback for 0178bb
at 12:31:05, player credited. Cleared 374419f7f2bd
at 7.1 HP refers to the captain alone. Stage 15,
counter 1/7. Waited four hours. Berth 57649c4e7a79
restored 90 HP. See `potion.png`, `empty.png`,
`win.png`, `fallen.log`, `rest.log`.

Cold c067 from Berth on the integration relink
ede292fca9bd. Held bc391b6189d2 kept the
captain dead, killer, stage and counter unchanged.
Returned through 00eea5 at 12:35:13. See `hold.log`.

## Upper walkways

C2 continued in c067. Four Flare hits per pirate.
East 013dbd, south 013dbc, west 013dbb. Pier
ba6544cbf54a, South 93c03e356e6c, West e793e494a61d
show successive totals of 2, 3, 4 with all deaths
attributed to the player. Six enemy hits apiece
in the last two encounters reduced health from 90
to 40.7. After three hours' rest Watch 1aedac985d7b
restored 90. See `walk.log`, `watch.log`, `process.log`.
The south shortcut dropped the player into the water
below the two pirates instead of onto their deck.
Do not use c067 Planks 72d867e94d77 for the victory.

## Claiming Dunbarrow

Cold c070 from Watch. Patrol 568c41fc24e3
kept four deaths. Retraced the catwalk to the ramp
and engaged 013dbe and 013dbf together. Four Flare
impacts and four dagger hits. The two pirates landed
17 strikes for 69.73 damage. Both died by 12:43:29.
Planks 9012f790ae9f, six deaths, 20.3 HP. Waited
four hours and went north past the ramp. Gang
02f40635241a, 90 HP. The final 013dc0 died at
12:45:23. The quest immediately advanced to 18
and directed the player to Dahlia Rackham. Dismissed
the update after the idle check timed out. Seven
8d7c493bcbcb, 69.43 HP, 4,019 gold. See `pair.png`,
`two.log`, `cleared.png`, `last.log`.

Cold c073 from Seven. Own 0b85fd9a2908 still had
all seven deaths with the player as killer. All
seven bodies enabled inside the haven. Left through
00edee. Gone bad223e6199f in 02c37e shows all
seven disabled and the same credits and count.
See `persist.log`. C2 clearance passed.

## First hires

C2 continued from Gone in c073. Exit 02c54c
into Tamriel. Shore 9a463fb99237. Direct swim to
the ship failed. After steering away from the
rocks, travelled to Anvil Dock Gate. Dock
a37cdb3885d5 is inside the city worldspace.
Crossed through 006b97. Quay 7dc173d68e1f.
Reached the Sea Tub Clarabella through 09493a
at 12:55:56. Ship f17c15218429, 4,019 gold,
stage 18. Open 094af1 inside before approaching
Dahlia 00fd5e. See `port.log`, `topics.png` and
the driver inputs in `do007` through `do013`.

The upgrades topic 01602c offered seven choices.
Picked the fence, then reopened the topic and
picked the fletcher. INFO 01601f at 12:57:06
and 016021 at 12:57:27 each removed 1,000 gold,
advanced to 20 then 30 and enabled 01c258 then
01c25b. At 12:57:32 the quest enabled 01d111
and Zedrick 00ee17 and announced his arrival.
Dismissed both journal updates. Crew a5d6e4293d83,
2,019 gold, two upgrades and seven deaths. The
two later pirates and captain's quarters remain
disabled. See `fence.png`, `two.png`, `khafiz.png`,
`fletcher.png`, `paid.log` and `process.log`.

Cold c076 from Crew. Retained 84df4f62c5fa
kept 2,019 gold, stage 30, counts 7 and 2,
both shop parents, clutter, the fletcher and
Zedrick enabled. See `cold.log`, `c073.review`
and `c076.review`. These last two use local
`parallel_review.py` for the same hash, event
order and live versus disk checks in parallel.

**C4 partial.** One playable quest. The hire
transactions and first bonus pirate passed.
Return from c073 Crew to check the merchants
in the haven. Security expert, spymaster,
supplier and quarters are still unpaid. Four
more purchases cost 3,500 gold, so this branch
needs another 1,481 for the full set. Stage 100,
services, raids and repeat income remain open.

## Fletcher service

c121 returned from Dahlia's ship to the discovered Dunbarrow
Cove marker at normal difficulty. A pathfinding approach down
the south shore stalled after losing health. Fresh c123 used a
direct shoreline descent and swim and reached door 02c385
without health loss. Ordinary Space opened that door and
001398 to the occupied Haven. The two earlier hires and all
seven kill credits came from the earned crew save.

Melliwin 00ee14 was present at the fletcher's station in the
Haven at stage 30. Normal dialogue and Barter offered two Iron
Bows. The player bought one for the displayed 17 gold.
`c123/ThievesDenBeforeFletcherTrade` aedbb528b836,
`c123/ThievesDenFletcherBow` d2fd68e20e6b and fresh
`c124/ThievesDenFletcherBowCold` f87dba3ca2a7 matched
independent decodes. Gold fell from 2,019 to 2,002. The player
kept one Iron Bow, the vendor stock retained one, and the
stage and crew enable flags survived. See
`den-fletcher-cold.review` and
`c123/ThievesDenIronBowConfirmation.png`.

Melliwin appeared suspended sideways at her work location
during both regular dialogue and the cold load. The actor
was alive and the barter worked with ordinary activation
when aiming at the visible body. Keep this presentation
case for G with `c123/ThievesDenMelliwinTryTalk.png`,
`c124/ThievesDenMelliwinColdPosture.png` and the cold save.
The fence and raid proceeds remain open.

## Full crew and completion

An isolated branch from the earlier paid hires added 1,500
gold for this test. This gave Dahlia's customer 3,519 gold at
stage 30. With ordinary dialogue and normal difficulty,
c126 bought captain's quarters for 500 and hired the security
expert, spymaster and supplier for 1,000 each. It bought the
quarters first. All six original purchase stages completed,
including the earlier fence and fletcher. After leaving
dialogue the quest enabled the last two pirates, announced
their arrival and advanced to stage 100.

`c126/ThievesDenStage100FullCrew` 9a6a109725c4 and fresh
`c128/ThievesDenStage100FullCrewCold` 69a17c0793b1
matched independent save decodes. Both retained 19 gold,
all six upgrade parents, all three pirates and seven
original clearance credits. The authored quest reset its
upgrade counter after completion. See `den-full-crew-cold.review`
and `c126/ThievesDenFinalPendingJournal.png`. Continue with a
plunder order and its returned share in the captain's chest.
The physical services and contents of the newly enabled
rooms still need their own checks.

## Repeatable plunder

At normal difficulty in c128, Yinz'r accepted the original
plunder order after all six upgrades. Seven 24-hour waits
through the native Wait menu advanced the date from the
11th to the 18th of Sun's Dusk. The Fletcher script announced
the return and deposited 100 gold into chest 00eea7, the
level-one payment. The captain's cabin door 00eded opened
normally. Taking the gold raised the wallet from 19 to 119
and left the Smuggler's Key in the chest.

After an eighth 24-hour wait in the cabin, entering the
Haven again let Melliwin's script announce readiness. A
fresh c130 process retained the 119 gold, the emptied gold
stack and the ready crew. Scurvy John accepted another
order, resetting the timer from game day 77 to 85. The
second payout has not been collected. The first order set
the active raid flags while the pirates were still visible.
Their transfer to the holding marker was not verified.

The save decodes match the live observations in
`den-raid-cold.review` and `den-raid-repeat-cold.review`.
Keep `c128/ThievesDenCrewDeparted` d9e8b28135c3,
`c128/ThievesDenRaidRewardReady` 1c958b17543d,
`c128/ThievesDenFirstPlunderCollected` c886698b434b,
`c128/ThievesDenSecondRaidAvailable` dc0e9f34eeef,
`c130/ThievesDenSecondRaidAvailableCold` e5711ff1707d
and `c130/ThievesDenSecondRaidDispatched` 3b02df81f10b.
See `c128/ThievesDenRaidWaitDay7.png`,
`c128/ThievesDenPlunderChestOpened.png` and
`c130/ThievesDenJohnTopics.png`.


## Combined repeat dispatch and Khafiz trade

c154 loaded `c128/ThievesDenSecondRaidAvailable`
dc0e9f34eeef with all eleven official files. After the other
add-on notices, `c154/ThievesDenSecondRaidAvailableCombinedCold`
9639cd00b76e kept stage 100, 119 gold, the empty payout chest
and its key, the enabled crew and the ready flag. Ordinary
Space on Scurvy John 00ee0d chose the same original goodbye
INFO 013dcb as c130 and selected departure package 01602f.
`c154/ThievesDenSecondRaidDispatchedCombined` b00e2e992f98
retains the second order. See `den-raid-combined.review` for
the isolated and combined state comparisons.

The isolated player then used Khafiz's ordinary barter service
to sell 30 Steel Arrows for 30 gold.
`c130/ThievesDenKhafizArrowSale` 23492dde356f kept 149 gold.
The sold stack had a prior owner and the engine's fenced-item
counter stayed zero. This verifies a trade with Khafiz.
A sale of an item known to be stolen remains open.

## Review

C1–C4 cover one playable quest, seven skeletons, all six upgrades
and an accessible captain's cabin. Normal fletcher purchase and
the first 100-gold payment survived a restart. Cooldown and a
repeat dispatch passed in both configurations. The all-official
Arena reset also matched the Thieves Den override. Other crew
services, an actual stolen-lot sale, crew travel to their
holding points and the second payout remain open. Track
Melliwin's sideways presentation and the stair route separately.
