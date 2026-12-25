"""Publish a local chapter index after rechecking the campaign's save chain."""
import base64
from html import escape
import json
import os
from pathlib import Path
from tempfile import TemporaryDirectory

from verify_isles_roundtrip import digest

FIGHTERS_SCENES = {
    'shop-reward': ('A quiet waterfront', 'payment', 'Norbert hears how the night ended and pays Bendu for his watch.'),
    'burglars': ('The midnight watch', 'thieves', 'The thieves come through the front door while Bendu keeps watch inside.'),
    'shop-watch': ('The Unfortunate Shopkeeper', 'break-ins', 'Norbert asks Bendu to watch his waterfront store after dark.'),
    'shop-contract': ('An Apprentice in Anvil', 'apprentice', 'Azzan promotes Bendu and sends him to investigate the break-ins at Lelles’ shop.'),
    'rat-reward': ('A Rat Problem', 'paid', 'Bendu names Quill-Weave and earns his first reward from the Fighters Guild contract.'),
    'confession': ('Quill-Weave confesses', 'confession', 'Quill-Weave meant to lure out the rats. The mountain lions came for the same bait.'),
    'garden-watch': ('A midnight errand', 'witness', 'Bendu watches Quill-Weave leave venison outside Arvena’s house.'),
    'quill-lead': ('A suspect next door', 'quill', 'Arvena blames her neighbor. Bendu decides to watch the garden after dark.'),
    'second-lion': ('Back in the cellar', 'second', 'A second lion has slipped inside. Bendu guards the rats and searches for the way in.'),
    'hunters-return': ('Another lion', 'another', 'Arvena has heard the sounds of another intruder in her cellar.'),
    'lion-hunt': ('The Anvil pride', 'victory', 'With four mountain lions slain, Bendu and Pinarus turn their thoughts back to Arvena.'),
    'coastal-trail': ('On the trail', 'pride', 'Beyond the headland, Pinarus spots the lions and calls for Bendu to join the hunt.'),
    'dock-gate': ('Through the dock gate', 'trail', 'Pinarus leads Bendu out of Anvil and onto the coastal trail.'),
    'pinarus': ('A hunter in Anvil', 'hunt', 'Pinarus Inventius agrees to lead Bendu out of town in search of the pride.'),
    'basement-lion': ('The basement lion', 'lion', 'A mountain lion has found its way into the cellar. Arvena sends Bendu to find a hunter.'),
    'rat-contract': ('A Rat Problem', 'pets', 'Arvena wants the rats in her basement protected. Something is killing them.'),
    'associate': ('Anvil Fighters Guild', 'associate', 'Azzan welcomes Bendu as an Associate.'),
}

