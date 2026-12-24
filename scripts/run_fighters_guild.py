"""Play the Fighters Guild from Bendu's earned Imperial City sewer exit."""
import json
import re
import time

from oblivion_campaign_map import travel
from oblivion_campaign_runtime import FORM, ROOT, run_course, verified_states
from verify_fighters_guild_anvil_entry import check_entry
from verify_fighters_guild_hunt import check_hunt
from verify_fighters_guild_quill_drop import cargo
from verify_miscarcand_delivery import fame
from verify_noon_inscription import count, form, require, verify_events


def associate(g):
    g.wait(0, 'Course player ICPrisonSewerExit01 ', 180)
    g.move('idle', 60)
    time.sleep(3)
    travel(g, 'Anvil Main Gate')
    pos = g.move('clock')
    hour = int(g.wait(pos, r'Course hour (\d+)')[1])
    if not 9 <= hour < 16:
        g.rest((9 - hour) % 24)
    pos = g.move('talk 0308d5', 70)
    g.wait(pos, 'result=teleport ref=' + FORM + '0308d5')
    g.wait(pos, 'Course player AnvilFightersGuild ', 90)
    g.save('FightersGuildBeforeJoining')
    pos = g.move('talk 035743', 60)
    g.wait(pos, 'Native dialogue menu: actor=' + FORM + '035743')
    time.sleep(.7)
    g.shot('azzan')
    g.click(939,463)
    g.dialogue(pos, '02427a')
    g.key('2')
    g.dialogue(pos, '02427c')
    g.shot('associate')
    g.click(988,655)
    time.sleep(1)
    g.save('FightersGuildAssociate')


def enter(g, door, cell):
    pos = g.move('talk ' + door, 75)
    g.wait(pos, 'result=teleport ref=' + FORM + door)
    g.wait(pos, 'Course player ' + cell + ' ', 90)


def rat_contract(g):
    g.wait(0, 'Course player AnvilFightersGuild ', 180)
    pos = g.move('talk 035743', 60)
    g.wait(pos, 'Native dialogue menu: actor=' + FORM + '035743')
    time.sleep(.7)
    g.shot('contracts')
    g.click(941,461)
    g.dialogue(pos, '03571c')
    g.click(941,484)
    g.dialogue(pos, '0356b3')
    g.shot('rats')
    g.click(988,655)
    time.sleep(1)
    g.save('RatContract')
    enter(g, '03090f', 'AnvilMainGate')
    # Crossing the threshold can precede the actual unlock by several seconds.
    g.wait(0, 'Native package door policy: actor=' + FORM + '03572c .*door=' + FORM + '0308d6 locked=0', 120)
    enter(g, '0308d6', 'AnvilArvenaThelasHouse')
    g.walk([(188,156,-198), (187,-38,-198)])
    pos = g.move('talk 03572c', 60)
    g.dialogue(pos, '0356a8')
    g.shot('arvena')
    g.click(941,435)
    g.dialogue(pos, '036625')
    g.shot('pets')
    g.click(988,655)
    time.sleep(1)
    g.save('ArvenasRats')


CELLAR_STAIRS = [(264,2,-126), (232,507,-256), (-17,516,-256)]


def basement_lion(g):
    g.wait(0, 'Course player AnvilArvenaThelasHouse ', 180)
    fight_in_cellar(g, '04ced7', 30, 'lion', 'BasementLion')
    leave_cellar(g)
    report_first_lion(g)


def fight_in_cellar(g, actor, stage, shot, save):
    enter(g, '04ce5f', 'AnvilArvenaThelasBasement')
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
    g.walk(CELLAR_STAIRS[:2])
    g.kill(actor, 48, reach=110, counter=True)
    g.wait(0, 'setstage quest=' + FORM + f'035713 stage={stage}')
    g.shot(shot)
    g.save(save)


