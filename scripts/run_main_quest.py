"""Play the main quest from Bendu's earned Imperial City sewer exit."""
import json
import math
from pathlib import Path
import re
import time

from oblivion_campaign_map import travel
from oblivion_campaign_runtime import DATA, FORM, ROOT, run_course, verified_states
from verify_kvatch_gate_closure import fame, verify_events
from verify_kvatch_plaza_clearance import ATTACKERS, SAVLIAN
from verify_weynon_amulet_handoff import AMULET, DELIVER, FIND_HEIR, HOUSE, count, form, require


def weynon(g):
    player = g.wait(0, r'Course player ICPrisonSewerExit01 \(([^)]+)\)', 180)
    time.sleep(4)
    g.shot('shore')
    retreat = route('shore-retreat')
    position = tuple(float(value) for value in player[1].split(','))
    if math.dist(position, retreat[0]) < 100:
        # This approach save is still within combat range. Climb inland
        # before opening the map so the ordinary travel restriction applies.
        for x, y, z in retreat[1:]:
            g.move(f'trek {x} {y} {z}', 55)
        g.rest(1)
    # The elapsed journey can uncover A Door in Niben Bay before play resumes.
    travel(g, 'Weynon Priory', arrival_notice=f'setstage quest={FORM}0133bf stage=10')
    # A door's origin is above the floor. Walk into activation range using the
    # same pathfinding and activation command as a conversation.
    pos = g.move('talk 02461d', 60)
    g.wait(pos, 'result=teleport ref=' + FORM + '02461d')
    g.wait(pos, 'Course player WeynonPrioryHouse ', 90)
    g.walk([(-34,-94,-476), (-30,148,-278), (11,216,-278), (169,214,-152),
            (318,205,-152), (265,17,-152), (264,-177,-150), (268,-286,-152), (258,-450,-152)])
    g.save('BeforeJauffre')
    pos = g.move('talk 01cb98', 45)
    g.dialogue(pos, '01dc8a')
    for answer in ('092d81', '01e74a', '01e74b', '092d85', '01e74f', '01e74c', '01e74e'):
        g.key('1')
        g.dialogue(pos, answer)
        if answer == '01e74a':
            g.shot('amulet')
    g.shot('heir')
    g.click(988,655)
    time.sleep(1)
    g.save('Delivered')


def camp(g):
    g.wait(0, 'Course player WeynonPrioryHouse ', 180)
    g.walk([(270,-250,-150), (320,15,-152), (318,205,-152), (169,214,-152),
            (11,216,-278), (-30,148,-278), (-34,-94,-476), (-35,-256,-476)])
    pos = g.move('use 0260e5')
    g.wait(pos, 'Course player WeynonPrioryExterior ', 90)
    time.sleep(3)
    g.rest(1)
    travel(g, 'Kvatch')
    g.dialogue(pos, '032d3d')
    g.shot('refugee')
    for answer in ('032d41', '032d42', '05d2cc'):
        g.key('1')
        g.dialogue(pos, answer)
    g.click(988,655)
    time.sleep(2)
    g.save('Camp')


def route(name):
    return json.loads((DATA / 'main_quest_paths.json').read_text())[name]


def climb(g):
    g.wait(0, 'Course player KvatchEncampment ', 180)
    g.walk(route('kvatch'))
    g.shot('hill')
    g.save('Hill')


def barricade(g):
    g.wait(0, 'Course player kvatchStrongHold ', 180)
    greeting = re.compile('Native dialogue menu: .*info=' + FORM + '024853')
    pos = g.mark()
    for step in ('step -145332 -20078 11300', 'step -145174 -20082 11313'):
        g.move(step, interrupt=greeting)
        if greeting.search(g.since(pos)):
            break
    g.dialogue(pos, '024853')
    g.key('2')
    g.dialogue(pos, '098143')
    g.shot('topics')
    g.click(939,458)
    g.dialogue(pos, '01e8aa')
    g.shot('martin')
    g.click(939,410)
    g.dialogue(pos, '098144')
    g.key('1')
    g.dialogue(pos, '028030')
    g.shot('savlian')
    g.click(988,655)
    time.sleep(1)
    g.save('Barricade')


def gate(g):
    g.wait(0, 'Course player kvatchStrongHold ', 180)
    g.walk(route('gate'))
    g.move('aim 01e8a3 175')
    g.shot('gate')
    g.save('AtGate')
    pos = g.move('use 01e8a3')
    g.wait(pos, 'result=teleport ref=' + FORM + '01e8a3')
    g.wait(pos, 'Course player OblivionMQKvatchEntrance ', 90)
    g.save('InsideGate')


ILEND = re.compile(f'Native dialogue menu: actor={FORM}098138 info={FORM}09811c ')


def bridge_step(g, point):
    command = 'step ' + ' '.join(map(str, point))
    pos = g.move(command, interrupt=ILEND)
    if ILEND.search(g.since(pos)):
        # Send Ilend to reinforce the barricade, then finish the interrupted step.
        g.dialogue(pos, '09811c')
        g.key('1')
        g.dialogue(pos, '098154')
        g.key('1')
        g.dialogue(pos, '1778cf')
        g.shot('ilend')
        g.click(988, 655)
        time.sleep(1)
        g.move(command)
    return pos


def march(g, points):
    # Keep moving past the scamps on the open trail. Cast Minor Heal
    # between strides when hurt, leaving enough time for the cast animation.
    last_heal = 0
    for point in points:
        pos = bridge_step(g, point)
        health = re.findall(r'Course player .* hp=([0-9.]+)', g.since(pos))
        if health and float(health[-1]) < 100 and time.monotonic() - last_heal > 3:
            g.x('keydown', 'c', 'sleep', '.29', 'keyup', 'c')
            last_heal = time.monotonic()


def deadlands(g):
    g.wait(0, 'Course player OblivionMQKvatchEntrance ', 180)
    g.shot('deadlands')
    points = route('deadlands')
    march(g, points[:38])
    g.shot('bridge')
    g.save('Bridge')
    march(g, points[38:76])
    g.save('Slope')


def blood_feast(g):
    g.wait(0, 'Course player ', 180)
    # Enemies from the bridge can catch up on the slope. Fight back
    # when struck instead of trying to heal through a group attack.
    defensive_walk(g, route('deadlands')[76:])
    g.shot('tower')
    pos = g.move('use 0220a0')
    g.wait(pos, 'result=teleport ref=' + FORM + '0220a0')
    g.wait(pos, 'Course player OblivionMqKvatchCitadel ', 90)
    g.save('Feast')


def cross(g, ref, cell):
    pos = g.move('use ' + ref)
    g.wait(pos, 'result=teleport ref=' + FORM + ref)
    g.wait(pos, 'Course player ' + cell + ' ', 90)


def corridors(g):
    g.wait(0, 'Course player OblivionMqKvatchCitadel ', 180)
    time.sleep(4)
    g.rest(1)
    g.walk(route('hall'))
    cross(g, '01d126', 'OblivionMqKvatchCitadelHall01')
    g.shot('corridor')
    g.walk(route('corridor')[:5])
    g.walk([(752,1276,515)])
    pos = g.move('aim 093ee0 -125')
    g.key('space')
    g.wait(pos, 'result=animated ref=' + FORM + '093ee0')
    time.sleep(1.5)
    g.walk(route('corridor')[5:])
    cross(g, '093edf', 'OblivionMqKvatchCitadel')
    g.save('Landing')


def ascent(g):
    g.wait(0, 'Course player OblivionMqKvatchCitadel ', 180)
    time.sleep(4)
    g.walk(route('citadel'))
    cross(g, '01d580', 'OblivionMqKvatchCitadelHall02')
    march(g, route('ascent'))
    cross(g, '085fa5', '')
    g.shot('crossing')
    g.save('HighBridge')
    g.walk(route('crossing'))
    cross(g, '033b64', 'OblivionMqKvatchSmallTower01')
    g.save('Reaper')


def keeper(g):
    g.wait(0, 'Course player OblivionMqKvatchSmallTower01 ', 180)
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
        time.sleep(1)
    greeting = re.compile('Native dialogue menu: .*info=' + FORM + '098145')
    for point in [(143,-320,1524), (253,-239,1576), (333,-92,1668), (368,10,1732), (337,145,1826)]:
        g.move('step ' + ' '.join(map(str, point)), interrupt=greeting)
        if greeting.search(g.since(pos)):
            break
    g.dialogue(pos, '098145')
    g.shot('keeper')
    g.click(988,655)
    # Stay on the outer edge of the spiral so the Keeper cannot pin us
    # against the lip of the upper platform.
    g.walk([(337,145,1826), (291,228,1894), (242,302,1952)])
    g.kill('0878d5', 58, reach=132)
    time.sleep(1)
    g.save('KeeperDefeated')


def key(g):
    g.wait(0, 'Course player OblivionMqKvatchSmallTower01 ', 180)
    g.walk([(14,334,2012), (-3,109,2001)])
    pos = g.move('use 0878d3')
    g.dialogue(pos, '089938')
    g.shot('menien')
    g.click(988,655)
    time.sleep(1)
    pos = g.move('use 0878d5')
    time.sleep(1)
    g.shot('loot')
    g.click(665,487)
    g.wait(pos, 'inventory add event: item=' + FORM + '093ef5', 5)
    g.click(1082,638)
    g.wait(pos, 'setstage quest=' + FORM + '0224d8 stage=40')
    time.sleep(1)
    g.save('KeeperKey')


def backtrack(g):
    g.wait(0, 'Course player OblivionMqKvatchSmallTower01 ', 180)
    time.sleep(4)
    g.rest(1)
    g.walk(route('descent'))
    cross(g, '033b6f', '')
    g.walk(route('return'))
    g.shot('back')
    cross(g, '033b67', 'OblivionMqKvatchCitadelHall02')
    g.save('Back')


def unlock(g):
    g.wait(0, 'Course player OblivionMqKvatchCitadelHall02 ', 180)
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
        time.sleep(.8)
    g.kill('08daa8', 48)
    # The second scamp sometimes stays behind the blood fountain.
    points = route('locked')
    attack = re.compile('melee hit committed: actor=' + FORM + '08daa7 .*victim=dynamic:player')
    while len(points) > 2 and not attack.search(g.since(0)):
        g.move('step ' + ' '.join(map(str, points[0])), interrupt=attack)
        if attack.search(g.since(0)):
            break
        points = points[1:]
    g.kill('08daa7', 48)
    time.sleep(1)
    march(g, points)
    pos = g.move('use 085f69')
    g.wait(pos, 'result=animated ref=' + FORM + '085f69')
    time.sleep(1.4)
    g.shot('unlocked')
    march(g, route('ramp'))
    cross(g, '085fa4', 'OblivionMqKvatchCitadel')
    g.save('Ramp')


def summit(g):
    g.wait(0, 'Course player OblivionMqKvatchCitadel ', 180)
    g.walk(route('lift'))
    cross(g, '0c529f', 'OblivionMqKvatchCitadel')
    g.shot('lift')
    g.walk(route('summit'))
    cross(g, '01daa4', 'OblivionMqKvatchCitadelLord')
    g.save('Summit')


def stone(g):
    g.wait(0, 'Course player OblivionMqKvatchCitadelLord ', 180)
    time.sleep(4)
    g.rest(1)
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
        time.sleep(.8)
    g.walk(route('sigillum'))
    g.kill('093ef8', 58)
    # A guard who has descended to the eastern gallery will lure us off
    # the upper walkway if we charge him from the stone.
    pos = g.move('locate 093ef7')
    location = g.wait(pos, r'Course location \w+ \([-.0-9]+, [-.0-9]+, ([-.0-9]+)')
    if float(location[1]) < 0:
        east = [[-x, y, z] for x, y, z in route('sigillum')[-1:-5:-1]]
        g.walk(east)
        g.kill('093ef7', 58)
        g.walk(east[::-1])
        g.walk(route('sigillum')[-1:])
        g.walk(route('stone'))
    else:
        g.walk(route('stone'))
        g.kill('093ef7', 58)
    time.sleep(2)
    g.key('f')
    g.walk([(47, -313, 236), (10, -200, 236)])
    g.move('focus 032d44 0 75')
    g.shot('stone')
    g.save('Stone')


def close_gate(g):
    g.wait(0, 'Course player OblivionMqKvatchCitadelLord ', 180)
    time.sleep(4)
    pos = g.move('use 032d44')
    g.wait(pos, 'setstage quest=' + FORM + '0224d8 stage=50', 100)
    time.sleep(5)
    g.shot('collapse')
    g.save('GateClosed')


def counterattack(g):
    g.wait(0, 'Course player kvatchStrongHold ', 180)
    time.sleep(2)
    g.save('GateReloaded')
    points = route('gate')
    g.walk(points[8:13][::-1])
    pos = g.move('talk 028a7a', 55)
    g.dialogue(pos, '01e8a7')
    g.key('1')
    g.dialogue(pos, '01e8ac')
    g.shot('march')
    g.click(988, 655)
    time.sleep(1)
    g.save('March')
    g.move('trek -144900 -19144 11301', 40)
    g.walk(points[8:] + [[-144859, -16208, 11424], [-144860, -15955, 11460]])
    g.wait(pos, 'setstage quest=' + FORM + '0224d8 stage=65', 45)
    cross(g, '0147db', 'KvatchEntranceGate')
    g.shot('plaza')
    g.save('Plaza')


def fight_with_allies(g, actor, height=58, *, timeout=18, reach=96):
    # Stop closing in as soon as an ally defeats the target.
    death = re.compile(r'native death callback: .*actor=' + re.escape(actor) + ' killer=')
    for attempt in range(16):
        if death.search(g.since(0)):
            return
        if attempt in (1, 4, 8):
            # A hit can interrupt drawing the weapon after dialogue.
            pos = g.move('stance')
            if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
                g.key('f')
                time.sleep(.8)
        g.move(f'focus {actor[-6:]} {height} {reach}', timeout, interrupt=death)
        if death.search(g.since(0)):
            return
        g.x('mousedown', 1, 'sleep', '.62', 'mouseup', 1, 'sleep', '.65')
    g.wait(0, death, 3)


def plaza(g):
    g.wait(0, 'Course player KvatchEntranceGate ', 180)
    pos = g.move('talk 028a7a', 40)
    g.dialogue(pos, '028003')
    g.click(988, 655)
    time.sleep(1)
    g.key('f')
    g.walk(route('plaza')[:6])
    g.shot('battle')
    g.walk(route('plaza')[6:9])
    # Any surviving patrol can have moved. Clear the street before
    # ascending the ramp, then the parapet before climbing to the roof.
    street, parapet, roof = [], [], []
    for actor in reversed(ATTACKERS):
        if f'actor={actor} killer=' in g.since(0):
            continue
        pos = g.move('locate ' + actor[-6:])
        loc = g.wait(pos, r'Course location \w+ \(([-.0-9]+), [-.0-9]+, ([-.0-9]+)')
        x, z = float(loc[1]), float(loc[2])
        if z > 11850:
            roof.append(actor)
        elif x < -145200 or (x < -145000 and z > 11650):
            parapet.append(actor)
        else:
            street.append(actor)

    def clear(group):
        for actor in group:
            death = re.compile(r'native death callback: .*actor=' + re.escape(actor) + ' killer=')
            if not death.search(g.since(0)):
                g.move(f'approach {actor[-6:]}', 40, interrupt=death)
                fight_with_allies(g, actor)

    clear(street)
    if any(f'actor={actor} killer=' not in g.since(0) for actor in parapet + roof):
        if street:
            g.move('trek -144921 -13287 11516', 40)
        g.walk(route('plaza')[9:])
        clear(parapet)
    if any(f'actor={actor} killer=' not in g.since(0) for actor in roof):
        g.move('trek -145563 -13120 11709', 40)
        g.walk(route('roof'))
        clear(roof)
    g.wait(0, 'setstage quest=' + FORM + '0224d8 stage=80', 100)
    g.key('f')
    # Savlian can be knocked unconscious again just before the last kill.
    mark = g.mark()
    trace = g.since(0)
    recovered = 'essential recovery completed: actor=' + SAVLIAN + ' phase=0'
    if trace.rfind('recovery body admitted: actor=' + SAVLIAN + ' state=4') > trace.rfind(recovered):
        g.wait(mark, recovered, 60)
    g.shot('cleared')
    g.save('Cleared')


def chapel(g):
    def descend(pos):
        # Savlian can meet us on the parapet even after the fight ends.
        player = g.wait(pos, r'Course player KvatchEntranceGate \(([-.0-9]+), ([-.0-9]+), ([-.0-9]+)', 180)
        x, y, z = map(float, player.groups())
        if z > 11850:
            g.walk(route('roof')[2::-1] + route('plaza')[10:7:-1])
        elif math.hypot(x + 145563, y + 13120) < 320 and z > 11650:
            g.walk(route('plaza')[11:7:-1])

    descend(0)
    time.sleep(2)
    pos = g.move('talk 028a7a', 65)
    g.dialogue(pos, '024851')
    g.click(988, 655)
    time.sleep(1)
    g.save('Survivors')
    descend(g.mark())
    pos = g.move('talk 07214e', 65)
    g.wait(pos, 'Course player KvatchChapelofAkatosh ', 90)
    g.shot('chapel')
    g.save('Chapel')


def martin(g):
    g.wait(0, 'Course player KvatchChapelofAkatosh ', 180)
    pos = g.move('talk 01e745', 45)
    g.dialogue(pos, '092a6e')
    for key, answer in [('2', '082dc8'), ('1', '082dc5'), ('1', '082dc9'), ('1', '01e8d4'),
                        ('2', '092268'), ('1', '092269'), ('1', '01e8d7')]:
        g.key(key)
        g.dialogue(pos, answer)
    g.shot('martin')
    g.click(988, 655)
    time.sleep(1)
    g.save('Martin')
    # Savlian can still be crossing the plaza when Martin agrees to leave.
    pos = g.move('locate 028a7a')
    if g.wait(pos, r'Course location (\w*) ')[1] != 'KvatchChapelofAkatosh':
        g.wait(pos, 'actor=' + FORM + '028a7a package=' + FORM + '024859 .*reason=door-transition-complete', 120)
    pos = g.move('talk 028a7a', 45)
    g.dialogue(pos, '028865')
    g.shot('victory')
    g.click(988, 655)
    time.sleep(1)
    g.save('SiegeWon')


def escort(g):
    start = g.wait(0, r'Course player KvatchChapelofAkatosh \([-.0-9]+, [-.0-9]+, ([-.0-9]+)', 180)
    time.sleep(3)
    if float(start[1]) < -1200:
        # The undercroft stairs rise away from the front door.
        g.walk([(7, 66, -1386), (282, 83, -1252), (497, 87, -1150), (603, 90, -1152),
                (563, 238, -1152), (417, 257, -1152), (329, 222, -1152), (197, 231, -1108),
                (88, 242, -1108), (-25, 265, -1108), (-106, 165, -1108), (-136, 43, -1108)])
    # Martin can still be on the other side when the player's cell finishes loading.
    followed = 'actor=' + FORM + '01e745 package=' + FORM + '01e8d8 .*reason=door-transition-complete'
    pos = g.move('talk 02a297', 45)
    g.wait(pos, 'Course player KvatchEntranceGate ', 90)
    g.wait(pos, followed, 120)
    g.save('OutsideChapel')
    pos = g.move('talk 07214f', 80)
    g.wait(pos, 'Course player KvatchOblivionGateNEW ', 90)
    g.wait(pos, followed, 120)
    g.move('aim 01e745 60')
    g.shot('escort')
    g.save('CityExit')
    travel(g, 'Weynon Priory')
    g.wait(pos, 'setstage quest=' + FORM + '01e726 stage=7', 30)
    g.save('Return')


def check_escort(state, name):
    player = state['player']
    cells = {'OutsideChapel': 0x71F8C, 'CityExit': 0x14766, 'Return': 0xF32B}
    require(player['cell'] == form(cells[name]) and player['actor_values']['health.current'] > 0,
            'Unexpected escort location or health')
    martin = next(a for a in state['actor_ai'] if a['actor'] == form(0x1E745))
    require(martin['target'] == player['reference'] and martin['cell'] == player['cell'],
            'Lost Martin during the escort')
    quests = {q['quest']: q for q in state['quests']}
    require(quests[form(0x224D8)]['stage'] == 100 and quests[FIND_HEIR]['stage'] == 60
            and quests[form(0x1E726)]['completed_stages'] == ([5, 7] if name == 'Return' else [5]),
            'Unexpected quest progress during escort')


def defend_priory(g):
    g.wait(0, 'Course player ', 180)
    g.dialogue(0, '01ee23')
    for info in ('01ee29', '01ee28', '01ee2a'):
        g.key('1')
        g.dialogue(0, info)
    g.shot('warning')
    g.click(988, 655)
    time.sleep(1)
    g.key('f')
    time.sleep(1)
    fight_with_allies(g, form(0x1E90F))
    g.key('f')
    g.walk([(-56984, 86345, 13356), (-56884, 86604, 13387), (-56661, 86684, 13427),
            (-56358, 86700, 13543), (-56112, 86810, 13571), (-55919, 86997, 13537)])
    pos = g.move('talk 01de21', 35)
    g.wait(pos, 'Course player WeynonPrioryChapel ', 90)
    g.shot('defense')
    g.dialogue(pos, '01ee25')
    g.key('1')
    g.dialogue(pos, '01ee2b')
    g.click(988, 655)
    time.sleep(1)
    g.save('Defended')


def check_priory(state):
    quests = {q['quest']: q for q in state['quests']}
    require(quests[FIND_HEIR]['completed_stages'] == [10, 40, 50, 60, 100]
            and not quests[FIND_HEIR]['running']
            and quests[form(0x1E726)]['completed_stages'] == [5, 7, 10, 20],
            'Incomplete warning or chapel defense')
    require({form(0x1EE2A), form(0x1EE2B)} <= set(state['spoken_dialogue_infos']),
            'Missing Eronor or Jauffre conversation')
    life = {a['actor']: a['phase'] for a in state['native_actor_life']}
    require(state['player']['cell'] == form(0x260DE) and life[form(0x1CB98)] == life[form(0x1E745)] == 0
            and all(life[form(i)] == 1 for i in (0x1E90F, 0x1EE21, 0x1E90C)), 'Unexpected priory casualties')


def amulet(g):
    g.wait(0, 'Course player WeynonPrioryChapel ', 180)
    pos = g.move('talk 0260e9')
    g.wait(pos, 'Course player WeynonPrioryExterior ', 90)
    pos = g.move('talk 02461d', 45)
    g.wait(pos, 'Course player WeynonPrioryHouse ', 90)
    g.wait(pos, 'setstage quest=' + FORM + '01e726 stage=27', 90)
    greeting = re.compile('Native dialogue menu: .*info=' + FORM + '090b4f')
    for x, y, z in [(-34, -94, -476), (-30, 148, -278), (11, 216, -278), (169, 214, -152),
                    (318, 205, -152), (390, 132, -152), (486, 130, -152), (488, 211, -152),
                    (488, 265, -152), (488, 350, -152), (370, 424, -152)]:
        if greeting.search(g.since(pos)):
            break
        g.move(f'step {x} {y} {z}', interrupt=greeting)
    g.dialogue(pos, '090b4f')
    g.key('1')
    g.dialogue(pos, '01ee2d')
    g.key('1')
    g.dialogue(pos, '01ee2e')
    g.shot('amulet')
    g.click(988, 655)
    # Martin can still be in the courtyard when Jauffre finishes speaking.
    for actor, package in [('01e745', '064c4b'), ('01cb98', '01ee32')]:
        g.wait(pos, 'actor=' + FORM + actor + ' package=' + FORM + package + ' .*reason=intent-resolved', 90)
    g.wait(pos, 'actor=' + FORM + '01e745 package=' + FORM + '064c4b .*reason=destination-reached', 120)
    g.save('TempleBound')


def temple_road(g):
    g.wait(0, 'Course player WeynonPrioryHouse ', 180)
    # Brother Piner can start his overnight sleep package in the cabinet doorway.
    # His morning schedule takes him out of the room.
    pos = g.move('locate 01cb97')
    loc = g.wait(pos, r'Course location (\w*) \(([-.0-9]+), ([-.0-9]+)')
    if loc[1] == 'WeynonPrioryHouse' and math.dist((float(loc[2]), float(loc[3])), (488, 265)) < 110:
        pos = g.move('clock')
        hour = int(g.wait(pos, r'Course hour (\d+)')[1])
        g.rest((7 - hour) % 24 or 1)
    g.walk([(480, 385, -152), (488, 254, -152), (488, 157, -152), (321, 202, -152),
            (169, 214, -152), (11, 216, -278), (-30, 148, -278), (-34, -94, -476), (-35, -256, -476)])
    pos = g.mark()
    cross(g, '0260e5', 'WeynonPrioryExterior')
    # Jauffre follows Martin. Opening the map at the door can pause
    # the second transition and leave Jauffre behind in the priory.
    for actor, package in [('01e745', '064c4b'), ('01cb98', '01ee32')]:
        g.wait(pos, 'actor=' + FORM + actor + ' package=' + FORM + package + ' .*reason=door-transition-complete', 90)
    travel(g, 'Cloud Ruler Temple')
    time.sleep(4)
    g.shot('temple')
    g.save('TempleArrival')


def check_party(state, name):
    player = state['player']
    cell = form(0x260DF if name == 'TempleBound' else 0x44AD)
    quest = next(q for q in state['quests'] if q['quest'] == form(0x1E726))
    require(quest['running'] and quest['completed_stages'] == [5, 7, 10, 20, 27, 30]
            and form(0x1EE2E) in state['spoken_dialogue_infos'], 'Missing report of the stolen amulet')
    actors = {a['actor']: a for a in state['actor_ai']}
    martin, jauffre = actors[form(0x1E745)], actors[form(0x1CB98)]
    require(player['cell'] == martin['cell'] == jauffre['cell'] == cell
            and martin['target'] == player['reference'] and jauffre['target'] == form(0x1E745),
            'The escort party separated')


def welcome(g):
    g.wait(0, 'Course player CloudRulerTempleExterior02 ', 180)
    # Cyrus must be at his post before the 30-second greeting timer starts.
    pos = g.move('locate 03759d')
    loc = g.wait(pos, r'Course location (\w*) \(([-.0-9]+), ([-.0-9]+)')
    if not loc[1].startswith('CloudRulerTempleExterior') or math.dist(
            (float(loc[2]), float(loc[3])), (14528, 162432)) > 200:
        g.rest(1)
    steps = route('temple')
    stage = 'setstage quest=' + FORM + '01e726 stage='
    # Stand aside so Jauffre can reach the gate before the greeting times out.
    g.walk(steps[:7])
    g.wait(0, stage + '35', 45)
    g.shot('gates')
    # Give Jauffre time to take his post before Cyrus calls down from the gate.
    g.rest(1)
    g.wait(0, stage + '36', 90)
    g.wait(0, stage + '40', 150)
    g.walk(steps[7:-1])
    g.wait(0, stage + '41', 120)
    g.walk(steps[-1:])
    g.move('aim 01e745 60')
    g.wait(0, stage + '43', 120)
    g.shot('speech')
    g.wait(0, stage + '45', 120)
    g.dialogue(0, '01efe0')
    g.key('1')
    g.dialogue(0, '01efe1')
    g.key('1')
    g.dialogue(0, '01efe2')
    g.click(988, 655)
    time.sleep(1)
    g.save('Reception')


def check_reception(state):
    quests = {q['quest']: q for q in state['quests']}
    priory = quests[form(0x1E726)]
    require(not priory['running'] and priory['stage'] == 100 and priory['completed_stages'] ==
            [5, 7, 10, 20, 27, 30, 35, 36, 40, 41, 42, 43, 44, 45, 50, 100], 'Incomplete reception')
    require(state['player']['cell'] == form(0x44AD) and form(0x1EFE2) in state['spoken_dialogue_infos']
            and quests[form(0x1E727)]['stage'] == 10, 'Missing handoff to the Path of Dawn')


def briefing(g):
    g.wait(0, 'Course player CloudRulerTempleExterior02 ', 180)
    pos = g.move('talk 01cb98', 45)
    g.dialogue(pos, '037cea')
    g.key('2')
    g.dialogue(pos, '037cf1')
    g.shot('blades')
    g.click(939, 410)
    g.dialogue(pos, '01efe3')
    g.shot('briefing')
    g.click(988, 655)
    time.sleep(1)
    g.save('Dawn')


def boarding_house(g):
    g.wait(0, 'Course player CloudRulerTempleExterior(02)? ', 180)
    time.sleep(4)
    travel(g, 'Imperial City Elven Gardens District')
    g.walk([(23973, 71543, 3321), (24090, 71369, 3331), (24210, 71179, 3333),
            (24374, 70911, 3539), (24661, 70834, 3535), (24800, 70603, 3534),
            (24917, 70412, 3534), (25059, 70173, 3534), (25400, 70224, 3536), (25435, 70377, 3536)])
    cross(g, '02c3b8', 'ICElvenGardensLutherBroadsBoardingHouse')
    time.sleep(3)
    g.move('aim 032a17 47')
    g.shot('baurus')
    g.save('Inn')


def surveillance(g):
    g.wait(0, 'Course player ICElvenGardensLutherBroadsBoardingHouse ', 180)
    g.walk([(304, -206, -226), (184, -165, -226), (30, -80, -226)])
    pos = g.move('use 0549e1')
    g.wait(pos, 'Native Player furniture: phase=3 ref=' + FORM + '0549e1')
    g.dialogue(pos, '022b13')
    g.shot('warning')
    g.key('3')
    g.dialogue(pos, '022b16')
    g.click(988, 655)
    g.wait(pos, 'setstage quest=' + FORM + '01e727 stage=30', 60)
    g.wait(pos, 'actor=' + FORM + '022b0c .*reason=door-transition-complete', 75)
    # Activate away from the stool, after the watcher has followed Baurus.
    g.move('aim 047cc5 460')
    g.key('space')
    g.wait(pos, 'Native Player furniture: phase=0', 10)
    g.save('Standing')


def basement(g):
    g.wait(0, 'Course player ICElvenGardensLutherBroadsBoardingHouse ', 180)
    g.walk([(30, -80, -226), (-98, -81, -226), (-168, -22, -226), (-238, 65, -226),
            (-232, 158, -226), (-194, 254, -226), (-166, 355, -226)])
    cross(g, '047cc5', 'ICElvenGardensLutherBroadsBasement')
    g.wait(0, 'setstage quest=' + FORM + '01e727 stage=31', 60)
    greeting = re.compile('Native dialogue menu: .*info=' + FORM + '022b1a')
    for x, y, z in [(427, 221, 1984), (353, 329, 1984), (40, 345, 1888), (-40, 299, 1888),
                    (-46, 203, 1888), (-130, -18, 1888), (-132, -113, 1888), (-212, -116, 1888)]:
        if greeting.search(g.since(0)):
            break
        g.move(f'step {x} {y} {z}', interrupt=greeting)
    g.dialogue(0, '022b1a')
    g.shot('ambush')
    g.click(988, 655)
    time.sleep(1)
    pos = g.move('talk 022b0c')
    time.sleep(1)
    g.shot('loot')
    g.click(706, 444)
    g.wait(pos, 'setstage quest=' + FORM + '01e727 stage=35', 8)
    g.click(1084, 638)
    time.sleep(1)
    pos = g.move('talk 032a17')
    g.dialogue(pos, '022b1d')
    for info in ('022b1e', '022b20', '022b22', '022b23'):
        g.key('1')
        g.dialogue(pos, info)
    g.shot('lead')
    g.click(988, 655)
    time.sleep(1)
    g.save('Lead')


def scholar(g):
    g.wait(0, 'Course player ICElvenGardensLutherBroadsBasement ', 180)
    g.walk(route('basement-exit'))
    cross(g, '047f2f', 'ICElvenGardensLutherBroadsBoardingHouse')
    g.walk(route('inn-exit'))
    cross(g, '02c210', 'ICElvenGardensDistrict02')
    time.sleep(3)
    travel(g, 'Imperial City, The Arcane University')
    g.walk(route('university'))
    cross(g, '003884', 'ICArcaneUniversityArchMagesTowerLobby')
    pos = g.move('talk 034ebc', 45)
    g.dialogue(pos, '0c099d')
    g.shot('topics')
    g.click(971, 434)
    g.dialogue(pos, '024e7f')
    for info in ('022b41', '022b42', '022b43'):
        g.key('1')
        g.dialogue(pos, info)
    g.shot('scholar')
    g.click(985, 656)
    time.sleep(1)
    g.save('Scholar')


def first_edition(g):
    g.wait(0, 'Course player ICArcaneUniversityArchMagesTowerLobby ', 180)
    g.walk([(-192,218,-360), (-124,302,-360)])
    cross(g, '049d05', 'ICTheArcaneUniversity01')
    time.sleep(3)
    travel(g, 'Imperial City Market District')
    g.walk(route('bookshop'))
    pos = g.move('clock')
    hour = int(g.wait(pos, r'Course hour (\d+)')[1])
    if not 9 <= hour < 17:
        g.rest((9 - hour) % 24)
    # Waking from a wait can leave Phintias on the stairs. Let him
    # finish opening the shop before trying the door.
    service = 'actor=' + FORM + '01d158 package=' + FORM + '01dc57'
    unlock = service + ' door=' + FORM + '02c3dd locked=0'
    now = g.mark()
    trace = g.since(0)
    start = trace.rfind(service + ' phase=0->1')
    if start >= 0 and unlock not in trace[start:]:
        g.wait(now, unlock, 60)
    cross(g, '02c3dd', 'ICMarketDistrictFirstEdition')
    g.walk([(12,407,-204), (-152,204,-208)])
    pos = g.move('talk 01d158', 45)
    g.wait(pos, 'Native dialogue menu: actor=' + FORM + '01d158 ' )
    time.sleep(.55)
    g.click(976, 471)
    g.dialogue(pos, '022b3c')
    g.key('1')
    g.dialogue(pos, '022b44')
    g.click(937, 526)
    g.dialogue(pos, '022b46')
    g.click(988, 654)
    time.sleep(1)
    g.walk([(12,407,-204)])
    g.wait(pos, 'additem owner=' + FORM + '022b02 item=' + FORM + '022b06', 120)
    pos = g.move('talk 022b02', 45)
    g.wait(pos, 'Native dialogue menu: actor=' + FORM + '022b02 ' )
    time.sleep(.55)
    g.click(951, 418)
    g.dialogue(pos, '022b4c')
    for key, info in zip('32111', ('022b57', '095329', '09532b', '09532d', '09532e')):
        g.key(key)
        g.dialogue(pos, info)
    g.shot('sponsor')
    g.click(987, 654)
    time.sleep(1)
    g.save('Sponsor')


