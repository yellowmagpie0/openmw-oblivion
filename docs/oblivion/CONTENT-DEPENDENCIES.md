# Oblivion content dependencies

Run `python3 scripts/oblivion_content_review.py` from the repository root, then open [the offline review](../../build/content-audit/review.html) locally. Filter by area, inspect the source and commit history, record decisions and export JSON. The replay list uses the visible filters. The save policy selector records a preference without applying it to individual cases.

The baseline spans 2,165 commits from `a9acf26cc1..80f4e31dc5` (September 1 through December 15, 2026). The review groups 278 source lines into 88 cases, including all 123 non-comment lines matching Oblivion.esm, Knights.esp or DLC plugin literals in apps/openmw and components at the snapshot. Additional checks covered editor IDs against installed content, name matching, form ranges, quest locals, selected effect recipes and recovery paths. The window describes the campaign work. Some dependencies predate it. The hashes identify edits to cited lines and may include later revisions. The scan can miss implicit dependencies and deliberately excludes routine schema decoding.

All proposals were approved. See [implementation and replay coverage](CONTENT-DEPENDENCY-RESULTS.md) for current status. The original review and evidence below describe the baseline and the first seven changes in `b1646f0f6b`.

## Original decision order

1. **Oldest supported save** — C01–C11, C62, C80–C81. Retire historical state reconstruction only after deciding what happens to old campaigns. A version check alone cannot distinguish all repaired, damaged and intentionally modified saves. C11 also runs during play. Rebuild the regression checkpoints from before the affected events before deleting import behavior.
2. **Live scripts** — C12–C17. The Lady of Paranoia alone ties together target handoff, package expiry, a midnight reset, a delayed appointment, two doors and shock impact. Replay these together after any scheduler change.
3. **Effect ownership** — Use the live-rule filter. Replace spell-specific lifetimes and save validation together. Confirm independent sources, removal, failed casts and expiry before admitting more effect combinations.
4. **Geometry and profile roles** — Decide whether ambiguous surfaces need isolated mappings and which default roles actually require a fixed identity. Preserve plugin override handling and current save consistency independently of the historical cutoff.

The individual cases include the content, proposed approach and a concrete retest. Outstanding replays are acceptance requirements for those future changes. Prior campaign passes are historical evidence only.

## Initial verification

The local build report is `build/content-audit/checks02/verification.json`. The runtime built successfully and 2,471 engine, 3,374 component and 650 Python tests passed. The tested source fingerprint was `9ba54c6cc072e6714fce9d6c4d0b789ab5bd92d7dea07b16322067cb2271d7ba`. OpenMW SHA-256 was `dd7d7eeaf33a685cd987d6ebd8ab2bf157d9d358931fd4b88c83581fdab791c7`. Local probe sources and outputs are under `build/content-audit/` and require the installed game files.

- **C34–C37** — The isolated record probe loaded the five Knights spells including Lay Hands and the original passive effect definitions. All 27 candidate passive spell records resolved. A separate headless fixture ran duplicate AddSpell and RemoveSpell on a test creature using the Umaril effects under remapped keys. Strength, Agility and Luck gained 60 each, Blade gained 50, and fire resistance fell by 83. Removal cleared each modifier. The curse was admitted at 5 Fatigue per second and touch healing at 50 Health. See `all.log` and `extended2.log`. Actual Carac combat, Kellen’s transfer and a wounded recipient still need gameplay replays. The old Knights directories retained readbacks but no usable saves. See the [Knights course](KNIGHTS-OF-THE-NINE-PLAYTHROUGH.md) for the original runs.
- **C66** — Direct checks covered Shadowmere, the Unicorn, its Minotaur guard, the horses of Martin and Jauffre, and the three Knights Priory horses. The initial M14 replay targeted the ground. A second run mounted but looked past the horse on dismount. The third adjusted camera inputs for both activations and preserved actor, event and checkpoint requirements. The fourth replay repeated the pass with the checked-in inputs under the original 150-second timeout in 122.8 seconds. See `horse3/scenario.json` and `horse4/scenario.json`. All 80 tests in test_oblivion_compat.py passed after the input update.
- **C67** — A scan of Oblivion.esm, Knights.esp and DLCShiveringIsles.esp found one PACK using GetGold, OrumGangMagulDeliverCash (00925E). Its real condition passed on a test actor with 53 gold using the unloaded AI context. Tests also distinguish FakeGold001 from mixed-case Gold001. The full courier journey remains untested.
- **C88** — The headless run loaded all three original Personality potions. The engine test adds an alternate 12-point, 45-second dose. In [Ritual of Dementia](SHIVERING-ISLES-PLAYTHROUGH.md), run `isles-issmi-audit-626` started from `ShiveringIslesAnyaCourtAfterWaitFixed334`, consumed Angalmo’s strong potion and cast Voice of the Emperor. Anya agreed to the diversion via 014026 at stage 15. Run 627 reloaded in a new process. All three binary saves matched live state using `scripts/tes4_runtime_state.py`. Personality was 50 + 20, then 50 + 20 after reload, then 50 at expiry. See `anya2.log`.


## Case register

Locations are relative to the baseline tree. Use `git show 80f4e31dc5:path` with the indicated path. The offline review expands these ranges and retrieves commit dates and descriptions from local Git. The register is the editable source.

### C01 · Xeddefen equipment

- Area — Shivering Isles
- Type — Save
- Finding — Pre-v130 empty Knight stock in Felles and Fales.
- Approach — Retire the location exception after confirming fresh LVLI creation. Refilling emptied stock risks duplicating loot.
- Replay — Retaking the Fringe, enter both halls with each captain. Inspect armor, loot a casualty and reload without replenishment.
- Source — `apps/openmw/mwworld/oblivionlevelled.cpp:142-145,187-189`
- History — `f0e0dc2e71`, `d4c117a60d`

### C02 · Palace battle stock

- Area — Shivering Isles
- Type — Save
- Finding — Thirteen base IDs before SE13 stage 10 even after a save rewrite.
- Approach — Retire the palace list with the old inventory importer. A version-only guard misses rewritten saves.
- Replay — The End of Order, approach both courts before the assault. Verify guards and Knights spawn equipped, retain losses and fight.
- Source — `apps/openmw/mwworld/oblivionlevelled.cpp:146,151-152,184`
- History — `d4c117a60d`

### C03 · Xirethard guards