def leave_cellar(g):
    g.key('f')
    g.walk(CELLAR_STAIRS[::-1] + [(-89,-7,-2)])
    enter(g, '04cf45', 'AnvilArvenaThelasHouse')


def report_first_lion(g):
    pos = g.move('talk 03572c', 60)
    g.dialogue(pos, '036622')
    g.key('1')
    g.dialogue(pos, '03662a')
    g.shot('hunter')
    g.click(988,655)
    time.sleep(1)
    g.save('PinarusRequested')


def check_lion(state, stage):
    check_entry(state, stage, True, cell=0x4CE5C if stage in (30, 65) else 0x308C3)
    dead = {a['actor']: a['killer'] for a in state['native_actor_life'] if a['phase'] == 1}
    player = state['player']['reference']
    require(dead.get(form(0x4CED7)) == player, 'The player must defeat the basement lion')
    if stage >= 65:
        require(dead.get(form(0x4CED8)) == player, 'The player must defeat the second lion')
    require(not any(dead.get(form(i)) == player for i in (0x4CED1, 0x4CED3, 0x4CED4, 0x4CED5)),
            'The player killed one of the pet rats')


def open_room(g, door):
    pos = g.move('use ' + door)
    g.wait(pos, 'result=animated ref=' + FORM + door)
    time.sleep(1)


def find_hunter(g):
    pos = g.move('locate 00bc72')
    loc = g.wait(pos, r'Course location AnvilPinarusInventiusHouse \([-.0-9]+, [-.0-9]+, ([-.0-9]+)')
    if float(loc[1]) > 0:
        g.walk([(-310,135,67)])
        open_room(g, '01b99e')
        g.walk([(-315,11,68)])
        # Pinarus may already be standing in the doorway.
        pos = g.move('blocker 00bc72 120')
        if g.wait(pos, r'Course blocked (true|false)')[1] == 'true':
            return
        g.walk([(-315,-85,68), (-139,-76,68)])
        open_room(g, '01b99f')
    else:
        open_room(g, '01b99b')


def pinarus(g):
    g.wait(0, 'Course player AnvilArvenaThelasHouse ', 180)
    g.walk([(-61,-86,-198), (187,-38,-198), (188,156,-198)])
    enter(g, '03093f', 'AnvilMainGate')
    enter(g, '030969', 'AnvilPinarusInventiusHouse')
    g.walk([(198,142,-198)])
    find_hunter(g)
    pos = g.move('talk 00bc72', 60)
    g.wait(pos, 'Native dialogue menu: actor=' + FORM + '00bc72')
    time.sleep(.7)
    g.shot('pinarus')
    # The optional Daedra shrines topic moves Mountain Lions down one row.
    g.click(941,461)
    try:
        g.wait(pos, 'Native dialogue menu: .*info=' + FORM + '03662b', 3)
    except TimeoutError:
        g.click(941,435)
        g.dialogue(pos, '03662b')
    g.shot('hunt')
    g.click(988,655)
    time.sleep(1)
    g.save('HuntAccepted')


def dock_gate(g):
    loc = g.wait(0, r'Course player AnvilPinarusInventiusHouse \([-.0-9]+, [-.0-9]+, ([-.0-9]+)', 180)
    if float(loc[1]) > 0:
        # Pass behind the open door leaf before turning onto the stairs.
        g.walk([(-315,-85,68), (-315,11,68), (-310,135,67), (198,142,-198)])
        open_room(g, '01b99b')
    enter(g, '0c52cb', 'AnvilExterior02')
    g.move('trek -194572 -31488 460', 60)
    g.shot('docks')
    # House doors also produce transition events. Check which side of
    # the city wall Pinarus is on before following him through the gate.
    pos = g.mark()
    loc = g.move('locate 00bc72')
    if g.wait(loc, r'Course location (\w*) ')[1] == 'AnvilExterior02':
        g.wait(pos, 'actor=' + FORM + '00bc72 package=' + FORM + '036632 .*reason=door-transition-complete', 180)
    enter(g, '006b97', 'AnvilDockGate')
    g.move('approach 00bc72', 60)
    g.shot('trail')
    g.save('DockGate')