def drain(g):
    g.wait(0, 'Course player ICMarketDistrictFirstEdition ', 180)
    g.walk([(12,407,-204)])
    cross(g, '02c246', 'ICMarketDistrict04')
    greeting = re.compile('Native dialogue menu: actor=' + FORM + '032a17 info=' + FORM + '022b8b')
    pos = g.mark()
    # Wait on the market street, leaving the doorway clear for Baurus.
    for point in route('market-gate')[:-4]:
        if greeting.search(g.since(pos)):
            break
        g.move('step ' + ' '.join(map(str, point)), interrupt=greeting)
    g.dialogue(pos, '022b8b')
    g.click(948, 441)
    g.dialogue(pos, '022cf0')
    g.shot('meeting')
    g.click(983, 656)
    time.sleep(1)
    transition = re.compile('actor=' + FORM + '032a17 package=' + FORM + '09589d .*reason=door-transition-complete')
    g.walk(route('market-gate')[-4:])
    g.wait(pos, transition.pattern, 60)
    cross(g, '02c394', 'ICElvenGardensDistrict02')
    # Stay close enough to keep the escort moving until he goes underground.
    follow_baurus(g, g.mark(), transition)
    g.walk([(26998,69437,3600)])
    cross(g, '022cea', 'ImperialSewersElvenGardens01')
    g.walk(route('drain'))
    g.shot('drain')
    g.save('Drain')


def wheel(g):
    g.wait(0, 'Course player ImperialSewersElvenGardens01 ', 180)
    path = route('wheel')
    g.walk(path[:8])
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
        time.sleep(.8)
    g.walk(path[8:])
    # Baurus may already have cleared the room. Only fight rats that
    # actually attack the player, and leave the wheel to Baurus.
    opened = 'playgroup ref=' + FORM + '0830ac group=Forward played=true'
    attackers = ['06af19', '08319d', '08319b']
    while attackers:
        hit = 'melee hit committed: actor=' + FORM + '(' + '|'.join(attackers) + ') .*victim=dynamic:player'
        actor = g.wait(0, opened + '|' + hit, 100)[1]
        if not actor:
            break
        attackers.remove(actor)
        fight_with_allies(g, FORM + actor, 20)
    g.wait(0, opened, 100)
    g.move('aim 0830ae 0')
    time.sleep(12)
    g.shot('wheel')
    g.save('Sluice')


def check_wheel(state):
    from verify_baurus_lower_hall import verify_wheel
    from verify_baurus_sewer_escort import BAURUS, QUEST, SEWER
    verify_wheel(state)
    quest = next(q for q in state['quests'] if q['quest'] == QUEST)
    life = next(a for a in state['native_actor_life'] if a['actor'] == BAURUS)
    player = state['player']
    require(quest['running'] and quest['stage'] == 75 and player['cell'] == SEWER
            and player['actor_values']['health.current'] > 0 and life['phase'] == 0,
            'Escort lost at the wheel')


def loaded_snapshot(out):
    load = next(e for e in map(json.loads, (out / 'events.jsonl').read_text().splitlines())
                if e['event'] == 'load-complete')
    return json.loads((out / load['live']).read_text())


def actors_on_load(g):
    return loaded_snapshot(g.out)['native_actor_life']


def defeated_on_load(g):
    return {a['actor'] for a in actors_on_load(g) if a['phase'] == 1}


def works(g):
    g.wait(0, 'Course player ImperialSewersElvenGardens01 ', 180)
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
        time.sleep(.8)
    transition = re.compile('actor=' + FORM + '032a17 package=' + FORM + '022b8f .*reason=door-transition-complete')
    ahead = False
    for attempt in range(100):
        if transition.search(g.since(0)):
            break
        # At the wheel Baurus can turn in place indefinitely. Pass on
        # his south side and leave enough room for him to take the lead.
        if attempt == 5:
            mark = g.move('locate 032a17', interrupt=transition)
            if transition.search(g.since(0)):
                break
            loc = g.wait(mark, r'Course location ImperialSewersElvenGardens01 \(([-.0-9]+), ([-.0-9]+),')
            x, y = float(loc[1]), float(loc[2])
            if (x < 4250 and y > 3500) or math.hypot(x - 4337, y - 3643) < 45:
                g.walk([(4280,3585,5423), (4500,3716,5406), (4760,3710,5406)])
                if x >= 4250:
                    g.rest(1, optional=True)
                    # After waiting, Baurus can be at the far exit while
                    # the intermediate gate is still closed behind him.
                    mark = g.move('locate 032a17')
                    loc = g.wait(mark, r'Course location ImperialSewersElvenGardens01 \([-.0-9]+, ([-.0-9]+),')
                    if float(loc[1]) < 0:
                        g.walk([(4940,3409,5406), (4960,2740,5404), (4970,2280,5404)])
                        mark = g.move('use 06aed7')
                        g.wait(mark, 'result=animated ref=' + FORM + '06aed7')
                        ahead = True
                        break
                time.sleep(4)
        g.move('approach 032a17', 35, interrupt=transition)
        time.sleep(1)
    if not ahead:
        g.wait(0, transition.pattern)
    pos = g.mark()
    # Other actors can clear the passage before the wheel checkpoint.
    defeated = defeated_on_load(g)
    # The first mudcrab sometimes stays in the side passage instead of
    # following Baurus to the gate. Clear it before turning south.
    crab = form(0x6AF1B)
    death = re.compile('native death callback: .*actor=' + crab + ' killer=')
    if crab not in defeated and not death.search(g.since(0)):
        g.move('approach 06af1b', 45, interrupt=death)
        fight_with_allies(g, crab, 20)
        g.move('trek 4957 2850 5423', 35)
    if ahead:
        path = route('works')
        g.walk(path[:3])
        if form(0x6AF1A) not in defeated:
            fight_with_allies(g, form(0x6AF1A), 20)
        g.walk(path[3:])
    else:
        g.walk(route('works'))
    if form(0x6AF1D) not in defeated:
        fight_with_allies(g, form(0x6AF1D), 20)
    # Stay within sight until Baurus rounds the corner after the fight.
    g.walk([(5729,1182,5404)])
    # The last crab can catch us at the corner and block the approach.
    # React to the first swing rather than waiting there under attack.
    hit = re.compile('melee selection: actor=' + FORM + '06b60c ')
    if form(0x6B60C) not in defeated:
        try:
            g.wait(pos, hit, 10)
        except TimeoutError:
            for x, y in [(5729,1053), (5731,877), (5727,681)]:
                g.move(f'step {x} {y} 5404', interrupt=hit)
                if hit.search(g.since(pos)):
                    break
        fight_with_allies(g, form(0x6B60C), 20)
    else:
        time.sleep(10)
        g.walk([(5729,1053,5404), (5731,877,5404), (5727,681,5404)])
    regroup_in_works(g, pos, transition)
    follow_baurus(g, pos, transition)
    g.shot('passage')
    cross(g, '06af16', 'ImperialSewersElvenGardens03')
    g.save('Works')


def regroup_in_works(g, pos, transition):
    if transition.search(g.since(pos)):
        return
    # The last crab can draw us out of escort range. Direct pathfinding
    # back to Baurus cuts the corner into the wall at the sluice.
    mark = g.move('locate 032a17', interrupt=transition)
    if transition.search(g.since(pos)):
        return
    loc = g.wait(mark, r'Course location ImperialSewersElvenGardens01 \([-.0-9]+, ([-.0-9]+),')
    if float(loc[1]) > 1300:
        g.walk([(5716,436,5422), (5727,681,5404), (5731,877,5404), (5729,1182,5404)])
    else:
        g.walk([(5716,436,5422), (5705,224,5422), (5719,64,5422), (5721,-130,5422), (5739,-307,5422)])


def check_works(state):
    from verify_baurus_lower_hall import verify_wheel
    from verify_baurus_sewer_escort import BAURUS, QUEST
    verify_wheel(state)
    player = state['player']
    quest = next(q for q in state['quests'] if q['quest'] == QUEST)
    life = {a['actor']: a['phase'] for a in state['native_actor_life']}
    ai = next(a for a in state['actor_ai'] if a['actor'] == BAURUS)
    require(quest['running'] and quest['stage'] == 75 and player['cell'] == ai['cell'] == form(0x6ADD3)
            and player['actor_values']['health.current'] > 0 and life[BAURUS] == 0,
            'Lost Baurus in the sewer passage')
    require(all(life[form(ref)] == 1 for ref in (0x6AF1B, 0x6AF1D, 0x6B60C)),
            'Passage still guarded')


def follow_baurus(g, pos, stop):
    waited = False
    crossed = False
    climbed = False
    for _ in range(300):
        trace = g.since(pos)
        if stop.search(trace):
            break
        if not waited:
            # Give the morning crowd time to disperse if it pins Baurus
            # against the wall outside the market district.
            street = re.findall(r'Course player ICElvenGardensDistrict02 \(([-.0-9]+), ([-.0-9]+),', trace)
            if len(street) >= 12:
                x, y = map(float, street[-1])
                if 26900 < x < 27800 and 70200 < y < 70600 and all(
                        math.hypot(float(a) - x, float(b) - y) < 30 for a, b in street[-12:]):
                    g.rest(1)
                    waited = True
                    continue
        if not climbed:
            # Pathfinding can cut the corner and drop us under the high stairs.
            hall = re.findall(r'Course player ImperialSewersElvenGardens03 \(([-.0-9]+), ([-.0-9]+),', trace)
            if hall and math.hypot(float(hall[-1][0]) - 5680, float(hall[-1][1]) + 3840) < 185:
                # Protect Baurus from flankers before taking the high stairs.
                defeated = defeated_on_load(g)
                for enemy in (form(0xCB1FF), form(0xCB200)):
                    if enemy not in defeated:
                        g.move("locate " + enemy[-6:])
                        fight_with_allies(g, enemy, 45, timeout=35)
                g.walk([(5699,-3564,5422), (5566,-3815,5422), (5715,-3839,5423), (5888,-3834,5519), (6066,-3828,5651),
                        (6205,-3855,5751), (6246,-3970,5758)])
                climbed = True
                continue
        # If Baurus stops on the stairs, pass on the left and give him
        # room to catch up across the bridge before falling in behind him.
        if not crossed:
            steps = re.findall(r'Course player ImperialSewersElvenGardens01 \(([-.0-9]+), ([-.0-9]+),', trace)
            if len(steps) >= 12 and any(
                    all(math.hypot(float(x) - 3547, float(y) - landing) < 55 for x, y in steps[-12:])
                    for landing in (652, 880)):
                if float(steps[-1][1]) < 750:
                    g.walk([(3458,693,5313), (3458,792,5313)])
                # Clear the lip before sidestepping can knock us under the stairs.
                g.walk([(3491,886,5313), (3488,990,5372)])
                g.move('vault 3500 1127 5409')
                g.walk([(3532,1223,5492), (3291,1215,5462), (3142,1151,5422)])
                time.sleep(8)
                crossed = True
                continue
        g.move('approach 032a17', 120, interrupt=stop)
        time.sleep(1)
    g.wait(pos, stop.pattern)


def lower_hall(g):
    g.wait(0, 'Course player ImperialSewersElvenGardens03 ', 180)
    transition = re.compile('actor=' + FORM + '032a17 package=' + FORM + '022b8f .*reason=door-transition-complete')
    # Clear the doorway so Baurus can pass us after the first fight.
    g.walk([(5764,-825,5421), (5906,-884,5423)])
    follow_baurus(g, 0, transition)
    cross(g, '06af26', 'ImperialSewersElvenGardens01')
    g.save('South')
    meeting = re.compile('Native dialogue menu: actor=' + FORM + '032a17 info=' + FORM + '022ceb choices=3')
    # Baurus sometimes walks past a mudcrab that attacks us from behind.
    start = g.mark()
    crab = re.compile('melee selection: actor=' + FORM + '06af1f')
    hazard = re.compile(crab.pattern + '|' + meeting.pattern)
    follow_baurus(g, start, hazard)
    if not meeting.search(g.since(start)):
        fight_with_allies(g, form(0x6AF1F), 20)
        follow_baurus(g, start, meeting)
    g.shot('decision')
    g.key('3')
    g.dialogue(0, '022cf4')
    g.click(985, 654)
    time.sleep(1)
    g.save('Hall')


def loot_raven(g):
    # A scroll can trade places with the fourth volume. Recheck the
    # tooltip after taking the key because the grid can reorder.
    loot_by_title(g, [('raven', 'sunken sewers key', (572,530,488,444)),
                      ('commentary', 'mythic dawn commentaries 4', (444,488,530,572))])


# The wider font puts the title lower. Read the same frame, keeping
# distinctive words and the volume number when glyphs are ambiguous.
WIDE_LOOT = {
    'sigil key': (55, r'\bsi[gac]il k[eo][yun]\b'),
    'sunken sewers key': (100, r'\bsunken sewers k[eo][yun]\b'),
    'mythic dawn commentaries 4': (160, r'thic dawn c[ao]mm\w{5,10} 4\b'),
    'kastav': (145, r'\bward[eo]n kasta\w{1,2}.[sc] k[eo][ynu]\b'),
    'miscarcand key': (85, r'\bmis[ce]arcand k[eo][iynu]?\b'),
    'bands': (145, r'\bbands [oa]f the ch[oa]sen\b'),
}


def wide_loot_title(reader, frame, x, y, title):
    if title not in WIDE_LOOT:
        return False
    width, pattern = WIDE_LOOT[title]
    label = reader.read(frame.crop((x-width, y+42, x+width, y+60)))
    return bool(re.search(pattern, label, re.I))


def loot_by_title(g, items, columns=(706,664,748)):
    from oblivion_campaign_map import Text, screen
    reader = Text()
    try:
        for name, title, rows in items:
            for x in columns:
                for y in rows:
                    g.x('mousemove', x, y)
                    time.sleep(.6)
                    # A short tooltip leaves the other loot icons visible beside the text.
                    frame = screen()
                    label = reader.read(frame.crop((x-146, y+32, x+141, y+55)))
                    if title == 'sigil key' and title not in label.lower():
                        label = reader.read(frame.crop((x-46, y+32, x+46, y+55)))
                    if title in label.lower():
                        break
                    if wide_loot_title(reader, frame, x, y, title):
                        break
                else:
                    continue
                break
            else:
                raise TimeoutError('Could not identify ' + title)
            g.shot(name)
            g.x('click', 1)
            g.click(470, 585)
            time.sleep(1)
    finally:
        reader.delete(reader.api)


def gallery(g):
    g.wait(0, 'Course player ImperialSewersElvenGardens01 ', 180)
    pos = g.move('talk 032a17')
    g.dialogue(pos, '022cec')
    for key, info in zip('212', ('022cf3', '0a31bf', '0a31c1')):
        g.key(key)
        g.dialogue(pos, info)
    g.click(987, 654)
    time.sleep(1)
    g.walk([(2363,1000,5428), (2106,798,5430), (2101,664,5488), (2101,523,5584),
            (2100,391,5680), (2102,257,5736), (1956,230,5764), (1829,248,5764),
            (1735,329,5764), (1684,455,5764)])
    cross(g, '022b88', 'ImperialSewersElvenGardens02')
    g.save('Gallery')
    g.move('aim 032a17 45')
    g.wait(pos, 'setstage quest=' + FORM + '01e727 stage=80', 100)
    g.shot('gallery')
    g.wait(pos, 'setstage quest=' + FORM + '01e727 stage=85', 120)
    time.sleep(.7)
    g.save('Ambush')
    g.walk([(1465,3388,6396), (1324,3388,6396), (1159,3389,6396), (1107,3311,6356),
            (1108,3197,6278), (1102,3089,6206), (1101,2967,6120), (1104,2848,6062)])
    for ref in ('022ef7', '022ef8', '022ccc'):
        g.wait(pos, 'native death callback: .*actor=' + FORM + ref + ' killer=', 60)
    pos = g.move('use 022ccc')
    time.sleep(1)
    loot_raven(g)
    g.wait(pos, 'setstage quest=' + FORM + '01e727 stage=90', 8)
    g.click(1076, 638)
    time.sleep(1)
    g.save('Fourth')


def cipher(g):
    g.wait(0, 'Course player ImperialSewersElvenGardens02 ', 180)
    g.walk(route('gallery-exit'))
    cross(g, '022b85', 'ImperialSewersElvenGardens01')
    g.walk(route('ules'))
    cross(g, '09ea58', 'ICElvenGardensFathisUlesHouseBasement')
    g.walk(route('ules-basement'))
    cross(g, '047e3c', 'ICElvenGardensFathisUlesHouse')
    g.walk(route('ules-house'))
    cross(g, '02c1f2', 'ICElvenGardensDistrict04')
    time.sleep(3)
    travel(g, 'Imperial City, The Arcane University')
    g.walk(route('university'))
    cross(g, '003884', 'ICArcaneUniversityArchMagesTowerLobby')
    topic_y = 482
    for save, info, last in [('Hint', '024e6c', 5), ('HintTwo', '024e6b', 5), ('Cipher', '024e81', 4)]:
        if save != 'Hint':
            g.rest(24)
        pos = g.move('talk 034ebc', 45)
        g.wait(pos, 'Native dialogue menu: actor=' + FORM + '034ebc ')
        time.sleep(.6)
        topic = g.mark()
        g.click(955, topic_y)
        if save == 'Hint':
            # Wrapping Mankar Camoran and Mysterium Xarxes shifts Mythic Dawn down.
            reply = g.wait(topic, 'Native dialogue menu: actor=' + FORM + '034ebc info=' + FORM + '(022b3d|024e6c)')
            if reply[1] == '022b3d':
                topic_y = 518
                g.click(955, topic_y)
        if save == 'Cipher':
            g.dialogue(pos, '022b3f')
            g.key('1')
        g.dialogue(pos, info)
        g.wait(pos, f'_00{info}_{last}\\.lip', 90)
        time.sleep(4)
        g.shot(save.lower())
        g.click(985, 656)
        time.sleep(1)
        g.save(save)


def noon(g):
    g.wait(0, 'Course player ICArcaneUniversityArchMagesTowerLobby ', 180)
    g.walk([(-150,311,-356)])
    cross(g, '049d05', 'ICTheArcaneUniversity01')
    time.sleep(3)
    travel(g, 'Imperial City Palace')
    g.walk([(24711,63421,3271), (24891,63173,3294), (24880,62946,3272), (24918,62749,3272),
            (24857,62609,3272), (24999,62554,3272), (25150,62570,3272), (25153,62338,3272),
            (25315,62341,3272), (25441,62193,3272)])
    g.move('focus 024e4a 0 173')
    pos = g.move('clock')
    hour = int(g.wait(pos, r'Course hour (\d+)')[1])
    if 10 <= hour <= 12:
        g.rest(14 - hour)
    g.shot('unlit')
    pos = g.mark()
    g.key('space')
    g.wait(pos, 'event=onactivate unit=' + FORM + '024dcb')
    g.save('Night')
    pos = g.move('clock')
    hour = int(g.wait(pos, r'Course hour (\d+)')[1])
    # Stop short of noon. Let the tomb script light the map in real time.
    if hour != 10:
        g.rest((10 - hour) % 24)
    g.wait(pos, 'playgroup ref=' + FORM + '024e4a group=forward played=true', 360)
    # Recenter after the idle camera pans away during the long wait.
    g.x('mousemove_relative', 8, 0)
    time.sleep(4)
    g.move('aim 024e4a 0')
    g.shot('noon')
    g.save('Glowing')
    g.key('space')
    g.wait(pos, 'setstage quest=' + FORM + '01e728 stage=10')
    g.save('Shrine')


def arrius(g):
    g.wait(0, 'Course player ICPalace06 ', 180)
    time.sleep(3)
    travel(g, 'Cheydinhal - West Gate')
    cross(g, '007a6a', 'CheydinhalStable01')
    pos = g.move('clock')
    hour = int(g.wait(pos, r'Course hour (\d+)')[1])
    if not 7 <= hour <= 14:
        g.rest((8 - hour) % 24)
    g.walk(route('arrius'))
    g.save('BeforeLake')
    g.walk(route('lakeside'))
    g.move('focus 01e902')
    time.sleep(1)
    g.shot('cave')
    cross(g, '01e902', 'LakeArriusCaverns')
    g.walk(route('cavern'))
    g.save('Password')


def password(g):
    g.wait(0, 'Course player LakeArriusCaverns ', 180)
    pos = g.mark()
    greeting = re.compile('Native dialogue menu: actor=' + FORM + '01f10a ')
    for point in [(685,806,0), (797,900,0), (846,1005,7)]:
        if greeting.search(g.since(pos)):
            break
        g.move('step ' + ' '.join(map(str, point)), interrupt=greeting)
    g.dialogue(pos, '036408')
    g.shot('password')
    g.key('1')
    g.dialogue(pos, '01f10b')
    g.wait(pos, '_0001f10b_3.mp3', 60)
    time.sleep(6)
    g.click(987,654)
    g.wait(pos, 'result=animated ref=' + FORM + '022865', 60)
    # He can speak again while the gate opens, before movement resumes.
    try:
        g.wait(pos, 'Native dialogue menu: .*info=' + FORM + '01fb2f', 6)
    except TimeoutError:
        g.move('step 970 1030 7', interrupt=greeting)
        g.dialogue(pos, '01fb2f')
    time.sleep(4)
    g.click(985,658)
    time.sleep(1)
    g.walk([(1070,1031,-5), (1212,1031,-35), (1387,1023,-38)])
    g.save('Harrow')


def initiation(g):
    g.wait(0, 'Course player LakeArriusCaverns ', 180)
    greeting = re.compile('Native dialogue menu: actor=' + FORM + '03391b ')
    if not greeting.search(g.since(0)):
        g.move('step 1503 1018 -29', interrupt=greeting)
    g.dialogue(0, '01f146')
    g.wait(0, '_0001f146_5.mp3')
    g.shot('harrow')
    g.key('1')
    g.dialogue(0, '01f168')
    g.click(987,654)
    time.sleep(2)
    g.save('Initiate')
    transition = 'actor=' + FORM + '03391b .*reason=door-transition-complete'
    for path, door, cell in [('initiate', '090871', 'LakeArriusShrineAntechamber01'),
                             ('antechamber', '01f14e', 'LakeArriusShrineDagon')]:
        pos = g.mark()
        g.walk(route(path))
        cross(g, door, cell)
        g.wait(pos, transition, 150)
    g.save('AtShrine')


def ceremony(g):
    g.wait(0, 'Course player LakeArriusShrineDagon ', 180)
    g.walk(route('sermon'))
    g.move('aim 03392d 55')
    time.sleep(2)
    g.shot('sermon')
    g.wait(0, 'setstage quest=' + FORM + '01e728 stage=50', 160)
    greeting = re.compile('Native dialogue menu: actor=' + FORM + '01fb2e ')
    for point in route('ruma'):
        if greeting.search(g.since(0)):
            break
        g.move('step ' + ' '.join(map(str, point)), interrupt=greeting)
    g.dialogue(0, '024e51')
    g.key('1')
    g.dialogue(0, '024e9b')
    g.click(987,654)
    time.sleep(1)
    g.walk([(6422,-1423,-516)])
    pos = g.move('use 022c29')
    g.wait(pos, 'result=taken ref=' + FORM + '022c29')
    g.walk([(6344,-1426,-504), (6422,-1423,-516), (6507,-1429,-488)])
    g.move('focus 024e3b')
    g.save('Altar')


def recovery(g):
    from run_dark_brotherhood import equip_weapon
    g.wait(0, 'Course player LakeArriusShrineDagon ', 180)
    time.sleep(2)
    equip_weapon(g, 'Silver Dagger')
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
        time.sleep(1)
    g.kill('01fb2e', 55)
    # Approach down the stairs so the altar ledge cannot block the dagger.
    g.walk([(6422,-1423,-516), (6425,-1568,-512), (6423,-1697,-618)])
    g.kill('03391b', 55)
    time.sleep(1)
    pos = g.move('use 03391b')
    time.sleep(1)
    g.shot('possessions')
    g.click(1000,638)
    g.wait(pos, 'inventory add event: item=' + FORM + '022b83')
    time.sleep(1)
    g.save('Recovered')


def rescue(g):
    g.wait(0, 'Course player LakeArriusShrineDagon ', 180)
    # Let the cultists take the western passage before Jeelius runs
    # up the same ramp. Fighting in the crowd risks hitting him.
    cultists = ('024f40', '024f41')
    defeated = set()
    for ref in cultists:
        for _ in range(40):
            # Occasionally a cultist stays to attack instead of fleeing.
            trace = g.since(0)
            for actor in cultists:
                if actor in defeated or not re.search(
                        'melee hit committed: actor=' + FORM + actor + ' .*victim=dynamic:player', trace):
                    continue
                stance = g.move('stance')
                if g.wait(stance, r'Course drawn (true|false)')[1] == 'false':
                    g.key('f')
                    time.sleep(1)
                g.kill(actor, 55, reach=120)
                defeated.add(actor)
            if ref in defeated:
                break
            pos = g.move('locate ' + ref)
            loc = g.wait(pos, r'Course location (\w+) \(([-.0-9]+),')
            if loc[1] != 'LakeArriusShrineDagon' or float(loc[2]) < 4600:
                break
            time.sleep(2)
        else:
            raise TimeoutError('Cultist still on the ramp: ' + ref)
    g.x('mousemove_relative', 8, 0)
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'true':
        g.key('f')
        time.sleep(1)
    g.walk([(6425,-1568,-512), (6422,-1423,-516), (6507,-1429,-488)])
    pos = g.move('focus 024e3b')
    time.sleep(.8)
    g.shot('prisoner')
    g.key('space')
    g.wait(pos, 'messagebox text=Do you want to release the prisoner')
    time.sleep(.6)
    g.click(613,372)
    g.wait(pos, 'Native NPC furniture: actor=' + FORM + '024e3b phase=0')
    g.save('Released')
    g.walk([(6237,-1421,-486), (6050,-1390,-492)])
    pos = g.move('use 01e746')
    g.wait(pos, 'result=read ref=' + FORM + '01e746')
    time.sleep(.8)
    g.shot('xarxes')
    # Stay inside the narrower Take icon on the illustrated book.
    g.click(310,596)
    g.wait(pos, 'result=taken ref=' + FORM + '01e746')
    g.save('Xarxes')


def quarters(g):
    g.wait(0, 'Course player LakeArriusShrineDagon ', 180)
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
    g.walk(route('escape'))
    g.kill('036651', 55)
    g.walk(route('gate-top'))
    g.shot('upper-gate')
    cross(g, '022c36', 'LakeArriusShrineAntechamber02')
    g.save('Quarters')


def fight_in_quarters(g, *refs):
    for ref in refs:
        actor = FORM + ref
        death = re.compile('native death callback: .*actor=' + actor + ' killer=')
        if not death.search(g.since(0)):
            g.move('approach ' + ref, 40, interrupt=death)
            fight_with_allies(g, actor)


def bunks(g):
    g.wait(0, 'Course player LakeArriusShrineAntechamber02 ', 180)
    # Wait while the cultists are still on the far side of the gate,
    # before approaching the first guard activates combat.
    g.move('stance')
    time.sleep(.6)
    g.rest(1)
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
    g.walk(route('dormitory'))
    fight_in_quarters(g, '094e90')
    g.walk(route('bunks'))
    g.shot('bunks')
    fight_in_quarters(g, '094e9a')
    pos = g.move('locate 094e97')
    y = float(g.wait(pos, r'Course location \w+ \([-.0-9]+, ([-.0-9]+),')[1])
    # Follow the bend instead of walking into the wall below the bunks.
    if y > 3400:
        g.walk(route('flight')[:2])
    fight_in_quarters(g, '094e97')
    if y > 3400:
        g.walk([(8556,3424,-244), (8655,3059,-246), (8525,2685,-238)])
    # The third guard can follow Jeelius down the ramp. Stay on the
    # escape route instead of chasing him through the wall.
    pos = g.move('locate 094e98')
    loc = g.wait(pos, r'Course location \w+ \(([-.0-9]+), ([-.0-9]+), ([-.0-9]+)')
    if math.dist(tuple(map(float, loc.groups())), (8525,2685,-238)) < 750:
        fight_in_quarters(g, '094e98')
    g.save('Bunks')


def flight(g):
    g.wait(0, 'Course player LakeArriusShrineAntechamber02 ', 180)
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
    # The guards can leave their posts in pursuit of Jeelius. Fight those
    # who intercept the player and keep moving toward the rear exit.
    hit = re.compile('melee hit committed: actor=' + FORM + r'(\w+).*victim=dynamic:player')
    for point in route('flight'):
        for _ in range(8):
            pos = g.move('step ' + ' '.join(map(str, point)), interrupt=hit)
            attacker = hit.search(g.since(pos))
            if not attacker:
                break
            fight_with_allies(g, FORM + attacker[1])
        else:
            raise TimeoutError('Could not break through the guards')
    g.shot('rear')
    cross(g, '022dce', 'LakeArriusCaverns')
    g.save('Rear')


def daylight(g):
    g.wait(0, 'Course player LakeArriusCaverns ', 180)
    g.move('approach 007ea0', 45)
    pos = g.move('use 007ea0')
    g.wait(pos, 'playgroup ref=' + FORM + '09087a group=forward played=true')
    time.sleep(4)
    g.walk(route('daylight'))
    cross(g, '01e900', 'LakeArriusExterior02')
    g.wait(pos, 'setstage quest=' + FORM + '01e728 stage=70')
    g.shot('daylight')
    for actor in ('0087a6', '165bda', '165bd8'):
        pos = g.move('blocker ' + actor + ' 450')
        if g.wait(pos, r'Course blocked (true|false)')[1] == 'true':
            g.kill(actor, 48, reach=115, counter=True)
    g.save('Daylight')


def handoff(g):
    g.wait(0, 'Course player LakeArriusExterior02 ', 180)
    time.sleep(3)
    travel(g, 'Cloud Ruler Temple')
    pos = g.move('clock')
    hour = int(g.wait(pos, r'Course hour (\d+)')[1])
    if hour != 10:
        g.rest((10 - hour) % 24)
    greeting = re.compile('Native dialogue menu: actor=' + FORM + '01cb98 info=' + FORM + '020073')
    for point in route('return-temple'):
        step = 'step ' + ' '.join(map(str, point))
        if not greeting.search(g.since(pos)):
            g.move(step, interrupt=greeting)
        if greeting.search(g.since(pos)):
            g.dialogue(pos, '020073')
            for answer in ('08b616', '08b617'):
                g.key('1')
                g.dialogue(pos, answer)
            g.click(983,654)
            time.sleep(1)
            pos = g.mark()
            g.move(step)
    cross(g, '031494', 'CloudRulerTempleGreatHall')
    g.save('GreatHall')
    pos = g.move('talk 01e745', 50)
    g.dialogue(pos, '08b604')
    g.wait(pos, '_0008b604_2.mp3')
    g.key('1')
    g.dialogue(pos, '08b618')
    g.wait(pos, '_0008b618_2.mp3')
    g.key('1')
    g.dialogue(pos, '08b619')
    g.wait(pos, '_0008b619_4.mp3', 60)
    g.shot('martin')
    g.click(981,656)
    time.sleep(2)
    g.save('BookDelivered')


def approach_jauffre(g, *, follow_outside=False, follow_east=False):
    pos = g.move('locate 01cb98')
    cell = g.wait(pos, r'Course location (\w+)')[1]
    from oblivion_campaign_runtime import RetryableAction
    if cell == 'CloudRulerTempleGreatHall':
        try:
            return g.move('talk 01cb98', 60), cell
        except RetryableAction:
            # He can change cells while we walk across the hall.
            if not re.search('actor=' + re.escape(FORM) + '01cb98 .*reason=door-transition-complete', g.since(pos)):
                raise
            pos = g.move('locate 01cb98')
            cell = g.wait(pos, r'Course location (\w+)')[1]
            if cell == 'CloudRulerTempleGreatHall':
                raise
    if cell == 'CloudRulerTempleWestWing':
        pos = g.move('talk 03fe81', 45)
        g.wait(pos, 'Course player CloudRulerTempleWestWing ', 90)
    elif follow_east and cell == 'CloudRulerTempleEastWing':
        g.walk([(650,285,-383)])
        cross(g, '000afe', cell)
    elif follow_outside and cell.startswith('CloudRulerTempleExterior'):
        departure = pos
        pos = g.move('talk 031468', 60)
        g.wait(pos, 'Course player CloudRulerTempleExterior', 90)
        try:
            return g.move('talk 01cb98', 60), cell
        except RetryableAction:
            # We can pass each other in the doorway while he returns inside.
            if not re.search('actor=' + re.escape(FORM) + '01cb98 .*reason=door-transition-complete',
                             g.since(departure)):
                raise
            pos = g.move('locate 01cb98')
            cell = g.wait(pos, r'Course location (\w+)')[1]
            if cell != 'CloudRulerTempleGreatHall':
                raise
            cross(g, '031494', cell)
    pos = g.move('talk 01cb98', 60)
    return pos, cell


def spies(g):
    g.wait(0, 'Course player CloudRulerTempleGreatHall ', 180)
    pos, cell = approach_jauffre(g, follow_outside=True)
    g.wait(pos, 'Native dialogue menu: actor=' + FORM + '01cb98 ')
    time.sleep(1)
    topic = g.mark()
    g.click(928,555)
    # Cloud Ruler Temple and Mehrunes Dagon can wrap onto two lines.
    reply = g.wait(topic, 'Native dialogue menu: actor=' + FORM + '01cb98 info=' + FORM + '(092e8b|020075)')
    if reply[1] == '092e8b':
        g.click(928,590)
    g.dialogue(pos, '020075')
    g.wait(pos, '_00020075_2.mp3')
    g.key('1')
    g.dialogue(pos, '020076')
    g.wait(pos, '_00020076_3.mp3')
    g.shot('orders')
    g.click(987,656)
    time.sleep(1)
    g.save('Orders')
    if not cell.startswith('CloudRulerTempleExterior'):
        # Retrace the hall route instead of crossing the west wing weapon rack.
        if cell == 'CloudRulerTempleWestWing':
            cross(g, '03fe82', 'CloudRulerTempleGreatHall')
        pos = g.move('talk 031468', 60)
        g.wait(pos, 'Course player CloudRulerTempleExterior', 90)
    pos = g.move('talk 0375a0', 120)
    g.wait(pos, 'Native dialogue menu: actor=' + FORM + '0375a0 ')
    time.sleep(1)
    g.click(926, 454 if reply[1] == '092e8b' else 437)
    g.dialogue(pos, '020077')
    g.wait(pos, '_00020077_2.mp3')
    g.click(987,654)
    time.sleep(1)
    g.save('Runestone')


