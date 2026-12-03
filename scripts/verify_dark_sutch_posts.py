"""Check the two Fort Sutch assignments after the fort conversation."""

import argparse
import json
from pathlib import Path

from verify_noon_inscription import form, require


POSTS = {form(0x314DC): form(0x32669), form(0x314DE): form(0x3266A)}


def verify(log):
    pending = set(POSTS)
    with log.open(encoding="utf-8") as stream:
        for line in stream:
            event = json.loads(line)
            actor = event.get("actor")
            if actor in pending and event.get("package") == POSTS[actor] and event.get("event") == "phase" \
                    and event.get("from") == 2 and event.get("to") == 4 and event.get("reason") == "destination-reached":
                print(f"{actor} reached {POSTS[actor]} at game hour {event['game_hour']:.2f}", flush=True)
                pending.remove(actor)
                if not pending:
                    return
    require(not pending, f"Mercenary assignments still in progress: {sorted(pending)}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("ai_log", type=Path)
    verify(parser.parse_args().ai_log)
