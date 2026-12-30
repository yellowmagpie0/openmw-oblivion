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
the [Orrery route](ORRERY.md). See [stock chests](#stock-chests)
for the separate purchase path.

Relinked gate `inventory-frame-04/verification.json` passed
232 component tests and 44 engine tests. The first clean
run (-03) exposed three wire tests missing the v137 empty
table count. Updated the common expected layout and added
zero, nonzero, negative and legacy cases. Use -04 for
component evidence. Rechecking the compiled corpus gave
18 SetItemValue calls and 24 remaining missing commands
(149 uses). See `receipt-commands/commands.tsv`.

## Stock chests

The installed records in `dlc/sellers.log` (`python3 dlc/sellers.py`)
show distinct ownership patterns. IDs are local to each plugin.
The matching quest scripts are under `dlc/<plugin stem>/`.

| Vendor | Cell | Linked XMRC | Second chest | Unlock |
| --- | --- | --- | --- | --- |
| Aurelinwae 00124a | 02c163 | 00124d | 00124f | 000d53 |
| Rowley 003288 | 031349 | 0065ae | 0065b0 | 0041c4 |
| Battlehorn 00b094 | 02c171 | 019b9a | 00b095 | 00b089 |
| First mate 00fd5e | 094931 | 00fd61 | none needed | 003e84 |

The Battlehorn primary has no XOWN. An explicitly linked
container can be originally unowned. Reject changes to a
different owner and removal of a prior owner. The three
secondary chests start disabled and unowned. Each is enabled
and assigned to the seller by script in the linked chest's
cell. Do not expose ordinary personal chests just because
they have the same owner. Recheck the physical source at
confirmation. Sales still use the primary chest.
Same-cell persistent containers authored with Vendor
or ChestVendor base IDs can also supply stock if they
still belong to the merchant. The Main Ingredient's
brandy verifies this case with no script ownership
change. See [Sanguine's offering](DAEDRIC-SHRINES.md#sanguines-offering).

First mate caveat. The six Thieves Den receipt scripts do
exist on stock. NPC 00398b has zero service flags. The
installed dialogue INFOs 01601f, 016021–25 directly charge
500 for the captain's quarters or 1,000 each for the other
five, advance stages 20–70 and increment DunbarrowUpgradeCount.
Follow these choices for the playable course. Reachability
of the corresponding OnAdd handlers is unknown. Do not
require access to that chest or a barter option to hire crew.

A fresh acquisition with OnAdd and only inventory events
now prepares one new owner per purchase before publishing
the stock and gold changes. Advance the serial at commit
and deliver OnAdd after the transfer. Existing owned items
keep their serial. Merchant-side callbacks on sale remain
unsupported. Keep those sales out of the offer list.

Runtime e8475bf7a81d. `merchant-stocks-01/verification.json`
passed 44 engine checks including the unloaded shop,
changes to ownership and enablement, and script eligibility.
`stock-boundary.log` passed 47 boundary and feature tests.
Real purchases, repeated sales of identical goods from
different chests and service use still need gameplay evidence.