- Area — Shivering Isles
- Type — Save
- Finding — Thirteen placed guards before SE07A completion.
- Approach — Drop placement matching once new saves are required. Preserve apparel and partial inventory changes.
- Replay — Ritual of Dementia, follow Syl through both sections. Check equipped guards, take an item and reload before succession.
- Source — `apps/openmw/mwworld/oblivionlevelled.cpp:153,157-158,185-186`
- History — `6cf9912207`

### C04 · Staada in prison

- Area — Shivering Isles
- Type — Save
- Finding — Rescue stage, prison cell and sword-only inventory imply a missing armor list.
- Approach — Retire that inference. A player can legitimately leave only a sword.
- Replay — The Helpless Army, Brellach before stage 35. Free Staada, check her armor and escort after reload.
- Source — `apps/openmw/mwworld/oblivionlevelled.cpp:161,164-167,193`
- History — `d996eb1a3c`

### C05 · Grove mirror copy

- Area — Shivering Isles
- Type — Save
- Finding — Rebuilds a saved double using SE11, a script unit string, cell, combat style, visual and removed forms.
- Approach — Drop only migrateOblivionGroveCopy and its call. Keep ordinary copy identity, equipment and script override persistence.
- Replay — Symbols of Office, enter the Grove as both rulers. Save before and after reflection, defeat exactly one double, collect the branch and reload.
- Source — `apps/openmw/mwworld/obliviondynamicreference.cpp:143,145-146,150-151,157,168,191,196-197`
- History — `81ddd5b520`

### C06 · Gatekeeper alias repair

- Area — Shivering Isles
- Type — Save
- Finding — Stage 155 resets createGatekeeper when both actor aliases point to the Cistern.
- Approach — Retire this branch separately from missing grants. Repeating the selection on a valid save risks a second actor.
- Replay — Rebuilding the Gatekeeper, load the ingredients checkpoints 354 and 544. Cross 155, save during assembly and verify one actor at 170.
- Source — `apps/openmw/mwworld/oblivionscriptmanager.cpp:153-154,2795-2802`
- History — `68e4cc90d2`

### C07 · Gatekeeper ability reconstruction

- Area — Shivering Isles
- Type — Save
- Finding — Synthesizes SE09AbGK names from five part choices if grants appear absent.
- Approach — Remove backfill once AddSpell on the disabled actor is the minimum supported build. Retain removal history.
- Replay — Replay 617 and 618 from before the ritual with different parts. Compare all five abilities before and after reload, including an intentionally removed grant.
- Source — `apps/openmw/mwworld/oblivionscriptmanager.cpp:2757,2776,2779,2787`
- History — `24f0a401bc`

### C08 · Agnon flame regrant

- Area — Shivering Isles
- Type — Save
- Finding — Recreates the spell at stages 190–199 from two torch references.
- Approach — Remove only the load-time grant. Keep the live effect until the event dispatcher is ready.
- Replay — The Cold Flame of Agnon, carry the flame, reload before and after lighting each chapel torch. Check single grant, then consumption.
- Source — `apps/openmw/mwworld/oblivionscriptmanager.cpp:142,2018,2023-2024,2030`
- History — `e300b76442`

### C09 · Interrupted Order obelisks

- Area — Shivering Isles
- Type — Save
- Finding — Replays OnActivate from six local values after an interrupted script.
- Approach — Retire if fresh activation is atomic. Otherwise persist an event continuation, since replay can duplicate the knight reserve.
- Replay — Retaking the Fringe, activate the Spire then Xeddefen. Save around first activation and after each heart. Check reserve, collapse and no duplicate wave.
- Source — `apps/openmw/mwworld/oblivionscriptmanager.cpp:149-151,2744-2750`
- History — `c63e8648d8`

### C10 · Sheogorath opacity

- Area — Shivering Isles
- Type — Save
- Finding — Stage, palace, actor and two local values trigger a load-time opacity reset.
- Approach — Remove the repair after testing the generic enable opacity reset on fresh runs. Keep later scripted fades.
- Replay — Both Rituals of Accession into Retaking the Fringe. Check visibility on stage 10 cold load and later disappearance.
- Source — `apps/openmw/mwworld/oblivionscriptmanager.cpp:3393,3398-3399,3405-3406`
- History — `553d01542b`

### C11 · Execution retry

- Area — Shivering Isles
- Type — Save
- Finding — Stage 130 and Syl’s speech state redischarge the three markers when no projectile exists. This runs during play.
- Approach — Remove legacy retry only after proving the normal switch fires once. If retries are necessary, track pending casts instead of polling quest locals.
- Replay — The Lady of Paranoia, save before lever, in flight and after impact. Verify a single discharge and Muurine’s death credit.
- Source — `apps/openmw/mwworld/oblivionscriptmanager.cpp:2055,2057,2062,2066`
- History — `6bd45e3e53`

### C12 · Execution impacts

- Area — Shivering Isles
- Type — Live
- Finding — Only three marker casters and Muurine get a special shock hit flag.
- Approach — Let reference casters create targeted projectiles. Report active hits from source, target and effect lifetime. Preserve scripted death ordering.
- Replay — The Lady of Paranoia, use the switch, let all three bolts resolve and confirm IsSpellTarget, Syl’s response and quest completion.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:1200,1204-1206,4156`, `apps/openmw/mwworld/oblivionscriptmanager.cpp:140-141,5913`
- History — `6bd45e3e53`

### C13 · Herdir effect

- Area — Shivering Isles
- Type — Live
- Finding — Hard-wired caster, spell and script plus a copy of TargetRef into HerdirTarget.
- Approach — Dispatch timed SEFF from the winning effect with caster context. Order object and quest updates before removing the local write.
- Replay — Interrogate two different witnesses consecutively, change cells and reload mid-effect. Check confession, finish and follow recovery.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.hpp:56-58`, `apps/openmw/mwworld/oblivioncombatmagic.cpp:528`, `apps/openmw/mwworld/oblivionscriptmanager.cpp:2689-2690,2697`
- History — `ecdabed879`, `c5e8dd0cff`, `01e984d9c6`

### C14 · Herdir package release

- Area — Shivering Isles
- Type — Live
- Finding — Special hold package expiry reads a named actor.
- Approach — Track owner, source and expiry for script-added packages. Remove only the expired instance.
- Replay — Leave each witness after questioning. Wait through schedule change and reload with an active hold and an expired one.
- Source — `apps/openmw/mwmechanics/oblivionai.cpp:623,629`
- History — `bf9cf7acd2`

### C15 · Midnight meeting

