# Main quest guidance from the sewers to Kvatch

Build a general TES4 quest tracker as a bounded M18 delivery for the existing OpenMW interface. It reads winning quest records, live quest state and world connections to put a current objective, bearing and pin on the existing HUD and map. Use the sewer-to-Weynon-to-Kvatch route as the first end-to-end acceptance course. The first checkpoint ends at the working entrance to the first Oblivion Gate. The follow-through reaches the Chapel of Akatosh once the gate course works with ordinary input. [Compatibility roadmap](../OBLIVION-COMPATIBILITY-ROADMAP.md) · [Kvatch gameplay handoff](KVATCH-HANDOFF.md)

## Joined Amulet delivery

The player walked from the [earned post-sewer save](QUEST-ITEM-AMULET-HANDOFF.md) to Weynon Priory along the authored pathgrid. A highwayman stopped the player near the Great Forest. The player answered him in dialogue and ran on. Arrival recorded Deliver the Amulet stage 40. The player entered Weynon House through door `02461D`, saved there and restarted.

Prior Maborel directed the player upstairs. Jauffre took the Amulet and identified Martin in the Chapel of Akatosh. Deliver the Amulet finished at stage 100 and Find the Heir began at stage 10. The completion script requested stage 25 during its result. The save retains that completed stage and the final stage-100 journal. A fresh process preserved both quests and the Amulet's removal. Its checkpoint is `AmuletDeliveryReloaded.omwsave` in `weynon-amulet-cold-38/user/saves/Bendu_Olo`. Continue toward the Kvatch camp from that character. The runtime executable SHA-256 was `ced49eb97bbcb3267c67f293f262b79270aa3134b85a7c7ee995a88f4c2e9c90`.

Run the verifier from the repository root. It checks the saved quest and inventory states, original dialogue and the three process transitions by file hash.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
a="$r/main-quest-shore-walk-38"
b="$r/weynon-house-cold-38"
c="$r/weynon-amulet-cold-38"
orig=build/oblivion-compat/quest-items/normal-earned-amulet-owned-cold-drop-01/userdata/saves/Bendu_Olo/Quicksave.omwsave
python3 scripts/verify_weynon_amulet_handoff.py "$orig" \
    "$a/$s/WeynonHouseBeforeAmulet.omwsave" "$b/$s/AmuletDelivered.omwsave" "$c/$s/AmuletDeliveryReloaded.omwsave" \
    "$a/events.jsonl" "$b/events.jsonl" "$c/events.jsonl" "$a/console.log" "$b/console.log"
```

## Joined first Oblivion Gate

The same character left Weynon with Jauffre's supplies and walked to Kvatch. Hirtel described the attack below the camp. Several attempts ended in combat deaths during the journey. On the successful approach, the player resumed from `WeynonToKvatch385`, passed through the encampment and reached Savlian's barricade alive. The earlier attempt that spoke to Tavia reached Find the Heir stage 30. The successful route went directly from the camp to Savlian.

At the barricade, Savlian's Ambush package opened greeting `024853` with two choices. The player's queued activation reached the same dialogue while it was open and replaced those choices with greeting `17C45E`. Both call stacks were captured from the earned `WeynonCourseAtKvatchBarricade` save in `weynon-savlian-baseline-38/talk-backtrace.log`. The [original UI observation](KVATCH-TOPIC-LEARNING-ORACLE.json) shows both choices and the dialogue that teaches **Help**. The native talk action now preserves the already open conversation.

The rebuilt game replayed the same approach from the barricade save. The player chose **What will you do now?**, asked about Martin, offered help and agreed to enter the gate. Find the Heir reached stage 40 and Breaking the Siege of Kvatch reached stage 10. The player walked to the original gate `01E8A3`, activated it and arrived in Oblivion. Resume inside the gate from `weynon-gate-cold-38/user/saves/Bendu_Olo/JoinedKvatchGateReloaded.omwsave`. The game executable SHA-256 was `1fd573c7e957c60d480eedb58ecf7502ef7126189811f4bd2621d1ab4a2ad49c`. All 2,375 engine tests passed with an exact inventory match. The receipt is `build/bruma-integration/weynon-dialogue-checks-retry-38/verification.json`.

```sh
r=build/bruma-integration/replay
s=user/saves/Bendu_Olo
road="$r/weynon-amulet-cold-38"
b="$r/weynon-savlian-baseline-38"
fixed="$r/weynon-savlian-fixed-38"
cold="$r/weynon-gate-cold-38"
python3 scripts/verify_joined_kvatch_entry.py "$road/$s/WeynonDepartedForKvatch.omwsave" \
    "$road/$s/WeynonCourseAtKvatchBarricade.omwsave" "$fixed/$s/JoinedKvatchGateApproach.omwsave" \
    "$fixed/$s/JoinedKvatchGateEntered.omwsave" "$cold/$s/JoinedKvatchGateReloaded.omwsave" \
    "$road/events.jsonl" "$fixed/events.jsonl" "$cold/events.jsonl" \
    "$road/console.log" "$b/console.log" "$fixed/console.log"