def coastal_trail(g):
    g.wait(0, 'Course player AnvilDockGate ', 180)
    greeting = re.compile('Native dialogue menu: actor=' + FORM + '00bc72 info=' + FORM + '03661b')
    start = g.mark()
    for _ in range(250):
        if greeting.search(g.since(start)):
            break
        g.move('approach 00bc72', 70, interrupt=greeting)
        if greeting.search(g.since(start)):
            break
        time.sleep(3)
    g.wait(start, greeting, 5)
    time.sleep(.7)
    g.shot('pride')
    g.click(988,655)
    time.sleep(1)
    g.save('HuntStarted')


LIONS = tuple(map(form, (0x3662F, 0x36631, 0x3662E, 0x36630)))


def lion_hunt(g):
    from run_main_quest import fight_with_allies
    g.wait(0, 'Course player AnvilWest02 ', 180)
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
        time.sleep(.8)
    greeting = 'Native dialogue menu: actor=' + FORM + '00bc72 info=' + FORM + '03661a'
    try:
        for lion in LIONS:
            fight_with_allies(g, lion, 48)
    except TimeoutError:
        # Pinarus can force dialogue just before the final death callback,
        # pausing the player script while it is still aiming or going idle.
        if greeting not in g.since(0):
            raise
    g.wait(0, greeting)
    time.sleep(.7)
    g.shot('victory')
    g.click(988,655)
    time.sleep(1)
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'true':
        g.key('f')
        time.sleep(1)
    g.shot('lions')
    g.save('PrideDefeated')


def check_pride(state):
    dead = {a['actor']: a['killer'] for a in state['native_actor_life'] if a['phase'] == 1}
    require(form(0xBC72) not in dead, 'Pinarus did not survive the hunt')
    require(all(dead.get(lion) in (state['player']['reference'], form(0xBC72)) for lion in LIONS),
            'Bendu and Pinarus must account for all four lions')


def hunters_return(g):
    g.wait(0, 'Course player AnvilWest02 ', 180)
    g.move('idle', 60)
    time.sleep(3)
    travel(g, 'Anvil Main Gate')
    enter(g, '0308d6', 'AnvilArvenaThelasHouse')
    g.walk([(188,156,-198)])
    pos = g.move('locate 03572c')
    loc = g.wait(pos, r'Course location AnvilArvenaThelasHouse \([-.0-9]+, [-.0-9]+, ([-.0-9]+)')
    if float(loc[1]) > 0:
        g.walk([(-316,144,66)])
        open_room(g, "04ce82")
        g.walk([(-326,8,66), (-161,-83,70)])
        open_room(g, "04ce83")
        g.walk([(38,-67,66), (270,-31,70)])
    else:
        g.walk([(187,-38,-198)])
    pos = g.move('talk 03572c', 60)
    g.wait(pos, 'Native dialogue menu: actor=' + FORM + '03572c')
    time.sleep(.7)
    g.shot('report')
    g.click(941,435)
    g.dialogue(pos, '036624')
    g.shot('another')
    g.click(988,655)
    time.sleep(1)
    g.save('AnotherLion')


def second_lion(g):
    loc = g.wait(0, r'Course player AnvilArvenaThelasHouse \([-.0-9]+, [-.0-9]+, ([-.0-9]+)', 180)
    if float(loc[1]) > 0:
        g.walk([(38,-67,66), (-161,-83,70), (-315,-85,68), (-326,8,66),
                (-316,144,66), (188,156,-198), (187,-38,-198)])
    fight_in_cellar(g, '04ced8', 65, 'second', 'SecondLion')