- Area — Shivering Isles
- Type — Live
- Finding — Selects sleep versus meeting packages, refreshes Nelrene’s route and gates conversation on specific actors.
- Approach — Reevaluate changed conditions after midnight and invalidate stale paths. Preserve an interrupted conversation until its authored reset.
- Replay — Shadow Ma’zaddha and Nelrene undetected, then get spotted on a separate run. Wait through midnight and retry the following night.
- Source — `apps/openmw/mwmechanics/oblivionai.cpp:2632-2633,9036`, `apps/openmw/mwworld/oblivionscriptmanager.cpp:6659-6663`
- History — `b9e2642fbe`, `fc8ae148b0`, `fbe473aa27`

### C16 · Ma’zaddha appointment

- Area — Shivering Isles
- Type — Live
- Finding — Engine stamps DayCheck and drives a handoff for an unloaded house.
- Approach — Use elapsed quest time and low-process object script scheduling. Check short waits versus skipping a day before removing the fallback.
- Replay — Get the promise before midnight. Try waiting outside, leaving town and obtaining Nelrene’s confession before collecting proof. Verify stages 80, 100 and 110.
- Source — `apps/openmw/mwworld/oblivionscriptmanager.cpp:139,2424-2425,2816-2817,2838-2839`
- History — `c5e8dd0cff`

### C17 · Ma’zaddha door pair

- Area — Shivering Isles
- Type — Live
- Finding — Two specific references get unlocked after the handoff.
- Approach — Make lock policy and scripted unlock agree on teleport partners. Avoid propagating unrelated one-sided locks.
- Replay — Visit early and late, test both sides after death and after a cold load. Confirm no early access or relock.
- Source — `apps/openmw/mwworld/oblivionscriptmanager.cpp:2844-2845`
- History — `c5e8dd0cff`

### C18 · Carrying the Flame

- Area — Shivering Isles
- Type — Live
- Finding — Names a spell, shader and script to schedule start, update and finish.
- Approach — Own the three stages per scripted ability and attach shaders through script commands. Avoid double updates in menus.
- Replay — Win Cylarne with each army, carry through travel and a cold load, light either torch and verify shader cleanup.
- Source — `apps/openmw/mwworld/oblivionscriptmanager.cpp:143-145,1724,2045,3765,4009`
- History — `e300b76442`

### C19 · Summon Haskill

- Area — Shivering Isles
- Type — Live
- Finding — A named spell, script, duration and visual unlock the cast.
- Approach — Resolve self SEFF lesser powers with validated entries. Preserve speaker identity and avoid duplicate summons.
- Replay — After the Knights of Order ambush, summon, ask advice, dismiss and repeat after saving during the greeting.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.hpp:53-54`, `apps/openmw/mwworld/oblivioncombatmagic.cpp:481`
- History — `4689f6e549`

### C20 · Fortress and accession summons

- Area — Shivering Isles
- Type — Live
- Finding — Spell identity selects duration, effect code and one of three leveled lists.
- Approach — Read EFIT duration and winning MGEF association. Validate list type and owner, then persist remaining time. Keep unsupported summon types closed.
- Replay — Cast both 60-second accession powers, both 120-second stronghold rewards and the Flesh Atronach. Check template, expiry, daily use and cold restore.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:72-75,497,499,513`
- History — `55ef6dc55a`, `81ddd5b520`

### C21 · Blessing of Dementia

- Area — Shivering Isles
- Type — Live
- Finding — One spell controls a demoralization timer and IsSpellTarget.
- Approach — Track timed demoralize by source and target, with level, area and resistance from records. Decide stacking before migrating the timer.
- Replay — Use the blessing against Knights at Xeddefen. Check eligible and resistant targets, flee, reload and return to combat.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:1772,1776`, `apps/openmw/mwworld/oblivionscriptmanager.cpp:5911`
- History — `6ff2831c7a`

### C22 · Jyggalag’s Embrace

- Area — Shivering Isles
- Type — Live
- Finding — Caster, positive Health effect, delayed script and serialized validation name the priest and spell.
- Approach — Resolve area Fortify and timed script independently, query active sources and validate saves against winning records. Keep expiry nonlethal.
- Replay — Replay the lower tunnels 521–524 with priest alive. Check 18 to 48 Health, caster exclusion, three-second script, 30-second expiry and wounded targets.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.hpp:60-62`, `apps/openmw/mwworld/oblivioncombatmagic.cpp:544,3024`, `apps/openmw/mwworld/oblivionscriptmanager.cpp:5920`, `components/esm4/magiccaster.cpp:43-44`, `components/esm4/runtimestate.cpp:1228`
- History — `5699820332`

### C23 · Voice of Sheogorath

- Area — Shivering Isles
- Type — Live
- Finding — Staff enchantment and timed finish are identified in both cast and save validation.
- Approach — Persist timed enchantment owner and script with the effect. Validate at restore without a staff exception.
- Replay — Palace assault, use staff against multiple attackers and reload before release and expiry. Check immobilization and each finish once.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.hpp:206-207`, `apps/openmw/mwworld/oblivionscriptmanager.cpp:2049`, `components/esm4/magiccaster.cpp:59`
- History — `8e61b41809`

### C24 · Felldew

- Area — Shivering Isles
- Type — Live
- Finding — Ingredient and effect script IDs gate an instant self script.
- Approach — Accept validated instantaneous ingestion scripts with explicit item consumption and actor context. Reject timed or unsupported scripts before inventory changes.
- Replay — Dunroot Burrow, eat Felldew to enter, redose and wait into withdrawal. Verify inventory and stages after reload.
- Source — `apps/openmw/mwworld/oblivionscriptmanager.cpp:2945,2954`
- History — `e003a1ab4d`

### C25 · Chalice restoration

- Area — Shivering Isles
- Type — Live
- Finding — One container casts ArenaBasinSpell within a fixed 256-unit radius.
- Approach — Run object-origin restoration projectiles with collision and target timing. A broad proximity heal would ignore cover.
- Replay — Take Chalice of Reversal with low resources, stay beside it then leave immediately on a second run. Check all three resources and no late heal.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:3028-3029,3040`
- History — `dd9f482b2f`

### C26 · Grummite and Baliwog healing

- Area — Shivering Isles
- Type — Live
- Finding — Two EditorIDs select Water Healing. Baliwog also gets a special eligibility path.
- Approach — Use innate effect scripts and water state to drive healing. Preserve independent creature melee eligibility while removing the name test.
- Replay — Fight both creatures on the road and in water. Compare damage and regeneration out of water, submerged and after cold load.
- Source — `apps/openmw/mwworld/oblivionactorstats.cpp:94-95,105`
- History — `5d11584a7a`

