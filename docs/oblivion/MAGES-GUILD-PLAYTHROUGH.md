# Mages Guild playthrough

Carry Bendu Olo's earned saves from guild enrollment through the recommendations,
Arcane University assignments, and the Arch-Mage's duties. The current run uses
the installed Oblivion master, difficulty −100, and the normal dialogue, movement,
activation and magic controls. Learn quest spells as they become available and
favor spell solutions and spell combat. The initial Warrior baseline starts
from the [Bruma enrollment run](AZURA-GLOW-DUST.md).

**Current checkpoint** — Bruma Recommendation is at stage 20 and the Mage knows
Minor Latch Crack. Continue from `MagesGuildMageAtLockedDesk.omwsave` after fixing
the Open effect. The rest of Bruma, the six other recommendations, and the
University and Arch-Mage quests still need gameplay verification.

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

The next gameplay gate is casting Minor Latch Crack on Jeanne's desk. J'skar's
authored Chameleon, its removal, and the final turn-in still require runtime
verification.