def quill_lead(g):
    g.wait(0, 'Course player AnvilArvenaThelasBasement ', 180)
    leave_cellar(g)
    pos = g.move('locate 03572c')
    loc = g.wait(pos, r'Course location AnvilArvenaThelasHouse \([-.0-9]+, [-.0-9]+, ([-.0-9]+)')
    if float(loc[1]) > 0:
        g.walk([(-61,-86,-198), (187,-38,-198), (188,156,-198), (-316,144,66),
                (-326,8,66), (-315,-85,68), (-161,-83,70), (38,-67,66), (270,-31,70)])
    pos = g.move('talk 03572c', 60)
    g.wait(pos, 'Native dialogue menu: actor=' + FORM + '03572c')
    time.sleep(.7)
    g.shot('accusation')
    g.click(941,435)
    g.dialogue(pos, '036637')
    g.shot('quill')
    g.click(988,655)
    time.sleep(1)
    g.save('QuillLead')


def leave_arvena(g):
    loc = g.wait(0, r'Course player AnvilArvenaThelasHouse \([-.0-9]+, [-.0-9]+, ([-.0-9]+)', 180)
    if float(loc[1]) > 0:
        g.walk([(38,-67,66), (-161,-83,70), (-315,-85,68), (-326,8,66),
                (-316,144,66), (188,156,-198)])
    else:
        g.walk([(-61,-86,-198), (187,-38,-198), (188,156,-198)])
    enter(g, '03093f', 'AnvilMainGate')


def garden_watch(g):
    from run_dark_brotherhood import wait_until
    leave_arvena(g)
    g.walk([(-192230,-29182,371), (-192215,-28600,395), (-192225,-28440,405)])
    g.move("vault -192418 -28357 407")
    # Reaching the waypoint mid-jump leaves the wait menu unavailable.
    time.sleep(1)
    wait_until(g, 20)
    g.move('sneak')
    g.wait(0, 'actor=' + FORM + '00bc69 package=' + FORM + '036638', 240)
    # Waiting for her evening errands can start the rotating idle camera.
    g.x('mousemove_relative', 8, 0, 'sleep', '.6')
    witnessed = re.compile('setstage quest=' + FORM + '035713 stage=80')
    moved = False
    for tick in range(150):
        if witnessed.search(g.since(0)):
            break
        if not moved and 'Native AI package done: actor=' + FORM + '00bc69 package=' + FORM + '036638' in g.since(0):
            # She waits if she sees us. Slip along the city wall behind her.
            moved = True
            g.shot('lookout')
            for x, y in [(-192530,-28205), (-192670,-28144), (-192844,-28094), (-193030,-28117)]:
                g.move(f'step {x} {y} 418')
                g.move('aim 00bc69 64')
                if witnessed.search(g.since(0)):
                    break
            continue
        if tick and tick % 15 == 0:
            g.x('mousemove_relative', 2, 0)
        pos = g.move('blocker 00bc69 1600')
        if g.wait(pos, r'Course blocked (true|false)')[1] == 'true':
            g.move('aim 00bc69 64')
        time.sleep(1)
    g.wait(0, witnessed, 5)
    g.shot('witness')
    g.move('stand')
    g.save('Witnessed')


def check_drop(state, expected_stage=80):
    stage, carried, drops = cargo(state)
    require(stage == expected_stage and carried == 4 and len(drops) == 1, 'Expected one witnessed venison drop')
    cell, pos, count = next(iter(drops.values()))
    require(cell == form(0xABE7) and count == 1 and abs(pos[0] + 192833.9) < 1
            and abs(pos[1] + 28288.2) < 1, 'Expected venison at the lookout')