### C27 · Root Hall doorway

- Area — Shivering Isles
- Type — Geometry
- Finding — A static frame is replaced with a nearby usable leaf.
- Approach — Use multiple ray hits and coincident door bounds, with solid occlusion and distance limits. Keep a narrow exception if the model has no usable distinction.
- Replay — Repeat reverse-side Root Door 019ECD replay 489. Test front, back, locked door and unrelated walls.
- Source — `apps/openmw/mwworld/worldimp.cpp:10770`
- History — `116db3ef3d`

### C28 · Xeddefen lightning

- Area — Shivering Isles
- Type — Geometry
- Finding — A particular effect redirects activation to a named obelisk.
- Approach — Filter noninteractive effects in activation rays. Verify collision layers before changing global picking.
- Replay — Use Xeddefen’s west obelisk through lightning, insert three hearts and test from out of reach and behind stone.
- Source — `apps/openmw/mwworld/worldimp.cpp:10788`
- History — `b20a56e590`

### C29 · Gatekeeper Cistern

- Area — Shivering Isles
- Type — Geometry
- Finding — Two overlapping pieces redirect a downward ray to one pool.
- Approach — Use animated collision bounds or an activation surface constrained to the same fixture. Do not make arbitrary scenery transparent.
- Replay — Test raised lid, retracted lid, pool flames and eye-level misses in both assembly routes. Check distance and correct prompt.
- Source — `apps/openmw/mwworld/worldimp.cpp:10739-10740,10790`
- History — `1177ba7eec`

### C30 · Interior atlas

- Area — Shivering Isles
- Type — Profile
- Finding — Cold interior loads select SEWorld from the player realm flag.
- Approach — Save the last exterior atlas and validate it on restore. Keep realm fallback only for missing history.
- Replay — Load in Crucible and a Cyrodiil interior, inspect maps, cross the portal twice and verify markers.
- Source — `apps/openmw/mwgui/mapwindow.cpp:1794`
- History — `c48706a030`

### C31 · Relmyna’s stalled idle

- Area — Shivering Isles
- Type — Mixed
- Finding — Restore clears stale movement retries after an idle.
- Approach — Keep normal idle completion and route recovery. Remove old interrupted-state conversion only if new saves cannot produce it.
- Replay — Replay the stage 30 crying scene and stage 140 return to The Wastrel’s Purse in Passwall. Check both gestures and the inn route after reload.
- Source — `apps/openmw/mwmechanics/oblivionai.cpp:11023`
- History — `4af3a72138`

### C32 · Issmi’s post

- Area — Shivering Isles
- Type — Mixed
- Finding — A saved wander destination can move her away from Brellach.
- Approach — Keep zero-radius editor selection, retire stale destination rewrites when the old route producer is excluded.
- Replay — Approach from the Frenzied Camp with Udico. Check Issmi and both escorts on the steps before and after waiting.
- Source — `apps/openmw/mwmechanics/oblivionai.cpp:11061`
- History — `7393cbc1b5`

### C33 · Chalice inventory script

- Area — Shivering Isles
- Type — Mixed
- Finding — Reconstructs script ownership for already-carried items.
- Approach — Preserve initial binding for items first discovered on load. Drop only compensation for the prior missing owner.
- Replay — Take the Chalice, travel, reload while carrying and check one running frame script and withdrawal resolution.
- Source — `apps/openmw/mwworld/oblivionscriptmanager.cpp:2170`
- History — `33e162717f`

### C34 · Umaril’s armor reaction

- Area — Knights of the Nine
- Type — Fixed
- Finding — NDAbUmarilArmorReact was the only named exception for combined attribute and skill grants.
- Approach — Implemented validation by effect, actor value and permanent self delivery. Keep per-reference grant and removal ownership.
- Replay — Garlas Malatar, enter Carac without Greaves, expect +60 Strength, Agility and Luck and +50 Blade. Equip final piece, reload and verify removal.
- Evidence — Shipped spell passed the isolated engine test. Both Umaril abilities also passed duplicate AddSpell and RemoveSpell on a test creature. Historical Knights saves unavailable. Gameplay replay pending.
- Source — `apps/openmw/mwworld/oblivionscriptmanager.cpp:1707-1710`
- History — `b6c2d40476`

### C35 · Umaril’s fire weakness

- Area — Knights of the Nine
- Type — Fixed
- Finding — NDAbUmarilWeakFire bypassed ordinary passive classification.
- Approach — Implemented single permanent self WKFI for fire resistance. The effect definition still owns the negative sign.
- Replay — Strike with the Crusader’s Sword. Check −83 fire resistance on hit and removal on death, including cold restore.
- Evidence — Shipped spell passed the isolated engine test. Both Umaril abilities also passed duplicate AddSpell and RemoveSpell on a test creature. Historical Knights saves unavailable. Gameplay replay pending.
- Source — `apps/openmw/mwworld/oblivionscriptmanager.cpp:1705-1706`
- History — `b6c2d40476`

### C36 · Merciful Touch

- Area — Knights of the Nine
- Type — Fixed
- Finding — An identity check gated immediate touch healing.
- Approach — Implemented single REHE to Health for a lesser power. Preserve damage cap and the paired scripted branch.
- Replay — Heal wounded Kantav from 10.419 to 44 and recast after reload at full Health. Check Orag and an empty cast.
- Evidence — Shipped spell passed the isolated engine test. Both Umaril abilities also passed duplicate AddSpell and RemoveSpell on a test creature. Historical Knights saves unavailable. Gameplay replay pending.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:584-588`
- History — `7dc77514a9`

### C37 · Stendarr’s curse

- Area — Knights of the Nine
- Type — Fixed
- Finding — ND06Curse alone could own persistent player fatigue damage.
- Approach — Implemented one validated permanent DGFA effect for both grant and tick. Preserve player ownership and removal.
- Replay — Stendarr’s Mercy, try truth and lie, cast Lay Hands on Kellen, reload and compare standing recovery around 5 versus 10 per second. Check base 120.
- Evidence — Shipped spell passed the isolated engine test. Both Umaril abilities also passed duplicate AddSpell and RemoveSpell on a test creature. Historical Knights saves unavailable. Gameplay replay pending.
- Source — `apps/openmw/mwworld/oblivionscriptmanager.cpp:1718-1722`, `apps/openmw/mwworld/worldimp.cpp:7349`
- History — `7dc77514a9`

### C38 · Lay Hands

- Area — Knights of the Nine
- Type — Live
- Finding — The scripted touch branch still names the spell and curse transfer script.
- Approach — Validate touch SEFF start and immediate Restore Fatigue, then dispatch the authored script on contact. Avoid admitting arbitrary update scripts.
- Replay — Try Kellen and another target before the transfer. Verify temporary power removal, Kellen’s runs, Gauntlets and stage 200 on both branches.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:589,594`
- History — `7dc77514a9`

