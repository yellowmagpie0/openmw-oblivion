import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from verify_azuras_shrine_arrival import WELL, WELL_SCRIPT, verify_well_start


class AzuraWellStartupTest(unittest.TestCase):
    load = f"event=onload unit={WELL_SCRIPT}@oblivion.esm/object/unit=0 instance={WELL}"
    backward = f"playgroup ref={WELL} group=backward played=true"
    idle = f"playgroup ref={WELL} group=specialidle played=true"

    def check_log(self, *events):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "openmw.log"
            path.write_text("\n".join(events), encoding="utf-8")
            verify_well_start(path)

    def test_existing_uphill_replay(self):
        self.check_log(self.backward, self.idle)

    def test_joined_visit_plays_the_authored_onload_and_game_mode_groups(self):
        self.check_log(self.load, self.backward, self.idle)
        self.check_log(self.load, self.backward, self.backward, self.idle)

    def test_repeat_or_unexplained_backward_fails(self):
        for events in ((self.load, self.backward, self.idle, self.backward, self.idle),
                       (self.backward, self.backward, self.idle),
                       (self.backward, self.idle, self.load)):
            with self.subTest(events=events):
                with self.assertRaisesRegex(ValueError, "Unexpected shrine well startup sequence"):
                    self.check_log(*events)