def hestra(g):
    player = g.wait(0, r'Course player CloudRulerTempleExterior\d* \(([-.0-9]+), ([-.0-9]+)', 180)
    x, y = float(player[1]), float(player[2])
    # Steffan patrols both ramparts. Retrace the occupied side to the gate.
    south = y < 162000 and 14300 <= x < 15000
    if south or x < 14300 or x > 14600:
        steps = route('west-rampart' if south or x < 14300 else 'east-rampart')
        start = min(range(len(steps)), key=lambda i: math.dist(steps[i][:2], (x,y)))
        g.walk(steps[start:])
    g.walk(route('hestra'))
    g.move('approach 06637d', 45)
    pos = g.move('clock')
    hour = int(g.wait(pos, r'Course hour (\d+)')[1])
    if hour != 17:
        g.rest((17 - hour) % 24)
    pos = g.move('use 06637d')
    g.wait(pos, 'messagebox text=The stone stirs')
    time.sleep(.8)
    g.shot('hestra')
    g.click(667,380)
    time.sleep(2)
    g.save('Armed')


def ambush(g):
    g.wait(0, 'Course player ', 180)
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
    # Let each spy initiate combat. A premature strike would incur a bounty.
    for actor in ('036286', '036287'):
        g.wait(0, 'melee hit committed: actor=' + FORM + actor + ' .*victim=dynamic:player', 540)
        # The long stakeout can switch to the rotating idle camera.
        g.x('mousemove_relative', 8, 0, 'sleep', '.6')
        g.kill(actor, 55)
        if actor == '036286':
            g.save('FirstSpy')
    pos = g.move('use 036286')
    time.sleep(1)
    g.shot('keys')
    g.click(1003,637)
    g.wait(pos, 'setstage quest=' + FORM + '01e729 stage=45')
    time.sleep(1)
    g.save('Encounter')


def authorization(g):
    g.wait(0, 'Course player ', 180)
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'true':
        g.key('f')
    g.walk(route('bruma-north'))
    pos = g.move('use 1771bb')
    g.wait(pos, 'Course player BrumaExterior', 90)
    g.walk(route('castle-bruma'))
    pos = g.move('use 0303f0')
    g.wait(pos, 'Course player BrumaCastleGreatHall ', 90)
    # Burd can leave the barracks for the hall while we climb the stairs.
    pos = g.move('locate 036264')
    if g.wait(pos, r'Course location (\w+)')[1] == 'BrumaCastleBarracks':
        g.walk([(660,-455,-512), (491,-365,-540), (261,-397,-574), (116,-305,-576),
                (112,-137,-576), (-10,230,-576), (-8,412,-576), (-5,603,-576), (5,746,-576)])
        pos = g.move('locate 036264')
        if g.wait(pos, r'Course location (\w+)')[1] == 'BrumaCastleBarracks':
            pos = g.move('use 03d94d')
            g.wait(pos, 'Course player BrumaCastleBarracks ', 90)
    pos = g.move('talk 036264', 60)
    g.wait(pos, 'Native dialogue menu: actor=' + FORM + '036264 ')
    time.sleep(1)
    g.click(930,436)
    g.dialogue(pos, '02008d')
    g.key('1')
    g.dialogue(pos, '038bc6')
    g.shot('permission')
    g.click(988,655)
    time.sleep(1)
    g.save('Authorized')


def search(g):
    cell = g.wait(0, r'Course player BrumaCastle(GreatHall|Barracks) ', 180)[1]
    if cell == 'Barracks':
        pos = g.move('talk 03d978', 60)
        g.wait(pos, 'Course player BrumaCastleGreatHall ', 90)
    pos = g.move('talk 036044', 60)
    g.wait(pos, 'Course player BrumaExterior', 90)
    g.walk(route('jearl'))
    pos = g.move('use 0303fa')
    g.wait(pos, 'Course player BrumaJearlsHouse ', 90)
    g.walk([(383,3,-206), (361,-113,-206), (279,-225,-206), (227,-328,-194)])
    pos = g.move('use 01e6ea')
    g.wait(pos, 'Course player BrumaJearlsHouseBasement ', 90)
    g.walk([(-61,8,-86), (65,-22,-128), (341,0,-128), (400,70,-128)])
    pos = g.move('use 06719d')
    g.wait(pos, 'setstage quest=' + FORM + '01e729 stage=80')
    time.sleep(1)
    g.shot('scroll')
    g.click(345,146)
    time.sleep(1)
    g.save('Evidence')


def warning(g):
    g.wait(0, 'Course player BrumaJearlsHouseBasement ', 180)
    g.walk([(341,0,-128), (65,-22,-128), (-61,8,-86)])
    cross(g, '01e6ab', 'BrumaJearlsHouse')
    g.walk([(227,-328,-194), (279,-225,-206), (361,-113,-206), (383,3,-206)])
    cross(g, '0303d3', 'BrumaExterior07')
    travel(g, 'Cloud Ruler Temple')
    g.walk(route('return-temple'))
    cross(g, '031494', 'CloudRulerTempleGreatHall')
    # At the start of the 08:00 patrol Jauffre can cross both wings
    # and the yard while we approach. Meet him later in the morning.
    from run_dark_brotherhood import wait_until
    wait_until(g, 10)
    pos, _ = approach_jauffre(g, follow_outside=True, follow_east=True)
    g.dialogue(pos, '02006b')
    g.key('1')
    g.dialogue(pos, '020085')
    g.wait(pos, '_00020085_3.mp3')
    g.shot('warning')
    g.click(987,654)
    time.sleep(1)
    g.save('Warning')


def artifact(g):
    cell = g.wait(0, r'Course player (CloudRulerTemple(?:GreatHall|WestWing|EastWing|Exterior\d*)) ', 180)[1]
    back_to_hall(g, cell)
    pos = g.move('talk 01e745', 60)
    g.dialogue(pos, '02006e')
    g.wait(pos, '_0002006e_7.mp3', 60)
    g.shot('ritual')
    g.click(965,412)
    g.dialogue(pos, '026efa')
    g.wait(pos, '_00026efa_2.mp3', 60)
    g.click(985,652)
    time.sleep(1)
    g.save('Briefed')
    g.walk([(41,111,-383)])
    pos = g.move('use 181cf0')
    g.wait(pos, 'showmap ref=' + FORM + '03b363 flags=1')
    time.sleep(1)
    g.shot('heretics')
    g.click(956,604)
    time.sleep(1)
    g.save('ShrineLead')


def enrollment(g):
    g.wait(0, 'Course player CloudRulerTempleGreatHall ', 180)
    g.walk([(0,-208,-383)])
    cross(g, '031468', 'CloudRulerTempleExterior')
    travel(g, 'Castle Bruma')
    g.walk(route('bruma-guild'))
    cross(g, '030409', 'BrumaMagesGuild')
    pos = g.move('clock')
    hour = int(g.wait(pos, r'Course hour (\d+)')[1])
    if hour != 9:
        g.rest((9 - hour) % 24)
    pos = g.move('talk 00bf55', 90)
    g.wait(pos, 'Native dialogue menu: actor=' + FORM + '00bf55 ')
    time.sleep(1)
    g.click(992,409)
    g.dialogue(pos, '02d27b')
    g.key('1')
    g.dialogue(pos, '02d286')
    g.wait(pos, '_0002d286_3.mp3')
    g.shot('jeanne')
    g.click(987,654)
    time.sleep(1)
    g.save('Member')


GUILD_STAIRS = [(-180,111,-352), (-328,110,-352), (-486,115,-352), (-469,-45,-352),
                (-465,-170,-352), (-671,-184,-422), (-685,-18,-508), (-665,136,-576), (-528,118,-576)]


def enter_basement(g):
    g.walk(GUILD_STAIRS)
    cross(g, '049186', 'BrumaMagesGuildBasement')


def glow_dust(g):
    g.wait(0, 'Course player BrumaMagesGuild ', 180)
    g.walk([(-64,414,-352), (-187,304,-352)])
    enter_basement(g)
    g.walk([(-602,-16,-128), (-458,-8,-128), (-296,-11,-128), (14,-13,-128),
            (166,-21,-128), (164,78,-128)])
    pos = g.move('use 04d4a5')
    g.wait(pos, 'result=animated ref=' + FORM + '04d4a5')
    time.sleep(2)
    g.walk([(166,239,-128), (51,542,-128), (-8,519,-128)])
    g.move('aim 053b7d 0')
    g.shot('dust')
    pos = g.move('use 053b7d')
    g.wait(pos, 'result=taken ref=' + FORM + '053b7d')
    time.sleep(1)
    g.save('Dust')


def athletics_gains(trace):
    # Native Athletics use logs the fractional experience remaining after
    # each gain. Confirm the level progress independently in the save.
    values = [float(x) for x in re.findall(r'Athletics use: .*?experience=([0-9.e+-]+)', trace)]
    return sum(a > b + 1 for a, b in zip(values, values[1:]))


def training(g):
    from verify_azura_offering import level_progress
    g.wait(0, 'Course player BrumaMagesGuildBasement ', 180)
    load = next(e for e in map(json.loads, (g.out / 'events.jsonl').read_text().splitlines())
                if e['event'] == 'load-complete')
    needed = 10 - level_progress(Path(load['save']))
    g.walk([(51,542,-128), (166,239,-128), (164,78,-128), (166,-21,-128),
            (14,-13,-128), (-296,-11,-128), (-458,-8,-128), (-602,-16,-128)])
    cross(g, '04d4a3', 'BrumaMagesGuild')
    if needed > 0:
        g.walk(reversed(GUILD_STAIRS))
        g.walk([(64,-224,-342)])
        cross(g, '0054a0', 'BrumaExterior')
        hill = route('bruma-guild')
        # Skill use depends on time running, not distance. The chapter
        # timeout bounds training even if skill progression stops.
        lap = 0
        while athletics_gains(g.since(0)) < needed:
            g.walk(reversed(hill))
            if lap == 0:
                g.shot('castle')
            g.walk(hill)
            lap += 1
        cross(g, '030409', 'BrumaMagesGuild')
    g.shot('guild')
    g.save('Trained')


def guild_rest(g):
    height = float(g.wait(0, r'Course player BrumaMagesGuild .*?, .*?, ([-0-9.]+)', 180)[1])
    if height > -500:
        enter_basement(g)
    else:
        # No training trip needed, still at the foot of the stairs.
        cross(g, '049186', 'BrumaMagesGuildBasement')
    g.walk([(-602,-16,-128), (-458,-8,-128), (-443,-84,-128)])
    pos = g.move('use 04d4a7')
    g.wait(pos, 'result=animated ref=' + FORM + '04d4a7')
    time.sleep(2)
    g.walk([(-439,-283,-128), (-268,-594,-128), (-275,-620,-128)])
    pos = g.move('use 04fa41')
    g.wait(pos, 'native bed rest: .*opened=true')
    time.sleep(.7)
    g.click(665,407)
    g.wait(pos, 'sleeping=true completed=1 total=1')
    g.wait(pos, 'Playing "music/special/success.mp3"')
    time.sleep(1)
    g.shot('level')
    for x, y in ((510,459), (698,480), (697,457), (818,553)):
        g.click(x,y)
    g.wait(pos, 'Native player level advanced: level=2 remaining=')
    time.sleep(1)
    g.save('LevelTwo')
    g.walk([(-268,-594,-128), (-439,-283,-128), (-444,-112,-128), (-458,-8,-128), (-602,-16,-128)])
    cross(g, '04d4a3', 'BrumaMagesGuild')
    g.save('Offering')


def shrine_road(g):
    g.wait(0, 'Course player BrumaMagesGuild ', 180)
    g.walk(reversed(GUILD_STAIRS))
    g.walk([(64,-224,-342)])
    cross(g, '0054a0', 'BrumaExterior')
    travel(g, 'Lake Arrius Caverns')
    g.walk(route('azura'))
    g.move('aim 098206 250')
    g.shot('statue')
    g.save('Arrival')


def dawn(g):
    g.wait(0, 'Course player AzuraShrineExterior ', 180)
    # An acolyte from Lake Arrius can follow all the way to the shrine.
    hit = re.compile('melee hit committed: actor=' + FORM + '022e44 .*victim=dynamic:player')
    if not hit.search(g.since(0)):
        g.move('approach 097864', interrupt=hit)
    if hit.search(g.since(0)):
        if g.wait(g.move('stance'), r'Course drawn (true|false)')[1] == 'false':
            g.key('f')
            time.sleep(1)
        g.kill('022e44', 55, reach=115, counter=True)
        time.sleep(2)
        g.key('f')
        g.move('approach 097864')
    for attempt in range(2):
        if attempt:
            # Mels refused. Use the Imperial Voice of the Emperor power.
            g.key('Tab')
            time.sleep(1)
            g.click(910,400)
            g.key('Escape')
            pos = g.move('focus 097864 56')
            g.key('c')
            g.wait(pos, 'native cast release: spell=' + FORM + '047add applied=1')
            time.sleep(1.8)
        pos = g.move('use 097864')
        g.dialogue(pos, '0981f1')
        g.click(969,409)
        response = g.wait(pos, 'Native dialogue menu: .*info=' + FORM + '(098204|01ebe9)')[1]
        if response == '01ebe9':
            time.sleep(.6)
            g.key('1')
            g.dialogue(pos, '01ebe4')
            g.shot('mels')
            g.click(986,655)
            break
        g.click(986,655)
        time.sleep(1)
    else:
        raise TimeoutError('Mels refused to discuss Azura')
    time.sleep(1)
    g.walk([(111363,137353,21849)])
    pos = g.move('clock')
    hour = int(g.wait(pos, r'Course hour (\d+)')[1])
    if hour != 5:
        g.rest((5 - hour) % 24)
    g.move('aim 098206 0')
    g.shot('dawn')
    g.save('ShrineDawn')


def petition(g):
    g.wait(0, 'Course player AzuraShrineExterior ', 180)
    pos = g.move('aim 098206 0')
    g.key('space')
    g.wait(pos, 'Do you wish to offer Glow Dust')
    time.sleep(.7)
    g.click(613,380)
    g.wait(pos, '_0002c6c1_1.mp3')
    g.shot('azura')
    g.wait(pos, 'setstage quest=' + FORM + '0146a2 stage=20', 90)
    g.wait(pos, 'showmap ref=' + FORM + '01752a flags=1')
    g.walk([(111382,137650,21845)])
    g.key('j')
    time.sleep(1)
    g.click(222,167)
    g.click(521,645)
    g.shot('petition')
    g.key('Escape')
    time.sleep(1)
    g.save('Accepted')


def gutted(g):
    g.wait(0, 'Course player AzuraShrineExterior ', 180)
    g.walk(route('gutted'))
    g.move('aim 017529 50')
    g.shot('mine')
    cross(g, '017529', 'GuttedMine')
    g.save('MineEntry')


MINE_RAMP = [(-1290,71,418), (-1080,128,350), (-904,79,260), (-654,68,130), (-455,64,92), (-327,114,100)]


MINE_DRIFT = [(-327,114,100), (-23,207,0), (348,276,-92), (493,315,-100), (640,344,-90),
            (808,427,-98), (987,410,-94), (1110,357,-94), (1275,324,-100), (1446,366,-92),
            (1528,568,-100), (1661,736,-94)]


def open_mine_wall(g):
    pos = g.move('use 07047f')
    g.wait(pos, 'activate-script ref=' + FORM + '06e79a activator=' + FORM + '07047f')
    g.shot('rope')


def workings(g):
    g.wait(0, 'Course player GuttedMine ', 180)
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
    hit = re.compile('melee hit committed: actor=' + FORM + '098209 .*victim=dynamic:player')
    g.walk(MINE_RAMP[:-1])
    if not hit.search(g.since(0)):
        g.move('step ' + ' '.join(map(str, MINE_RAMP[-1])), interrupt=hit)
    pos = g.move('locate 098209')
    first = float(g.wait(pos, r'Course location GuttedMine \(([-.0-9]+),')[1])
    for x, y, z in MINE_DRIFT[1:]:
        if x >= first - 120 or hit.search(g.since(0)):
            break
        g.move(f'step {x} {y} {z}', interrupt=hit)
    g.kill('098209', 48, 24, reach=110)
    g.rest(1)
    g.save('FirstBrother')
    # The first fight can carry us well past the ramp. Rejoin the
    # drift near the fight instead of retracing it through the rocks.
    player = g.wait(g.mark(), r'Course player GuttedMine \(([-.0-9]+), ([-.0-9]+),')
    xy = float(player[1]), float(player[2])
    nearest = min(range(len(MINE_DRIFT)), key=lambda i: math.dist(MINE_DRIFT[i][:2], xy))
    g.walk(MINE_DRIFT[nearest:])
    # One brother sometimes wanders behind the movable wall.
    pos = g.move('locate 09820b')
    second = g.wait(pos, r'Course location GuttedMine \(([-.0-9]+), ([-.0-9]+),')
    behind_wall = float(second[1]) > 2400
    east = 1900 < float(second[1]) <= 2400 and float(second[2]) < 850
    north = not behind_wall and float(second[2]) > 1100
    alcove = north and float(second[1]) < 1800
    joined = False
    if behind_wall:
        g.walk([(1780,950,-96), (1982,970,-90), (2185,988,-90), (2327,1063,-96)])
        open_mine_wall(g)
        time.sleep(3)
        g.walk([(2426,846,-92), (2550,816,-100)])
        g.kill('09820b', 25, 24, reach=78)
    else:
        if east or north:
            hit = re.compile('melee hit committed: actor=' + FORM + '09820b .*victim=dynamic:player')
            # Pass west of the timber post before turning toward the patrol.
            bend = [(1906,1173,-94), (2042,1258,-98)] if north else [(2074,991,-100), (2073,841,-102)]
            # Clear the south face of the post when he is pressed against it.
            if east and math.hypot(float(second[1]) - 2170, float(second[2]) - 790) < 50:
                bend.append((2100,715,-98))
            if alcove:
                bend = [(1794,1152,-86)]
                g.key('Tab')
                time.sleep(1)
                g.click(854,456)
                time.sleep(.5)
                g.key('Escape')
            for x, y, z in [(1762,800,-96), (1785,999,-98), *bend]:
                if hit.search(g.since(0)):
                    break
                g.move(f'step {x} {y} {z}', interrupt=hit)
        if alcove:
            dead = 'actor=' + FORM + '09820b killer='
            # The timber blocks dagger swings. Cast from the passage and
            # retry a staggered cast once before closing for melee.
            remaining = 4
            for _ in range(5):
                if not remaining or dead in g.since(0):
                    break
                pos = g.move('aim 09820b 55')
                g.key('c')
                release = 'native cast release: spell=' + FORM + '0a97df applied=1'
                event = g.wait(pos, release + '|animation playing: ref="Player" group=onehandstagger', 6)
                if 'onehandstagger' in event.group():
                    time.sleep(2.1)
                    continue
                remaining -= 1
                time.sleep(1.7)
            if dead not in g.since(0):
                g.kill('09820b', 45, 24, counter=True)
            g.walk([(1906,1173,-94)])
        else:
            g.kill('09820b', 58, 24, counter=True)
        if east:
            # A pursuer can round the post just after the second death.
            time.sleep(4)
        joined = bool(re.search('melee hit committed: actor=' + FORM + '09820a .*victim=dynamic:player', g.since(0)))
        if not joined:
            g.rest(1)
    g.save('SecondBrother')
    lower = False
    if not behind_wall and not joined:
        pos = g.move('locate 09820a')
        third = g.wait(pos, r'Course location GuttedMine \(([-.0-9]+), ([-.0-9]+),')
        x, y = float(third[1]), float(third[2])
        lower = x < 1850 and y < 900
        if east:
            g.walk([(2073,841,-102), (2074,991,-100)])
        if lower:
            # Follow the passage around the timber supports in both directions.
            g.walk([(1785,999,-98)])
        elif east:
            g.walk([(2055,1140,-98)])
        elif x > 2160 and y < 1100:
            # Reach the low side of the rock by the rope from the south.
            g.walk([(1780,950,-96), (1982,970,-90), (2100,980,-96)])
        else:
            g.walk([(1906,1173,-94), (2055,1140,-98)])
    g.kill('09820a', 58, 24)
    if joined:
        g.walk([(2073,841,-102), (2074,991,-100), (2055,1140,-98)])
    elif lower:
        g.walk([(1785,999,-98), (1906,1173,-94), (2042,1258,-98)])
    g.walk([(2203,1236,-78), (2327,1063,-96)])
    if not behind_wall:
        open_mine_wall(g)
    g.rest(1)
    g.save('PullRope')


def check_workings(state, crime, total):
    from verify_gutted_mine import AZURA, BRETHREN, DAEDRA
    quests = {q['quest']: q for q in state['quests']}
    require(quests[AZURA]['stage'] == 20 and quests[DAEDRA]['stage'] == 15, 'Unexpected mine quest progress')
    script = next(s for s in state['script_instances'] if s['context'] == AZURA and '/quest/' in s['unit'])
    require(script['locals'][0]['value'] == total, 'Incorrect number of freed brethren')
    counts = {d['base']: d['count'] for d in state['native_death_counts']}
    slain = {FORM + ref for ref in ('098209', '09820b', '09820a', '098207')[:total]}
    if total == 4 and counts.get(BRETHREN[FORM + '098208']) == 1:
        slain.remove(FORM + '098207')
        slain.add(FORM + '098208')
    for ref, base in BRETHREN.items():
        require(counts.get(base, 0) == int(ref in slain), 'Incorrect death count for ' + ref)
    require(state['native_crime'] == crime and state['player']['cell'] == FORM + '015c40',
            'Unexpected crime or departure from Gutted Mine')


def lower_mine(g):
    g.wait(0, 'Course player GuttedMine ', 180)
    g.walk(route('lower-mine'))
    g.shot('passage')
    g.save('Deep')


def last_brethren(g):
    g.wait(0, 'Course player GuttedMine ', 180)
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
    close = re.compile('melee hit committed: actor=' + FORM + '098207 .*victim=dynamic:player')
    for step in ('step 1436 2533 -420', 'step 1410 2305 -420'):
        if close.search(g.since(0)):
            break
        g.move(step, interrupt=close)

    def break_planks():
        g.move('step 799 2321 -420')
        for group in ('forward', 'backward', 'unequip'):
            pos = g.move('use 06e79b')
            g.wait(pos, 'playgroup ref=' + FORM + f'06e79b group={group} played=true')
            time.sleep(1.5)

    def location(ref):
        pos = g.move('locate ' + ref)
        loc = g.wait(pos, r'Course location GuttedMine \(([-.0-9]+), ([-.0-9]+),')
        return float(loc[1]), float(loc[2])

    attack = re.compile('melee hit committed: actor=' + FORM + '098208 .*victim=dynamic:player')
    west = north = by_crates = False
    if not close.search(g.since(0)):
        x, y = location('098207')
        orc_x, orc_y = x, y
        west = x < 700
        north = 700 <= x < 1250 and y > 2450
        by_crates = 700 <= x < 1100 and 2250 < y <= 2450
    sentry_west = sentry_north = sentry_east_aisle = behind_orc = both_by_crates = False
    if not attack.search(g.since(0)):
        x, y = location('098208')
        sentry_west = x < 700
        sentry_north = 700 <= x < 1250 and y > 2450
        sentry_east_aisle = 1100 <= x < 1350 and 2150 < y < 2390
        # Both can crowd the crates. From the east, the nearer Orc
        # blocks the approach to a sentry standing just behind him.
        both_by_crates = by_crates and 700 <= x < 1100 and 2250 < y <= 2450
        behind_orc = both_by_crates and x < orc_x
    sentry_first = (west or north or by_crates) and not sentry_west and not behind_orc

    def fight_sentry():
        approach = ()
        if sentry_north:
            approach = ('step 1436 2533 -420', 'step 1238 2630 -404')
        elif sentry_east_aisle and not sentry_first:
            # Back out along the Orc's approach before turning around the supports.
            approach = ('step 1658 2654 -416', 'step 1658 2533 -420', 'step 1436 2533 -420',
                        'step 1410 2305 -420', 'step 1307 2153 -416')
        for step in approach:
            if attack.search(g.since(0)):
                break
            g.move(step, interrupt=attack)
        if not attack.search(g.since(0)):
            g.move('approach 098208', 40, interrupt=attack)
        g.kill('098208', 58, reach=115, counter=True)

    def take_aisle(interrupt):
        for step in ('step 1307 2153 -416', 'step 1131 2212 -402', 'step 1003 2315 -418', 'step 799 2321 -412'):
            if interrupt.search(g.since(0)):
                break
            g.move(step, interrupt=interrupt)

    if sentry_first:
        if both_by_crates:
            take_aisle(attack)
        fight_sentry()
        g.save('FourthBrother')
    if by_crates and not (both_by_crates and sentry_first):
        take_aisle(close)
    if north:
        for step in ('step 1436 2533 -420', 'step 1238 2630 -404', 'step 1124 2613 -420'):
            if close.search(g.since(0)):
                break
            g.move(step, interrupt=close)
    if west:
        if sentry_west:
            g.walk([(1307,2153,-416), (1131,2212,-402), (1003,2315,-418)])
        break_planks()
        g.move('step 519 2327 -420', interrupt=close)
        if not close.search(g.since(0)):
            g.move('step 376 2419 -420', interrupt=close)
    # The dagger catches on the timbers. Cast through the gap from the north.
    wedged = north and math.hypot(orc_x - 1006, orc_y - 2602) < 32
    if wedged:
        g.move('step 1095 2690 -402')
        g.key('Tab')
        time.sleep(1)
        g.click(854,456)
        time.sleep(.5)
        g.key('Escape')
    g.move('aim 098207 60')
    g.shot('orc')
    dead = 'actor=' + FORM + '098207 killer=dynamic:player'
    if wedged:
        for _ in range(4):
            if dead in g.since(0):
                break
            pos = g.move('aim 098207 58')
            g.key('c')
            g.wait(pos, 'native cast release: spell=' + FORM + '0a97df applied=1', 6)
            time.sleep(1.7)
    if not wedged or dead not in g.since(0):
        g.kill('098207', 58, reach=124, counter=True)
    if not sentry_first:
        g.save('FourthBrother')
        if sentry_west and not west:
            if north:
                g.walk([(1124,2613,-420), (1238,2630,-404), (1436,2533,-420)])
            g.walk([(1410,2305,-420), (1307,2153,-416), (1131,2212,-402), (1003,2315,-418)])
            break_planks()
        fight_sentry()
    g.wait(0, 'setstage quest=' + FORM + '0146a2 stage=30')
    time.sleep(1)
    g.key('Return')  # Dismiss Azura's quest update before moving or waiting.
    if sentry_west or west:
        # Step off the fallen boards onto solid rock before resting.
        g.walk([(799,2321,-412), (1003,2315,-418), (1131,2212,-402)])
    g.rest(1)
    g.save('Freed')


def mine_mouth(g):
    start = g.wait(0, r'Course player GuttedMine \(([-.0-9]+), ([-.0-9]+),', 180)
    x, y = float(start[1]), float(start[2])
    if 700 <= x < 1250 and y > 2450:
        g.walk([(1124,2613,-420), (1238,2630,-404), (1436,2533,-420)])
    else:
        if x < 700:
            g.walk([(519,2327,-416), (799,2321,-412), (1003,2315,-418), (1131,2212,-402)])
        g.walk([(1307,2153,-416), (1410,2305,-420), (1436,2533,-420)])
    g.walk(reversed(route('lower-mine')))
    g.walk([(2327,1063,-96), (2203,1236,-78), (2055,1140,-98), (1906,1173,-94),
            (1785,999,-98), (1762,800,-96)])
    g.walk(reversed(MINE_DRIFT))
    g.walk(reversed(MINE_RAMP))
    g.walk([(-1386,88,425)])
    g.move('aim 015c4b 55')
    g.shot('exit')
    g.save('MineMouth')


def star(g):
    g.wait(0, 'Course player GuttedMine ', 180)
    cross(g, '015c4b', 'GuttedMineExterior')
    time.sleep(3)
    if re.search('melee hit committed: actor=' + FORM + '0a700b .*victim=dynamic:player', g.since(0)):
        pos = g.move('stance')
        if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
            g.key('f')
        g.kill('0a700b', 30, reach=118)
    g.walk(reversed(route('gutted')))
    g.walk([(111348,137445,21848), (111363,137353,21849)])
    from run_dark_brotherhood import sheathe
    sheathe(g)
    pos = g.move('aim 098206 0')
    g.key('space')
    g.wait(pos, '_0002c6c5_1.mp3')
    g.shot('lights')
    g.wait(pos, 'setstage quest=' + FORM + '01e72a stage=20', 75)
    time.sleep(1)
    # The shrine queues Azura's completion and Blood of the Daedra's update.
    g.key('Return')
    g.key('Return')
    g.walk([(111382,137654,21845)])
    g.save('Star')


def ritual(g):
    g.wait(0, 'Course player AzuraShrineExterior ', 180)
    time.sleep(3)
    travel(g, 'Cloud Ruler Temple')
    g.walk(route('return-temple'))
    cross(g, '031494', 'CloudRulerTempleGreatHall')
    g.save('BeforeMartin')
    pos = g.move('talk 01e745', 60)
    g.dialogue(pos, '026d5d')
    g.click(967,409)
    g.dialogue(pos, '026d6d')
    g.wait(pos, '_00026d6d_2.mp3')
    g.shot('decision')
    g.key('2')
    g.dialogue(pos, '026d6b')
    g.key('1')
    g.dialogue(pos, '026ef4')
    g.shot('ritual')
    g.click(987,656)
    time.sleep(1)
    g.save('Ritual')


def assignment(g):
    # Jauffre seeks the player out after Martin asks for help at Bruma.
    g.wait(0, 'Course player CloudRulerTempleGreatHall ', 180)
    g.wait(0, 'Native dialogue menu: actor=' + FORM + '01cb98 info=' + FORM + '026ea7 choices=1', 135)
    g.wait(0, '_00026ea7_4.mp3', 50)
    g.shot('jauffre')
    g.key('1')
    g.dialogue(0, '026efb')
    g.click(987,656)
    time.sleep(1)
    g.save('Assigned')


def muster(g):
    g.wait(0, 'Course player CloudRulerTempleGreatHall ', 180)
    g.walk([(0,-208,-383)])
    cross(g, '031468', 'CloudRulerTempleExterior')
    g.rest(1)
    g.walk(route('muster'))
    pos = g.move('talk 036264', 45)
    g.dialogue(pos, '026ee9')
    g.wait(pos, '_00026ee9_2.mp3')
    g.shot('burd')
    g.key('2')
    g.dialogue(pos, '03a854')
    g.click(987,656)
    time.sleep(2)
    g.walk([(30200,146441,25648), (30157,146030,25659), (30120,145740,25642)])
    g.move('aim 026eba 240')
    g.shot('storm')
    g.save('Muster')


def speech(g):
    g.wait(0, 'Course player BrumaTamrielExterior03 ', 180)
    g.walk([(30157,146030,25659), (30120,146301,25658)])
    pos = g.move('talk 036264', 45)
    g.dialogue(pos, '03a844')
    g.key('1')
    g.dialogue(pos, '03a853')
    g.click(987,656)
    time.sleep(1)
    g.wait(pos, '_00046303_1.mp3 lip=', 70)
    g.move('aim 036264 55')
    g.shot('speech')
    g.wait(pos, '_00046304_1.mp3 lip=')
    g.save('Speech')


def defend_detail(g, fixed_enemies=()):
    from oblivion_campaign_runtime import RetryableAction
    from verify_bruma_gate_entry import BURD, GUARDS
    spawn = r'Native PlaceAtMe actor=(dynamic:native-reference:\w+) base=' + FORM + '03e9cb requested=' + FORM + '03ecf1'
    for _ in range(140):
        trace = g.since(0)
        if any(f'actor={ref} killer=' in trace for ref in (BURD, *GUARDS)):
            raise RetryableAction('Lost a guard at Bruma Gate')
        attackers = fixed_enemies or set(re.findall(spawn, trace))
        if (fixed_enemies or len(attackers) >= 3) and all(f'actor={ref} killer=' in trace for ref in attackers):
            break
        pos = g.move('defend 03e9cb')
        if 'Course in reach ' in g.since(pos):
            g.x('mousedown', 1, 'sleep', '.62', 'mouseup', 1, 'sleep', '.65')
        else:
            time.sleep(.5)
    else:
        raise TimeoutError('Gate reinforcements still active')


def scamps(g):
    g.wait(0, 'Course player BrumaTamrielExterior03 ', 180)
    g.key('f')
    g.walk([(30143,145597,25629), (30168,144870,25589), (30160,144093,25569)])
    g.wait(0, 'setstage quest=' + FORM + '01e72c stage=33', 60)
    g.walk([(30107,143323,25581), (30180,142902,25574)])
    defend_detail(g)
    g.move('aim 026eba 160')
    g.shot('road')
    g.rest(1)
    g.save('Approach')


def bruma_gate(g):
    g.wait(0, 'Course player BrumaOblivionGateMQ10 ', 180)
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
    g.walk([(30361,142280,25498)])
    cross(g, '026eba', 'MQ10BrumaEntrance')
    g.wait(0, 'setstage quest=' + FORM + '01e72c stage=35')
    # Patrols can wander beyond the entrance's local search radius.
    # Pursuit draws the first bridge patrol into the same fight.
    from verify_bruma_gate_tower import GATE_ENEMIES
    attackers = (form(0x6D705), form(0x6D706), *GATE_ENEMIES[:2])
    for actor in attackers:
        death = re.compile('native death callback: .*actor=' + re.escape(actor) + ' killer=')
        if not death.search(g.since(0)):
            g.move('approach ' + actor[-6:], 50, interrupt=death)
        fight_with_allies(g, actor, 45)
    defend_detail(g, attackers)
    g.move("trek 67220 66002 448", 50)
    time.sleep(3)
    g.rest(1)
    g.walk([(67500,66000,456)])
    g.move('aim 036264 79')
    g.shot('party')
    g.save('Party')


