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
  reopened the red gate and moved **18ae6a** to 091b7d. Saved `Second`.

B1 passed. The first legal bout now has evidence from entry through cold
eligibility. One of the 21 regular matches is won. Next is B2 from Second
to the first promotion. Disqualification stays a separate branch. The
inventory keeps the Thieves Den override separate until combined play.
