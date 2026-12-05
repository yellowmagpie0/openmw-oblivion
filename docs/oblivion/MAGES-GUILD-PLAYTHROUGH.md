# Mages Guild playthrough

Carry Bendu Olo's earned saves from guild enrollment through the recommendations,
Arcane University assignments, and the Arch-Mage's duties. The current run uses
the installed Oblivion master, difficulty −100, and the normal dialogue, movement,
activation and magic controls. Learn quest spells as they become available and
favor spell solutions and spell combat. The initial Warrior baseline starts
from the [Bruma enrollment run](AZURA-GLOW-DUST.md).

**Campaign checkpoint** — Bendu is Arch-Mage with 23 Fame and a clear crime
ledger. Enrollment, all seven recommendations, the University assignments,
Confront the King and Alchemy Acquisitions reached stage 100. Bendu withdrew
eleven Vampire Dust from the ingredient chest. The final save is
`MagesGuildMageGuildCompleted` in
`build/bruma-integration/replay/mages-king-archmage-fixed-121/user/saves/Bendu_Olo`.
A fresh process verified the journal, rewards, and chest and inventory state.
Earana's linked spell quest remains available. Caminalda's NPC casting and
the apprentice robe's worn enchantment remain fidelity gaps. Part of
Irlav Jarol's corpse clips into the floor in Fort Teleman.

## Bruma Recommendation

Bendu loaded `JoinedAzuraMagesGuildMember` in the Bruma guildhall and asked Jeanne
about her recommendation and J'skar. The stage-10 result put the quest's Manual
of Spellcraft (06DDA1) in Jeanne's desk (0A4AB7) and enabled J'skar (01CEF1).
The quest's GameMode script (0302DD) then repeatedly failed on
`JskarRef1.HasMagicEffect CHML`. The baseline trace and stage-10 save are under
`build/bruma-integration/replay/mages-bruma-recommendation-01`.

The original executable identified in `build/oblivion-compat/mages-guild/original-exe.json`
uses command entry 00B0EA30 and handler 00505710. Evaluation at 004F8300 returns
zero for a missing actor or definition and sets the result to one when the
actor's effect list contains the requested code (006A1EA0). The fork now reads
applied native passive effect identities and the supported temporary Chameleon,
Weakness to Fire and Light applications. The focused regression covers an
applied Chameleon scroll, a numeric Chameleon value, an unrelated effect, and a
non-actor. All five selected tests passed in
`build/oblivion-compat/mages-guild/has-magic-effect-02`.

Volanaro's Prank response (0302D5) advanced the journal to stage 20. Its
`AddSpell` was deferred and Minor Latch Crack (01CEED) was absent from the magic
menu. `MagesBrumaLatchLearnedBaseline` and `latch-magic-menu.jpg` preserve the
attempt. The rebuilt binary (SHA-256
`8af7b32d7c0165fec6aa89aa519d47c900069a5c1a4a7cc86997f0d154232db4`)
cold-loaded that save and wrote `MagesBrumaQueryColdVerified` in
`build/bruma-integration/replay/mages-bruma-query-cold-02`. The journal retained
stage 20 and the unsupported query stopped. The save also shows that J'skar
still lacks his authored passive Chameleon (01EEF4), so the visibility check
remains false in this run.

### Learning Minor Latch Crack

For the magic-focused continuation, Bendu chose Mage through the original sewer
exit class review. The new character has Alteration 30 and qualifies for the
Apprentice spell. Bendu fast-travelled to Castle Bruma, joined through Jeanne,
started the search, and cast Heal Minor Wounds. The starting save for the
spell-grant replay is `MagesGuildMageBrumaSearchAfterHealing` in
`build/bruma-integration/replay/mages-class-review-01`.

At `mages-spellbook-replay-03`, Volanaro first gave the backfired-spell reply.
Bendu landed Voice of the Emperor on Volanaro, asked again while the 30-point
Charm was active, and agreed to the prank. Volanaro's original result advanced
the journal to stage 20 and taught Minor Latch Crack. The spell appeared in the
magic menu at cost 23. A separate process in `mages-spellbook-cold-04` retained
the journal, spell ownership and the magic-menu entry.

The spellbook now persists explicit additions and removals of native castable
spells. The magic menu and native cast ownership check share that spellbook.
`scripts/verify_mages_bruma_latch_grant.py` verifies the three campaign saves and
dialogue trace. The report is `build/oblivion-compat/mages-guild/latch-grant-04.log`.
All five focused engine tests and all 640 Python tests passed in
`player-spellbook-engine-03` and `player-spellbook-python-02` under the same
evidence directory. Both gameplay binaries have SHA-256
`50f373ff9fc0c30fe7dc3bb7f4893be2d6e51a7813539f3bcba5b0521cd9eb3a`.

### Opening Jeanne's desk

`MagesGuildMageAtLockedDesk` has the selected spell, a locked desk and one
Manual of Spellcraft inside it. The first cast reported that the selected
spell was unsupported. The installed master defines Minor Latch Crack as a
single target Open effect with magnitude 20 and the Alteration projectile.
The fork now uses the normal cast and projectile path to check the effective
magnitude against the native door or container lock level.

`mages-open-lock-replay-05` shows the projectile hitting Jeanne's desk with
effective magnitude 17.6. Bendu cast a Chameleon scroll, took only the manual,
and reached stage 30 with no change to crime. The fresh
`mages-open-lock-cold-06` process retained the unlocked desk before looting.
`scripts/verify_mages_bruma_open_desk.py` checks the locked, opened, reloaded
and looted saves. It also checks the spell release, successful desk impact,
Chameleon and journal advance in the trace.

The replay binary has SHA-256
`72dbf2db4cc1fd0281109179e3880d4481a839e0d156c02990dd949c90252594`.
The save verification and the 10 focused engine and 640 Python test results
are in `open-desk-06.log`, `open-lock-engine-02`, and `open-lock-python-01`
under `build/oblivion-compat/mages-guild`.

### Testing the nighttime reveal

Bendu returned to the living quarters at 10 p.m. Volanaro's object script
deferred the nightly Chameleon cast, and the saved J'skar still had no magical
Chameleon. After an ordinary two-hour wait, the Prank topic accepted the manual
and advanced to stage 40. Bendu waited until after 10 p.m. the following night,
then selected J'skar to start the reveal. The quest deferred Volanaro's Dispel
cast even as the script set `VolanaroCast` to 2 and `JskarVisible` to 1.
`build/oblivion-compat/mages-guild/night-reveal-07.log` records both deferred
casts and the saved state before and after the reveal. These flags alone leave
the reveal unverified. The next replay needs an applied Chameleon before
Dispel, removal through the original script, and Jeanne's final turn-in.

### Completing the recommendation

Volanaro's regular nighttime cast (083600) landed on J'skar through the
scripted projectile path. J'skar's saved state contained both the 100-point
timed Chameleon and his 100-point innate ability (01EEF4). Bendu delivered the
manual and waited two hours. Volanaro's Dispel (0937FB) removed the timed
effect and dispatched the filtered `OnMagicEffectHit DSPL` block. J'skar's
original script removed the innate ability. Its removal persists across
activation and cold loads.

Bendu spoke to the visible J'skar for stage 50, then reported to Jeanne for
stage 100. The quest is complete and stopped, and no bounty was added. A
fresh process loaded the stage-100 save and preserved the recommendation and
J'skar's final state. The saves and traces are under
`build/bruma-integration/replay/mages-night-chameleon-08`,
`mages-night-cold-08`, `mages-bruma-turn-in-08`, and
`mages-bruma-complete-cold-08`. The state checks are recorded in
`night-and-recommendation-09.log` and `bruma-completed-cold-08.log` under
`build/oblivion-compat/mages-guild`. The gameplay binary has SHA-256
`59d65a108421d7fc059074fcf51e5992954806b980bc260a10b514998ec98a66`.

The installed master defines both projectile spells and the innate
Chameleon. The original `Cast` targeted path calls 00699190 from 005020D6.
The disassembly is in `build/oblivion-compat/mages-guild/night-08`. Current
support covers single-effect NPC targeted timed Chameleon and full Dispel of
the supported timed NPC Chameleon effects. The original quest script owns
removal of the innate ability.

Cold loading the stage-40 checkpoint also retained the timed effect before
Dispel. The check is in `bruma-timed-chameleon-cold-11.log`. The 212 selected
component tests and 12 selected engine tests passed in `night-engine-11`.
All 641 Python tests passed in `night-python-10`. The final C++ build uses the
same gameplay logic and fixes the shared save-test offsets for schema 118.

## Chorrol Recommendation

Bendu fast-travelled from Bruma to Chorrol and asked Teekeeus about his
recommendation. Teekeeus directed Bendu to Earana (stage 5). Her offer
advanced the quest to stage 15 and enabled the Charred Remains at Cloud Top.
Reporting the offer to Teekeeus advanced it to stage 20 and revealed Cloud
Top on the map. The dialogue and stage-20 checkpoint are in
`build/bruma-integration/replay/mages-bruma-final-build-11`.