MAIN_SCENES = {
    'sancre-road': ('West from Bruma', 'foothills', 'The road bends west beneath the temple.'),
    'sancre-ridge': ('The mountain path', 'ridge', 'The trail follows the ridge toward Sancre Tor.'),
    'smoke-passage': ('Beneath the ramparts', 'passage', 'The lower passage winds around to the north guard tower.'),
    'council-ambush': ('Defend the Emperor', 'defenders', 'The Council Chamber is secure. Martin heads for the Palace District.'),
    'palace-district': ('The burning city', 'district', 'Bendu and Martin fight their way south toward the Temple District.'),
    'last-hope': ('Martin’s last hope', 'dagon', 'With Dagon in the city, Martin has one last use for the Amulet.'),
    'temple-dash': ('The Temple of the One', 'temple-door', 'The two make a desperate run for the temple doors.'),
    'armor-commission': ('A fortnight in the capital', 'statue', 'Two weeks pass beneath the shattered dome while the Legion smiths finish the armor.'),
    'legion-armory': ('Imperial Dragon Armor', 'armory', 'Bendu claims all five pieces of the heavy armor from the Imperial Legion armory.'),
    'champion': ('Champion of Cyrodiil', 'champion', 'Bendu wears the complete Imperial Dragon Armor in the Legion armory.'),
    'dragonfires': ('Light the Dragonfires', 'entrance', 'Dagon tears through the temple roof. Martin makes his final stand.'),
    'elder-council': ('The Elder Council', 'messenger', 'A wounded messenger interrupts the audience. The Imperial City is under attack.'),
    'collapse': ('The Amulet of Kings', 'amulet', 'Paradise collapses. Bendu returns the Amulet to Martin at Cloud Ruler Temple.'),
    'throne': ('Mankar Camoran', 'mankar', 'Before the throne, Bendu hears Camoran’s final challenge.'),
    'palace': ('An invitation', 'invitation', 'Ruma welcomes Bendu to Carac Agaialor, where Mankar awaits.'),
    'terrace': ('Terrace of the Dawn', 'terrace', 'Bendu climbs out of the Forbidden Grotto into the sunlight.'),
    'escape-cage': ('Beyond the cage', 'freedom', 'Eldamil removes the bands and offers to help Bendu confront Camoran.'),
    'prisoner-cage': ('The prisoner cage', 'cage', 'Orthe inspects the new prisoner. Eldamil lowers the cage toward the lava.'),
    'eldamil': ('Eldamil’s offer', 'eldamil', 'A former lieutenant of Camoran offers a way out of the grotto disguised as a prisoner.'),
    'chosen-bands': ('The Bands of the Chosen', 'bands', 'The bands glow red and lock around Bendu’s wrists.'),
    'kathutet': ('Kathutet’s challenge', 'challenge', 'Bendu asks for Mankar Camoran and chooses battle over service.'),
    'garden-hill': ('Above the Savage Garden', 'hill', 'Bendu follows the high road toward Kathutet’s bridge.'),
    'savage-garden': ('The Savage Garden', 'garden', 'Martin opens the portal. Bendu crosses into Camoran’s Paradise as the way back closes.'),
    'portal-request': ('A door to Paradise', 'ritual-ready', 'With both stones in place, Bendu asks Martin to open the portal.'),
    'ritual-return': ('Cloud Ruler Temple', 'homecoming', 'Bendu returns to the mountain fortress for Martin’s ritual.'),
    'great-delivery': ('The last ingredient', 'paradise', 'Beyond the ruined siege engine, Martin receives the Great Sigil Stone.'),
    'great-victory': ('The battle for Bruma', 'victory', 'The siege engine falls silent as the four gates collapse.'),
    'great-sigillum': ('The Great Sigil Stone', 'great-stone', 'At the summit of World Breaker, the Great Sigil Stone hangs above the fire.'),
    'vaults': ('Vaults of End Times', 'vaults', 'The Sigil Key opens the way up to the balcony above the fire.'),
    'breaker-key': ('The Keeper’s key', 'sigil-key', 'Bendu defeats the Sigil Keeper and claims the key to the upper balcony.'),
    'world-breaker': ('World Breaker', 'citadel', 'The bridge beyond the western rampart leads to the citadel.'),
    'rampart': ('The rampart switch', 'latch', 'At the top of the north guard tower, Bendu releases the latch on the western rampart.'),
    'smoke': ('The Smoke and Scorch', 'smoke', 'A cave beyond the northern road offers a way beneath the ramparts.'),
    'north-tower': ('The western crossing', 'west', 'Bendu crosses the lava channel high above the siege engine and descends the western tower.'),
    'masher': ('Above the lava', 'bridge', 'Bendu rides the Corpse Masher and climbs the spiral ramp to the high bridge.'),
    'guard-tower': ('The first guard tower', 'tower', 'Bendu heads for the lift inside the guard tower on the right.'),
    'siege': ('The Great Gate opens', 'great', 'The line holds long enough for the Great Gate to open above Bruma.'),
    'first-wave': ('Hold the line', 'wave', 'A Dremora and two creatures emerge from the first gate.'),
    'battlefield': ('Martin’s address', 'speech', 'Martin rallies the defenders before the first wave.'),
    'bruma-east': ('The east gate', 'east', 'The road east leads out of Bruma to the waiting army.'),
    'deploy': ('Let the battle begin', 'order', 'Countess Carvain orders the defense of Bruma. Martin prepares to lead the line.'),
    'council': ('The Chapel of Talos', 'chapel', 'The Countess joins Martin, Jauffre and Baurus to decide the fate of Bruma.'),
    'countess': ('A desperate plan', 'carvain', 'Countess Carvain agrees to meet Martin in the Chapel of Talos.'),
    'council-road': ('Castle Bruma', 'audience', 'Bendu comes to court with a message from Martin.'),
    'place-stone': ('The ritual table', 'altar', 'Martin sets the Great Welkynd Stone beside the other relics before leaving for Bruma.'),
    'deliver-stone': ('A dangerous plan', 'welkynd', 'Martin accepts the Great Welkynd Stone and calls for a council in Bruma.'),
    'stone-hall': ('In the Great Hall', 'counsel', 'Martin and Jauffre discuss the next step at Cloud Ruler Temple.'),
    'secret-exit': ('The hidden passage', 'escape', 'Two hidden walls slide back, revealing the way out of Miscarcand.'),
    'king-key': ('The fallen king', 'king', 'The King of Miscarcand holds the key to a way out of the ruins.'),
    'welkynd': ('The Great Welkynd Stone', 'crystal', 'Taking the stone seals the pit gates and awakens the guardians.'),
    'morimath': ('Morimath', 'morimath', 'The western passage leads into the heart of Miscarcand.'),
    'vanua-gallery': ('The eastern gallery', 'switch', 'Beyond three gates, a second wall switch opens the way to Morimath.'),
    'sel-vanua': ('Sel Vanua', 'vanua', 'The pressure plate opens a shortcut back across the bridge to Sel Vanua.'),
    'miscarcand-pit': ('Above the pit', 'bridge', 'A drop from the bridge leads to the switch for the lower gate.'),
    'miscarcand-entry': ('Miscarcand', 'ruin', 'The stone door leads into the ruins of an Ayleid city.'),
    'miscarcand-road': ('The West Weald', 'west-weald', 'From Kvatch, the trail winds toward Miscarcand.'),
    'deliver-armor': ('The next ingredient', 'cuirass', 'Martin accepts the armor and sends Bendu to Miscarcand for a Great Welkynd Stone.'),
    'carry-armor': ('Return to the temple', 'temple', 'The cuirass reaches the Great Hall of Cloud Ruler Temple.'),
    'sancre-return': ('Back to the Jeralls', 'daylight', 'The emperor’s cuirass leaves Sancre Tor for Cloud Ruler Temple.'),
    'tiber-tomb': ('The blood of a Divine', 'armor', 'The four Blades dispel the curse guarding Tiber Septim’s armor.'),
    'alain': ('The last Blade', 'alain', 'Alain is free to join the other three Blades at the shrine.'),
    'catacombs-hall': ('The Catacombs', 'catacombs', 'The western passage leads to the last imprisoned Blade.'),
    'valdemar': ('Valdemar', 'valdemar', 'In the depths of the prison, Valdemar is free to return to the shrine.'),
    'warden': ('The warden’s key', 'kastav', 'Kastav still carries the key to the locked prison door.'),
    'prison-entrance': ('Sancre Tor Prison', 'prison', 'Across the Entry Hall, another passage leads into the prison.'),
    'casnar': ('Casnar', 'casnar', 'A second spirit rises from the bones of an Undead Blade.'),
    'judgment': ('Hall of Judgment', 'hall', 'Beyond the Entry Hall lies the way to the next imprisoned Blade.'),
    'rielus': ('The first Blade', 'spirit', 'Freed from his undead body, Rielus tells of the curse on his companions.'),
    'sancre-descent': ('Beneath the ruins', 'lever', 'Beyond the dart passage, a lever lifts the gate into the ruins.'),
    'sancre-entry': ('Sancre Tor', 'ruins', 'Jauffre’s key opens the ruined fortress.'),
    'divines': ('Blood of the Divines', 'sancre', 'Jauffre entrusts the key to Sancre Tor to the champion of Kvatch.'),
    'gate-report': ('A call for allies', 'report', 'Jauffre hears that the Bruma gate has fallen.'),
    'debrief': ('Burd’s report', 'debrief', 'Burd has seen how a gate can be closed.'),
    'bruma-collapse': ('Back in the snow', 'bruma-collapse', 'The gate falls. Burd and all five guards survive.'),
    'sigil-climb': ('The heart of the gate', 'summit', 'Above the gallery, the Sigil Stone hangs over the fire.'),
    'sigil-keeper': ('The Sigil Keeper', 'sigillum', 'The Keeper’s key opens the Sigillum Sanguis.'),
    'dark-salvation': ('Above the Corridors', 'balcony', 'Burd leads his guards back into the Fury Spike above the two Dremora.'),
    'upper-tower': ('The high landing', 'high', 'Two scamps guard the way to the Corridors of Dark Salvation.'),
    'blade-crossing': ('The blade corridor', 'swing', 'The party waits for the blade to swing past before crossing.'),
    'hall-ascent': ('Above the chamber', 'blade', 'The guards follow the rising passage to a suspended blade.'),
    'rending-halls': ('The Rending Halls', 'north-door', 'The detail fights through two Dremora to the north door.'),
    'fury-spike': ('The Fury Spike', 'spike', 'Burd and his two guards reach the citadel together.'),
    'west-road': ('Along the ridge', 'west', 'After two more encounters, the detail regroups west of the lava fields.'),
    'turret': ('Under fire', 'north', 'The three guards survive the run past the turret and regroup on the north road.'),
    'bruma-bridge': ('Over the lava', 'bridge', 'All three companions make it across the bridge and past four more Daedra.'),
    'bruma-gate': ('Across the threshold', 'party', 'Burd and two guards regroup with Bendu on the far side. Three guards remain outside Bruma.'),
    'scamps': ('The advance', 'road', 'Bendu intercepts the scamps on the road so Burd and his men can reach the gate.'),
    'speech': ('Burd’s address', 'speech', 'Captain Burd turns to his men and begins his orders for the assault.'),
    'muster': ('The Bruma guard', 'storm', 'Burd holds the line as the storm gathers beyond the barricades.'),
    'assignment': ('A gate outside Bruma', 'jauffre', 'Jauffre asks Bendu to show Captain Burd how to close an Oblivion Gate.'),
    'ritual': ('Blood of the Daedra', 'decision', 'Martin needs a Daedric artifact for the ritual. Bendu offers him Azura’s Star.'),
    'star': ('Azura’s Star', 'lights', 'Memorial lights burn at the shrine. Azura entrusts her Star to Bendu.'),
    'mine-mouth': ('The way out', 'exit', 'With the five brethren at rest, Bendu climbs back to the mine entrance.'),
    'last-brethren': ('The fourth brother', 'orc', 'An afflicted Orc guards the approach to the last chamber.'),
    'lower-mine': ('Below the workings', 'passage', 'Bendu descends through the opened passage in search of the last two brethren.'),
    'workings': ('A hidden passage', 'rope', 'Three of the afflicted are at rest. A pull rope opens the way deeper into the mine.'),
    'gutted': ('Gutted Mine', 'mine', 'Beyond the snowfields lies the door Azura unsealed.'),
    'petition': ('The afflicted brethren', 'azura', 'Azura takes the glow dust and asks Bendu to free five followers trapped in Gutted Mine.'),
    'dawn': ('The first light', 'mels', 'Mels Maryon explains when Azura will hear a petition.'),
    'shrine-road': ('The high road', 'statue', 'Above Lake Arrius, the mountain path leads to the shrine of Azura.'),
    'guild-rest': ('A night at the guild', 'level', 'A short sleep in the guild dormitory brings Bendu to level two.'),
    'training': ('Ready for the mountains', 'guild', 'Back at the guild, Bendu has earned enough experience to advance a level.'),
    'glow-dust': ('A pinch of light', 'dust', 'One sample of glow dust from the guild will serve as an offering to Azura.'),
    'enrollment': ('Bruma Mages Guild', 'jeanne', 'Jeanne Frasoric welcomes a new associate to the guild.'),
    'artifact': ('Modern Heretics', 'heretics', 'Martin needs a Daedric artifact. A book on his desk points the way to Azura’s shrine.'),
    'warning': ('A warning for Bruma', 'warning', 'In the morning, Jauffre hears what the spies planned for Cloud Ruler Temple.'),
    'search': ('Under the floorboards', 'scroll', 'In Jearl’s basement, orders from the Mythic Dawn reveal the plot against Bruma.'),
    'authorization': ('Castle Bruma', 'permission', 'Captain Burd authorizes a search of Jearl’s home.'),
    'ambush': ('The dusk patrol', 'keys', 'The spies fall at Hestra. Jearl’s keys point back to Bruma.'),
    'hestra': ('At dusk', 'hestra', 'The Hestra Runestone offers a conjured weapon and gauntlets for the ambush.'),
    'spies': ('Eyes on the temple', 'orders', 'Jauffre orders an investigation. Steffan points to the runestone below the temple.'),
    'handoff': ('The forbidden pages', 'martin', 'Martin accepts the Mysterium Xarxes at Cloud Ruler Temple.'),
    'daylight': ('Back at the lake', 'daylight', 'The hidden passage opens. Jeelius and the book are out of the shrine.'),
    'flight': ('Through the living quarters', 'rear', 'Beyond the last bunkroom a tunnel leads back to the caverns.'),
    'bunks': ('The dormitory', 'bunks', 'The shrine guards close in as the passage opens into the dormitory.'),
    'quarters': ('The upper gate', 'upper-gate', 'The way out leads through the living quarters.'),
    'rescue': ('The forbidden book', 'xarxes', 'With Jeelius free, the Mysterium Xarxes leaves the lectern.'),
    'recovery': ('Breaking cover', 'possessions', 'The initiate turns on Ruma and Harrow and recovers the surrendered gear.'),
    'ceremony': ('The sermon', 'sermon', 'Mankar Camoran addresses the congregation before departing for Paradise.'),
    'initiation': ('The initiate', 'harrow', 'Harrow takes custody of the gear and accompanies the new initiate to the shrine.'),
    'password': ('The doorkeeper', 'password', 'A whispered answer opens the gate to the Mythic Dawn.'),
    'arrius': ('Lake Arrius', 'cave', 'The long climb north of Cheydinhal ends at a hidden cavern.'),
    'noon': ('The noon inscription', 'noon', 'Sunlight reveals the way to the shrine at Lake Arrius.'),
    'cipher': ('Green Emperor Way', 'cipher', 'After two days of study, Tar-Meena deciphers the clue.'),
    'gallery': ('The fourth volume', 'commentary', 'Raven Camoran carries the last book and the Sunken Sewers key.'),
    'lower-hall': ('The Lower Hall', 'decision', 'Baurus pauses at the rendezvous to plan the meeting.'),
    'works': ('The passage', 'passage', 'Together we clear the way to the next stretch of sewer.'),
    'wheel': ('The sluice gate', 'wheel', 'Baurus turns the wheel and opens the way through the sewers.'),
    'drain': ('Below the gardens', 'meeting', 'Baurus leads the way to the Elven Gardens sewer grate.'),
    'first-edition': ('The sponsor', 'sponsor', 'Gwinas gives up the third volume and a meeting note.'),
    'scholar': ('The second volume', 'scholar', 'Tar-Meena provides another Commentary and suggests a bookseller.'),
    'basement': ('The first Commentary', 'lead', 'Astav’s book gives Baurus a lead at the Arcane University.'),
    'surveillance': ('A quiet word', 'warning', 'Baurus warns Bendu about the man watching him from across the room.'),
    'briefing': ('The Path of Dawn', 'briefing', 'Jauffre sends Bendu to find Baurus in the Imperial City.'),
    'boarding-house': ('Luther Broad’s', 'baurus', 'Baurus waits at the bar under the gaze of another patron.'),
    'welcome': ('The heir of the Septims', 'speech', 'Martin addresses the Blades outside Cloud Ruler Temple.'),
    'amulet': ('The empty hiding place', 'amulet', 'Jauffre finds the Amulet of Kings missing from the secret room.'),
    'temple-road': ('Cloud Ruler Temple', 'temple', 'The three arrive together in the Jerall Mountains.'),
    'defense': ('The priory under attack', 'defense', 'Eronor’s warning sends Bendu racing to the chapel to help Jauffre.'),
    'escort': ('Leaving Kvatch', 'escort', 'Martin follows Bendu through the city gates and on to Weynon Priory.'),
    'chapel': ('Sanctuary', 'chapel', 'The way is clear for the survivors sheltering in the chapel.'),
    'martin': ('The Emperor’s son', 'martin', 'Martin agrees to leave Kvatch with Bendu.'),
    'plaza': ('The southern plaza', 'battle', 'Savlian leads the charge as Bendu makes for the west ramp.'),
    'counterattack': ('Into the city', 'plaza', 'Bendu joins Savlian’s men in the southern plaza.'),
    'closure': ('Back at Kvatch', 'collapse', 'The Sigil Stone is ours. The road into the city lies open.'),
    'summit': ('Above the fire', 'lift', 'The lift brings Bendu to the last spiral of the citadel.'),
    'stone': ('The Sigil Stone', 'stone', 'With the guards defeated, the stone is within reach.'),
    'backtrack': ('Back across the bridge', 'back', 'Bendu brings the key to the citadel.'),
    'unlock': ('The locked passage', 'unlocked', 'The key opens the way toward the Sigillum Sanguis.'),
    'keeper': ('The Sigil Keeper', 'keeper', 'A Dremora confronts Bendu on the winding stair.'),
    'key': ('The prisoner', 'menien', 'Menien tells Bendu how to close the gate.'),

    'corridors': ('The lower halls', 'corridor', 'Bendu finds a way up through the corridors of the citadel.'),
    'ascent': ('The high bridge', 'crossing', 'A narrow bridge leads across the chasm to the second tower.'),
    'deadlands': ('The Deadlands', 'bridge', 'Bendu fights along the trail toward the citadel.'),
    'feast': ('The Blood Feast', 'tower', 'The path ends at the doors of the great tower.'),
    'barricade': ('The barricade', 'savlian', 'Savlian explains what it will take to reach the chapel.'),
    'gate': ('Into Oblivion', 'gate', 'Bendu steps through the gate outside Kvatch.'),
    'hill': ('The climb', 'hill', 'The road winds up the hillside toward the barricade.'),
    'camp': ('Refugees at Kvatch', 'refugee', 'A survivor warns Bendu about the road to the city.'),
    'weynon': ('The Emperor’s last request', 'amulet', 'Bendu brings the Amulet of Kings to Jauffre at Weynon Priory.'),
}

