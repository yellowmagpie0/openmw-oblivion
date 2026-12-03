# Fighters Guild playthrough

Carry Bendu Olo's earned saves from enrollment to Guildmaster using the original contracts, dialogue and world interactions. The campaign uses difficulty −100 and the installed Oblivion master. The local input driver supplies movement and observation. Save checks inspect the binary runtime record.

**Current checkpoint** — Azzan admitted Bendu as an Associate in Anvil. A Rat Problem is at stage 50 in the cold save. Pinarus has delivered his hunt briefing. Continue from the outdoor hunt, then verify the second basement lion, Quill-Weave's nighttime visit and the handoff to The Unfortunate Shopkeeper. The later Anvil and Cheydinhal contracts, Modryn's assignments, the Blackwood Company and Guildmaster duties remain open. Newheim's Flagon and expulsion and reinstatement remain to be checked separately.

## Enrollment in Anvil

Bendu started from `JoinedAzuraBrumaArrival`, fast-travelled to Anvil Main Gate, used the Fighters Guild door (0308D5) and spoke to Azzan (035743). His Join the Fighters Guild dialogue (02427A) offered two responses. Bendu accepted through 02427C. The script set Fighters Guild rank to 0 (Associate) and advanced Join the Fighters Guild to stage 100. The pre-enrollment and Associate saves are in `build/bruma-integration/replay/fighters-anvil-01/user/saves/Bendu_Olo`. Bendu entered with no bounty or infamy. The source save, master and initial binary hashes are in `build/oblivion-compat/fighters-guild/anvil-start-01.sha256`.

## A Rat Problem

Azzan's Contract topic opened the Rats response (0356B3). The first run reached stage 10, then both the dialogue result and the stage result stopped with OBSV100 at SetCellPublicFlag. Arvena's scheduled package left the front door unlocked, so Bendu still entered and defeated the first lion. The baseline stage-40 save retains the missing flags. `anvil-contract-failure-01.log` records both failed scripts.

The original Oblivion 1.2.0416 command table entry 00B0E5F8 dispatches to 005031A0. The handler passes a signed positive comparison to 004C9840, which changes bit 0x20 on the CELL and marks it changed. The executable hash and instructions are in `original-cell-public-01.txt` and `original-cell-public-setter-01.txt`. The fork saves that bit override by CELL FormKey and reads it for trespass and door access. Older saves use the authored flags until a script changes them.

Bendu repeated the Rats response from the Associate save in `fighters-anvil-04`. Both scripts advanced, the house (0308C3) and basement (04CE5C) received public flags, and Arvena's package was reevaluated. The separate `fighters-anvil-cold-04` process restored the contract and saved again. The five-save check in `scripts/verify_fighters_guild_anvil_entry.py` covers initial rank, enrollment, the original fault, both flags and the restored journal. Its report and the runtime trace are `anvil-entry-saves-04.log` and `anvil-contract-replay-04.log`. The course continued from `FightersGuildRatContractReloaded.omwsave`.

The public-cell change passed 2,388 engine tests in `anvil-cell-engine-05` and 637 Python tests in `anvil-cell-python-04`. The gameplay binary matches the CMake-built runtime in `anvil-runtime-04.sha256`.

### Pinarus’s escort

Bendu defeated the first basement lion (04CED7) and reported to Arvena. Pinarus’s Mountain Lions response (03662B) started stage 50 and selected his escort package (036632). Bendu followed him through the back of the house and the dock gate, then around the coastal trail to the hunt site. On the first run Pinarus reached the marker and completed his package, but his script variable stayed at 1. Activating him there produced the escort reminder (03661C). The trace and saved state are in `escort-failure-05.log` and `escort-arrival-state-05.txt`.

The original Oblivion command table at 00B0B1C8 assigns OnPackageDone and OnPackageEnd the same block ID (0x10) and handler (00504460). The fork now matches either name against the package completion event and retains the authored package filter. All 30 focused engine tests passed in `hunt-package-engine-09`.

Bendu replayed from `FightersGuildDockGateWait` in `fighters-hunt-08`. Pinarus reached the same marker, his original OnPackageEnd block ran once, and his scripted greeting (03661B) selected his hunting package (036633). A separate process restored the result as `FightersGuildHuntReloaded` in `fighters-hunt-cold-09`. The four-save check in `scripts/verify_fighters_guild_hunt.py` covers the original stall, the new checkpoint just before arrival, and the warm and cold hunt states. The runtime trace and save results are in `escort-arrival-replay-09.log` and `hunt-arrival-saves-09.log`.
