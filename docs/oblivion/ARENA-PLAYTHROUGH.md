# Arena playthrough

## Starting point and controls

Started at `01b1e0a2d8` from a copy of the earned level 2 main quest
`main-auto732/Champion` (SHA-256 prefix `a424d0826822`). Oblivion.esm and
official archives, normal difficulty (0), Imperial Warrior, 126 health and
5 gold. Used the campaign observers, movement, aim and activation controls,
mouse and keys for menus, travel and attacks. No console state changes.
Interactive runs, with manual steering. The older map and equipment driver
needed different clicks and two corner approaches needed shorter steps.

Local evidence root `/mnt/work/openmw/b-01b1e0a2d8`. Each run has
`process.log`, `events.jsonl`, observer snapshots, input files and
`userdata/saves/Bendu_Olo`. Hash prefixes below refer to saves unless
marked otherwise. Use `oblivion_campaign_runtime.verified_states` for
the disk and live comparisons.

## First bout

- `b101` left the Armory and travelled by map to the Arena. Entered the
  Bloodworks through 037873 and spoke to Owyn 127672. INFO 029ca6 and
  00c1b7 gave Arena rank 0 and ArenaDialogue 20. Equipped the heavy
  raiment 029921 and kept the Dragon helmet and silver dagger. Dropped
  two spares to get under the carry limit. Ready for a Match opened
  127670 and moved 18ae5b into position. Used door 127671.
- `Inside` (`c8d1dec8f661`) preserved that entry before the first loss.
  The counterattack driver missed most swings. Death paused quit and the
  harness killed that process. A new process `b102` loaded Inside. The
  announcer, gates 091b7e and 091b7f and StartCombat ran. Closing to
  melee range and quick strikes killed 18ae5b, credited to the player.
  `Winner` (`d8bbd7ef6386`) recorded FightOver and one kill. Health
  fell to 37.39, dagger condition to 54.5 and raiment to 1908.7.
- Through 091b75 back to the Basin 037978, `BasinFailed` showed the
  problem. UseBasin was set, the message appeared and health stayed at
  37.39. Cast from 092281 was deferred. On the patched runtime
  (`bfd17197f7de`, `b103`), reloading Winner and repeating this route
  delivered 092282 at impact to the player and six nearby actors.
  Health returned to 126. No separate Shivering Isles replay here.
- Owyn's greeting 027668 gave 50 gold (5 → 55) and one fame (18 → 19).
  ResetInterior ran on 091b46. Arena stopped at 10, the three helper
  quests stopped and the temporary faction cleared. The paid save
  `b103/Paid` (`bf9db5b534f2`) retained first win and one kill. The
  separate Thieves Den override and a disqualification remain untested.
- Focused gates `restore-01` passed 72 checks including the installed
  master and the new activator flight save case. After a local variable
  rename and reusing the same type check, `restore-02` passed the 69
  fixture checks. Commit `0fec75e242`, runtime `f9b02f53b9d6`.
- `b104` loaded Paid after a clean quit. `Cold` retained 126 health, 55
  gold, 19 fame, rank 0, stage 20, equipped gear and condition, the
  defeated opponent and reset. Ready for a Match now gave INFO 00c0e6,
  activated the red gate and moved **18ae6a** to 091b7d. Saved `Second`.
  The next physical crossing failed. See [locking the gates](#locking-the-gates).

B1 passed through cold eligibility. Disqualification and the Thieves Den
override remain separate branches.

## Locking the gates

The first payment and second booking succeeded, yet the next walk
failed in `b104`. `Paid` and `Cold` had lock level 100 **and an open
pose** on 127670 and both match gates. Booking 00c0e6 unlocked and
activated 127670, switching it to *close* (`Second`). `Blocked` showed
that completed pose, the player against the bars and no way through by
activating the gate. This was a physical progression defect.

The installed 1.2.0416 executable (SHA-256
`a8f313845c1545e9a60e1e995961eef4c033115da9443f6d756341df3c2b7dc6`)
confirms the missing behavior. Static instruction check, no execution
stubs. Lock 1072 at 00504a10 checks reference flag 4 via 004d8260 and
0041f830. If set, 00504a71 calls 004de460 with (0,1) before writing the
lock. That path checks base type 18 hex via virtual slot +170 hex,
clears the flag, and handles Open and Close sequences if resident.
GetOpenState 004f5520 → 004de660 uses that flag for the open (1) versus
closed (3) endpoint even without a live animation. This supports closing
on scripted Lock independently of the authored default. No original-game
animation timing claim.

Reproduce from `b103/Restored` (after the first Basin, before payment),
speak to Owyn, save, quit, reload, book the second fight and walk up to the
Arena. The old already-locked saves retain their recorded poses.

`gate-01` passed 31 engine checks including relocking a default-open
offscreen door across save and restore. With runtime `80602ea3fb01`,
`b105/PaidAgain` preserved the same reward. Both inactive match gates
were fully closed and the active gate was 84% through closing.
After a clean quit `b106/Cold` continued that motion and retained the
same rank, one kill, gear, fame and 55 gold. Booking 00c0e6 now opened
127670. Walked through it and used 127671. The announcer ran again,
both match gates opened and 18ae6a started combat. This checks the live
and unloaded script Lock paths without changing the authored default.

## Brawler

Normal difficulty throughout. `b106` lost to 18ae6a after 18 dagger
hits and a focus timeout. A copy of its `Second` in `b107` took an
iron claymore (0ad460) from the Bloodworks, dropped the spare bow and
club and equipped the sword at 289/290 encumbrance. No bounty. The game
session ended with signal 15 on the next ramp approach, with no reported
engine fault. `b108` resumed `Armed` (`7c67936d5df1`) and used longer
range and held attacks with the claymore.

- 18ae6a died with the player as killer. `Won2` recorded 53.92 health and
  two kills. After the Basin, 01dc4d gave 50 gold and one fame.
  `Paid2` recorded 105 gold, 20 fame, 126 health, all three gates shut
  and the temporary faction cleared.
- Booking 00c167 opened the gates again in the same process. Archer
  18ae6b fired ten arrows before dying to the player. `Won3` had 81.96
  health and three kills. After another wash, 01dc4c promoted the player
  and paid 100. `Paid3` had 205 gold and 21 fame with no bounty.
- Track one possible combat issue under E1. Six held claymore attacks
  against 18ae6a selected six standard swings and six power attacks.
  The two separate hits at 21:11:35 and 21:11:36 in `b108/process.log`
  provide a timing case. The expected behavior of held input is open.

`b109/Cold` from `b108/Paid3` retained rank 1, 205 gold, 21 fame,
the three kills, condition and equipped gear. 01c284 moved 18ae66
to 091b7d for the next match (`Fourth`). First promotion passed.