SCENES = {
    'anvil': ('West to Anvil', 'anvil', 'Bendu reaches Horse Whisperer Stables.'),
    'flooded': ('The flooded passage', 'passage', 'Bendu reaches the mercenaries through the tunnels.'),
    'mercenaries': ('On watch', 'watch', 'Bendu overhears the mercenaries without being seen.'),
    'grate': ('Under the fort', 'grate', 'Bendu opens the grate leading to the upper chambers.'),
    'ward': ('The upper chambers', None, 'The path climbs toward the medicine cabinet.'),
    'roderick': ('Bad Medicine', 'roderick', 'With his cover blown, Bendu kills Roderick directly.'),
    'withdraw': ('Back into the open', 'outside', 'Bendu retraces the flooded passage to the abbey.'),
    'invitation': ('An invitation to Skingrad', 'invitation', 'Ocheeva pays 50 gold and describes the party at Summitmist Manor.'),
    'skingrad': ('The doorman', 'doorman', 'Fafnir gives Bendu the key to Summitmist Manor.'),
    'guest': ('The sixth guest', 'cover', 'In a flax tunic and worn trousers, Bendu passes himself off as another treasure hunter.'),
    'matilde': ('An alliance', 'alliance', 'Matilde agrees to search the cellar with Bendu.'),
    'night': ('An uneasy evening', 'night', 'The four remaining guests are still locked inside.'),
    'dovesi': ('A little rest', 'rest', 'Bendu persuades Dovesi to retire for the night.'),
    'neville': ('The other bedroom', 'neville', 'Neville retires upstairs while Primo and Nels remain below.'),
    'primo': ('Down to the last two', 'mead', 'Nels goes to fetch mead, leaving Primo alone.'),
    'nels': ('The last guest', 'released', 'After a final visit to the cellar, Bendu steps back onto the streets of Skingrad.'),
    'rose': ('The Rose of Sithis', 'blessing', 'Ocheeva awards the Night Mother’s Blessing and gives Bendu a single arrow.'),
    'pond': ('The Leyawiin pond', 'pond', 'Bendu readies Shadowhunt and the Rose of Sithis.'),
    'phillida': ('Permanent Retirement', 'quarry', 'Bendu waits until Phillida removes his armor. One arrow finds its mark.'),
    'signet': ('Proof of the contract', 'imperialwatchofficekey', 'Bendu takes the finger and the Imperial Watch Office Key.'),
    'desk': ('A message for the Watch', 'message', 'Phillida’s successor will find the finger in his desk.'),
    'promotion': ('A summons', 'letter', 'Ocheeva promotes Bendu to Assassin. Lucien’s orders reveal Fort Farragut.'),
    'east-gate': ('Out of Cheydinhal', None, 'Bendu takes the east gate.'),
    'chamber': ('The inner gate', None, 'Two levers open the way through the fort.'),
    'shadowmere': ('Shadowmere', 'shadowmere', 'A dark horse waits outside the fort.'),
    'hero-hill': ('Hero Hill', None, 'Bendu follows the trail south from the fort.'),
    'ridge': ('Southbound', 'ridge', 'Bendu leaves Hero Hill on foot.'),
    'plateau': ('The high trail', 'plateau', 'The trail turns east above the valley.'),
    'foothills': ('The climb', 'foothills', 'A scramble up from the river.'),
    'summit': ('Over the ridge', 'summit', 'The trail doubles back among the rocks.'),
    'valley': ('Through the valley', 'valley', 'Bendu turns south once more.'),
    'leafrot-trail': ('Leafrot Cave', 'leafrottrail', 'The necromancer’s hiding place comes into view.'),
    'mountain': ('Below Cloud Ruler Temple', 'mountain', 'Bendu takes the mountain trail west.'),
    'farm': ('Applewatch', 'farm', 'The Draconis family farm lies at the foot of the mountain.'),
    'gifts': ('A mother’s errand', 'gifts', 'Perennia entrusts Bendu with the names of her children and a hundred gold for gifts.'),
    'matthias': ('Behind a locked door', 'matthias', 'Bendu slips upstairs in Talos Plaza after midnight, then escapes through the north gate.'),
    'waterside': ('Black Waterside', 'waterside', 'From the stables Bendu strikes southwest across the hills.'),
    'lowlands': ('Down into the valley', 'lowlands', 'The trail turns south below the ridge.'),
    'muck': ('Muck Valley', 'muck', 'The last stretch climbs toward Sibylla’s cave.'),
    'sibylla': ('The third name', 'sibylla', 'The tunnels descend into Sibylla’s lair. Two more names remain on Perennia’s list.'),
    'riders': ('Five Riders Stables', 'riders', 'Back in daylight, Bendu heads south to Leyawiin to pick up the trail of Andreas.'),
    'niben': ('Across the Niben', 'niben', 'Bendu leaves the stables at first light and swims east.'),
    'marsh': ('On the far bank', 'marsh', 'Beyond the reeds the ground begins to rise.'),
    'blankenmarch': ('Blankenmarch', 'blankenmarch', 'The route turns north through the hills.'),
    'highroad': ('High ground', 'highroad', 'Bendu follows the ridge above the marsh.'),
    'blackwood': ('Through Blackwood', 'blackwood', 'Beyond the trees lies a steep descent.'),
    'dragon': ('The Drunken Dragon', 'dragon', 'The inn comes into view at the top of the last climb.'),
    'andreas': ('Looking for a room?', 'andreas', 'A word about Perennia brings Andreas out from behind the bar.'),
    'sisters': ('The Three Sisters Inn', 'sisters', 'The last name takes Bendu back across Leyawiin.'),
    'caelia': ('A message for Mother', 'caelia', 'Caelia asks Bendu to pass her love to Perennia.'),
    'well': ('The courtyard well', 'well', 'Five hundred gold and the next orders await Bendu at Castle Skingrad.'),
    'duel': ('Broken Vows', 'duel', 'Beneath the house in Bruma, Bendu names Sithis and J’Ghasta answers with his fists.'),
    'waterfront': ('Back at the docks', 'waterfront', 'Bendu returns to the Waterfront to swim south.'),
    'bridge': ('Under the Old Bridge', 'bridge', 'The box holds five hundred gold and orders to find Shaleez.'),
    'mine': ('The Flooded Mine', 'mine', 'At dawn Bendu enters the mine where Shaleez has taken refuge.'),
    'shaleez': ('Across the flooded passage', 'shaleez', 'Bendu slips out of the water and approaches Shaleez by the fire.'),
    'return': ('Back to Blankenmarch', 'return', 'Bendu swims back through the flooded passage and heads south.'),
    'fisherman': ('Fisherman’s Rock', 'fisherman', 'The path descends toward the river.'),
    'redman': ('Fort Redman', 'redman', 'The fort stands between Bendu and the next orders.'),
    'coffin': ('A leaning coffin', 'coffin', 'The orders come with a schedule for Alval Uvani.'),
    'olavs': ('Fredas in Bruma', 'fredas', 'Alval’s schedule sends Bendu to Olav’s Tap and Tack.'),
    'alval': ('Sundas in Leyawiin', 'alval', 'Bendu tracks Alval through Leyawiin.'),
    'stump': ('The hollow stump', 'stump', 'The sixth set of orders sends Bendu north to Gnoll Mountain.'),
    'wildeye': ('Wildeye Stables', 'wildeye', 'The road leads northeast from Bruma at first light.'),
    'pines': ('Among the pines', 'pines', 'Bendu follows the rising ground east.'),
    'twodecker': ('Two Decker Camp', 'twodecker', 'The trail skirts the campsite.'),
    'pass': ('The pass', 'pass', 'Bendu turns south toward the eastern flank.'),
    'easterngate': ('Above the gate', 'easterngate', 'The climb turns west into scamp territory.'),
    'snowline': ('High in the Jeralls', 'snowline', 'The trail narrows above the valley.'),
    'gnoll': ('Gnoll Mountain', 'gnoll', 'Bendu closes in on Havilstein’s camp.'),
    'havilstein': ('The Coldest Sleep', 'havilstein', 'Redmaw guards Havilstein’s camp on Gnoll Mountain.'),
    'southbound': ('South from Muck Valley', 'southbound', 'The next drop lies deep inside Nornal.'),
    'ruins': ('Around the ruins', 'ruins', 'Bendu skirts the outer wall in search of a way in.'),
    'arch': ('The entrance to Nornal', 'arch', 'A stone door leads into the flooded ruins.'),
    'waterline': ('Below Nornal', 'waterline', 'The stone steps disappear into the water.'),
    'sunken': ('A sunken chest', 'sunken', 'Bendu dives beneath the arch and recovers the seventh set of orders.'),
    'lady': ('The Lucky Old Lady', 'lady', 'Ungolim waits near the statue in Bravil.'),
    'ungolim': ('The Speaker returns', 'lucien', 'Lucien confronts Bendu with the truth about the dead drops.'),
    'week': ('Seven days later', 'week', 'The Sanctuary is ready for the next message from Bravil.'),
    'stipend': ('The Listener’s share', 'paid', 'Arquen takes the message and pays Bendu 200 gold for the week.'),
    'petition': ('The first whisper', 'petition', 'In Bravil the Listener learns where to send a Speaker.'),
    'listener': ('The Listener', 'named', 'The Night Mother chooses Bendu and blesses the Blade of Woe.'),
    'bellamont': ('The confession', 'betrayal', 'Mathieu reveals his plan. Bendu strikes before Arquen falls.'),
    'crypt': ('Beneath the Lucky Old Lady', 'statue', 'Arquen’s prayer reveals the way into the crypt.'),
    'ritual': ('The Black Hand', 'ritual', 'Dressed as a Speaker, Bendu agrees to awaken the Night Mother.'),
    'speaker': ('Too late at Applewatch', 'speaker', 'Arquen gives Bendu the robes and rank of Speaker in Lucien’s place.'),
    'basement': ('Below the beacon', 'entry', 'The keeper’s key opens a cellar beneath the tower.'),
    'diary': ('The traitor’s diary', 'diary', 'Behind a second lock Bendu finds the evidence Lucien needs.'),
    'keeper': ('The night watch', 'beacon', 'At dusk Bendu climbs the lighthouse for the cellar key.'),
    'enilroth': ('The courier', 'delivery', 'Bendu watches the barrel at the pond before questioning Enilroth.'),
    'oak': ('The Great Oak', 'oak', 'Five hundred gold and a new set of orders await in Chorrol.'),
    'sands': ('The Sands of Resolve', 'sands', 'Bendu follows Celedaen on his northbound patrol.'),
    'inner': ('Leafrot Hollow', None, 'Beyond the study lies Celedaen’s patrol.'),
    'study': ('The wizard’s journal', 'hourglass', 'Celedaen has entrusted his life to an hourglass.'),
    'bank': ('The far bank', 'bank', 'Bendu sheds a spare cuirass for the climb.'),
    'river': ('First light', 'river', 'Bendu takes to the water on the way to Leafrot.'),
    'camp': ('A place to rest', 'camp', 'A last stop before the river crossing.'),
    'rock': ('The hollowed-out rock', 'hollow-rock', 'The first dead drop points to Leafrot Cave.'),
    'silencer': ('Silencer', 'silencer', 'Lucien promises Shadowmere and leaves the next orders at Hero Hill.'),
    'vigil': ('Telaendril', 'last-0250fc', 'One last vigil in the Sanctuary.'),
    'brothers': ('Old debts', 'last-0250fe', 'The path through the living quarters ends at Vicente.'),
    'practice': ('The training room', 'last-025746', 'Three more names in the hall where the family once trained together.'),
    'betrayal': ('An old friend', 'last-025050', 'Bendu returns through the well to find Ocheeva.'),
    'mandate': ('The Purification', 'mandate', 'Lucien demands the lives of the Cheydinhal family.'),
    'farragut': ('Of Secret and Shadow', 'fort', 'The road leads to Lucien’s refuge at Fort Farragut.'),
    'abbey': ('Through the abbey', 'hatch', 'The locked trapdoor leads beneath Fort Sutch.'),
    'west': ('Fort Sutch', 'fort', 'The road north leads to the abbey entrance.'),
    'clue': ('Bad Medicine', 'clue', 'Teinaava shares a way into Fort Sutch.'),
    'potion': ('Provisions', 'purchase', 'Bendu buys a weak potion of invisibility for 85 gold.'),
    'shadowhunt': ('Shadowhunt', 'shadowhunt', 'Ocheeva awards the enchanted bow and hands over Roderick’s poison.'),
    'gardens': ('Elven Gardens', 'hard', 'Bendu picks the lock to Lorkmir’s house.'),
    'faelian': ('A private visit', 'faelian', 'Bendu waits for Faelian inside the house.'),
    'augusta': ('The innkeeper', 'clue-02f878', 'Voice of the Emperor persuades Augusta to share what she knows.'),
    'atraena': ('Atraena’s secret', 'clue-02f879', 'Atraena points Bendu toward Lorkmir’s house.'),
    'talos': ('The Tiber Septim Hotel', 'hotel', 'Bendu seeks information about Faelian.'),
    'payment': ('Eliminator', 'eliminator', 'Vicente awards Cruelty’s Heart. Bendu declines his offer of vampirism.'),
    'orders': ('Ocheeva’s orders', 'orders', 'The Lonely Wanderer begins.'),
    'antidote': ('The antidote', 'antidote', 'Motierre wakes in the undercroft and joins Bendu.'),
    'escort': ('Safe at the Gray Mare', 'safe', 'The two reach the inn alive.'),
    'witness': ('A convincing death', 'briefing', 'Hides-His-Heart witnesses the ruse and survives.'),
    'chorrol': ('The Assassinated Man', 'house', 'Bendu reaches Motierre’s house with the blade and antidote.'),
    'scales': ('The Scales of Pitiless Justice', 'scales', 'Vicente awards the Scales and sends Bendu to Chorrol.'),
    'prison': ('Past the guards', 'prison', 'The prison cells lie ahead.'),
    'dreth': ('An old acquaintance', 'dreth', 'Bendu kills Valen Dreth and escapes without killing a guard.'),
    'drain': ('The prison sewer', 'sewer', 'The sewer key opens the way back beneath the prison.'),
    'sewers': ('Behind the gate', 'gate', 'Bendu picks the lock on the sewer gate.'),
    'crossing': ('Into the dungeon', None, 'Bendu reaches the Imperial Prison.'),
    'sufferthorn': ('A promotion', 'sufferthorn', 'Bendu earns Sufferthorn, the rank of Slayer and a sewer key.'),
    'accident': ('Loose fastenings', 'fastenings', 'The mounted head falls. Gromm survives.'),
    'offer': ('Accidents Happen', 'accident', 'Vicente names Baenlin as the next target.'),
    'cellar': ('Back in Bruma', None, 'Bendu scouts the cellar entrance.'),
    'recruitment': ('A visitor in Bruma', 'visitor', 'Lucien offers the Blade of Woe.'),
    'road': ('Along the Green Road', None, 'From Bay Roan Stables to the Inn of Ill Omen on foot.'),
    'rufio': ('The second visit', 'password', 'After Rufio’s death Lucien reveals the password.'),
    'sanctuary': ('The color of night', 'riddle', 'The Black Door opens. Ocheeva welcomes Bendu to the family.'),
    'family': ('A Watery Grave', 'first-contract', 'Vicente offers the first Sanctuary contract.'),
    'boarding': ('Among the cargo', 'crate', 'Bendu hides in a crate bound for the Marie Elena.'),
    'captain': ('The captain’s cabin', 'captain', 'The journal records the captain’s death and Bendu escapes.'),
    'report': ('The Black Band', 'black-band', 'Vicente rewards the kill. Blood of the Damned begins.'),
}