Bendu walked out the north gate and up to Cloud Top with Flare selected.
Taking the book from the Charred Remains advanced the quest to stage 30.
The save in `build/bruma-integration/replay/mages-cloud-top-12` shows the body
inventory empty, the book carried, and Cloud Top discovered.

After returning to Chorrol, Bendu gave the book to Teekeeus. The authored
result transferred the sole copy, granted the recommendation, and stopped
the stage-100 quest. A fresh process preserved both recommendations, the
book transfer, Cloud Top's discovery, and the unchanged crime state. The
turn-in and cold save are in `build/bruma-integration/replay/mages-chorrol-turnin-13`
and `mages-chorrol-cold-13`. The save and trace verification is in
`build/oblivion-compat/mages-guild/chorrol-recommendation-13.log`. The gameplay
binary has SHA-256
`643585a86bd1c2699b66dd5ea00cb97cb73a265e352eb81010bba8dc2df16b75`.
Earana's spell follow-up starts from this save.

## Skingrad Recommendation

Adrienne's request started the rescue and unlocked Bleak Flats Cave (stage
10). Sulinus suggested asking about the cave, Druja marked it on the map
(stage 15), and Adrienne taught Weak Fireball (01EF7F) at stage 17. The spell
appeared in the spellbook, but casting it produced the supported-spell prompt
in `mages-chorrol-cold-13`. The installed master defines it as a targeted Fire
Damage effect with magnitude 5, a 3-second duration and a 5-foot radius.

The player projectile path now accepts that timed area spell. It applies
resistance and the blast radius at impact, and saves the remaining damage on
each affected supported actor. Bendu walked to the cave and killed the first
zombie with one cast. Its health was 80 before impact and 69.5 in a save made
partway through the burn. A fresh process loaded that save, finished the burn,
and credited the kill to Bendu. The distant zombie checked alongside it took
no damage.

The 34 focused engine tests passed in `weak-fireball-engine-14`. The gameplay
checks are in `weak-fireball-runtime-14.log` under
`build/oblivion-compat/mages-guild`. The gameplay binary has SHA-256
`ebf2bce57f5f71e99d77866981be82d967ae5435a5b06ef9a0076589092605f4`.

Bendu used Weak Fireball on all seven zombies. Pulling the lever (03CE98)
opened the Rock Wall (03CE4C) and enabled its linked path points. The cave
save records seven player kills and the quest's monster-clear flag. Bendu
took Erthor's escort option at stage 70 and waited for him by the cave
exit. Erthor followed him outside, fast-travelled with him to Skingrad's
West Gate, and entered the guildhall.

Erthor and Adrienne ran their scripted conversation. Adrienne's
Recommendation response (02D937) completed stage 100, stopped the quest and
awarded one Fame point. A fresh process preserved both earlier
recommendations, the seven kills, Erthor alive in the guildhall and the
unchanged crime state. The gameplay saves and traces are in
`mages-bleak-flats-clear-15`, `mages-erthor-return-15` and
`mages-skingrad-cold-16` under `build/bruma-integration/replay`. The
state checks are in `build/oblivion-compat/mages-guild/skingrad-recommendation-16.log`.

## Cheydinhal Recommendation

Bendu spoke to Falcar in the basement and accepted the Ring of Burden task
at stage 10. After waiting until Falcar went to bed, Bendu found Deetsan on
the middle floor. Her Recommendation response (02E5E5) advanced the quest
to stage 20, granted the Well Key (0084D3), and taught Buoyancy (01FBB4).
The original spell record has manual base cost 34 and two 30-second
Alteration effects, Water Breathing and 5 points of Feather.

The first cast was rejected, and the magic menu lacked a cost. The fork now
computes one manual cost for spells whose effects share a school. Buoyancy
uses the normal player cast path. Both effects share saved ownership, and
the Feather amount accounts for casting effectiveness and carried weight.

The rebuilt game displayed a cost of 35 and reduced Bendu's displayed load
from 85 to 81. His breath stayed at 19 seconds underwater, where the
unbuffed control dropped to 14.9 at the same entry point. A fresh process
preserved 23.1 seconds of Buoyancy and both modifiers. Bendu took the ring
from Vidkun (02E5B0), reached stage 30, climbed out, and kept the ring after
both modifiers expired. The quest script disabled Falcar and unlocked his
room. The saves and traces are in `mages-cheydinhal-interview-17`,
`mages-cheydinhal-buoyancy-18` and `mages-cheydinhal-vidkun-cold-18`.

The record audit and gameplay checks are in `buoyancy-winning-records-18.json`,
`buoyancy-baseline-18.log` and `buoyancy-runtime-19.log` under
`build/oblivion-compat/mages-guild`. All 76 selected engine tests passed
and all 642 Python tests passed in `buoyancy-checks-21`. The gameplay binary has SHA-256
`3588bf8f7ccdc8899c41ac9f56a56e17c95bce0240ba1b158f2dcb25bb2e4300`.

Deetsan sent Bendu to search Falcar's quarters at stage 80. Minor Latch Crack
opened Falcar's level-7 drawers (00884D) with an effective magnitude of 17.6.
Taking both Black Soul Gems advanced the quest to stage 90. Deetsan's reply
(0175B2) took both gems and sent the recommendation. Stage 100 stopped the
quest, removed the Well Key's quest-item flag and awarded one Fame point.
A fresh process retained all four recommendations, the three taught spells,
the recovered ring and the unchanged crime state. The stage-90, stage-100
and cold save checks are in
`build/oblivion-compat/mages-guild/cheydinhal-recommendation-22.log`.

## Bravil Recommendation

Kud-Ei's Mage's Staff reply (02BA66) started the assignment at stage 10 and
gave Bendu one Beguile scroll (0150B9). The magic menu omitted the scroll, and
using it from inventory displayed “You cannot use this scroll.” Varon's reply
in the Great Chapel of Mara left the quest at stage 10 with disposition 43.
The baseline evidence includes `bravil-beguile-use-baseline.jpg` and
`MagesGuildMageBravilVaronBeforeCharm.omwsave` in `mages-bravil-varon-baseline-23`.

The installed Beguile enchantment (0148AF) defines a targeted 30-point Charm
for 20 seconds. The scroll now casts through the target projectile path and
uses the existing recipient-owned Charm effect.
The rebuilt game consumed one scroll at zero Magicka and applied Charm to
Varon (02F082). A fresh process preserved the active effect and disposition
73. With Charm active, Varon spoke about Ardaline and admitted selling her
staff to Soris Arenim. His original Mage's Staff reply (02F1EF) advanced the
quest to stage 20. The effect then expired, with the journal, crime state and
power history intact. [Original Charm rule evidence](VOICE-EMPEROR-ORACLE.json)

The record audit and runtime checks are in `beguile-winning-records-23.json`,
`beguile-baseline-23.log` and `beguile-runtime-24.log` under
`build/oblivion-compat/mages-guild`. All 37 selected engine tests passed in
`beguile-checks-24`. The gameplay binary has SHA-256
`f0b26bbe33eb2d450d59a36f50e225e6c235cce8bf1bab6c34f402eebff20f61`.

Kud-Ei's Varon Vamori reply (02C6A9) advanced the quest to stage 30 and gave
Bendu three more Beguile scrolls. In the Talos Plaza District, Beguile and
sheathing his weapon opened Erissare's Mage's Staff dialogue (02C55B).
Her clue advanced the quest to stage 40. Bendu took Soris's key (02C677)
from the desk upstairs, opened the level-50 basement drawers (02C0DB), and
recovered Ardaline's staff for stage 90. He used the recovery branch through
the desk and basement with zero gold and no bounty.

Kud-Ei accepted the staff (02C67C), sent the fifth recommendation and taught
Captivate (01C4AD). Stage 100 stopped the quest, awarded one Fame point,
cleared the staff's quest flag and removed essential status from Varon and
Ardaline. The fresh process preserved the five recommendations, the transfer
and the spell grant.
The saves are in `mages-bravil-talos-return-25` and
`mages-bravil-complete-cold-26` under `build/bruma-integration/replay`. The
state checks are in `build/oblivion-compat/mages-guild/bravil-recommendation-26.log`.

Captivate appeared at cost 18. With the spell selected and Kud-Ei in reach,
the cast displayed the unsupported-spell prompt. The attempt save and
`bravil-captivate-rejected.jpg` are in `mages-bravil-talos-return-25`.

The installed Captivate record defines 10-point Charm on Touch for 10
seconds. The rebuilt game used the normal cast and touch contact path. Bendu
spent 18.72 Magicka, and casting effectiveness reduced the effect on Kud-Ei
to 8.8 points. The fresh process retained the Charm timer, then expired the
effect. A missed cast spent Magicka and applied no effect. All five
recommendations and the crime state persisted.

