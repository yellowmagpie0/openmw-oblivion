# Official content coverage handoff

Target English 1.2.0416 ordinary play with native saves and preserved Morrowind behavior.
Follow [the plan](POST-CAMPAIGN-PLAN.md) and [checkpoint reviews](MILESTONE-A-REVIEWS.md).
All counts here concern coverage. M20 and release acceptance remain open.

**A2-20 complete.** 390/390 base records reviewed, 127 linked outcomes, 252 with no linked observation.
Next A3 DLCShiveringIsles.esp against the base master. Stop after counts and gap review.

## Reproduction

From the checkout, use the installed official Data directory and a fresh local output path.

```sh
DATA="$HOME/.local/share/Steam/steamapps/common/Oblivion/Data"
OUT=build/oblivion-compat/milestone-a
python3 scripts/oblivion_coverage.py --data "$DATA" --output "$OUT/base-check"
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