def publish(out, chapters, source, *, directories=None, title='Dark Brotherhood', failures=()):
    catalog = {'Main quest': MAIN_SCENES, 'Dark Brotherhood': SCENES, 'Fighters Guild': FIGHTERS_SCENES}[title]
    historical_level = 0 if title == 'Main quest' else -100
    heading = escape(title)
    previous = digest(source)
    rows = []
    scenes = []
    for name, expected in chapters.items():
        directory = directories[name] if directories else out / name
        if not rows or directory.parent != last_run:
            scenes.append(f'<h3>Run · {escape(directory.parent.name)}</h3>')
            last_run = directory.parent
        info = json.loads((directory / 'verified.json').read_text())
        if info['chapter'] != name or info['input_sha256'] != previous:
            raise ValueError(f'Broken input chain at {name}')
        events = [json.loads(line) for line in (directory / 'events.jsonl').read_text().splitlines()]
        loads = [e for e in events if e['event'] == 'load-complete']
        if len(loads) != 1 or loads[0]['save_sha256'] != previous:
            raise ValueError(f'Unexpected load at {name}')
        saves = [e for e in events if e['event'] == 'save-complete' and Path(e['save']).stem != 'Autosave']
        if not expected or [Path(e['save']).stem for e in saves] != expected:
            raise ValueError(f'Unexpected saves at {name}')
        for event in saves:
            path = Path(event['save']).resolve()
            if not path.is_relative_to(directory / 'userdata') or digest(path) != event['save_sha256']:
                raise ValueError(f'Checkpoint changed at {name}')
        previous = info['sha256']
        if previous != saves[-1]['save_sha256'] or (directory / info['save']).resolve() != path:
            raise ValueError(f'Broken output chain at {name}')
        level = int(info.get('difficulty', historical_level))
        rows.append(dict(chapter=name, run=directory.parent.name, difficulty=level, input_sha256=info['input_sha256'], sha256=previous, saves=expected))
        title, image, caption = catalog[name]
        scenes.append(f'<section><small>{len(rows):02} / {escape(name)} · Difficulty {level}</small><h2>{escape(title)}</h2>')
        if image:
            scenes.extend(['<img src="data:image/png;base64,', directory / (image + '.png'), f'" alt="{escape(title)}">'])
        scenes.append(f'<p>{escape(caption)}</p><details><summary>{escape(" · ".join(expected))}</summary>'
                      f'<code>SHA-256 {previous}</code></details></section>')
    count = sum(len(entry['saves']) for entry in rows)
    runs = len({d.parent for d in directories.values()}) if directories else 1
    scope = f'{runs} linked runs' if runs > 1 else '1 run'
    page = f"""<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>{heading} | Unattended playthrough</title>
<style>
body{{max-width:920px;padding:4vw;margin:auto;background:#171414;color:#eee6db;font:19px/1.55 Georgia,serif}}
h1,h2{{margin:.2em 0 .6em;font-weight:normal}}h1{{font-size:clamp(36px,6vw,65px)}}
section{{margin-top:2em;padding-top:1.5em;border-top:1px solid #60463d}}
small,summary,code{{font:14px/1.5 monospace;color:#dfb788;overflow-wrap:anywhere}}
small{{letter-spacing:.15em;text-transform:uppercase}}summary{{cursor:pointer}}img{{width:100%;display:block}}
</style><main><small>Oblivion · Bendu Olo</small><h1>{heading}</h1>
<p>{len(rows)} verified chapters · {count} checkpoints · {scope} · {len(failures)} recorded failed attempts</p>
"""
    # Keep one screenshot in memory at a time and never expose a partial journal.
    with TemporaryDirectory(dir=out) as staging:
        temporary = Path(staging) / 'index.html'
        with temporary.open('w', encoding='utf-8') as stream:
            stream.write(page)
            for part in scenes:
                if isinstance(part, Path):
                    stream.write(base64.b64encode(part.read_bytes()).decode('ascii'))
                else:
                    stream.write(part)
            stream.write('</main></html>')
        temporary.replace(out / 'index.html')
    (out / 'results.json').write_text(json.dumps(dict(passed=True, runs=runs, chapters=rows, failures=failures), indent=2) + '\n')


