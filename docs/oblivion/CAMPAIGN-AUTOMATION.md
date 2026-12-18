# Unattended campaign checks

These Linux integration tests play **segments from earned saves**. Running
all four is not a new prison-to-ending playthrough. The previous campaigns
combined scripted controls and operator decisions. Their screenshots, logs
and save verifiers alone cannot replay those decisions.

## Run

Use a private worker with the built Oblivion fork, its resources, installed
GOTY data, Xvfb, xdotool and the screenshot tools used by
`scripts/oblivion_compat.py scenario`. Run from the checkout with a fresh
output directory. The local defaults use the original build tree and Steam
data directory. On another machine, provision the four private saves listed
in `SEEDS` in `scripts/run_oblivion_campaigns.py` under the case names below.
Keep the saves, game data and generated evidence out of Git.

```sh
python3 scripts/run_oblivion_campaigns.py --output build/campaign-checks-001
python3 scripts/run_oblivion_campaigns.py --output build/campaign-checks-002 \
    --build build --seed-dir /private/checkpoints --data "/games/Oblivion/Data" \
    --case main --case brotherhood
```

| Seed filename | Live actions and required result |
| --- | --- |
| main.omwsave | Start at the Imperial Prison with Dragonfires complete and the armor commission at 20. Walk through the gate, enter the armory, collect all five heavy pieces and save at 30. |
| brotherhood.omwsave | Start after the return from the crypt. Approach Arquen, hear her guidance, close dialogue and save with Honor Thy Mother complete and Whispers of Death at 10. |
| isles-623.omwsave | Load the first Niben Bay ending, check the active player and quicksave. Verify succession, staff and powers. |
| isles-624.omwsave | Repeat the ending check from the other succession route. |

The runner generates scenario manifests, uses a private display and profile,
and sends F5 to the running engine. The Lua movement driver uses pathfinding,
player controls and nearby object activation. It does not issue journal
commands. The old observer plugin declarations must match the saved content
fingerprints. The runner supplies inert handlers for those declarations.

A missing seed, stalled leg, failed action or state mismatch fails the command.
Read `results.json`, then the case's `scenario.json`, `process.log`, screenshots,
event stream and quicksave. The checks require matching input and output
hashes against the runtime events, advancing ticks in one process and agreement
between the new save and its live snapshot. The two Isles cases cover reload
only. They do not exercise the earlier choices that led to each ending.

## Extending coverage

For continuous coverage, connect verified segments using only the previous
segment's output. Start with the Sanctuary return through the first weekly
payment. Gate dialogue on its actual response, allow for different petitioners,
and detect failure before advancing. A separate seed after a failure is a
new test, not a continuation. The Fighters, Mages and Thieves Guilds and
Knights of the Nine need new or restored checkpoints and route scripts.

## First live evidence

On December 18, 2026, the local main quest and Brotherhood segments passed
in `build/campaign-main3` and `build/campaign-db4`. Both Isles cases passed
in `build/campaign-isles2`. Each results file covers only its named cases.
The Brotherhood pilot needed a change to process dialogue before waiting
for 60 active frames. The gate approach needed a larger vertical tolerance
for the elevated door origins. All 668 Python tests passed in
`build/campaign-python-01`.