def confession(g):
    g.wait(0, 'Course player ', 180)
    pos = g.move('talk 00bc69', 75)
    g.dialogue(pos, '036619')
    g.key('1')
    g.dialogue(pos, '03663d')
    g.shot('confession')
    g.click(941,435)
    try:
        g.wait(pos, 'Native dialogue menu: .*info=' + FORM + '036623', 3)
    except TimeoutError:
        g.click(941,411)
        g.dialogue(pos, '036623')
    g.shot('lions')
    g.click(988,655)
    time.sleep(1)
    g.save('QuillConfessed')


def rat_reward(g):
    from run_dark_brotherhood import wait_until
    g.wait(0, 'Course player ', 180)
    g.move('idle', 60)
    time.sleep(3)
    wait_until(g, 9)
    g.walk([(-192658,-28163,404), (-192427,-28345,404)])
    g.move('vault -192220 -28442 405')
    g.walk([(-192215,-28600,395), (-192230,-29182,371)])
    enter(g, '0308d6', 'AnvilArvenaThelasHouse')
    g.walk([(188,156,-198)])
    pos = g.move('locate 03572c')
    loc = g.wait(pos, r'Course location AnvilArvenaThelasHouse \([-.0-9]+, [-.0-9]+, ([-.0-9]+)')
    if float(loc[1]) > 0:
        g.walk([(-316,144,66), (-326,8,66), (-315,-85,68), (-161,-83,70), (38,-67,66), (270,-31,70)])
    else:
        g.walk([(187,-38,-198)])
    pos = g.move('talk 03572c', 60)
    g.wait(pos, 'Native dialogue menu: actor=' + FORM + '03572c .*choices=2')
    time.sleep(.7)
    g.shot('decision')
    g.key('1')
    g.dialogue(pos, '03663e')
    g.shot('paid')
    g.click(988,655)
    time.sleep(1)
    g.save('RatsPaid')


def reward_stats(state):
    return count(state['player'], 15), fame(state), state['player']['actor_values']['speechcraft.base']


def check_payment(state, before):
    check_entry(state, 100, False, cell=0x308C3)
    gold, reputation, speech = before
    require(reward_stats(state) == (gold + 100, reputation + 1, speech + 1), 'Incorrect rat contract rewards')
    shop = next(q for q in state['quests'] if q['quest'] == form(0x35714))
    require(shop['running'] and shop['stage'] == 0, 'The Unfortunate Shopkeeper did not start')


GUILD_STAIRS = [(-769,357,-4), (-765,62,-122), (-431,67,-256), (-430,191,-256),
                (-142,179,-247), (134,185,-264), (278,157,-264), (416,-2,-249)]


def shop_contract(g):
    leave_arvena(g)
    enter(g, '0308d5', 'AnvilFightersGuild')
    # Visit Azzan in his office during his 10:00 to 17:00 shift.
    from run_dark_brotherhood import wait_until
    wait_until(g, 12)
    g.walk(GUILD_STAIRS[::-1])
    enter(g, '009bc7', 'AnvilFightersGuildDinningHall')
    g.walk([(43,130,0), (-104,131,0), (-265,156,0), (-345,220,0), (-342,475,136),
            (-338,549,136), (-55,531,254)])
    enter(g, '04f904', 'AnvilFightersGuildCompanyOffices')
    time.sleep(2)
    pos = g.move('talk 035743', 60)
    g.wait(pos, 'Native dialogue menu: actor=' + FORM + '035743')
    time.sleep(.7)
    g.shot('topics')
    g.click(941,410)
    g.dialogue(pos, '033567')
    g.shot('apprentice')
    g.click(941,461)
    g.dialogue(pos, '035729')
    g.click(941,484)
    g.dialogue(pos, '0356bc')
    g.shot('lelles')
    g.click(988,655)
    time.sleep(1)
    g.save('ShopContract')


