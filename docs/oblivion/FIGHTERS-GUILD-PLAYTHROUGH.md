# Fighters Guild playthrough

Carry Bendu Olo's earned saves from enrollment to Guildmaster using the original contracts, dialogue and world interactions. The campaign uses difficulty −100 and the installed Oblivion master. The local input driver supplies movement and observation. Save checks inspect the binary runtime record.

**Current checkpoint** — Azzan admitted Bendu as an Associate in Anvil. A Rat Problem is at stage 10 in the cold save, with public access restored for Arvena's house and basement. Continue with Arvena's mountain lions, Pinarus's hunt and Quill-Weave's nighttime visit, then report and take The Unfortunate Shopkeeper. The later Anvil and Cheydinhal contracts, Modryn's assignments, the Blackwood Company and Guildmaster duties remain open. Newheim's Flagon and expulsion and reinstatement remain to be checked separately.

## Enrollment in Anvil

Bendu started from `JoinedAzuraBrumaArrival`, fast-travelled to Anvil Main Gate, used the Fighters Guild door (0308D5) and spoke to Azzan (035743). His Join the Fighters Guild dialogue (02427A) offered two responses. Bendu accepted through 02427C. The script set Fighters Guild rank to 0 (Associate) and advanced Join the Fighters Guild to stage 100. The pre-enrollment and Associate saves are in `build/bruma-integration/replay/fighters-anvil-01/user/saves/Bendu_Olo`. Bendu entered with no bounty or infamy. The source save, master and initial binary hashes are in `build/oblivion-compat/fighters-guild/anvil-start-01.sha256`.

## A Rat Problem

Azzan's Contract topic opened the Rats response (0356B3). The first run reached stage 10, then both the dialogue result and the stage result stopped with OBSV100 at SetCellPublicFlag. Arvena's scheduled package left the front door unlocked, so Bendu still entered and defeated the first lion. The baseline stage-40 save retains the missing flags. `anvil-contract-failure-01.log` records both failed scripts.

The original Oblivion 1.2.0416 command table entry 00B0E5F8 dispatches to 005031A0. The handler passes a signed positive comparison to 004C9840, which changes bit 0x20 on the CELL and marks it changed. The executable hash and instructions are in `original-cell-public-01.txt` and `original-cell-public-setter-01.txt`. The fork saves that bit override by CELL FormKey and reads it for trespass and door access. Older saves use the authored flags until a script changes them.

Bendu repeated the Rats response from the Associate save in `fighters-anvil-04`. Both scripts advanced, the house (0308C3) and basement (04CE5C) received public flags, and Arvena's package was reevaluated. The separate `fighters-anvil-cold-04` process restored the contract and saved again. The five-save check in `scripts/verify_fighters_guild_anvil_entry.py` covers initial rank, enrollment, the original fault, both flags and the restored journal. Its report and the runtime trace are `anvil-entry-saves-04.log` and `anvil-contract-replay-04.log`. Continue from `FightersGuildRatContractReloaded.omwsave` in this cold run.

The public-cell change passed 2,388 engine tests in `anvil-cell-engine-05` and 637 Python tests in `anvil-cell-python-04`. The gameplay binary matches the CMake-built runtime in `anvil-runtime-04.sha256`.