### C39 · Wayshrines and chapel altar

- Area — Knights of the Nine
- Type — Live
- Finding — A contiguous range selects nine blessings and one ID selects the five-effect prayer.
- Approach — Validate all restoration, cure and timed fortification effects before applying any. Decide which object casters qualify and how duplicate blessings stack.
- Replay — Pilgrimage, test each shrine, travel across expiry, pray for Kellen, verify cures, all resources and a failed prayer.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:2908-2910,2954,2965`
- History — `7dc77514a9`

### C40 · Pilgrim’s Grace

- Area — Knights of the Nine
- Type — Live
- Finding — The power and its precise bundle are pinned.
- Approach — Resolve multi-attribute self fortify from records with common cost, expiry and daily power tracking.
- Replay — Complete the pilgrimage, cast once, check eight +10 effects for 300 seconds and travel across expiry. Verify daily reuse.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:368`
- History — `ad4d3d0f59`

### C41 · Blessing of Talos

- Area — Knights of the Nine
- Type — Live
- Finding — Spell and script IDs also authorize negative saved fortification.
- Approach — Represent signed drains and fortifications explicitly. Retain the effect script timer across the sky transition and validate by effect index.
- Replay — Umaril stage 50, save during transition, cold-load into stage 60 once. Check +20 Strength and Endurance, −15 Speed and Agility and return at 90.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:399,406`, `components/esm4/runtimestate.cpp:1233`
- History — `7632c1323c`

### C42 · Installing Knights mid-save

- Area — Knights of the Nine
- Type — Mixed
- Finding — Inventory migration runs alongside content-change admission. Installing a plugin remains a valid current operation.
- Approach — Preserve winning overrides and compatible script locals independently of dropping old saves. Do not delete the entire load path.
- Replay — Load Mage Anvil Arrival with Knights newly enabled, inspect chapel altar and deleted placements. Resave and load again.
- Source — `apps/openmw/mwworld/worldimp.cpp:358,8658`
- History — `d667c09226`

### C43 · Weak Fireball

- Area — Mages Guild
- Type — Live
- Finding — Named projectile controls timed area fire and restore admission.
- Approach — Build a timed area damage effect from EFIT and MGEF. Keep area falloff and saved source attribution.
- Replay — Skingrad recommendation, learn at stage 17 and cast at multiple targets. Reload mid-flight and check damage over time.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:1132`
- History — `dcb7c85117`

### C44 · Buoyancy

- Area — Mages Guild
- Type — Live
- Finding — Cheydinhal reward is the admission key for water magic.
- Approach — Resolve Water Breathing and Feather together. Choose how two sources stack before widening the single saved slot. Reject partial bundles.
- Replay — Dive into the Cheydinhal well, save submerged, retrieve the ring and surface. Check breath and carry capacity after expiry.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:689`
- History — `6f6e244988`

### C45 · Beguile

- Area — Mages Guild
- Type — Live
- Finding — A Bravil scroll and duration select ranged Charm.
- Approach — Store charm magnitude, source and expiry from the enchantment. Use winning book association and consume once.
- Replay — Use the gifted scroll, then another from Kud-Ei. Check zero Magicka, disposition, stacked sources, cold load and expiry.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:1765,2256`
- History — `aad1deeb39`, `f5391346f8`

### C46 · Captivate

- Area — Mages Guild
- Type — Live
- Finding — A specific touch spell selects charm and save restoration.
- Approach — Use touch delivery, effect duration and cost from the winning spell. Preserve contact and refusal when out of reach.
- Replay — Finish Bravil, cast on Kud-Ei and miss at range. Check 18 cost on the reference character, disposition and reload.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:1766,4107`
- History — `193360e108`

### C47 · Frost Shell

- Area — Mages Guild
- Type — Live
- Finding — Both the scroll and enchantment are pinned. The serializer also knows the book.
- Approach — Track elemental shield with source, duration and both defense contributions. Replace fixed tooltip text. Preserve stacking policy explicitly.
- Replay — Anvil recommendation, cast one of three scrolls, save mid-shield, test frost and physical damage and expire once.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:2312,2321`, `components/esm4/runtimestate.cpp:1218`
- History — `92d3aa0dae`

### C48 · Elevate Magicka

- Area — Mages Guild
- Type — Live
- Finding — Only one book and enchantment launch this utility projectile. Its EFIT names Health.
- Approach — Read actor value from MGEF when specified. Validate target delivery and OnMagicEffectHit before lifting IDs.
- Replay — Vahtacen, use the scroll on the pillar and in the wrong sequence. Check stage 37, opened count, consumption and reload.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:2262-2263`
- History — `8a0b6a924f`

### C49 · Wizard’s Fury

- Area — Mages Guild
- Type — Live
- Finding — A numeric range picks leveled variants of a multielement spell.
- Approach — Iterate the damage effects in record order with separate resistances, timing and one projectile. Reject unsupported partial mixes.
- Replay — Receive low and high variants, test all seven records and a different plugin. Reload between impact and final damage.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:1138-1139`
- History — `ff76de9586`

### C50 · Traven’s Immolation

- Area — Mages Guild
- Type — Live
- Finding — The scripted sacrifice uses a named fire damage path.
- Approach — Run scripted self damage under ordinary caster and death attribution. Avoid allowing a duplicate death callback.
- Replay — Before the final assignment, witness the sacrifice and recover the filled soul gem. Save before and after death.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:1134`
- History — `d11fcb127e`

### C51 · Mannimarco’s confrontation

- Area — Mages Guild
- Type — Live
- Finding — Two exact spell and script pairs implement immobilization and enthrallment.
- Approach — Schedule scripted effects from validated entry points with distinct caster, target and finish. Keep soul-gem protection in content.
- Replay — Confront Mannimarco at Echo Cave, test the protection branch, save while immobilized, check release and completion.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:1897-1898,1902`
- History — `3c12a1bfa5`

