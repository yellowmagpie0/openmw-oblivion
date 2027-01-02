# Post-campaign handoff

[Milestone A](MILESTONE-A.md) is the historical baseline. Update the
[editable inventory](../../scripts/data/oblivion_compat/coverage/) with new
evidence. Keep unrelated branches open.

**H10 [release review](POST-CAMPAIGN-RELEASE-REVIEW.md) is complete.**
Release is on hold. The [section 65 bridge recovery](M19-UI-EVIDENCE.md#section-65-bridge-recovery)
defeated rat 066A04 and crossed the former stall with ordinary input at
normal difficulty. The [western-rat recovery](M19-UI-EVIDENCE.md#section-65-western-rat-recovery)
then defeated 0666A7 and entered section 66. The [lower-bank recovery](M19-UI-EVIDENCE.md#section-66-lower-bank-recovery)
walked up the navigable slope and rejoined the route to the exit.
The recovered [exit and fresh Continue](M19-UI-EVIDENCE.md#recovered-sewer-exit-and-continue)
passed from `milestone-g-sewer-step-recovery-03/exterior-earned/Quicksave.omwsave`
(`a8d4805950d4`). The normal-difficulty title replay reached the [section 41
patrol](M19-UI-EVIDENCE.md#section-41-cavern-patrol-recovery) before a
modal interrupted healing. The focused recovery killed the patrol and
entered section 42. The [cavern shot recovery](M19-UI-EVIDENCE.md#section-42-cavern-shot-recovery)
then killed the ledge goblin and entered section 43. Keep its earned
quicksave (`aa6b02b9d2e5`) and the preceding patrol quicksave (`53cf17b76701`).
The [supplies recovery](M19-UI-EVIDENCE.md#section-45-supplies-after-reload)
then reached section 46 at full Health and Magicka. Its quicksave is
`b36bc5bcb8a8`.
The [stair recovery](M19-UI-EVIDENCE.md#section-55-stair-and-the-final-escort-gate)
passed a cold replay. The longer continuation stopped at the section 56
escort gate with Charactergen at 50. Keep `92d077264cfe` for that gate and
use the verified exterior save `a8d4805950d4` for the H3 shore clearance.
The bridge restart is the normal-difficulty
`milestone-g-escort-recovery-02/course/retained-saves/3-0021-Quicksave.omwsave`
(`60a167240c38`) in `build/evidence/b-01b1e0a2d8`.

**B1 and B2 passed through [Champion](ARENA-PLAYTHROUGH.md#champion).**
Normal difficulty, 21 of 21 paid bouts, 26 of 26 opponents
and 7 of 7 promotions. Fresh after `b181/Paid21` under
`build/evidence/b-01b1e0a2d8`. Keep `b177/Prepared` before
the booking and `b178/Entry21` for the silver-arrow regression.
Light raiment and disqualification remain separate.
E1 owns humanoid casting, attack timing and allied melee
retaliation. See `b122/Booked14`, `b178/Entry21` and the
[three-on-two match](ARENA-PLAYTHROUGH.md#silver-arrows).
F5 owns stalled movement at the grate (`b130/Quicksave`).

**B3 [trained branch](GRAY-PRINCE-PLAYTHROUGH.md#championship-after-training)
passed.** MS52 100, surrender, title, rank 8, heavy reward
and new door all persisted. Keep `b137/Blades` for D3 without
training, `b183/Yield` before the kill and `b185/Valor` after
payment.

**B4 [weekly match and reset](ARENA-PLAYTHROUGH.md#seven-day-reset)
passed.** Stage 100, paid boar, refused on day six, rebooked
on day seven. Pre-title win and loss, post-title Blue loss.
Keep `b187/Week` before rebooking and `b188/Outcome` before
leaving the gallery. Arena integration passed. The dormant Arena
helper 01e691 remains a separate review from 028278.
[B4 Fan](ARENA-PLAYTHROUGH.md#adoring-fan) passed
follow, cold follow, wait and resume. Quest locals
now trigger the same AI recheck as object locals.
Keep `b237/StillHere` for the Wait regression and
`b238/Stationary` for the next Fan branch.
[Two Trolls](ARENA-PLAYTHROUGH.md#two-trolls-contact)
exposed an unsupported mixed passive ability. The fix
passed 138 engine cases and restored melee both ways in
`b253`. In the later `b254` bout, a fresh iron claymore
and Flare killed the first Troll. The second killed the
player. Keep `b254/FreshClaymoreTrollPit` for the open
victory and payment check.

**B5 [shrine requirements](DAEDRIC-SHRINES.md#eligibility).**
All 15 primary rewards reached. Four were on earned
branches and eleven had diagnostic prerequisites,
travel or combat.
Azura and [Namira](DAEDRIC-SHRINES.md#namira),
including 100, 105 and 110. Keep `b189/Bedside` before
[Lucien](GRAY-PRINCE-PLAYTHROUGH.md#first-sleep-after-surrender),
`b192/Priest` before Shroud and `b196/Worn` with the ring.
[Physical reflection](DAEDRIC-SHRINES.md#reflect-damage)
passed. E3 owns spell reflection and lethal returns. D6 owns the alternate sacrifice
to Martin. [Sheogorath](DAEDRIC-SHRINES.md#altar-and-missing-speech)
passed through [Wabbajack](DAEDRIC-SHRINES.md#wabbajack).
Keep `b202/Signs` before the theft, `b205/Storm` before
the [drop](DAEDRIC-SHRINES.md#rain-over-border-watch)
and `b207/Staff` after 100. [Vaermina](DAEDRIC-SHRINES.md#vaermina)
`b208/Counter` before buying the Grand Soul Gem from Calindil,
`b211/Gem` after. [Ritual](DAEDRIC-SHRINES.md#shade-of-the-revenant)
passed with Minor Soul Trap from Fort Nikel. Keep
`b214/Offering` before casting, `b215/Black` after taking
the gem. [Offering](DAEDRIC-SHRINES.md#vaerminas-request)
and entry state persisted. Keep `b216/Shrine` before and
`b217/Tower` after stage 20. [Tower](DAEDRIC-SHRINES.md#to-arkveds-tower)
through `b220/Lost`. Keep `b218/Idle` for reflection.
[Jone Stone](DAEDRIC-SHRINES.md#jone-stone) passed
and timed invisibility now breaks on use. Keep
`b225/Veil` for the regression. Crossed the Lost Halls.
[Frost trap](DAEDRIC-SHRINES.md#frost-trap) fixed and
rechecked from `b229/Hall`. Damage persisted. [Orb](DAEDRIC-SHRINES.md#orb)
recovered. Keep `b231/Vault` before the six Daedra,
`b231/Sleeping` before picking up the orb, `b231/Orb`
at 30. [Skull](DAEDRIC-SHRINES.md#skull-of-corruption)
passed. Keep `b232/Return` before the exchange and
`b233/Earned` after 100. Staff use belongs to E3.

**B6 [below threshold](DAEDRIC-SHRINES.md#mora-eligibility).**
Four of 14, MQ08 100, no invitation through sleep and
fresh load. Both failure branches left the count at one.
[B review](DAEDRIC-SHRINES.md#b-review) and regression
gates recorded. Eight counted successes on the connected
`b328/VileMasqueDiagnostic` and `b333/VileUmbraKeptCold`
branches. [Threshold and invitation](DAEDRIC-SHRINES.md#mora-invitation-and-collection-kit)
passed on a diagnostic save. Eight without a count change
and thirteen with a diagnostic change did not summon Casta.
Fourteen summoned him after sleeping. Keep
`b339/MoraCastaInvitationDiagnostic` at 10 and
`b339/MoraSoulTrapGrantedDiagnostic` at 20 with the kit.
The first cast exposed unsupported `IsActor`.
935de98ed9 adds the query and passes two focused tests.
[First soul](DAEDRIC-SHRINES.md#moras-first-soul) passed
with the original cast, a player kill and effect finish
at normal difficulty on that branch. Keep
`b341/MoraFirstSoulCapturedDiagnostic` at 35.
[Three souls and the cold timer](DAEDRIC-SHRINES.md#moras-first-three-souls-and-cold-timer)
passed. Keep `b341/MoraThreeSoulsRested` and
`b342/MoraThreeSoulsCold`. [All ten souls and the reward](DAEDRIC-SHRINES.md#moras-tenth-soul-and-oghma-infinium)
passed on the diagnostic eligibility branch with normal
combat. Keep `b341/MoraTenSoulsDiagnostic` at 40 and
`b341/MoraOghmaRewardDiagnostic` at 100. The three book
paths and the decline passed. Keep `b344/MoraOghmaSteelCold`,
`b348/MoraOghmaSpiritCold` and `b349/MoraOghmaShadowCold`.
The earned fourteen-shrine branch remains open.
The
[earned level-six save](DAEDRIC-SHRINES.md#earned-level-six)
`b235/Six` went through four Armorer lessons. The
[weekly berserker](DAEDRIC-SHRINES.md#level-six-weekly-fight)
paid 290, and `b235/Bounty` has 301 gold.
[Brandy](DAEDRIC-SHRINES.md#sanguines-offering)
bought and cold-verified after fixing authored
secondary vendor stock. Keep `b240/Offering`.
`b239/TempleOffering` is the earned alternative
with two more major increases, one bottle and all
301 gold. [Sanguine refused level six](DAEDRIC-SHRINES.md#sanguines-eligibility).
Keep b242/Shrine before activation and b242/Ineligible
after dismissal. Earned level eight remains open. A
separate level-eight diagnostic reached stage 30 with
[Stark Reality](DAEDRIC-SHRINES.md#stark-reality) after
adding mixed spell delivery and scripted inventory
visibility. Keep b244/BeforeCast and b247/Disrobed.
Cold b249/HiddenCold passed after the save validator
accepted mixed spells. The [hall-side cast and escape](DAEDRIC-SHRINES.md#sanguine-escape-and-recovery)
passed through 100, the Rose and all gear. Keep
b250/HallAim, b250/Recovered and b251/RecoveredCold.
Earned threshold, arrest and 105 remain open.
[Earned level seven](DAEDRIC-SHRINES.md#earned-level-seven)
passed after Fort Nikel loot, training and skill books. Keep
`b245/Seven` and fresh `b252/SevenCold`. Nine more major
advances to level eight. The repeat Berserker paid
290 in `b254/TrainingPurse`. Keep `b254/FreshClaymore`
and `b254/MarketBeforeHammers` with 291 gold and Wabbajack
retained. Native Misc vendors now expose the shared Repair
Hammer category. The `repair-hammer-stock-01` gate passed
44 cases, binary 233209422854. [Purchased six](DAEDRIC-SHRINES.md#armorer-practice-and-funding)
from Rohssan. Keep `b256/HammersCold` with 183 gold and
six tools. Separate `b254/Armorer36` read a public guild book
and now needs eight major advances to level eight.
[Malacath's diagnostic branch](DAEDRIC-SHRINES.md#troll-fat-and-drads-lead)
accepted the Troll Fat and played all five non-Orc lines.
[Both pens and Volendrung](DAEDRIC-SHRINES.md#bleak-mine-rescue-and-volendrung)
passed. All six alive at 50, stage 100 and the reward
persisted in `b262/VolendrungCold`.
[Lady Drad's lead](DAEDRIC-SHRINES.md#lady-drads-lead)
passed at 34 and retained the mine's level-10 lock after
fresh and in-game loads. Keep `b264/DradRefused` at 31,
`b264/LadyDradLead` at 34 and `b261/FirstOgrePen` for
the open failure branch. An attack after 50 ended in
the player's death. Orc and earned eligibility remain open.
[Nocturnal](DAEDRIC-SHRINES.md#overheard-clue-and-cave-entry)
diagnostic passed the eavesdrop and entered Tidewater Cave.
Keep `b246/HeardTidewater` and `b246/TidewaterCave`.
[Eye recovered](DAEDRIC-SHRINES.md#recovering-the-eye)
at stage 60 and taken out of the cave. Keep `b246/EyeAir`
and `b246/EyeOutside`. [Returned the Eye](DAEDRIC-SHRINES.md#returning-the-eye);
stage 100, Skeleton Key and Security 45 survived fresh
`b257/SkeletonKeyCold`. Earned eligibility remains open.
On a separate branch, [Meridia's offering](DAEDRIC-SHRINES.md#bonemeal-and-first-request)
passed through stage 20. Keep `b258/MeridiaRequest`.
[Lower galleries](DAEDRIC-SHRINES.md#lower-galleries).
One of five Necromancer deaths counted. Keep
`b258/FirstNecromancerRested` for the other four and
`b258/MeridiaTrollFat` for the approach under Jone's Shadow.
The placed Troll Fat was recovered and seen at load.
The staff wielder stopped the normal-difficulty retreat.
All five deaths, the ring at 100 and a fresh load passed on the
[diagnostic branch](DAEDRIC-SHRINES.md#ring-of-khajiiti).
Keep `b323/MeridiaWesternHealed` before the east galleries and
`b329/MeridiaRingCold` after the turn-in. Continuous cave travel and
normal-difficulty continuation remain open.

[ResetHealth](DAEDRIC-SHRINES.md#resethealth) passed 108
engine tests. [Arena disqualification](ARENA-PLAYTHROUGH.md#disqualification-and-re-entry)
verified the opponent reset, no purse and a fresh rebooking.
Keep `b259/OwynDisqualified` and `b260/RematchAfterDisqualification`.
Molag Bal's use of the command remains open.

[Mephala's witness query](DAEDRIC-SHRINES.md#getcrimeknown)
now uses saved observed crimes, including the victims of
assault and murder. Nine contract and 49 engine checks
passed. [Midnight offering](DAEDRIC-SHRINES.md#nightshade-and-the-midnight-offering)
verified the daylight refusal, reagent consumption and
stage 20 marker reveal. Keep `b262/MephalaDaylight` and
`b262/MephalaRequest`. [Witnessed assault](DAEDRIC-SHRINES.md#witnessed-assault)
reached 90 after Ulrika saw Hrol attacked.
[Failed return](DAEDRIC-SHRINES.md#failed-return)
retained the witnessed incident and stage 105 across fresh
loads. Keep `b262/BeforeWitness` for unobserved framing.
[Framing evidence](DAEDRIC-SHRINES.md#framing-evidence-pickup)
verified both locks and dagger stage 40. Native clothing
script transfer restored ring stage 50 on pickup.
Keep `b270/CleanEvidence` at 50 before Beirir's 4 a.m.
visit and `b270/CleanNextNight` outside. Both pieces
were acquired with no recorded crime. [Timed weapon effects](DAEDRIC-SHRINES.md#timed-strike-effects)
restored Volendrung contact. Passes 22 component and 81
engine cases. [Nivan's defeat and ring](DAEDRIC-SHRINES.md#nivans-defeat-and-the-planted-ring)
passed stages 60 and 65, including named OnAdd and exact
item removal through the corpse inventory. Keep
`b277/VolendrungFirstHit` and `b278/NivanFramedCold`.
[Hrol and the Ebony Blade](DAEDRIC-SHRINES.md#hrol-the-feud-and-the-ebony-blade)
passed the fight, both framings, Ulrika's report, reward
and fresh load. Keep `b279/FeudReported` before returning
and `b282/MephalaEbonyBladeCold` at 100. Two residents hit
a route failure after the report. Full feud aftermath,
earned eligibility and stages 110 and 115 remain open.
[Peryite](DAEDRIC-SHRINES.md#souls-return-portal-and-spell-breaker)
passed all five soul interactions, the native return portal,
the worshippers waking and the reward. Keep
`b299/PeryiteAllSouls` before the exit and
`b301/PeryiteSpellBreakerCold` after stage 100.
Diagnostic movement bypassed blocked overland and plane
approaches. Keep `b272/PeryiteRouteBlocked` and
`b273/PeryitePlaneCold` for continuous travel follow-up.
[Molag Bal's offering](DAEDRIC-SHRINES.md#offering-gates-and-the-cursed-mace)
passed both refusals, declined an offering and reached 20
on the diagnostic branch. Keep `b275/MolagOfferingDeclined`
with the pelt and `b276/MolagRequestCold` with the mace.
After the encumbrance check, dropped Volendrung at the
altar. [Torbal and the grave approach](DAEDRIC-SHRINES.md#brindle-home-and-venas-grave)
advanced to 40 via normal travel and dialogue. Melus's
house pathgrid blocked his 10 a.m. trip. A bounded
load-door approach fix passed 65 engine cases. The
`b284` replay crossed the door from his unloaded house
and reached the grave on foot. [The unarmed challenge](DAEDRIC-SHRINES.md#grave-challenge-and-refusal-without-the-mace)
restored the player and passed 105, including a fresh
load in `b287/MolagMaceRefusedCold`. [The Mace of Molag Bal](DAEDRIC-SHRINES.md#cursed-mace-pickup-and-the-artifact)
passed through native pickup, named OnEquip, restoration,
reward and cold stage 100 in `b292/MolagMaceRewardCold`.
`b293/MolagFortifiedRestored` passed the armed stage 60
with the original armor after the death-admission fix.
Keep `b284/MolagGraveMeeting` before dropping the mace.
The lethal restoration and Melus's death branch remain open.
[Hircine's request](DAEDRIC-SHRINES.md#bear-pelt-and-shrine-request)
passed after a purchased pelt, level-15 refusal and level-17
decline. Keep `b296/HircineRequest` at stage 20 before
the hunt. The shrine arrival and level 17 used the console
after both overland attempts encountered the guardian.
[The Harcane approach](DAEDRIC-SHRINES.md#mounting-and-the-exterior-boundary)
reached and mounted the unicorn on foot with the weapon
sheathed. Exterior cell crossing and fresh load retain
the mounted state after the attachment fix. Keep
`b306/HircineMountedBoundaryFallback` for the pursuit.
[Horn and Saviour's Hide](DAEDRIC-SHRINES.md#horn-and-saviours-hide)
passed diagnostic hunt, original turn-in and cold stage 100.
The Ebony Blade delivers Absorb Health and Silence in one
hit. Keep `b337/HircineHornObtainedDiagnostic` before turn-in
and `b340/HircineHideCold` after reload.
[Boethia](DAEDRIC-SHRINES.md#cage-and-right-gate) passed
the purchased offering, diagnostic level gate, portal,
cage opening and first challenge. Keep
`b307/BoethiaTournamentEntrance` for the original greeting
and `b310/BoethiaRightPath7` before the first challenge.
[Round one](DAEDRIC-SHRINES.md#first-champion) is won and
persisted. A save while standing on dropped loot now succeeds.
[Round two](DAEDRIC-SHRINES.md#second-champion) passed on the
lower-difficulty diagnostic branch.
Keep `b324/BoethiaSecondChampionRested` for the third gate.
[Tournament return and Goldbrand](DAEDRIC-SHRINES.md#tournament-return-and-goldbrand)
passed through stage 100 and fresh load on the diagnostic
branch. Eight player kills and the Orc's death in lava
advanced the nine rounds. Keep
`b327/BoethiaReturnedFromTournament` before turn-in and
`b335/BoethiaGoldbrandCold` after reload. Earned
eligibility and a continuous normal-difficulty tournament
remain open.
[Clavicus Vile](DAEDRIC-SHRINES.md#offering-and-barbas-warning)
passed both eligibility responses and Barbas's warning.
Keep `b309/VileBarbasWarning` at stage 30. The
[Vindasel trap](DAEDRIC-SHRINES.md#vindasel-galleries) exposed a
short creature placement failure and now permits recovery and
saving. [Umbra and both bargains](DAEDRIC-SHRINES.md#umbra-and-both-bargains)
passed stage 47 with Umbra alive and stage 50 after the fight.
Keep `b325/VileUmbraStage45` before choosing and
`b328/VileBeforeArtifactChoice` before the trade.
Fresh `b332/VileMasqueCold` at 100 and
`b333/VileUmbraKeptCold` at 105 retained their outcomes.
Earned eligibility and the peaceful return remain open.

**B engine and tooling regression gate.** All 2,653 engine cases
passed with a matched inventory in
`milestone-b-integration-01/verification.json`. The first Python
run found 21 errors in stale schema pins and a save confirmation
mock. 16a1eab817 corrected those fixtures. The rerun found a
stale assertion for the next unsupported schema. 69893afe1a
kept the future-schema rejection at 139 while verifying 138.
All 1,217 Python cases passed in
`milestone-b-python-03/verification.json`. The engine code
was the same across these checks. The subsequent Spirit
change passed three focused engine cases and an original
book replay with cold persistence.

**B review.** The standard Arena card, trained Gray Prince
branch, betting and recurring match have normal-difficulty
evidence. Every shrine now has a primary reward save.
Keep the untrained championship, earned higher-level
prerequisites, alternate offerings and consequential
branches tracked in the inventory. Six shrines need replay
on the connected eight-count save to verify earned Mora
eligibility. No further engine defect blocked the primary
shrine routes tested here.

**C1 [Mehrunes' Razor](MEHRUNES-RAZOR.md#sundercliff-watch)**
passed isolated Watch entry and discovery through stage 15.
`c082/RazorWatchCold` retains the entrance state.
[C2 steward's door](MEHRUNES-RAZOR.md#stewards-door) passed.
`c088/RazorStewardCold` keeps stage 17, the same diary
and the open door. [C2 Village entry](MEHRUNES-RAZOR.md#village-entry)
passed at reduced difficulty and reloaded at normal in
`c092/RazorVillageCold`. [C2 Morag Tong release](MEHRUNES-RAZOR.md#morag-tong-release)
passed at normal difficulty. `c093/RazorMoragCold` keeps the
open cage and the assassin's route into the Commune.
[C2 commander and first Bezoar](MEHRUNES-RAZOR.md#commander-and-first-bezoar)
passed at normal difficulty. The assassin killed the commander
and the player collected one Bezoar. Stage 40, the kill and
the item survived in `c096/RazorCommanderBezoarCold`.
2b862e3854 unblocked the [post-kill package selection](MEHRUNES-RAZOR.md#assassin-after-the-kill)
on fresh c101. Its route to the Waterfront remains open.
[The first Bezoar marker flag](MEHRUNES-RAZOR.md#bezoar-quest-marker-flag)
now sets and persists after normal pickup.
[The Forgemaster's Bezoar](MEHRUNES-RAZOR.md#forgemaster-and-second-bezoar)
advanced the quest to 50 at normal difficulty after a
reduced-difficulty Mines traversal. Both items survived in
`c110/RazorTwoBezoarsCold`. [C2 Bezoar gate](MEHRUNES-RAZOR.md#opening-the-bezoar-gate)
passed at reduced difficulty with diagnostic healing supplies.
Both items were consumed by the original pedestals and
stage 60 and the disabled barriers survived normal reload
in `c122/RazorExcavatedRuinCold`.
[C2 Varsa Baalim](MEHRUNES-RAZOR.md#varsa-baalim-and-the-nefarivigum)
passed the original city crossing and Nefarivigum entrance
at normal difficulty. [C2 Drothan and his journal](MEHRUNES-RAZOR.md#drothan-and-the-field-journal)
passed at normal difficulty. `c127/RazorBeforeChampionChoice`
holds stage 90 and Drothan's looted key. [C2 Champion's heart](MEHRUNES-RAZOR.md#the-champions-heart)
passed normal ingredient use, poison death, gate and stage
100 on the updated runtime. Keep `c131/RazorRecovered`
and `c131/RazorOutsideSundercliff` after the original exit.
[C3 cold poison and award](MEHRUNES-RAZOR.md#forgotten-tunnels-and-the-combined-award)
matched with all 11 official files. [C2 force gate](MEHRUNES-RAZOR.md#forcing-the-gate)
passed with two diagnostic Strength potions and normal
inputs. [C2 weapon use](MEHRUNES-RAZOR.md#using-the-razor)
passed one charged hit, original script dispatch, armor
loss and cold load. Low-Strength combat completion, rare
banishing, full normal dungeon and Waterfront travel remain.

**C1 [Battlehorn Castle](BATTLEHORN-CASTLE.md#siege-approach)**
reached stage 18 at normal difficulty in isolation.
`c080/BattlehornSiegeCold` keeps the opening journal
and Hjalti's kill. [C2 portcullis](BATTLEHORN-CASTLE.md#opening-the-portcullis)
passed after e580df2192. `c089/BattlehornGateCold25`
retains the NPC activation and open gate.
[C2 ownership](BATTLEHORN-CASTLE.md#castle-ownership) passed.
`c091/BattlehornGreatHallCold` retains stage 90, four kills,
the will and faction rank. [C2 furnishing quote](BATTLEHORN-CASTLE.md#furnishing-quote)
from `c091/BattlehornMerchantInn` shows the stock and the
662-gold gap. [C2 bedroom furnishings](BATTLEHORN-CASTLE.md#bedroom-furnishings)
passed with diagnostic funding and normal barter. The receipt,
2344-gold debit, counter and 123 furnishing flags survived in
`c097/BattlehornBedroomCold`.
[C3 combined bedroom](BATTLEHORN-CASTLE.md#combined-bedroom-purchase)
matched with all 11 official files and a fresh reload.
[C2 all nine furnishings](BATTLEHORN-CASTLE.md#all-nine-furnishings)
passed with diagnostic funds and normal barter. The knight
delivered the forge offer, and stage 100, nine receipts and
803 furnishing flags survived in `c106/BattlehornAllFurnishingsCold`.
[C2 hidden Grotto entry](BATTLEHORN-CASTLE.md#hidden-grotto)
passed at normal difficulty. The switches and Grotto cell
survived in `c111/BattlehornGrottoEntryCold`.
[C2 forge Armorer bonus](BATTLEHORN-CASTLE.md#forge-armorer-bonus)
passed in `c114/BattlehornForgeSkillCold`. The temporary
bonus was reversible by walking away and by direct fast
travel to another cell. [C2 Niels repair](BATTLEHORN-CASTLE.md#blacksmith-repair)
passed for five items at the displayed price. Keep
`c119/BattlehornNielsRepairedCold`. [C2 Lord Kain](BATTLEHORN-CASTLE.md#lord-kain-and-arielle-jurard)
passed the third pillar, normal kill and cold sword and
shield. Keep `c143/BattlehornKainSpoilsCold` before Arielle
Jurard. Arielle's lethal staff, the hidden chest, other
staff and trophies remain open.

**C1 [Horse Armor](HORSE-ARMOR.md#stable-offer)** passed
from `b234/Rested`. Keep `c002/Advice` at 30 for C2.
No eligible last ride despite owning Prior Maborel’s horse.
[Free horse](HORSE-ARMOR.md#free-horse) at 41 passed.
[Paid replacement](HORSE-ARMOR.md#paid-replacement)
passed. Keep `c004/Door` before the purchase.
[First fitting](HORSE-ARMOR.md#prior-maborels-horse)
at 40 passed. Keep `c007/Door` before choosing.
[C3](HORSE-ARMOR.md#adding-the-full-set) matched 41
through mounted reload after c900acefb7 fixed result
migration. Keep `c010/Bundle` for all-plugin comparisons.
[C4 review](HORSE-ARMOR.md#review). [Thieves Den reset](ARENA-PLAYTHROUGH.md#thieves-den-reset)
matched after the last standard fight.

**C1 [Orrery](ORRERY.md#bothiels-note)** passed. Keep
`c014/Plaza` before travelling. [C2 first two
parts](ORRERY.md#brotch-camp) persisted after eac2eca361.
Keep `c018/Ridge` for the regression. [Camp Ales](ORRERY.md#camp-ales)
stage 20 and three flags persisted. [Varus](ORRERY.md#varus-camp) passed
after 971aab1c34. Keep `c023/Bend` for MS94.
[Bodean](ORRERY.md#bodean-camp) passed. All five parts at
stage 30. [Repair](ORRERY.md#repair-and-activation) and activation
passed through 110. [Power swap](ORRERY.md#changing-powers) passed
after reload. [C3 and C4](ORRERY.md#review) passed, 6/6 stages,
combined reward and repaired doors matched. Keep `c031/TurnIn`.
[Furnishing purchases](MERCHANT-UPGRADES.md)
now have stock and receipt support in e9121c0bfb and
981bed2fdf.

**C1 [Frostcrag](FROSTCRAG.md#inheritance)** passed.
[Ownership](FROSTCRAG.md#taking-possession) persisted
through 40. Exit and [Take](FROSTCRAG.md#taking-the-book) opened the wall,
including a cold timer after 783a8e25b4. Three harvests
persisted, repeat empty. [Bedroom and lab](FROSTCRAG.md#merchant-purchases)
persisted, 2/5. [Lab](FROSTCRAG.md#using-the-lab) bonus correctly
reversible through a cold save. [Enchanting](FROSTCRAG.md#magetallow-candles)
opened across reload. [C3 shop](FROSTCRAG.md#combined-shop) matched.
[Spellmaking](FROSTCRAG.md#spellmaking-instead) also reopened.
[C2 full tower](FROSTCRAG.md#all-purchases-the-familiar-and-the-ring)
passed all five upgrades, both candles, the Pentamagic Loop
and a Frost familiar with diagnostic gold and salts.
Keep `c148/FrostcragFamiliarFollowingCold` and
`c148/FrostcragPentamagicLoopOwned`.
[C4 review](FROSTCRAG.md#review) retains the untested
familiar variants, resource acquisition and room contents.

**C1–C4 [Spell Tomes](SPELL-TOMES.md#review).**
Natural conjurer loot, learning and rereading across
cold loads passed in both configurations. Two of
286 books. Keep `c047/Found` and `c056/Found`.
Second natural copies and dungeon loot unverified.
F5 owns the island route and wait-end overlap.

**C1 [Thieves Den](THIEVES-DEN.md#finding-the-cove)**
through 11 and the unlocked entrance. [C3 marker](THIEVES-DEN.md#combined-marker)
matched. Keep `c058/Coast` and `c060/Coast`.
[C2 captain](THIEVES-DEN.md#pirate-captain) at 15.
e1d5ca9e17 restored melee for 15 skeleton definitions.
[C2 clearance](THIEVES-DEN.md#claiming-dunbarrow)
passed. 7/7 kills, 18 persisted, 7/7 bodies disabled
on exit. Keep `c061/First` before the captain,
`c067/Watch` before the pair and `c070/Seven`
before leaving. [First hires](THIEVES-DEN.md#first-hires)
through 30, two hires and Zedrick persisted in
`c076/Retained`. Keep `c073/Ship` before buying and
`c073/Crew` after the fence and fletcher.
[C2 fletcher](THIEVES-DEN.md#fletcher-service) passed a
normal purchase and cold load in `c124/ThievesDenFletcherBowCold`.
Melliwin's sideways pose persisted and is tracked for G.
[C2 full crew](THIEVES-DEN.md#full-crew-and-completion)
passed stage 100 after four further purchases with
diagnostic funds. All six upgrade parents and three pirates
survived in `c128/ThievesDenStage100FullCrewCold`.
[C2 plunder](THIEVES-DEN.md#repeatable-plunder) passed
the first 100-gold payment, eighth-day reset and a second
order in a fresh process. `c130/ThievesDenSecondRaidDispatched`
preserves the restart. Crew travel, fence and other services
remain open.

**C1 and C2 [Deepscorn](DEEPSCORN.md#journal)** through 40.
[C3 shop](DEEPSCORN.md#combined-shop) matched.
[C2 minion](DEEPSCORN.md#dark-minion) through a successful
order and cold loot. Keep `c069/Order` and `c069/Loot`.
[Cattle Cell](DEEPSCORN.md#cattle-cell) through the
non-vampire refusal. [C2 full furnishings](DEEPSCORN.md#full-furnishings-and-stage-50)
passed all eight purchases and stage 50 with diagnostic
funding. [C2 hatch, armoire and shrine](DEEPSCORN.md#surface-hatch-armoire-and-shrine-to-sithis)
passed the surface hatch, raiment and original tier-2
blessing across a restart. Keep `c142/DeepscornShrinePowered`
for the previously deferred Cast and
`c147/DeepscornBlessingActiveCold` for the corrected effects.
The initial underwater route and ordinary selection of two
crypt doors remain open. Keep `c074/Bars` for the
non-vampire Cattle Cell. [C2 feeding and purification](DEEPSCORN.md#vampire-feeding-and-the-pool-of-purification)
passed transformation after diagnostic infection, original
feeding and cold cure with diagnostic travel to get around
a persistent movement lock. F5 owns that lock. Keep
`c145/DeepscornVampireReady` before and
`c145/DeepscornFedVampire` after feeding.

**[Milestone C review](SMALLER-ADDONS-REVIEW.md).** All
eight isolated and combined courses have evidence. Keep
`c154/ThievesDenSecondRaidDispatchedCombined` and
`c152/FrostcragPentamagicLoopOwnedCold`. The largest open
issue is the persistent post-feed movement lock. The next
bounded assignment is D1, one Ayleid statue acquisition and
ordinary sale to exercise The Collector's player-seller OnSell.

**Add-on regression review.** At 03e468fdbd,
`addons-integration-01` relinked ede292fca9bd.
3,589 components, 2,649 engine with official data and
1,234 ESM4 ASan/UBSan passed. The overall gate failed
on Python. Seven recipe errors and one round-trip
mismatch after schema 137. 0b1373d254 updated the
three migration recipes and empty item-value maps.
13 focused cases passed (`receipt-admission-01.log`),
then all 1,214 Python tests (`addons-python-02`).
Both runs keep verification.json under the evidence
root above. No engine change between runs.

**C final integration passed.** At `841737a469`, runtime
`7025ec46e8c2`, 3,592 component, 2,667 engine, 1,235
ESM4 ASan/UBSan and 1,217 Python tests passed. See
[gate provenance](SMALLER-ADDONS-REVIEW.md#final-integration-gate).

**D1 [The Collector](COLLECTOR.md#first-sale).** The first
ordinary sale reached stage 5 for 109 gold on a diagnostic
acquisition branch. The same stock item offered buyback until
the menus closed, then the original script retired it. Cold
`d006/CollectorFirstSaleCold` has 110 gold and one sale.
The fix passed all 99 focused tests. Keep
`d002/CollectorBeforeSale` for the former missing offer and
`d004/CollectorFanacasLastCorridor` for the earned dungeon
branch. Natural pickup, repurchase and the remaining statue
course stay open. The next independent assignment is D2,
purchase the Waterfront house and verify access and storage.

**D2 [Waterfront house purchase](WATERFRONT-HOUSE.md#replayed-purchase).**
The original reply charged 2,000, granted one key and moved the house
to the player. The renamed door opened in ordinary play. The cold
interior retained stage 20 and Houses Owned one. Keep
`d007/WaterfrontBeforePurchaseDiagnostic` for the exact-funded replay
and `d010/WaterfrontInsideCold` for entry and ownership.
The new display-name override passed 232 component, 100 engine and
1,218 Python tests. The next D2 boundary is the original storage
receipt, enabled chest and an item retained across leaving and loading.

**D1 [earned Culotte pickup](COLLECTOR.md#earned-culotte-statue).**
The normal road, original pressure plate, bridge collapse and first
statue pickup passed. Cold `d011/CollectorCulotteStatueCold` retains
one statue, one found count, stage 0 and the same item script owner.
Keep `d005/CollectorCulotteBeforeTake` for the original zombie trigger.
The original staircase and stone door returned the player to the world.
The connected ordinary sale to Nilawen paid 109 gold and retired the
same statue script owner. Keep `d011/CollectorCulotteEscaped` before
sale and `d014/CollectorCulotteSoldCold` with stage 5, one sale and 110
gold. The remaining nine statues and later quest branches stay open.

**D2 [Waterfront storage](WATERFRONT-HOUSE.md#storage-and-return).**
Sergius sold the original receipt for 667 gold on a separately funded
branch. The enabled chest retained the Iron Dagger after an ordinary
exit and return and again in `d012/WaterfrontStorageCold`. The four
remaining furnishing packages and stage 30 are still open. The full
gate passed 3,592 component and 2,669 engine tests with official data.

**D3 [Accidents Happen without the bonus](DARK-BROTHERHOOD-PLAYTHROUGH.md#accidents-happen-without-the-bonus).**
Normal-difficulty direct kill from the separate pre-choice save reached
stage 30, then Vicente paid 50 gold and awarded Slayer without
Sufferthorn or the broadsheet. `d015/BaenlinRegularRewardCold` retained
stage 100, Gromm alive, the player kill, infamy and the next contract
prompt. This closes one consequential faction alternative. The Gray
Prince's resisting branch and other guild alternatives remain open.
Next is D4. Cast the earned Manipulate Weather power outdoors from
`ShiveringIslesPrinceOfMadness504`, then check the weather, buff and
state across reload and realm departure.

**D4 [Manipulate Weather](SHIVERING-ISLES-PLAYTHROUGH.md#manipulate-weather-after-the-succession).**
The earned normal-difficulty cast from `d016/IslesWeatherOutsideBefore`
changed SE Fog to SE Rain and granted Healing Rain. A fresh process
retained the buff and controller in `d019/IslesWeatherActiveCold`.
Expiry removed both while keeping one daily use. Keep
`d019/IslesWeatherRefusedCold` for the same-day refusal and
`d021/IslesWeatherDeparted` for cleanup through the Strange Door.
The 66 focused engine cases and eight coverage checks passed. Keep the
`d016` baseline and `d017` weather-without-buff replay for comparison.
The installed records establish the script and spells. The original
executable stopped at Steam error P:0000065432.

**D5 [Knights penitent entry](KNIGHTS-OF-THE-NINE-PLAYTHROUGH.md#penitent-reply-with-fame-and-infamy).**
The earned Bravil save carried 7 Fame and 16 Infamy. After the fame
greeting, the humble answer selected the penitent reply and opened
Pilgrimage. `d023/KnightsPenitentAcceptedCold` keeps stage 10 and one
map. Keep `d022/KnightsBeforePenitentChoice` at stage 5. The
[F1 replay](KNIGHTS-OF-THE-NINE-PLAYTHROUGH.md#the-prophets-daytime-sermon-and-evening-schedule)
covers the Prophet’s deferred `IsTalking` preaching query.
Relic restrictions, companion outcomes and other alternatives remain open.

**D6 [Vicente’s Dark Gift](DARK-BROTHERHOOD-PLAYTHROUGH.md#accepting-the-dark-gift).**
The earned stage-10 refusal save accepted the repeat offer at normal
difficulty. Keep `d024/DarkGiftAccepted` at stage 20.
One hour in Sanctuary bed 04BBD5 and completion of the level-up menu
advanced to stage 100 with Porphyric Hemophilia.
`d025/DarkGiftFirstSleepCold` retains the disease and all three stages.
[E7](DARK-BROTHERHOOD-PLAYTHROUGH.md#becoming-a-vampire) covers
incubation and transformation. Martin’s alternate artifact sacrifice
and other guild alternatives remain open.

**D7 [Shivering Isles coverage review](SHIVERING-ISLES-PLAYTHROUGH.md#milestone-d-coverage-review).**
Both archived cold endings retain `SE11a` with its own stage-100
journal entry and `SE04Shell` stopped at stage 210. The editable
inventory now has 19 outcomes among 35 playable Isles quests.
Sixteen still lack an outcome, including Fellmoor sabotage and
Hirrus. The Isles review keeps 27 helper exclusions and links to
the remaining alternatives.

**Milestone D integration passed at `800959ebd6`.** The fresh gate
ran 3,592 component, 2,670 engine with installed official
data, 1,235 ESM4 component ASan/UBSan and 1,218 Python tests.
The sanitizer run disabled leak checks. See
`build/evidence/b-01b1e0a2d8/milestone-d-integration-01/verification.json`
for the tested checkout and exact inventories. D1 through D7 cover
their recorded boundaries. The remaining M21–M25 routes are open.

**E1 [Arena bout 14](ARENA-PLAYTHROUGH.md#bout-14-blade-and-block-review).**
Normal difficulty from `b122/Booked14`. Ordinary input produced a
blocked power hit, recovery on both actors, blade and armor wear,
and a win with 118.98 Health. Owyn paid 250, and all three saves
matched the live state. Keep `e001/Arena14BeforeGate` for E2.
Humanoid aimed casting and allied melee retaliation remain open.

**E2 [Arena difficulty](ARENA-PLAYTHROUGH.md#difficulty-comparison).**
The same pre-gate save at −20 took 1.74 Health damage on the
matching blocked power hit against 3.47 at normal. Bendu won
with 135.26 instead of 118.98 Health and received the same 250
gold. The victory and payment matched live state in the fresh
process. Enemy level ranges remain a separate gap.

**E3 [Sanguine Rose](DAEDRIC-SHRINES.md#firing-the-sanguine-rose).**
The original awarded staff now spends 300 charge on release and
its authored script summons one Frost Atronach. `e005` retained
the same actor, target and timer on cold load. `e006` observed the
21-second dismissal and saved the cleared quest flag and 2,700
charge. The 72 focused engine cases passed. Recast, reflection,
absorption and other list rolls remain open.

**E4 [crafted Restore Health](ARENA-PLAYTHROUGH.md#crafted-restoration-after-bout-12).**
Bendu bought the mortar and both ingredients, brewed one dose and
used it after winning Arena bout 12 on the separate branch.
Health rose from 134.08 to 139.08. `e008/AlchemyDoseCold` retains
the gain, the ingredient debits and Alchemy 6. The mortar stayed
and the dose was spent.

**E5 [first level-up](DARK-BROTHERHOOD-PLAYTHROUGH.md#level-two-during-the-first-sleep).**
The original D6 sleep reached level 2 and applied +5 each to
Willpower, Speed and Endurance. Health rose from 110 to 126.
The major-skill counter went from 17 to 7, and the level,
attributes, Health and counters matched after the full restart.

**E6 [Star of the West](ARENA-PLAYTHROUGH.md#star-of-the-west).**
The Imperial racial power removed 100 Fatigue from the Yellow
Team Warrior and left Bendu's full Fatigue and Magicka intact.
`e010/ImperialStarRefusedCold` retained one use, and the
same-day recast was refused after a full restart.

**E7 [natural vampirism](DARK-BROTHERHOOD-PLAYTHROUGH.md#becoming-a-vampire).**
The third calendar change interrupted normal sleep with the dream
and replaced the Dark Gift disease with first-stage vampirism.
`e012/VampireAwakenedCold` retained Vampirism 25, the accompanying
bonuses, Hunter's Sight and vampire faction rank 0.

## Milestone E review

The installed official load order contains all 21 skills and 145 effect
definitions. The inventory records 1,401 weapons across six weapon types,
1,112 armor records (564 heavy and 548 light), 636 clothing records and 134 ammunition records.
These are winning record counts and include internal and leveled variants.
The record keys, plugin hashes, type counts and reviewed save hashes are in
`milestone-e-inventory.json` under `build/evidence/b-01b1e0a2d8`.

| Area | Evidence and remaining coverage |
| --- | --- |
| Skills and progression | [M12](M12-PLAYER-MECHANICS.md#formula-and-data-verification) maps all 21 skills and verifies starting values, movement and save state. E4 advances Alchemy through a brewed dose and E5 checks a full level-up. Training and attribute caps remain open. |
| Perks | [M15 S4](M15-S4-DELIVERY-AUDIT.md) inventories the 29 mastery behaviors, including the two Acrobatics rows, and links focused and runtime evidence by behavior. Upper-rank timing, listening and the remaining combat acceptance still have open requirements there. |
| Magic effects | The [Milestone A audit](MILESTONE-A-GAPS.md) retains 150 used effect codes and 96 effect rows with unknown runtime evidence at that revision. D4, E3, E6 and E7 add ordinary-input evidence for the weather power, one scripted staff, an Imperial racial power and first-stage vampirism. E3 leaves other staffs, reflection, absorption and additional summon rolls open. |
| Equipment | [M13](M13-ITEMS-INVENTORY-ECONOMY.md) covers equipment and instance state. E1 verifies two-handed blade, heavy armor and wear. E3 covers a staff and charge, and E4 retains the mortar after use. Earlier [bow and ammunition](DARK-BROTHERHOOD-PLAYTHROUGH.md#shadowhunt-and-the-rose-of-sithis) and S4 shield evidence keep their recorded scope. Light raiment and unsupported delivery profiles remain open. |

| Build | Early play | Middle play | Late course |
| --- | --- | --- | --- |
| Warrior | [Arena entry and first bout](ARENA-PLAYTHROUGH.md#first-bout), normal, level 2 | [Bout 14](ARENA-PLAYTHROUGH.md#bout-14-blade-and-block-review), normal, level 4 | [Champion](ARENA-PLAYTHROUGH.md#champion), normal at level 4. [Sanguine Rose](DAEDRIC-SHRINES.md#firing-the-sanguine-rose) read back at level 8 on an isolated branch. A higher-level encounter comparison remains open. |
| Mage | [Mage class review and Bruma spell](MAGES-GUILD-PLAYTHROUGH.md#learning-minor-latch-crack), difficulty −100 | [University staff and field work](MAGES-GUILD-PLAYTHROUGH.md#university-admission-and-a-mages-staff), difficulty −100 | [Confront the King](MAGES-GUILD-PLAYTHROUGH.md#confront-the-king), difficulty −100. Normal-difficulty Mage coverage across the course remains open. |
| Thief | [Thief class review and the first diary theft](THIEVES-GUILD-PLAYTHROUGH.md#finding-the-thieves-guild-and-may-the-best-thief-win), difficulty −100 | [Blind Eye and detection](THIEVES-GUILD-PLAYTHROUGH.md#turning-a-blind-eye-and-the-monks-detection), difficulty −100 | [Ultimate Heist and guildmaster handoff](THIEVES-GUILD-PLAYTHROUGH.md#the-guildmaster-handoff), difficulty −100. Normal-difficulty Thief coverage across the course remains open. |

Early, middle and late describe positions in the documented courses. The
Mage and Thief rows use prior playthrough evidence. The replay directories
for their final saves were empty during this review.

The broad gate at `6eb3de643d` (source fingerprint `06bac44fe49f`)
passed 3,592 component, 2,671 engine with the installed official data,
1,235 ESM4 component tests under ASan/UBSan, and 1,218 Python tests.
The inventories matched the executed cases. The sanitizer run had
leak checks disabled. The integration runtime hash is `e70e37ad6372`.
See `milestone-e-integration-01/verification.json` under the same
evidence root. The representative cases E1 through E7 passed within
their recorded scope. The build and progression gaps above remain open.

**F1 [Prophet’s sermon and schedule](KNIGHTS-OF-THE-NINE-PLAYTHROUGH.md#the-prophets-daytime-sermon-and-evening-schedule).**
The fixed runtime spoke the authored sermon on the earned Knights
save. The 21:00 switch to sleep package 002DE2 occurred with the
player present and away. `f004/ProphetAfterChapelReturn` and
`f005/ProphetActiveNightCold` preserve the sleep package after a
restart. Bed selection and next morning's sermon remain open.

**F2 [Gilded Carafe theft](M15-COMBAT-STEALTH-CRIME.md#f2-gilded-carafe-theft).**
The same owned potion produced an 11-gold bounty in Claudette's
presence and zero bounty when she was away after midnight. The
repaired incident retained the owner, source and victim through
restart. The Market guard opened his crime greeting. Pickpocketing
and cases with a witness other than an absent owner remain open.

**F3 [Imperial Watch fine](M15-COMBAT-STEALTH-CRIME.md#f3-paying-the-imperial-watch-fine).**
Pay Gold cleared 11 bounty, spent 11 gold and moved both stolen
items to the Prison District evidence chest with their owners
retained. `f013/CarafeFinePaidCold` keeps the evidence and exterior
release position after a full restart. Jail and escape remain open.

**F4 [single paid repair](M13-ITEMS-INVENTORY-ECONOMY.md#f4-rohssans-single-cuirass-repair).**
Rohssan charged 36 gold for the broken Rusty Iron Cuirass and
restored 250 condition. The greaves, other items and ownership
matched. `f015/RustyCuirassRepairedCold` retains the item and 523
gold after a restart.

**F5 [Fallen Rock Cave elapsed reset](M13-ITEMS-INVENTORY-ECONOMY.md#f5-fallen-rock-cave-container-reset).**
The old runtime kept the deposited greaves through 96 hours away
and a restart. The fix persists the departure time and restocks
the flagged chest on reentry. Keep `f016/FallenRockChestMarked`
for replay and `f018/FallenRockAfter96HoursAway` for the cold entry.
`f019/FallenRockChestReopened` records the new stock. Actor,
exterior and flora resets remain open.

**F6 [Adoring Fan fast travel](ARENA-PLAYTHROUGH.md#f6-fast-travel-to-the-market-district).**
The same Fan and Follow package travelled from the Arena to
the Market District in `f022/FanAfterFastTravel`. A cold load
restored both actors’ positions. The Fan resumed following as
Bendu walked down the street. Keep `f023/FanMarketFollowCold`.

**F7 [loose armor grab and release](M13-ITEMS-INVENTORY-ECONOMY.md#f7-moving-dropped-armor-at-a-fighting-chance).**
The same dropped Imperial Dragon Greaves moved 33.5 units and
retained condition and dropper identity. `f025/GrabGreavesReleasedCold`
preserves the release position after restart.

**F8 [Fort Nikel outing and sale](M13-ITEMS-INVENTORY-ECONOMY.md#f8-fort-nikel-outing-and-sale).**
Bendu crossed the bridge through Weye, discovered Fort Nikel
and looted a Steel Dagger from the first Marauder at normal
difficulty. Rohssan paid four gold on return. Keep
`f026/FortNikelFirstPassage` before the fight and
`f027/FortNikelDaggerSoldCold` after the sale and restart.

### Milestone F review

| Setting | Verified loop | Remaining gameplay gaps |
| --- | --- | --- |
| City | [Theft and fine](M15-COMBAT-STEALTH-CRIME.md#f2-gilded-carafe-theft) preserve attribution, bounty and confiscation. [Paid repair](M13-ITEMS-INVENTORY-ECONOMY.md#f4-rohssans-single-cuirass-repair), [grabbing](M13-ITEMS-INVENTORY-ECONOMY.md#f7-moving-dropped-armor-at-a-fighting-chance) and [companion travel](ARENA-PLAYTHROUGH.md#f6-fast-travel-to-the-market-district) survive restart. | Absent-owner witness cases, jail and escape, merchant replenishment, long companion separation and horse transitions. |
| Wilderness | The [Fort Nikel outing](M13-ITEMS-INVENTORY-ECONOMY.md#f8-fort-nikel-outing-and-sale) followed the road west at normal difficulty, discovered the fort without quest guidance and returned to the city to sell loot. | Other placed road encounters and long offscreen actor schedules. |
| Dungeon | The [Fallen Rock Cave](M13-ITEMS-INVENTORY-ECONOMY.md#f5-fallen-rock-cave-container-reset) chest restocked on reentry after 96 hours away and a restart. Bendu kept the gold he had taken. | Natural actor, exterior and flora resets, and other dungeon interaction branches. |
| Expansions | [The Prophet](KNIGHTS-OF-THE-NINE-PLAYTHROUGH.md#the-prophets-daytime-sermon-and-evening-schedule) gave his sermon and changed to his evening package with Bendu present and away. The [Isles weather effect](SHIVERING-ISLES-PLAYTHROUGH.md#manipulate-weather-after-the-succession) restored and expired on the integration runtime. | Actual bed use, next morning’s sermon, and the remaining weather rolls and refusal branches. |

The full gate at `8b9f44f9f7` (source fingerprint
`88439a92e6cc`) passed 3,592 component, 2,672 engine with
installed official data, 1,235 ESM4 component tests under
ASan/UBSan and 1,218 Python tests. The inventories matched the
executed cases. Leak checks were disabled for the sanitizer run.
See `milestone-f-integration-01/verification.json` under
`build/evidence/b-01b1e0a2d8`.

Runtime `fa5d61e9a5eb` loaded `d018/IslesWeatherActive`.
Healing Rain had 13.994 seconds left at the first saved
observation. It expired, released the weather override and
left one daily-use record. The same-day recast was refused.
Keep `f028/IslesWeatherRefusedCold` (`526d7162b3b4`) and
`milestone-f-isles-review.jsonl`. The original Steam executable
remains unavailable. F1 through F8 pass within the scope above.

**G1 [Arena claymore swing](M11-ACTORS-ANIMATION.md#g1-arena-claymore-swing-in-both-camera-modes).**
Both views showed the raised two-handed grip and similar
power-swing timing. Keep `f031` and `f030` for the
matched first- and third-person clips, and `f032` for
the reframed third-person follow-through.

**G2 [Rohssan’s shop greeting](M11-ACTORS-ANIMATION.md#g2-rohssans-shop-greeting).**
`f034` matched greeting 047653 to the installed voice and LIP.
The close-up shows mouth motion during the line and return
to rest. Authored phoneme timing remains open.

**G3 [Anvil Chapel daylight to night](M10-ENVIRONMENT-MEDIA.md#g3-anvil-chapel-daylight-to-night).**
`f036` shows daylight, orange sunset and cool starlit night
from the same camera and weather record. The two ordinary
waits covered 12 hours. Individual lamp behavior remains open.

**G4 [Hunter’s Sight onset and expiry](M10-ENVIRONMENT-MEDIA.md#g4-hunters-sight-onset-and-expiry).**
Night-Eye and Detect Life appeared on cast and cleared on
expiry. `f038/HuntersSightActive` restores both timers and
visuals. `f039/HuntersSightExpiredCold` records cleanup
after that restart.

**G5 [Weye road and composite terrain](M9-EXTERIOR-WORLD.md#g5-weye-road-and-composite-terrain).**
`f040` and `f041` cover the same road from the bridge into the
wooded hills at two draw distances. `f041/WeyeWesternRise`
reproduces dark composite terrain mipmaps. `f044` cold-loads
that save with normal filtering and streams the next cell
with the repair. A Morrowind Balmora quicksave also cold-loads.

**G6 [Fort Nikel combat music](M10-ENVIRONMENT-MEDIA.md#g6-fort-nikel-combat-music).**
`f045` replays the first Marauder from the earned passage save
at normal difficulty. The installed dungeon, battle and
returning dungeon tracks each matched the runtime mixer.

**G7 [Quick-key assignment wheel](M19-UI-EVIDENCE.md#g7-quick-key-wheel-with-matched-input).**
Held 1 and controller Y are covered at all three display sizes.
Inventory assignment, controller reassignment and removal,
Pause cancellation and spell persistence passed. The wide
held-key wheel remains about 318 pixels right of the archived
original held-key wheel.

**G8 [Weye exterior scene catalog](M9-EXTERIOR-WORLD.md#g8-weye-exterior-scene-catalog).**
Accepted the reviewed fork views of the bridge, village and
repaired daytime hills. Archived extended views show the old
dark terrain at both the western rise and wooded road. A
second exact cold replay in `f046` cleared it at the wooded road.
Matched original-game views and other weather remain unverified.

**Milestone G [integration review](M19-UI-EVIDENCE.md#milestone-g-visual-coverage-review).**
The broad tests passed on `c270683446`. The voiced New course
reached section 56 before an assassin killed the player.
A focused cold recovery passed the ambush and class handoff
and reached section 65. Keep its receipt-verified waypoint 11
save `3-0021-Quicksave` (`60a167240c38`) for the sewer rat
stall. The latest normal-difficulty title run reached section 41 and
the focused recovery reached section 42. New through Continue and
full visual acceptance remain open.

**H1 [stage-22 cold-load comparison](MAIN-QUEST-PLAYTHROUGH-HISTORY.md#h1-stage-22-cold-load-comparison).**
Two processes produced identical snapshots. Player and quest
state matched the save. Installed enable-parent chains explain
54 enabled flags, and restored doors consumed 33 deferred lock
markers. The historical `control02` and `drop02` saves were
unavailable, so their older reference-count difference remains open.

**H2 [Last Brethren automation](CAMPAIGN-AUTOMATION.md#h2-last-brethren-from-ctest-83).**
The original `Deep` save reproduced the sentry approach stall.
Backing out and taking the southern bend cleared the fight.
The driver now dismisses Azura's notice and confirms Wait by
keyboard. `h2-last-brethren-05/Freed` passed without a retry
or manual input.

**H3 [main campaign invocation and map driver](CAMPAIGN-AUTOMATION.md#h3-main-campaign-invocation-and-map-driver).**
All three attempts from Aya's archived sewer exit stopped
before delivering the Amulet. The first two exposed old map
controls. The repair verified Weye to Weynon on the current
build. Aya's branch still had an active enemy engagement.
Keep `f048/ShoreWest` (`607fd5cf7c2d`) and blocker 06E407.
The [normal shore clearance](CAMPAIGN-AUTOMATION.md#normal-difficulty-shore-clearance)
defeated both mud crabs and used an inland retreat to clear the travel
restriction. Weynon travel passed from the ordinary world map. Keep
`h3-aya-shore-clearance-05/WestRidge` (`a6f657480298`) as the input
to the full `h3-main-campaign-04` invocation.

**H4 [persistence stress](M4-RUNTIME-STATE.md#h4-fallen-rock-cave-persistence-stress)
passed.** All 100 F5/F9 pairs passed the player, quest, inventory, cave
actor and world identity checks. Six restored snapshots consumed
deferred door-lock markers. A fresh process loaded cycle 100 and
matched the save. Keep `f052/cycle-saves/100.omwsave` (`f94e361b11ab`).

**H5 [missing Isles content](M4-RUNTIME-STATE.md#h5-missing-shivering-isles-dependency)
passed.** The private profile named the omitted official plugin and
copied it to the clipboard, with zero committed loads or new saves.
Restoring the plugin loaded the same copy. The earned save is unchanged.

**H6 [eight-hour Azura soak](CAMPAIGN-AUTOMATION.md#eight-hour-azura-soak)
passed.** One process completed 106 verified sentry, travel and
quest cycles in 8 hours, 3 minutes and 2 seconds. Comparable PSS
rose 1.63%. The final Star save (`7b878ab6ffcf`) loaded in a fresh
process and matched the checked gameplay state.

**H7 [Weye performance](M9-EXTERIOR-WORLD.md#30-fps-follow-up) reached
30 FPS median on two clean passes.** The GTX 1080 Ti route at 1080p High
went from 8.26 FPS median to 33.08 and 34.12 FPS. The 1% lows were 5.60
and 5.78 FPS and the worst frames remained near one second. Keep
`f041/WeyeBridgeShore`, `h7-weye-high.cfg`, and `h7-perf-index-07-clean`
and `h7-perf-index-07-repeat`. The [preload radius fix](M9-EXTERIOR-WORLD.md#exterior-preload-radius)
restored 19 incoming-cell preloads in the timed diagnostic. The clean
revision measured 33.24 FPS median and 29.10 FPS mean, with a 5.47 FPS
1% low. The M27 60/45 FPS gate remains open.

**H8 [Linux installation](M3-STANDALONE-BOOT.md#h8-clean-linux-package)
passed.** The first-run launcher found the standard Steam Oblivion
install and respected an existing Morrowind configuration. The private
package started from Oblivion alone, discovered Miriel's older save,
and loaded the updated Quicksave in a fresh process. Windows and
nonstandard installs remain open.

**H9 clean Linux integration passed.** The isolated GCC
RelWithDebInfo build at `8647741a96` passed all 3,592 component,
2,672 engine, and 1,216 Python tests with installed official data
available. The inventories matched and the source fingerprint
remained `5ec456b7784c`. No filters or skips. See
`build/evidence/b-01b1e0a2d8/h9-linux-integration-01/verification.json`.
The relinked game hash begins `ea87dff34f94`.
