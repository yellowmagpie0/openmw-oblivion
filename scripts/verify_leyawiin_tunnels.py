"""Verify the crossing into Leyawiin's Wastes and the two caves below the towers."""
import argparse
from pathlib import Path

from verify_anvil_upper_tunnels import verify_tunnel_landings


def verify(entrance, lower, end, upper, log):
    verify_tunnel_landings((
        (entrance, 0x26F13, 0x53201, 0x4E61B, 0x4AAEB, (69131, 52338, 133)),
        (lower, 0x4BCB8, 0x9C0D5, 0x9C0D6, 0x99D8C, (4132, -5308, 1331)),
        (end, 0x9C0D8, 0x5199D, 0x531E9, 0x51891, (2073, -3681, -213)),
        (upper, 0x519E7, 0x4B6C1, 0x531F5, 0x4AAE9, (67856, 59312, 236)),
    ), log, gate_id=0x26F13, plane_gate=0x53201, expected_counters=[4, 28, 0, 4])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("entrance", "lower", "end", "upper", "log"):
        parser.add_argument(name, type=Path)
    verify(**vars(parser.parse_args()))
    print("Verified Leyawiin's gate and both cave passages to the upper Wastes.")
