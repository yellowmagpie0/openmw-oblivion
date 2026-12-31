# Mehrunes’ Razor

[Campaign controls and evidence root](HORSE-ARMOR.md).
Oblivion.esm, then DLCMehrunesRazor.esp 8d52b80c7ceb,
then the two observer scripts. The Razor mesh, textures
and icons are present in the installed Oblivion archives.
Normal difficulty on runtime 57dabe282ce1.

## Sundercliff Watch

C1 from b301/PeryiteSpellBreakerCold f4f990fe95a6.
The prior shrine course used diagnostic travel. All new
movement here used player controls. Out of combat after
character generation, c077 advanced 000ed9 to stage 10
and revealed the 00206b marker with flags 1 at 01:16:19.
Selected the quest in the notice. RazorOpeningIsolated
efe2a35546b4 matched disk and live. See
`c077/razorOpeningPlayable.png` and
`razor-opening-isolated.review`.

Restarted in c078 with the same plugin. The opening
journal and reveal flag survived (`razor-opening-cold.review`).
Dropped the
spare Goblin Shaman Staff using the inventory. The
inherited carry weight dropped from 325/320 to 315/320.
Followed the installed terrain path grid northeast
from Peryite's Shrine, passing Lost Boy Cavern.

c078 discovered Sundercliff Watch at 01:34:16.
The final approach used the official plugin's terrain
path grid overrides. Used the ordinary jump and forward
inputs to cross the last step, then Space on 00206a
at 01:35:48. The entry volume 004afa advanced the
quest to 15. Dismissed the journal and saved inside
000ce6 with 181 HP.

RazorWatchEntry 6fb9d92b7a21 and fresh c082
RazorWatchCold 828332fd893c matched their live
snapshots. Both retained stages 10 and 15, the two
journal entries and the discovered map marker (flags
3). See `razor-watch-cold.review`,
`c078/razorWatchInside.png` and `c082/razorWatchCold.png`.
C1 passed in isolation. C2 starts from RazorWatchCold
and covers the steward's door and the approach to the
village.