### C52 · Expulsion and readmission

- Area — Thieves Guild
- Type — Mixed
- Finding — Revives a shared expulsion bit when native state is missing.
- Approach — Preserve faction-specific rank and readmission. Retire only the old shared NPC fallback after a save cutoff.
- Replay — Compare undetected theft, detected pickpocket and assault on Armand. Check TGExpelled, restitution, rank and guild access after reload.
- Source — `apps/openmw/mwworld/oblivionownership.cpp:39`
- History — `0dae28dbaf`

### C53 · Desolate Mine hunt

- Area — Fighters Guild
- Type — Mixed
- Finding — A previously completed group Find can restart after only one kill.
- Approach — Keep new-target selection until the group is cleared. Gate the historical completion repair separately.
- Replay — Deliver weapons to Rienna’s party. Wait at entrance and then help on another run. Check continued targeting, survivor dialogue and stage 40.
- Source — `apps/openmw/mwmechanics/oblivionai.cpp:5929`
- History — `028e44d3a9`

### C54 · Dropped ingredients

- Area — Fighters Guild
- Type — Live
- Finding — Quill-Weave’s delivery work retained a Nirnroot exception for scripted item transfer.
- Approach — Transfer script state per dropped instance when supported, or reject before mutation. Distinguish NPC deliveries and player reacquisition.
- Replay — A Rat Problem, watch the venison drop at the lookout. Separately drop Nirnroot, reload and retrieve it with quest state intact.
- Source — `apps/openmw/mwworld/oblivioningredientdrop.cpp:38`, `apps/openmw/mwworld/oblivioninteraction.cpp:1138`
- History — `845c060d56`, `540a8cb75b`

### C55 · Fence eligibility

- Area — Thieves Guild
- Type — Profile
- Finding — Fences faction membership decides who buys stolen goods. Player ownership uses a fixed base.
- Approach — Confirm native eligibility before generalizing. Keep a profile faction role if no authored service flag distinguishes fences. Preserve price-based commission.
- Replay — Sell to each of the five fences and a normal merchant. Check owned items, stolen goods, gold and the first commission threshold after reload.
- Source — `apps/openmw/mwworld/oblivioninteraction.cpp:1349,1379`
- History — `84161acc61`

### C56 · Faelian’s greeting

- Area — Dark Brotherhood
- Type — Mixed
- Finding — Restore fixes a cross-cell Wander left waiting after a greeting.
- Approach — Keep destination validation for current interruptions. Isolate historical Wait conversion.
- Replay — The Lonely Wanderer, greet outside Lorkmir’s house and follow inside after reload. Check stage 40.
- Source — `apps/openmw/mwmechanics/oblivionai.cpp:11037`
- History — `f51c9e7a08`

### C57 · Summitmist corpses

- Area — Dark Brotherhood
- Type — Mixed
- Finding — Corrects a dead actor’s abstract route to match the body.
- Approach — Keep live incapacitation guards. Remove only historical reconciliation if old saves are excluded.
- Replay — Whodunit?, wait four hours after Dovesi. Reload and compare Matilde’s basement position, life and kill credit.
- Source — `apps/openmw/mwmechanics/oblivionai.cpp:11119`
- History — `08ae3cc555`

### C58 · Enilroth delivery

- Area — Dark Brotherhood
- Type — Mixed
- Finding — Recover interruption while resolving carried cargo or the player.
- Approach — Keep carried-target resolution. Retire stale interruption repair separately after checking new saves.
- Replay — Following a Lead, observe the delivery at the Anvil pond, save during travel and confirm the orders arrive once.
- Source — `apps/openmw/mwmechanics/oblivionai.cpp:3752`
- History — `76f7c6f7b8`

### C59 · Harrow escort handoff

- Area — Main quest
- Type — Mixed
- Finding — A very particular MustComplete ambush can be reevaluated without a target.
- Approach — Keep the greeting target until result scripts finish. Test modern interruptions before dropping this recovery path.
- Replay — Dagon Shrine, surrender equipment then follow Harrow. Repeat with refusal and reload during greeting.
- Source — `apps/openmw/mwmechanics/oblivionai.cpp:594`
- History — `9204e53064`

### C60 · Baurus escort

- Area — Main quest
- Type — Mixed
- Finding — Infers daily completion from a completed package with no history.
- Approach — Drop inference once histories are mandatory. Keep actual completion tracking.
- Replay — The Path of Dawn, follow Baurus to the sewer meeting, reload after completion and wait until next day.
- Source — `apps/openmw/mwmechanics/oblivionai.cpp:3626`
- History — `b841bd36a5`

### C61 · Cloud Ruler Temple access

- Area — Main quest
- Type — Mixed
- Finding — Restores an off-cell Open missed by old builds.
- Approach — Persist requested door transitions and avoid regenerating them after a subsequent Close.
- Replay — Escort Martin via Weynon, approach the Temple after distant Open. Load before entering and check both door states.
- Source — `apps/openmw/mwworld/worldimp.cpp:7840`
- History — `a6310d7835`

### C62 · Zero reference locals

- Area — Main quest
- Type — Save
- Finding — Recognizes an older string representation of a cleared reference.
- Approach — Retire the import conversion once typed locals are required. Keep ordinary Set ref To 0.
- Replay — Replay the Cloud Ruler Temple greeting, clear a reference and reload. Confirm no spurious lookup of an EditorID named zero.
- Source — `apps/openmw/mwworld/oblivionscriptmanager.cpp:7208`
- History — `2b9f569c4a`

### C63 · Equipment reselection

- Area — Main quest
- Type — Mixed
- Finding — Compensates for hood slot, shoes and sale-price default selection bugs.
- Approach — Keep correct biped slots and initial uniform selection. Stop reselecting valid saved choices.
- Replay — Compare Cloud Ruler guards, sponsor meeting and Lake Arrius hoods before and after reload. Include deliberate unequip.
- Source — `apps/openmw/mwmechanics/oblivionai.cpp:207,212`, `apps/openmw/mwworld/oblivionprofileservices.cpp:1223`
- History — `c9c8759ac1`, `5f70c9d4bd`, `2b9f569c4a`

### C64 · Kvatch leveled placements

- Area — Main quest
- Type — Mixed
- Finding — Repairs missing saved enabled placements.
- Approach — Keep the generic parent-enable lifecycle. Remove only import-time assumptions about missing entries.
- Replay — Open castle gate, save across the wave, kill one and return. No missing or duplicate actors.
- Source — `apps/openmw/mwworld/oblivionenablestate.cpp:141`
- History — `346c469e71`