def bruma_bridge(g):
    from verify_bruma_gate_tower import GATE_ENEMIES
    g.wait(0, 'Course player MQ10BrumaEntrance ', 180)
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
    g.walk([(68200,65910,450), (68900,65820,449), (69820,65698,442), (70244,65550,447)])
    remaining = set(GATE_ENEMIES[:2]) - defeated_on_load(g)
    if remaining:
        defend_detail(g, remaining)
        g.rest(1)
    # Stay in the centre of the bridge, clear of the southern spikes.
    g.walk([(70280,65864,429), (70600,65849,430), (71159,65654,486), (71527,65948,464),
            (72098,66019,442), (72427,66078,350), (72731,66125,261),
            (73072,66306,209), (73703,66676,204), (73889,66836,228)])
    # Take the southern scamp first. Circle the ridge before closing on the other.
    # The southern scamp can patrol well east of the bridge. Run to
    # intercept it before switching to the slower aimed approach.
    death = re.compile('native death callback: .*actor=' + GATE_ENEMIES[3] + ' killer=')
    if not death.search(g.since(0)):
        g.move('approach 06d70b', 50, interrupt=death)
    fight_with_allies(g, GATE_ENEMIES[3], 45)
    defend_detail(g, GATE_ENEMIES[3:])
    g.move('trek 74074 67547 274', 50)
    g.walk([(74074,67547,274), (73935,68007,216)])
    g.walk([(73953,68159,309), (73973,68492,294), (74212,68629,346)])
    # Stay with the detail if the other scamp has come down the ridge.
    pos = g.move('locate 06d70a')
    loc = g.wait(pos, r'Course location .*?\(([-.0-9]+), ([-.0-9]+),')
    climb = math.dist(tuple(map(float, loc.groups())), (74212,68629)) > 550
    beyond_ridge = float(loc[1]) > 75000 and float(loc[2]) < 68100
    if climb:
        g.walk([(74467,68964,424), (74575,69142,465), (74893,69292,451)])
    if beyond_ridge:
        death = re.compile('native death callback: .*actor=' + GATE_ENEMIES[2] + ' killer=')
        if not death.search(g.since(0)):
            g.move('approach 06d70a', 50, interrupt=death)
    fight_with_allies(g, GATE_ENEMIES[2], 45)
    defend_detail(g, GATE_ENEMIES[2:])
    if beyond_ridge:
        g.move('trek 74893 69292 451', 50)
    if climb:
        g.walk([(74575,69142,465), (74467,68964,424), (74212,68629,346)])
    g.walk([(73973,68492,294), (73953,68159,309), (73935,68007,216)])
    g.rest(1)
    g.move('aim 036264 79')
    time.sleep(4)  # Let the guards finish casting after the rest.
    g.shot('bridge')
    # The turret approach can draw another scamp while we regroup.
    defend_detail(g, (*remaining, *GATE_ENEMIES[2:]))
    g.save('GuardDetail')


TURRET_ENEMIES = tuple(map(form, (0x55A6E, 0x55A6F, 0x17695D)))


def turret(g):
    g.wait(0, 'Course player ', 180)
    defeated = defeated_on_load(g)
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
    g.walk([(73953,68159,309), (73973,68492,294), (74212,68629,346), (74467,68964,424),
            (74575,69142,465), (74893,69292,451), (75008,69466,446), (75229,69740,433)])
    g.walk([(75118,70425,387), (74928,70962,301)])
    living = tuple(enemy for enemy in TURRET_ENEMIES if enemy not in defeated)
    # Intercept the western attacker before the guards pass the fork.
    for enemy in TURRET_ENEMIES:
        if enemy == TURRET_ENEMIES[1]:
            g.move("trek 74938 71683 363", 45)
        if enemy not in living:
            continue
        death = re.compile('native death callback: .*actor=' + enemy + ' killer=')
        if not death.search(g.since(0)):
            g.move('approach ' + enemy[-6:], 45, interrupt=death)
            fight_with_allies(g, enemy, 45)
    g.move("trek 74697 72673 647", 50)
    g.walk([(74369,73158,763)])
    g.rest(1)
    g.move('aim 036264 79')
    g.shot('north')
    if living:
        defend_detail(g, living)
    g.save('NorthRoad')


WEST_ENEMIES = (form(0x17695E), form(0x55D9C))


def protect_west_patrol(g, defeated):
    # Let the patrol catch up before drawing the next group into combat.
    for actor in ('055d9a', '055d9b', '06d70d'):
        ref = FORM + actor
        if ref in defeated or f'actor={ref} killer=' in g.since(0):
            continue
        pos = g.move(f'blocker {actor} 700')
        if g.wait(pos, r'Course blocked (true|false)')[1] == 'true':
            fight_with_allies(g, ref, 45)


def west_road(g):
    g.wait(0, 'Course player ', 180)
    defeated = defeated_on_load(g)
    g.walk([(73993,73728,831), (73426,74139,812), (73255,74486,782),
            (73170,74690,758), (72874,74716,712), (72633,74924,691), (72183,75301,647)])
    # The patrol can start on either side of the rise. Follow the road
    # before closing in if the scamp is already near the spikes.
    rise = [(71525,75360,617), (71037,75696,637), (70474,75798,741)]
    if WEST_ENEMIES[0] not in defeated:
        pos = g.move('locate 17695e')
        if float(g.wait(pos, r'Course location .*?\(([-.0-9]+),')[1]) < 70500:
            g.walk(rise)
            rise = []
        fight_with_allies(g, WEST_ENEMIES[0], 45)
    # Cross between the Harrada plants without stopping in their reach.
    g.walk(rise + [(70038,75852,867)])
    g.walk([(68968,76136,921)])
    protect_west_patrol(g, defeated)
    g.walk([(68368,76119,929)])
    protect_west_patrol(g, defeated)
    g.walk([(67686,76069,1041)])
    protect_west_patrol(g, defeated)
    if WEST_ENEMIES[1] not in defeated:
        death = re.compile("native death callback: .*actor=" + WEST_ENEMIES[1] + " killer=")
        if not death.search(g.since(0)):
            g.move("approach 055d9c", 45, interrupt=death)
        fight_with_allies(g, WEST_ENEMIES[1])
        protect_west_patrol(g, defeated)
    g.move("trek 67686 76069 1041", 45)
    # A flanker can catch the rear guard during the return to the road.
    protect_west_patrol(g, defeated)
    living = tuple(k for k in WEST_ENEMIES if k not in defeated)
    if living:
        defend_detail(g, living)
    g.rest(1)
    g.move('aim 036264 79')
    g.shot('west')
    g.save('WestRoad')


def cross_with_detail(g, ref, cell):
    from verify_bruma_gate_tower import PARTY
    pos = g.mark()
    cross(g, ref, cell)
    for actor in PARTY:
        g.wait(pos, 'actor=' + actor + ' .*reason=door-transition-complete', 45)


def fury_spike(g):
    g.wait(0, 'Course player ', 180)
    defeated = defeated_on_load(g)
    # A scamp from the north can follow the last guard to the bend.
    if form(0x55D9A) not in defeated:
        pos = g.move('locate 055d9a')
        loc = g.wait(pos, r'Course location .*?\(([-.0-9]+), ([-.0-9]+),')
        if math.dist(tuple(map(float, loc.groups())), (67686,76069)) < 650:
            fight_with_allies(g, form(0x55D9A), 45)
    g.walk([(66879,75808,883), (66320,75590,837), (65854,75157,865),
            (65487,74823,869), (65147,74487,873), (64699,74102,865)])
    g.walk([(64650,73806,896), (64430,73470,870), (64351,73298,850),
            (64384,73151,844), (64541,72864,798)])
    enemies = tuple(key for key in map(form, (0x55974, 0x6D70D)) if key not in defeated)
    for key in enemies:
        death = re.compile('native death callback: .*actor=' + key + ' killer=')
        if not death.search(g.since(0)):
            g.move('approach ' + key[-6:], 45, interrupt=death)
            fight_with_allies(g, key, 45)
    # A scamp above the spikes can pin the entire party in combat.
    # Fire from the foot of the cliff when it survives the trap.
    cliff = form(0x6E237)
    dead = f'actor={cliff} killer='
    if cliff not in defeated and dead not in g.since(0) and f'target={cliff}' in g.since(0):
        g.move('trek 63757 72659 952', 40)
        g.key('Tab')
        time.sleep(1)
        g.click(854,456)
        time.sleep(.5)
        g.key('Escape')
        for height in (48, 65, 30, 85, 50, 65):
            if dead in g.since(0):
                break
            g.move('aim 06e237 ' + str(height))
            time.sleep(.5)
            pos = g.move('aim 06e237 ' + str(height))
            g.key('c')
            g.wait(pos, 'native cast release: spell=' + FORM + '0a97df applied=1', 6)
            time.sleep(2)
        g.wait(0, dead, 3)
    g.move('trek 64817 71321 971', 45)
    if enemies:
        defend_detail(g, enemies)
    # Regroup inside before moving up to the first Dremora.
    g.walk([(65359,71262,1164), (65664,71226,1308), (65957,71378,1336), (66400,71541,1520)])
    g.move('aim 055fca 90')
    g.shot('spike')
    cross_with_detail(g, '055fca', 'MQ10BrumaCitadel')
    g.rest(1)
    g.save('Tower')


def rending_halls(g):
    from verify_bruma_rending_halls import DREMORA, PARTY
    g.wait(0, 'Course player MQ10BrumaCitadel ', 180)
    alive = {a['actor'] for a in actors_on_load(g) if a['phase'] == 0}
    g.walk([(-1076,0,-232), (-823,82,-250)])
    if FORM + '0561ce' in alive:
        fight_with_allies(g, FORM + '0561ce', 45, timeout=35)
    g.walk([(-591,287,-246)])
    # If the first Dremora hit Burd, get ahead while he is still fighting.
    # Otherwise hold the first Dremora in front of the detail.
    death = re.compile('native death callback: .*actor=' + DREMORA[0] + ' killer=')
    counter = f'hostile-hit combat response: actor={PARTY[0]} target={DREMORA[0]}'
    trace = g.since(0)
    if counter not in trace and not death.search(trace):
        g.move('focus 0561cf 60', interrupt=death)
        g.wait(0, death, 45)
    g.walk([(-491,431,-246), (-382,552,-246), (-114,796,-250), (3,940,-250)])
    # The detail may still be fighting the flanking spawns. Hold the
    # second Dremora until each escort has joined the tower fight.
    death = re.compile('native death callback: .*actor=' + DREMORA[1] + ' killer=')
    defenses = ['NPC Player defense: actor=' + guard + ' target=(' + '|'.join(DREMORA) + ') ' for guard in PARTY]
    if not death.search(g.since(0)):
        g.move('focus 056214 60 96', 45, interrupt=death)
        for defense in defenses:
            g.wait(0, defense + '|' + death.pattern, 12)
    fight_with_allies(g, DREMORA[1], 60)
    # The detail can finish both Dremora while a guard is busy with
    # a scamp. Retry from Tower before committing an unusable save.
    g.wait(0, 'native death callback: .*actor=' + DREMORA[0] + ' killer=', 45)
    for defense in defenses:
        g.wait(0, defense, 1)
    if FORM + '056215' in alive:
        fight_with_allies(g, FORM + '056215', 45, timeout=35)
    g.walk([(3,940,-250), (6,1089,-230), (9,1273,-250)])
    g.move('aim 05622c 90')
    g.shot('north-door')
    cross_with_detail(g, '05622c', 'MQ10BrumaHall01')
    g.rest(1)
    g.walk([(2588,-1567,1512), (2376,-1714,1514), (2193,-1722,1514), (2024,-1697,1514),
            (1837,-1671,1514), (1703,-1672,1548), (1574,-1641,1610)])
    g.save('HallsRamp')


def wait_for_detail(g):
    from verify_bruma_gate_tower import PARTY
    # Leave room inside the 1200-unit save check for movement during capture.
    for _ in range(15):
        for guard in PARTY:
            pos = g.move('blocker ' + guard[-6:] + ' 1000')
            if g.wait(pos, r'Course blocked (true|false)')[1] != 'true':
                break
        else:
            return
        time.sleep(1)
    raise TimeoutError(f'{guard} still below the blade landing')


def hall_ascent(g):
    from verify_bruma_hall_ascent import HALL_ENEMIES
    g.wait(0, 'Course player MQ10BrumaHall01 ', 180)
    g.walk(route('hall-chamber'))
    # Both flanking placements can roll empty. Fight only actual spawns.
    alive = {a['actor'] for a in actors_on_load(g) if a['phase'] == 0}
    for enemy in HALL_ENEMIES[1:3]:
        if enemy in alive:
            fight_with_allies(g, enemy, 45, timeout=35)
    g.walk([(490,-330,2272), (364,-220,2280), (166,-191,2272), (-44,-1,2272), (-295,66,2282)])
    fight_with_allies(g, HALL_ENEMIES[0], 45, timeout=35)
    g.rest(1)
    g.walk([(-143,34,2278)])
    pos = g.move('use 056269')
    g.wait(pos, 'result=animated ref=' + FORM + '056269')
    g.walk(route('hall-blade'))
    wait_for_detail(g)
    g.move('aim 056251 0')
    g.shot('blade')
    g.save('BeforeBlade')


def blade_crossing(g):
    from verify_bruma_hall_ascent import BLADE, HALL_ENEMIES, TRIGGER
    g.wait(0, 'Course player MQ10BrumaHall01 ', 180)
    g.walk([(-1847,-1206,3048), (-1734,-1313,3048)])
    g.wait(0, f'activate-script ref={BLADE} activator={TRIGGER}')
    g.wait(0, f'playgroup ref={BLADE} group=unequip played=true')
    g.save('Swing')
    g.shot('swing')
    time.sleep(8)
    g.walk([(-1298,-1329,3040), (-1216,-1222,3050), (-1101,-1220,3050), (-965,-1217,3050)])
    # The last patrol can still be around the corner, behind the pillar.
    death = re.compile('native death callback: .*actor=' + HALL_ENEMIES[-1] + ' killer=')
    contact = re.compile(death.pattern + '|melee selection: actor=' + HALL_ENEMIES[-1])
    for x, y in [(-316,-1194), (-162,-1208), (-5,-1182)]:
        if contact.search(g.since(0)):
            break
        g.move(f'step {x} {y} 3050', interrupt=contact)
    fight_with_allies(g, HALL_ENEMIES[-1], 45, timeout=35)
    # An early fight can leave us west of the pillar. Round it before turning north.
    g.walk([(-5,-1182,3050), (-11,-819,3036),
            (-12,-654,3052), (-16,-436,3162), (-10,-273,3164), (18,-1,3178),
            (3,114,3178), (329,90,3178), (502,79,3176), (498,210,3178)])
    g.rest(1)
    g.save('UpperExit')
    cross_with_detail(g, '056280', 'MQ10BrumaCitadel')
    g.save('Balcony')


def regroup_at_upper_door(g):
    from verify_bruma_gate_tower import PARTY
    # Empty defender rolls can leave the rear guard still climbing the stairs.
    for attempt in range(10):
        if attempt == 2:
            # Make room for Burd to lead the guards onto the landing.
            g.walk([(-727, 180, 2920)])
        for actor in PARTY:
            pos = g.move('locate ' + actor[-6:])
            loc = g.wait(pos, r'Course location MQ10BrumaCitadel \(([-.0-9]+), ([-.0-9]+), ([-.0-9]+)')
            if math.dist(tuple(map(float, loc.groups())), (-600, 390, 2987)) >= 400:
                break
        else:
            return
        time.sleep(1)
    raise TimeoutError(f'{actor} still outside the upper landing')


def upper_tower(g):
    from verify_bruma_upper_tower import DEFENDERS
    g.wait(0, 'Course player MQ10BrumaCitadel ', 180)
    alive = {a['actor'] for a in actors_on_load(g) if a['phase'] == 0}
    g.walk([(711,94,2354), (688,231,2354), (630,392,2418), (550,492,2488),
            (447,621,2576), (277,697,2672)])
    if DEFENDERS[0] in alive:
        fight_with_allies(g, DEFENDERS[0], 45)
    g.walk([(148,738,2744), (12,742,2818), (-97,742,2874), (-261,729,2962),
            (-446,596,2986), (-589,411,2986)])
    if DEFENDERS[1] in alive:
        fight_with_allies(g, DEFENDERS[1], 45)
        # The last defender can draw the player down the far stairs.
        g.walk([(-589,411,2986)])
    regroup_at_upper_door(g)
    g.move('aim 056232 100')
    g.shot('high')
    g.save('High')
    cross_with_detail(g, '056232', 'MQ10BrumaHall02')
    g.save('Corridor')


def dark_salvation(g):
    from verify_bruma_corridors import LOWER_CHURL, UPPER_CHURL
    g.wait(0, 'Course player MQ10BrumaHall02 ', 180)
    g.walk(route('lower-corridor'))
    fight_with_allies(g, LOWER_CHURL, 55)
    g.save('Middle')
    g.walk(route('upper-corridor'))
    fight_with_allies(g, UPPER_CHURL, 55)
    g.walk([(1196,-45,856), (1628,122,864)])
    g.rest(1)
    g.save('Upper')
    cross_with_detail(g, '0562ab', 'MQ10BrumaCitadel')
    g.shot('balcony')
    g.save('HighBalcony')


def sigil_keeper(g):
    from verify_bruma_sigil_keeper import KEEPER, PARTY
    g.wait(0, 'Course player MQ10BrumaCitadel ', 180)
    g.walk([(-745,139,5298), (-763,-17,5380), (-718,-198,5480), (-611,-414,5536),
            (-494,-525,5536), (-268,-699,5536), (-58,-732,5536), (165,-728,5536)])
    # Pass on the outside of the bend so the detail can see the Keeper.
    g.walk([(428,-610,5537), (551,-607,5537), (644,-482,5537),
            (704,-307,5536), (722,-124,5536)])
    for guard in PARTY:
        g.wait(0, f'NPC Player defense: actor={guard} target={KEEPER}', 10)
    fight_with_allies(g, KEEPER, 55)
    time.sleep(1)
    g.move('use 09504b')
    time.sleep(1)
    loot_by_title(g, [('keeper-loot', 'sigil key', (530,488,572,444))], columns=(664,706))
    g.click(1082,638)
    time.sleep(1)
    g.rest(1)
    g.save('SigilKey')
    g.walk([(165,-728,5536), (-268,-699,5536), (-494,-525,5536)])
    cross_with_detail(g, '05622a', 'MQ10BrumaCitadelLord')
    g.shot('sigillum')
    g.save('Sigillum')


SIGIL_DEFENDERS = tuple(map(form, (0x95058, 0x95056, 0x95055)))


def sigil_climb(g):
    g.wait(0, 'Course player MQ10BrumaCitadelLord ', 180)
    g.walk(route('sigil-floor'))
    fight_with_allies(g, SIGIL_DEFENDERS[0], 55)
    # An upper patrol can see the party here and prevent waiting.
    g.walk(route('sigil-gallery'))
    # The middle patrol may still be directly above the gallery.
    pos = g.move('locate 095056')
    location = g.wait(pos, r'Course location MQ10BrumaCitadelLord \([-.0-9]+, [-.0-9]+, ([-.0-9]+)')
    upstairs = float(location[1]) > 0
    if not upstairs:
        fight_with_allies(g, SIGIL_DEFENDERS[1], 55)
    upper = route('sigil-top')
    g.walk([(-462,932,-190), (-595,764,-106), (-697,666,-6), *upper[:2]])
    if upstairs:
        fight_with_allies(g, SIGIL_DEFENDERS[1], 55)
    # Stay on the outside of the gallery until the patrol is in reach.
    # Charging straight across the center drops us two floors.
    contact = re.compile(r'(?:melee selection:|native death callback: .*) actor=' + SIGIL_DEFENDERS[2])
    index = 2
    while index < 6 and not contact.search(g.since(0)):
        x, y, z = upper[index]
        g.move(f'step {x} {y} {z}', interrupt=contact)
        index += 1
    fight_with_allies(g, SIGIL_DEFENDERS[2], 55)
    g.walk(upper[index:])
    g.rest(1)
    g.move('aim 0c4705 0')
    g.shot('summit')
    g.save('BrumaStone')


def bruma_collapse(g):
    g.wait(0, 'Course player MQ10BrumaCitadelLord ', 180)
    time.sleep(4)
    pos = g.move('use 0c4705')
    g.wait(pos, 'setstage quest=' + FORM + '01e72c stage=50', 100)
    time.sleep(5)
    g.shot('bruma-collapse')
    g.save('BrumaClosed')


def burd_debrief(g):
    g.wait(0, 'Course player BrumaOblivionGateMQ10 ', 180)
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'true':
        g.key('f')
        time.sleep(1)
    pos = g.move('talk 036264', 45)
    g.dialogue(pos, '026eec')
    g.shot('debrief')
    g.click(987,656)
    time.sleep(1)
    g.save('Debrief')


def report_gate(g):
    from run_dark_brotherhood import wait_until
    g.wait(0, 'Course player BrumaOblivionGateMQ10 ', 180)
    time.sleep(3)
    travel(g, 'Cloud Ruler Temple')
    g.walk(route('return-temple'))
    cross(g, '031494', 'CloudRulerTempleGreatHall')
    wait_until(g, 10)
    pos, cell = approach_jauffre(g, follow_outside=True, follow_east=True)
    g.dialogue(pos, '026ea8')
    g.shot('report')
    g.key('1')
    g.dialogue(pos, '02711b')
    g.shot('divines')
    g.click(987,656)
    time.sleep(1)
    back_to_hall(g, cell)
    g.save('GateReport')


def back_to_hall(g, cell):
    if cell == 'CloudRulerTempleWestWing':
        g.walk([(144,269,-130), (169,397,-108), (167,483,-44), (206,565,0), (274,635,0)])
        cross(g, '03fe82', 'CloudRulerTempleGreatHall')
    elif cell != 'CloudRulerTempleGreatHall':
        ref = '000afd' if cell == 'CloudRulerTempleEastWing' else '031494'
        pos = g.move('talk ' + ref, 60)
        g.wait(pos, 'Course player CloudRulerTempleGreatHall ', 90)


def divines(g):
    g.wait(0, 'Course player CloudRulerTempleGreatHall ', 180)
    pos = g.move('talk 01e745', 60)
    g.dialogue(pos, '026d58')
    g.shot('blood')
    g.click(987,656)
    time.sleep(1)
    g.save('DivineBlood')
    # Let Jauffre finish leaving the hall before following his patrol.
    time.sleep(7)
    pos, cell = approach_jauffre(g, follow_outside=True, follow_east=True)
    g.dialogue(pos, '036645')
    g.key('1')
    g.dialogue(pos, '036668')
    g.shot('sancre')
    g.click(987,656)
    time.sleep(1)
    back_to_hall(g, cell)
    g.save('SancreKey')


def sancre_road(g):
    g.wait(0, 'Course player CloudRulerTempleGreatHall ', 180)
    g.walk([(0,-208,-383)])
    cross(g, '031468', 'CloudRulerTempleExterior')
    g.walk(route('return-temple')[-2:0:-1])
    g.walk(route('sancre-road')[:90])
    g.shot('foothills')
    g.save('Foothills')


def sancre_ridge(g):
    g.wait(0, 'Course player ', 180)
    g.walk(route('sancre-road')[90:180])
    g.shot('ridge')
    g.save('SancreRidge')


def sancre_entry(g):
    g.wait(0, 'Course player ', 180)
    g.walk(route('sancre-road')[180:])
    g.move('aim 092e65 90')
    g.shot('ruins')
    g.save('SancreApproach')
    cross(g, '092e65', 'SancreTor01')
    g.save('SancreEntry')


SANCRE_GATE_EVENTS = [
    'result=animated ref=' + form(0x33FEB),
    f'playgroup ref={form(0x96A12)} group=forward played=true',
    f'playgroup ref={form(0x96A0B)} group=forward played=true',
    f'enablelinkedpathpoints object={form(0x96A0B)} changed=true',
    f'activate-script ref={form(0x96A0B)} activator={form(0x96A12)}',
]


def sancre_descent(g):
    g.wait(0, 'Course player SancreTor01 ', 180)
    path = route('sancre-descent')
    g.walk(path[:13])
    pos = g.move('use 033feb')
    g.wait(pos, SANCRE_GATE_EVENTS[0])
    time.sleep(3)
    # The second wooden door (08ae7e) starts open.
    g.walk(path[13:])
    g.move('aim 096a12 36')
    g.shot('lever')
    pos = g.move('use 096a12')
    g.wait(pos, SANCRE_GATE_EVENTS[-1])
    time.sleep(8)
    g.save('SancreGate')


def check_sancre_gate(state):
    refs = {r['key']: r['custom_state'] for r in state['references']}
    lever = form(0x96A12)
    for ref, source in [(lever, 'dynamic:player:0000000000000001'), (form(0x96A0B), lever)]:
        data = refs[ref]
        require(data.get('obscript.last_activator') == source
                and data.get('obscript.animation_group') == 'forward'
                and data.get('obscript.animation_progress', 0) >= .99,
                f'Incomplete Sancre Tor lever or gate activation at {ref}')


RIELUS_LINES = ('036647', '036662', '036666', '036667')


def rielus(g):
    g.wait(0, 'Course player SancreTor01 ', 180)
    path = route('rielus')
    g.walk(path[:17])
    g.key('f')
    hit = re.compile('melee hit committed: actor=' + form(0x364C8) + ' .*victim=dynamic:player')
    pos = g.mark()
    for x, y, z in path[17:]:
        g.move(f'step {x} {y} {z}', interrupt=hit)
        if hit.search(g.since(pos)):
            break
    g.kill('0364c8', 55, reach=118, counter=True)
    g.key('f')
    g.dialogue(pos, RIELUS_LINES[0])
    g.shot('spirit')
    for line in RIELUS_LINES[1:]:
        g.key('1')
        g.dialogue(pos, line)
    g.click(988,655)
    time.sleep(2)
    g.save('RielusFreed')


def check_freed_blades(state, cell, freed):
    from verify_sancre_shrine import QUEST
    quest = next(q for q in state['quests'] if q['quest'] == QUEST)
    ghosts = (0x364C9, 0x364CD, 0x364BE, 0x35DAD)
    spirits = {r['key'] for r in state['references']
               if r['enabled'] and r['custom_state'].get('obscript.ghost') is True}
    script = next(s for s in state['script_instances'] if s['unit'] == form(0x26EAC) + '@oblivion.esm/quest/unit=0')
    require(state['player']['cell'] == form(cell) and state['player']['actor_values']['health.current'] > 0
            and quest['running'] and quest['stage'] == 49 + freed
            and all((form(ghost) in spirits) == (i < freed) for i, ghost in enumerate(ghosts))
            and script['locals'][0] == {'type': 'number', 'value': freed}, f'Expected {freed} freed Blades')


def judgment(g):
    g.wait(0, 'Course player SancreTor01 ', 180)
    g.walk(route('sancre-exit'))
    cross(g, '033fd3', 'SancreTorHub')
    g.walk(route('sancre-hub'))
    g.move('aim 0341fc 60')
    g.shot('hall')
    cross(g, '0341fc', 'SancreTor02')
    g.save('Judgment')


def casnar(g):
    g.wait(0, 'Course player SancreTor02 ', 180)
    path = route('casnar')
    g.walk(path[:10])
    pos = g.move('use 096a4d')
    g.wait(pos, 'result=animated ref=' + form(0x96A4D))
    time.sleep(3)
    # The western door (08dda5) is already open.
    g.walk(path[10:])
    g.key('f')
    time.sleep(1)
    g.kill('0364ce', 55, reach=118, counter=True)
    g.key('f')
    g.wait(pos, f'moveto ref={form(0x364CD)} marker={form(0x364CE)}')
    time.sleep(1)
    g.walk(path[-2:-1])
    g.move('aim 0364cd 78')
    g.shot('casnar')
    g.save('CasnarFreed')


def pass_hostiles(g, path, hostiles, *, radius=155):
    for x, y, z in path:
        step = f'step {x} {y} {z}'
        # Several ghosts can crowd the same landing. Recheck after each
        # fight, with at most one engagement per listed actor per step.
        remaining = list(hostiles)
        while True:
            try:
                g.move(step)
                break
            except TimeoutError:
                g.move('idle')
                for actor in remaining:
                    pos = g.move(f'blocker {actor} {radius}')
                    if g.wait(pos, r'Course blocked (true|false)')[1] == 'true':
                        pos = g.move('stance')
                        if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
                            g.key('f')
                            time.sleep(1)
                        g.kill(actor, 55, reach=115)
                        remaining.remove(actor)
                        break
                else:
                    raise


def prison_entrance(g):
    g.wait(0, 'Course player SancreTor02 ', 180)
    pass_hostiles(g, route('casnar')[-3::-1], ('096aa0', '096a9e', '08dde4', '08ddde', '096a2b'))
    cross(g, '0344b2', 'SancreTorHub')
    g.walk(route('prison-hall'))
    cross(g, '0341fe', 'SancreTor03')
    time.sleep(2)
    g.shot('prison')
    g.save('PrisonEntrance')


WARDEN_EVENTS = [
    f'playgroup ref={form(0x5151B)} group=forward played=true',
    f'playgroup ref={form(0x5151A)} group=forward played=true',
    f'activate-script ref={form(0x5151A)} activator={form(0x5151B)}',
    'actor=' + form(0x35DE3) + ' killer=dynamic:player',
    'result=animated ref=' + form(0xB1301),
]


def warden(g):
    g.wait(0, 'Course player SancreTor03 ', 180)
    path = route('warden')
    # Use the lever from activation range. A ghost can occupy its exact position.
    g.walk(path[:9])
    pos = g.move('use 05151b')
    g.wait(pos, WARDEN_EVENTS[2])
    time.sleep(6)
    g.walk(path[9:])
    g.kill('035de3', 55, reach=118, counter=True)
    time.sleep(2)
    g.save('WardenDefeated')
    g.move('use 035de3')
    time.sleep(1)
    loot_by_title(g, [('kastav', 'kastav', (530,488,572,444))], columns=(664,706,748))
    g.click(1082,638)
    time.sleep(1)
    g.save('KastavKeyTaken')
    pos = g.move('use 0b1301')
    g.wait(pos, WARDEN_EVENTS[-1])
    time.sleep(3)
    g.move('step 3532 5345 -144')
    g.save('BeyondPrisonDoor')


def valdemar(g):
    g.wait(0, 'Course player SancreTor03 ', 180)
    path = route('valdemar')
    g.walk(path)
    pos = g.mark()
    g.kill('0364bf', 55, reach=118, counter=True)
    g.wait(pos, f'moveto ref={form(0x364BE)} marker={form(0x364BF)}')
    g.walk(path[-2:-1])
    g.move('aim 0364be 78')
    g.shot('valdemar')
    g.save('ValdemarFreed')


def catacombs_hall(g):
    g.wait(0, 'Course player SancreTor03 ', 180)
    # Ghosts can cast from the far side of the rubble at the stair landing.
    pass_hostiles(g, route('valdemar')[-3::-1],
                  ('0b12d8', '0b12db', '0b12de', '0b12d9', '0b12da', '0b12dc'), radius=240)
    g.walk([(3532,5345,-144), (3531,5228,-144), (3528,4999,-144)])
    warden_path = route('warden')
    pass_hostiles(g, warden_path[:9:-1], ('0b12dc', '0b12dd'))
    # Keep west of the ghost at the prison lever on the way out.
    g.move('step 2524 3313 -400')
    g.walk(warden_path[8::-1])
    cross(g, '035db2', 'SancreTorHub')
    g.save('PrisonReturn')
    g.walk(route('prison-hall')[::-1])
    cross(g, '0341fc', 'SancreTor02')
    g.walk(route('catacombs-hall'))
    cross(g, '0344b1', 'SancreTor04')
    time.sleep(2)
    g.shot('catacombs')
    g.save('CatacombsHall')


ALAIN_STAIRS = [(6780,-8530,624), (6782,-8353,624), (6785,-8124,624), (6782,-7815,624),
                (6780,-7500,450), (6779,-7394,384), (6903,-7289,384), (7121,-7490,386)]


def alain(g):
    g.wait(0, 'Course player SancreTor04 ', 180)
    g.walk(ALAIN_STAIRS)
    pos = g.mark()
    g.kill('033cd9', 55, reach=118, counter=True)
    g.wait(pos, f'moveto ref={form(0x35DAD)} marker={form(0x33CD9)}')
    g.walk(ALAIN_STAIRS[-2:-1])
    g.move('aim 035dad 78')
    g.shot('alain')
    g.save('AlainFreed')


SHRINE_STAGES = [f'setstage quest={form(0x1E72B)} stage={stage}' for stage in (55, 56, 70, 80)]


def tiber_tomb(g):
    g.wait(0, 'Course player SancreTor04 ', 180)
    g.walk(ALAIN_STAIRS[-3::-1])
    cross(g, '033ca8', 'SancreTor02')
    g.walk(route('catacombs-hall')[::-1])
    cross(g, '0344b2', 'SancreTorHub')
    g.walk(route('shrine-hall'))
    pos = g.mark()
    cross(g, '03c03e', 'SancreTorTomb')
    g.wait(pos, SHRINE_STAGES[2], 480)
    g.save('ShrineDispelled')
    g.walk(route('tiber-tomb'))
    g.move('aim 033c3e 15')
    g.shot('armor')
    pos = g.move('use 033c3e')
    g.wait(pos, SHRINE_STAGES[3])
    time.sleep(1)
    g.save('ArmorRecovered')


def sancre_return(g):
    g.wait(0, 'Course player SancreTorTomb ', 180)
    g.rest(8)
    g.walk(route('tiber-tomb')[::-1])
    cross(g, '033c47', 'SancreTorHub')
    g.walk(route('shrine-hall')[:6:-1] + route('sancre-hub')[7::-1])
    cross(g, '0341fb', 'SancreTor01')
    g.walk(route('sancre-exit')[::-1])
    g.walk(route('rielus')[-2::-1])
    g.walk(route('sancre-descent')[::-1])
    pos = g.move('use 033fd2')
    g.wait(pos, 'result=teleport ref=' + form(0x33FD2))
    g.wait(pos, 'Course player (?!SancreTor01 )', 90)
    g.shot('daylight')
    for actor in ('0087a6', '165bda', '165bd8'):
        pos = g.move('blocker ' + actor + ' 450')
        if g.wait(pos, r'Course blocked (true|false)')[1] == 'true':
            g.kill(actor, 48, reach=115, counter=True)
    g.save('SancreReturn')


