# Official content coverage handoff

Target English 1.2.0416 ordinary play with native saves and preserved Morrowind behavior.
Follow the local `POST-CAMPAIGN-PLAN.md` and [checkpoint reviews](MILESTONE-A-REVIEWS.md).
All counts here concern coverage. M20 and release acceptance remain open.

**Milestone A complete.** A1, 20 base batches, ten plugins, ten subsystem
audits and 12 reconciliation reviews. Read [ranked gaps and counts](MILESTONE-A-GAPS.md)
first. The consolidated reports are in `build/oblivion-compat/milestone-a/final/`.
The [replay recipe](MILESTONE-A-FEATURES.md#reproduce-the-combined-audit)
includes the optional historical logs. All 62 tables reproduced at `3a18a1c344`.

**Future assignment only — B1, first legal Arena bout.** Use an earned
pre-enrollment save and ordinary input at normal difficulty. No specific
starting save verified here. Approach Owyn (127672) in ICArenaBloodworks
(037868) before joining (ArenaDialogue 0e0c91). Verify enrollment, equipment,
gate operation, opponent outcome, payment and next eligibility after a fresh
load. Stop there or at the first reproducible blocker. Keep disqualification
and the Thieves Den override separate. No Milestone B work started.

## Reproduction

From the checkout, use the installed official Data directory and a fresh local output path.

```sh
DATA="$HOME/.local/share/Steam/steamapps/common/Oblivion/Data"
OUT=build/oblivion-compat/milestone-a
python3 scripts/oblivion_coverage.py --data "$DATA" --output "$OUT/base-check"
python3 scripts/oblivion_coverage.py --data "$DATA" --through DLCShiveringIsles.esp --output "$OUT/prefix-check"
python3 scripts/oblivion_coverage.py --data "$DATA" --through Knights.esp --output "$OUT/full-check"
build/esmtool -t QUST dump "$DATA/Oblivion.esm" | grep -c '^  Record: QUST'
python3 -m unittest discover -s scripts/tests -p test_oblivion_coverage.py -v
```

[Editable classifications](../../scripts/data/oblivion_compat/coverage/) join on defining
plugin and local ID with an editor-ID cross-check. Source records supply the flags, stage
indices, counts of nonempty journal texts and targets, and stages with a completion flag
(one per flagged entry). None alone establishes playability or a successful ending.
No journal text, assets, captures or saves belong in git. Read the result and gap together.
An outcome covers the stated route only, progress covers an intermediate boundary,
observed covers a related system behavior, unknown means no linked observation.
An observed implementation is limited to that evidence. Absence of evidence says
nothing about whether a feature works.

Use `--through` with a plugin from `oblivion_compat.OFFICIAL_PLUGIN_ORDER` to
include it and all preceding files. Masters must already exist. Headers resolve to
an earlier master only when its local ID **and record type** match, mirroring
`FormKeyIndex::resolveRecordHeader`. The manifest for the source of each revision
classifies that revision. History and the winning plugin are explicit. The base
master also contains Isles content. A base record is not evidence of a playable
base-only configuration.

**Combined load** — `final/official/quests.tsv` reports 414 winners, with 270 playable,
131 helpers, nine internal candidates and four unresolved. Of 270, 137 have
an outcome, eight progress, five related checks and 120 unknown. Eleven
playable Knights records have outcomes. The smaller add-ons have one opening
(Orrery), one staged check (Battlehorn) and five quest records without
evidence. Spell Tomes is separate. See A5-02 in the reviews for unresolved
distribution, override and upgrade checks.

**Outside QUST** — Spell Tomes has 286 BOOK and 47 LVLI revisions. Track the
conjurer as `content:dlcspelltomes.esp:0045d6` (ACHR), separately from the
[console-supplied book and spell checks](M19-UI-EVIDENCE.md#spell-tomes-spell-icons-and-the-northern-patrol)
including books 0012ae and 00127c. Those exercises cover the prompt, decline,
learning, duplicate handling and retained answer. After A3, the
[ordinary conjurer encounters](SPELL-TOMES.md) covered two book rolls,
learning and a fresh reread in isolation and under the combined order.
Other sources and naturally rolled duplicate copies remain open.