def check_shop(state, stage, cell):
    require(state['player']['cell'] == form(cell), 'Wrong location for the shop contract')
    player = next(a for a in state['native_actor_bases'] if a['base'] == form(7))
    require(dict(player['factions']).get(form(0x2228F)) == 1, 'Expected Fighters Guild Apprentice')
    shop = next(q for q in state['quests'] if q['quest'] == form(0x35714))
    require(shop['running'] and shop['stage'] == stage
            and [e['stage'] for e in shop['journal']] == list(range(10, stage + 1, 10)),
            'Incorrect shop contract history')
    require(state['cell_public_flags'].get(form(0x308D0)) is True, 'Lelles has not opened the shop')


BURGLARS = (0x35738, 0x35739, 0x3573A)


def shop_watch(g):
    g.wait(0, 'Course player AnvilFightersGuildCompanyOffices ', 180)
    g.walk([(216,-150,4), (137,-92,4), (117,130,4), (34,317,4)])
    enter(g, '04f900', 'AnvilFightersGuildDinningHall')
    g.walk([(-338,549,136), (-342,475,136), (-345,220,0), (-265,156,0), (-104,131,0), (43,130,0)])
    enter(g, '009c29', 'AnvilFightersGuild')
    g.walk(GUILD_STAIRS)
    enter(g, '03090f', 'AnvilMainGate')
    g.move('trek -194572 -31488 460', 100)
    enter(g, '006b97', 'AnvilDockGate')
    enter(g, '0308de', 'AnvilLellesQualityMerchandise')
    pos = g.move('talk 035725', 60)
    g.wait(pos, 'Native dialogue menu: actor=' + FORM + '035725')
    time.sleep(.7)
    g.shot('norbert')
    g.click(941,470)
    g.dialogue(pos, '03573f')
    g.shot('break-ins')
    g.click(988,655)
    time.sleep(1)
    g.save('LellesBriefing')


def check_briefing(state):
    check_shop(state, 20, 0x308D0)
    refs = {r['key']: r for r in state['references']}
    require(all(refs[form(ref)]['enabled'] for ref in BURGLARS), 'Missing burglars after briefing')


def burglars(g):
    from run_dark_brotherhood import wait_until
    from run_main_quest import fight_with_allies
    g.protected_actor = form(0x35725)
    g.wait(0, 'Course player AnvilLellesQualityMerchandise ', 180)
    g.walk([(64,-15,-14), (93,-136,-14), (74,-207,-14)])
    wait_until(g, 23)
    g.move('aim 0308f6 55')
    g.shot('stakeout')
    for ref in BURGLARS:
        g.wait(0, 'removeitem owner=' + form(ref) + ' item=' + form(0xA25F), 90)
    time.sleep(2)
    g.save('BreakIn')
    events = (g.out / 'events.jsonl').read_text().splitlines()
    event = next(e for e in map(json.loads, reversed(events)) if e['event'] == 'save-complete')
    check_intruders(json.loads((g.out / event['live']).read_text()))
    g.move('approach 035738', 30)
    g.shot('thieves')
    g.key('f')
    time.sleep(1)
    for thief in BURGLARS:
        fight_with_allies(g, form(thief), reach=115)
    g.wait(0, 'setstage quest=' + FORM + '035714 stage=30')
    g.key('f')
    time.sleep(2)
    g.save('BurglarsDefeated')


def check_intruders(state):
    check_briefing(state)
    refs = {r['key']: r for r in state['references']}
    values = {a['actor']: a['values'] for a in state['native_actor_values']}
    require(all(refs[form(ref)]['cell'] == form(0x308D0) and values[form(ref)][33][0] == 100
                for ref in BURGLARS), 'Expected all three burglars hostile inside the shop')


def check_burglars(state):
    check_shop(state, 30, 0x308D0)
    player = state['player']['reference']
    dead = {a['actor']: a['killer'] for a in state['native_actor_life'] if a['phase'] == 1}
    require(form(0x35725) not in dead and all(dead.get(form(ref)) in (player, form(0x35725))
            for ref in BURGLARS), 'Norbert must survive and all three burglars must fall')
    reputation = next(a['reputation'] for a in state['native_actor_values'] if a['actor'] == player)
    require(reputation['bounty_accumulator'] == 0, 'Bounty during the stakeout')


