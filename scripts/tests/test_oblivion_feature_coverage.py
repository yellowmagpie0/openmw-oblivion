import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import oblivion_script_coverage as scripts
from oblivion_features import summarize


class ScriptCoverage(unittest.TestCase):
    host = """
    OblivionScriptManager::call(
    if (name == "x") return 0;
    {"pcexpelled", ESM4::FactionFlag::PlayerExpelled},
    throw ObScript::RuntimeError("OBSV100", "unsupported");
    if (name == "y") {}
    """

    def test_scope_and_suffix_dispatch(self):
        dispatch, _ = scripts.handlers(self.host)
        self.assertEqual(set(dispatch), {'x', 'getpcexpelled', 'setpcexpelled'})

    def test_earlier_revision_excluded_and_role_counts_checked(self):
        unit = dict(owner='content:base:000007', plugin='Base', editor_id='', id='original',
                    static_calls=[dict(name='x', line=2, event='OnLoad')])
        replacement = dict(unit, plugin='AddOn', id='override',
                           static_calls=[dict(name='Y', line=3, event='GameMode')])
        roles = [dict(name='x', command_uses=1, condition_uses=0),
                 dict(name='y', command_uses=0, condition_uses=1)]
        report = dict(coverage=roles, units=[unit, replacement])
        rows, missing = scripts.command_rows(report, {('base', 7): 'addon'}, self.host)
        self.assertEqual([r['uses'] for r in rows], [0, 1])
        self.assertEqual(missing, [dict(feature='y', site='override GameMode L3')])
        roles[1]['condition_uses'] = 2
        with self.assertRaisesRegex(ValueError, 'roles'):
            scripts.command_rows(report, {}, self.host)

    def test_unknowns_and_uses_counted_separately(self):
        rows = [dict(uses=uses, implementation='branch', evidence='unknown', priority='P2') for uses in (3, 0)]
        totals = summarize(rows)
        self.assertEqual(totals['evidence'], {'unknown': 2})
        self.assertEqual(totals['evidence_uses'], {'unknown': 3})
