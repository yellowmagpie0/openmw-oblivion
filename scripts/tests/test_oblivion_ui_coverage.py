import hashlib
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import oblivion_ui_coverage as audit


MASTER = b"""<menu name="DialogMenu">
<!-- <menu name="UnusedMenu"> -->
<rect name="HUDReticle">
<rect name="SomePanel">
<menu name="dialogmenu">"""


class OblivionUiCoverageTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.log = self.root / "process.log"
        self.log.write_bytes(
            b"early diagnostics\xff\n"
            b"TES4 UI text check: menu=dialogmenu labels=0 images=0 canvas=960x720\n"
            b"[02:00 I] TES4 UI text check: menu=DialogMenu labels=3 images=0 canvas=960x720\n"
            b"TES4 UI text check: menu=dialogmenu labels=4 images=1 canvas=960x720\n"
            b"TES4 UI text check: menu=HUDReticle labels=0 images=1 canvas=1280x720\n"
        )

    def test_reads_multi_root_master_and_ignores_comments(self):
        self.assertEqual(audit.inventory(MASTER), {"dialogmenu", "hudreticle"})
        with self.assertRaises(ValueError):
            audit.inventory(b"<!-- <menu name=\"Hidden\"> -->")

    def test_records_first_visible_occurrence_and_source(self):
        result = audit.coverage(MASTER, [self.root, self.log], [])
        self.assertTrue(result["passed"])
        self.assertEqual(len(result["logs"]), 1)
        log = result["logs"][str(self.log.resolve())]
        self.assertEqual(log["sha256"], hashlib.sha256(self.log.read_bytes()).hexdigest())
        self.assertEqual(log["layouts"]["960x720"]["dialogmenu"], {"line": 3, "labels": 3, "images": 0})
        self.assertEqual(result["observed"], 2)

    def test_requires_each_requested_canvas(self):
        result = audit.coverage(MASTER, [self.log], ["960x720", "1280x720", "1024x640"])
        self.assertFalse(result["passed"])
        self.assertEqual(result["missing"], {
            "all": [], "960x720": ["hudreticle"], "1280x720": ["dialogmenu"],
            "1024x640": ["dialogmenu", "hudreticle"],
        })

    def test_diagnostic_without_layout_fails_combined_report(self):
        other = self.root / "errors.log"
        other.write_bytes(b"TES4 UI missing image: name=icon\nTES4 UI text overflow: name=text\n"
                          b"TES4 UI text overlap: menu=magicmenu tiles=magic_item_name,magic_item_duration\n")
        result = audit.coverage(MASTER, [self.root], [])
        self.assertFalse(result["passed"])
        self.assertEqual(result["diagnostics"], 3)
        self.assertEqual([entry["line"] for entry in result["logs"][str(other.resolve())]["problems"]], [1, 2, 3])

    def test_empty_or_unrelated_logs_cannot_satisfy_requirement(self):
        self.log.write_bytes(b"TES4 UI text check: menu=Other labels=1 images=0 canvas=960x720\n")
        result = audit.coverage(MASTER, [self.log], [])
        self.assertFalse(result["passed"])
        self.assertEqual(result["observed"], 0)
        self.assertEqual(result["additional"], ["other"])
        self.assertFalse(audit.coverage(MASTER, [], [])["passed"])


if __name__ == "__main__":
    unittest.main()