def combine(out, runs, source, chapters, *, title='Dark Brotherhood'):
    """Require contiguous chapter names in the supplied run order and recheck every hash."""
    selected = {}
    failures = []
    for run in runs:
        progress = run / 'progress.json'
        if progress.is_file():
            for failure in json.loads(progress.read_text())['failures']:
                evidence = os.path.relpath(run / failure['evidence'], out)
                if 'superseded' in failure:
                    failure['superseded'] = os.path.relpath(run / failure['superseded'], out)
                failures.append(dict(failure, run=run.name, evidence=evidence))
        for name in chapters:
            if (run / name / 'verified.json').is_file():
                if name in selected:
                    raise ValueError(f'Duplicate chapter {name}')
                selected[name] = run / name
    if not selected:
        raise ValueError('No verified chapters')
    names = list(chapters)
    first = names.index(next(iter(selected)))
    if list(selected) != names[first:first + len(selected)]:
        raise ValueError('Missing or out-of-order chapters')
    out.mkdir(parents=True)
    publish(out, {n: chapters[n] for n in selected}, source, directories=selected, title=title, failures=failures)


if __name__ == '__main__':
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--campaign', choices=['brotherhood', 'main', 'fighters'], default='brotherhood')
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--seed', type=Path, required=True)
    parser.add_argument('runs', nargs='+', type=Path)
    args = parser.parse_args()
    if args.campaign == 'main':
        from run_main_quest import CHAPTERS
        title = 'Main quest'
    elif args.campaign == 'fighters':
        from run_fighters_guild import CHAPTERS
        title = 'Fighters Guild'
    else:
        from run_dark_brotherhood import CHAPTERS
        title = 'Dark Brotherhood'
    combine(args.output.resolve(), [run.resolve(strict=True) for run in args.runs],
            args.seed, {name: chapter[1] for name, chapter in CHAPTERS.items()}, title=title)