### C65 · Tutorial bootstrap

- Area — Main quest
- Type — Profile
- Finding — Charactergen quest, ImperialDungeon01 and Tamriel have special startup roles.
- Approach — Keep explicit TES4 startup roles where content has no selector. Prefer configured start cell and actual worldspace on load.
- Replay — Run new game through prison and sewer exit, explicit test start and existing interior save. Check quest and world map.
- Source — `apps/openmw/mwworld/oblivionscriptmanager.cpp:1142`, `apps/openmw/mwworld/worldimp.cpp:1461,11917,11992`
- History — `dc4a732312`, `831d5025a9`, `9d44d5a647`, `d9c68c8ed6`

### C66 · Mount classification

- Area — Shared systems
- Type — Fixed
- Finding — AI looked for horse or Shadowmere in names. This missed the Unicorn and admitted unrelated names.
- Approach — Use CREA DATA creature type 4 as in the existing spine query. Keep rider and ownership checks.
- Replay — M14 horse 068451, mount and dismount with reciprocal saves. Also check the Unicorn, Shadowmere reward and Knights Priory horses including Lathon.
- Evidence — Headless engine checks passed for five original creatures and three Priory horses. M14 Paint Horse replay passed both mounted and dismounted save checks.
- Source — `apps/openmw/mwmechanics/oblivionai.cpp:10109-10110`, `apps/openmw/mwworld/worldimp.cpp:3602`
- History — `d9c68c8ed6`, `3aec3767a0`

### C67 · Offscreen GetGold

- Area — Shared systems
- Type — Fixed
- Finding — A substring scan could mistake another item for Gold001.
- Approach — Reuse the profile’s exact case-insensitive MISC mapping and count by stable key. Keep loaded inventory semantics.
- Replay — M14 package conditions, compare loaded and distant actors, a similarly named item, deleted gold and a missing definition.
- Evidence — Passed Magul’s actual delivery condition in a headless world with 53 gold. The profile test also checked misleading and mixed-case names.
- Source — `apps/openmw/mwmechanics/oblivionai.cpp:2349`
- History — `d9c68c8ed6`

### C68 · Currency, picks and repair

- Area — Shared systems
- Type — Profile
- Finding — Special misc roles are identified by editor name or repair hammer ID.
- Approach — Centralize role resolution and require winning record types. No general use metadata is evident on arbitrary MISC records.
- Replay — Repeat lockpick, purchase, repair hammer and fence transactions. Check stack counts, durability, gold and missing records.
- Source — `apps/openmw/mwworld/oblivionprofileservices.cpp:1584,1586,1590`, `apps/openmw/mwworld/oblivioninteraction.cpp:1713`, `apps/openmw/mwmechanics/repair.cpp:97`
- History — `85d35873ee`, `befd52b883`, `e0a476484e`

### C69 · Welkynd Stone

- Area — Shared systems
- Type — Profile
- Finding — A single misc ID enables Magicka restoration and is repeated in logs.
- Approach — Keep a named profile role if no authored use effect exists. Do not infer use from name or value.
- Replay — Vilverin, use a stone with depleted and full Magicka. Check refusal, exact stack change and cold persistence.
- Source — `apps/openmw/mwworld/oblivionmiscconsumables.cpp:36,87,105`
- History — `a7e2994f2f`

### C70 · Crab Meat

- Area — Shared systems
- Type — Live
- Finding — A named food and novice potency implement Endurance restoration.
- Approach — Implement Wortcraft potency and restore damaged attributes while preserving disease maximum modifiers.
- Replay — Ingest Crab Meat at Alchemy 5 and Luck 50 with both damage and disease. Check five points and compare a higher skill.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:201`
- History — `e1bccdf4ad`

### C71 · Nirnroot ingestion

- Area — Shared systems
- Type — Live
- Finding — Named root applies the verified novice Health drain.
- Approach — Resolve first effect and Wortcraft potency with timed drain ownership. Keep the quest script independent.
- Replay — Finding Your Roots, harvest, eat one, save during the one-second drain and expire. Check quest count and remaining items.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:223`
- History — `158ddd85b1`

### C72 · Star of the West

- Area — Shared systems
- Type — Live
- Finding — A racial greater power alone gets touch Absorb Fatigue.
- Approach — Generalize two-actor transfer and hostile response with source-specific cooldown. Verify capped resources before lifting effect restrictions.
- Replay — Imperial character, hit and miss, check both Fatigue values, hostile reaction, daily refusal and reuse after reload.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:344`
- History — `c8ddedf2e8`

### C73 · Voice of the Emperor

- Area — Shared systems
- Type — Live
- Finding — Imperial Charm shares named source and duration switches with Bravil rewards.
- Approach — Use timed charm per source and record-defined range. Preserve greater power cooldown and disposition expiry.
- Replay — Cast on a neutral NPC, combine with Beguile, save and wait through both expiries. Verify daily use.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:1764,1789`
- History — `aad1deeb39`

### C74 · Default melee paralysis

