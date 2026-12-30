# Merchant upgrades

C2 shared dependencies. [Campaign setup and local evidence
root](HORSE-ARMOR.md). The [audit](MILESTONE-A-GAPS.md) is the
historical baseline. The editable command inventory tracks changes.

## Receipt values

Installed sources. The 18 active SetItemValue calls all pass
zero. They cover 11 Battlehorn scripts, six Thieves Den scripts
and the shared 0ca0fd furnishing script. Battlehorn 00b0a3
calls it before enabling the library and incrementing
TotalBought. The other two groups also need their later
DoOnce writes. A command count alone understates the impact.
For example, four Frostcrag receipts in 00124e and seven
Deepscorn upgrades in 0065af use the same master script.
See the original missing-calls.tsv and local `dlc/vendors.py`.

Independent executable check. Installed Oblivion.exe SHA-256
`a8f313845c1545e9a60e1e995961eef4c033115da9443f6d756341df3c2b7dc6`.
At image base 00400000, table 00b0fe08 maps 1155 to
00506810. This takes a reference and one integer. The handler
obtains the base object and casts to TESValueForm at
00506874. 004703c0 writes the value and raises change bit 8.
See `fall/metadata.json`, `python3 dlc/cmd.py` and
`bash localdis 506810 5068b6` under the local evidence root.
Static check only.

SetItemValue now records a nonnegative value by winning base
in the Oblivion profile. Projected item definitions, inventory
prices, barter and theft use it. The installed records remain
unchanged. T4ST v137 retains the map, including zero, with
no overrides in older saves. Both codecs check order and
reject malformed entries. Generated items, negative inputs
and automatic potion valuation are outside this check.

The focused OnAddChangesSharedBaseValueBeforeTheNextInstruction
test passes with the other 43 engine cases in
`inventory-frame-02/engine.log`. The runtime reader, fixture
preflight and crime contracts passed 290 Python tests in
`receipt-py.log`. Independent checks for save layout also use
the [Orrery route](ORRERY.md). An actual furnishing purchase
needs the merchant stock path. Currently the UI only includes
the linked chest and the transfer rejects a new scripted
purchase. C2 still needs that path and service checks.

Relinked gate `inventory-frame-04/verification.json` passed
232 component tests and 44 engine tests. The first clean
run (-03) exposed three wire tests missing the v137 empty
table count. Updated the common expected layout and added
zero, nonzero, negative and legacy cases. Use -04 for
component evidence. Rechecking the compiled corpus gave
18 SetItemValue calls and 24 remaining missing commands
(149 uses). See `receipt-commands/commands.tsv`.