def check_cuirass(state, cell):
    from verify_sancre_shrine import ARMOR, QUEST
    player = state['player']
    quest = next(q for q in state['quests'] if q['quest'] == QUEST)
    require(player['cell'] == form(cell) and player['actor_values']['health.current'] > 0
            and quest['running'] and quest['stage'] == 80 and count(player, ARMOR) == 1,
            'Expected the living player carrying Tiber Septim’s armor')
    owner = next(i['script_owner'] for i in player['inventory'] if i['base'] == form(ARMOR))
    require(owner and any(i['context'] == owner and i['unit'] == form(0x26EAE) + '@oblivion.esm/object/unit=0'
                          for i in state['script_instances']), 'Missing armor script')
    return owner


def carry_armor(g):
    from run_dark_brotherhood import wait_until
    g.wait(0, 'Course player SancreTorCenter ', 180)
    # Clear the ruined battlements before fighting the pursuing archers.
    road = route('sancre-road')[:-44:-1]
    # Intercept the two bandits on the road below the battlements.
    # They can follow far enough to prevent travel even after losing sight.
    g.walk(road[:21])
    for actor in ('0a7108', '0a7111'):
        pos = g.move('blocker ' + actor + ' 1400')
        if g.wait(pos, r'Course blocked (true|false)')[1] == 'true':
            g.kill(actor, 52, reach=115, counter=True)
    for section in (road[21:-16], road[-16:-9]):
        g.walk(section)
        # A skeleton can stop here to shoot and fall behind on the climb.
        for actor, radius in (('165bd0', 1200), ('165be4', 1500)):
            pos = g.move(f'blocker {actor} {radius}')
            if g.wait(pos, r'Course blocked (true|false)')[1] == 'true':
                g.kill(actor, 52, reach=115, counter=True)
    defensive_walk(g, road[-9:])
    for actor in ('165bd8', '165bd9', '165bd7', '165bd6', '165be4', '0a7111'):
        pos = g.move('blocker ' + actor + ' 1800')
        if g.wait(pos, r'Course blocked (true|false)')[1] == 'true':
            g.kill(actor, 52, reach=115, counter=True)
    time.sleep(3)
    travel(g, 'Cloud Ruler Temple')
    g.walk(route('return-temple'))
    cross(g, '031494', 'CloudRulerTempleGreatHall')
    wait_until(g, 10)
    g.move('aim 01e745 72')
    g.shot('temple')
    g.save('ArmorAtTemple')


def deliver_armor(g):
    g.wait(0, 'Course player CloudRulerTempleGreatHall ', 180)
    pos = g.move('talk 01e745', 60)
    g.wait(pos, 'Native dialogue menu: actor=' + form(0x1E745))
    time.sleep(1)
    g.click(967,409)
    g.dialogue(pos, '026d6e')
    g.shot('cuirass')
    for info in ('026ef5', '026efd'):
        g.key('1')
        g.dialogue(pos, info)
    g.click(987,656)
    time.sleep(1)
    g.save('MiscarcandAssigned')


def miscarcand_road(g):
    g.wait(0, 'Course player CloudRulerTempleGreatHall ', 180)
    g.walk([(0,-208,-383)])
    cross(g, '031468', 'CloudRulerTempleExterior')
    travel(g, 'Kvatch')
    g.walk(route('miscarcand-road')[:82])
    g.shot('west-weald')
    g.save('WestWeald')


def miscarcand_entry(g):
    g.wait(0, 'Course player ', 180)
    g.walk(route('miscarcand-road')[82:])
    g.move('aim 02eed4 90')
    g.shot('ruin')
    g.save('MiscarcandApproach')
    pos = g.mark()
    cross(g, '02eed4', 'Miscarcand01')
    g.wait(pos, f'setstage quest={form(0x1E72E)} stage=20')
    g.save('MiscarcandEntrance')


PIT_SWITCH = (0x14F84, 0x14F7B)
PIT_EVENTS = ['result=animated ref=' + form(0x94FE4),
              f'activate-script ref={form(PIT_SWITCH[1])} activator={form(PIT_SWITCH[0])}']


def miscarcand_pit(g):
    g.wait(0, 'Course player Miscarcand01 ', 180)
    path = route('miscarcand-pit')
    guards = ('014f82', '0c5b44', '014f80')
    pass_hostiles(g, path[:27], guards)
    pos = g.move('use 094fe4')
    g.wait(pos, PIT_EVENTS[0])
    time.sleep(3)
    # The next gate starts open. Drop off the south edge of the bridge.
    pass_hostiles(g, path[27:33], guards)
    g.shot('bridge')
    pass_hostiles(g, path[33:], guards)
    pos = g.move('use 014f84')
    g.wait(pos, PIT_EVENTS[1])
    time.sleep(4)
    g.save('PitSwitch')


SHORTCUT = f'activate-script ref={form(0x18276)} activator={form(0x94FE9)}'


def sel_vanua(g):
    g.wait(0, 'Course player Miscarcand01 ', 180)
    path = route('sel-vanua')
    guards = ('014f82', '0c5b44', '014f80')
    pos = g.mark()
    pass_hostiles(g, path[:9], guards)
    g.wait(pos, SHORTCUT)
    pass_hostiles(g, path[9:], guards)
    cross(g, '0162ff', 'Miscarcand02')
    g.shot('vanua')
    g.save('SelVanuaEntrance')


VANUA_SWITCH = (0x14F6D, 0x14F69)
VANUA_GATES = ('009702', '024672', '02465d')
VANUA_ACTIVATION = f'activate-script ref={form(VANUA_SWITCH[1])} activator={form(VANUA_SWITCH[0])}'


def defensive_walk(g, points):
    # The goblins and undead also fight one another. Only counter an
    # attacker that actually hit Bendu, then resume the interrupted step.
    hit = re.compile(r'melee hit committed: actor=content:oblivion.esm:(\w+).*victim=dynamic:player')
    for x, y, z in points:
        step = f'step {x} {y} {z}'
        for _ in range(6):
            pos = g.move(step, interrupt=hit)
            attack = hit.search(g.since(pos))
            if not attack:
                break
            actor = attack[1]
            pos = g.move(f'blocker {actor} 220')
            if g.wait(pos, r'Course blocked (true|false)')[1] == 'true':
                g.kill(actor, 55, reach=115, counter=True)
            else:
                # Don't let repeated blows from beyond reach pin us in place.
                g.move(step)
                break
        else:
            raise TimeoutError('Unable to advance at ' + step)


def vanua_gallery(g):
    g.wait(0, 'Course player Miscarcand02 ', 180)
    path = route('vanua-gallery')
    for section, ref in zip((path[:23], path[23:63], path[63:69]), VANUA_GATES):
        defensive_walk(g, section)
        if ref == '02465d':
            # A patrol can open this gate before the player arrives.
            try:
                g.move('step 7043 2506 -936', 5)
                continue
            except TimeoutError:
                g.move('idle')
        pos = g.move('use ' + ref)
        g.wait(pos, 'result=animated ref=' + FORM + ref)
        time.sleep(3)
    defensive_walk(g, path[69:])
    g.move('aim 014f6d 15')
    g.shot('switch')
    pos = g.move('use 014f6d')
    g.wait(pos, VANUA_ACTIVATION)
    time.sleep(4)
    g.save('SelVanuaSwitch')


def morimath(g):
    g.wait(0, 'Course player Miscarcand02 ', 180)
    defensive_walk(g, route('morimath'))
    cross(g, '016300', 'Miscarcand03')
    time.sleep(2)
    g.shot('morimath')
    g.save('MorimathEntrance')


def welkynd(g):
    g.wait(0, 'Course player Miscarcand03 ', 180)
    path = route('welkynd')
    defensive_walk(g, path[:31])
    pos = g.move('use 024e76')
    g.wait(pos, 'result=animated ref=' + form(0x24E76))
    time.sleep(3)
    defensive_walk(g, path[31:])
    g.move('aim 01e6fc 0')
    g.shot('crystal')
    g.save('BeforeGreatStone')
    pos = g.move('use 01e6fc')
    g.wait(pos, f'setstage quest={form(0x1E72E)} stage=30')
    time.sleep(1)
    g.save('GreatWelkyndStone')


def king_key(g):
    g.wait(0, 'Course player Miscarcand03 ', 180)
    g.save('KingsPassage')
    defensive_walk(g, route('welkynd')[-1:-7:-1])
    g.kill('018138', 67, attempts=30, reach=115, counter=True)
    time.sleep(2)
    g.move('use 018138')
    time.sleep(1)
    loot_by_title(g, [('king', 'miscarcand key', (530,488,572,444))], columns=(664,706,748,790))
    g.click(1082,638)
    time.sleep(1)
    g.save('MiscarcandKingKey')


SECRET_EXIT_EVENTS = [
    'result=animated ref=' + form(0xC58BA),
    'result=teleport ref=' + form(0x162FC),
    f'activate-script ref={form(0x9382C)} activator={form(0x9386C)}',
    f'activate-script ref={form(0x9382D)} activator={form(0x9382C)}',
    'result=teleport ref=' + form(0x16123),
]


def secret_exit(g):
    g.wait(0, 'Course player Miscarcand03 ', 180)
    path = route('kings-passage')
    defensive_walk(g, path[:16])
    pos = g.move('use 0c58ba')
    g.wait(pos, SECRET_EXIT_EVENTS[0])
    time.sleep(3)
    defensive_walk(g, path[16:])
    cross(g, '0162fc', 'Miscarcand01')
    g.walk(route('secret-exit'))
    cross(g, '016123', 'MiscarcandExterior02')
    g.shot('escape')
    g.save('EscapedMiscarcand')


def stone_hall(g):
    g.wait(0, 'Course player MiscarcandExterior02 ', 180)
    for actor in ('18a7e9', '18a7ea'):
        pos = g.move(f'blocker {actor} 800')
        if g.wait(pos, r'Course blocked (true|false)')[1] == 'true':
            g.kill(actor, 48, reach=115, counter=True)
    time.sleep(3)
    travel(g, 'Cloud Ruler Temple')
    g.walk(route('return-temple'))
    pos = g.mark()
    cross(g, '031494', 'CloudRulerTempleGreatHall')
    g.walk([(0,-208,-383)])
    g.wait(pos, f'setstage quest={form(0x1E72E)} stage=25', 120)
    g.move('aim 01e745 72')
    g.shot('counsel')
    g.wait(pos, f'setstage quest={form(0x1E72E)} stage=27', 180)
    g.save('StoneAtTemple')


def deliver_stone(g):
    g.wait(0, 'Course player CloudRulerTempleGreatHall ', 180)
    pos = g.move('talk 01e745', 60)
    g.dialogue(pos, '0270ea')
    for info in ('0a31c4', '0270ff'):
        g.key('1')
        g.dialogue(pos, info)
    g.shot('welkynd')
    for info in ('026ef7', '027101', '027102', '09ce82', '09ce83', '09ce84', '027103'):
        g.key('1')
        g.dialogue(pos, info)
    g.click(987,656)
    time.sleep(1)
    g.save('DefenseOfBrumaAssigned')


def place_stone(g):
    from verify_ritual_stone import MARTIN, PACKAGE
    g.wait(0, 'Course player CloudRulerTempleGreatHall ', 180)
    g.wait(0, f'Native AI package done: actor={MARTIN} package={PACKAGE}', 120)
    g.move('aim 067a33 22')
    time.sleep(1)
    g.shot('altar')
    g.save('RitualStonePlaced')


def council_road(g):
    g.wait(0, 'Course player CloudRulerTempleGreatHall ', 180)
    g.walk([(0,-208,-383)])
    cross(g, '031468', 'CloudRulerTempleExterior')
    travel(g, 'Castle Bruma')
    pos = g.move('clock')
    hour = int(g.wait(pos, r'Course hour (\d+)')[1])
    if not 9 <= hour < 16:
        g.rest((9 - hour) % 24)
    g.walk(route('castle-bruma')[-9:])
    cross(g, '0303f0', 'BrumaCastleGreatHall')
    g.move('aim 036276 70')
    g.shot('audience')
    g.save('CouncilSummons')


def countess(g):
    g.wait(0, 'Course player BrumaCastleGreatHall ', 180)
    g.walk(route('throne'))
    pos = g.move('talk 036276', 60)
    g.dialogue(pos, '0272bc')
    g.shot('topics')
    g.click(958,409)
    g.dialogue(pos, '02771c')
    g.shot('carvain')
    for info in ('027746', '02777a'):
        g.key('1')
        g.dialogue(pos, info)
    g.click(987,656)
    time.sleep(1)
    g.save('CountessAgrees')


CHAPEL_AISLE = [(-792,19,-584), (-650,221,-596), (-296,212,-596), (-20,232,-640),
                (123,150,-640), (78,-6,-640), (213,-5,-640)]


def council(g):
    g.wait(0, 'Course player BrumaCastleGreatHall ', 180)
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'true':
        g.key('f')
    g.walk(reversed(route('throne')))
    pos = g.move('use 036044')
    g.wait(pos, 'Course player BrumaExterior', 90)
    g.walk(route('chapel-road'))
    # Wait outside so the council can assemble without crowding the pews.
    g.rest(1)
    # Outside, the loaded door position can lag behind her travel package.
    g.wait(0, 'actor=' + FORM + '036276 package=' + FORM + '0376b9 .*reason=ambush-location-reached', 180)
    cross(g, '03040c', 'BrumaChapel')
    g.walk(CHAPEL_AISLE[:4])
    for _ in range(36):
        pos = g.move('locate 036276')
        loc = g.wait(pos, r'Course location (\w+) \(([-.0-9]+),')
        if loc[1] == 'BrumaChapel' and float(loc[2]) > 420:
            break
        time.sleep(5)
    else:
        raise TimeoutError('Countess did not reach the front of the Chapel of Talos')
    g.walk(CHAPEL_AISLE[4:])
    g.move('aim 01e745 60')
    time.sleep(2)
    g.shot('chapel')
    g.save('CouncilAssembled')


def deploy(g):
    g.wait(0, 'Course player BrumaChapel ', 180)
    pos = g.move('talk 036276', 60)
    g.dialogue(pos, '0272bd')
    g.key('2')
    g.dialogue(pos, '027783')
    g.shot('order')
    g.click(987,656)
    g.wait(pos, f'evp actor={form(0x03626B)} evaluated=true', 60)
    time.sleep(2)
    g.save('DeploymentSettled')


def bruma_east(g):
    g.wait(0, 'Course player BrumaChapel ', 180)
    # The central staircase leads downstairs to the locked Chapel Hall.
    g.walk(reversed(CHAPEL_AISLE))
    pos = g.move('use 03088d', 35)
    g.wait(pos, 'Course player BrumaExterior', 90)
    g.walk(route('bruma-east'))
    g.move('aim 00360c 50')
    g.shot('east')
    cross(g, '00360c', 'BrumaTamrielExterior01')
    g.save('BrumaEastGateDefense')


def battlefield(g):
    from verify_bruma_council import DEFENSE
    g.wait(0, 'Course player BrumaTamrielExterior01 ', 180)
    g.walk(route('battlefield'))
    g.wait(0, f'setstage quest={DEFENSE} stage=40', 300)
    g.save('BattlefieldReunion')
    g.wait(0, f'setstage quest={DEFENSE} stage=41', 120)
    # Martin walks the line while speaking. Stop tracking him after the
    # opening few seconds so we can save during the address even as he moves.
    try:
        g.move('aim 01e745 65', 5)
    except TimeoutError:
        g.move('idle')
    g.shot('speech')
    g.save('MartinAddressesBruma')
    g.wait(0, f'say topic={form(0x03D05E)} info={form(0x03D063)}', 150)
    g.save('SpeechFinished')


def first_wave(g):
    from verify_bruma_first_wave import DEFENSE, SPAWNS
    g.wait(0, 'Course player BrumaMQ13Battlefield01 ', 180)
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
    g.move('aim 03aba4 110')
    g.wait(0, f'setstage quest={DEFENSE} stage=45', 120)
    for marker in SPAWNS:
        g.wait(0, 'Native PlaceAtMe actor=.*source=' + marker, 20)
    g.shot('wave')
    g.save('DefendingMartin')


def hold_line(g, bases, stage):
    from verify_bruma_gates import DEFENSE, MARTIN
    from oblivion_campaign_runtime import RetryableAction
    opened = re.compile(f'setstage quest={DEFENSE} stage={stage}\\b')
    spawn = re.compile('Native PlaceAtMe actor=dynamic:native-reference:\\w+ base=' + FORM
                       + r'(\w+) requested=\S+ source=' + FORM + r'03aba[1-9]\b')
    for turn in range(180):
        trace = g.since(0)
        if f'actor={MARTIN} killer=' in trace:
            raise RetryableAction('Martin fell at Bruma')
        if opened.search(trace):
            return
        for base in spawn.findall(trace):
            if base not in bases:
                bases.append(base)
        # Moving enemies can pull us through our own line. Break pursuit
        # and check the next group instead of chasing a single combatant.
        try:
            pos = g.move('defend ' + bases[turn % len(bases)], 7, interrupt=opened)
        except TimeoutError:
            g.move('idle')
            continue
        if 'Course in reach ' in g.since(pos):
            g.x('mousedown', 1, 'sleep', '.62', 'mouseup', 1, 'sleep', '.65')
        else:
            time.sleep(.3)
    raise TimeoutError(f'Bruma gate stage {stage}')


def siege(g):
    from verify_bruma_first_wave import wave
    from verify_bruma_gates import GREAT_GATE, MARTIN
    g.protected_actor = MARTIN
    g.wait(0, 'Course player BrumaMQ13Battlefield01 ', 180)
    bases = sorted({base[-6:] for _, base in wave(loaded_snapshot(g.out)).values()})
    require(bases, 'No attackers in the first wave')
    for stage, name in [(46, 'SecondGateOpen'), (47, 'ThirdGateOpen'), (100, 'GreatGateOpen')]:
        hold_line(g, bases, stage)
        if stage == 100:
            g.move('aim 02756e 300')
            g.shot('great')
        g.save(name)
    # Keep the rush to the portal in this attempt. A reload in the middle
    # of the melee can leave Martin one hit from death with no time to help.
    pos = g.move('use 02756e', 120)
    g.wait(pos, 'Course player MQ14OblivionEntrance ', 120)
    g.wait(pos, f'setstage quest={GREAT_GATE} stage=20', 60)
    time.sleep(2)
    g.shot('engine')
    g.save('InsideGreatGate')


def guard_tower(g):
    g.wait(0, 'Course player MQ14OblivionEntrance ', 180)
    g.move('aim 09c258 270')
    g.shot('tower')
    pos = g.move('use 09c258', 120)
    g.wait(pos, 'Course player MQ14OblivionTowerRight01 ', 90)
    g.save('GreatGateGuardTower')


def masher(g):
    g.wait(0, 'Course player MQ14OblivionTowerRight01 ', 180)
    g.move('use 09c12d')
    # Stand beside the central shaft until the lift reaches the upper landing.
    g.move('step -60 0 525', 50)
    g.move('step -346 20 482')
    g.save('GreatGateLiftLanding')
    g.walk(route('masher-ramp'))
    pos = g.move('talk 016667', 25)
    g.wait(pos, 'Course player MQ14OblivionGate ', 90)
    g.move('aim 046002 150')
    g.shot('bridge')
    g.save('GreatGateTowerBridge')


def north_tower(g):
    g.wait(0, 'Course player MQ14OblivionGate ', 180)
    pos = g.move('use 046002', 65)
    g.wait(pos, 'Course player MQ14OblivionTowerRight02 ', 90)
    # The east descent ends on the wrong bank of the lava channel.
    g.walk([(-93,-314,2524), (-258,-237,2524), (-352,-117,2524)])
    pos = g.move('use 01666e')
    g.wait(pos, 'result=teleport ref=' + form(0x01666E))
    g.wait(pos, 'Course player ', 90)
    g.move('aim 0462a1 0')
    g.shot('west')
    pos = g.move('use 0462a1', 60)
    g.wait(pos, 'Course player MQ14OblivionTowerLeft02 ', 90)
    g.walk(route('west-descent'))
    pos = g.move('use 016680')
    g.wait(pos, 'result=teleport ref=' + form(0x016680))
    g.wait(pos, 'Course player ', 90)
    g.save('GreatGateWestRoad')


def smoke(g):
    g.wait(0, 'Course player ', 180)
    g.walk([(-3209,4749,964), (-3204,5038,956), (-3180,5343,950)])
    pos = g.move('use 0462a6', 65)
    g.wait(pos, 'Course player MQ14OblivionCaveInterior ', 90)
    time.sleep(1)
    g.shot('smoke')
    g.save('SmokeAndScorch')


def smoke_passage(g):
    g.wait(0, 'Course player MQ14OblivionCaveInterior ', 180)
    # Drop through the opening in the entry floor to the lower passage.
    g.walk(route('smoke-passage'))
    g.shot('passage')
    cross(g, '017538', 'MQ14OblivionTowerLeft03')
    g.save('GreatGateNorthGuard')


def rampart(g):
    g.wait(0, 'Course player MQ14OblivionTowerLeft03 ', 180)
    g.move('step -209 37 533', 50)
    defensive_walk(g, route('rampart-rise'))
    pos = g.move('use 00b516')
    g.wait(pos, f'activate-script ref={form(0x09C233)} activator={form(0x00B516)}')
    g.shot('latch')
    time.sleep(3)
    g.save('GreatGateRampartOpen')


def world_breaker(g):
    g.wait(0, 'Course player MQ14OblivionTowerLeft03 ', 180)
    g.walk(route('rampart-down'))
    cross(g, '016681', 'MQ14OblivionTower')
    road = route('breaker-road')
    g.walk(road[:3])
    g.move('aim 0462a5 410')
    g.shot('citadel')
    g.walk(road[3:])
    cross(g, '0462a5', 'MQ14OblivionCitadel')
    g.save('WorldBreaker')


def heal_minor_wounds(g):
    g.key('Tab')
    time.sleep(1)
    g.click(854,478)
    time.sleep(.5)
    g.key('Escape')
    time.sleep(.7)
    for _ in range(3):
        pos = g.mark()
        g.key('c')
        g.wait(pos, 'native cast release: spell=' + FORM + '(?:027442|000136) applied=1', 6)
        time.sleep(1.6)


def breaker_key(g):
    g.wait(0, 'Course player MQ14OblivionCitadel ', 180)
    g.move('idle', 60)
    heal_minor_wounds(g)
    g.walk(route('keeper-pool'))
    g.kill('09c227', 55, reach=115, counter=True)
    time.sleep(1)
    g.move('use 09c227')
    time.sleep(1)
    loot_by_title(g, [('sigil-key', 'sigil key', (488,530,572,444))], columns=(706,664,748))
    g.click(1082,638)
    time.sleep(1)
    g.save('SigilKeeperKey')


def vaults(g):
    g.wait(0, 'Course player MQ14OblivionCitadel ', 180)
    cross(g, '0179b6', 'MQ14OblivionCitadelHall01')
    g.save('VaultsOfEndTimes')
    g.walk(route('vaults'))
    g.shot('vaults')
    pos = g.move('use 0a243f')
    g.wait(pos, 'result=animated ref=' + FORM + '0a243f')
    g.walk(route('vaults-high'))
    cross(g, '017a25', 'MQ14OblivionCitadel')
    g.save('WorldBreakerBalcony')


def great_sigillum(g):
    g.wait(0, 'Course player MQ14OblivionCitadel ', 180)
    g.walk(route('breaker-balcony'))
    cross(g, '017165', 'MQ14OblivionCitadelLord')
    g.save('GreatSigillum')
    g.walk(route('great-sigillum'))
    g.move('aim 03844f 45')
    time.sleep(.6)
    g.shot('great-stone')
    g.save('BeforeGreatSigilStone')


def great_victory(g):
    from verify_great_gate_victory import GREAT_GATE, GATES, STONE
    g.wait(0, 'Course player MQ14OblivionCitadelLord ', 180)
    pos = g.move('use 03844f')
    g.wait(pos, f'setstage quest={GREAT_GATE} stage=45')
    time.sleep(1.5)
    g.shot('victory')
    g.wait(pos, f'additem owner=dynamic:player:.* item={form(STONE)} count=1')
    g.save('GreatSigilStoneTaken')
    g.wait(pos, f'closed-oblivion-gate ref={GATES[-1]}', 120)
    g.wait(pos, 'Course player BrumaMQ13Battlefield02 ', 90)
    time.sleep(2)
    g.save('BattleOfBrumaWon')


def great_delivery(g):
    g.wait(0, 'Course player BrumaMQ13Battlefield02 ', 180)
    # Circle the wreck to the west before closing on Martin from the south.
    g.move('step 36000 155420 24500', 75)
    g.move('step 35900 154000 24400', 65)
    pos = g.move('use 01e745', 75)
    # Martin cannot accept the stone while fighting the last Daedra.
    greeting = 'Native dialogue menu: .*info=' + FORM + '03d7ed'
    clear = 'terminal combat targets retired: actor=' + FORM + '01e745 remaining=0'
    g.wait(pos, greeting + '|' + clear, 120)
    time.sleep(.7)
    if not re.search(greeting, g.since(pos)):
        pos = g.move('use 01e745', 75)
    g.dialogue(pos, '03d7ed')
    g.shot('paradise')
    g.click(987,656)
    time.sleep(1)
    g.save('ParadiseAssigned')


def ritual_return(g):
    g.wait(0, 'Course player BrumaMQ13Battlefield', 180)
    g.move('idle', 60)
    time.sleep(2)
    travel(g, 'Cloud Ruler Temple')
    g.walk(route('return-temple'))
    g.shot('homecoming')
    cross(g, '031494', 'CloudRulerTempleGreatHall')
    g.save('ParadiseAtCloudRulerTemple')


def portal_request(g):
    g.wait(0, 'Course player CloudRulerTempleGreatHall ', 180)
    g.move('idle', 60)
    time.sleep(2)
    g.rest(10)
    pos = g.move('talk 01e745', 60)
    g.dialogue(pos, '027e38')
    g.shot('ritual-ready')
    g.key('1')
    g.dialogue(pos, '027e44')
    g.click(987,656)
    time.sleep(1)
    g.save('MartinOpensPortal')


def savage_garden(g):
    from verify_paradise_portal import MARTIN, LIGHT, PARADISE
    g.wait(0, 'Course player CloudRulerTempleGreatHall ', 180)
    # The conversation can leave Bendu standing on Martin’s casting marker.
    g.move('step 154 774 -383')
    g.wait(0, f'Native AI package done: actor={MARTIN} package={form(0x872D6)}', 180)
    g.save('MartinCastsOpenPortal')
    g.wait(0, f'enable ref={LIGHT}', 90)
    g.move('aim 0653d7 100')
    time.sleep(1)
    g.shot('portal')
    g.save('PortalOpen')
    pos = g.move('use 0653d7', 45)
    g.wait(pos, f'setstage quest={PARADISE} stage=20', 150)
    g.move('idle', 90)
    g.wait(g.mark(), 'Course player ', 60)
    time.sleep(2)
    g.shot('garden')
    g.save('SavageGarden')


def garden_hill(g):
    g.wait(0, 'Course player ', 180)
    g.walk(route('garden-hill'))
    g.shot('hill')
    g.save('SavageGardenHill')
    g.walk(route('garden-descent'))
    g.save('GardenBridgeRoad')


def kathutet(g):
    g.wait(0, 'Course player ', 180)
    greeting = re.compile(f'Native dialogue menu: actor={FORM}03c807 info={FORM}03c93c')
    for point in route('kathutet'):
        if greeting.search(g.since(0)):
            break
        g.move('step ' + ' '.join(map(str, point)), interrupt=greeting)
    if not greeting.search(g.since(0)):
        g.move('talk 03c807', 60, interrupt=greeting)
    g.dialogue(0, '03c93c')
    g.shot('challenge')
    for key, info in [('3', '03e8f3'), ('1', '03e8f4'), ('2', '03e8f7')]:
        g.key(key)
        g.dialogue(0, info)
    g.click(987,656)
    time.sleep(1)
    g.kill('03c807', 55, attempts=40, reach=115, counter=True)
    g.save('KathutetDefeated')


def chosen_bands(g):
    from run_dark_brotherhood import dress
    g.wait(0, 'Course player ', 180)
    # The front pair can pin the player against the bridge. Fight them
    # before trying to reach a third attacker behind them.
    daedra = ['073af1', '073af2', '073af9']
    while daedra:
        for actor in daedra:
            pos = g.move(f'blocker {actor} 130')
            if g.wait(pos, r'Course blocked (true|false)')[1] == 'true':
                g.kill(actor, 42, reach=115, counter=True)
                daedra.remove(actor)
                break
        else:
            break
    pos = g.move('use 03c807')
    time.sleep(1)
    loot_by_title(g, [('chosen', 'bands', (530,488,572,444))])
    g.click(1082,638)
    g.wait(pos, 'setstage quest=' + FORM + '00c20b stage=45')
    time.sleep(1)
    g.save('BandsOfTheChosen')
    dress(g, ['bands'], (325,283,241,199,157,367,409,451,493,535))
    g.wait(pos, 'messagebox text=The Bands glow red briefly')
    # The item script opened a modal above the apparel panel.
    g.click(640, 379)
    time.sleep(.4)
    g.key('Escape')
    time.sleep(1)
    g.save('BandsEquipped')
    # Keep the equipment live through the door's GetEquipped check.
    heal_minor_wounds(g)
    bridge = route('grotto-bridge')
    x = float(g.wait(g.mark(), r'Course player .*? \(([-.0-9]+),')[1])
    g.walk([point for point in bridge if point[0] > x])
    # The rock face stops movement outside the driver's 125-unit use radius.
    g.move('step -2280 1441 469')
    pos = g.move('aim 0374e2 0')
    time.sleep(.5)
    g.key('space')
    g.wait(pos, 'result=teleport ref=' + FORM + '0374e2', 10)
    g.wait(pos, 'Course player ParadiseGrotto01 ', 90)
    g.walk(route('flooded-grotto'))
    pos = g.move('use 0391b6')
    g.wait(pos, 'messagebox text=The bands emit a red glow and the door opens.')
    time.sleep(.8)
    g.shot('admission')
    g.click(640,372)
    g.wait(pos, 'setstage quest=' + FORM + '00c20b stage=50', 60)
    g.wait(pos, 'Course player ParadiseGrotto02 ', 90)
    g.save('ForbiddenGrotto')


def eldamils_offer(g):
    g.wait(0, 'Course player ParadiseGrotto02 ', 180)
    greeting = re.compile(f'Native dialogue menu: actor={FORM}03c808 info={FORM}015746')
    road = route('eldamil')
    defensive_walk(g, road[:12])
    for point in road[12:]:
        if greeting.search(g.since(0)):
            break
        g.move('step ' + ' '.join(map(str, point)), interrupt=greeting)
    if not greeting.search(g.since(0)):
        g.move('talk 03c808', 45, interrupt=greeting)
    g.dialogue(0, '015746')
    for key, info in [('2', '03fbd8'), ('1', '03fbde'), ('1', '03fbe0'), ('1', '03fbe2')]:
        g.key(key)
        g.dialogue(0, info)
    g.shot('eldamil')
    g.key('1')
    g.dialogue(0, '03fbe3')
    g.click(987,656)
    time.sleep(1)
    g.save('EldamilsOffer')


def prisoner_cage(g):
    from verify_paradise_bands import PARADISE
    g.wait(0, 'Course player ParadiseGrotto02 ', 180)
    g.walk(route('inspection'))
    g.move('aim 03cd1f 60')
    g.shot('inspection')
    g.wait(0, f'setstage quest={PARADISE} stage=58', 180)
    g.save('OverseersInspection')
    g.walk(route('cage'))
    g.wait(0, f'setstage quest={PARADISE} stage=60', 60)
    g.move('idle')
    g.save('CageEntry')
    g.wait(0, f'setstage quest={PARADISE} stage=62', 150)
    time.sleep(5)
    g.shot('cage')
    g.wait(0, f'setstage quest={PARADISE} stage=67', 150)
    g.save('AfterCageRide')


def escape_cage(g):
    g.wait(0, 'Course player ParadiseGrotto02 ', 180)
    defensive_walk(g, route('beyond-cage'))
    pos = g.move('use 03af6c')
    g.wait(pos, 'messagebox text=The bands emit a red glow and the door opens.')
    time.sleep(.8)
    g.click(640,372)
    g.wait(pos, 'setstage quest=' + FORM + '00c20b stage=68', 60)
    g.wait(pos, 'Course player ParadiseGrotto03 ', 90)
    g.save('BeyondPrisonerCage')
    greeting = re.compile(f'Native dialogue menu: actor={FORM}03c808 info={FORM}047226')
    for point in route('second-eldamil'):
        if greeting.search(g.since(pos)):
            break
        g.move('step ' + ' '.join(map(str, point)), interrupt=greeting)
    if not greeting.search(g.since(pos)):
        g.move('talk 03c808', 45, interrupt=greeting)
    g.dialogue(pos, '047226')
    if 'messagebox text=The Bands are locked around your wrists' in g.since(pos):
        g.click(640,379)
        time.sleep(.5)
    g.shot('freedom')
    g.key('1')
    g.dialogue(pos, '0473c7')
    g.click(987,656)
    time.sleep(1)
    g.save('EldamilRemovesBands')


def check_eldamil(state, freed, cell=0x3AF12):
    from verify_paradise_bands import BANDS, PARADISE
    quest = next(q for q in state['quests'] if q['quest'] == PARADISE)
    player = state['player']
    require(player['cell'] == form(cell) and player['actor_values']['health.current'] > 0
            and quest['running'] and quest['stage'] == (72 if freed else 68), 'Unexpected grotto or stage')
    require(count(player, BANDS) == int(not freed), 'Wrong number of bands after the cage')
    require(any(a['actor'] == form(0x3C808) and a['phase'] == 0 for a in state['native_actor_life']),
            'Eldamil did not survive')
    if freed:
        require(quest['completed_stages'][-3:] == [68, 70, 72] and form(0x473C7) in state['spoken_dialogue_infos'],
                'Missing Eldamil’s agreement to help')


