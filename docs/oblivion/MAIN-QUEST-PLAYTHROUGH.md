# Main quest playthrough, 16 December 2026

Follow one new character from the Imperial Prison through Light the Dragonfires. Resume only from saves earned on this run. Local journal, screenshots and evidence live in `build/mq-dec16/`. The course is incomplete.

## First ambush

`prison/full/course` began a new Imperial game with Oblivion.esm (SHA-256 in `hashes.txt`). The intro was skipped. The SDL course used additional movement and camera input at the shackles, recorded in `manual-input.log`. The group stalled at CharacterGen 22. Reloading its retained quicksave 12 (SHA-256 `aaf49940ac232a574a74bc1bc8572ab9fdd55735bcb8b789d4be8498af88f7ce`) reproduced the exhausted route on the original build in `control02`.

The route from the holding room through door 04f7a2 ends on a balcony. All four Travel packages permit falls. When no connected route exists, a resident can now take a usable interior door to a nearby platform with a clear descent toward the arrival area. The engine still moves the actor and runs the authored scripts. The first attempt (`drop01`) reached stage 24 but missed the other three approaches. Including the Travel radius horizontally let all four descend in `drop02`. Each used the door once, Renault died and the guards defeated the four attackers. The native run ended without errors, pending work or unsupported commands. Both F5 files matched their live snapshots. The full engine inventory passed 2,492 tests in `ai02/verification.json` on source fingerprint `48deee177c5881b88a4abe9f4ec1308af35c4513f3ecb2ad6feb5f386ee60941`.

**Open reload discrepancy.** The strict course audit failed on the reference count. Both original and patched processes produced byte-identical load snapshots (`live-3-2.json`), adding 6,516 references and changing 117 custom states, 55 enabled flags and two AI positions relative to the source. No quest or player difference was observed. Keep this separate from the routing result.

Continue from `drop02/course/retained-saves/3-0004-Quicksave.omwsave` at stage 26. Verify escape and the outdoor reload before proceeding to Weynon Priory.
