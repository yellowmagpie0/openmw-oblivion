# Dark Brotherhood playthrough

Follow one character from recruitment in Bruma through the sanctuary contracts, the dead drops, Honor Thy Mother and the first repeatable Whispers of Death assignment. Carry each accepted save into the next quest. Exercise the original handoff dialogue and check journal, rewards and persistent changes across a restart.

## Recruitment in Bruma

The starting save is `build/bruma-integration/replay/joined-azura-shrine-cold-39/user/saves/Bendu_Olo/JoinedAzuraGuildGlowDustBeforeBed.omwsave`. Bendu has access to a guild bed. Dark00General is running, Dark01Knife is stopped at stage zero and the murder count is zero.

At revision `5712cb5165`, four ordinary melee hits in the Bruma guild basement killed Selena Orania. The death callback credited the player. The resulting save still had a zero murder count, a clear murderer flag and a stopped Dark01Knife. Load and save observations, process log and private save are under `build/bruma-integration/replay/dark-recruitment-02`. The saved file SHA-256 is `4eec77c4354223bf2e5776fd1c3e27d70a478a1447b7f29bf740d76cb76da057`.

The replay in `dark-recruitment-03` recorded the original “forces unknown” message and enabled Lucien (0177D2). The independent `dark-recruitment-cold-03` process loaded and resaved that result. `scripts/verify_dark_recruitment.py` checked the starting save and both resulting saves, including one player murder, the running quest at stage zero, the general quest's recruitment variable and Selena's death attribution. The game binary SHA-256 was `71aeacd07051e7c9e28c22c184267997b1924cd33bc7c1ea27b56fbd16e06eb3`.

The death callback uses the fork's combat target and fight score to distinguish a peaceful NPC. This is an approximation for resident actors. The original executable's player-owned counter mutation is documented in the Hackdirt player conditions evidence. Its caller at 00600949 also consults the victim's process and evil status.

Continue from `dark-recruitment-cold-03/user/saves/Bendu_Olo/DarkRecruitmentReloaded.omwsave`. Use the guild bed, meet Lucien and receive the Rufio contract. All subsequent quests await runtime verification.