def terrace(g):
    g.wait(0, 'Course player ParadiseGrotto03 ', 180)
    g.move('idle', 60)
    heal_minor_wounds(g)
    g.walk(route('grotto-depths'))
    g.save('GrottoDepths')
    g.walk(route('grotto-ascent'))
    cross(g, '03afec', 'ParadiseHilltop')
    g.move('idle', 60)
    g.wait(g.mark(), 'Course player ParadiseHilltop ', 60)
    time.sleep(2)
    g.shot('terrace')
    g.save('TerraceOfTheDawn')


def palace(g):
    g.wait(0, 'Course player ParadiseHilltop ', 180)
    g.move('idle', 60)
    time.sleep(2)
    g.rest(1)
    greeting = re.compile(f'Native dialogue menu: actor={FORM}046673 info={FORM}0473c2')
    invited = False
    for point in route('palace'):
        command = 'step ' + ' '.join(map(str, point))
        if not invited:
            g.move(command, interrupt=greeting)
            if not greeting.search(g.since(0)):
                continue
            g.dialogue(0, '0473c2')
            g.shot('invitation')
            g.click(987,656)
            time.sleep(1)
            invited = True
        g.move(command)
    if not invited:
        raise TimeoutError('Missed Ruma’s invitation')
    cross(g, '037841', 'ParadiseCamoranFortress')
    g.save('CaracAgaialor')


def check_palace(state):
    from verify_paradise_return import AMULET, MANKAR, PARADISE
    quest = next(q for q in state['quests'] if q['quest'] == PARADISE)
    require(quest['running'] and quest['stage'] == 75 and form(0x473C2) in state['spoken_dialogue_infos'],
            'Ruma did not invite us inside')
    player = state['player']
    require(player['cell'] == form(0x1FB1E) and player['actor_values']['health.current'] > 0
            and count(player, AMULET) == 0, 'Unexpected palace entry or duplicate Amulet')
    require(any(r['key'] == MANKAR and r['cell'] == player['cell'] and r['enabled'] for r in state['references']),
            'Mankar is missing from Carac Agaialor')


def throne(g):
    from verify_paradise_return import PARADISE
    g.wait(0, 'Course player ParadiseCamoranFortress ', 180)
    g.walk(route('camoran-throne'))
    g.move('aim 03392d 60')
    g.wait(0, f'setstage quest={PARADISE} stage=78', 60)
    time.sleep(3)
    g.shot('mankar')
    g.wait(0, f'setstage quest={PARADISE} stage=80', 240)
    g.save('MankarChallenge')


def collapse(g):
    from verify_paradise_return import AMULET, PARADISE
    g.wait(0, 'Course player ParadiseCamoranFortress ', 180)
    g.kill('03392d', 58, attempts=60, reach=115, counter=True)
    g.wait(0, f'setstage quest={PARADISE} stage=89')
    g.wait(0, 'triggerhitshader strength=4', 60)
    g.shot('collapse')
    g.wait(0, f'setstage quest={PARADISE} stage=90', 120)
    g.wait(0, f'item={form(AMULET)} count=1')
    g.save('AmuletRecovered')
    g.dialogue(0, '03782b')
    for info in ('03782c', '03782f', '037830', '037831', '049815', '04bf99'):
        g.key('1')
        g.dialogue(0, info)
    g.shot('amulet')
    g.click(987,655)
    time.sleep(1)
    g.save('DragonfiresAssigned')


def elder_council(g):
    from verify_paradise_return import MARTIN
    g.protected_actor = MARTIN
    g.wait(0, 'Course player CloudRulerTempleGreatHall ', 180)
    # Give Martin time to recover from the battle at Bruma before the escort.
    g.move('idle', 60)
    time.sleep(2)
    g.rest(1)
    g.walk([(0,-208,-383)])
    cross(g, '031468', 'CloudRulerTempleExterior')
    g.wait(0, f'actor={MARTIN} .*reason=door-transition-complete', 90)
    travel(g, 'Imperial City Palace')
    g.walk(route('elder-council-road'))
    cross(g, '014688', 'ICPalaceElderCouncilChambers')
    g.walk(route('elder-council-floor'))
    g.dialogue(0, '0146ed')
    g.click(985,655)
    g.wait(0, 'dialog-subtitle info=' + form(0x146F0), 90)
    g.shot('messenger')
    g.wait(0, 'startcombat actor=' + form(0xB9832), 120)
    g.save('OcatoRecognizesMartin')


def council_ambush(g):
    from verify_paradise_return import DRAGONFIRES, MARTIN
    g.protected_actor = MARTIN
    g.wait(0, 'Course player ICPalaceElderCouncilChambers ', 180)
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
    for attacker in (0x48931, 0xB9832):
        fight_with_allies(g, form(attacker))
    g.move('aim 01e745 55')
    g.shot('defenders')
    g.walk(reversed(route('elder-council-floor')[:-2]))
    cross(g, '04a937', '')
    for stage in (25, 26):
        g.wait(0, f'setstage quest={DRAGONFIRES} stage={stage}', 90)
    g.save('PalaceDistrictBattle')


def check_council_escape(state):
    from verify_paradise_return import DRAGONFIRES, MARTIN
    quest = next(q for q in state['quests'] if q['quest'] == DRAGONFIRES)
    require(quest['running'] and quest['stage'] in (25, 26)
            and {21, 25, 26} <= set(quest['completed_stages']), 'Missing Palace District battle')
    dead = {a['actor'] for a in state['native_actor_life'] if a['phase'] == 1}
    require({form(0x48931), form(0xB9832)} <= dead, 'Council attackers still alive')
    martin = next(r for r in state['references'] if r['key'] == MARTIN)
    require(MARTIN not in dead and martin['cell'] == state['player']['cell'] == form(0x4A2AD),
            'Martin must survive and reach the Palace District with the player')


def palace_district(g):
    from verify_paradise_return import MARTIN
    g.protected_actor = MARTIN
    g.wait(0, 'Course player  ', 180)
    road = route('palace-district')
    pos = g.move('stance', 60)
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
    g.walk(road[:3])
    # Stay with Martin. Chasing enemies back to the palace leaves him
    # exposed to the Daedra coming up the southern road.
    for actor in ('069b0f', '04a37d', '069b10', '069b11', '04a37b', '04a37a'):
        pos = g.move(f'blocker {actor} 700')
        if g.wait(pos, r'Course blocked (true|false)')[1] == 'true':
            try:
                fight_with_allies(g, FORM + actor, timeout=7)
            except TimeoutError:
                # A guard can get between us and a Dremora. Circle the
                # melee rather than running straight into the guard.
                g.move('approach ' + actor, 18, interrupt=re.compile(f'actor={FORM}{actor} killer='))
                fight_with_allies(g, FORM + actor, timeout=12, reach=115)
    # Intercept the southern patrol before Martin gets surrounded. The
    # pursuit can take us all the way down the steps to the gate.
    for point in road[5:9]:
        g.move('step ' + ' '.join(map(str, point)), 40)
        for actor in ('04a37e', '04a37c'):
            radius = 1050 if actor == '04a37e' else 1350
            pos = g.move(f'blocker {actor} {radius}')
            if g.wait(pos, r'Course blocked (true|false)')[1] == 'true':
                fight_with_allies(g, FORM + actor, timeout=45, reach=115)
        if f'actor={FORM}04a37e killer=' in g.since(0):
            break
    g.move('step ' + ' '.join(map(str, road[10])), 50)
    g.shot('district')
    g.walk(road[11:])
    # Waiting back at the battle can send Martin towards the palace.
    # Regroup at the gate and give him time to follow through it.
    g.rest(1)
    cross(g, '04a725', 'ICTempleMQ1601')
    for _ in range(30):
        pos = g.move('locate 01e745')
        if 'Course location ICTempleMQ1601 ' in g.since(pos):
            break
        time.sleep(1)
    else:
        raise TimeoutError('Martin did not follow through the Temple District gate')
    g.save('TempleDistrictBattle')


def check_temple_district(state):
    from verify_paradise_return import DRAGONFIRES, MARTIN
    quest = next(q for q in state['quests'] if q['quest'] == DRAGONFIRES)
    require(quest['running'] and {21, 25, 26} <= set(quest['completed_stages']), 'Invasion must be underway')
    martin = next(r for r in state['references'] if r['key'] == MARTIN)
    require(martin['cell'] == state['player']['cell'] == form(0x4A279)
            and not any(a['actor'] == MARTIN and a['phase'] == 1 for a in state['native_actor_life']),
            'Martin must survive the march to the Temple District')


def last_hope(g):
    from verify_paradise_return import DRAGONFIRES, MARTIN
    g.protected_actor = MARTIN
    g.wait(0, 'Course player ICTempleMQ1601 ', 180)
    pos = g.move('stance', 60)
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
    road = route('dagon-road')
    g.walk(road[:3])
    for actor in ('04a8f7', '04a7bc'):
        pos = g.move(f'blocker {actor} 800')
        if g.wait(pos, r'Course blocked (true|false)')[1] == 'true':
            fight_with_allies(g, FORM + actor, timeout=30)
    greeting = re.compile(f'Native dialogue menu: actor={MARTIN} info={FORM}0152ed')
    for index, (x, y, z) in enumerate(road[3:], 3):
        if greeting.search(g.since(0)):
            break
        g.move(f'step {x} {y} {z}', interrupt=greeting)
        # The attacker from the south can reach Martin after the initial
        # sweep, while the rest of the party is turning west.
        if index == 4:
            pos = g.move('blocker 04a7bc 1350')
            if g.wait(pos, r'Course blocked (true|false)')[1] == 'true':
                fight_with_allies(g, FORM + '04a7bc', timeout=40, reach=115)
        # Defend the approach before the forced conversation. If the
        # summoners catch up during it, the party can be surrounded.
        if index in (6, 8, 9):
            radius = 480 if index == 6 else 780
            for actor in ('04a7bc', '04a8f9', '003716', '04a8fa', '003ac4', '04a8f7'):
                pos = g.move(f'blocker {actor} {radius}')
                if g.wait(pos, r'Course blocked (true|false)')[1] == 'true':
                    fight_with_allies(g, FORM + actor, timeout=25)
    g.wait(0, f'setstage quest={DRAGONFIRES} stage=30')
    g.shot('dagon')
    if not greeting.search(g.since(0)):
        g.move('talk 01e745', 60, interrupt=greeting)
    g.dialogue(0, '0152ed')
    for info in ('04bfbc', '04bfbd', '04bfbe', '04bfbf', '037835'):
        g.key('1')
        g.dialogue(0, info)
    g.shot('hope')
    g.click(985,655)
    time.sleep(1)
    g.save('MartinsLastHope')


def check_last_hope(state):
    from verify_paradise_return import DRAGONFIRES
    quest = next(q for q in state['quests'] if q['quest'] == DRAGONFIRES)
    require(quest['running'] and quest['stage'] == 35 and {29, 30, 35} <= set(quest['completed_stages']),
            'Missing encounter with Dagon')
    require(set(map(form, (0x152ED, 0x4BFBC, 0x4BFBD, 0x4BFBE, 0x4BFBF, 0x37835)))
            <= set(state['spoken_dialogue_infos']), 'Missing plan or follow order')


def temple_healing(g):
    from oblivion_campaign_map import Text, screen
    g.key('Tab')
    time.sleep(.8)
    g.click(494, 433)
    reader = Text()
    try:
        g.x('mousemove', 155, 478)
        time.sleep(.8)
        title = reader.read(screen().crop((130, 511, 350, 540)))
        # Potions stay on the cursor until the stack is exhausted.
        if re.search(r'Weak Potion of Healing \(3\)', title, re.I):
            g.x('keydown', 'Shift_L', 'sleep', .25, 'click', 1, 'sleep', .35, 'keyup', 'Shift_L')
            for _ in range(3):
                g.click(77, 535)
            g.x('mousemove', 655, 400)
            time.sleep(.6)
    finally:
        reader.delete(reader.api)
        g.key('Escape')
        time.sleep(.6)


def temple_dash(g):
    from verify_paradise_return import DRAGONFIRES, MARTIN
    g.protected_actor = MARTIN
    g.wait(0, 'Course player ICTempleMQ16', 180)
    healed = False
    # Clear the attackers between Martin and the temple steps before running.
    for actor in ('003716', '04a8f7', '04a8fa', '04a8f9', '003714', '003ac4'):
        pos = g.move(f'blocker {actor} 800', 60)
        if g.wait(pos, r'Course blocked (true|false)')[1] == 'true':
            fight_with_allies(g, FORM + actor, height=48, timeout=30, reach=115)
            health = re.findall(r'Course player .* hp=([0-9.]+)', g.since(pos))
            if not healed and health and float(health[-1]) < 95:
                temple_healing(g)
                healed = True
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'true':
        g.key('f')
    g.walk([(24077,57606,3606), (23910,57163,3606)])
    pos = g.mark()
    g.key('t')
    flags = int(g.wait(pos, r'native wait eligibility: flags=(\d+)')[1])
    time.sleep(.6)
    if flags in (0, 8):  # No restrictions other than the optional Rest_CanSleep bit.
        g.click(662, 408)
        g.wait(pos, 'completed=1 total=1', 60)
        time.sleep(1)
    else:
        heal_minor_wounds(g)
        g.key('c')
        time.sleep(2)
    g.shot('temple-door')
    g.walk([(23980,56610,3606), (24170,56288,3606), (24450,56180,3640)])
    cross(g, '04a921', 'ICTempleDistrictTempleOfTheOneMQ16')
    g.wait(0, f'setstage quest={DRAGONFIRES} stage=40', 90)
    g.save('TempleOfTheOne')


def check_temple_entry(state):
    from verify_paradise_return import DRAGONFIRES, MARTIN
    quest = next(q for q in state['quests'] if q['quest'] == DRAGONFIRES)
    require(quest['running'] and quest['stage'] == 40 and 35 in quest['completed_stages'],
            'Missing Temple of the One entry')
    martin = next(r for r in state['references'] if r['key'] == MARTIN)
    require(martin['cell'] == state['player']['cell'] == form(0x4A252) and martin['enabled']
            and not any(a['actor'] == MARTIN and a['phase'] == 1 for a in state['native_actor_life']),
            'Martin must reach the Temple of the One alive')


def dragonfires(g):
    from verify_paradise_return import DRAGONFIRES
    g.wait(0, 'Course player ICTempleDistrictTempleOfTheOneMQ16 ', 180)
    g.wait(0, f'setstage quest={DRAGONFIRES} stage=45', 120)
    farewell = re.compile(f'Native dialogue menu: actor={FORM}01e745 info={FORM}08e11f')
    if not farewell.search(g.since(0)):
        g.move('talk 01e745', 60, interrupt=farewell)
    g.dialogue(0, '08e11f')
    g.shot('farewell')
    g.click(985,655)
    for stage, name in ((50, 'entrance'), (54, 'sacrifice'), (58, 'avatar'), (60, 'victory')):
        g.wait(0, f'setstage quest={DRAGONFIRES} stage={stage}', 180)
        # The farewell leaves us facing the wall. Looking remains enabled.
        if stage == 50:
            g.wait(0, f'playgroup ref={FORM}062c7e group=equip played=true')
            g.move('aim 062c7e 540')
        elif stage == 58:
            g.wait(0, f'playgroup ref={FORM}062c7d group=equip played=true')
            g.move('aim 062c7d 580')
            time.sleep(10)
        time.sleep(2)
        g.shot(name)
    g.wait(0, 'playbink video=OblivionOutro.bik', 90)
    # Ocato can be blocked by the survivors arriving through the same
    # door. Meet him on the way in before the journal advances on its own.
    ocato = re.compile(f'Native dialogue menu: actor={FORM}01469a info={FORM}0adc5c')
    if not ocato.search(g.since(0)):
        g.move('talk 01469a', 45, interrupt=ocato)
    g.dialogue(0, '0adc5c')
    for info in ('0add1a', '0add1d', '0add45', '0add46', '0add1e'):
        g.key('1')
        g.dialogue(0, info)
    g.shot('champion')
    g.click(942,410)
    g.dialogue(0, '0add4d')
    g.shot('commission')
    g.click(985,655)
    time.sleep(3)
    g.save('DragonfiresRelit')


def armor_commission(g):
    from verify_imperial_dragon_armor import QUEST
    g.wait(0, 'Course player ICTempleDistrictTempleOfTheOneMQ16 ', 180)
    g.move('idle', 60)
    time.sleep(2)
    g.walk([(400,-270,-29), (650,146,-29)])
    g.move('aim 062c7d 420')
    g.shot('statue')
    for _ in range(14):
        g.rest(24)
    g.wait(0, f'setstage quest={QUEST} stage=20')
    g.shot('ready')
    g.save('ImperialArmorReady')


def check_commission(state, stage):
    from verify_dragonfires_survivors import check_survivors
    from verify_imperial_dragon_armor import check_state
    check_survivors(state)
    check_state(state, stage)


def legion_armory(g):
    g.wait(0, 'Course player ICTempleDistrictTempleOfTheOneMQ16 ', 180)
    cross(g, '06bed0', 'ICTempleDistrict04')
    travel(g, 'Imperial City Prison')
    pos = g.move('clock')
    hour = int(g.wait(pos, r'Course hour (\d+)')[1])
    if not 9 <= hour < 17:
        g.rest((9 - hour) % 24)
    g.walk([(36860,77150,2961), (37107,77184,2961)])
    pos = g.move('use 06ee2c')
    g.wait(pos, 'result=animated ref=' + FORM + '06ee2c')
    time.sleep(2)
    cross(g, '053701', 'ICImperialLegionHQArmory')
    g.walk([(252,299,-127)])
    g.move('aim 0ae07e 10')
    g.shot('armory')
    for ref in ('0ae07e', '0ae01f', '0ae08e', '0ae08f', '0ae090'):
        pos = g.move('use ' + ref)
        g.wait(pos, 'setstage quest=' + FORM + '0ade3f stage=30')
    g.save('ImperialDragonArmor')


def champion(g):
    from run_dark_brotherhood import dress
    g.wait(0, 'Course player ICImperialLegionHQArmory ', 180)
    g.move('idle', 60)
    time.sleep(2)
    dress(g, ('dragoncuirass', 'dragongreaves', 'dragonboots', 'dragongauntlets', 'dragonhelmet'),
          (157, 199, 241, 283, 325, 367, 409))
    g.key('Tab')
    time.sleep(1)
    g.x('mousemove', 635, 385)
    time.sleep(.6)
    g.shot('champion')
    g.key('Escape')
    time.sleep(1)
    g.save('ChampionOfCyrodiil')


def closure_award(log):
    trace = log.read_text(errors='replace')
    awards = re.findall(r'additem owner=dynamic:player:0+1 list=content:oblivion.esm:05e1d9 '
                        r'item=content:oblivion.esm:([0-9a-f]+) count=1\b', trace)
    require(len(awards) == 1, 'Expected one leveled Sigil Stone')
    closed = f'closed-oblivion-gate ref={form(0x1E8A3)} exit={form(0x1E8A5)}'
    stage = f'setstage quest={form(0x224D8)} stage=50'
    require(trace.count(closed) == trace.count(stage) == 1, 'Missing or repeated gate closure')
    verify_events(log, [f'playgroup ref={form(0x32D44)} group=unequip played=true',
                        f'item={FORM}{awards[0]} count=1', closed,
                        f'gate-collapse ref={form(0x1E8A3)} played=true', stage])
    return int(awards[0], 16)


def check_siege(state, checkpoint):
    quests = {q['quest']: q for q in state['quests']}
    siege = [0, 5, 8, 10]
    if form(0x9811C) in state['spoken_dialogue_infos']:
        require({form(0x98154), form(0x1778CF)} <= set(state['spoken_dialogue_infos']),
                'Incomplete encounter with Ilend')
        siege.append(20)
    recruited = checkpoint in ('Martin', 'SiegeWon')
    chapel = recruited or checkpoint == 'Chapel'
    safe = chapel or checkpoint == 'Survivors'
    cleared = safe or checkpoint == 'Cleared'
    returned = cleared or checkpoint in ('GateClosed', 'GateReloaded', 'March', 'Plaza')
    if returned or checkpoint in ('KeeperKey', 'Back', 'Ramp', 'Summit', 'Stone'):
        siege += [30, 40]
    if returned:
        siege.append(50)
        gate = next(r for r in state['references'] if r['key'] == form(0x1E8A3))
        anchor = next(a for a in state['script_instances'] if a['context'] == form(0x32D44)
                      and a['unit'].startswith(form(0x1E899) + '@'))
        require(gate['custom_state']['obscript.destroyed'] and anchor['locals'][0]['value'] == 0
                and anchor['locals'][3]['value'] == 1, 'Incomplete gate destruction')
        require(state['quest_book_flags'].get(form(0x93EF5)) is False, 'Key still a quest item')
        if checkpoint in ('GateClosed', 'GateReloaded'):
            require(math.dist(state['player']['position'][:3], (-144786, -16707, 11400)) < 220,
                    'Missed the Kvatch gate exit')
        else:
            require({form(0x1E8A7), form(0x1E8AC)} <= set(state['spoken_dialogue_infos']),
                    'Missing orders to retake the plaza')
            siege.append(60)
            if cleared or checkpoint == 'Plaza':
                siege.append(65)
                require(state['player']['cell'] == form(0x2A24B if chapel else 0x71F8C), 'Wrong Kvatch cell')
    if cleared:
        siege += [70, 80]
        life = {a['actor']: a['phase'] for a in state['native_actor_life']}
        require(life[SAVLIAN] == 0 and all(life[actor] == 1 for actor in ATTACKERS),
                'Incomplete plaza battle')
        require(form(0x28003) in state['spoken_dialogue_infos'], 'Missing plaza briefing')
    if safe:
        siege.append(90)
        require(form(0x24851) in state['spoken_dialogue_infos'], 'Missing victory report')
    heir = [10, 40]
    if recruited:
        heir += [50, 60]
        require(form(0x1E8D7) in state['spoken_dialogue_infos'] and quests[form(0x1E726)]['stage'] == 5,
                'Martin did not agree to leave')
    if checkpoint == 'SiegeWon':
        siege.append(100)
        require(form(0x28865) in state['spoken_dialogue_infos'] and quests[form(0x28C72)]['stage'] == 10,
                'Missing castle briefing')
    for quest, stages in [(FIND_HEIR, heir), (form(0x224D8), siege)]:
        q = quests[quest]
        require(q['running'] == (stages[-1] != 100) and q['stage'] == stages[-1] and q['completed_stages'] == stages,
                'Missing Savlian quest handoff')
    require({form(i) for i in (0x24853, 0x98143, 0x1E8AA, 0x98144, 0x28030)}
            <= set(state['spoken_dialogue_infos']), 'Incomplete barricade conversation')
    player = state['player']
    require(player['actor_values']['health.current'] > 0, 'Lost player in the Deadlands')
    if cleared or checkpoint == 'Plaza':
        return
    if checkpoint in ('Bridge', 'Slope'):
        end = 37 if checkpoint == 'Bridge' else 75
        require(math.dist(player['position'][:3], route('deadlands')[end]) < 80,
                'Missed the Deadlands trail checkpoint')
        return
    if checkpoint in ('Summit', 'Stone'):
        require(player['cell'] == form(0x1D4D5) and count(player, 0x93EF5) == 1,
                'Expected the Sigillum Sanguis and the key')
        if checkpoint == 'Stone':
            guards = [a for a in state['native_actor_life'] if a['actor'] in (form(0x93EF8), form(0x93EF7))]
            require(len(guards) == 2 and all(a['phase'] == 1 and a['killer'] == player['reference'] for a in guards),
                    'Upper guards not defeated by the player')
            require(math.hypot(*player['position'][:2]) < 100 and player['position'][2] > 230,
                    'Out of reach of the Sigil Stone')
        return
    if checkpoint in ('Back', 'Ramp'):
        require(player['cell'] == form(0x85E4F if checkpoint == 'Back' else 0x1D0C8)
                and count(player, 0x93EF5) == 1, 'Missing tower key or incorrect return location')
        if checkpoint == 'Ramp':
            lock = next(r for r in state['references'] if r['key'] == form(0x85F69))
            require(lock['custom_state']['locked'] is False, 'Sigil Keep door still locked')
        return
    if checkpoint in ('KeeperDefeated', 'KeeperKey'):
        taken = checkpoint == 'KeeperKey'
        keeper = next(a for a in state['native_actor_life'] if a['actor'] == form(0x878D5))
        body = next(a for a in state['references'] if a['key'] == form(0x878D5))
        require(player['cell'] == form(0x33B5E) and keeper['phase'] == 1 and keeper['killer'] == player['reference'],
                'Wrong Sigil Keeper death or location')
        require(count(player, 0x93EF5) == int(taken) and count(body, 0x93EF5) == int(not taken)
                and all(count(body, i) == 1 for i in (0x3E9B9, 0x3E9BD, 0x3E9BC, 0x3E9C2)),
                'Unexpected Sigil Keeper loot')
        require(form(0x98145) in state['spoken_dialogue_infos']
                and (not taken or form(0x89938) in state['spoken_dialogue_infos']), 'Missing tower dialogue')
        return
    if checkpoint in ('Landing', 'HighBridge', 'Reaper'):
        cells = {'Landing': 0x1D0C8, 'HighBridge': 0x21072, 'Reaper': 0x33B5E}
        require(player['cell'] == form(cells[checkpoint]), 'Wrong tower checkpoint')
        if checkpoint == 'Landing':
            require(player['position'][2] > 300, 'Did not reach the upper level')
        return
    if checkpoint == 'Feast':
        require(player['cell'] == form(0x01d0c8), 'Expected the Blood Feast')
        return
    require(player['cell'] == form(0x1E895 if checkpoint == 'InsideGate' else 0xDB46),
            'Wrong side of the Kvatch gate')
    if checkpoint == 'AtGate':
        require(math.dist(player['position'][:3], route('gate')[-1]) < 80, 'Short of the gate')


def check_camp(state):
    quests = {q['quest']: q for q in state['quests']}
    require(quests[FIND_HEIR]['stage'] == 10 and quests[FIND_HEIR]['running'], 'Lost Find the Heir')
    require(quests[form(0x224D8)]['stage'] == 0 and
            {form(i) for i in (0x32D3D, 0x32D41, 0x32D42, 0x5D2CC)} <= set(state['spoken_dialogue_infos']),
            'Missing Kvatch warning')


def check_delivery(state, checkpoint):
    player = state['player']
    quests = {q['quest']: q for q in state['quests']}
    tutorial, delivery, heir = (quests[k] for k in (form(0x1E723), DELIVER, FIND_HEIR))
    require(tutorial['stage'] == 100 and not tutorial['running'], 'Tutorial unfinished')
    require(player['actor_values']['health.current'] > 0, 'Player dead')
    require(player['birthsign'] == form(0x1FD9D) and player['class'] == form(0x23787),
            'Expected Warrior birthsign and class')
    stage = {'Shore': 20, 'BeforeJauffre': 40, 'Delivered': 100}[checkpoint]
    finished = stage == 100
    require(player['cell'] == (form(0x5E3D) if stage == 20 else HOUSE), 'Wrong location')
    require(count(player, AMULET) == int(not finished), 'Unexpected Amulet of Kings inventory')
    require(delivery['stage'] == stage and delivery['running'] == (not finished), 'Wrong delivery state')
    require(heir['stage'] == (10 if finished else 0) and heir['running'] == finished, 'Wrong heir state')
    if finished:
        require({form(0x1E74A), form(0x1E74E)} <= set(state['spoken_dialogue_infos'])
                and delivery['journal'][-1]['stage'] == 100 and heir['journal'][-1]['stage'] == 10,
                'Missing handoff or news of Martin')


GREAT_GATE_CELLS = {
    'InsideGreatGate': 0x045FA7,
    'GreatGateGuardTower': 0x0461F7,
    'GreatGateLiftLanding': 0x0461F7,
    'GreatGateTowerBridge': 0x045FAF,
    'GreatGateWestRoad': 0x045FA6,
    'SmokeAndScorch': 0x016650,
    'GreatGateNorthGuard': 0x0461F8,
    'GreatGateRampartOpen': 0x0461F8,
    'WorldBreaker': 0x0461FB,
    'SigilKeeperKey': 0x0461FB,
    'VaultsOfEndTimes': 0x01659E,
    'WorldBreakerBalcony': 0x0461FB,
    'GreatSigillum': 0x0165A0,
    'BeforeGreatSigilStone': 0x0165A0,
}


def check_rampart(state):
    scripts = {s['context']: s['locals'] for s in state['script_instances']
               if s['context'] in (form(0x00B516), form(0x09C233))}
    switch = scripts[form(0x00B516)]
    require(switch[0]['value'] == form(0x09C233) and switch[2]['value'] == 1
            and scripts[form(0x09C233)][4]['value'] == 1, 'Western rampart latch did not open')


def verify_gate_timer(out, path, state, saving, previous):
    from verify_great_gate_entry import GREAT_GATE, check_timer
    cell = GREAT_GATE_CELLS[path.stem]
    if path.stem == 'GreatGateRampartOpen':
        check_rampart(state)
    if path.stem in ('WorldBreaker', 'SigilKeeperKey'):
        keeper = next(r for r in state['references'] if r['key'] == form(0x09C227))
        taken = path.stem == 'SigilKeeperKey'
        require(count(state['player'], 0x09C225) == int(taken) and count(keeper, 0x09C225) == int(not taken),
                'Incorrect World Breaker key ownership')
    elapsed = check_timer(state, path, cell)
    if not saving:
        resumed = check_timer(loaded_snapshot(out), path, cell)
        require(resumed >= elapsed, 'Siege timer rolled back on reload')
        return resumed
    if path.stem == 'InsideGreatGate':
        verify_events(out / 'process.log', [f'result=teleport ref={form(0x02756E)}',
            f'setstage quest={GREAT_GATE} stage=15', f'setstage quest={GREAT_GATE} stage=20'])
    else:
        require(previous is not None and elapsed > previous, f'{path}: siege timer stopped')
    if path.stem == 'GreatGateGuardTower':
        verify_events(out / 'process.log', [f'result=teleport ref={form(0x09C258)}'])
    elif path.stem == 'GreatGateLiftLanding':
        require(math.dist(state['player']['position'][:3], (-346,20,482)) < 100, 'Missed the upper landing')
    elif path.stem == 'GreatGateTowerBridge':
        verify_events(out / 'process.log', [f'playgroup ref={form(0x09C12D)} group=forward played=true',
            f'result=teleport ref={form(0x016667)}'])
    elif path.stem == 'GreatGateWestRoad':
        verify_events(out / 'process.log', ['result=teleport ref=' + form(r) for r in (0x046002, 0x01666E, 0x0462A1, 0x016680)])
    elif path.stem == 'SmokeAndScorch':
        verify_events(out / 'process.log', [f'result=teleport ref={form(0x0462A6)}'])
    elif path.stem == 'GreatGateNorthGuard':
        verify_events(out / 'process.log', [f'result=teleport ref={form(0x017538)}'])
    elif path.stem == 'GreatGateRampartOpen':
        verify_events(out / 'process.log', [f'playgroup ref={form(r)} group=forward played=true'
                                           for r in (0x09C127, 0x00B516, 0x09C233)])
    elif path.stem == 'WorldBreaker':
        verify_events(out / 'process.log', ['result=teleport ref=' + form(r) for r in (0x016681, 0x0462A5)])
    elif path.stem == 'SigilKeeperKey':
        verify_events(out / 'process.log', [f"actor={form(0x09C227)} killer={state['player']['reference']}"])
    elif path.stem == 'VaultsOfEndTimes':
        verify_events(out / 'process.log', [f'result=teleport ref={form(0x0179B6)}'])
    elif path.stem == 'WorldBreakerBalcony':
        verify_events(out / 'process.log', [f'result=animated ref={form(0x0A243F)}',
                                            f'result=teleport ref={form(0x017A25)}'])
    elif path.stem == 'GreatSigillum':
        verify_events(out / 'process.log', [f'result=teleport ref={form(0x017165)}'])
    elif path.stem == 'BeforeGreatSigilStone':
        require(math.dist(state['player']['position'][:3], (15,-107,231)) < 100, 'Missed the Great Sigil Stone')
        require(count(state['player'], 0x03844E) == 0, 'Already carrying a Great Sigil Stone')
    return elapsed