```

## Joined Kvatch tower approach

The player accepted Ilend's help at the first bridge and reached Breaking the Siege stage 25. Ilend survived three fights in the replay. The last save with him alive is `weynon-ilend-rescue-39/user/saves/Bendu_Olo/JoinedKvatchThirdScamp.omwsave`. In the continuation from that save, a player swing killed Ilend during the next fight. The player defeated the scamp and continued. A later replay from the Wastes trail used difficulty −50 after a combat death. The player entered the Blood Feast and retried the Rending Halls from the entrance after a scamp killed the player. Opening the inner door, fighting that scamp and crossing the room in that order cleared the route. The same character continued through the upper hall and defeated the Dremora before crossing to Reapers Sprawl.

Automatic guidance inside the plane displayed Haskill while Breaking the Siege was active. The bridge save has A Door in Niben Bay (`0133BF`) running at stage 10 with no captured journal entry. Its authored priority is 60, above the siege's 50. Selecting **Track quest** on Breaking the Siege in the journal displayed the Reapers Sprawl destination. `weynon-gate-cold-38/JoinedKvatchFirstDescent.jpg` and `JoinedSiegeTracked.jpg` record the automatic marker and journal selection. [Earlier tower and follower evidence](KVATCH-HANDOFF.md)

The Dremora Sigil Keeper gave his forced greeting in Reapers Sprawl and the player defeated him. Activating Menien in his cage ran greeting `089938` and advanced the siege to stage 30. Taking the key from the Keeper ran inventory script `1896B8` and advanced the siege to stage 40. The restart preserved the key, its script owner and both stage 40 journal entries. The transfer and stage advance each occurred once. [Earlier key ownership contract](KVATCH-SIGIL-KEY-ONADD-CONTRACT.json)

The joined saves are under `build/bruma-integration/replay`. `weynon-wastes-retry-39/user/saves/Bendu_Olo` holds `JoinedKvatchKeeperBeforeLoot.omwsave` and `JoinedKvatchKeeperKey.omwsave`. The ascent starts from `weynon-keeper-key-cold-39/user/saves/Bendu_Olo/JoinedKvatchKeeperKeyReloaded.omwsave`. The audit is `joined-kvatch-key-audit-39.json` in the same replay root. Find the Heir remains at stage 40.

## Joined first gate closure

From the reloaded key save, the player crossed back from Reapers Sprawl, opened the keyed door `085F69` and ascended through the upper Blood Feast into Sigillum Sanguis. The player defeated both guardians and activated the Sigil Stone `032D44`. The authored script removed the stone, granted one Sigil Stone `042090`, closed gate `01E8A3` and returned the player to Kvatch. The gate collapsed and the siege reached stage 50. The successful ascent and return used difficulty −50 and continued the save in which Ilend died.

The approach and return saves are `JoinedKvatchAtSigilStone.omwsave` and `JoinedKvatchGateClosed.omwsave` under `weynon-keeper-key-cold-39/user/saves/Bendu_Olo` in the replay root. A fresh process preserved stage 50, the destroyed gate, the Sigil Stone and the one-point Fame increase without re-running the reward. Resume from `weynon-gate-closed-cold-39/user/saves/Bendu_Olo/JoinedKvatchGateClosedReloaded.omwsave`. The audit is `joined-kvatch-closure-audit-39.json` in the replay root. Report to Savlian, join the counterattack and reach Martin in the chapel. [Earlier gate closure course](KVATCH-HANDOFF.md)

## Joined counterattack

Savlian acknowledged the gate closure and the player accepted his counterattack. His march finished at stage 65. The player entered the city through `0147DB` and Savlian's greeting `028003` started the six-attacker plaza fight at stage 70.

The guards defeated three attackers and the player defeated three. The final Dremora Churl `07200E` stayed on the upper floor through reload and city re-entry. A Flare cast from street level hit the building. The player followed the ramp between nodes 60 and 59 of the authored pathgrid `071FEB`, reached the upper floor and defeated the Dremora with Flare. This advanced the siege to stage 80. The plaza saves and trace are in `weynon-gate-closed-cold-39`. `JoinedKvatchFifthAttacker` reproduces the upper-floor encounter and `JoinedKvatchPlazaCleared` records the victory.

## Joined Martin recruitment

Savlian declared the chapel safe at stage 90. The player entered through `07214E` and explained Martin's parentage. Reply `01E8D7` recruited Martin, advanced Find the Heir through 50 to 60 and opened Weynon Priory at stage 5. The earned checkpoint is `weynon-gate-closed-cold-39/user/saves/Bendu_Olo/JoinedKvatchMartinRecruited.omwsave` under the replay root. The six plaza deaths and their attribution are in `joined-kvatch-plaza-audit-39.json`.

Saving during the civilian evacuation failed both in the live course and after restart. The debugger in `weynon-martin-recruited-cold-39/companion-cycle-gdb.log` identified Tierra `0091A2` and Oleta `090AB4`. Tierra's escort package `024AF6` targets Oleta and Oleta's follow package `024AC1` targets Tierra. The authored escort owns the destination to camp. Capturing both package targets as follower edges created a cycle. The fixed capture stores the escort target and destination in Tierra's actor state and records Oleta's follow edge in the companion graph.

The rebuilt game loaded the earned recruitment save, saved during the active evacuation and resaved in a second fresh process. Both saves preserve Tierra's destination and Oleta and Martin's follow targets. All 2,376 engine tests passed with an exact inventory match. The build receipt is `build/bruma-integration/weynon-escort-save-checks-39/verification.json`. The runtime audit is `weynon-escort-save-audit-39.json` in the replay root, using game SHA-256 `6898ca51e4e9d12dc9c097f4aad6ae383cc1e4fe89b172605f8837c43d715697`.

The evacuation replay starts from `weynon-escort-save-cold-39/user/saves/Bendu_Olo/JoinedKvatchEvacuationSavedReloaded.omwsave`.

## Joined return to Weynon Priory

The civilians crossed the chapel and city doors. Martin switched to the player follow package `01E8D8` and joined the player on the walk down to camp. Tierra's escort package finished during a one-hour wait at camp and its completion script advanced the siege to stage 95. The player used the world map to travel with Martin to Weynon Priory. The attack began at stage 7. `joined-weynon-travel-audit-39.json` records the camp and arrival saves, Martin's follow state and the elapsed journey.

The player fought the two exterior attackers who blocked the route and entered the chapel through `01DE21`. The player defeated both chapel attackers while Martin and Jauffre survived. Find the Heir reached 100. The save audit caught an initial input-helper activation of Jauffre across cells after he had moved to Weynon House. The accepted replay loaded `JoinedWeynonChapelDefended`, walked to Weynon House and used the activation key on Jauffre upstairs. The crosshair activation trace and his greeting and reply `01EE25` and `01EE2B` confirm the in-person handoff to Weynon Priory stage 20. Resume from `weynon-reunion-local-39/user/saves/Bendu_Olo/JoinedWeynonHouseReunion.omwsave`. [Weynon House gameplay handoff](WEYNON-HOUSE-HANDOFF.md)

The player walked through the cabinet opening and activated the empty chest, advancing Weynon Priory to 25. Back upstairs, the player spoke to Jauffre in person and took the Cloud Ruler Temple lead at 30. The temple marker was revealed and Martin began following with package `064C4B`. In both `JoinedWeynonCloudRulerLead.omwsave` in `weynon-reunion-local-39` and the resave `JoinedWeynonCloudRulerLeadReloaded.omwsave` in `weynon-house-local-cold-39`, Jauffre still retained the completed `JauffreWeynonPrioryUnlockChest` Find override `05D2CE` from the Amulet delivery. The next acceptance point is switching Jauffre to follow Martin before leaving for the temple.

## Current implementation

Quest routes now include locked teleport doors when the player carries their authored key. The reported siege stage 40 save held the Sigil Keep Key, and the installed master assigns it to the doors to Sigillum Sanguis. The regression checks that acquiring and removing a key changes the marker without opening the door. Nineteen focused Windows tests passed in `build-windows/checks-5179c8913a3a400d9faf860276cb06c0`. The route to the stone still needs a gameplay check.

The Kvatch plane marker now evaluates the authored `GetInCellParam` predicates, including the original Player reference alias. At siege stage 20 the installed master uses complementary predicates to switch between the tower approach and Menien inside Reapers Sprawl. The reporter's save was at that stage in the main tower. Six focused Windows tests passed, including a regression that switches targets when the player changes cells. The in-game course through the plane remains open. Local evidence is in `build-windows/checks-a909b4547323415293e9e4bc7a62ed60`.

Routes now trace back through linked exterior worldspaces. The installed master places Martin's chapel door in the Kvatch Entrance worldspace and connects it to Tamriel through the outer city gate. The same resolver can guide a player out of an unrelated interior before switching to the outdoor approach. Five focused Windows tests passed, including the exit, exterior approach and city-door transitions in a synthetic quest. Original record inspection established the Kvatch connections, while the continuous gameplay course remains open. Local test evidence is in `build-windows/checks-e0afafabf93b47d19eff3bc1fbde1cc8`.

The first travel-marker slice reads TES4 targets and journal entries, resolves the target or its accessible entrance from existing world connections, and presents the objective on the HUD, minimap and map. The map's **Show objective** action centers the marker, and its mouse tooltip displays the authored journal entry. Automatic selection currently prefers a resolvable target, then uses authored quest priority and stable form identity. The compact quest picker and native active-quest update order are later work.

The Windows evidence at `build-windows/checks-c588cc239cbc49c395ca86c9f80f8e30` verified 3,317 component tests and 2,321 engine tests at source fingerprint `57151052fec5cb564fbe26f86777943e67b0594263834e0852a777301955cd4f`. Four particle texture tests were excluded after the full run reproduced a missing PPM reader in the Windows dependency bundle. The focused Windows Python command passed 209 tests. `esmtool` loaded all 390 original quest records.

The earlier rendered diagnostic started a fresh process from a private copy of an earned post-sewer save. The HUD showed Jauffre's objective, and **Show objective** centered the pin and exposed the original Weynon Priory journal text. A separate diagnostic staged the player outside the priory and used the original door's activation to enter Weynon House, where the HUD bearing and local map showed the objective. The existing world-map background rendered white in that setup, including on the older local comparison build.

## Player experience

- Display the authored quest title and the current available journal entry. Keep the HUD compact with the title and destination label, and show the longer entry in the map panel where it can be read in full. Use reference, base-object and cell names for destination labels and localized UI strings for generic actions and empty states.
- Reuse the existing map binding. Add **Show objective** to center the pin on the relevant map, and a compact list of current quests with an **Automatic** option and a manual tracking choice. Expose both actions through existing gamepad focus and mouse input. Use a distinctive pin shape and label alongside color, and keep the objective readable with the minimap hidden.
- When an authored target is indoors or in another worldspace, use a verified connection to show the entrance or next transition. In the target's cell, use its current position. When a quest provides text but no eligible target, show the text and leave the bearing empty. Where the destination is known and the route is uncertain, label the destination and omit the suggested next doorway. Bearings communicate direction. The map and any existing road information support route choice.

## Content boundary

Production code and shipped tracker configuration use record types, winning records, runtime state and engine navigation services. Quest names, FormIDs, places and expected progressions in this plan belong in test fixtures and acceptance evidence. Quest-specific tables, hand-written regional pins, stage ranges, instructions and priority overrides are out of scope, including in shipped manifests. The same tracker should accept a mod-added quest or winning override through the normal load order.

`QSTA` identifies a destination and its eligibility. It does not always identify an outdoor approach, a prerequisite quest, or the intended route past a scripted barrier. Derive an entrance from usable world connections where there is evidence. Use a different quest when the general tracker selects it after a player-facing update or the player selects it. Where shipped content gives only a journal entry or a destination behind an unqueryable barrier, show the available information. A general tracker cannot safely infer arbitrary script intent.

## Quest state and target contract

A read-only audit of the installed English `Oblivion.esm` matched SHA-256 `a26e21ea8c3041f8737ffb3a266129dedb7f8a88590625ecfecd5eb7f66b4a70`. The IDs below refer to records in that master. Re-audit the winning records in the acceptance load order, especially target condition groups, door pairs, enable parents, and variants. The base-master audit identifies the records and script transitions. The rendered tests establish how they play. [Native evidence map](../../.codex/skills/oblivion-native-oracle/references/evidence-map.md)

| Earned state | Original anchor | Acceptance observation |
| --- | --- | --- |
| Physical outdoor exit while MQ01 may still be at 88 | MQ02 `01e724` targets Jauffre `01cb98` when its stage is greater than 10. The priory has map marker `01e6ed`. | The tracker selects the available Amulet quest from earned state and projects Jauffre via the exterior approach. The exterior door `02461d` links to Weynon House door `0260e5`. The pin remains useful before priory discovery and through MQ01’s timed completion. |
| Chorrol or the priory reached; Amulet delivery still pending | MQ02 30 and 40 are distinct arrival states, and 42 can occur in dialogue. Original 40 calls `ShowMap` for the priory. The handoff runs through 50 and 100, and 100 requests MQ03 10. | Retain the Jauffre objective through the arrival and dialogue variants. Presence at the priory alone leaves the delivery pending. Verify the Amulet transfer, stage results and learned topics from the actual conversation. |
| MQ03 10, including the branch where the player has already visited Kvatch | MQ03 `01e725` initially targets Martin `01e745`, whose authored cell is the Chapel of Akatosh. | The destination appears in the Kvatch area. Review the derived exterior projection from the road and camp. Where the chapel route is blocked, keep the authored guidance visible and distinguish the destination from a usable entrance. |
| MQ03 target conditions change during arrival and conversations | MQ03 can select Savlian `028a7a`. His dialogue also advances MS48 `0224d8`, including the observed 5 and Help-to-8 beats. | The pin follows eligible targets as conditions change. Preserve early-arrival and dialogue-order variants. Verify auto-tracking or selection of the siege from the compact quest list. |
| Savlian’s instructions earned and the gate is open | MQ03 40 refers to Savlian’s instructions. MS48 10 describes entering the gate and can target a reference inside the realm. Physical gate `01e8a3` differs from gate map marker `00cef7`. | The siege's interior target projects through the gate if the world exposes that transition as usable. Otherwise its authored entry supplies the instruction. On crossing, any exterior bearing clears and an eligible local target can take over. |
| Gate closes and the chapel route changes | MS48 50 targets Savlian. Later siege stages move the action into the city. MQ03 can target Martin or Savlian around stage 45. MQ03 60 targets Weynon Priory. | Eligible targets and connections change with the earned state. Verify the path back to Savlian and through the usable city and chapel entrances. End the acceptance run when Martin agrees to leave and check that the tracker continues to honor the native return objective. |

The sewer evidence establishes physical exit and legitimate MQ01 88 → 90 → 100 on outdoor continuation. Earlier Kvatch replays use an earned-Amulet source and a declared placement at the gate map marker. The joined run now reaches the [first gate](#joined-first-oblivion-gate) from the earned sewer exit through Jauffre's handoff. [Sewer outdoor continuation](SEWER-JOINED-EXTERIOR-VERIFICATION.json) · [Savlian dialogue evidence](KVATCH-TOPIC-LEARNING-VERIFICATION.json) · [Kvatch handoff](KVATCH-HANDOFF.md)

## Implementation sequence

### 1. Pin down progression and deliver the first travel marker

1. Build editable evidence-only scenarios for the original route, an unrelated official quest and a synthetic plugin or override. Record the winning quest targets, condition groups, script and INFO references and door pairs by canonical `FormKey`. Audit the original game's active-quest selection, active-quest changes after completed conversations, stage-entry flags, and the timing of conditional journal entries before claiming native equivalence.
2. In the TES4 `QUST` loader, retain ordered `QSTA` entries with resolved reference keys, flags and scoped `CTDA`/`CTDT` lists. Retain `CNAM` text and `QSDT` flags and conditions in their respective stage entries. Preserve quest-level dialogue conditions and stage-result identities and execution behavior. Validate lengths, stable form remapping, and ordered duplicates. Update the skipped-subrecord census. A compact current-entry view is sufficient for this deliverable.
3. Resolve target conditions against a read-only quest/world snapshot through the existing native condition evaluator. Implement condition functions by their game semantics, exercising stage, completed-stage, cell and reference/global queries as the cases require. Preserve authored order and OR groups and present multiple simultaneously eligible targets when the data provides them. Treat an unsupported or unknown result as unresolved, report it in a deduplicated diagnostic and retain any independently valid targets. Keep current stage distinct from completed-stage membership.
4. Have the quest runtime record the current eligible player-facing entry when the relevant stage result is processed. Audit event timing and repeat/completion semantics. Publish a coherent objective view once nested script effects settle. Reuse native stage and running state, and determine tracker eligibility from proven entry and completion semantics. Refresh target conditions as world state changes. Keep previously earned journal text keyed by stage and entry ordinal so later condition changes cannot rewrite that history. For old saves, recover targets from current state and show only text that is safely recoverable, falling back to the quest title when historical branch selection is ambiguous.
5. Use the same tracking policy for all quests. If the native active-quest rules can be established, use them. Otherwise make the fallback explicit: a manual selection stays selected while valid, and Automatic follows the most recent eligible player-facing quest update. Housekeeping stages and target-only refreshes should not steal focus. Use authored priority and a stable key as deterministic fallbacks where older saves lack update order. Let the player choose an eligible quest if multiple are relevant, including text-only quests. If required, add backward-compatible optional save metadata for the manual selection, entry identity and update order. Pins, world positions and route calculations are derived after load.
6. Ship the first vertical slice once an earned sewer save and a cold reload show the Weynon destination and an unrelated quest works through the same tracker. The pin is independent of discovery and fast travel. If the ordinary route needs a currently deferred command such as `ShowMap`, implement the command at its existing gameplay boundary and verify its semantics there.

Implementation entry points are the TES4 quest loader, the native condition evaluator, the existing quest state and the shared map. [QUST parser](../../components/esm4/loadqust.cpp) · [Condition evaluator](../../components/esm4/aiconditions.cpp) · [Quest state mutations](../../apps/openmw/mwworld/oblivionscriptmanager.cpp#L1450) · [Map window](../../apps/openmw/mwgui/mapwindow.cpp)

### 2. Resolve doors and moving actors, then join the Weynon–Kvatch route

1. Let the world layer produce both a regional destination and the immediate actionable target for the player’s cell. Within the same cell or exterior worldspace, use current reference coordinates. For a loaded actor, prefer its live position. For an unloaded actor, consult the existing saved and low-process positions before using the winning authored location. Respect enabled state, enable parents, deletion, and death when the action requires a living actor. Query by placed reference identity and avoid materializing distant cells, starting scripts, or storing GUI-facing pointers across cell changes.
2. Build or reuse a read-only index of directed transitions from winning `XTEL` links and world/cell identities. Consume dynamic destinations only when the owning gameplay service exposes them, including gates if their destination is assigned at runtime. Start with generic door links and inspect the existing interior-to-exterior projection for concepts to reuse. Search from the player or target through eligible transitions and distinguish the destination's exterior projection from the first transition to take now. Keep interior coordinates local. Account for disabled references, known locks and one-way connections, and handle cycles and multiple exits deterministically. A worldspace transition graph cannot guarantee walkability within terrain or infer an arbitrary script's lockout. Suppress a claimed next step where a connection is unknown or blocked. Cache topology by content revision and recheck dynamic availability as needed without loading distant cells or rebuilding widgets every frame.
3. Render both cues from the same objective view. Reuse world-map projection, local-map transforms, zoom and pan. Identify or clamp off-map objectives clearly, with a directional cue for offscreen targets and no stale bearing if the player is on the target or in the wrong world. Update on settled quest transitions, load, cell change, and changed target position or availability. Follow existing HUD visibility and dialogue behavior. Bind the map action to the accepted gamepad focus model and preserve the map’s normal player-centering action.
4. Walk out of the sewers, cross to Weynon, use the correct door, speak to Jauffre, verify delivery, and continue by road to the Kvatch camp and Savlian. Fix gameplay dependencies only when a reproduced failure blocks this course. Fix them at their existing ownership boundary, such as original INFO conditions/results, inventory transfer, quest events, or a real door transition. Keep guidance read-only throughout.

### 3. Follow the siege through the Kvatch entrance

1. Add the MS48 entry step and actual gate transition to the joined course. Verify the cue changes on entry and that a reload inside the realm never points across unrelated world coordinates. If a game service owns a gate link absent from the static index, expose it by transition type for all affected content. Use eligible authored targets and earned journal text on deeper siege beats. Use the current Kvatch handoff to identify remaining gameplay prerequisites.
2. After ordinary gate closure and the post-gate conversation work end to end, verify the transition back to Savlian, the usable entrance into ruined Kvatch, the chapel, and the switch to Martin. Run the chapel blocked/unblocked variants and return-leg handoff. Record the first-gate delivery independently if the existing siege course still blocks the chapel run. [Kvatch handoff](KVATCH-HANDOFF.md)

## Acceptance and evidence

| Layer | Evidence required |
| --- | --- |
| Record and parser | A synthetic TES4 fixture covers multiple `QSTA` entries, conditional `CNAM` entries, condition scoping, remapping, malformed lengths, and preservation of dialogue conditions and stage-result ordinals. The official-record audit anchors target and door identities and records winning content and hashes. |
| Generality | Run an unrelated official quest and a synthetic mod-added quest from the same UI. Test a winning override that changes the target and an entrance without engine or shipped tracker configuration changes. Cover competing tracked quests, manual persistence, a text-only stage, multiple eligible targets, a one-way or cyclic door chain, and unknown script-created links. All named route cases live in tests and evidence. |
| Engine and save | Test prior saves, early Kvatch arrival, MQ01 completing while MQ02 remains active, the MQ02/MQ03 handoff, competing MQ03/MS48 updates, changed actor positions, dead/disabled/missing targets, wrong-world and blocked-door cases. Cover marker removal and stable re-selection after load. Verify repeated queries leave gameplay state untouched. Include a Morrowind HUD/map regression. |
| Joined normal input | From an earned sewer exit save, use ordinary movement, activation, dialogue and map controls to reach Weynon, deliver the Amulet, then reach Savlian and enter the first gate. No player relocation, stage injection, item grants, or travel shortcuts in the joined acceptance run. Staged diagnostics can isolate a failing beat. Once gate closure works, run the same chain through the chapel and the conversation with Martin. |
| Fresh process | Save and restart on the shore, inside Weynon House before delivery, after the MQ03 handoff, and around the Kvatch/gate transition. Verify the current marker and next action after load. Check representative post-gate and chapel states for the extended course. Inspect saved stages, completed stages, inventory authority and accepted world transitions independently of the UI. |
| Visual and input | Capture the shore with the map and bearing, the priory exterior and interior, the handoff to Kvatch, and the camp, barricade and gate. Review with mouse/keyboard and gamepad, including a small supported resolution and another UI scale. Have a player follow the route using the build’s cues alone. Record where they miss a crossing or take the wrong path and refine only the cues implicated by that run. |

Use focused parser/world suites while developing. At the first-gate delivery and the later chapel checkpoint, record the implementation revision, exact test inventories, applicable sanitizer results, original-content run provenance, screenshots, and save/reload results. Report record parsing, executable behavior, visual checks and route completion as distinct evidence. Track remaining gaps by unsupported condition, command, transition type or UI capability so subsequent quests extend the common implementation. Full journal history UI, compass parity and exterior rendering remain separate work. [Build and test workflow](../../.codex/skills/openmw-build-test/SKILL.md)