- Area — Shared systems
- Type — Profile
- Finding — A fixed default spell selects a native fallback constructor.
- Approach — Retain the default role with typed winning lookup. A missing or replaced default must still choose the fallback.
- Replay — Repeat the melee paralysis course with stock, overridden, deleted and wrong-type spell records.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:4218`
- History — `0061221283`

### C75 · Player identity

- Area — Shared systems
- Type — Profile
- Finding — Player base 7, placed player 14 hex and dynamic player key represent distinct roles.
- Approach — Share profile accessors. Never merge base ownership with reference or actor state.
- Replay — Check creation, script GetSelf, owned sale, friendly hit and door travel after reload with shifted load order.
- Source — `apps/openmw/mwworld/worldimp.cpp:3537`, `apps/openmw/mwworld/oblivionactorstats.cpp:467,566`, `components/esm4/runtimereferences.hpp:14`, `apps/openmw/mwworld/oblivioninteraction.cpp:1379`
- History — `eba335f670`, `ff906d4373`, `c0141417ba`, `670efce927`, `84161acc61`

### C76 · Automatic speech

- Area — Shared systems
- Type — Profile
- Finding — PowerAttack and Hit topics are selected by fixed IDs.
- Approach — Keep event-to-topic roles with winning DIAL validation and fallback. Avoid tying dispatch to individual actors.
- Replay — Repeat player power attack and NPC hit. Check speech, probability and absence of duplicate lines after reload.
- Source — `apps/openmw/mwworld/worldimp.cpp:5074,6579`
- History — `787b95362f`, `a9842b4732`

### C77 · GenericOwner faction

- Area — Shared systems
- Type — Profile
- Finding — City gate access grants native NPCs an explicit exception for a crime marker.
- Approach — Keep a narrow profile role pending evidence for a general ownership flag. Broad exemptions could open private doors.
- Replay — Compare city gate travel, an owned guild door and a private locked house with and without key or faction rank.
- Source — `apps/openmw/mwmechanics/oblivionai.cpp:6657`
- History — `c49d409712`

### C78 · XMarker and heading

- Area — Shared systems
- Type — Profile
- Finding — Marker roles come from two EditorIDs and a fixed static ID.
- Approach — Use a shared marker role lookup. Preserve heading semantics and special placement rules for invisible casters.
- Replay — Check Helvius exterior wander, Temple greeting facing and execution marker casting. Include a nonmarker static.
- Source — `apps/openmw/mwmechanics/oblivionai.cpp:362-363,406,435`, `apps/openmw/mwworld/oblivioncombatmagic.cpp:4156`
- History — `f4fcf3df29`, `2b9f569c4a`, `845c060d56`, `6bd45e3e53`

### C79 · Race defaults

- Area — Shared systems
- Type — Profile
- Finding — Specific race names drive projection and player fallback.
- Approach — Prefer native capabilities where present. Isolate the TES3 model mapping and configured default when absent.
- Replay — Create Imperial, Argonian and Khajiit characters. Compare body parts, race stats and cold loads with an alternate race.
- Source — `apps/openmw/mwworld/oblivionprofileservices.cpp:679-680,1643`
- History — `94383690e9`

### C80 · Pre-v4 equipment

- Area — Shared systems
- Type — Save
- Finding — Reconstructs actor equipment in very early populated snapshots.
- Approach — Retire the migration only after rejecting unsupported input before mutation. Preserve modern slot validation.
- Replay — Replay populated actor equipment, save after an explicit weapon change and verify current restore plus clear rejection of an old sample.
- Source — `apps/openmw/mwworld/worldimp.cpp:910,1753,8014,8799`
- History — `7966467a3d`, `9424df608d`, `07a9d7ded1`, `8ec471b395`

### C81 · Pre-v9 player state

- Area — Shared systems
- Type — Save
- Finding — Imports cached player modifiers and lacks passive ownership.
- Approach — Drop legacy conversion with an explicit minimum version. Preserve modern dynamic resources and absence versus zero.
- Replay — Load character creation and sewer exit saves with altered attributes, damaged Health and passives. Round trip and check rejected old input.
- Source — `apps/openmw/mwworld/worldimp.cpp:4949`, `apps/openmw/mwworld/oblivionactorstats.cpp:543,557`
- History — `465a902197`

### C82 · AI selection history

- Area — Shared systems
- Type — Mixed
- Finding — Missing process history may mean an old save or a current actor awaiting its first update.
- Approach — Keep first-update behavior and split obsolete defaults only with version evidence.
- Replay — M14 city schedule, save before first promotion then enter the cell. Check one initial selection and stable schedules after wait.
- Source — `apps/openmw/mwmechanics/oblivionai.cpp:10981,11219`
- History — `8b339323f2`, `d9c68c8ed6`

### C83 · Novice ingredient profiles

- Area — Shared systems
- Type — Live
- Finding — One 15-point EFIT pattern limits Fatigue and Health even when the selector has no name.
- Approach — Separate Wortcraft potency from delivery. Verify food flags, novice and skilled results before accepting more shapes.
- Replay — Repeat Bonemeal Fatigue damage, food restoration and Cairn Bolete healing. Compare cold state and full resources.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:157,186`
- History — `6140e00da3`, `fc84e6ef54`

### C84 · Mead and Cheap Wine

- Area — Shared systems
- Type — Live
- Finding — Complete ordered recipes select permissible drains and instant Fatigue recovery.
- Approach — Accept supported effect combinations atomically. Define overlapping lifetimes and duplicate attributes. Replace tests that intentionally reject changed recipes only after deciding scope.
- Replay — Consume each drink, save during overlap, check instant recovery once and separate 60 and 120 second expiries. Include a changed duration.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:820-824,837`
- History — `a7dc00feba`

### C85 · Chameleon scroll

- Area — Shared systems
- Type — Live
- Finding — Magnitude and lifetime constants are used for admission and visibility.
- Approach — Persist actual strength and lifetime, and decide overlapping invisibility and Chameleon behavior.
- Replay — Use the Chameleon scroll near an observer. Test detection, refresh, visibility after reload and normal expiry.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:2297-2299`
- History — `e8bbe86b2e`

### C86 · Vahtacen fire and frost

- Area — Mages Guild
- Type — Live
- Finding — A Fire Damage scroll needs exactly 20 points while Frost follows a broader rule.
- Approach — Apply delivery checks consistently. Verify trap callbacks separately from actual actor damage before widening.
- Replay — Cast fire and Snowball on the pillar in order and out of sequence. Continue with Sever and Elevate Magicka, save after each.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:2258`
- History — `f5391346f8`

### C87 · Bruma Dispel

- Area — Mages Guild
- Type — Live
- Finding — The utility projectile accepts exactly 100 Dispel.
- Approach — Model effective dispel strength and eligible effects first. Weaker dispels must not always remove everything.
- Replay — Bruma recommendation, stage J’skar’s reveal, try a weaker spell and reload before Volanaro’s scene.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:1911`
- History — `1cd84ecb39`

### C88 · Anya and Personality potions

- Area — Shivering Isles
- Type — Fixed
- Finding — A self Personality potion required exactly 10, 15 or 20 points for 30 seconds.
- Approach — Read positive magnitude and duration from the single validated self effect. Keep attribute, instant, mixed and scripted boundaries.
- Replay — Ritual of Dementia, drink Angalmo’s strong potion, cast Voice of the Emperor and recruit Anya. Check 50 to 70 to 50, one consumed, diversion and cold restore.
- Evidence — Tested all three stock profiles and a 12-point, 45-second alternative. Earned court replay 626 reached stage 15. Cold replay 627 retained the +20 bonus and restored 50 Personality at expiry.
- Source — `apps/openmw/mwworld/oblivioncombatmagic.cpp:804-805`
- History — `dd60de7299`