The record audit and save checks are in `captivate-winning-records-27.json`
and `captivate-runtime-28.log` under `build/oblivion-compat/mages-guild`.
All 39 selected engine tests passed in `captivate-checks-28`. The replay
binary matched the verified build and has SHA-256
`6a8e0c711d7d4a971edc904513c3589275aabcad6311347d9d9eac66cb387970`.

## Anvil Recommendation

Carahil started the Anvil recommendation (02D32B) at stage 10 and gave Bendu
three Frost Shell scrolls (0888EF). The old magic menu omitted the scrolls and
the inventory rejected their use. The stage-10 rejection save and screenshot
are in `build/bruma-integration/replay/mages-anvil-carahil-29`. The winning
scroll and enchantment (05D22E) specify Frost Shield, 10 points on Self for 30
seconds. The PC manual describes the effect as both added armor and frost
protection. [Oblivion PC manual](https://assets.ctfassets.net/rporu91m20dc/35hpuLKJ2wsgsaWgKmsqaW/1ba5c2c99d147348094c06d0c8649b79/manual_oblivion-goty_pc_en-us.pdf#page=19).

The rebuilt runtime accepts the original scroll from the inventory or magic
menu, consumes one copy, and applies both bonuses at zero Magicka cost. A cold
reload retained 28.58 seconds out of 28.74 seconds at the first save. Both
bonuses expired together. A second cast while active refreshed the duration
while preserving the 10-point bonuses. The winning records and runtime checks
are in `frost-shell-winning-records-30.json` and `frost-shell-runtime-31.log`
under `build/oblivion-compat/mages-guild`. The 40 selected engine tests and
212 runtime-state tests passed in `frost-shell-engine-31`. All 643 Python
checks passed in `frost-shell-python-32`. The CMake-built and gameplay binaries
are byte-identical with SHA-256
`587f765ed5fa98ecf556d8692a7b1c03c04b1fb1e1d3360f6508209934036cc4`.

Bendu sold a potion to Felen for 38 gold, walked to Brina Cross, and followed
Arielle's instructions. The merchant cover and the room rental cost 10 gold
and advanced the quest to stage 30. Arielle's upstairs briefing set stage 35,
and 12 hours in the rented bed set stage 40 and moved the participants to
their ambush positions. The three saves through `MagesGuildMageAnvilBrinaAfterSleep`
retain 28 gold, all three scrolls and an empty crime ledger. A separate process
loaded the post-sleep save and opened the front door onto the Gold Road.

Morvayn's Peacemakers briefly unlocked and relocked during its daytime service
package before the barter with Felen. Retain the Anvil stage-10 trace
as adjacent shop-schedule evidence.

### Premature battle on the Gold Road

The initial stage-40 replay left the inn with the quest's `doonce` already
set to 6. Arielle and Roliand entered combat with Caminalda while her combat
local was still zero. Arielle killed her before the road greeting and the
baseline could be turned in at stage 100. Retain that save as failure evidence
in `mages-anvil-gold-road-32`.

Caminalda's active Wander package, CaminaldaHoldPosition (0817BC), has raw PACK
type 5. The script host gave that value to `GetCurrentAIPackage`, whose public
value 5 denotes Combat. The existing original-executable oracle confirms that
Wander maps to 13. The script host and general condition evaluators now use
the same mapping as the native IDLE evaluator. [Original package-query verification](M15-NATIVE-PACKAGE-QUERY-VERIFICATION.json).

The rebuilt replay retained stage 40 and `doonce` 2 through the inn exit,
advanced to `doonce` 4 along the road and had no premature combat
engagements. Inside the ambush range, Caminalda's stock script reached the
unsupported `SetForceRun` call before its greeting. The accepted checkpoint
for replaying the overnight movement remains `MagesGuildMageAnvilArielleBriefed`.
The baseline and corrected receipts are in `anvil-premature-ambush-33.log`
under `build/oblivion-compat/mages-guild`.

The 12 engine tests and 18 AI-condition tests in `anvil-package-query-33`
passed with exact inventories. The CMake runtime and gameplay binary are
byte-identical with SHA-256
`0175c3639ea46c741f780844cc31a88c3e4d02b2d932afe5ed2e483f1c633efa`.

### Road encounter and recommendation

A second stage-40 replay exposed a stale Current Location Wander route.
Roliand followed his old inn route after the quest placed him outside and
blocked the doorway. Caminalda's zero-radius hold selected a distant pathgrid
node. The original 1.2.0416 probe kept Roliand outside and measured Caminalda
at the same position on successive road observations after terrain settling.
The probe and executable hash are in `build/bruma-integration/replay/original-anvil-ambush-34`.
Current Location Wander re-resolves its route after a scripted cross-cell
placement, and a zero-radius hold uses its current position.

The original `SetForceRun` command table entry (00B0E968) routes to 0050C290.
The handler stores whether the signed argument is nonzero in the actor's
force-run flag. The fork now persists that flag with its actor and uses it
for the movement stance. The fresh normal replay restored the checkpoint
before sleep, left the inn directly, kept both battlemages outside and
found Caminalda within 63 world units of her authored marker. Her greeting
(030206) ran before her combat, followed by the battlemages.

Bendu used Frost Shell and killed Caminalda with two landed Flares after
moving past a rock that blocked the first shots. Her death advanced the
journal to stage 50. Arielle and Roliand survived. Carahil's Rogue Mage
response (03020C) awarded the recommendation and one Fame, disabled
both battlemages and stopped the quest at stage 100. The fresh process
retained all six completed recommendations, Fame 7, two Frost Shell
scrolls and an empty crime ledger. See `anvil-ambush-runtime-34.log`
under `build/oblivion-compat/mages-guild`.

Caminalda used unarmed combat in this run. Her stock spell list includes a
leveled target frost spell (0274B7). In a separate original 1.2.0416 scratch
probe, the stock greeting started combat. With the battlemages disabled in
that copy, Caminalda spent Magicka, falling from 267.00 to 220.91 over several
seconds of combat. The camera angle obscured the specific spell effect. The
original save and executable hashes matched after exit. See
`build/bruma-integration/replay/original-anvil-combat-38`.
[Original encounter guide](https://www.supercheats.com/guides/the-elder-scrolls-iv-oblivion/anvil-recommendation).

The 13 selected ownership and scripted speech tests passed with exact
inventory agreement in `anvil-ambush-exact-38`. That test binary rebuilt the
corrected scripted-speech fixture and reused the CMake-built ownership test
object. The ambush ran on SHA-256
`871e7293e7ebf69358f55ae58d1f3e2b286ca326ee6dd6e9d6d07b61093c27ef`.
The final cold binary preserves force-run flags for unloaded actors and has
SHA-256 `240dfa4ab1e5f07c62e0284a29cd801543633e6290a8e0e80045ff6ee04fa8da`.
The final cold receipt is `anvil-ambush-runtime-37.log`.

The separate CMake integration at `084ed85347` passed all 14 selected tests
with exact inventory agreement, including the directed StartCombat restore
fixture. See `anvil-ambush-integration-38/verification.json` under
`build/oblivion-compat/mages-guild`.

## Leyawiin Recommendation

Bendu continued from the cold Anvil save, travelled to Leyawiin and waited
for the guild's morning schedule. Dagail's acceptance (01E068), Agata's first
clue (033793), Kalthar's account (01E067), Agata's follow-up (033792), and
Dagail's second greeting (01FC4A) advanced the journal through stages 10, 20,
30, 35 and 40. Dagail's last response revealed Fort Blueblood on the world map.

The walk through Blackwood triggered stage 50 and discovered the Fort
Blueblood map marker. Bendu used Heal Minor Wounds between fights, Flare on
individual enemies, and Weak Fireball on groups, including two Marauders
caught by one cast on the first floor. Weak Fireball killed the Marauder
Warlord (03CD6A). Bendu took the Fort Blueblood Key (03CD2D) from his body and
opened the locked door (03CD66) on the way to Manduin's coffin.

Bendu took only Manduin's amulet (0347C8) from the coffin. The stage-60
checkpoint records the amulet in his inventory, the Kalthar door closed and
locked, the quest marauder marker disabled, and Kalthar placed on the fort
marker with force-run enabled.

Kalthar initiated the authored confrontation (033790). His response to
“Why do you want the amulet?” (03378F) removed his essential protection
and guild rank and started combat. Kalthar drew a dagger. One landed Flare
defeated him, and the journal advanced to stage 70. Bendu used Kalthar's key
to open the locked door, took the shortcut to the first floor and raised its
portcullis (03C328) with the lever (03C32B). The saved journal, ownership and
combat checks through stage 70 are in `leyawiin-fort-runtime-39.log` under
`build/oblivion-compat/mages-guild`.

### Dagail's handoff

Dagail took the amulet in the Seer's Stone response (034862). Her follow-up
greeting (034861) completed the recommendation and awarded one Fame. The
baseline recorded both keys' quest-item releases and deferred the amulet's
`SetQuestObject` call because the amulet is a clothing record. In the
isolated original 1.2.0416 probe, the amulet weighed zero and resisted a
normal drop while flagged. After the release command, it weighed 0.4 and
could be dropped. The command handler and probe are in
`build/bruma-integration/replay/original-leyawiin-quest-clothing-40`.

The fork now applies quest-item overrides to clothing, including its item
definition, displayed weight and cached inventory weight. Bendu replayed
the actual handoff from `MagesGuildMageLeyawiinBeforeDagail`. The fresh
process retained stage 100, all seven recommendations, the stage-90 University
invitation, one released amulet in Dagail's inventory, both released keys,
Fame 8 and an empty crime ledger.

The replay and cold load used SHA-256
`19d632484a31129803795c2d6f4782af4b69830b7d4920df2103026aa7ab53f6`.
The runtime receipt is `leyawiin-quest-clothing-runtime-40.log` under
`build/oblivion-compat/mages-guild`. The CMake build passed all 15 selected
quest-item and ownership tests with exact inventory agreement in
`leyawiin-quest-clothing-engine-41/verification.json` under the same directory.

## University admission and A Mage's Staff

Raminus Polus confirmed the seven recommendations in the Arch-Mage's Lobby.
His Recommendation response (034E12) completed Join the Mages Guild at
stage 100, promoted Bendu to Apprentice and granted the level-one Robe of
the Apprentice (0C8535). Bendu equipped it through the inventory. The robe's
winning enchantment (06B16B) calls for two points of Fortify Willpower.
Willpower stayed at 35 in the equipped save. Keep this reward fidelity gap
open while following the staff assignment.

Raminus's Mage's Staff response (0352B6) advanced the quest to stage 10
and revealed Wellspring Cave. The `MagesGuildMageStaffWellspringMarked` save
retains the robe and the journal entry before the cave expedition in
`mages-leyawiin-recommendation-cold-40`.

On the first Lake Rumare crossing, a mud crab (06E408) transmitted Swamp
Fever (098415). Bendu's Strength and Endurance dropped by 10 each, leaving
him with a 200-point carrying capacity and a 233-point load even with
Buoyancy active. The movement HUD displayed the raw TES3 key
`sNotifyMessage59`. The Oblivion HUD now uses the winning TES4
`sOverEncumbered` setting. Replaying `MagesGuildMageStaffLakeOverencumbered`
in a fresh process showed “You are over-encumbered.” when Bendu tried to
move. Compare `wellspring-lake-paused.jpg` in the original profile with
`native-overencumbered-notice-step.jpg` in `mages-staff-weight-notice-42`.
The rebuilt gameplay binary has SHA-256
`6029a97975bc6941ae2ecffa4203b890b11463705997b78cdb651bf1ccb91dd6`.
All four selected disease and Buoyancy tests passed with exact inventory
agreement in `build/oblivion-compat/mages-guild/wellspring-encumbrance-engine-42/verification.json`.

Bendu resumed from the healthy shore save, dropped the 150-weight Ring of
Burden onto land through the inventory, and used Buoyancy on both legs of
the crossing. He reached the east shore with 92 Health and no Swamp Fever.
The ring drop and lake crossing saves are in `mages-staff-wellspring-42`.

Bendu entered Wellspring Cave at stage 20, used Heal Minor Wounds along the
cave route, and defeated the four encountered necromancers with Flare and
Weak Fireball. Activating Zahrasha advanced stage 22. Bendu took her Wellspring
Cave Key and used it on the locked grove door. Noveni's forced greeting
(035548) started combat. Bendu found Eletta at stage 25, defeated Noveni
and both grove necromancers with Flare, and took the unfinished staff from
the stone chest at stage 30. He returned by fast travel and reported the
attack to Raminus (0355A8) at stage 40.

The University Iron Gate (06EE2A) stopped on the unsupported
`GetPCExpelled` command at stage 40. ObScript now reads the player's
existing faction expulsion state. A fresh process loaded the successful
Raminus report, opened the gate through the stock script, and crossed it
with the unfinished staff. The script closed the gate afterward. The
replay checks are in
`build/oblivion-compat/mages-guild/university-gate-runtime-43.log`. The
replay binary has SHA-256
`9d2fb141e58925541adcb396c9ec5afda3e822b67f6d56eaa5e4b7e44798feef`.
All 17 selected faction and door checks passed with exact inventory
agreement in `build/oblivion-compat/mages-guild/university-gate-engine-43/verification.json`.

The Chironasium entrance (02C40B) stayed locked at level 100 during Delmar's
daytime service. In original Oblivion 1.2.0416, an Apprentice could use it
by day and at night while the lock stayed set. An Associate saw “Needs a
key.” The reciprocal door (02C1CE) supplies the Mages Guild rank-1 claim.
Stock observations and screenshots are under `original-chironasium-daytime-44`
in `build/bruma-integration/replay`.

The fork now checks the resolved door claim during normal activation and
keeps the underlying lock intact. The exact campaign save replay entered
Chironasium with no key, lockpick, or crime change. All 29 selected door
and ownership tests passed. The receipts are `chironasium-door-runtime-45.log`
and `chironasium-engine-45/verification.json` under
`build/oblivion-compat/mages-guild`.

Bendu commissioned Delmar's fire staff, waited for it to be ready, and took
it from the Chironasium cupboard through normal interaction. The reward's
acquisition script completed A Mage's Staff at stage 100 and opened Ulterior
Motives. The first ordinary attack left its charge at 800 because the staff
cast resolver rejected all attached weapon scripts. The fire staff (0E9448)
has only the stock acquisition event. The resolver now accepts inventory-only
scripts through the script manager's existing stateless event check.

The earned `MagesGuildMageStaffFireEquipped` save fired once through normal
input with the fix. The cast spent 20 charge, matching the original 800-to-780
result, and preserved Magicka, crime state and the reward's script instance.
A fresh process retained the 780 charge and completed quest without another
cast or acquisition event. The runtime receipt is `staff-fire-cold-46.log` in
`build/oblivion-compat/mages-guild`. The replay binary has SHA-256
`070a1cd52a747b46835d52f8c3df7e212643e08b1fc418a9ed7b8f82715c3daa`.
The stock comparison is in `original-mages-staff-and-robe-43` under
`build/bruma-integration/replay`.
All 20 selected staff and door checks passed with exact inventory agreement
in `build/oblivion-compat/mages-guild/staff-cast-engine-46/verification.json`.

## Ulterior Motives

Raminus promoted Bendu to Journeyman and assigned the Count of Skingrad's
book (035678, stage 10). Bendu traveled to Castle Skingrad, entered the
county hall and spoke to Mercator Hosidus (035676, stage 20).

The ordinary 24-hour wait stopped at hour 11 for over two minutes.
The main-thread trace showed AI package completion dispatch repeatedly
sorting the saved references to add entries for unscripted actors.
Script lookup now reads existing reference state. The patched process
loaded the exact stage-20 save, completed all 24 hours in about 33 seconds,
and ran Mercator's next-day conversation (035672, stage 30).
The receipt, debugger stack, and 107 passing focused checks are under
`build/oblivion-compat/mages-guild` in `ulterior-wait-runtime-47.log`,
`ulterior-wait-caller-stack-47.log` and
`ulterior-wait-engine-47/verification.json`.

At the nighttime meeting, Mercator repeated his directions even though
the clock was past 2 a.m. The dialogue evaluator read the short GameHour
mirror as 2 and rejected the authored condition that requires a time
greater than 2. Original Oblivion 1.2.0416 evaluates GetGlobalValue at
`004F7330`, where it reads the float at global form offset `24h`. AI and
dialogue conditions now use the owned fractional clock for GameHour.

From the exact road save, Bendu used the ordinary one-hour wait and
approached Mercator. The dialogue read 2.31271 and selected the ambush
greeting (035A13). Bendu defeated all three attackers with three fire
staff shots, spending 60 charge with no crimes recorded. Hassildor
survived, approached for his authored conversation, and gave Bendu the
message for Raminus (022B6C, stage 40). The runtime receipt, original
instructions, and 13 passing focused checks are under
`build/oblivion-compat/mages-guild` in `ulterior-clock-runtime-48.log`,
`original-global-condition-48.txt` and
`ulterior-clock-engine-48/verification.json`.

Bendu used Heal Minor Wounds to recover from the fight, returned to the
Arcane University, and delivered the message to Raminus (022BDD). The
conversation closed Ulterior Motives at stage 100 and opened Vahtacen's
Secret. The fresh-process save retained the completed journal, 12 Fame,
full Health, the equipped fire staff at 720 charge and an empty crime
ledger. See `ulterior-complete-cold-49.log` in
`build/oblivion-compat/mages-guild`.

All 2,417 engine tests passed with exact inventory agreement at
`d0ec1b9a82`. See
`build/oblivion-compat/mages-guild/pre-vahtacen-engine-49/verification.json`.

## Vahtacen's Secret

Raminus promoted Bendu to Evoker, awarded the Spelldrinker Amulet, and
assigned Vahtacen's Secret. Irlav Jarol supplied the excavation key and
marked Vahtacen. Bendu travelled from Cheydinhal to the ruin, consulted
Skaleel and Denel, and brought Denel the Ayleid reference book at stage 37.

All four tablets registered their activation while the inscription text
stayed off screen. The original MessageBox handler inserts the localized
`sDone` button when the script supplies none. The fork now supplies that
button and opens the native modal. A fresh process loaded the exact excavation
save, displayed “The inscription reads: 'magicka sila'” with the Done button,
and returned to play after the click. The next save retained stage 37,
all four tablet flags and an empty crime ledger. See
`vahtacen-tablet-runtime-50.log` and `original-messagebox-49.txt` under
`build/oblivion-compat/mages-guild`.
All 35 selected checks passed with exact inventory agreement in
`build/oblivion-compat/mages-guild/vahtacen-tablet-engine-50/verification.json`.

Denel translated all four clues. Bendu cast Minor Latch Crack on the
level-0 chest and took Sever Magicka and Elevate Magicka. Flare hit the
pillar (04CDE9) and spent Magicka, but its script did not receive the hit.
An intermediate build delivered both the fire block and the catch-all
block, which triggered the four trap stones on the correct cast.

The isolated original game accepted Flare, Snowball, Sever Magicka and
Elevate Magicka in that order. The inspection showed the pillar animating
with its `switch` variable unset. The last cast advanced stage 40,
disabled the stair blocker and opened the passage. The captures and
hashes are in `build/bruma-integration/replay/original-vahtacen-pillar-51`.

Native projectiles now dispatch the winning effect on contact with a
placed object. Script `Return` ends the dispatch, and `PlayGroup` can use
the script owner when its reference variable is unset. From the exact
campaign save, Bendu hit the pillar again with Flare. The original script
played `forward` once, retained `opened = 1` and left the trap inactive.
A fresh process retained stage 37 and the pillar's state. See
`build/oblivion-compat/mages-guild/vahtacen-pillar-forward-runtime-52.log`.
All 2,418 engine tests passed with exact inventory agreement at
`040cb839e3`, recorded in `vahtacen-pillar-forward-engine-52/verification.json`
under the same directory.

Edgar's Discount Spells stayed locked after the morning wait. The daytime
checkpoint `MagesGuildMageEdgarDaytime` is in
`build/bruma-integration/replay/mages-vahtacen-tablets-fixed-50`.
Bendu took the unowned Snowball scroll (0888E6) upstairs in the Bruma
guildhall and returned to Vahtacen. The baseline inventory carried the
scroll but the Magic menu omitted it.

The winning Snowball spell and scroll both use a ten-point Frost Damage
projectile. The rebuilt game exposed the scroll in the Magic menu.
Bendu cast Flare and Snowball in sequence through normal input. The frost
hit played `backward` and consumed one scroll with zero Magicka cost.
A fresh process retained `opened = 2`, stage 37, and both unspent Magicka
scrolls. See `vahtacen-snowball-runtime-53.log` under
`build/oblivion-compat/mages-guild`. The two remaining scrolls are absent
from the Magic menu. The trap stones' deferred Shock casts remain open
for a wrong-spell replay after the intended solution works.
All 42 selected engine checks and the selected projectile component
check passed with exact inventory agreement in
`vahtacen-snowball-engine-53/verification.json` under the same directory.

Sever Magicka (088883) uses thirty points of Damage Magicka on Touch.
The fork now shares scroll eligibility across inventory use, the Magic
menu and cast selection. The touch cast publishes its release before
sending the contact to ObScript. Bendu cast the scroll on the pillar.
The `left` animation ran once without spending Magicka, and a fresh
process retained `opened = 3`, stage 37 and one Elevate Magicka scroll.
See `build/oblivion-compat/mages-guild/vahtacen-sever-runtime-55.log`.

The Elevate Magicka (008874) projectile uses the winning Fortify Magicka
definition's Magicka association and reaches the pillar's scripted
contact. Bendu cast it from the restored three-hit checkpoint. The
scroll was consumed without spending Magicka. The `right` animation ran,
the original script set stage 40, and the stair blocker (0094B6) disabled.
After a fresh load Bendu walked down the open stairway, used the stone
door (04B77E) and saved inside Vahtacen Lorsel without damage or crime.
See `build/oblivion-compat/mages-guild/vahtacen-elevate-runtime-56.log`.
Timed Fortify Magicka on actors remains open.

The pillar integration at `8a0b6a924f` passed all 2,421 engine tests and
3,353 component tests with exact inventory agreement. The report is
`vahtacen-pillar-integration-56/verification.json` under the same directory.

On an earlier campaign save, a repeat Flare reset the pillar and
activated four stones. The two nearby stones deferred their authored
Shock casts and Bendu kept 100 Health. In an isolated original
Oblivion 1.2.0416 replay, the same input reset the pillar and reduced
Health from 80 to 60 at that profile's difficulty. The original captures
are in `build/bruma-integration/replay/original-vahtacen-wrong-spell-58`.

The activator cast and saved-flight checks now accept the stock Shock
projectiles. The exact campaign replay launched both nearby bolts
(0A97F3) and hit Bendu twice, leaving 96.67 Health at difficulty −100.
A fresh process retained the damage, the reset pillar and an empty
projectile list. The intended campaign continues from its stage-40
Lorsel save. See `vahtacen-trap-shock-runtime-58.log` under
`build/oblivion-compat/mages-guild`.
An engine save test also round-tripped an in-flight Shock bolt with its
activator and spell and rejected a mismatched magnitude. See
`vahtacen-trap-focused-59.log` in the same directory.

Inside Lorsel, Flare aimed at the first Ghost (04D491) repeatedly struck
scenery. The fork fell back to the skeleton's four-unit Havok proxy for
creature collision. The installed skeleton's root `BSBound` has half extents
of 30, 30 and about 67 units. In the isolated Oblivion 1.2.0416 probe, one
ordinary torso hit reduced the rendered Ghost from 18 to 12 Health.
See `build/bruma-integration/replay/original-vahtacen-ghost-60` and
`ghost-nif-60/ghost-skeleton-bound.txt` under the compatibility evidence.

Native creatures can now use those authored actor bounds when their model has
no legacy actor box. From the same campaign save, one Flare hit and killed the
Ghost at difficulty −100. A fresh load retained the defeat, credited Bendu,
and left him at stage 40 with 100 Health and no crime. See
`vahtacen-ghost-runtime-61.log` under the compatibility evidence.

Bendu crossed the spike pit after taking one hit and recovered most of the
damage with Heal Minor Wounds. The pressure plate opened two side walls and
then the south passage. In the baseline, an exposed Ghost pursued Bendu up
the corridor while the fork repeatedly requested a melee animation absent
from its skeleton.

In an isolated Oblivion 1.2.0416 encounter, a levelled Ghost cast down the
corridor from about 550 units away. Player Health fell from 72 to 63, and the
Ghost's Magicka fell from 25 to 6.24 after some regeneration. The winning
Snowball (0CD3F9) applies instant Frost Damage and Damage Fatigue.
See `build/bruma-integration/replay/original-vahtacen-ghost-combat-62`.

The fork now selects that owned ranged spell, releases the projectile from the
authored cast animation, and debits the Ghost's Magicka. On fresh replays of
the same campaign checkpoint, both Ghosts cast and hit Bendu. He defeated
them with one Flare each, then walked past the open south wall. A fresh load
retained both defeats, the open wall and a clean crime record. The spell's
damage was scaled by the campaign difficulty
of −100. See `vahtacen-ghost-spell-runtime-63.log` under the compatibility
evidence. Ghostly Touch and general NPC spell selection remain open.

Bendu crossed the floor smasher and took the side of the swinging-blade
corridor after reloading a lethal center approach. He healed to full with
Heal Minor Wounds and cleared the lower Ghost with Flare. The stair switch
raised both stairways. Bendu climbed the east stairs and took the Elven
Helmet, which advanced the quest to stage 50 and opened the chamber's
exit wall. He defeated the summoned archer and Ghost guardian with Flare
on the return route and used the second pressure plate to reach the upper
ruin.

Skaleel advanced the assignment to stage 60 and left the helmet with
Bendu. He returned to the Arcane University and delivered it to Irlav
Jarol in the Council Chambers. The dialogue reached stage 100 and
removed the helmet, gave Irlav the Crystal Ball, raised Bendu's Fame
from 12 to 13, and started Necromancer's Moon at stage 0. Warm and
cold saves retained the result with 100 Health and no crime. See
`build/oblivion-compat/mages-guild/vahtacen-completion-runtime-66.log`.

At `e237d9ced7`, the Lorsel integration passed all 2,423 engine and 3,354
component tests with exact inventory agreement. See
`vahtacen-lorsel-integration-64/verification.json` under the compatibility
evidence.

## Necromancer's Moon

Raminus Polus assigned the Black Soul Gem investigation in the tower lobby
and promoted Bendu to Conjurer, awarding the rank's robe. Tar-Meena pointed
Bendu to the Mystic Archives copy of *Necromancer's Moon*. Opening the book
and using Take advanced the quest to stage 30. Tar-Meena cleared it for
delivery, and the book topic with Raminus advanced the quest to stage 40
and transferred the copy to him.

A fresh process restored stages 10, 20, 30 and 40, with one copy in
Raminus's inventory, one Conjurer robe in Bendu's inventory, Fame 13,
100 Health and no crime. The Conjurer robe's enchantment is still untested.
See `build/oblivion-compat/mages-guild/necromancers-moon-library-runtime-67.log`.

Bendu met Bothiel in the tower lobby during her daytime visit. Her Shade
of the Revenant topic gave him Falcar's Hastily Scrawled Note and reached
stage 45. Raminus's response reached stage 50, revealed Dark Fissure on the
world map and enabled the Worm Anchorite. A fresh process restored stage 50
with Falcar's note still in Bendu's inventory and the Handwritten Note in
the enabled Anchorite's inventory. See
`build/oblivion-compat/mages-guild/necromancers-moon-clue-runtime-68.log`.

Bendu equipped the Robe of the Conjurer through the inventory. The winning
enchantment (0748AC) grants two points each of Intelligence, Willpower and
Conjuration. The equipped save kept all three modifiers at zero. In
Cheydinhal, Trayvond's dialogue offered no way to buy Soul Trap. The original
game offered the spell through his spell service. Both fidelity gaps are open.

The isolated original-game altar probe reached stage 60 with a normal player
Soul Trap cast during the Shade. The altar exchanged a Grand Soul Gem for a
Black Soul Gem and flashed magenta. In an earlier sample, the Worm Anchorite
reached the altar, deposited a Grand Soul Gem and completed his dialogue
sequence while the gem and stage 50 persisted. See the observations and
hash ledger in `build/bruma-integration/replay/original-necromancers-moon-altar-69`.

Bendu crossed from Vahtacen and discovered Dark Fissure on foot. Running
jumps got him up the steep shelf near (137408, 66752), then he followed
the upper southwest approach. The save retained stage 50, Fame 13,
100 Health and no crime, and enabled ordinary fast travel to the cave.
The approach receipt is
`build/oblivion-compat/mages-guild/necromancers-moon-approach-runtime-72.log`.

Bendu entered the cave and spoke to the Worm Anchorite (0336F7). The baseline
fight repeatedly failed at `GetCombatTarget` in the Anchorite's GameMode
script (0835C6), leaving its combat flag unset. The original 1.2.0416 handler
at 0050C070 returns the actor's selected combat target as a reference or zero
when no target exists. Actor, Character and Creature delegate to their combat
controller through 005E0AF0. PlayerCharacter returns zero through 006F7070.
See `necromancers-moon-get-combat-target-native-73.log` under
`build/oblivion-compat/mages-guild`.

The fork resolves the command against the actor's existing combat controller.
Replaying from the save before the greeting let the Anchorite store Bendu's
reference, set its combat flag and execute the authored combat branch. Bendu
defeated the Anchorite with three Flare casts and took the Handwritten Note
(0C7631). A fresh process restored one note, the stage-60 journal entry for
finding evidence, Bendu's credit for the defeat, and no crime. All four
focused engine tests passed at exact inventory. See `necromancers-moon-anchorite-fixed-75.log`
and `necromancers-moon-combat-target-engine-75/verification.json` under the
same evidence directory.

Bendu healed to 100 with Heal Minor Wounds, left the cave, travelled to the
Arcane University and reported the evidence to Raminus. The dialogue completed
the quest at stage 100, raised Fame from 13 to 14, and started Liberation or
Apprehension at stage 0. Raminus granted Magician rank through Advancement.
A fresh process restored the completed quest, the new assignment, the rank
and the single Handwritten Note, with full Health and no crime. See
`build/oblivion-compat/mages-guild/necromancers-moon-completion-77.log`.

## Liberation or Apprehension?

On the cold continuation, Raminus referred Bendu to Hannibal Traven.
Stage 10 unlocked the Nenyond Twyll entrance (017581). Bendu used the
lobby teleporter to reach Traven in the Council Chambers and asked where
to look for Mucianus Alias and how to bring him back. Accepting the task
advanced the journal to stage 20 and revealed Nenyond Twyll (017580) on
the world map. Both campaign saves show full Health and no crime. See
`build/oblivion-compat/mages-guild/liberation-apprehension-assignment-runtime-78.log`.

A fresh process restored Traven's assignment and the unlocked entrance.
Bendu travelled to the Waterfront, left through its south gate, and cast
Buoyancy before swimming Lake Rumare. He crossed the White Rose River and
climbed to the ruin on foot. The discovery save retained stage 20 and enabled
ordinary fast travel to Nenyond Twyll, with 100 Health and no crime. See
`liberation-apprehension-rumare-runtime-79.log` and
`liberation-apprehension-nenyond-approach-79.log` under
`build/oblivion-compat/mages-guild`.

Bendu entered through the spiral stair at the ruin. Fithragaer's automatic
greeting and the reply accepting his lead advanced the quest to stage 30.
In the baseline, the floor smasher lifted Fithragaer above Z 320 while its
scripted death branch stayed unset. A skeleton archer killed him after he
crossed, and his death handler reached stage 40. See
`liberation-fithragaer-baseline-80.log` and
`nenyond-floor-smasher-80/fork-motion-baseline.log` under
`build/oblivion-compat/mages-guild`.

In the isolated original game, the stage-10 quest timer initialized to
0.5 seconds. Fithragaer's normal run triggered the scripted death at stage
40 with the one-time guard set, at a measured Z of 369.11. See
`build/bruma-integration/replay/original-liberation-floor-smasher-80/observations.txt`.

ObScript resolved the axis token `z` as the installed editor ID for reference
17D41C. The position query then fell through to X. The compiler now keeps axis
tokens literal for position and angle commands. The runtime reads the axis as
the first argument for both explicit and implicit references. The fixed replay
from the interior entrance used the normal greeting again. The authored kill
ran while the floor was raised. A fresh process restored stage 40, the
guard and Fithragaer's death with no killer credited. Bendu had full Health
and no crime. All 3,355 component and 2,423 engine tests passed with exact
inventory agreement. See `liberation-floor-smasher-check-82.log` and
`liberation-transform-axis-integration-82/verification.json` in the compatibility
evidence directory.

Bendu crossed the smasher along its edge and defeated the skeleton archer
and three necromancers with Flare on the way to Riellesel. Mariette Rielle
opened her scripted greeting (091AAB), turned hostile after Goodbye, and
died to Flare. The push block (099A85) opened both hidden walls (099A97 and
099A98), including the second wall's delayed activation. Bendu fought the
ambush with Flare and recovered Health with Heal Minor Wounds. Activating
Mucianus in the lower chamber set stage 50 and his one-time activation
guard while leaving him alive. Bendu used Riellesel's second door to return
to the upper ruins and left through the main entrance with no crime. See
`build/oblivion-compat/mages-guild/liberation-mucianus-runtime-83.log`.

Bendu travelled to the Arcane University, healed with Restoration, and told
Traven what happened to Mucianus. The report (095A69) completed stage 100,
raised Fame from 14 to 15, and started Information at a Price at stage 0.
A fresh process restored the completed journal, the next assignment,
Mucianus alive, and no crime. See
`build/oblivion-compat/mages-guild/liberation-completion-runtime-84.log`.

## Information at a Price

Raminus promoted Bendu to Warlock. Bendu accepted Traven's task (00399E),
reached stage 10, and travelled to Castle Skingrad with full Health and no
crime. A normal wait brought Hal-Liurz into the County Hall. Her audience
greeting (003999) selected Find package 009183. In the baseline, her route
ended at her own position while Hassildor remained in the Lord's Manor. See
`information-assignment-runtime-84.log` and `information-audience-baseline-85.log`
under `build/oblivion-compat/mages-guild`.

The isolated original game showed Hal-Liurz's normal greeting, her trip to
fetch the Count, the travel flag advancing to 2, and the Count coming to the
County Hall to speak to the player. See
`build/bruma-integration/replay/original-information-audience-85/observations.txt`.

A Find package with a specific reference and no fixed location now routes
to the target's cell and position. The package's empty Editor Location
field is included. A saved package that had finished at the seeker's own
position with the target still in another cell can resolve its route again.
Both an ordinary greeting from the earlier save and a cold load of the
previously stalled save took Hal-Liurz through door 02D266 into the Lord's
Manor. All 2,424 engine tests passed with exact inventory agreement. See
`information-find-routes-runtime-87.log` and
`information-find-integration-87/verification.json` in the compatibility
evidence directory.

The recovered run reached a logical distance of about 56 units between
Hal-Liurz and the Count while the travel flag remained 1. The quest's
`GetDistance` reads the last realized transforms, which are stale while both
actors are being simulated outside the player's cell. The realized distance
was about 2,418 units. See `information-distance-baseline-88.log`.

ObScript now reads the simulated positions and cells while abstract AI owns
those actors. A cold load of the manor arrival save let the quest select
Hassildor's approach package (009184). The Count crossed into the County
Hall, walked to Bendu and opened the audience. Bendu asked about the
information and accepted the task. Stage 20 revealed Bloodcrust Cavern and
enabled the hunters and the cavern's scripted vampire. The checkpoint has
Warlock rank, Fame 15, 100 Health and no crime. All 2,425 engine tests passed
with exact inventory agreement. See `information-count-runtime-90.log` and
`information-distance-integration-90/verification.json` under
`build/oblivion-compat/mages-guild`.

Bendu walked from Castle Skingrad to Bloodcrust Cavern and discovered its
fast-travel marker with full Health. He used Flare throughout the cavern and
took one Vampire Dust (04872C) from the first vampire. The tenth kill advanced
the journal to stage 30. Bendu cast Heal Minor Wounds twice and returned to
the surface with about 99 Health. The checkpoint records ten vampire deaths
credited to Bendu, one Vampire Dust, all four hunters alive, and no crime.
The quest's `GetDeadCount` fallback set `vampskilled` to ten before the final
`OnDeath` handler incremented it to eleven. Each vampire recorded one death
and ran its handler once. The journal reached the expected stage, and the
quest checks `vampskilled` against a minimum of ten. A fresh process restored
the checkpoint with the same journal, deaths, item and crime state. See
`build/oblivion-compat/mages-guild/information-bloodcrust-runtime-91.log`.

Bendu found Eridor behind the gate by Skingrad's chapel. He told Eridor
the vampires were already dead and showed him the Vampire Dust (003A78).
Stage 50 recorded the peaceful resolution. All four hunters survived, and
the dust remained in Bendu's inventory. See `information-eridor-runtime-92.log`
under `build/oblivion-compat/mages-guild`.

After a night in the County Hall, Bendu spoke to Hal-Liurz again. She walked
into the Lord's Manor to fetch Hassildor. The Count returned to the County
Hall, greeted Bendu, and reported Mannimarco's return under Information
(009224). Bendu relayed the report to Traven (009222). The quest stopped at
stage 100, Fame increased to 16, and Traven's timer began. Bendu had full
Health and no crime. A fresh process restored the completed journal and
Traven's timer on GameDay 26 before either day had elapsed. See
`information-turn-in-runtime-92.log` under `build/oblivion-compat/mages-guild`.

## A Plot Revealed

Two normal waits advanced Traven's timer across two dates. Bendu accepted
the assignment (00A0FD), which replaced the intact Bruma guildhall's
entrance with the destroyed guildhall entrance and moved J'skar inside.
The baseline deferred both the stage-10 Invisibility grant (08587E) and
the scripted Greater Dispel (0A9832) after Camilla's death.

The isolated original game showed J'skar with Invisibility active before
Camilla's death and visible during his greeting. A separate probe confirmed
that his self-cast Greater Dispel removed the ability before any quest
greeting or explicit spell removal. See
`build/bruma-integration/replay/original-plot-revealed-94/observations.txt`.

The fork now applies the native Invisibility ability to NPCs, including
its effects on rendering and detection. Scripted NPC self Dispel can clear
the supported single-effect Invisibility ability. A fresh process restored
J'skar's active ability before Bendu entered the guildhall. Bendu crossed
through the basement, fighting undead with Flare and recovering with Heal
Minor Wounds. At stage 20, J'skar still had the ability. After Bendu killed
Camilla with Flare, the script cast Greater Dispel and cleared the ability
before J'skar's forced greeting (00A0F6). The King of Worms response
(00A0FE) set stage 60. J'skar survived, and Bendu had no crime. All 3,355
component and 2,426 engine tests passed with exact inventory agreement.
See `plot-revealed-checkpoints-96.log` and
`plot-invisibility-integration-95/verification.json` under
`build/oblivion-compat/mages-guild`.

Bendu returned through the basement and reported to Traven (00A100) at
the Arcane University. Stage 100 awarded Fame 17. Traven's shared timer
already held two days from the previous assignment, so both The Bloodworm
Helm and The Necromancer's Amulet started at stage 0 after the conversation.
Bendu remained a Warlock, with about 86 Health and no crime. A fresh process
restored the completed journal, both new assignments, J'skar alive and
visible, and Camilla's death. See
`build/oblivion-compat/mages-guild/plot-revealed-turn-in-96.log`.

## The Bloodworm Helm

Raminus promoted Bendu to Wizard (188F3F) and taught him Wizard's Fury
(0C4818). Traven's Bloodworm Helm response (00C08C) reached stage 10 and
revealed Fort Teleman. The baseline displayed the spell in the magic menu
and rejected it when Bendu pressed Cast.

The original game cast the spell with one electrical projectile. The
authored spell applies immediate frost and shock damage and a five-second
fire effect at level one. The isolated original game showed the fire
effect active after impact and absent after expiry. See
`build/bruma-integration/replay/original-wizards-fury-98/observations.txt`.

The fork now admits all seven leveled Wizard's Fury records when their
three target effects resolve. One cast pays one Magicka cost. Frost and
shock apply on impact with their own resistances, and the caster owns the
timed fire effects for individual recipients. Destruction spell admission
checks Destruction skill. At neutral difficulty, the isolated OpenMW cast
applied 7 frost, 7 shock and 1 fire damage per second for five seconds.
A fresh process restored the same remaining burn and finished at 19 total
damage without replaying the projectile. All 3,355 component and 2,427
engine tests passed with exact inventory agreement.
See `wizards-fury-runtime-99.log` and
`wizards-fury-integration-99/verification.json` under
`build/oblivion-compat/mages-guild`.

Bendu discovered Fort Teleman on foot from Fort Blueblood. Entering the
fort set stage 20. He defeated six necromancers on the first level and
fought necromancers, scamps, and the Dremora guard deeper inside with
Wizard's Fury. He restored Health with Heal Minor Wounds.

Irlav's corpse opened from close range. The baseline ran the corpse
script (08674A), advanced its one-time guard, and added zero items from
the leveled helm list (07BE44). In the original game the corpse yielded
one level-one helm (014673). Taking it advanced stage 30 and unlocked
049CB0. The original list also selected the level-one variant when a
level-50 NPC received it while the player was level one. See
`build/oblivion-compat/mages-guild/bloodworm-loot-baseline-101.log` and
`build/bruma-integration/replay/original-bloodworm-102/observations.txt`.

Scripted AddItem now expands leveled lists for native NPC inventories.
A cold replay from before activation added one concrete helm to Irlav.
Bendu took it, reached stage 30, and used the unlocked shortcut. See
`build/oblivion-compat/mages-guild/bloodworm-checkpoints-97.log`.

Traven's helm response (014676) completed stage 100 and removed the
helm. The stage script now applies its quest-status overrides to the six
native armor variants. Item protection and weight use the current quest
status. A fresh process restored the six cleared flags, Fame 18, Wizard
rank, full Health, no crime, and the Amulet assignment at stage 0. All
3,355 component and 2,428 engine tests passed with exact inventory
agreement. See `bloodworm-turn-in-runtime-105.log` and
`bloodworm-leveled-reward-integration-104/verification.json` under
`build/oblivion-compat/mages-guild`.

## The Necromancer's Amulet

Traven's assignment (00C08A) advanced the journal to stage 10, revealed
Fort Ontus, and unlocked its entrance. Bendu travelled from Bleak Flats
Cave on foot and followed the road up to the fort. Approaching the gate
advanced stage 20. The first-level mages were neutral on entry. Bendu
opened the Understreets portcullis using the linked lever (0A2199).

Caranya's amulet response (0146C8) cleared her essential status and
started combat. Two casts of Wizard's Fury killed her. The baseline
corpse contained her clothes and gold, and the journal stayed at stage
20. The original executable supplied the level-25 amulet (07BE2B) on
the death of level-30 Caranya with a level-one player. A second death
after setting Caranya to level ten added the level-ten amulet (07BE28).
See `build/bruma-integration/replay/original-amulet-107/observations.txt`.

Native death events now add the dying actor's death-item list to its
inventory using its own level. The corrected process loaded the same
pre-fight save and repeated the dialogue and two casts. The corpse held
exactly one 07BE2B. Taking it advanced stage 30. On returning to the
first level, all five mages changed factions. Bendu used Wizard's Fury
against three hostiles, escaped by the main entrance, and restored full
Health with Heal Minor Wounds. The crime ledger and murderer flag stayed
clear through the recovery checkpoint. All 3,355 component and 2,428
engine tests passed with exact inventory agreement. See
`amulet-death-items-baseline-106.log`, `amulet-death-items-fixed-109.log`
and `amulet-death-items-exact-109/verification.json` under
`build/oblivion-compat/mages-guild`.

Traven's response (0146CD) removed the amulet, cleared the quest-object
flags on all six variants, and set stage 100. A fresh process restored
the finished journal, Caranya's death and the looted corpse, Fame 19,
Wizard rank, full Health, and no crime. Ambush was running at stage 0.
See `build/oblivion-compat/mages-guild/amulet-turn-in-runtime-110.log`.

## Ambush

Raminus promoted Bendu to Master-Wizard (188F3E). Traven assigned Ambush
through the Tasks and Go on responses (0151F8 and 0366ED). Stage 10 revealed
Silorn and placed the Colossal Black Soul Gem (015208) on Falcar. Bendu
approached from Bloodcrust Cavern, followed Thalfin to the briefing point,
and reached stage 20 through her forced conversation. Bendu ordered Thalfin
and Iver to fight up close and Merete to keep her distance. All three reached
their positions, and the necromancers came out. The battlemages defeated the
escort and survived. Falcar fled into Silorn Crevon, advancing stage 30 and
allowing Bendu to enter through the main door.

Bendu used Wizard's Fury against the necromancers and Heal Minor Wounds
between fights. In Silorn Sedorseli, his Open spell and Security skill were
too low for the medium gate. He opened the alternate route with the press
block and pressure plates. He returned to the upper level of Silorn,
activated press block 05164F, and jumped over the railing to the lower
bridge. Both bridge gates opened and Bendu crossed them to Silorn Crevon.

Falcar's forced greeting (01544A) started the duel. Bendu defeated him in
three casts of Wizard's Fury and opened his corpse from the side at close
range. Taking the Colossal Black Soul Gem advanced stage 90 and unlocked
the return shortcut (051636). The recovery save shows Falcar dead, all
three battlemages alive, and no crime. See `ambush-checkpoints-110.log`
and `ambush-silorn-switches-110.log` under
`build/oblivion-compat/mages-guild`.

Bendu used the shortcut back into Silorn, dropped from the upper bridge to
the entrance passage, and returned to the University at full Health. After
waiting for Traven's daytime Council Chambers schedule, Bendu turned in the
gem through the Black Soul Gem topic (015459). The response removed one gem,
set stage 100, and started Confront the King. Fame reached 20, rank stayed
Master-Wizard, and the crime ledger stayed clear. A fresh process restored
that state, including Falcar's death, the surviving battlemages, and the
unlocked shortcut. See
`build/oblivion-compat/mages-guild/ambush-turn-in-runtime-111.log`.

## Confront the King

Traven's farewell (016482) advanced stage 10, revealed Echo Cave, and enabled
Bolor Savel. The baseline deferred Traven's scripted Immolation (094C3E)
after giving him the Filled Colossal Black Soul Gem (007E9D). Traven stayed
alive and the gem remained in his inventory. In the original executable,
Traven fell from 211 Health to zero after casting and carried exactly one
filled gem. See `king-traven-baseline-111.log` under
`build/oblivion-compat/mages-guild` and `observations.txt` under
`build/bruma-integration/replay/original-king-immolation-112`.

The scripted self cast now applies its authored timed fire effect to the
casting NPC. An early replay reached the death event and then stalled on a
scene transform in the projectile mesh attached to his hand. The corrected
cast plays the authored sound. Traven fell and Bendu opened his corpse by
normal activation, took exactly one filled gem, and stayed at full Health
with a clear crime ledger. A fresh process retained the filled gem, Traven's
death, and the stage-10 journal. All 3,355 component and 2,429 engine tests passed
with exact inventory agreement. See `king-immolation-runtime-116.log` and
`king-immolation-exact-116/verification.json` under
`build/oblivion-compat/mages-guild`.

Bendu crossed the road from Bruma, spoke to Bolor Savel and used Wizard's
Fury after Bolor turned hostile. Bolor's key (01648F) opened Echo Cave and
the quest advanced to stage 20. Bendu carried the filled gem through all
three cave zones using Wizard's Fury and Heal Minor Wounds. The earned
checkpoint `MagesGuildMageKingBeforeClaws` is in
`build/bruma-integration/replay/mages-king-filled-gem-cold-117/user/saves/Bendu_Olo`.
The baseline raised the claws and cleared Mannimarco's ghost flag. It
deferred Immobilization (070483) and reported an unsupported
`GetPlayerControlsDisabled`. The quest stayed at stage 20 with `doonce=2`
and Mannimarco alive outside combat. See `king-echo-entry-117.log`,
`king-claw-checkpoint-117.log`, and `king-claw-baseline-117.log` under
`build/oblivion-compat/mages-guild`.

The original executable forced the greeting after forward and sideways
movement into the trap. Its control query returned one during the dialogue
and zero after Enthrall. Mannimarco then entered combat with Aggression 50.
See the moving control and the dialogue captures under
`build/bruma-integration/replay/original-king-immolation-112`. A fork replay
with a fixed projectile aim failed to apply Immobilization during the same
approach. See `king-moving-cast-miss-118.log`.

The final replay kept the two authored scripted spells aimed at their named
recipient. Immobilization (070483) disabled controls and opened Mannimarco's
greeting (01647B). Bendu answered “I'll never help you!” and “What?!” then
closed the final dialogue. Enthrall (070488) restored all four control groups
and the quest started combat. Bendu defeated Mannimarco with Wizard's Fury.
Mannimarco used melee in this replay. The original moving control confirms
the scene proceeds during player movement. An earlier original combat control
also showed him summoning a ghost, which was absent in the fork replay.

Mannimarco's death handler reached stage 30, lowered the claws, disabled the
hole fix and Traven, and unlocked the first cave's shortcut (085EFB). Bendu
retained the filled gem with 94.87 Health and a clear crime ledger. A fresh
process retained the defeated actor, stage 30 and the unlocked shortcut. All
3,355 component and 2,430 engine tests passed with exact inventory agreement.
See `king-guided-runtime-119.log`, `king-defeated-cold-120.log`, and
`king-guided-encounter-exact-119/verification.json` under
`build/oblivion-compat/mages-guild`.

Bendu returned through the trap door and dropped from the upper ledge to the
first cave's ordinary exit route. He travelled to the Arcane University.
Raminus's greeting (01648C) completed the journal at stage 100, promoted Bendu
to Arch-Mage, raised Fame to 23, awarded the hood and robe, and enabled the
enchanting and spellmaking stations. The baseline deferred the quest-item
release for the Colossal Black Soul Gem (015208).

The soul gem now uses the existing quest-item override for both item definition
and encumbrance. In the actual replay from outside the tower, Raminus's result
saved `SetQuestObject` with flag zero for that base. The filled gem (007E9D)
was still in Bendu's inventory. Asking about Ingredient Collection advanced
Alchemy Acquisitions to stage 10 and unlocked the chest (129BEB). All 3,355
component and 2,430 engine tests passed with exact inventories. See
`king-archmage-baseline-119.log`, `king-archmage-fixed-121.log`, and
`king-soulgem-exact-121/verification.json` under
`build/oblivion-compat/mages-guild`.

## Alchemy Acquisitions

Bendu asked Julienne Fanis about Ingredient Collection in the Lustratorium.
Her reply advanced the quest to stage 100 and explained the chest in the
Arch-Mage's quarters. Bendu entered through the rank-gated portal (049D02)
and opened the chest. He deposited the one Vampire Dust (04872C) from
Bloodcrust Cavern. The save showed that exact item on the chest and an armed
timer at day 42.

After Bendu waited 24 hours using the normal wait menu, the chest script
removed the Bloodcrust ingredient and placed eleven regular Vampire Dust
(009182) in the chest. Bendu took the stack and reopened the chest to confirm
it was empty. The saved quest script retained its running timer for the
weekly service. The final save records all 20 campaign quests at stage 100,
Arch-Mage rank, both reward garments, both stations enabled, the cleared
Colossal Black Soul Gem quest flag, eleven Vampire Dust, full Health and no
crime. A fresh process loaded the same save, retained the timer and eleven
Vampire Dust, and reopened the empty chest by normal activation. See
`king-alchemy-final-121.log` and `king-campaign-final-cold-122.log` under
`build/oblivion-compat/mages-guild`.
