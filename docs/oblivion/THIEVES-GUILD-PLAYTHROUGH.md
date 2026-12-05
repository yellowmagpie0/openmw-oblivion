# Thieves Guild playthrough

Carry Bendu Olo's earned save from recruitment through the guild commissions,
the fencing thresholds, the Gray Fox's jobs, and the final guildmaster
handoff. The campaign uses the installed Oblivion master at difficulty −100.
Bendu chose Thief through the sewer exit's class review. He uses sneaking,
lockpicks, and pickpocketing during burglaries and avoids killing witnesses.

## Finding the Thieves Guild and May the Best Thief Win

Bendu read the wanted poster on the Waterfront (0513C8), which taught the
Gray Fox topic. Armand, Methredhel, and Amusei converged at the Garden of
Dareloth after midnight. Voice of the Emperor raised Armand's disposition
enough to reveal Join the Thieves Guild. After Bendu selected it, the original
briefing ran and stage 10 stocked one diary (0355ED) in Amantius Allectus'
desk (035E7D).

In `build/bruma-integration/replay/thieves-class-review-02`, Bendu picked the
level-10 front door, sneaked inside, and opened Caula's pockets. Her key and
five gold remained in her inventory after the attempt. Bendu took the diary
from the desk while sneaking, reached stage 40, and returned to Armand with
zero bounty. `ThievesBeforeDiaryReport` preserves the blocked turn-in. The
menu offered Gray Fox only despite Armand being at the meeting marker.
The stage-10 result also deferred `SetQuestObject Methredhel 1`.

Armand's final spoken response (05143F) carries NAME links for Thieves Guild
Test and Amantius Allectus. The original executable identified in
`build/oblivion-compat/thieves-guild/original-exe.json` calls response
006B7C30 from ScriptSay at 0062AD7E. The response calls 005308D0 before its
result. That helper supplies the INFO topic list at offset 28 hex to the
Player at 0066C6A0. The verified shared response oracle is
`build/oblivion-compat/m15/S4/native-dialogue-result-history-oracle-01/verification02.json`.
Scripted speech now teaches the original INFO links through the player's
dialogue knowledge.

The original SetQuestObject path dispatches through the NPC base vtable
00A53DD4 to 0046AA80. Eight instruction cases confirmed that positive flags
set bit 0400 hex, while zero and negative flags clear it and preserve
unrelated bits. The probe supplies the decoded arguments and records the
change notification at 0046ABF0. The fork accepts NPC bases in the existing
save-backed quest flag store.

In `thieves-recruitment-fixed-03`, the rebuilt game taught both topics during
the briefing and set Methredhel's quest flag at stage 10. Bendu picked the
house lock again, crouched past the dining table, took the diary, and
returned to Armand. Thieves Guild Test opened response 01811E. Armand took
the diary and granted the Pickpocket rank and one Infamy. The contest
completed at stage 100, cleared Methredhel's flag, and opened Untaxing the
Poor and Independent Thievery. The independent `thieves-recruitment-cold-04`
process loaded and resaved the enrollment.

`scripts/verify_thieves_guild_recruitment.py` checks the baseline, corrected
and reloaded saves. The game binary SHA-256 was
`4a36e296ecbc7ed4711d796063439c88940bc6f226e24911a08e1e86d0616965`.
Under `build/oblivion-compat/thieves-guild`, the focused engine run passed 40
tests, the full engine inventory passed 2,431, and the Python run passed 643.
The reports are in `recruitment-engine-02`, `recruitment-integration-03`, and
`recruitment-python-04`.

**Current checkpoint** — Continue from `ThievesGuildJoinedReloaded.omwsave`
under `build/bruma-integration/replay/thieves-recruitment-cold-04/user/saves/Bendu_Olo`.
The next commission requires fencing 50 gold worth of stolen goods through
Ongar. Independent Thievery currently stops its update on the unsupported
`GetAmountSoldStolen` command. The guild expulsion script separately reports
unsupported `GetPCFactionAttack`. The alternate diary recovery route,
commission quests, later fences, and Gray Fox assignments remain open.