def shop_reward(g):
    from run_main_quest import loaded_snapshot
    g.wait(0, 'Course player AnvilLellesQualityMerchandise ', 180)
    state = loaded_snapshot(g.out)
    norbert = next(a for a in state['references'] if a['key'] == form(0x35725))
    if norbert['cell'] != form(0x308D0):
        enter(g, '04d53f', 'AnvilTownCenter')
        enter(g, '00bcb9', 'AnvilTheFlowingBowl')
    pos = g.move('talk 035725', 60)
    g.wait(pos, 'Native dialogue menu: actor=' + FORM + '035725')
    time.sleep(.7)
    g.shot('report')
    g.click(941,470)
    g.dialogue(pos, '0356b5')
    g.shot('payment')
    g.click(988,655)
    time.sleep(1)
    g.save('ShopPaid')


def check_shop_reward(state, before):
    quest = next(q for q in state['quests'] if q['quest'] == form(0x35714))
    require(not quest['running'] and quest['stage'] == 100
            and [e['stage'] for e in quest['journal']] == [10, 20, 30, 100], 'Incomplete shop contract')
    require(state['cell_public_flags'].get(form(0x308D0)) is False, 'Shop access was not restored')
    gold, reputation, _ = before
    require(reward_stats(state)[:2] == (gold + 100, reputation + 1), 'Incorrect shop contract rewards')
    values = next(a for a in state['native_actor_values'] if a['actor'] == state['player']['reference'])
    require(values['reputation']['bounty_accumulator'] == 0, 'Bounty after the shop contract')


