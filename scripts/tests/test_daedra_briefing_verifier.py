import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from verify_martins_daedric_artifact_lead import DESK_SEAT, HALL_ENTRY, MARTIN, RITUAL_START, verify_study_seat


class MartinStudySeatTest(unittest.TestCase):
    furniture = f"Native NPC furniture: actor={MARTIN}"

    def check_log(self, *events):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "openmw.log"
            path.write_text("\n".join(events), encoding="utf-8")
            verify_study_seat(path)

    def test_actor_resumes_in_desk_chair(self):
        self.check_log(HALL_ENTRY, f"{self.furniture} ref={DESK_SEAT} phase=3", RITUAL_START)

    def test_actor_finishes_sitting_down(self):
        self.check_log(HALL_ENTRY, f"{self.furniture} ref={DESK_SEAT} phase=2",
                       f"{self.furniture} phase=3", RITUAL_START)

    def test_actor_must_be_seated_before_briefing(self):
        with self.assertRaisesRegex(ValueError, "did not use his desk chair"):
            self.check_log(HALL_ENTRY, f"{self.furniture} ref={DESK_SEAT} phase=2", RITUAL_START,
                           f"{self.furniture} phase=3")

    def test_actor_must_use_the_desk_chair(self):
        with self.assertRaisesRegex(ValueError, "did not use his desk chair"):
            self.check_log(HALL_ENTRY, f"{self.furniture} ref={DESK_SEAT} phase=2",
                           f"{self.furniture} ref=content:oblivion.esm:000001 phase=3", RITUAL_START)