def verify_run(out, seed, names):
    siege_elapsed = None
    if names[0] == 'GateReloaded':
        trace = (out / 'process.log').read_text(errors='replace')
        require('closed-oblivion-gate' not in trace and 'list=' + FORM + '05e1d9' not in trace
                and 'setstage quest=' + FORM + '0224d8 stage=50' not in trace, 'Replayed gate closure')
    if names == ['GateClosed']:
        award = closure_award(out / 'process.log')
    defenders = None
    for path, state, saving in verified_states(out, seed, names):
        if 'Corridor' in names:
            from verify_bruma_upper_tower import spawned_defenders
            if not saving:
                defenders = spawned_defenders(state, path)
            else:
                require(spawned_defenders(state, path) == defenders, 'Tower placements changed')
        if names == ['GateClosed']:
            if not saving:
                old_count, old_fame = count(state['player'], award), fame(state)
            else:
                require(count(state['player'], award) == old_count + 1 and fame(state) == old_fame + 1,
                        'Incorrect Sigil Stone or fame reward')
        if path.stem == 'BeforeLake':
            from verify_lake_arrius_passage import discovery_count
            places = discovery_count(state) + 1
        elif path.stem == 'Password':
            from verify_lake_arrius_passage import CAVE, PLACES_FOUND, SHRINE, verify_state
            if saving:
                verify_events(out / 'process.log', ['Fast travelled to Cheydinhal - West Gate',
                              'result=teleport ref=' + FORM + '007a6a', 'discovered ref=' + CAVE,
                              'result=teleport ref=' + FORM + '01e902', f'setstage quest={SHRINE} stage=20'])
            else:
                places = state['player']['actor_values'][PLACES_FOUND]
            verify_state(state, False, places)
        elif path.stem == 'FirstSpy':
            from verify_runestone_encounter import JEARL, SPIES, check_armed
            boon = check_armed(state)
            require(boon['displaced_inventory'] == armed['displaced_inventory']
                    and boon['remaining_seconds'] <= armed['remaining_seconds'], 'Boon changed on reload')
            quest = next(q for q in state['quests'] if q['quest'] == SPIES)
            life = next(a for a in state['native_actor_life'] if a['actor'] == JEARL)
            require(life['phase'] == 1 and quest['stage'] == 35, 'Jearl still active')
        elif path.stem == 'Offering' and not saving:
            source = state
        elif path.stem == 'PullRope' and not saving:
            crime = state['native_crime']
            check_workings(state, crime, 3)
        elif path.stem == 'Deep' and not saving:
            crime = state['native_crime']
            check_workings(state, crime, 3)
        elif path.stem == 'Freed' and not saving:
            from verify_gutted_mine import check
            crime = state['native_crime']
            check(path, True, crime)
        elif path.stem == 'MineMouth' and not saving:
            from verify_azuras_star import STAR
            require(count(state['player'], STAR) == 0, 'Already carrying the Star')
            source = state
        elif path.stem in ('Ritual', 'Assigned') and not saving:
            from verify_bruma_gate_meeting import verify_save
            crime, reputation = state['native_crime'], fame(state)
            verify_save(state, path, 10 if path.stem == 'Ritual' else 20, crime, reputation)
        elif path.stem in ('Foothills', 'SancreRidge'):
            from verify_sancre_entry import KEY as sancre_key, QUEST as divines_quest
            goal = route('sancre-road')[89 if path.stem == 'Foothills' else 179]
            player = state['player']
            require(math.dist(player['position'][:3], goal) < 120 and player['actor_values']['health.current'] > 0,
                    'Did not reach the Sancre Tor road checkpoint alive')
            quest = next(q for q in state['quests'] if q['quest'] == divines_quest)
            require(quest['running'] and quest['stage'] == 20 and count(player, sancre_key) == 1,
                    'Lost the Sancre Tor assignment or key')
        elif path.stem in ('GreatSigilStoneTaken', 'BattleOfBrumaWon'):
            from verify_great_gate_victory import verify_collapse, verify_state as victory_state
            if path.stem == 'GreatSigilStoneTaken':
                victory_state(state, path, 45, 0x0165A0)
            else:
                victory_state(state, path, 50, 0x0044F1)
                if saving:
                    verify_collapse(out / 'process.log', state['player']['reference'])
                else:
                    victory_state(loaded_snapshot(out), path, 50, 0x0044F1)
                    battle_fame = fame(state)
        elif path.stem == 'ChampionOfCyrodiil':
            from verify_imperial_dragon_armor import check_state as check_armor
            check_armor(state, 30, worn=True)
        elif path.stem == 'ImperialDragonArmor':
            check_commission(state, 30)
            if saving:
                from verify_imperial_dragon_armor import check_collection
                check_collection(out / 'process.log')
            else:
                check_commission(loaded_snapshot(out), 30)
        elif path.stem == 'ImperialArmorReady':
            check_commission(state, 20)
        elif path.stem == 'DragonfiresRelit':
            from verify_dragonfires_finale import check_ending, check_battle
            check_ending(state)
            if saving:
                check_battle(out / 'process.log')
            else:
                restored = loaded_snapshot(out)
                check_ending(restored)
                check_commission(restored, 10)
        elif path.stem == 'TempleOfTheOne':
            check_temple_entry(state)
        elif path.stem == 'MartinsLastHope':
            check_last_hope(state)
        elif path.stem == 'TempleDistrictBattle':
            check_temple_district(state)
        elif path.stem == 'PalaceDistrictBattle':
            check_council_escape(state)
        elif path.stem == 'OcatoRecognizesMartin':
            from verify_dragonfires_council import check_audience, check_interruption
            check_audience(state)
            if saving:
                check_interruption(out / 'process.log')
        elif path.stem == 'AmuletRecovered':
            from verify_paradise_return import check_recovery
            check_recovery(state)
        elif path.stem == 'DragonfiresAssigned':
            from verify_paradise_return import check_assignment, check_collapse
            check_assignment(state)
            if saving:
                check_collapse(out / 'process.log')
            else:
                check_assignment(loaded_snapshot(out))
        elif path.stem == 'MankarChallenge':
            from verify_paradise_return import check_speech, PARADISE
            check_speech(state)
            if saving:
                verify_events(out / 'process.log', [f'setstage quest={PARADISE} stage={n}' for n in (78, 79, 80)])
        elif path.stem == 'CaracAgaialor':
            check_palace(state)
            if saving:
                verify_events(out / 'process.log', [f'Native dialogue menu: actor={form(0x46673)} info={form(0x473C2)}',
                                                    f'result=teleport ref={form(0x37841)}'])
        elif path.stem == 'GrottoDepths':
            check_eldamil(state, True)
            require(math.dist(state['player']['position'][:3], route('grotto-depths')[-1]) < 100,
                    'Missed the bend in the lower grotto')
        elif path.stem == 'TerraceOfTheDawn':
            check_eldamil(state, True, 0x3686C)
            if saving:
                verify_events(out / 'process.log', [f'result=teleport ref={form(0x3AFEC)}'])
        elif path.stem in ('BeyondPrisonerCage', 'EldamilRemovesBands'):
            from verify_paradise_bands import BANDS, PARADISE
            check_eldamil(state, path.stem == 'EldamilRemovesBands')
            if saving and path.stem == 'EldamilRemovesBands':
                verify_events(out / 'process.log', [f'result=teleport ref={form(0x3AF6C)}',
                    f'setstage quest={PARADISE} stage=68', f'resurrect actor={form(0x3C808)}',
                    f'setstage quest={PARADISE} stage=70',
                    f"removeitem owner={state['player']['reference']} item={form(BANDS)} count=1",
                    f'setstage quest={PARADISE} stage=72'])
        elif path.stem == 'OverseersInspection':
            from verify_paradise_inspection import check_inspection
            check_inspection(state, out / 'process.log')
        elif path.stem == 'CageEntry':
            from verify_paradise_bands import PARADISE
            quest = next(q for q in state['quests'] if q['quest'] == PARADISE)
            require(quest['stage'] == 60 and math.dist(state['player']['position'][:3], (160,944,84)) < 100,
                    'Missed the prisoner cage')
        elif path.stem == 'AfterCageRide':
            from verify_paradise_cage import check_descent, check_raised
            check_raised(state)
            if saving:
                check_descent(out / 'process.log')
            else:
                check_raised(loaded_snapshot(out))
        elif path.stem == 'EldamilsOffer':
            from verify_paradise_bands import PARADISE
            quest = next(q for q in state['quests'] if q['quest'] == PARADISE)
            require(quest['running'] and quest['stage'] == 56 and 54 in quest['completed_stages']
                    and state['player']['cell'] == form(0x3AF13), 'Missing the prisoner agreement')
            if saving:
                verify_events(out / 'process.log', [f'Native dialogue menu: actor={form(0x3C808)} info={form(i)}'
                    for i in (0x15746, 0x3FBD8, 0x3FBDE, 0x3FBE0, 0x3FBE2)] +
                    [f'event=__result unit={form(0x3FBE3)}@', f'setstage quest={PARADISE} stage=56'])
        elif path.stem == 'ForbiddenGrotto':
            from verify_paradise_grotto_door import check_admission
            from verify_paradise_bands import BANDS, PARADISE
            if saving:
                check_admission(state, bands_owner)
                verify_events(out / 'process.log', ['messagebox text=The Bands glow red briefly',
                    'Loading cell ParadiseGrotto01',
                    f"getequipped owner={state['player']['reference']} item={form(BANDS)} equipped=true",
                    'messagebox text=The bands emit a red glow and the door opens.',
                    f'setstage quest={PARADISE} stage=50'])
            else:
                owner = next(i['script_owner'] for i in state['player']['inventory'] if i['base'] == form(BANDS))
                check_admission(state, owner)
                check_admission(loaded_snapshot(out), owner)
        elif path.stem in ('BandsOfTheChosen', 'BandsEquipped'):
            from verify_paradise_bands import check_state as bands_state, PARADISE
            if path.stem == 'BandsOfTheChosen':
                bands_owner = bands_state(state, path, 45, False)
            else:
                equipped_owner = bands_state(state, path, 45, True)
                if saving:
                    require(equipped_owner == bands_owner, 'Replaced the bands script on equip')
                    verify_events(out / 'process.log', [f'setstage quest={PARADISE} stage=45',
                        f'inventory equip event: item={form(0x3C803)} self={bands_owner}',
                        'messagebox text=The Bands glow red briefly as they lock around your wrists.'])
                else:
                    require(bands_state(loaded_snapshot(out), path, 45, True) == equipped_owner,
                            'Replaced the bands script on reload')
        elif path.stem == 'KathutetDefeated':
            from verify_paradise_bands import check_state as bands_state, KATHUTET, PARADISE
            bands_state(state, path, 32, False)
            if saving:
                verify_events(out / 'process.log', [f'Native dialogue menu: actor={KATHUTET} info={form(info)}'
                    for info in (0x3C93C, 0x3E8F3, 0x3E8F4)] + [f'event=__result unit={form(0x3E8F7)}@',
                    f'setstage quest={PARADISE} stage=32', f"actor={KATHUTET} killer={state['player']['reference']}"])
        elif path.stem == 'SavageGardenHill':
            from verify_paradise_bands import PARADISE, BANDS
            quest = next(q for q in state['quests'] if q['quest'] == PARADISE)
            require(quest['running'] and quest['stage'] == 20 and count(state['player'], BANDS) == 0,
                    'Incorrect quest stage or bands on the garden hill')
            require(state['player']['cell'] == form(0x3688D) and state['player']['actor_values']['health.current'] > 0
                    and math.dist(state['player']['position'][:3], route('garden-hill')[-1]) < 110,
                    'Did not reach the garden hill alive')
        elif path.stem == 'GardenBridgeRoad':
            from verify_paradise_bands import check_state as bands_state
            bands_state(state, path, 20, False)
            require(math.dist(state['player']['position'][:3], route('garden-descent')[-1]) < 110
                    and state['player']['actor_values']['health.current'] > 0, 'Did not reach the bridge road alive')
        elif path.stem in ('MartinCastsOpenPortal', 'PortalOpen', 'SavageGarden'):
            from verify_paradise_portal import check_state as portal_state, check_ritual
            checkpoint = {'MartinCastsOpenPortal': 'cast', 'PortalOpen': 'open', 'SavageGarden': 'arrived'}
            portal_state(state, path, checkpoint[path.stem])
            if path.stem == 'SavageGarden':
                if saving:
                    check_ritual(out / 'process.log')
                else:
                    portal_state(loaded_snapshot(out), path, 'reloaded')
        elif path.stem == 'MartinOpensPortal':
            from verify_paradise_portal import check_state as portal_state, PARADISE
            portal_state(state, path, 'before')
            if saving:
                verify_events(out / 'process.log', ['info=' + FORM + '027e38',
                    f'setstage quest={PARADISE} stage=15', 'info=' + FORM + '027e44'])
        elif path.stem == 'ParadiseAtCloudRulerTemple':
            from verify_great_stone_delivery import check_delivery as check_great_delivery
            check_great_delivery(state, path, assigned_fame if saving else fame(state))
            require(state['player']['cell'] == form(0x313AE) and state['player']['actor_values']['health.current'] > 0,
                    'Did not reach the Great Hall alive')
            if saving:
                verify_events(out / 'process.log', ['Fast travelled to Cloud Ruler Temple',
                                                    'result=teleport ref=' + FORM + '031494'])
        elif path.stem == 'ParadiseAssigned':
            from verify_great_stone_delivery import check_conversation, check_delivery as check_great_delivery
            if saving:
                check_great_delivery(state, path, battle_fame + 2)
                check_conversation(out / 'process.log', state['player']['reference'])
            else:
                assigned_fame = fame(state)
                check_great_delivery(state, path, assigned_fame)
                check_great_delivery(loaded_snapshot(out), path, fame(state))
        elif path.stem in GREAT_GATE_CELLS:
            siege_elapsed = verify_gate_timer(out, path, state, saving, siege_elapsed)
        elif path.stem in ('SecondGateOpen', 'ThirdGateOpen', 'GreatGateOpen'):
            from verify_bruma_gates import DEFENSE, GREAT_GATE, check_gate
            check_gate(state, path, {'SecondGateOpen': 46, 'ThirdGateOpen': 47, 'GreatGateOpen': 100}[path.stem])
            if path.stem == 'GreatGateOpen' and saving:
                verify_events(out / 'process.log', [*(f'setstage quest={DEFENSE} stage={s}' for s in (46, 47, 100)),
                    f'setstage quest={GREAT_GATE} stage=10'])
        elif path.stem == 'DefendingMartin':
            from verify_bruma_first_wave import SPAWNS, wave
            from verify_bruma_gates import check_gate
            check_gate(state, path, 45)
            first = wave(state)
            require(first.keys() == SPAWNS.keys(), 'Missing first-wave actors')
            if not saving:
                require(first == wave(loaded_snapshot(out)),
                        'First-wave actors changed on reload')
        elif path.stem == 'BattlefieldReunion':
            from verify_bruma_battlefield import check_arrival
            check_arrival(state, path)
        elif path.stem in ('MartinAddressesBruma', 'SpeechFinished'):
            from verify_bruma_speech import check_speech, check_lines
            check_speech(state, path, 41 if path.stem == 'MartinAddressesBruma' else 44)
            if path.stem == 'SpeechFinished':
                from verify_bruma_first_wave import wave
                require(not wave(state), 'First wave already present at the end of the speech')
                check_lines(out / 'process.log', reload=not saving)
        elif path.stem == 'BrumaEastGateDefense':
            from verify_bruma_deployment import check_deployment
            check_deployment(state, path, 0)
            require(state['player']['cell'] == form(0x003503), 'Expected the east road outside Bruma')
            if saving:
                verify_events(out / 'process.log', ['result=teleport ref=' + form(r) for r in (0x03088D, 0x00360C)])
        elif path.stem == 'DeploymentSettled':
            from verify_bruma_council import check_council
            from verify_bruma_deployment import check_deployment, check_orders
            check_council(state, path, deployment=True)
            check_deployment(state, path, 0)
            if saving:
                check_orders(out / 'process.log')
        elif path.stem == 'CouncilAssembled':
            from verify_bruma_deployment import MARTIN, HELMET
            martin = next(r for r in state['references'] if r['key'] == MARTIN)
            require(count(martin, HELMET) == 0, 'Martin already has his battle helmet')
            from verify_bruma_council import check_council
            check_council(state, path)
            if saving:
                verify_events(out / 'process.log', ['result=teleport ref=' + form(r) for r in (0x036044, 0x03040C)])
        elif path.stem == 'CountessAgrees':
            from verify_bruma_council import COUNTESS, DEFENSE, check_council
            check_council(state, path, audience=True)
            if saving:
                verify_events(out / 'process.log', [f'Native dialogue menu: actor={COUNTESS} info={form(0x0272BC)}',
                    f'setstage quest={DEFENSE} stage=20'])
        elif path.stem == 'CouncilSummons':
            from verify_miscarcand_delivery import check_assignment
            check_assignment(state, path, None)
            require(state['player']['cell'] == form(0x035FC5), 'Expected Castle Bruma')
            if saving:
                verify_events(out / 'process.log', ['Fast travelled to Castle Bruma',
                    f'result=teleport ref={form(0x0303F0)}'])
        elif path.stem == 'RitualStonePlaced':
            from verify_ritual_stone import check_callback, check_state as check_placement
            from verify_miscarcand_delivery import check_assignment
            check_assignment(state, path, None)
            check_placement(state, path, True)
            check_callback(out / 'process.log', int(saving))
        elif path.stem == 'DefenseOfBrumaAssigned':
            from verify_ritual_stone import check_state as check_placement
            check_placement(state, path, False)
            from verify_miscarcand_delivery import DEFENSE, QUEST as stone_quest, STONE, check_assignment
            check_assignment(state, path, stone_fame if saving else None)
            if saving:
                verify_events(out / 'process.log', [f'setstage quest={stone_quest} stage=40',
                    f"removeitem owner={state['player']['reference']} item={form(STONE)} count=1",
                    f'setstage quest={stone_quest} stage=100', f'setstage quest={DEFENSE} stage=10'])
        elif path.stem == 'StoneAtTemple':
            stone_fame = fame(state)
            from verify_miscarcand_stone import QUEST as stone_quest, STONE
            quest = next(q for q in state['quests'] if q['quest'] == stone_quest)
            player = state['player']
            require(quest['running'] and quest['stage'] == 30 and player['cell'] == form(0x313AE)
                    and {25, 26, 27, 30}.issubset(quest['completed_stages'])
                    and player['actor_values']['health.current'] > 0 and count(player, STONE) == 1,
                    'Expected the player to hold the Great Welkynd Stone after the Great Hall conversation')
            if saving:
                verify_events(out / 'process.log', ['Fast travelled to Cloud Ruler Temple',
                    'result=teleport ref=' + form(0x31494),
                    *(f'setstage quest={stone_quest} stage={n}' for n in (25, 26, 27))])
        elif path.stem == 'EscapedMiscarcand':
            from verify_miscarcand_escape import check_escape
            check_escape(state, path, before=False, interior=False)
            if saving:
                verify_events(out / 'process.log', SECRET_EXIT_EVENTS)
        elif path.stem in ('KingsPassage', 'MiscarcandKingKey'):
            from verify_miscarcand_escape import check_escape, KING as king_ref
            check_escape(state, path, before=path.stem == 'KingsPassage', interior=True)
            if saving and path.stem == 'MiscarcandKingKey':
                verify_events(out / 'process.log', [f'actor={king_ref} killer=dynamic:player:0000000000000001'])
        elif path.stem == 'GreatWelkyndStone':
            from verify_miscarcand_stone import verify_save as check_stone, verify_pickup
            check_stone(path)
            if saving:
                verify_pickup(out / 'process.log')
        elif path.stem == 'BeforeGreatStone':
            from verify_miscarcand_passages import verify_arrival
            verify_arrival(path, 0x160A2, [PIT_SWITCH, VANUA_SWITCH])
            if saving:
                verify_events(out / 'process.log', ['result=animated ref=' + form(0x24E76)])
        elif path.stem == 'MorimathEntrance':
            from verify_miscarcand_passages import verify_arrival
            verify_arrival(path, 0x160A2, [PIT_SWITCH, VANUA_SWITCH])
            if saving:
                verify_events(out / 'process.log', ['result=teleport ref=' + form(0x16300)])
        elif path.stem == 'SelVanuaSwitch':
            from verify_miscarcand_passages import verify_arrival
            verify_arrival(path, 0x160A3, [PIT_SWITCH, VANUA_SWITCH])
            if saving:
                verify_events(out / 'process.log', ['result=animated ref=' + FORM + ref
                              for ref in VANUA_GATES[:2]] + [VANUA_ACTIVATION])
                gate = next(r for r in state['references'] if r['key'] == form(0x2465D))
                require(gate['custom_state'].get('obscript.animation_group') == 'open', 'Northern gate closed')
        elif path.stem == 'SelVanuaEntrance':
            from verify_miscarcand_passages import verify_arrival
            verify_arrival(path, 0x160A3, [PIT_SWITCH])
            if saving:
                verify_events(out / 'process.log', [SHORTCUT, 'result=teleport ref=' + form(0x162FF)])
        elif path.stem == 'PitSwitch':
            from verify_miscarcand_passages import verify_arrival
            verify_arrival(path, 0x160A4, [PIT_SWITCH])
            if saving:
                verify_events(out / 'process.log', PIT_EVENTS)
        elif path.stem == 'WestWeald':
            from verify_miscarcand_stone import QUEST as stone_quest, STONE
            quest = next(q for q in state['quests'] if q['quest'] == stone_quest)
            player = state['player']
            require(quest['running'] and quest['stage'] == 10 and count(player, STONE) == 0
                    and player['actor_values']['health.current'] > 0
                    and math.dist(player['position'][:3], route('miscarcand-road')[81]) < 150,
                    'Expected the player on the road from Kvatch to Miscarcand')
            if saving:
                verify_events(out / 'process.log', ['result=teleport ref=' + form(0x31468), 'Fast travelled to Kvatch'])
        elif path.stem in ('MiscarcandApproach', 'MiscarcandEntrance'):
            from verify_miscarcand_entry import check_entry
            check_entry(state, path, 10 if path.stem == 'MiscarcandApproach' else 20)
            if saving and path.stem == 'MiscarcandEntrance':
                verify_events(out / 'process.log', ['result=teleport ref=' + form(0x2EED4),
                                                    f'setstage quest={form(0x1E72E)} stage=20'])
        elif path.stem == 'MiscarcandAssigned':
            from verify_sancre_delivery import MISCARCAND, QUEST as divines_id, check as check_delivery_save
            check_delivery_save(path, armor_owner if saving else None)
            if saving:
                verify_events(out / 'process.log', [f'setstage quest={divines_id} stage=90',
                    f"removeitem owner={state['player']['reference']} item={form(0x1FECF)} count=1",
                    f'setstage quest={divines_id} stage=100', f'setstage quest={MISCARCAND} stage=10'])
        elif path.stem == 'ArmorAtTemple':
            armor_owner = check_cuirass(state, 0x313AE)
            if saving:
                verify_events(out / 'process.log', ['Fast travelled to Cloud Ruler Temple',
                                                    'result=teleport ref=' + form(0x31494)])
        elif path.stem == 'SancreReturn':
            check_cuirass(state, 0xDD6D)
            if saving:
                verify_events(out / 'process.log', ['result=teleport ref=' + form(ref)
                              for ref in (0x33C47, 0x341FB, 0x33FD2)])
        elif path.stem in ('ShrineDispelled', 'ArmorRecovered'):
            from verify_sancre_shrine import ARMOR, check as check_shrine
            check_shrine(path, 70 if path.stem == 'ShrineDispelled' else 80)
            if saving and path.stem == 'ArmorRecovered':
                verify_events(out / 'process.log', ['result=teleport ref=' + form(0x33CA8),
                    'result=teleport ref=' + form(0x344B2), 'result=teleport ref=' + form(0x3C03E),
                    *SHRINE_STAGES[:3], 'inventory add event: item=' + form(ARMOR), SHRINE_STAGES[3],
                    'interaction: kind=take result=taken ref=' + form(0x33C3E)])
        elif path.stem == 'AlainFreed':
            from verify_sancre_shrine import check as check_shrine
            check_freed_blades(state, 0x33C05, 4)
            check_shrine(path, 53)
            if saving:
                verify_events(out / 'process.log', ['actor=' + form(0x33CD9) + ' killer=dynamic:player',
                    f'setstage quest={form(0x1E72B)} stage=53',
                    f'moveto ref={form(0x35DAD)} marker={form(0x33CD9)}'])
        elif path.stem in ('PrisonReturn', 'CatacombsHall'):
            check_freed_blades(state, 0x341F2 if path.stem == 'PrisonReturn' else 0x33C05, 3)
            if saving and path.stem == 'CatacombsHall':
                verify_events(out / 'process.log', ['result=teleport ref=' + form(ref)
                              for ref in (0x35DB2, 0x341FC, 0x344B1)])
        elif path.stem == 'ValdemarFreed':
            check_freed_blades(state, 0x35D91, 3)
            if saving:
                verify_events(out / 'process.log', ['actor=' + form(0x364BF) + ' killer=dynamic:player',
                    f'setstage quest={form(0x1E72B)} stage=52',
                    f'moveto ref={form(0x364BE)} marker={form(0x364BF)}'])
        elif path.stem in ('WardenDefeated', 'KastavKeyTaken', 'BeyondPrisonDoor'):
            from verify_sancre_prison_key import check_state as check_prison_key
            check_freed_blades(state, 0x35D91, 2)
            check_prison_key(state, path, looted=path.stem != 'WardenDefeated', crossed=path.stem == 'BeyondPrisonDoor')
            if saving and path.stem == 'BeyondPrisonDoor':
                verify_events(out / 'process.log', WARDEN_EVENTS)
        elif path.stem == 'PrisonEntrance':
            check_freed_blades(state, 0x35D91, 2)
            if saving:
                verify_events(out / 'process.log', ['result=teleport ref=' + form(ref) for ref in (0x344B2, 0x341FE)])
        elif path.stem == 'CasnarFreed':
            check_freed_blades(state, 0x3447B, 2)
            if saving:
                verify_events(out / 'process.log', ['result=animated ref=' + form(0x96A4D),
                    'actor=' + form(0x364CE) + ' killer=dynamic:player',
                    f'setstage quest={form(0x1E72B)} stage=51',
                    f'moveto ref={form(0x364CD)} marker={form(0x364CE)}'])
        elif path.stem == 'Judgment':
            check_freed_blades(state, 0x3447B, 1)
            if saving:
                verify_events(out / 'process.log', ['result=teleport ref=' + form(ref) for ref in (0x33FD3, 0x341FC)])
        elif path.stem == 'RielusFreed':
            check_freed_blades(state, 0x33FD1, 1)
            if saving:
                verify_events(out / 'process.log', ['actor=' + form(0x364C8) + ' killer=dynamic:player',
                    *[f'Native dialogue menu: actor={form(0x364C9)} info={FORM}{line}' for line in RIELUS_LINES[:3]],
                    f'setstage quest={form(0x1E72B)} stage=50',
                    f'Native dialogue menu: actor={form(0x364C9)} info={FORM}{RIELUS_LINES[-1]}'])
        elif path.stem == 'SancreGate':
            from verify_sancre_entry import verify_save as verify_sancre
            verify_sancre(path, True)
            check_sancre_gate(state)
            require(math.dist(state['player']['position'][:3], route('sancre-descent')[-1]) < 180,
                    'Expected the player at the Sancre Tor lever')
            if saving:
                verify_events(out / 'process.log', SANCRE_GATE_EVENTS)
        elif path.stem in ('SancreApproach', 'SancreEntry'):
            from verify_sancre_entry import KEY_REMOVAL, MARKER, QUEST as divines_quest, verify_save as verify_sancre
            verify_sancre(path, path.stem == 'SancreEntry')
            if saving and path.stem == 'SancreEntry':
                log = out / 'process.log'
                verify_events(log, [f'discovered ref={MARKER}', f'setstage quest={divines_quest} stage=30',
                                    KEY_REMOVAL, 'door activation: result=teleport ref=' + form(0x92E65)])
                require(log.read_text(errors='replace').count(KEY_REMOVAL) == 1, 'Expected one key removal')
        elif path.stem in ('DivineBlood', 'SancreKey'):
            from verify_sancre_entry import KEY as sancre_key, QUEST as divines_quest
            taken = path.stem == 'SancreKey'
            progress = next(q for q in state['quests'] if q['quest'] == divines_quest)
            stages = [5, 10, 20] if taken else [5, 10]
            require(progress['running'] and progress['stage'] == stages[-1] and progress['completed_stages'] == stages
                    and count(state['player'], sancre_key) == int(taken), 'Incorrect Sancre Tor assignment')
            require(form(0x26D58) in state['spoken_dialogue_infos'], 'Missing Martin briefing')
            if taken:
                require({form(0x36645), form(0x36668)} <= set(state['spoken_dialogue_infos']), 'Missing Sancre Tor briefing')
                if saving:
                    verify_events(out / 'process.log', [f'setstage quest={divines_quest} stage=10',
                        f'actor={form(0x1E745)} info={form(0x26D58)}', f'actor={form(0x1CB98)} info={form(0x36645)}',
                        f'setstage quest={divines_quest} stage=20', f'item={form(sancre_key)} count=1',
                        f'actor={form(0x1CB98)} info={form(0x36668)}'])
        elif path.stem == 'GateReport':
            from verify_bruma_gate_debrief import check_dialogue, check_report
            check_report(state, path, debrief_fame if saving else fame(state))
            if saving:
                check_dialogue(out / 'process.log')
        elif path.stem == 'Debrief':
            debrief_fame = fame(state)
            from verify_bruma_gate_debrief import BRUMA_GATE, BURD, BURD_REPLY, verify_quest
            verify_quest(state, path, BRUMA_GATE, 55, True, [50, 55])
            require(BURD_REPLY in state['spoken_dialogue_infos'], 'Missing Burd debrief')
            if saving:
                verify_events(out / 'process.log', [f'setstage quest={BRUMA_GATE} stage=55',
                              f'Native dialogue menu: actor={BURD} info={BURD_REPLY}'])
        elif path.stem == 'BrumaClosed':
            from verify_bruma_gate_closure import check_return
            check_return(state, path)
            if saving:
                require(count(state['player'], bruma_award) == before_stones + 1 and fame(state) == before_fame + 2,
                        'Incorrect Bruma Sigil Stone or fame reward')
            else:
                trace = (out / 'process.log').read_text(errors='replace')
                require('closed-oblivion-gate' not in trace and 'list=' + FORM + '05e1d9' not in trace
                        and 'setstage quest=' + FORM + '01e72c stage=50' not in trace, 'Replayed Bruma gate closure')
        elif path.stem == 'BrumaStone':
            if not saving:
                from verify_bruma_gate_closure import check_award
                bruma_award = int(check_award(out / 'process.log')[-6:], 16)
                before_stones, before_fame = count(state['player'], bruma_award), fame(state)
            from verify_bruma_sigil_keeper import CHAMBER, check_party as check_chamber
            check_chamber(path, CHAMBER, 40)
            require(math.dist(state['player']['position'][:3], (1, 32, 339)) < 200,
                    'Player did not reach the Bruma Sigil Stone')
            dead = {a['actor'] for a in state['native_actor_life'] if a['phase'] == 1}
            require(all(actor in dead for actor in SIGIL_DEFENDERS), 'Sigil chamber defenders still alive')
        elif path.stem in ('SigilKey', 'Sigillum'):
            from verify_bruma_sigil_keeper import CHAMBER, TOWER, check_entry, check_key, check_reload
            from verify_bruma_gate_tower import check_party as check_sigil_party
            inside = path.stem == 'Sigillum'
            cell = CHAMBER if inside else TOWER
            check_sigil_party(path, cell, 40 if inside else 35)
            check_key(state, path, cell, True)
            if inside:
                (check_entry if saving else check_reload)(out / 'process.log')
        elif path.stem == 'High':
            from verify_bruma_upper_tower import TOWER, check_landing as check_upper
            check_upper(state, path, TOWER, (-600, 390, 2987), 400, True)
        elif path.stem in ('Corridor', 'Middle', 'Upper', 'HighBalcony'):
            from verify_bruma_corridors import check_stop
            check_stop(path, path.stem)
            if path.stem == 'HighBalcony':
                from verify_bruma_sigil_keeper import TOWER, check_key
                check_key(state, path, TOWER, False)
            if saving and path.stem == 'Corridor':
                from verify_bruma_upper_tower import check_crossing
                check_crossing(out / 'process.log', defenders)
            if saving and path.stem == 'HighBalcony':
                verify_events(out / 'process.log', ['result=teleport ref=' + form(0x562AB) + ' destination=FormId:0x105619b'])
        elif path.stem == 'Swing':
            from verify_bruma_hall_ascent import BLADE, TRIGGER, check_swing
            check_swing(state, path)
            if saving:
                verify_events(out / 'process.log', [f'playgroup ref={BLADE} group=unequip played=true',
                                                   f'activate-script ref={BLADE} activator={TRIGGER}'])
        elif path.stem in ('UpperExit', 'Balcony'):
            from verify_bruma_hall_ascent import HALLS, TOWER, check_landing
            if path.stem == 'UpperExit':
                check_landing(path, HALLS, (498, 210, 3178))
            else:
                from verify_bruma_upper_tower import check_landing as check_balcony
                check_landing(path, TOWER, (878, 161, 2355))
                check_balcony(state, path, TOWER, (878, 161, 2355), 450, False)
                if saving:
                    verify_events(out / 'process.log', ['result=teleport ref=' + form(0x56280)])
        elif path.stem == 'BeforeBlade':
            from verify_bruma_hall_ascent import HALLS, HALL_ENEMIES, check_encounters, check_party as check_hall_party
            check_hall_party(path, HALLS)
            check_encounters(state, path, HALL_ENEMIES[:3])
            require(math.dist(state['player']['position'][:3], (-2028, -1200, 3048)) < 100,
                    'Expected the upper corridor approach')
            if saving:
                verify_events(out / 'process.log', ['result=animated ref=' + form(0x56269)])
        elif path.stem == 'HallsRamp':
            from verify_bruma_rending_halls import check_fight, check_ramp
            if saving:
                check_fight(seed, out / 'process.log')
            check_ramp(path)
        elif path.stem == 'Tower':
            from verify_bruma_gate_tower import TOWER, check_party as check_tower_party
            check_tower_party(path, TOWER)
            if saving:
                verify_events(out / 'process.log', ['result=teleport ref=' + form(0x55FCA)])
        elif path.stem in ('NorthRoad', 'WestRoad'):
            from verify_bruma_gate_tower import check_party as check_road_party
            cell, enemies = ((0x54F20, TURRET_ENEMIES) if path.stem == 'NorthRoad'
                             else (0x54C26, WEST_ENEMIES))
            check_road_party(path, form(cell))
            lives = {a['actor']: a['phase'] for a in state['native_actor_life']}
            require(all(lives.get(k) == 1 for k in enemies), f'{path.stem} encounter incomplete')
        elif path.stem == 'GuardDetail':
            from verify_bruma_gate_tower import BRIDGE, check_party as check_bridge_party
            check_bridge_party(path, BRIDGE)
        elif path.stem == 'Party':
            from verify_bruma_gate_entry import BRUMA_GATE, GATE, check
            check(path, 35)
            if saving:
                verify_events(out / 'process.log', [f'result=teleport ref={GATE}',
                              f'setstage quest={BRUMA_GATE} stage=35'])
        elif path.stem == 'Approach':
            from verify_bruma_gate_entry import BRUMA_GATE, BURD, GUARDS, LINES, REPLIES
            quest = next(q for q in state['quests'] if q['quest'] == BRUMA_GATE)
            life = {a['actor']: a['phase'] for a in state['native_actor_life']}
            require(quest['stage'] == 33 and all(life[r] == 0 for r in (BURD, *GUARDS)),
                    'Failed to keep the detail alive')
            if saving:
                verify_events(out / 'process.log', [f'_{i:08x}_1.mp3 lip=' for i in LINES[2:]]
                              + [f'setstage quest={BRUMA_GATE} stage=33']
                              + [f'_{i:08x}_1.mp3' for i in REPLIES] + [f'requested={form(0x3ECF1)}'])
        elif path.stem == 'Muster' and not saving:
            from verify_bruma_gate_entry import check
            check(path, 30)
        elif path.stem == 'Speech':
            from verify_bruma_gate_entry import BRUMA_GATE, BURD, LINES, check
            check(path, 32)
            if saving:
                verify_events(out / 'process.log', [
                    f'actor={BURD} info={form(0x3A844)} choices=2', f'setstage quest={BRUMA_GATE} stage=31',
                    f'setstage quest={BRUMA_GATE} stage=32', *[f'_{i:08x}_1.mp3 lip=' for i in LINES[:2]]])
        elif path.stem == 'Muster' and saving:
            from verify_bruma_gate_meeting import BRUMA_GATE, BURD, GATE, verify_save
            verify_save(state, path, 30, crime, reputation)
            log = out / 'process.log'
            verify_events(log, [
                f'result=teleport ref={form(0x31468)}', f'setstage quest={BRUMA_GATE} stage=30',
                f'actor={BURD} info={form(0x26EE9)} choices=2', '_00026ee9_2.mp3',
                f'actor={BURD} info={form(0x3A854)} choices=0 goodbye=1',
                f'setweather weather={form(0x836D5)} override=true applied=true'])
            verify_events(log, [f'ref={GATE} group=specialidle played=true'])
            require(not any('ObScript diagnostic:' in line and form(0x981BF) in line
                            for line in log.read_text(errors='replace').splitlines()), 'Gate script stopped')
        elif path.stem == 'Assigned':
            from verify_bruma_gate_meeting import BRUMA_GATE, GATE_PARENT, verify_save
            verify_save(state, path, 20, crime, reputation)
            verify_events(out / 'process.log', [
                '01cb98 info=' + form(0x26EA7) + ' choices=1', '_00026ea7_4.mp3',
                f'setstage quest={BRUMA_GATE} stage=20', f'enable ref={GATE_PARENT}', '_00026efb_1.mp3'])
        elif path.stem == 'Star' and not saving:
            source = state
        elif saving and path.stem in ('BeforeMartin', 'Ritual'):
            from verify_martin_artifact import BRUMA_GATE, DAEDRA, MARTIN, STAR, WISP_PARENT, verify_state
            verify_state(path, source, path.stem == 'Ritual')
            if path.stem == 'Ritual':
                removal = f"removeitem owner={source['player']['reference']} item={form(STAR)} count=1"
                verify_events(out / 'process.log', [
                    'Fast travelled to Cloud Ruler Temple', f'result=teleport ref={form(0x31494)}',
                    f'actor={MARTIN} info={form(0x26D6D)} choices=2', '_00026d6d_2.mp3', removal,
                    f'setstage quest={DAEDRA} stage=30', f'setstage quest={DAEDRA} stage=100',
                    f'disable ref={WISP_PARENT}', '_00026d6b_1.mp3', f'setstage quest={BRUMA_GATE} stage=10',
                    '_00026ef4_1.mp3'])
                require((out / 'process.log').read_text(errors='replace').count(removal) == 1,
                        'Repeated artifact handoff')
        elif path.stem == 'Star' and saving:
            from verify_azuras_star import AZURA, DAEDRA, STAR, check
            verify_events(out / 'process.log', ['result=teleport ref=' + form(0x15C4B),
                          'disableplayercontrols movement=true', '_0002c6c5_1.mp3', '_0002c6c6_1.mp3',
                          'enableplayercontrols movement=true', f'setstage quest={AZURA} stage=100',
                          f'setstage quest={DAEDRA} stage=20',
                          f"additem owner={source['player']['reference']} item={form(STAR)} count=1"])
            check(path, source)
        elif path.stem == 'MineMouth' and saving:
            from verify_gutted_mine import check
            check(path, True, crime)
            require(math.dist(state['player']['position'][:3], (-1386,88,425)) < 100, 'Missed the exit')
        elif path.stem == 'Freed' and saving:
            from verify_gutted_mine import check
            check(path, True, crime)
        elif path.stem == 'FourthBrother' and saving:
            check_workings(state, crime, 4)
        elif path.stem == 'Deep' and saving:
            check_workings(state, crime, 3)
            require(math.dist(state['player']['position'][:3], route('lower-mine')[-1]) < 100,
                    'Did not reach the lower mine')
        elif saving and path.stem in ('FirstBrother', 'SecondBrother', 'PullRope'):
            total = {'FirstBrother': 1, 'SecondBrother': 2, 'PullRope': 3}[path.stem]
            check_workings(state, crime, total)
        elif path.stem == 'MineEntry' and not saving:
            crime = state['native_crime']
        elif path.stem == 'MineEntry' and saving:
            from verify_gutted_mine import check
            require(state['player']['cell'] == FORM + '015c40', 'Expected Gutted Mine')
            check(path, False, source['native_crime'])
        elif path.stem == 'Accepted' and not saving:
            from verify_azura_offering import verify_offering
            verify_offering(path, state, state, True)
            source = state
        elif path.stem == 'Accepted' and saving:
            from verify_azura_offering import verify_offering
            verify_offering(path, state, source, True)
            verify_events(out / 'process.log', [
                'Do you wish to offer Glow Dust', 'item=' + FORM + '01ebe8 count=1',
                'disableplayercontrols movement=true', *[f'_0002c6c{i}_1.mp3' for i in range(1, 5)],
                'enableplayercontrols movement=true', 'setstage quest=' + FORM + '0146a2 stage=20'])
        elif path.stem == 'ShrineDawn' and not saving:
            source = state
        elif path.stem == 'ShrineDawn' and saving:
            from verify_azura_offering import verify_offering
            verify_offering(path, state, source, False)
            require(5 <= state['clock']['hour'] < 7 and FORM + '01ebe4' in state['spoken_dialogue_infos'],
                    'Missing briefing or outside the dawn offering window')
        elif path.stem == 'Arrival':
            from verify_azura_offering import verify_offering
            from verify_azuras_shrine_arrival import ALTAR, SHRINE
            if not saving:
                source = state
            else:
                verify_offering(path, state, source, False)
                refs = {r['key']: r for r in state['references']}
                require(refs[SHRINE]['custom_state'].get('native.map_marker.reveal') == 3 and
                        math.dist(state['player']['position'][:3], refs[ALTAR]['position'][:3]) < 1400,
                        'Did not discover the shrine and reach the altar')
        elif saving and path.stem in ('LevelTwo', 'Offering'):
            from verify_azura_glow_dust import verify_checkpoint
            from verify_azura_offering import level_progress
            require(state['player']['actor_values']['level'] == 2 and level_progress(path) == progress - 10,
                    'Rest did not consume exactly one level')
            stats = state['player']['actor_values']
            current = [stats[attr + '.base'] for attr in ('strength', 'speed', 'endurance', 'health')]
            if path.stem == 'LevelTwo':
                require(all(a > b for a, b in zip(current, before_rest)), 'Missing level-up gains')
                leveled = current
            else:
                require(current == leveled, 'Lost level-up gains on returning upstairs')
                verify_checkpoint(path, crime, level=2)
        elif path.stem == 'Trained':
            from verify_azura_glow_dust import verify_checkpoint
            from verify_azura_offering import level_progress
            progress = level_progress(path)
            if not saving:
                crime = state['native_crime']
                stats = state['player']['actor_values']
                before_rest = [stats[attr + '.base'] for attr in ('strength', 'speed', 'endurance', 'health')]
            require(progress >= 10, 'Not ready to level up')
            if saving:
                verify_checkpoint(path, crime)
        elif path.stem == 'Dust':
            from verify_azura_glow_dust import DUST, PLACED_DUST
            sample = next(r for r in state['references'] if r['key'] == PLACED_DUST)
            require(count(state['player'], DUST) == 1 and sample['deleted'] and sample['custom_state']['count'] == 0,
                    'The placed glow dust did not transfer to the player')
            if saving:
                require(state['native_crime'] == crime, 'Crime changed during guild pickup')
            crime = state['native_crime']
        elif path.stem == 'Member':
            crime = state['native_crime']
            from verify_azura_glow_dust import GUILD, GUILD_HALL, JOIN, DUST
            player = state['player']
            join = next(q for q in state['quests'] if q['quest'] == JOIN)
            factions = next(b['factions'] for b in state['native_actor_bases'] if b['base'] == form(7))
            require(player['cell'] == GUILD_HALL and [GUILD, 0] in factions and join['stage'] == 50
                    and count(player, 0x2229C) == 1 and count(player, 0x26D8B) == 1
                    and count(player, DUST) == 0, 'Expected membership, key and charter before collecting glow dust')
        elif path.stem in ('Briefed', 'ShrineLead'):
            from verify_martins_daedric_artifact_lead import verify_checkpoint
            verify_checkpoint(path, path.stem == 'ShrineLead')
        elif path.stem == 'Warning':
            from verify_jauffres_spy_report import verify_report
            verify_report(path, rooms=tuple(map(form, (0x313AE, 0x3FE50, 0xADD, 0x448E, 0x44AD))))
        elif path.stem in ('Authorized', 'Evidence'):
            from verify_brumas_spy_orders import verify
            verify(path, 70 if path.stem == 'Authorized' else 80, allow_hall=True)
        elif path.stem == 'Encounter':
            from verify_runestone_encounter import check_encounter
            check_encounter(state)
        elif path.stem == 'Armed':
            from verify_runestone_encounter import check_armed
            armed = check_armed(state)
        elif path.stem in ('Orders', 'Runestone'):
            from verify_spies_briefing import JAUFFRE, STEFFAN, SPIES, JEARL, verify_state
            verify_state(state, [10, 20] if path.stem == 'Orders' else [10, 20, 25], path)
            if saving and path.stem == 'Runestone':
                verify_events(out / 'process.log', [
                    f'actor={JAUFFRE} info=' + FORM + '020075 choices=1', '_00020075_2.mp3',
                    f'setstage quest={SPIES} stage=20', f'enable ref={JEARL}',
                    f'actor={JAUFFRE} info=' + FORM + '020076', '_00020076_3.mp3',
                    f'setstage quest={SPIES} stage=25', f'actor={STEFFAN} info=' + FORM + '020077',
                    '_00020077_2.mp3'])
        elif path.stem in ('GreatHall', 'BookDelivered'):
            from verify_martin_xarxes import BOOK, DESK_BOOK, SHRINE, SPIES, check_transfer, verify_state
            verify_state(state, path.stem == 'BookDelivered', form(0x313AE))
            if path.stem == 'GreatHall':
                great_hall = state
            elif saving:
                check_transfer(great_hall, state)
                verify_events(out / 'process.log', [
                    'Fast travelled to Cloud Ruler Temple', 'result=teleport ref=' + FORM + '031494',
                    '_0008b604_2.mp3', f'removeitem owner=dynamic:player:0000000000000001 item={BOOK} count=1',
                    '_0008b618_2.mp3', f'setstage quest={SHRINE} stage=100', f'setstage quest={SPIES} stage=10',
                    f'enable ref={DESK_BOOK}', '_0008b619_4.mp3'])
        elif path.stem == 'Daylight':
            from verify_shrine_escape import SHRINE, verify_state
            position = verify_state(state, allow_onward=True)
            if saving and escape_door == form(0x1E900):
                require(math.dist(priest_position, position) >= 80, 'Jeelius stopped on the road')
            if saving:
                verify_events(out / 'process.log', ['playgroup ref=' + FORM + '09087a group=forward played=true',
                              'result=teleport ref=' + FORM + '01e900', f'setstage quest={SHRINE} stage=70'])
        elif path.stem == 'Rear':
            from verify_shrine_ceremony import JEELIUS, SHRINE
            quest = next(q for q in state['quests'] if q['quest'] == SHRINE)
            life = next(a for a in state['native_actor_life'] if a['actor'] == JEELIUS)
            movement = next(a for a in state['actor_ai'] if a['actor'] == JEELIUS)
            priest_position = movement['last_valid_position'][:3]
            escape_door = movement['last_transition_door']
            require(life['phase'] == 0 and {51, 60} <= set(quest['completed_stages']), 'Rescue or theft lost')
            require(state['player']['cell'] == form(0x1E8CD) and count(state['player'], 0x5599) == 1,
                    'Failed to reach the rear exit with the Xarxes')
            if saving:
                verify_events(out / 'process.log', ['result=teleport ref=' + FORM + '022dce'])
        elif path.stem in ('Quarters', 'Bunks'):
            from verify_shrine_ceremony import JEELIUS, SHRINE
            quest = next(q for q in state['quests'] if q['quest'] == SHRINE)
            life = next(a for a in state['native_actor_life'] if a['actor'] == JEELIUS)
            require(life['phase'] == 0 and {51, 60} <= set(quest['completed_stages']), 'Jeelius or book lost')
            require(state['player']['cell'] == form(0x22DCC) and count(state['player'], 0x5599) == 1,
                    'Failed to reach the quarters with the Xarxes')
            if path.stem == 'Bunks':
                lives = {a['actor']: a['phase'] for a in state['native_actor_life']}
                require(all(lives[form(i)] != 0 for i in (0x94E90, 0x94E9A, 0x94E97)),
                        'Dormitory guards still active')
            elif saving:
                verify_events(out / 'process.log', ['actor=' + FORM + '036651 killer=dynamic:player',
                              'result=teleport ref=' + FORM + '022c36'])
        elif path.stem == 'Released':
            from verify_shrine_ceremony import JEELIUS, SHRINE, verify_state
            verify_state(state, True)
            verify_events(out / 'process.log', [
                'messagebox text=Do you want to release the prisoner?', f'setunconscious actor={JEELIUS} value=false',
                f'setstage quest={SHRINE} stage=51', f'Native NPC furniture: actor={JEELIUS} phase=0'])
        elif path.stem == 'Xarxes':
            from verify_shrine_ceremony import JEELIUS, SHRINE
            quest = next(q for q in state['quests'] if q['quest'] == SHRINE)
            life = next(a for a in state['native_actor_life'] if a['actor'] == JEELIUS)
            book = next(r['custom_state'] for r in state['references'] if r['key'] == form(0x1E746))
            require(life['phase'] == 0 and {51, 60} <= set(quest['completed_stages']), 'Rescue or theft failed')
            require(book['read'] and book['taken'] and book['count'] == 0 and count(state['player'], 0x5599) == 1,
                    'Missing or duplicate Mysterium Xarxes')
        elif path.stem == 'Recovered':
            from verify_harrow_escort import HARROW, counts
            from verify_shrine_ceremony import JEELIUS
            refs = {r['key']: r for r in state['references']}
            require(refs[JEELIUS]['custom_state'].get('obscript.unconscious'), 'Captive released too early')
            require(count(state['player'], 0x9588D) == 1, 'Missing recovered belongings')
            if saving:
                verify_events(out / 'process.log', ['actor=' + FORM + '01fb2e killer=dynamic:player',
                              f'actor={HARROW} killer=dynamic:player', 'inventory add event: item=' + FORM + '022b83'])
                require(counts(state['player']['inventory']) == belongings, 'Equipment lost or duplicated')
        elif path.stem == 'Altar':
            from verify_harrow_escort import HARROW, counts
            harrow = next(r for r in state['references'] if r['key'] == HARROW)
            belongings = counts(state['player']['inventory']) + counts(harrow['inventory'])
            from verify_shrine_ceremony import JEELIUS, SHRINE, verify_state
            verify_state(state, False)
            require(count(state['player'], 0x25224) == 1, 'Missing ritual dagger')
            if saving:
                verify_events(out / 'process.log', [
                    f'setstage quest={SHRINE} stage=45', f'setunconscious actor={JEELIUS} value=true',
                    'group=speech_handsinair played=true', f'setstage quest={SHRINE} stage=48',
                    'result=teleport ref=' + FORM + '0c9ec9', f'setstage quest={SHRINE} stage=49',
                    f'setstage quest={SHRINE} stage=50', 'mq06_mq06rumayes_00024e9b_1.mp3'])
        elif path.stem == 'AtShrine' and not saving:
            from verify_harrow_escort import HARROW, SHRINE
            quest = next(q for q in state['quests'] if q['quest'] == SHRINE)
            escort = next(r for r in state['references'] if r['key'] == HARROW)
            require(quest['stage'] == 40 and state['player']['cell'] == escort['cell'] == form(0x338EB),
                    'Lost Harrow on arrival')
        elif path.stem in ('Initiate', 'AtShrine'):
            from verify_harrow_escort import HARROW, SHRINE, verify_state
            verify_state(before, state, path.stem == 'AtShrine')
            if path.stem == 'AtShrine':
                verify_events(out / 'process.log', [f'actor={HARROW} info=' + FORM + '01f146',
                              '_0001f146_5.mp3', f'setstage quest={SHRINE} stage=40', f'destination={HARROW}',
                              'result=teleport ref=' + FORM + '090871', 'result=teleport ref=' + FORM + '01f14e'])
        elif path.stem == 'Harrow':
            before = state
            from verify_lake_arrius_passage import PLACES_FOUND, verify_gate, verify_state
            if saving:
                verify_gate(out / 'process.log')
            else:
                places = state['player']['actor_values'][PLACES_FOUND]
            verify_state(state, True, places)
        elif path.stem in ('Night', 'Glowing', 'Shrine'):
            from verify_noon_inscription import verify_course, verify_light, verify_state
            if path.stem == 'Shrine':
                verify_state(state)
                if saving:
                    verify_course(out / 'process.log')
            else:
                verify_light(state, path.stem == 'Glowing')
        elif path.stem in ('Hint', 'HintTwo', 'Cipher'):
            from verify_tar_meena_cipher import verify_course, verify_state
            verify_state(state, {'Hint': 91, 'HintTwo': 92, 'Cipher': 93}[path.stem])
            if saving and path.stem == 'Cipher':
                verify_course(out / 'process.log')
        elif path.stem in ('Gallery', 'Ambush', 'Fourth'):
            from verify_sponsor_meeting import verify_route, verify_state
            verify_state(state, 'handoff' if path.stem == 'Fourth' else path.stem.lower())
            if saving and path.stem == 'Fourth':
                verify_route([out / 'process.log'])
        elif path.stem == 'South':
            from verify_baurus_lower_hall import BAURUS, SEWER, verify_wheel
            verify_wheel(state)
            ai = next(a for a in state['actor_ai'] if a['actor'] == BAURUS)
            require(state['player']['cell'] == ai['cell'] == SEWER and ai['last_transition_door'] == form(0x6AF26),
                    'Baurus did not lead us back through the south passage')
        elif path.stem == 'Hall':
            from verify_baurus_lower_hall import verify_state, verify_events as sewer_events
            verify_state(state)
            if saving:
                sewer_events([out / 'process.log'], [
                    'result=teleport ref=' + form(0x6AF26),
                    'setstage quest=' + form(0x1E727) + ' stage=76',
                    'Native dialogue menu: actor=' + form(0x32A17) + ' info=' + form(0x22CEB) + ' choices=3',
                    'Native dialogue menu: actor=' + form(0x32A17) + ' info=' + form(0x22CF4)])
        elif path.stem == 'Works':
            check_works(state)
        elif path.stem == 'Sluice':
            check_wheel(state)
            if saving:
                from verify_baurus_lower_hall import GATE, WHEEL, verify_events as sewer_events
                sewer_events([out / 'process.log'], [
                    'actor=' + FORM + '032a17 package=' + FORM + '09589a phase=6->7',
                    'playgroup ref=' + WHEEL + ' group=Forward played=true',
                    'playgroup ref=' + GATE + ' group=Forward played=true'])
        elif path.stem == 'Drain':
            from verify_baurus_sewer_escort import verify_route, verify_state
            verify_state(state)
            if saving:
                verify_route(out / 'process.log')
        elif path.stem == 'Sponsor':
            from verify_first_edition import verify_route, verify_state
            verify_state(state)
            if saving:
                verify_route(out / 'process.log')
        elif path.stem == 'Scholar':
            from verify_tar_meena_briefing import verify_state
            verify_state(state)
        elif path.stem == 'Lead':
            from verify_luther_broads_basement import verify_state
            verify_state(state)
        elif path.stem == 'Standing':
            from verify_luther_broads_surveillance import verify_state
            verify_state(state)
            require(form(0x22B16) in state['spoken_dialogue_infos']
                    and next(q for q in state['quests'] if q['quest'] == form(0x1E727))['stage'] == 30,
                    'Missing agreement with Baurus')
        elif path.stem == 'Dawn':
            from verify_path_of_dawn_briefing import verify_state
            verify_state(state)
            require({form(0x37CF1), form(0x1EFE3)} <= set(state['spoken_dialogue_infos']),
                    'Missing Blades decision or briefing')
        elif path.stem == 'Inn':
            require(state['player']['cell'] == form(0x2C1BE)
                    and next(q for q in state['quests'] if q['quest'] == form(0x1E727))['stage'] == 20,
                    'Wrong inn or missed the briefing')
            actors = {a['actor']: a for a in state['actor_ai']}
            require(all(actors[form(i)]['cell'] == form(0x2C1BE) for i in (0x32A17, 0x22B0C)),
                    'Missing Baurus or Astav')
        elif path.stem == 'Reception':
            check_reception(state)
        elif path.stem in ('TempleBound', 'TempleArrival'):
            check_party(state, path.stem)
        elif path.stem == 'Defended':
            check_priory(state)
        elif path.stem in ('OutsideChapel', 'CityExit', 'Return'):
            check_escort(state, path.stem)
        elif names[0] not in ('BeforeJauffre', 'Camp', 'Hill') and (saving or names[0] != 'Barricade'):
            check_siege(state, path.stem)
        elif names[0] in ('Hill', 'Barricade'):
            check_camp(state)
            if saving:
                require(math.dist(state['player']['position'][:3], route('kvatch')[-1]) < 80,
                        'Short of the Kvatch barricade')
        elif names[0] == 'Camp':
            if saving:
                check_camp(state)
            else:
                check_delivery(state, 'Delivered')
        else:
            check_delivery(state, path.stem if saving else 'Shore')
        print('Verified', path.name, flush=True)
        del state
    return path