def verify_run(out, seed, names):
    for path, state, saving in verified_states(out, seed, names):
        if path.stem == 'FightersGuildBeforeJoining':
            check_entry(state, 0, None, joined=False)
        elif path.stem == 'FightersGuildAssociate':
            check_entry(state, 0, None)
            if saving:
                verify_events(out / 'process.log', ['Fast travelled to Anvil Main Gate',
                              'result=teleport ref=' + form(0x308D5), 'info=' + form(0x2427A),
                              'info=' + form(0x2427C)])
        elif path.stem == 'RatContract':
            check_entry(state, 10, True)
            if saving:
                verify_events(out / 'process.log', ['info=' + form(0x3571C),
                              'setstage quest=' + form(0x35713) + ' stage=10',
                              'setcellpublicflag cell=' + form(0x308C3) + ' public=1',
                              'setcellpublicflag cell=' + form(0x4CE5C) + ' public=1'])
        elif path.stem == 'ArvenasRats':
            check_entry(state, 20, True, cell=0x308C3)
        elif path.stem in ('BasementLion', 'PinarusRequested'):
            check_lion(state, 30 if path.stem == 'BasementLion' else 40)
        elif path.stem == 'HuntAccepted':
            check_entry(state, 50, True, cell=0x308C6)
            check_hunt(state, 0x36632, 1, completed=False)
        elif path.stem == 'DockGate':
            check_entry(state, 50, True, cell=0x5699)
            check_hunt(state, 0x36632, 1, completed=False)
        elif path.stem == 'HuntStarted':
            check_entry(state, 50, True, cell=0x5697)
            check_hunt(state, 0x36633, 3)
            if saving:
                verify_events(out / 'process.log', ['event=onpackagedone unit=' + form(0x36634),
                              'package=' + form(0x36633) + ' phase=0->1 reason=package-selected',
                              'info=' + form(0x3661B)])
        elif path.stem == 'PrideDefeated':
            check_entry(state, 55, True, cell=0x5697)
            check_pride(state)
        elif path.stem == 'AnotherLion':
            check_entry(state, 60, True, cell=0x308C3)
            check_pride(state)
            if saving:
                verify_events(out / 'process.log', ['Fast travelled to Anvil Main Gate',
                              'setstage quest=' + form(0x35713) + ' stage=60', 'info=' + form(0x36624)])
        elif path.stem == 'SecondLion':
            check_lion(state, 65)
            check_pride(state)
        elif path.stem == 'QuillLead':
            check_lion(state, 70)
            require(cargo(state) == (70, 5, {}), 'Expected Quill-Weave to carry all five portions')
        elif path.stem == 'Witnessed':
            check_entry(state, 80, True, cell=0xABE7)
            check_drop(state)
        elif path.stem == 'QuillConfessed':
            if not saving:
                before = reward_stats(state)
            check_drop(state, 90)
            if saving:
                verify_events(out / 'process.log', ['info=' + form(0x36619), 'info=' + form(0x3663D),
                              'setstage quest=' + form(0x35713) + ' stage=90', 'info=' + form(0x36623)])
        elif path.stem == 'RatsPaid':
            if saving:
                check_payment(state, before)
            else:
                check_entry(state, 100, False, cell=0x308C3)
        elif path.stem == 'ShopContract':
            check_shop(state, 10, 0x4F8C8)
            if saving:
                verify_events(out / 'process.log', ['info=' + form(0x33567), 'info=' + form(0x35729),
                              'setstage quest=' + form(0x35714) + ' stage=10', 'info=' + form(0x356BC)])
        elif path.stem == 'LellesBriefing':
            check_briefing(state)
            if saving:
                verify_events(out / 'process.log', ['setstage quest=' + form(0x35714) + ' stage=20',
                              'info=' + form(0x3573F)])
        elif path.stem == 'BreakIn':
            check_intruders(state)
        elif path.stem == 'BurglarsDefeated':
            if not saving:
                before = reward_stats(state)
            check_burglars(state)
        elif path.stem == 'ShopPaid':
            if saving:
                check_shop_reward(state, before)
                verify_events(out / 'process.log', ['setstage quest=' + form(0x35714) + ' stage=100',
                              'info=' + form(0x356B5)])
        elif not saving and names == CHAPTERS['associate'][1]:
            check_entry(state, 0, None, joined=False, cell=0x5E3D)
            require(state['player']['actor_values']['health.current'] > 0, 'Expected a living player')
        else:
            raise ValueError(f'Unexpected checkpoint {path.name}')
        print('Verified', path.name, flush=True)
    return path


CHAPTERS = {
    'associate': (associate, ['FightersGuildBeforeJoining', 'FightersGuildAssociate']),
    'rat-contract': (rat_contract, ['RatContract', 'ArvenasRats']),
    'basement-lion': (basement_lion, ['BasementLion', 'PinarusRequested']),
    'pinarus': (pinarus, ['HuntAccepted']),
    'dock-gate': (dock_gate, ['DockGate']),
    'coastal-trail': (coastal_trail, ['HuntStarted']),
    'lion-hunt': (lion_hunt, ['PrideDefeated']),
    'hunters-return': (hunters_return, ['AnotherLion']),
    'second-lion': (second_lion, ['SecondLion']),
    'quill-lead': (quill_lead, ['QuillLead']),
    'garden-watch': (garden_watch, ['Witnessed']),
    'confession': (confession, ['QuillConfessed']),
    'rat-reward': (rat_reward, ['RatsPaid']),
    'shop-contract': (shop_contract, ['ShopContract']),
    'shop-watch': (shop_watch, ['LellesBriefing']),
    'burglars': (burglars, ['BreakIn', 'BurglarsDefeated']),
    'shop-reward': (shop_reward, ['ShopPaid']),
}


if __name__ == '__main__':
    run_course(__file__, __doc__, 'fighters', 'Fighters Guild', CHAPTERS, verify_run,
               ROOT / 'build/mq-dec16/escort01/user/saves/Bendu_Olo/Shore.omwsave', -100)
