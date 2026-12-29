import sys
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import oblivion_coverage as audit
from tes4_m15_fixture import group, record, string, sub


class QuestInventory(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.path = Path(temp.name) / 'Oblivion.esm'
        self.header = record('TES4', 0, b'')
        self.unnamed = record('QUST', 2, sub('INDX', b'd\0') + sub('QSDT', b'\1'))
        self.internal = record('QUST', 1, string('EDID', 'Internal'))
        self.review = dict(zip(audit.REVIEW, ['content:oblivion.esm:000001', 'Internal', 'internal',
                                              'test controller', 'unknown', '', '', 'check trigger', 'D7']))

    def load(self, body):
        self.path.write_bytes(self.header + group(b'QUST', 0, body))
        return audit.load_base(self.path)[0]

    def test_unnamed_internal_deleted_and_completion_flag(self):
        quests = self.load(self.unnamed + self.internal + record('QUST', 3, b'', 32))
        rows = audit.join(quests, [self.review])
        self.assertEqual([r['category'] for r in rows], ['internal', 'unknown', 'unknown'])
        self.assertEqual(rows[1]['complete_entries'], '100')
        self.assertFalse(rows[1]['named'])
        self.assertEqual(audit.totals(rows)['deleted'], 1)
        self.assertEqual(audit.totals(rows)['evidence']['unknown'], 3)

    def test_rejects_duplicate_keys_and_bad_boundaries(self):
        for body in (self.internal * 2, self.internal[:-1], b'GRUP'):
            with self.assertRaises(ValueError):
                self.load(body)

    def test_rejects_bad_reviews(self):
        quests = self.load(self.internal)
        for reviews in ([self.review] * 2, [dict(self.review, editor='other')], [dict(self.review, key='absent')],
                        [dict(self.review, category='deleted')], [dict(self.review, evidence='outcome')]):
            with self.assertRaises(ValueError):
                audit.join(quests, reviews)