CHAPTERS = {
    'weynon': (weynon, ['BeforeJauffre', 'Delivered']),
    'camp': (camp, ['Camp']),
    'hill': (climb, ['Hill']),
    'barricade': (barricade, ['Barricade']),
    'gate': (gate, ['AtGate', 'InsideGate']),
    'deadlands': (deadlands, ['Bridge', 'Slope']),
    'feast': (blood_feast, ['Feast']),
    'corridors': (corridors, ['Landing']),
    'ascent': (ascent, ['HighBridge', 'Reaper']),
    'keeper': (keeper, ['KeeperDefeated']),
    'key': (key, ['KeeperKey']),
    'backtrack': (backtrack, ['Back']),
    'unlock': (unlock, ['Ramp']),
    'summit': (summit, ['Summit']),
    'stone': (stone, ['Stone']),
    'closure': (close_gate, ['GateClosed']),
    'counterattack': (counterattack, ['GateReloaded', 'March', 'Plaza']),
    'plaza': (plaza, ['Cleared']),
    'chapel': (chapel, ['Survivors', 'Chapel']),
    'martin': (martin, ['Martin', 'SiegeWon']),
    'escort': (escort, ['OutsideChapel', 'CityExit', 'Return']),
    'defense': (defend_priory, ['Defended']),
    'amulet': (amulet, ['TempleBound']),
    'temple-road': (temple_road, ['TempleArrival']),
    'welcome': (welcome, ['Reception']),
    'briefing': (briefing, ['Dawn']),
    'boarding-house': (boarding_house, ['Inn']),
    'surveillance': (surveillance, ['Standing']),
    'basement': (basement, ['Lead']),
    'scholar': (scholar, ['Scholar']),
    'first-edition': (first_edition, ['Sponsor']),
    'drain': (drain, ['Drain']),
    'wheel': (wheel, ['Sluice']),
    'works': (works, ['Works']),
    'lower-hall': (lower_hall, ['South', 'Hall']),
    'gallery': (gallery, ['Gallery', 'Ambush', 'Fourth']),
    'cipher': (cipher, ['Hint', 'HintTwo', 'Cipher']),
    'noon': (noon, ['Night', 'Glowing', 'Shrine']),
    'arrius': (arrius, ['BeforeLake', 'Password']),
    'password': (password, ['Harrow']),
    'initiation': (initiation, ['Initiate', 'AtShrine']),
    'ceremony': (ceremony, ['Altar']),
    'recovery': (recovery, ['Recovered']),
    'rescue': (rescue, ['Released', 'Xarxes']),
    'quarters': (quarters, ['Quarters']),
    'bunks': (bunks, ['Bunks']),
    'flight': (flight, ['Rear']),
    'daylight': (daylight, ['Daylight']),
    'handoff': (handoff, ['GreatHall', 'BookDelivered']),
    'spies': (spies, ['Orders', 'Runestone']),
    'hestra': (hestra, ['Armed']),
    'ambush': (ambush, ['FirstSpy', 'Encounter']),
    'authorization': (authorization, ['Authorized']),
    'search': (search, ['Evidence']),
    'warning': (warning, ['Warning']),
    'artifact': (artifact, ['Briefed', 'ShrineLead']),
    'enrollment': (enrollment, ['Member']),
    'glow-dust': (glow_dust, ['Dust']),
    'training': (training, ['Trained']),
    'guild-rest': (guild_rest, ['LevelTwo', 'Offering']),
    'shrine-road': (shrine_road, ['Arrival']),
    'dawn': (dawn, ['ShrineDawn']),
    'petition': (petition, ['Accepted']),
    'gutted': (gutted, ['MineEntry']),
    'workings': (workings, ['FirstBrother', 'SecondBrother', 'PullRope']),
    'lower-mine': (lower_mine, ['Deep']),
    'last-brethren': (last_brethren, ['FourthBrother', 'Freed']),
    'mine-mouth': (mine_mouth, ['MineMouth']),
    'star': (star, ['Star']),
    'ritual': (ritual, ['BeforeMartin', 'Ritual']),
    'assignment': (assignment, ['Assigned']),
    'muster': (muster, ['Muster']),
    'speech': (speech, ['Speech']),
    'scamps': (scamps, ['Approach']),
    'bruma-gate': (bruma_gate, ['Party']),
    'bruma-bridge': (bruma_bridge, ['GuardDetail']),
    'turret': (turret, ['NorthRoad']),
    'west-road': (west_road, ['WestRoad']),
    'fury-spike': (fury_spike, ['Tower']),
    'rending-halls': (rending_halls, ['HallsRamp']),
    'hall-ascent': (hall_ascent, ['BeforeBlade']),
    'blade-crossing': (blade_crossing, ['Swing', 'UpperExit', 'Balcony']),
    'upper-tower': (upper_tower, ['High', 'Corridor']),
    'dark-salvation': (dark_salvation, ['Middle', 'Upper', 'HighBalcony']),
    'sigil-keeper': (sigil_keeper, ['SigilKey', 'Sigillum']),
    'sigil-climb': (sigil_climb, ['BrumaStone']),
    'bruma-collapse': (bruma_collapse, ['BrumaClosed']),
    'debrief': (burd_debrief, ['Debrief']),
    'gate-report': (report_gate, ['GateReport']),
    'divines': (divines, ['DivineBlood', 'SancreKey']),
    'sancre-road': (sancre_road, ['Foothills']),
    'sancre-ridge': (sancre_ridge, ['SancreRidge']),
    'sancre-entry': (sancre_entry, ['SancreApproach', 'SancreEntry']),
    'sancre-descent': (sancre_descent, ['SancreGate']),
    'rielus': (rielus, ['RielusFreed']),
    'judgment': (judgment, ['Judgment']),
    'casnar': (casnar, ['CasnarFreed']),
    'prison-entrance': (prison_entrance, ['PrisonEntrance']),
    'warden': (warden, ['WardenDefeated', 'KastavKeyTaken', 'BeyondPrisonDoor']),
    'valdemar': (valdemar, ['ValdemarFreed']),
    'catacombs-hall': (catacombs_hall, ['PrisonReturn', 'CatacombsHall']),
    'alain': (alain, ['AlainFreed']),
    'tiber-tomb': (tiber_tomb, ['ShrineDispelled', 'ArmorRecovered']),
    'sancre-return': (sancre_return, ['SancreReturn']),
    'carry-armor': (carry_armor, ['ArmorAtTemple']),
    'deliver-armor': (deliver_armor, ['MiscarcandAssigned']),
    'miscarcand-road': (miscarcand_road, ['WestWeald']),
    'miscarcand-entry': (miscarcand_entry, ['MiscarcandApproach', 'MiscarcandEntrance']),
    'miscarcand-pit': (miscarcand_pit, ['PitSwitch']),
    'sel-vanua': (sel_vanua, ['SelVanuaEntrance']),
    'vanua-gallery': (vanua_gallery, ['SelVanuaSwitch']),
    'morimath': (morimath, ['MorimathEntrance']),
    'welkynd': (welkynd, ['BeforeGreatStone', 'GreatWelkyndStone']),
    'king-key': (king_key, ['KingsPassage', 'MiscarcandKingKey']),
    'secret-exit': (secret_exit, ['EscapedMiscarcand']),
    'stone-hall': (stone_hall, ['StoneAtTemple']),
    'deliver-stone': (deliver_stone, ['DefenseOfBrumaAssigned']),
    'place-stone': (place_stone, ['RitualStonePlaced']),
    'council-road': (council_road, ['CouncilSummons']),
    'countess': (countess, ['CountessAgrees']),
    'council': (council, ['CouncilAssembled']),
    'deploy': (deploy, ['DeploymentSettled']),
    'bruma-east': (bruma_east, ['BrumaEastGateDefense']),
    'battlefield': (battlefield, ['BattlefieldReunion', 'MartinAddressesBruma', 'SpeechFinished']),
    'first-wave': (first_wave, ['DefendingMartin']),
    'siege': (siege, ['SecondGateOpen', 'ThirdGateOpen', 'GreatGateOpen', 'InsideGreatGate']),
    'guard-tower': (guard_tower, ['GreatGateGuardTower']),
    'masher': (masher, ['GreatGateLiftLanding', 'GreatGateTowerBridge']),
    'north-tower': (north_tower, ['GreatGateWestRoad']),
    'smoke': (smoke, ['SmokeAndScorch']),
    'smoke-passage': (smoke_passage, ['GreatGateNorthGuard']),
    'rampart': (rampart, ['GreatGateRampartOpen']),
    'world-breaker': (world_breaker, ['WorldBreaker']),
    'breaker-key': (breaker_key, ['SigilKeeperKey']),
    'vaults': (vaults, ['VaultsOfEndTimes', 'WorldBreakerBalcony']),
    'great-sigillum': (great_sigillum, ['GreatSigillum', 'BeforeGreatSigilStone']),
    'great-victory': (great_victory, ['GreatSigilStoneTaken', 'BattleOfBrumaWon']),
    'great-delivery': (great_delivery, ['ParadiseAssigned']),
    'ritual-return': (ritual_return, ['ParadiseAtCloudRulerTemple']),
    'portal-request': (portal_request, ['MartinOpensPortal']),
    'savage-garden': (savage_garden, ['MartinCastsOpenPortal', 'PortalOpen', 'SavageGarden']),
    'garden-hill': (garden_hill, ['SavageGardenHill', 'GardenBridgeRoad']),
    'kathutet': (kathutet, ['KathutetDefeated']),
    'chosen-bands': (chosen_bands, ['BandsOfTheChosen', 'BandsEquipped', 'ForbiddenGrotto']),
    'eldamil': (eldamils_offer, ['EldamilsOffer']),
    'prisoner-cage': (prisoner_cage, ['OverseersInspection', 'CageEntry', 'AfterCageRide']),
    'escape-cage': (escape_cage, ['BeyondPrisonerCage', 'EldamilRemovesBands']),
    'terrace': (terrace, ['GrottoDepths', 'TerraceOfTheDawn']),
    'palace': (palace, ['CaracAgaialor']),
    'throne': (throne, ['MankarChallenge']),
    'collapse': (collapse, ['AmuletRecovered', 'DragonfiresAssigned']),
    'elder-council': (elder_council, ['OcatoRecognizesMartin']),
    'council-ambush': (council_ambush, ['PalaceDistrictBattle']),
    'palace-district': (palace_district, ['TempleDistrictBattle']),
    'last-hope': (last_hope, ['MartinsLastHope']),
    'temple-dash': (temple_dash, ['TempleOfTheOne']),
    'dragonfires': (dragonfires, ['DragonfiresRelit']),
    'armor-commission': (armor_commission, ['ImperialArmorReady']),
    'legion-armory': (legion_armory, ['ImperialDragonArmor']),
    'champion': (champion, ['ChampionOfCyrodiil']),
}


if __name__ == '__main__':
    run_course(__file__, __doc__, 'main', 'Main quest', CHAPTERS, verify_run,
               ROOT / 'build/mq-dec16/escort01/user/saves/Bendu_Olo/Shore.omwsave', 0,
               subtitle_chapters=('elder-council',),
               timeout_overrides={'training': 4500},
               difficulty_overrides={'feast': -100, 'wheel': -100, 'keeper': -100, 'unlock': -100, 'stone': -100, 'plaza': -100, 'recovery': -100, 'quarters': -100, 'bunks': -100, 'flight': -100,
                                     'last-brethren': -100, 'scamps': -100, 'bruma-gate': -100,
                                     'bruma-bridge': -100, 'turret': -100, 'west-road': -100, 'fury-spike': -100, 'rending-halls': -100, 'hall-ascent': -100, 'blade-crossing': -100, 'upper-tower': -100, 'dark-salvation': -100, 'sigil-keeper': -100, 'sigil-climb': -100, 'sancre-ridge': -100, 'sancre-entry': -100, 'rielus': -100, 'casnar': -100, 'prison-entrance': -100, 'warden': -100, 'valdemar': -100, 'catacombs-hall': -100, 'alain': -100, 'sancre-return': -100, 'carry-armor': -100, 'miscarcand-pit': -100, 'sel-vanua': -100, 'vanua-gallery': -100, 'morimath': -100, 'welkynd': -100, 'king-key': -100, 'secret-exit': -100, 'stone-hall': -100, 'first-wave': -100, 'siege': -100, 'guard-tower': -100, 'masher': -100, 'north-tower': -100, 'smoke': -100, 'smoke-passage': -100, 'rampart': -100, 'world-breaker': -100, 'breaker-key': -100, 'vaults': -100, 'great-sigillum': -100, 'great-victory': -100, 'garden-hill': -50, 'kathutet': -100, 'chosen-bands': -100, 'eldamil': -100, 'escape-cage': -100, 'terrace': -100, 'throne': -100, 'collapse': -100, 'council-ambush': -100, 'palace-district': -100, 'last-hope': -100, 'temple-dash': -100})
