"""Unattended, player-controlled Brotherhood course on an isolated Linux display."""
from datetime import date
import json
import re
import time

from oblivion_campaign_runtime import (DRIVER, FORM, ROOT, Game, RetryableAction, digest, setup, verified_states,
                                       continuation as resume_course, run_course)


def recruit(g):
    g.wait(0, 'Course player BrumaMagesGuildBasement', 180)
    time.sleep(1)
    g.rest(21)
    g.walk([(166,239,-128), (164,78,-128), (166,-21,-128), (14,-13,-128),
            (-296,-11,-128), (-458,-8,-128), (-443,-84,-128)])
    pos = g.move('use 04d4a7')
    g.wait(pos, 'result=animated ref=' + FORM + '04d4a7')
    time.sleep(2)
    g.walk([(-439,-283,-128)])
    g.move('sneak')
    g.key('f')
    time.sleep(.8)
    g.move('focus 003461 42 133')
    g.shot('selena')
    g.kill('003461', 42)
    g.move('stand')
    g.key('f')
    time.sleep(2)
    g.save('Observed')
    g.walk([(-439,-283,-128), (-268,-594,-128), (-275,-620,-128)])
    g.bed('04fa41', '022502')
    g.shot('visitor')
    for choice, info in zip('331', ('022ba1', '022ba4', '022ba5')):
        pos = g.mark()
        g.key(choice)
        g.dialogue(pos, info)
    g.click(988,655)
    g.save('Knife')


PURGE = ['025050', '025744', '025746', '025745', '0250fd', '0250fe', '0250fc']


def check_progress(state, name):
    from verify_noon_inscription import form, count, require
    from verify_dark_sanctuary import verify_state
    family = ('GiftList', 'Perennia', 'Matthias', 'Sibylla', 'Andreas', 'Caelia')
    if name in family:
        from verify_dark_next_of_kin import inspect_state
        return inspect_state(state, family.index(name))
    if name in ('Southbound', 'Ruins', 'Arch'):
        import math
        from verify_dark_coldest_sleep import inspect_state
        goal = json.loads((DRIVER / 'paths.json').read_text())[name][-1]
        require(math.dist(state['player']['position'][:3], goal) < 170, 'Missed Nornal trail checkpoint')
        return inspect_state(state, 1)
    if name in ('Petition', 'Reported', 'Paid', 'Repeat', 'DaySix', 'NextWeek'):
        from verify_dark_listener import PLAZA, SANCTUARY, inspect_state
        return inspect_state(state, 100, PLAZA if name == 'Petition' else SANCTUARY,
                             label=name, starting_gold=3819, reply=0x90796, sanctuary_clean=True,
                             speak={'Petition': 4, 'Reported': 4, 'NextWeek': 0}.get(name, 5),
                             already_paid=name in ('Repeat', 'DaySix', 'NextWeek'), assignment=None,
                             days_since_payment={'DaySix': 6, 'NextWeek': 7}.get(name, 0))
    if name in ('Named', 'Listener', 'Whispers'):
        from verify_dark_listener import CRYPT, SANCTUARY, inspect_state
        if name == 'Named':
            from verify_dark_crypt_battle import inspect_state as battle
            battle(state, traitor=4, attacked=True, defeated=True, named=True, protected=True)
        return inspect_state(state, {'Named': 50, 'Listener': 60, 'Whispers': 100}[name],
                             CRYPT if name == 'Named' else SANCTUARY, label=name,
                             starting_gold=3819, reply=0x90796, require_unequipped=False)
    if name in ('Betrayal', 'Defeat'):
        from verify_dark_crypt_battle import inspect_state
        return inspect_state(state, traitor=4, attacked=True, defeated=name == 'Defeat', protected=True)
    if name in ('Statue', 'Crypt'):
        from verify_dark_crypt_entrance import inspect_state
        return inspect_state(state, 30, party_inside=True, player_inside=name == 'Crypt')
    if name in ('Ulfgar', 'Basement', 'Diary', 'Speaker', 'Ritual'):
        from verify_dark_following_a_lead import inspect_state
        if name == 'Ritual':
            equipped = {item['base'] for item in state['player']['inventory'] if item['equipped_slots']}
            require({form(0x651D2), form(0x651D3)} <= equipped, 'Missing Black Hand attire')
        return inspect_state(state, {'Ulfgar': 25, 'Basement': 26, 'Diary': 30, 'Speaker': 40, 'Ritual': 100}[name])
    if name in ('Delivered', 'Testimony'):
        from verify_dark_enilroth_delivery import COURIER, inspect_state
        require(next(v for v in state['native_actor_life'] if v['actor'] == COURIER)['phase'] == 0,
                'Enilroth died during the investigation')
        return inspect_state(state, 2, 10, at_barrel=True) if name == 'Delivered' else inspect_state(state, 0, 20)
    if name in ('Lady', 'Lead'):
        from verify_dark_kiss_before_dying import inspect_state
        return inspect_state(state, 10 if name == 'Lady' else 100)
    if name in ('Waterline', 'OpenGate', 'Kiss', 'Dry'):
        from verify_dark_coldest_sleep import inspect_state
        if name == 'OpenGate':
            gate = next(v for v in state['references'] if v['key'] == form(0x25D59))
            require(gate['custom_state'].get('locked') is False, 'Gate is still locked')
        return inspect_state(state, 2 if name in ('Waterline', 'OpenGate') else 3)
    if name == 'Havilstein':
        from verify_dark_coldest_sleep import inspect_state
        return inspect_state(state, 1)
    if name in ('Wildeye', 'Pines', 'TwoDecker', 'Pass', 'EasternGate', 'Snowline', 'Gnoll'):
        import math
        goal = json.loads((DRIVER / 'paths.json').read_text())[name][-1]
        require(math.dist(state['player']['position'][:3], goal) < 170, 'Short of Gnoll Mountain checkpoint')
        quest = next(q for q in state['quests'] if q['quest'] == form(0x2FF24))
        require(quest['stage'] == 10 and quest['running'] and count(state['player'], 0x30195) == 1,
                'Lost the sixth assignment')
        return
    if name in ('Fredas', 'Alval', 'Stump', 'Cold'):
        from verify_dark_matter_of_honor import inspect_state
        if name == 'Fredas':
            clock = state['clock']
            require(days_to_fredas(clock) == 0 and 16 <= clock['hour'] < 24,
                    'Missed Alval’s Fredas dinner at Olav’s')
        stage = {'Fredas': 10, 'Cold': 100}.get(name, 20)
        return inspect_state(state, stage, at_stump=name == 'Stump')[:2]
    if name in ('Fisherman', 'Redman', 'BlankenmarchReturn', 'Coffin', 'Honor'):
        import math
        from verify_dark_final_justice import inspect_state
        if name in ('Fisherman', 'Redman', 'BlankenmarchReturn'):
            goal = ((109164,-120857,2104) if name == 'BlankenmarchReturn' else
                    json.loads((DRIVER / 'paths.json').read_text())[name][-1])
            require(math.dist(state['player']['position'][:3], goal) < 170, 'Missed Fort Redman trail point')
        return inspect_state(state, 100 if name == 'Honor' else 20, at_coffin=name == 'Coffin')
    if name == 'Shaleez':
        from verify_dark_final_justice import inspect_state
        return inspect_state(state, 20)
    if name == 'Mine':
        from verify_dark_final_justice import inspect_state
        target = form(0x3018F)
        life = next(v for v in state['native_actor_life'] if v['actor'] == target)
        stats = next(v for v in state['native_actor_values'] if v['actor'] == target)
        require(life['phase'] == 0 and stats['values'][55][1] == 1 and
                sum(a['spell'] == form(0x47AD6) for a in stats['passive_abilities']) == 1,
                'Shaleez dead or missing racial Water Breathing')
        return inspect_state(state, 10)
    if name in ('Training', 'Duel', 'Waterfront', 'Bridge', 'Justice'):
        from verify_dark_broken_vows import inspect_state
        return inspect_state(state, {'Training': 10, 'Justice': 100}.get(name, 20))
    if name in ('Well', 'Vows'):
        from verify_dark_next_of_kin import inspect_state
        return inspect_state(state, 5, collected=name == 'Vows', at_well=True)
    if name == 'Sisters':
        import math
        from verify_dark_next_of_kin import inspect_state
        inspect_state(state, 4)
        require(math.dist(state['player']['position'][:3], (0,-361,1)) < 130, 'Missed Three Sisters Inn')
        return
    if name == 'FiveRiders':
        import math
        from verify_dark_next_of_kin import inspect_state
        inspect_state(state, 3)
        require(math.dist(state['player']['position'][:3], (83033, -138193, 479)) < 170,
                'Missed Five Riders Stables')
        return
    valley = ('Waterside', 'Lowlands', 'Muck')
    if name in valley + ('Niben', 'Marsh', 'Blankenmarch', 'HighRoad', 'Blackwood', 'Dragon'):
        import math
        from verify_dark_next_of_kin import inspect_state
        inspect_state(state, 2 if name in valley else 3)
        goal = json.loads((DRIVER / 'paths.json').read_text())[name][-1]
        require(math.dist(state['player']['position'][:3], goal) < 170, f'Short of {name} trail checkpoint')
        return
    if name in ('Mountain', 'Farm'):
        import math
        goal = json.loads((DRIVER / 'paths.json').read_text())[name][-1]
        require(math.dist(state['player']['position'][:3], goal) < 170, 'Short of Applewatch route checkpoint')
        quest = next(q for q in state['quests'] if q['quest'] == form(0x3005F))
        require(quest['stage'] == 10 and quest['running'] and count(state['player'], 0x31B2A) == 1,
                'Lost the second assignment')
        return
    if name in ('Ridge', 'Plateau', 'Camp', 'River', 'Bank', 'Foothills', 'Summit', 'Valley', 'LeafrotTrail'):
        import math
        goal = json.loads((DRIVER / 'paths.json').read_text())[name][-1]
        require(math.dist(state['player']['position'][:3], goal) < 170, 'Trek stopped short')
        quest = next(q for q in state['quests'] if q['quest'] == form(0x7BF2))
        require(quest['stage'] == 10 and quest['running'] and count(state['player'], 0x2FB3E) == 1,
                'Lost the first assignment')
        return
    if name == 'Sands':
        from verify_dark_sands_of_resolve import inspect_state
        life = next(v for v in state['native_actor_life'] if v['actor'] == form(0x36484))
        if count(state['player'], 0x2FB3F):
            inspect_state(state, True)
            require(life['killer'] == life['actor'], 'Missing scripted self-kill')
        else:
            quest = next(q for q in state['quests'] if q['quest'] == form(0x7BF2))
            require(life['phase'] == 1 and life['killer'] == state['player']['reference'],
                    'Missing combat kill after detection')
            require(quest['stage'] == 30 and quest['running']
                    and [v['stage'] for v in quest['journal']] == [10,20,30], 'Wrong wizard journal')
            require(next(v for v in state['references'] if v['key'] == form(0x31B44))['enabled'],
                    'Great Oak drop not enabled')
        return
    if name in ('CaveEntrance', 'Discovery', 'InnerCave'):
        if name == 'InnerCave':
            require(state['player']['cell'] == form(0x33D33), 'Outside Leafrot Hollow')
        from verify_dark_wizard_journal import inspect_state
        return inspect_state(state, name != 'CaveEntrance')
    if name in ('Hollow', 'Leafrot'):
        accepted = name == 'Leafrot'
        refs = {r['key']: r for r in state['references']}
        rock = refs[form(0x31B43)]
        require(count(rock, 0x2FB3E) == int(not accepted)
                and count(state['player'], 0x2FB3E) == int(accepted), 'Wrong first note owner')
        quests = {q['quest']: q for q in state['quests']}
        for key, running, stages in ((0x30203, not accepted, [10, 100] if accepted else [10]),
                                     (0x7BF2, accepted, [10] if accepted else [])):
            quest = quests[form(key)]
            require(quest['running'] == running and quest['stage'] == (stages[-1] if stages else 0)
                    and [v['stage'] for v in quest.get('journal', [])] == stages, 'Wrong first drop journal')
        actor = next(a for a in state['actor_ai'] if a['actor'] == form(0x36484))
        require(refs[form(0x2FD77)]['enabled'] != accepted, 'Unexpected Lucien state')
        if accepted:
            require(refs[form(0x36484)]['enabled'] and actor['package'] == form(0x3648A), 'Celedaen inactive')
            require(refs[form(0x15245)]['custom_state'].get('native.map_marker.reveal', 0) & 1, 'Leafrot hidden')
        else:
            require(form(0x36484) not in refs and actor['package'] == 'null', 'Celedaen already active')
        return
    if name in ('Silencer', 'RedEyes'):
        from verify_dark_purification import inspect_state, TARGETS
        return inspect_state(state, TARGETS, rewarded=True)
    if name.startswith('Purified'):
        from verify_dark_purification import inspect_state
        n = PURGE.index(name.removeprefix('Purified')) + 1
        return inspect_state(state, {FORM + ref for ref in PURGE[:n]})
    if name in ('Chamber', 'Mandate'):
        from verify_dark_purification_orders import inspect_state
        return inspect_state(state, name == 'Mandate')
    if name in ('EastGate', 'Farragut'):
        from verify_dark_retirement import inspect_state
        if name == 'Farragut':
            require(state['player']['cell'] == form(0x2FB2C), 'Outside Fort Farragut')
        return inspect_state(state, 100, orders=True)
    if name in ('Promotion', 'Orders'):
        from verify_dark_retirement import inspect_state
        return inspect_state(state, 100, orders=name == 'Orders')
    if name in ('Swim', 'Felled', 'Signet', 'Desk'):
        from verify_dark_retirement import inspect_state
        return inspect_state(state, dict(Swim=10, Felled=20, Signet=30, Desk=40)[name])
    if name == 'Pond':
        equipped = {s['base'] for s in state['player']['inventory'] if s['equipped_slots']}
        require({form(0x34897), form(0x3266D)} <= equipped, 'Missing Shadowhunt or Rose of Sithis')
        from verify_dark_whodunit import inspect_state
        return inspect_state(state, 5, 100, handoff=True)
    if name in ('AtSanctuary', 'Blessing', 'Rose'):
        from verify_dark_whodunit import inspect_state
        return inspect_state(state, 5, 30 if name == 'AtSanctuary' else 100, handoff=name == 'Rose')
    if name in ('PrimoAlone', 'Primo', 'NelsAlone', 'Released'):
        from verify_dark_whodunit import inspect_state
        dead = dict(PrimoAlone=3, Primo=4, NelsAlone=4, Released=5)[name]
        return inspect_state(state, dead, 30 if dead == 5 else 20, alone=name.endswith('Alone'))
    if name in ('NevilleAlone', 'Neville'):
        from verify_dark_whodunit import inspect_state
        return inspect_state(state, 3 if name == 'Neville' else 2, 20, alone=name == 'NevilleAlone')
    if name in ('Night', 'DovesiAlone', 'Dovesi'):
        from verify_dark_whodunit import inspect_state
        return inspect_state(state, 2 if name == 'Dovesi' else 1, 20, alone=name == 'DovesiAlone')
    if name in ('Alliance', 'Matilde'):
        from verify_dark_whodunit import inspect_state
        return inspect_state(state, int(name == 'Matilde'), 20, alone=name == 'Alliance')
    if name == 'Guest':
        from verify_dark_whodunit import inspect_state
        equipped = {s['base'] for s in state['player']['inventory'] if s['equipped_slots']}
        require(set(map(form, (0x2C0FA, 0x27318, 0x28733))) <= equipped, 'Missing party clothes')
        require(state['player']['cell'] == form(0x27D53), 'Outside Summitmist Manor')
        return inspect_state(state, 0, 20)
    if name == 'Doorman':
        contract = next(q for q in state['quests'] if q['quest'] == form(0x253BF))
        require(contract['running'] and contract['stage'] == 15 and contract['completed_stages'] == [10,15]
                and count(state['player'], 0x837D1) == 1, 'Missing Summitmist key or briefing')
        return
    if name in ('Regular', 'Whodunit'):
        from verify_dark_medicine import inspect_state
        return inspect_state(state, 100, next_contract=name == 'Whodunit')
    if name == 'Abbey':
        from verify_dark_medicine import inspect_state
        return inspect_state(state, 40, escaped=True)
    if name == 'Roderick':
        from verify_dark_medicine import inspect_state
        return inspect_state(state, 40)
    if name in ('Grate', 'Ward') and next(q for q in state['quests'] if q['quest'] == form(0x253BD))['stage'] == 35:
        from verify_dark_medicine import inspect_state
        return inspect_state(state, 35)
    if name in ('Voices', 'Grate', 'Ward'):
        from verify_dark_medicine_unseen import inspect_state
        return inspect_state(state, 15, inside=True)
    if name in ('Inside', 'Passage'):
        from verify_dark_medicine import inspect_state
        return inspect_state(state, 15)
    if name in ('Hint', 'Invisibility', 'Anvil', 'Sutch'):
        quest = next(q for q in state['quests'] if q['quest'] == form(0x253BD))
        require(quest['completed_stages'] == [10,12] and count(state['player'], 0x30FD6) == 1, 'Missing clue or poison')
        if name != 'Hint':
            require(count(state['player'], 0x9847D) == 1, 'Missing invisibility potion')
        return
    wanderer = dict(Hotel=10, Augusta=18, Atraena=19, Hideout=19, Private=19, Unseen=40, Shadowhunt=100, Medicine=100)
    if name in wanderer:
        from verify_dark_wanderer import inspect_state
        return inspect_state(state, wanderer[name], private=name == "Private", next_contract=name == "Medicine", direct=True)
    motierre_stages = dict(Staged=30, Flight=40, Following=50, Safe=60, Payment=100, Keeper=100, Wanderer=100)
    if name in motierre_stages:
        from verify_dark_assassinated import verify_state as motierre
        return motierre(state, motierre_stages[name], name == 'Wanderer', declined=name == 'Keeper')
    if name == 'Chorrol':
        require(count(state['player'], 0x28277) == count(state['player'], 0x28276) == 1, 'Missing supplies')
        return
    if name in ('Dreth', 'Scales', 'Motierre'):
        from verify_dark_execution import verify_state as execution
        return execution(state, name != 'Dreth', name != 'Dreth', name == 'Motierre')
    if name in ('Tunnels', 'LastSewer', 'Dungeon', 'Cells'):
        quest = next(q for q in state['quests'] if q['quest'] == form(0x239E1))
        require(quest['completed_stages'] == [10, 20] and quest['running'], 'Wrong prison entry')
        return
    if name in ('Accident', 'Sufferthorn', 'SewerKey'):
        from verify_dark_accidents import verify_state as verify_accident
        return verify_accident(state, name != 'Accident', name == 'SewerKey')
    if name in ('Baenlin', 'Cellar'):
        stages = {q['quest']: q['stage'] for q in state['quests']}
        require(stages[form(0x232D0)] == 100 and stages[form(0x232D1)] == 10, 'Missing Baenlin contract')
        return
    if name == 'Stowaway':
        quest = next(q for q in state['quests'] if q['quest'] == form(0x232CF))
        require(quest['stage'] == 25 and quest['running'], 'Did not board via the crate')
        return
    if name in ('Escape', 'Band'):
        from verify_dark_watery_grave import verify_state as verify_pirates
        return verify_pirates(state, name == 'Band')
    if name == 'Contract':
        return verify_state(state, True)
    stages = dict(Bruma=10, Road=10, Inn=10, Rufio=20, Password=30,
                  AbandonedHouse=30, BlackDoor=40, Welcomed=100)
    quest = next(q for q in state['quests'] if q['quest'] == form(0x224EB))
    expected = stages[name]
    require(quest['stage'] == expected and quest['running'] == (expected < 100),
            'Wrong Knife stage at ' + name)
    require(count(state['player'], 0x22BA8) == 1, 'Lost the blade')
    if expected >= 20:
        victim = next(a for a in state['native_actor_life'] if a['actor'] == form(0x25001))
        require(victim['phase'] == 1 and victim['killer'] == state['player']['reference'], 'Wrong Rufio kill')
    if expected >= 30:
        require(form(0x22BA9) in state['spoken_dialogue_infos'], 'Missing password dialogue')
    if name == 'Welcomed':
        verify_state(state, False)


def checkpoint_key(names, stem):
    # Keep both historical Keeper.omwsave files resumable. Only the lighthouse
    # chapter starts with Keeper. The earlier one follows Payment.
    return 'Ulfgar' if names[0] == stem == 'Keeper' else stem


def verify_run(out, seed, names):
    """Only accept saves newly earned in this process, in order."""
    from verify_noon_inscription import require, form, count
    from verify_dark_recruitment import verify as recruited
    for path, state, saving in verified_states(out, seed, names):
        if names[0] in ('Keeper', 'Basement', 'Diary', 'Speaker', 'Ritual'):
            from verify_dark_following_a_lead import inspect_state
            if not saving:
                reward = inspect_state(state, {'Keeper': 20, 'Basement': 25, 'Diary': 26, 'Speaker': 30, 'Ritual': 40}[names[0]])
            else:
                gold, infamy = reward
                require(check_progress(state, checkpoint_key(names, path.stem)) == (gold, infamy + int(path.stem == 'Ritual')),
                        'Unexpected investigation reward')
        if names[0] == 'Delivered' and saving:
            if path.stem == 'Delivered':
                possessions = check_progress(state, 'Delivered')
            else:
                require(check_progress(state, 'Testimony') == possessions, 'Courier possessions changed')
        if names[0] == 'Lead':
            if not saving:
                gold, infamy, bounty = check_progress(state, 'Lady')
            else:
                require(check_progress(state, 'Lead') == (gold, infamy + 1, bounty), 'Unexpected ambush outcome')
        if names[0] in ('Waterline', 'OpenGate'):
            if not saving:
                gold, infamy = check_progress(state, 'Havilstein' if names[0] == 'Waterline' else 'Waterline')
            else:
                reward = path.stem in ('Kiss', 'Dry')
                require(check_progress(state, path.stem) == (gold + 500 * reward, infamy + int(reward)),
                        'Unexpected Nornal reward')
        if names[0] == 'Havilstein':
            if not saving:
                check_progress(state, 'Gnoll')
                from verify_dark_coldest_sleep import inspect_state
                gold, infamy = inspect_state(state, 0)
            else:
                require(check_progress(state, 'Havilstein') == (gold, infamy), 'Unexpected reward on the summit')
        if names[0] == 'Stump':
            if not saving:
                gold, infamy = check_progress(state, 'Alval')
            else:
                reward = path.stem == 'Cold'
                require(check_progress(state, path.stem) == (gold + 500 * reward, infamy + int(reward)),
                        'Unexpected Market District reward')
        if names[0] in ('Shaleez', 'BlankenmarchReturn', 'Fisherman', 'Redman', 'Coffin'):
            if not saving:
                gold, infamy = check_progress(state, 'Mine' if names[0] == 'Shaleez' else 'Shaleez')
            else:
                reward = path.stem == 'Honor'
                require(check_progress(state, path.stem) == (gold + 500 * reward, infamy + int(reward)),
                        'Unexpected Fort Redman reward')
        if names[0] in ('Waterfront', 'Bridge'):
            if not saving:
                gold, infamy = check_progress(state, 'Duel')
            else:
                reward = path.stem == 'Justice'
                require(check_progress(state, path.stem) == (gold + 500 * reward, infamy + int(reward)),
                        'Unexpected Old Bridge reward')
        if names[0] == 'Training':
            if not saving:
                totals = check_progress(state, 'Vows')
            else:
                require(check_progress(state, path.stem) == totals, 'Unexpected reward in Bruma')
        if names[0] == 'Well':
            if not saving:
                gold, infamy = check_progress(state, 'Caelia')
            elif path.stem == 'Well':
                require(check_progress(state, 'Well') == (gold, infamy), 'Unexpected reward before the well')
            else:
                require(check_progress(state, 'Vows') == (gold + 500, infamy + 1), 'Unexpected well reward')
        if names[0] == 'GiftList':
            if not saving:
                initial_gold = count(state['player'], 15)
            else:
                require(count(state['player'], 15) == initial_gold + 100, 'Missing gift money')
        if names[0] == 'Oak':
            from verify_dark_chorrol_drop import inspect_state
            if not saving:
                check_progress(state, 'Sands')
                initial_gold = count(state['player'], 15)
                stolen = bool(count(state['player'], 0x2FB3F))
            elif path.stem == 'Oak':
                raw, modifier = inspect_state(state, False, initial_gold, stolen)
            else:
                require(inspect_state(state, True, initial_gold, stolen) == (raw, modifier + 1),
                        'Wrong Great Oak infamy increase')
        if names[0] == 'Silencer':
            if not saving:
                infamy = check_progress(state, 'Purified0250fc')
            else:
                require(check_progress(state, 'Silencer') == infamy + 1, 'Missing Purification infamy')
        if names[0].startswith('Purified'):
            if not saving:
                from verify_dark_purification import inspect_state
                n = PURGE.index(names[0].removeprefix('Purified'))
                infamy = inspect_state(state, {FORM + ref for ref in PURGE[:n]})
            else:
                require(check_progress(state, path.stem) == infamy, 'Infamy changed before reporting')
        if names[0] == 'Promotion':
            if not saving:
                gold, infamy = check_progress(state, 'Desk')
            else:
                require(check_progress(state, path.stem) == (gold + 550, infamy + 1), 'Wrong retirement payment')
        if names[0] == 'AtSanctuary' and saving:
            if path.stem == 'AtSanctuary':
                gold, infamy, skills = check_progress(state, path.stem)
                reward = (gold + 50, infamy + 1, tuple(skill + 2 for skill in skills))
            else:
                require(check_progress(state, path.stem) == reward, 'Wrong Summitmist payment or blessing')
        if names[0] == 'Regular':
            if not saving:
                gold, infamy = check_progress(state, 'Abbey')
            else:
                require(check_progress(state, path.stem) == (gold + 50, infamy + 1), 'Wrong Bad Medicine payment')
        if names[0] == 'Shadowhunt':
            if not saving:
                gold, infamy = check_progress(state, 'Unseen')
            else:
                require(check_progress(state, path.stem) == (gold + 50, infamy + 1), 'Wrong Shadowhunt payment')
        if names[0] == 'Payment':
            if not saving:
                infamy = check_progress(state, 'Safe')
            else:
                require(check_progress(state, path.stem) == infamy + 1, 'Missing Motierre infamy')
        if names[0] == 'Scales':
            if not saving:
                gold, infamy, stats = check_progress(state, 'Dreth')
                reward = (gold + 50, infamy + 1, [v+d for v,d in zip(stats, (2,2,2,-2))])
            else:
                require(check_progress(state, path.stem) == reward, 'Incorrect Scales modifiers or reward')
        if names[0] == 'Sufferthorn':
            if not saving:
                starting_gold = count(state['player'], 0xF)
            else:
                require(count(state['player'], 0xF) == starting_gold + 50, 'Wrong accident reward')
        if not saving and names[0] == 'Observed':
            recruited(state, False)
        elif path.stem == 'Observed':
            recruited(state, True)
        elif path.stem == 'Knife':
            knife = next(q for q in state['quests'] if q['quest'] == form(0x224EB))
            require(knife['running'] and knife['stage'] == 10 and count(state['player'], 0x22BA8) == 1,
                    'Missing contract or Blade of Woe')
        elif saving and names[0] != 'Oak':
            check_progress(state, checkpoint_key(names, path.stem))
        print('Verified', path.name, flush=True)
        del state
    return path


def path(g, label, *, reverse=False):
    points = json.loads((DRIVER / 'paths.json').read_text())[label]
    for point in reversed(points) if reverse else points:
        pos = g.mark()
        hit = re.compile(r'melee hit committed: actor=content:oblivion.esm:(\w+).*victim=dynamic:player')
        try:
            if label == 'climb' and point == [-2377, 853, 6732]:
                # A rat can obstruct the stairs without attacking. Don't
                # follow it below the landing if it stayed in the channel.
                marker = g.move('blocker 06bc14 165')
                if g.wait(marker, r'Course blocked (true|false)')[1] == 'true':
                    g.key('f')
                    time.sleep(1)
                    g.kill('06bc14', 22, reach=125)
                    g.key('f')
                pos = g.mark()
                g.walk([point])
            elif label == 'hollow' and point == [131520, 99782, 10854]:
                # Clear the rock shelf before the trunk pins us against it.
                g.move('vault ' + ' '.join(map(str, point)), 25)
            elif label in ('sewers', 'pit', 'study', 'journal', 'inner', 'rat-run'):
                g.move('step ' + ' '.join(map(str, point)), interrupt=hit)
            else:
                g.walk([point])
        except TimeoutError:
            if not hit.search(g.since(pos)):
                raise
        # Let a pursuer catch up in the open lobby, away from the counter.
        if label == 'hotel' and point == [904, 1201, 172]:
            time.sleep(8)
        # Give pursuing creatures time to catch up on the wide ledge.
        # Turning to fight on the narrow crossing can knock Bendu into the channel.
        if label == 'climb' and point in ([-2080, 838, 6542], [-2020, 681, 6542], [-2045, 899, 6542]):
            # Separate the pursuers before the final climb.
            time.sleep(10)
        if label == 'sewers' and point == [897, 1963, 6876]:
            time.sleep(6)
        attack = hit.search(g.since(pos))
        if attack:
            if label == 'middle':
                # Draw the crew through the narrow doorway before closing to dagger range.
                g.move('stand')
                g.walk([(147, -39, -52), (140, -215, -52)])
                time.sleep(1)
            if label in ('sewers', 'pit', 'study', 'journal', 'inner', 'rat-run'):
                pos = g.move('stance')
                if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
                    g.key('f')
                    time.sleep(.6)
            else:
                g.key('f')
            if label == 'sewers' and attack[1] in ('06bc08', '06bc09'):
                g.kill(attack[1], 55, reach=132)
            else:
                g.kill(attack[1], 18 if attack[1] in ('054044', '054045', '054046') else 55)
            g.key('f')
            g.walk([point])


def door(g, ref, cell):
    pos = g.move('use ' + ref)
    g.wait(pos, 'result=teleport ref=' + FORM + ref)
    g.wait(pos, 'Course player ' + cell, 90)


def inn(g):
    from oblivion_campaign_map import travel
    g.wait(0, 'Course player BrumaMagesGuildBasement', 180)
    path(g, 'basement')
    door(g, '04d4a3', 'BrumaMagesGuild ')
    path(g, 'guild')
    door(g, '0054a0', 'BrumaExterior')
    g.save('Bruma')
    travel(g, 'Bay Roan Stables')
    g.save('Road')
    path(g, 'green-road')
    door(g, '031370', 'InnIllOmen ')
    path(g, 'inn-trapdoor')
    door(g, '04bc2b', 'InnIllOmenBasement')
    g.save('Inn')


def rufio(g):
    g.wait(0, 'Course player InnIllOmenBasement', 180)
    path(g, 'inn-hall')
    pos = g.move('use 04bc51')
    g.wait(pos, 'result=animated ref=' + FORM + '04bc51')
    time.sleep(1.6)
    path(g, 'rufio')
    g.move('sneak')
    g.key('f')
    time.sleep(.9)
    pos = g.mark()
    g.kill('025001', 43)
    g.wait(pos, 'setstage quest=' + FORM + '0224eb stage=20')
    g.move('stand')
    g.key('f')
    time.sleep(1)
    g.save('Rufio')
    path(g, 'bed')
    g.bed('18d26b', '022504')
    pos = g.mark()
    g.key('1')
    g.dialogue(pos, '022ba9')
    g.shot('password')
    g.click(988, 655)
    g.save('Password')


def pick(g):
    for x, delay in [(606, .46), (679, .55)]:
        g.x('mousemove', x, 347, 'click', 1, 'sleep', delay, 'click', 1)
        time.sleep(.5)


def pursuers_on_load(g):
    load = next(e for e in map(json.loads, (g.out / 'events.jsonl').read_text().splitlines())
                if e['event'] == 'load-complete')
    engagements = json.loads((g.out / load['live']).read_text())['native_combat_engagements']
    return {a['first'] for a in engagements if a['second'].startswith('dynamic:player')}


def sanctuary(g):
    from oblivion_campaign_map import travel
    g.wait(0, 'Course player InnIllOmenBasement', 180)
    path(g, 'inn-exit')
    door(g, '04bc32', 'InnIllOmen ')
    path(g, 'inn-lobby')
    door(g, '024fe0', 'InnOfIllOmenExterior')
    # A Green Road bandit may still be pursuing when we leave the inn.
    pursuers = pursuers_on_load(g)
    for ref in ('0a70e1', '0a70e2'):
        if FORM + ref in pursuers:
            g.move('approach ' + ref, 150)
            g.key('f')
            time.sleep(1)
            g.kill(ref, 55)
            time.sleep(1.5)
            sheathe(g)
    travel(g, 'Cheydinhal - East Gate')
    path(g, 'abandoned-house')
    g.save('AbandonedHouse')
    pos = g.move('use 00552e')
    g.wait(pos, 'result=lockpick_prompt ref=' + FORM + '00552e')
    time.sleep(.7)
    pick(g)
    g.wait(pos, 'result=teleport ref=' + FORM + '00552e', 10)
    g.wait(pos, 'Course player CheydinhalAbandonedHouse ')
    path(g, 'cellar')
    door(g, '003894', 'CheydinhalAbandonedHouseBasement')
    path(g, 'black-door')
    pos = g.move('use 0362ce')
    g.wait(pos, 'messagebox text=.*color of night')
    time.sleep(.6)
    g.shot('riddle')
    g.click(642, 401)
    g.wait(pos, 'Course player CheydinhalSanctuary', 60)
    g.save('BlackDoor')
    for point in json.loads((DRIVER / 'paths.json').read_text())['ocheeva']:
        if 'Native dialogue menu' in g.since(pos):
            break
        try:
            g.walk([point])
        except TimeoutError:
            if 'Native dialogue menu' not in g.since(pos):
                raise
    g.dialogue(pos, '0224f5')
    g.shot('ocheeva')
    g.click(988, 655)
    g.save('Welcomed')


def family(g):
    g.wait(0, 'Course player CheydinhalSanctuary', 180)
    time.sleep(5)
    g.key('Tab')
    time.sleep(.6)
    g.click(257, 434)
    g.x('mousemove', 239, 520)
    time.sleep(.7)
    from oblivion_campaign_map import Text, screen
    reader = Text()
    try:
        label = reader.read(screen().crop((205, 556, 395, 574)))
        if label != 'Rusty Iron War Axe':
            raise RuntimeError(f'Unexpected spare weapon {label}')
    finally:
        reader.delete(reader.api)
    g.shot('spare-axe')
    pos = g.mark()
    g.click(239, 520)
    g.click(675, 485)
    g.wait(pos, 'inventory weapon dropped: base=' + FORM + '090613', 5)
    time.sleep(1)
    for attempt in range(3):
        pos = g.mark()
        g.key("Escape")
        try:
            g.wait(pos, 'Course player ', 3)
            break
        except TimeoutError:
            if attempt == 2:
                raise
    g.walk([(1790,1440,6385), (2129,1309,6389), (2409,1112,6385), (2789,955,6385)])
    path(g, 'vicente-stairs')
    pos = g.move('use 01846b')
    g.wait(pos, 'result=animated ref=' + FORM + '01846b')
    time.sleep(2)
    path(g, 'quarters')
    pos = g.move('use 0250fe')
    g.dialogue(pos, '022500')
    pos = g.mark()
    g.click(939,410)
    g.dialogue(pos,'023e45')
    g.shot('first-contract')
    pos = g.mark()
    g.key("2")
    g.dialogue(pos,'023e4b')
    g.click(988,655)
    g.save('Contract')


def boarding(g):
    from oblivion_campaign_map import travel
    g.wait(0, 'Course player CheydinhalSanctuary ', 180)
    path(g, 'quarters-exit')
    door(g, '02504f', 'CheydinhalAbandonedHouseBasement')
    path(g, 'cellar-exit')
    door(g, '0362d4', 'CheydinhalAbandonedHouse ')
    path(g, 'house-exit')
    door(g, '030444', 'CheydinhalExterior')
    travel(g, 'Imperial City Waterfront')
    path(g, 'waterfront')
    pos = g.mark()
    try:
        g.move('step 16095 48867 315', 5)
    except TimeoutError:
        if 'hide in this crate' not in g.since(pos):
            raise
    g.wait(pos, 'messagebox text=.*hide in this crate')
    g.shot('crate')
    g.click(526, 397)
    g.wait(pos, 'Course player ICWaterfrontMarieElenaLowerDeck', 60)
    g.move('idle')
    g.save('Stowaway')


def captain(g):
    g.wait(0, 'Course player ICWaterfrontMarieElenaLowerDeck', 180)
    path(g, 'lower')
    door(g, '03eda5', 'ICWaterfrontMarieElenaMidDeck')
    g.move('sneak')
    path(g, 'middle')
    door(g, '03ede1', 'ICWaterfrontMarieElenaCaptainsCabin')
    g.move('sneak')
    g.walk([(-509,48,-157), (-285,14,-161), (-48,-20,-112), (-56,-116,-112), (80,-149,-112)])
    g.move('focus 049356 62 125')
    g.shot('captain')
    pos = g.mark()
    g.kill('049356', 55)
    g.wait(pos, 'setstage quest=' + FORM + '0232cf stage=30')
    g.move('stand')
    g.key('f')
    g.walk([(-56,-116,-112), (-48,-20,-112), (-285,14,-161), (-537,29,-159), (-610,20,-160)])
    door(g, '03ed58', 'ICWaterfront')
    g.save('Escape')


def return_to_sanctuary(g, *, meeting_hour=None):
    from oblivion_campaign_map import travel
    travel(g, 'Cheydinhal - East Gate')
    if meeting_hour is not None:
        wait_until(g, meeting_hour)
    path(g, 'abandoned-house')
    door(g, '00552e', 'CheydinhalAbandonedHouse ')
    path(g, 'cellar')
    door(g, '003894', 'CheydinhalAbandonedHouseBasement')
    path(g, 'black-door')
    door(g, '0362ce', 'CheydinhalSanctuary ')
    path(g, 'ocheeva')


def descend_quarters(g):
    g.walk([(2420,520,6385), (2410,295,6330), (2420,70,6257),
            (2190,-85,6257), (2010,-155,6257), (1760,-182,6257),
            (1570,-370,6257), (1400,-620,6257)])


def return_to_vicente(g):
    return_to_sanctuary(g, meeting_hour=16)
    # Arrive for Vicente's afternoon meeting instead of following him on the stairs.
    meeting = 'actor=' + FORM + '0250fe package=' + FORM + '0588f7'
    g.wait(0, meeting + ' .*reason=destination-reached', 60)
    pos = g.move('locate 0250fe')
    cell = g.wait(pos, r'Course location (\w+)')[1]
    if cell == 'CheydinhalSanctuaryTrainingRoom':
        path(g, 'training')
        door(g, '04cf55', cell)
    elif cell == 'CheydinhalSanctuaryQuarters':
        pos = g.move('talk 01846c', 35)
        g.wait(pos, 'Course player ' + cell, 60)
        # Clear the inside corner at the foot of the stairs before tracking Vicente.
        descend_quarters(g)
    elif cell != 'CheydinhalSanctuary':
        raise RuntimeError(f'Unexpected meeting location {cell}')


def report(g):
    g.wait(0, 'Course player ICWaterfront', 180)
    # The dock pirate may spot us on deck and block travel from the ship.
    time.sleep(6)
    if ("combat melee weapon equipped: actor=" + FORM + "048966 " in g.since(0)
            or FORM + '048966' in pursuers_on_load(g)):
        g.move("approach 048966", 50)
    # Defend only against pirates who actually hit Bendu on the waterfront.
    for attempt in range(4):
        pos = g.mark() if attempt else 0
        time.sleep(5)
        attack = re.search(r'melee hit committed: actor=content:oblivion.esm:(048966|049193|0493b[78]) .*victim=dynamic:player',
                           g.since(pos))
        if not attack:
            break
        stance = g.move('stance')
        if g.wait(stance, r'Course drawn (true|false)')[1] == 'false':
            g.key('f')
            time.sleep(1)
        g.kill(attack[1], 55)
        time.sleep(2)
        sheathe(g)
    return_to_vicente(g)
    pos = g.move('talk 0250fe', 35)
    g.dialogue(pos, '019132')
    g.shot('black-band')
    g.click(988, 655)
    g.save('Band')


def accident_offer(g):
    cell = g.wait(0, r'Course player (CheydinhalSanctuary\w*) ', 180)[1]
    time.sleep(4)
    pos = g.move('talk 0250fe')
    g.dialogue(pos, '023e2f')
    g.shot('vicente')
    pos = g.mark()
    g.click(939,410)
    g.dialogue(pos,'023e47')
    pos = g.mark()
    g.key('2')
    g.dialogue(pos,'023e48')
    g.shot('accident')
    g.click(988,655)
    g.save('Baenlin')


def cellar(g):
    from oblivion_campaign_map import travel
    leave_sanctuary(g)
    travel(g, 'Bruma East Gate')
    path(g, 'baenlin')
    g.save('Cellar')


def accident(g):
    g.wait(0, 'Course player BrumaExterior', 180)
    load = next(e for e in map(json.loads, (g.out / 'events.jsonl').read_text().splitlines())
                if e['event'] == 'load-complete')
    hour = json.loads((g.out / load['live']).read_text())['clock']['hour']
    hours = (20 - int(hour)) % 24
    if hours:
        g.rest(hours)
    g.walk([(27912,148648,25730)])
    g.move('sneak')
    pos = g.move('use 01b92d')
    g.wait(pos, 'result=lockpick_prompt ref=' + FORM + '01b92d')
    time.sleep(.7)
    pick(g)
    g.wait(pos, 'Course player BrumaBaenlinsBasement', 30)
    path(g, 'basement-house')
    pos = g.move('use 01b8a2')
    g.wait(pos, 'result=lockpick_prompt ref=' + FORM + '01b8a2')
    time.sleep(.7)
    g.x('mousemove', 641, 349, 'click', 1, 'sleep', '.46', 'click', 1)
    g.wait(pos, 'Course player BrumaBaenlinsHouse', 30)
    path(g, 'loft')
    hatch = g.move('use 0174b1')
    g.wait(hatch, 'result=animated ref=' + FORM + '0174b1')
    time.sleep(2)
    path(g, 'fastenings')
    g.wait(pos, 'Native NPC furniture: actor=' + FORM + '02d6dd ref=' + FORM + '02d0a1 phase=3')
    pos = g.move('use 02d6da')
    g.wait(pos, 'messagebox text=.*fastenings')
    time.sleep(.7)
    g.shot('fastenings')
    g.click(634, 390)
    g.wait(pos, 'setstage quest=' + FORM + '0232d1 stage=20')
    time.sleep(3)
    path(g, 'slip-away')
    door(g, '03040e', 'BrumaExterior')
    g.move('stand')
    g.save('Accident')


def sufferthorn(g):
    g.wait(0, 'Course player BrumaExterior', 180)
    time.sleep(5)
    return_to_vicente(g)
    pos = g.move('talk 0250fe', 35)
    g.dialogue(pos, '023f7c')
    g.shot('sufferthorn')
    g.click(988, 655)
    g.save('Sufferthorn')
    pos = g.move('talk 0250fe')
    g.dialogue(pos, '023e50')
    g.shot('sewer-key')
    pos = g.mark()
    g.key('2')
    g.dialogue(pos, '023e54')
    g.click(988, 655)
    g.save('SewerKey')


def exit_room(g, ref):
    if ref == '04bbfd':
        # Vicente sometimes meets us by the upper door instead of downstairs.
        pos = g.mark()
        location = g.wait(pos, r'Course player CheydinhalSanctuaryQuarters \(([-.0-9]+), ([-.0-9]+), ([-.0-9]+)\)')
        x, y, z = map(float, location.groups())
        if not (x > 2300 and y > 400 and z > 6360):
            if y < -950:
                g.move("step 1660 -833 6257", 35)
            if y < -300:
                g.walk([(1634,-369,6257), (1702,-215,6257)])
            g.walk([(2035,-122,6257), (2370,-60,6257), (2587,115,6257),
                    (2561,275,6270), (2492,422,6377), (2480,575,6385)])
    pos = g.move('talk ' + ref, 45)
    g.wait(pos, 'Course player CheydinhalSanctuary ', 60)


def leave_sanctuary(g):
    start = g.wait(0, r'Course player (CheydinhalSanctuary\w*) \(([-.0-9]+), ([-.0-9]+),', 180)
    cell = start[1]
    if cell != 'CheydinhalSanctuary':
        ref = {'CheydinhalSanctuaryTrainingRoom':'04cf80', 'CheydinhalSanctuaryQuarters':'04bbfd'}[cell]
        exit_room(g, ref)
        path(g, 'foyer' if ref == '04bbfd' else 'training-exit')
        door(g, '02504f', 'CheydinhalAbandonedHouseBasement')
    elif 2000 <= float(start[2]) <= 2750 and float(start[3]) >= 1900:
        # From the training room landing, the straight line hits the wall.
        path(g, 'training-exit')
        door(g, '02504f', 'CheydinhalAbandonedHouseBasement')
    else:
        pos = g.move('talk 02504f', 55)
        g.wait(pos, 'Course player CheydinhalAbandonedHouseBasement', 60)
    path(g, 'cellar-exit')
    door(g, '0362d4', 'CheydinhalAbandonedHouse ')
    path(g, 'house-exit')
    door(g, '030444', 'CheydinhalExterior')


def walk_chorrol(g, route):
    start = g.mark()
    greeting = re.compile(f'Native dialogue menu: actor={FORM}0280fa info={FORM}02809c ')
    for point in json.loads((DRIVER / 'paths.json').read_text())[route]:
        command = 'step ' + ' '.join(map(str, point))
        try:
            pos = g.move(command, interrupt=greeting)
        except TimeoutError:
            # The greeting may have opened between two movement commands.
            if not greeting.search(g.since(start)):
                raise
            pos = start
        if greeting.search(g.since(pos)):
            g.dialogue(pos, '02809c')
            g.key('2')
            g.dialogue(pos, '02869c')
            g.shot('dar-ma')
            g.click(988, 655)
            time.sleep(1)
            start = g.mark()
            g.move(command)


def chorrol(g):
    from oblivion_campaign_map import travel
    leave_sanctuary(g)
    travel(g, 'Chorrol South Gate')
    walk_chorrol(g, 'chorrol')
    g.shot('house')
    g.save('Chorrol')


def prison_sewer(g):
    from oblivion_campaign_map import travel
    leave_sanctuary(g)
    travel(g, 'Imperial Prison Sewer')
    g.walk([(47079,82968,335)])
    g.shot('sewer')
    door(g, '04f61f', 'Dark04Sewers03')
    time.sleep(2)
    # The first sewer encounter can cost ten Strength (50 carry weight).
    # The claymore, mace and bow together free 51 without removing the axe.
    discard_spare(g, 'Steel Claymore', '0229b8', weapon=True)
    discard_spare(g, 'Iron Mace', '000d82', weapon=True)
    discard_spare(g, 'Steel Bow', '0229b7', weapon=True)
    path(g, 'drain')
    door(g, '06ba77', 'Dark04Sewers02')
    g.save('Tunnels')


def swing(g, ref):
    pos = g.move('use ' + ref)
    g.wait(pos, 'result=animated ref=' + FORM + ref)
    time.sleep(2)


def sewers(g):
    g.wait(0, 'Course player Dark04Sewers02', 180)
    time.sleep(4)
    # Older Tunnels checkpoints still carry the spare weapon.
    from verify_noon_inscription import count
    load = next(e for e in map(json.loads, (g.out / 'events.jsonl').read_text().splitlines())
                if e['event'] == 'load-complete')
    if count(json.loads((g.out / load['live']).read_text())['player'], 0x229B8):
        discard_spare(g, 'Steel Claymore', '0229b8', weapon=True)
    path(g, 'sewers')
    pos = g.move('use 06bbc5')
    g.wait(pos, 'result=lockpick_prompt ref=' + FORM + '06bbc5')
    time.sleep(.7)
    g.shot('gate')
    for x, delay in [(566, .46), (641, .55), (716, .46)]:
        g.x('mousemove', x, 347, 'click', 1, 'sleep', delay, 'click', 1)
        time.sleep(.5)
    g.wait(pos, 'result=animated ref=' + FORM + '06bbc5', 10)
    time.sleep(2)
    path(g, 'gate')
    door(g, '06ba7b', 'Dark04Sewers01')
    g.save('LastSewer')


def loaded_player(g):
    load = next(e for e in map(json.loads, (g.out / 'events.jsonl').read_text().splitlines())
                if e['event'] == 'load-complete')
    return json.loads((g.out / load['live']).read_text())['player']


def shed_sewer_armor(g):
    player = loaded_player(g)
    values = player['actor_values']
    # The creatures on the stairs can stack a 15-point Strength penalty.
    strength = values['strength.base'] + values.get('strength.modifier', 0)
    excess = values['encumbrance'] - 5 * (strength - 15)
    for name, base, weight in [('Rusty Iron Greaves', '0661c3', 18), ('Iron Boots', '01c6cf', 9)]:
        if excess <= 0:
            break
        if any(i['base'] == FORM + base and i['count'] and not i['equipped_slots'] for i in player['inventory']):
            discard_spare(g, name, base)
            excess -= weight


def crossing(g):
    g.wait(0, 'Course player Dark04Sewers01', 180)
    g.move('idle', 60)
    time.sleep(2)
    shed_sewer_armor(g)
    path(g, 'catchment')
    swing(g, '06ba0a')
    path(g, 'climb')
    door(g, '09419a', 'Dark04Dungeon03')
    g.save('Dungeon')


def guarded(g, label):
    """Keep moving past guards without retaliating, even when struck."""
    path = json.loads((DRIVER / 'paths.json').read_text())[label]
    if label == 'dreth':
        # His greeting starts within 300 units and can pause the last step.
        g.walk(path[:-1])
        greeting = re.compile(f'Native dialogue menu: actor={FORM}02df7b info={FORM}025273 ')
        g.move('step ' + ' '.join(map(str, path[-1])), interrupt=greeting)
        return
    if label == 'passage':
        g.walk(path[:22])
        try:
            g.move('step 2821 7067 -1184', 5)
        except TimeoutError:
            g.move('idle')
            g.walk([(2765,7450,-1184), (2600,7540,-1184), (2750,7580,-1184),
                    (2860,7470,-1184), (2860,7210,-1184), (2850,7010,-1184)])
        g.walk(path[23:])
        return
    if label != 'exit':
        g.walk(path)
        return
    # If a guard pins us against the east wall, draw him back up the
    # landing and slip past on the other side without attacking.
    g.walk(path[:8])
    try:
        g.walk(path[8:10])
    except TimeoutError:
        g.move('idle')
        g.walk([(1598,4650,-864), (1474,4590,-864), (1474,4300,-864), path[9]])
    g.walk(path[10:])


def prison(g):
    g.wait(0, 'Course player Dark04Dungeon03', 180)
    guarded(g, 'dungeon')
    door(g, '0943ae', 'Dark04Dungeon02')
    guarded(g, 'passage')
    swing(g, '0943b8')
    guarded(g, 'arch')
    swing(g, '094528')
    guarded(g, 'exit')
    door(g, '094696', 'Dark04Dungeon01')
    g.shot('prison')
    g.save('Cells')


def dreth(g):
    g.wait(0, 'Course player Dark04Dungeon01', 180)
    guarded(g, 'cells')
    pos = g.mark()
    swing(g, '04c96a')
    guarded(g, 'dreth')
    g.wait(pos, 'Native dialogue menu: .*info=' + FORM + '025273', 210)
    g.dialogue(pos, '025273')
    g.shot('dreth')
    g.key('1')
    g.dialogue(pos, '025275')
    g.click(988,655)
    guarded(g, 'keys')
    for ref in ('062d09', '00c8b5'):
        g.move('use ' + ref)
    guarded(g, 'bars')
    swing(g, '04c966')
    pos = g.mark()
    g.kill('02df7b', 64)
    g.wait(pos, 'setstage quest=' + FORM + '0239e1 stage=40')
    g.key('f')
    guarded(g, 'bastion')
    door(g, '0907be', 'ICImperialLegionHQTheBastion')
    guarded(g, 'outside')
    door(g, '083916', 'ICImperialLegionHQ05')
    g.save('Dreth')


def scales(g):
    g.wait(0, 'Course player ICImperialLegionHQ05', 180)
    time.sleep(5)
    return_to_vicente(g)
    pos = g.move('talk 0250fe', 35)
    g.dialogue(pos, '0251b9')
    g.shot('scales')
    g.click(988, 655)
    time.sleep(2)
    g.save('Scales')
    pos = g.move('talk 0250fe')
    g.dialogue(pos, '0253b7')
    g.click(939,410)
    g.dialogue(pos,'023e73')
    g.shot('motierre')
    g.key('2')
    g.dialogue(pos,'0253d7')
    g.click(988,655)
    g.save('Motierre')


def equip_weapon(g, name, *, ammo=False):
    from difflib import SequenceMatcher
    from oblivion_campaign_map import Text, screen

    def matches(label):
        key = ''.join(c for c in name.lower() if c.isalpha())
        text = ''.join(c for c in label.lower() if c.isalpha())
        # The Oblivion font flattens both g descenders in the dagger label.
        if name == 'Silver Dagger' and re.fullmatch('sil[vw][eo]rda[ga]{2}[ec]r', text):
            return True
        return key in text or SequenceMatcher(None, key, text).ratio() > .85

    g.key('Tab')
    time.sleep(.7)
    g.click(268, 433)
    reader = Text()
    try:
        for x in (155, 197, 239, 281, 324, 366):
            for y in (519, 476, 562, 605):
                g.x('mousemove', x, y)
                time.sleep(.7)
                image = screen()
                # The Rose has a short tooltip. Read its title alone before
                # trying to separate it from the inventory grid and scenery.
                rose = name == 'Rose of Sithis' and matches(reader.read(image.crop((x-19, y+36, x+94, y+57))))
                if not rose and not any(matches(line) for line in reader.read(image.crop((95,343,610,700)), 6).splitlines()):
                    continue
                g.click(x, y)
                g.click(77, 535)
                g.x('mousemove', 655, 400)
                time.sleep(.7)
                title = reader.read(screen().crop((95,390,520,414)))
                if not ammo and not matches(title):
                    raise RuntimeError(f'Equipped {title} instead of {name}')
                g.key('Escape')
                return
        raise RetryableAction(f'Cannot find {name}')
    finally:
        reader.delete(reader.api)


def stage_death(g):
    g.wait(0, 'Course player ChorrolExterior', 180)
    time.sleep(4)
    pos = g.move('use 02acf5')
    g.dialogue(pos, '0253b6')
    g.key('1')
    g.dialogue(pos, '04cacf')
    g.shot('briefing')
    g.click(988,655)
    time.sleep(.8)
    equip_weapon(g, 'Languorwine Blade')
    g.wait(pos, 'inventory equip event: item=' + FORM + '028277')
    g.key('f')
    g.move('focus 0234d6 65 110')
    g.wait(pos, 'conversation-response info=' + FORM + '0282a6', 110)
    g.move('focus 0234d6 62 100')
    strike = g.mark()
    g.x('mousedown', 1, 'sleep', '.4', 'mouseup', 1, 'sleep', 1)
    if 'melee selection: actor=dynamic:player' not in g.since(strike) and '0253b9 stage=30' not in g.since(strike):
        g.key('f')
        time.sleep(1)
        g.move('focus 0234d6 62 100')
        g.x('mousedown', 1, 'sleep', '.4', 'mouseup', 1)
    g.wait(pos, 'setstage quest=' + FORM + '0253b9 stage=30', 8)
    time.sleep(1)
    g.key('f')
    g.save('Staged')
    guarded(g, 'flee')
    door(g, '02acf6', 'ChorrolExterior')
    walk_chorrol(g, 'south')
    door(g, '002d89', r' +\(')
    g.wait(pos, 'setstage quest=' + FORM + '0253b9 stage=40')
    g.save('Flight')


def antidote(g):
    g.wait(0, r'Course player  \(', 180)
    time.sleep(4)
    g.rest(24)
    equip_weapon(g, 'Silver Dagger')
    g.walk([(-64643,91838,14185)])
    door(g, '00092f', 'ChorrolExterior')
    walk_chorrol(g, 'chapel')
    door(g, '000d30', 'ChorrolChapelOfStendarr')
    guarded(g, 'crypt')
    door(g, '01de2d', 'ChorrolChapelUndercroft')
    guarded(g, 'revive')
    g.move('focus 02c0c7 36 112')
    g.shot('antidote')
    pos = g.move('use 02c0c7')
    g.wait(pos, 'setstage quest=' + FORM + '0253b9 stage=45')
    g.wait(pos, 'Native NPC furniture: actor=' + FORM + '02c0c7 phase=0')
    time.sleep(1)
    pos = g.move('use 02c0c7')
    g.dialogue(pos, '02f08d')
    g.click(988,655)
    g.save('Following')


def lighten_load(g):
    from verify_noon_inscription import count
    load = next(e for e in map(json.loads, (g.out / 'events.jsonl').read_text().splitlines())
                if e['event'] == 'load-complete')
    player = json.loads((g.out / load['live']).read_text())['player']
    values = player['actor_values']
    capacity = 5 * (values['strength.base'] + values.get('strength.modifier', 0))
    # Leave room for a five-point Strength penalty during the zombie fight.
    if capacity - values['encumbrance'] < 25:
        for item, base in [('Iron Mace', '000d82'), ('Steel War Axe', '0229bd')]:
            if count(player, int(base, 16)):
                discard_spare(g, item, base, weapon=True)


def escape_crypt(g):
    # Motierre's relatives can pin the escort at either turn. Only fight
    # a zombie that hit the player during the blocked step.
    points = json.loads((DRIVER / 'paths.json').read_text())['escape-crypt']
    hit = re.compile('melee hit committed: actor=' + FORM + r'(03660[de]) .*victim=dynamic:player')
    for x, y, z in points:
        step = f'step {x} {y} {z}'
        for _ in range(3):
            pos = g.mark()
            try:
                g.move(step)
                break
            except TimeoutError:
                g.move('idle')
                attacks = hit.findall(g.since(pos))
                if not attacks:
                    raise
                ref = attacks[-1]
                pos = g.move(f'blocker {ref} 200')
                if g.wait(pos, r'Course blocked (true|false)')[1] != 'true':
                    raise
                pos = g.move('stance')
                if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
                    g.key('f')
                    time.sleep(1)
                g.kill(ref, 62, reach=120, counter=True)
        else:
            raise TimeoutError(step)


def escort(g):
    g.wait(0, 'Course player ChorrolChapelUndercroft', 180)
    time.sleep(4)
    lighten_load(g)
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
    g.kill('03660a', 62)
    g.key('f')
    escape_crypt(g)
    door(g, '0278af', 'ChorrolChapelOfStendarr')
    sheathe(g)
    guarded(g, 'leave-chapel')
    door(g, '01c855', 'ChorrolExterior')
    walk_chorrol(g, 'mare')
    pos = g.mark()
    door(g, '0342b6', 'ChorrolTheGreyMare')
    g.walk([(248,14,-459)])
    time.sleep(2)
    if '0253b9 stage=60' not in g.since(pos):
        g.rest(10)
    g.dialogue(pos, '02ee2d')
    g.shot('safe')
    g.click(988,655)
    g.save('Safe')


def payment(g):
    g.wait(0, 'Course player ChorrolTheGreyMare', 180)
    g.walk([(249,55,-460), (103,-203,-458)])
    door(g, '01c648', 'ChorrolExterior')
    return_to_vicente(g)
    pos = g.move('talk 0250fe', 35)
    g.dialogue(pos, '02d393')
    g.shot('eliminator')
    g.click(988,655)
    g.save('Payment')
    pos = g.move('talk 0250fe')
    g.dialogue(pos, '0008af')
    g.key('1')
    g.dialogue(pos, '0008f0')
    g.click(988,655)
    g.save('Keeper')


def approach_ocheeva(g, here, *, well=False):
    from_foyer = here == 'CheydinhalSanctuary'
    if here == 'CheydinhalSanctuaryQuarters':
        exit_room(g, '04bbfd')
        here = 'CheydinhalSanctuary'
    pos = g.move('locate 025050')
    location = g.wait(pos, r'Course location (\w+) \(([-.0-9]+), ([-.0-9]+)')
    there = location[1]
    if here != there:
        if here != 'CheydinhalSanctuary':
            ref = {'CheydinhalSanctuaryTrainingRoom':'04cf80', 'CheydinhalSanctuaryQuarters':'04bbfd'}[here]
            exit_room(g, ref)
        if there != 'CheydinhalSanctuary':
            if well:
                g.walk(list(reversed(json.loads((DRIVER / 'paths.json').read_text())['office-return']))[:6])
            ref = {'CheydinhalSanctuaryTrainingRoom':'04cf55', 'CheydinhalSanctuaryQuarters':'01846c'}[there]
            pos = g.move('talk ' + ref, 45)
            g.wait(pos, 'Course player ' + there, 60)
    if there == 'CheydinhalSanctuary' and float(location[2]) > 3840 and 600 < float(location[3]) < 1600:
        if well:
            corridor = json.loads((DRIVER / 'paths.json').read_text())['office-return']
            g.walk(reversed(corridor[1:]))
        else:
            if from_foyer:
                g.walk([(1790,1440,6385), (2129,1309,6389), (2409,1112,6385), (2789,955,6385)])
            else:
                g.walk([(2789,955,6385)])
            g.walk(json.loads((DRIVER / 'paths.json').read_text())['vicente-stairs'][:9])
        try:
            g.move('step 3647 1061 6384', 5)
        except TimeoutError:
            # A guardian can occupy the last turn from either approach.
            g.walk([(3540,1200,6385), (3540,1010,6385), (3640,975,6385), (3750,1030,6385)])
        else:
            if not well:
                g.walk([(3745,1056,6385)])
        try:
            g.move('step 3930 1056 6385', 4)
        except TimeoutError:
            # The office door opens into the corridor. Step back while it swings
            # so it cannot pin the player against the wall beside the hinge.
            pos = g.move('use 04bbc4')
            g.wait(pos, 'result=animated ref=' + FORM + '04bbc4')
            g.walk([(3647, 1061, 6385), (3745, 1056, 6385)])
            g.move('step 3930 1056 6385')
        if not well:
            g.walk([(4075,1100,6385)])


def orders(g):
    here = g.wait(0, r'Course player (CheydinhalSanctuary\w*) ', 180)[1]
    approach_ocheeva(g, here)
    pos = g.move('talk 025050', 50)
    g.dialogue(pos, '0008d3')
    g.shot('orders')
    g.click(939,410)
    g.dialogue(pos, '02f87f')
    g.key('2')
    g.dialogue(pos, '02f880')
    g.key('1')
    g.dialogue(pos, '04ce49')
    g.click(988,655)
    g.save('Wanderer')


def talos(g):
    from oblivion_campaign_map import travel
    start = g.wait(0, r'Course player (CheydinhalSanctuary\w*) \(([-.0-9]+),', 180)
    if start[1] == 'CheydinhalSanctuary':
        pos = g.move('locate 025050')
        location = g.wait(pos, r'Course location (\w+) \(([-.0-9]+), ([-.0-9]+)')
        if float(location[2]) > 3840 and 900 < float(location[3]) < 1600:
            # From west of the pillar, head directly for the passage.
            if float(start[2]) > 4050:
                g.walk([(4075,1100,6385)])
            g.walk([(3930,1056,6385), (3745,1056,6385),
                    (3630,1212,6385), (3545,1379,6385), (3540,1476,6385)])
            g.walk([(3440,1556,6385), (3289,1543,6384), (3120,1506,6388)])
    leave_sanctuary(g)
    travel(g, 'Imperial City Talos Plaza District')
    path(g, 'talos')
    door(g, '02c3ac', 'ICTalosPlazaTheTiberSeptimHotel')
    path(g, 'hotel')
    g.shot('hotel')
    g.save('Hotel')


def charm(g, ref, response, y):
    g.move('focus ' + ref + ' 64 108')
    pos = g.mark()
    g.key('c')
    g.wait(pos, 'Charm applied: target=' + FORM + ref, 6)
    time.sleep(.7)
    pos = g.move('use ' + ref)
    g.wait(pos, 'Native dialogue menu: actor=' + FORM + ref)
    time.sleep(.7)
    g.shot('host-' + ref)
    g.click(940, y)
    g.dialogue(pos, response)
    g.shot('clue-' + ref)
    g.click(988, 655)


def augusta(g):
    g.wait(0, 'Course player ICTalosPlazaTheTiberSeptimHotel', 180)
    time.sleep(4)
    g.key('Tab')
    time.sleep(.8)
    g.shot('magic')
    g.click(916, 399)
    g.key('Escape')
    time.sleep(.8)
    charm(g, '02f878', '02ff10', 469)
    g.save('Augusta')


def atraena(g):
    g.wait(0, 'Course player ICTalosPlazaTheTiberSeptimHotel', 180)
    # Ulen can attack after entering the hotel. Don't try to wait in combat.
    try:
        g.wait(0, 'melee hit committed: actor=' + FORM + '01fc5e .*victim=dynamic:player', 12)
    except TimeoutError:
        pass
    else:
        g.walk([(904,1201,172)])
        pos = g.move('stance')
        if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
            g.key('f')
            time.sleep(1)
        g.kill('01fc5e', 55, reach=120, counter=True)
        time.sleep(2)
        sheathe(g)
    g.rest(24)
    # Her lobby package starts at 15:00. A fixed delay can leave her upstairs.
    wait_until(g, 15)
    g.walk([(903,1705,175)])
    charm(g, '02f879', '02ff13', 410)
    g.save('Atraena')


def gardens(g):
    from oblivion_campaign_map import travel
    g.wait(0, 'Course player ICTalosPlazaTheTiberSeptimHotel', 180)
    path(g, 'lobby')
    door(g, '02b092', 'ICTalosPlazaDistrict')
    travel(g, 'Imperial City Elven Gardens District')
    path(g, 'gardens')
    g.move('sneak')
    pos = g.move('use 02c3c5')
    g.wait(pos, 'result=lockpick_prompt ref=' + FORM + '02c3c5')
    time.sleep(.7)
    g.shot('hard')
    for x, delay in [(526,.46), (602,.55), (678,.46), (754,.55)]:
        g.x('mousemove', x, 347, 'click', 1, 'sleep', delay, 'click', 1)
        time.sleep(.5)
    g.wait(pos, 'Course player ICElvenGardensLorkmirsHouse', 30)
    g.move('stand')
    g.save('Hideout')


def faelian(g):
    g.wait(0, 'Course player ICElvenGardensLorkmirsHouse', 180)
    load = next(e for e in map(json.loads, (g.out / 'events.jsonl').read_text().splitlines())
                if e['event'] == 'load-complete')
    hour = json.loads((g.out / load['live']).read_text())['clock']['hour']
    g.rest((12 - int(hour)) % 24 or 24)
    g.move('sneak')
    g.walk([(594,20,-270)])
    # He can stop at the entrance instead of crossing the room.
    g.wait(0, 'actor=' + FORM + '02f877 package=' + FORM + '02f882 .*reason=door-transition-complete', 90)
    for _ in range(45):
        time.sleep(2)
        pos = g.move('locate 02f877')
        if 'Course location ICElvenGardensLorkmirsHouse ' in g.since(pos):
            break
    else:
        raise RuntimeError('Faelian did not enter the house')
    g.save('Private')
    g.move('focus 02f877 63 108')
    g.shot('faelian')
    pos = g.mark()
    g.kill('02f877', 63)
    g.wait(pos, 'setstage quest=' + FORM + '0253bb stage=40')
    g.move('stand')
    g.key('f')
    pos = g.move('talk 02c20d', 30)
    g.wait(pos, 'Course player ICElvenGardensDistrict', 90)
    g.save('Unseen')


def shadowhunt(g):
    g.wait(0, 'Course player ICElvenGardensDistrict', 180)
    time.sleep(5)
    return_to_sanctuary(g)
    approach_ocheeva(g, 'CheydinhalSanctuary')
    pos = g.move('talk 025050', 50)
    g.dialogue(pos, '02ff08')
    g.shot('shadowhunt')
    g.click(988,655)
    g.save('Shadowhunt')
    pos = g.move('talk 025050')
    g.dialogue(pos, '03005b')
    g.click(939,410)
    g.dialogue(pos, '03005c')
    g.key('2')
    g.dialogue(pos, '03005d')
    g.click(988,655)
    g.save('Medicine')


def discard_spare(g, item, base, *, weapon=False):
    from oblivion_campaign_map import Text, screen
    g.key('Tab')
    time.sleep(.8)
    g.click(268 if weapon else 393,435)
    kind = 'weapon' if weapon else 'armor'
    g.shot(kind)
    reader = Text()
    try:
        for y in (562,519,476,605):
            for x in (155,198,239,281,325,367,409):
                g.x('mousemove', x,y)
                time.sleep(.65)
                image = screen()
                tooltip = reader.read(image.crop((95,418,610,700)), 6)
                # Long weapon tooltips can open above the inventory grid.
                if weapon and item.lower() not in tooltip.lower():
                    tooltip = reader.read(image.crop((95,343,610,700)), 6)
                if item.lower() in tooltip.lower():
                    break
            else:
                continue
            break
        else:
            raise RuntimeError(f'Cannot find {item}')
    finally:
        reader.delete(reader.api)
    pos = g.mark()
    g.click(x,y)
    g.click(670,480)
    g.wait(pos, f'inventory {kind} dropped: base=' + FORM + base, 5)
    time.sleep(.8)
    g.key('Escape')


def clue(g):
    g.wait(0, 'Course player CheydinhalSanctuary ', 180)
    time.sleep(4)
    if any(i['base'] == FORM + '0661c3' and i['count'] for i in loaded_player(g)['inventory']):
        discard_spare(g, 'Rusty Iron Greaves', '0661c3')
    # Visit during Teinaava's reading shift, before M'raaj-Dar leaves for breakfast at 04:00.
    wait_until(g, 2)
    # A patrolling Dark Guardian can occupy the office threshold.
    try:
        g.move("step 3930 1056 6385", 5)
    except TimeoutError:
        g.walk([(4040,1110,6385), (3960,1110,6385), (3830,1060,6385)])
    path(g, 'teinaava')
    pos = g.move('talk 0250fd')
    g.wait(pos, 'Native dialogue menu: actor=' + FORM + '0250fd')
    time.sleep(.7)
    g.shot('teinaava')
    g.click(939,410)
    g.dialogue(pos,'00c083')
    g.shot('clue')
    g.click(988,655)
    g.save('Hint')


def potion(g):
    g.wait(0, 'Course player CheydinhalSanctuary ', 180)
    pos = g.move('locate 025745')
    cell = g.wait(pos, r'Course location (\w+)')[1]
    if cell == 'CheydinhalSanctuaryQuarters':
        path(g, 'merchant-door')
        door(g, '01846c', cell)
        path(g, 'merchant')
    elif cell == 'CheydinhalSanctuaryTrainingRoom':
        routes = json.loads((DRIVER / 'paths.json').read_text())
        g.walk([(2790,1001,6384), (2636,996,6384)])
        g.walk(routes['foyer'][2:8])
        g.walk(routes['training'][3:])
        pos = g.move('use 04cf55')
        g.wait(pos, 'Course player ' + cell)
    pos = g.move('talk 025745', 40)
    g.wait(pos, 'Native dialogue menu: actor=' + FORM + '025745')
    time.sleep(.7)
    g.click(939,410)
    g.shot('barter')
    from oblivion_campaign_map import Text, screen
    reader = Text()
    try:
        for y in (451, 409, 367, 325, 493, 283):
            g.x('mousemove', 850, y)
            time.sleep(.7)
            text = reader.read(screen().crop((615, y-150, 1080, y+166)), 6)
            print('Shop', y, text, flush=True)
            if 'invisib' in text.lower():
                break
        else:
            raise RuntimeError('Invisibility potion not found')
    finally:
        reader.delete(reader.api)
    g.click(850, y)
    time.sleep(.7)
    g.shot('purchase')
    g.click(1130,618)
    g.wait(pos, 'merchant trade committed: merchant=' + FORM + '025745 .*item=' + FORM + '09847d count=1 gold=85 buying=true', 6)
    g.key('Escape')
    time.sleep(1)
    g.click(988,655)
    g.save('Invisibility')


def anvil(g):
    from oblivion_campaign_map import travel
    leave_sanctuary(g)
    travel(g, 'Horse Whisperer Stables')
    g.shot('anvil')
    g.save('Anvil')


def west(g):
    g.wait(0, 'Course player AnvilMainEntrance', 180)
    pos = g.mark()
    for label in ('anvil', 'fort'):
        for coords in json.loads((DRIVER / 'paths.json').read_text())[label]:
            try:
                g.walk([coords])
            except TimeoutError:
                if 'Native dialogue menu: actor=' + FORM + '0c5361' not in g.since(pos):
                    raise
                g.shot('highwayman')
                g.key('1')
                g.wait(pos, 'Native dialogue menu: actor=' + FORM + '0c5361 .*goodbye=1')
                g.click(988,655)
                g.key('f')
                time.sleep(1)
                g.kill('0c5361', 62)
                g.key('f')
                pos = g.mark()
                g.walk([coords])
    g.shot('fort')
    g.save('Sutch')


BLOCKED_PASSAGE = 'Laenafil guarding the flooded passage'


def abbey(g):
    g.wait(0, 'Course player FortSutchAbbeyExterior', 180)
    time.sleep(4)
    # Each attempt reloads the same exterior save. Try the next night,
    # then vary the hour as well if the patrol still blocks the passage.
    progress = json.loads((g.out.parent / 'progress.json').read_text())
    blocked = sum(f['chapter'] == 'abbey' and f['reason'] == BLOCKED_PASSAGE
                  for f in progress['failures'])
    if blocked:
        g.rest(24)
    if blocked > 1:
        g.rest(2)
    g.move('vault -190980 10130 3873', 30)
    time.sleep(.9)
    g.move('aim 04b762 0')
    g.shot('hatch')
    pos = g.move('use 04b762')
    g.wait(pos, 'result=lockpick_prompt ref=' + FORM + '04b762')
    time.sleep(.7)
    for x, delay in [(566, .46), (641, .55), (716, .46)]:
        g.x('mousemove', x, 347, 'click', 1, 'sleep', delay, 'click', 1)
        time.sleep(.5)
    g.wait(pos, 'Course player FortSutchInterior', 60)
    # A wandering guard can block the flooded tunnel. Retry from outside
    # before committing an entry that cannot reach the conversation unseen.
    pos = g.move('locate 0314db')
    location = g.wait(pos, r'Course location FortSutchInterior \([-.0-9]+, ([-.0-9]+)')
    if float(location[1]) <= -900:
        raise RetryableAction(BLOCKED_PASSAGE)
    g.save('Inside')


def flooded(g):
    g.wait(0, 'Course player FortSutchInterior', 180)
    guarded(g, 'flooded')
    g.move('sneak')
    g.move('aim 0314db 55')
    g.shot('passage')
    g.save('Passage')


def mercenaries(g):
    g.wait(0, 'Course player FortSutchInterior', 180)
    g.move('sneak')
    guarded(g, 'listen')
    g.wait(0, 'conversation-response info=' + FORM + '045f8b', 30)
    g.shot('watch')
    g.wait(0, 'conversation-response info=' + FORM + '045f92', 145)
    time.sleep(16)
    g.save('Voices')


def grate(g):
    g.wait(0, 'Course player FortSutchInterior', 180)
    g.move('sneak')
    detected = False
    for point in json.loads((DRIVER / 'paths.json').read_text())['mercenaries']:
        pos = g.mark()
        g.move('step ' + ' '.join(map(str, point)), 28)
        if not detected and 'setstage quest=' + FORM + '0253bd stage=35' in g.since(0):
            g.move('stand')
            detected = True
        hit = re.search(r'melee hit committed: actor=content:oblivion.esm:(\w+).*victim=dynamic:player', g.since(pos))
        if detected and hit:
            g.key('f')
            g.kill(hit[1], 55)
            g.key('f')
            g.walk([point])
    g.move('aim 0951f3 55')
    g.shot('grate')
    swing(g, '0951f3')
    g.save('Grate')


def ward(g):
    g.wait(0, 'Course player FortSutchInterior', 180)
    path(g, 'ward')
    g.shot('ward')
    g.save('Ward')


def roderick(g):
    g.wait(0, 'Course player FortSutchInterior', 180)
    path(g, 'roderick')
    g.key('f')
    time.sleep(1)
    g.move('focus 0314dd 22 105')
    g.move('aim 0314dd 46')
    g.shot('roderick')
    g.kill('0314dd', 46)
    g.key('f')
    g.wait(0, 'setstage quest=' + FORM + '0253bd stage=40')
    g.save('Roderick')


def withdraw(g):
    g.wait(0, 'Course player FortSutchInterior', 180)
    path(g, 'withdraw')
    door(g, '04b761', 'FortSutchAbbeyExterior')
    time.sleep(2)
    g.shot('outside')
    g.save('Abbey')


def return_by_well(g, *, hour=None):
    from oblivion_campaign_map import travel
    travel(g, 'Cheydinhal - East Gate')
    if hour is not None:
        wait_until(g, hour)
    path(g, 'well')
    door(g, '01e550', 'CheydinhalSanctuary ')
    approach_ocheeva(g, 'CheydinhalSanctuary', well=True)


def invitation(g):
    g.wait(0, 'Course player FortSutchAbbeyExterior', 180)
    time.sleep(5)
    return_by_well(g)
    pos = g.move('talk 025050', 50)
    g.dialogue(pos, '034896')
    g.shot('regular')
    g.click(988,655)
    g.save('Regular')
    pos = g.move('talk 025050')
    g.dialogue(pos, '0275be')
    g.click(939,410)
    g.dialogue(pos, '0275bf')
    g.key('2')
    g.dialogue(pos, '0275ca')
    g.shot('invitation')
    g.click(988,655)
    g.save('Whodunit')


def exit_by_well(g):
    cell = g.wait(0, r'Course player (CheydinhalSanctuary\w*) ', 180)[1]
    if cell == 'CheydinhalSanctuary':
        pos = g.move('locate 025050')
        location = g.wait(pos, r'Course location (\w+) \(([-.0-9]+), ([-.0-9]+)')
        if float(location[2]) > 3840 and 600 < float(location[3]) < 1600:
            if float(location[3]) < 900:
                g.walk([(4142,883,6384)])
            g.walk([(3986,1044,6390)])
            corridor = json.loads((DRIVER / 'paths.json').read_text())['office-return']
            g.walk(corridor[:-3])
            # A Dark Guardian can occupy the narrow arch to the well.
            pos = g.move('blocker 088fa7 250')
            if g.wait(pos, r'Course blocked (true|false)')[1] == 'true':
                leave_sanctuary(g)
                return
            g.walk(corridor[-3:])
            door(g, '026e69', 'CheydinhalExterior')
        else:
            leave_sanctuary(g)
    else:
        leave_sanctuary(g)


def skingrad(g):
    from oblivion_campaign_map import travel
    exit_by_well(g)
    travel(g, 'Skingrad - East Gate')
    pos = g.mark()
    path(g, 'summitmist')
    try:
        g.move('step -65387 7435 6620', 10)
    except TimeoutError:
        if 'Native dialogue menu: actor=' + FORM + '0837d2' not in g.since(pos):
            raise
    g.dialogue(pos, '0837e7')
    g.shot('doorman')
    g.click(988,655)
    g.save('Doorman')


def wait_until(g, hour):
    pos = g.move('clock')
    current = int(g.wait(pos, r'Course hour (\d+)')[1])
    hours = (hour - current) % 24
    if hours:
        g.rest(hours)


def dress(g, names, columns):
    g.key('Tab')
    time.sleep(.8)
    g.click(393,435)
    g.shot('armor')
    # Check each tooltip again after equipping reorders the grid.
    from oblivion_campaign_map import Text, screen
    reader = Text()
    try:
        for name in names:
            for x in columns:
                for y in (521, 479, 562):
                    g.x('mousemove', x, y)
                    time.sleep(.65)
                    image = screen()
                    # Isolate the item name when the world behind the inventory confuses OCR.
                    title = reader.read(image.crop((x-40, y+34, x+115, y+61)))
                    label = reader.read(image.crop((95,418,630,700)), 6)
                    if any(name in re.sub('[^a-z]', '', text.lower()) for text in (title, label)):
                        break
                else:
                    continue
                break
            else:
                raise RuntimeError('Missing apparel ' + name)
            g.click(x,y)
            time.sleep(.8)
            g.click(75,531)
            time.sleep(.8)
            g.shot(name)
    finally:
        reader.delete(reader.api)
    g.key('Escape')
    time.sleep(1)


def guest(g):
    g.wait(0, 'Course player SkingradExteriorNE', 180)
    time.sleep(4)
    # Leave time for Matilde to reach the cellar before her 19:00 dinner.
    wait_until(g, 17)
    dress(g, ('flaxtunic', 'sackclothpants', 'buckledshoes'), (325, 367, 283, 241, 199, 157, 409))
    pos = g.move('use 02be5d')
    g.dialogue(pos, '0275cc')
    g.shot('matilde')
    # Matilde takes the truth as a joke, even with a disease penalty to Personality.
    g.key('1')
    g.dialogue(pos, '0275c6')
    g.shot('cover')
    g.click(988,655)
    g.save('Guest')


def sheathe(g):
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'true':
        g.key('f')
        pos = g.move('stance')
        g.wait(pos, 'Course drawn false', 3)


def matilde(g):
    g.wait(0, 'Course player SkingradSummitmistManor ', 180)
    time.sleep(2)
    g.walk([(5,-68,-655)])
    pos = g.move('locate 028b77')
    location = g.wait(pos, r'Course location SkingradSummitmistManor \(([-.0-9]+), ([-.0-9]+), ([-.0-9]+)')
    x, y, z = map(float, location.groups())
    upstairs = z > -510
    if upstairs:
        stairs = json.loads((DRIVER / 'paths.json').read_text())['staircase'][3:]
        stairs.append([-161, 420, -394])
        # Cross the landing before turning toward the dining table. A diagonal
        # approach here puts us on the stairs to the floor above Matilde.
        if -460 < z < -330 and y < 260 and x > -100:
            stairs.extend([[-42,442,-394], [16,351,-396], [43,243,-396]])
        g.walk(stairs)
    g.move('approach 028b77', 35)
    g.move('focus 028b77 63 105')
    pos = g.mark()
    g.key('c')
    g.wait(pos, 'Charm applied: target=' + FORM + '028b77', 6)
    time.sleep(.48)
    sheathe(g)
    pos = g.move('use 028b77', 5)
    g.wait(pos, 'Native dialogue menu: .*info=' + FORM + '027981', 8)
    time.sleep(.6)
    g.key('1')
    g.dialogue(pos, '027996')
    g.key('1')
    g.dialogue(pos, '02798f')
    g.shot('alliance')
    g.click(988,655)
    if upstairs:
        g.walk(reversed(stairs))
    g.walk([(-117,-133,-658), (-170,-422,-732), (-332,-356,-734)])
    door(g, '02d271', 'SkingradSummitmistManorBasement')
    wait_for_room(g, '028b77', 'SkingradSummitmistManorBasement')
    time.sleep(8)
    g.save('Alliance')
    g.key('f')
    time.sleep(1)
    g.move('approach 028b77', 40)
    g.move('focus 028b77 60 96', 25)
    g.shot('cellar')
    g.move('sneak')
    g.kill('028b77', 65)
    g.key('f')
    g.move('stand')
    g.save('Matilde')


def night(g):
    g.wait(0, 'Course player SkingradSummitmistManorBasement', 180)
    door(g, '02ca6f', 'SkingradSummitmistManor ')
    guarded(g, 'staircase')
    g.rest(24)
    wait_until(g, 20)
    for ref in ('028b74', '028b75', '028b76', '028b78'):
        g.move('locate ' + ref)
    g.shot('night')
    g.save('Night')


def wait_for_room(g, ref, cell, timeout=60):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        pos = g.move('locate ' + ref)
        if g.wait(pos, r'Course location (\w+)')[1] == cell:
            return
        time.sleep(2)
    raise TimeoutError(f'{ref} did not enter {cell}')


def dovesi(g):
    g.wait(0, 'Course player SkingradSummitmistManor ', 180)
    guarded(g, 'bedrooms')
    time.sleep(6)
    g.rest(1)
    g.move('locate 028b74')
    wait_for_room(g, '028b78', 'SkingradSummitmistManor', 12)
    sheathe(g)
    pos = g.move('locate 028b78')
    location = g.wait(pos, r'Course location SkingradSummitmistManor \([-.0-9]+, [-.0-9]+, ([-.0-9]+)')
    balcony = float(location[1]) < -300
    if balcony:
        steps = [(-164, 271, -312), (-166, 417, -394), (-42, 442, -394),
                 (16, 351, -396), (43, 243, -396)]
        g.walk(steps)
    else:
        g.move('step -100 178 -181')
    g.move('focus 028b78 60 102')
    pos = g.mark()
    g.key('c')
    g.wait(pos, 'Charm applied: target=' + FORM + '028b78', 6)
    time.sleep(.65)
    sheathe(g)
    pos = g.move('use 028b78')
    g.wait(pos, 'Native dialogue menu: .*info=' + FORM + '028225', 8)
    time.sleep(.6)
    g.key('1')
    g.dialogue(pos, '085863')
    g.shot('rest')
    g.click(988,655)
    if balcony:
        g.walk(steps[-2:0:-1])
    g.walk([(-119,379,-389)])
    # The prior Follow package can still have almost seven hours left.
    g.rest(4)
    if "028b78 package=" + FORM + "08586d" not in g.since(0):
        wait_until(g, 6)
    # Neville can get stuck upstairs during his meal. Check again when his 03:00 search starts.
    pos = g.move('locate 028b75')
    if g.wait(pos, r'Course location (\w+)')[1] == 'SkingradSummitmistManorLivingQuarters':
        # Waiting to 03:xx can leave only seconds before Primo arrives at 04:00.
        # Let the hour turn while watching for Neville to leave instead.
        hour = int(g.wait(g.move('clock'), r'Course hour (\d+)')[1])
        if hour < 2:
            g.rest(2 - hour)
        wait_for_room(g, '028b75', 'SkingradSummitmistManor', 180)
    guarded(g, 'bedrooms')
    door(g, '02a418', 'SkingradSummitmistManorLivingQuarters')
    wait_for_room(g, '028b78', 'SkingradSummitmistManorLivingQuarters')
    wait_for_room(g, '028b74', 'SkingradSummitmistManor')
    g.walk([(23,157,-416), (-4,-128,-416)])
    g.wait(0, '028b78 package=' + FORM + '08586d .*reason=action-started', 45)
    try:
        g.move('step -128 -125 -416', 4)
    except TimeoutError:
        swing(g, '02ca6b')
    guarded(g, 'dovesi')
    # Recheck solitude at the bedside after opening the bedroom door.
    for guest in ('028b74', '028b75', '028b76'):
        pos = g.move('locate ' + guest)
        if g.wait(pos, r'Course location (\w+)')[1] == 'SkingradSummitmistManorLivingQuarters':
            raise TimeoutError(f'{guest} entered the living quarters before the ambush')
    g.save('DovesiAlone')
    g.move('sneak')
    g.move('aim 028b78 48')
    g.shot('dovesi')
    g.key('f')
    time.sleep(1)
    g.kill('028b78', 41)
    g.key('f')
    g.move('stand')
    g.save('Dovesi')


def wait_for_conversation(g, spoken=()):
    # This scene can already have played during the alliance with Matilde.
    if FORM + '0852c1' in spoken:
        return
    response = 'conversation-response info=' + FORM + '0852c1'
    for _ in range(3):
        try:
            g.wait(0, response, 14)
            return
        except TimeoutError:
            g.rest(6)
    g.wait(0, response, 40)


def neville_route(g, spoken):
    # DarkConvoScript starts the exchange within 300 units of Neville.
    # When he is downstairs, waiting on the balcony never triggers it.
    if FORM + '0852c1' not in spoken:
        for attempt in range(3):
            pos = g.move('locate 028b75')
            location = g.wait(pos, r'Course location (\w+) \([-.0-9]+, ([-.0-9]+), ([-.0-9]+)')
            if location[1] != 'SkingradSummitmistManor':
                break
            if float(location[3]) < -510:
                if float(location[2]) < -200:
                    return json.loads((DRIVER / 'paths.json').read_text())['staircase'][:1:-1] + [[-145,-310,-732]]
                route = json.loads((DRIVER / 'paths.json').read_text())['primo'][1:]
                return route + [[220, 462, -732]]
            # Neville cannot reach the bedrooms from the south end of the balcony.
            # Let him resume wandering before getting close enough to start the scene.
            if float(location[2]) >= -200:
                break
            if attempt < 2:
                g.rest(24)
                time.sleep(2)
        else:
            raise TimeoutError('Neville stayed on the south balcony')
    return [(-42,442,-394), (16,351,-396), (43,243,-396), (175,201,-394), (285,191,-396)]


def neville(g):
    g.wait(0, 'Course player SkingradSummitmistManorLivingQuarters', 180)
    time.sleep(4)
    wait_until(g, 6)
    wait_until(g, 12)
    guarded(g, 'bedroom-exit')
    door(g, '02a41b', 'SkingradSummitmistManor ')
    wait_until(g, 22)
    g.walk([(-164,271,-312), (-166,417,-394)])
    load = next(e for e in map(json.loads, (g.out / 'events.jsonl').read_text().splitlines())
                if e['event'] == 'load-complete')
    spoken = json.loads((g.out / load['live']).read_text())['spoken_dialogue_infos']
    route = neville_route(g, spoken)
    g.walk(route)
    wait_for_conversation(g, spoken)
    g.shot('conversation')
    g.wait(0, '028b75 package=' + FORM + '0852f6 .*reason=action-started', 90)
    g.walk(route[::-1])
    guarded(g, 'bedrooms')
    door(g, '02a418', 'SkingradSummitmistManorLivingQuarters')
    g.walk([(4,-126,-415)])
    try:
        g.move('step 185 -141 -416', 4)
    except TimeoutError:
        swing(g, '02ca6c')
    guarded(g, 'neville')
    g.save('NevilleAlone')
    g.move('sneak')
    g.move('aim 028b75 40')
    g.shot('neville')
    g.key('f')
    time.sleep(1)
    g.kill('028b75', 55)
    g.key('f')
    g.move('stand')
    g.save('Neville')


def private_strike(g, ref, name):
    g.move('focus ' + ref + ' 60 98')
    g.move('sneak')
    g.shot(name.lower())
    g.save(name + 'Alone')
    g.key('f')
    time.sleep(1)
    g.kill(ref, 55)
    g.key('f')
    g.move('stand')


def gallery_route(x, y):
    route = [(-42,442,-394), (16,351,-396), (43,243,-396)]
    if x > 200 and y < 100:
        # Follow the edge of the dining table to the far seats.
        route += [(175,201,-394), (285,191,-396), (386,84,-394)]
    return route


def primo(g):
    g.wait(0, 'Course player SkingradSummitmistManorLivingQuarters', 180)
    time.sleep(4)
    g.walk([(276,-151,-415), (-8,-117,-415)])
    for door_id in ('02ca6b', '02ca6c'):
        try:
            g.move('step 0 146 -415', 1.9)
            break
        except TimeoutError:
            g.walk([(0,-134,-415)])
            swing(g, door_id)
    else:
        g.walk([(0,146,-415)])
    door(g, '02a41b', 'SkingradSummitmistManor ')
    g.walk([(-164,271,-312), (-166,417,-394)])
    pos = g.move('locate 028b76')
    location = g.wait(pos, r'Course location \w+ \(([-.0-9]+), ([-.0-9]+), ([-.0-9]+)')
    x, y, z = map(float, location.groups())
    route = []
    if z < -510 or (x < -250 and y < -100):
        route = [(-335,415,-394), (-341,217,-504), (-332,3,-658)]
        if z < -510:
            route += [(-134,25,-656)]
            if y > 200:
                route += [(38,176,-674), (33,273,-732)]
        else:
            route += [(-338,-135,-572)]
    elif x > 50:
        route = gallery_route(x, y)
    g.walk(route)
    pos = g.move('talk 028b76')
    g.dialogue(pos, '028723')
    g.shot('mead')
    g.click(988,655)
    g.walk(list(reversed(route)))
    g.walk([(-140,371,-393)])
    # Give Nels a second hour only if needed. A third sends Primo to bed.
    g.rest(1)
    try:
        wait_for_room(g, '028b76', 'SkingradSummitmistManorBasement')
    except TimeoutError:
        g.rest(1)
        wait_for_room(g, '028b76', 'SkingradSummitmistManorBasement')
    pos = g.move('locate 028b74')
    location = g.wait(pos, r'Course location \w+ \(([-.0-9]+), ([-.0-9]+), ([-.0-9]+)')
    x, y, z = map(float, location.groups())
    if z < -510 and x < -215 and y < -300:
        # Approach from the cellar side of the stone pillar.
        stairs = json.loads((DRIVER / 'paths.json').read_text())['staircase']
        g.walk(reversed(stairs[1:]))
    elif z < -510:
        guarded(g, 'primo')
    elif x < -250 and y < -100:
        g.walk([(-335,415,-394), (-341,217,-504), (-332,3,-658), (-338,-135,-572)])
    elif x > -100:
        g.walk(gallery_route(x, y))
    g.move('approach 028b74')
    private_strike(g, '028b74', 'Primo')
    g.save('Primo')


def nels(g):
    start = g.wait(0, r'Course player SkingradSummitmistManor \(([-.0-9]+), ([-.0-9]+), ([-.0-9]+)', 180)
    x, y, z = map(float, start.groups())
    if z > -510:
        # From the gallery, a direct approach heads into the wall above the cellar.
        # Primo can already be at the stair landing, west of the railing.
        if x > -100:
            g.walk(gallery_route(x, y)[::-1] + [(-161,420,-394)])
        guarded_stairs = json.loads((DRIVER / 'paths.json').read_text())['staircase']
        g.walk(reversed(guarded_stairs))
    elif y > 150 or (x < -215 and y > -100):
        # Cut around the foot of the stairs instead of climbing above the door.
        g.walk([(-134,25,-656), (-117,-133,-658), (-170,-422,-732), (-332,-356,-734)])
    else:
        g.move('approach 02d271', 45)
    door(g, '02d271', 'SkingradSummitmistManorBasement')
    pos = g.move('locate 028b76')
    location = g.wait(pos, r'Course location SkingradSummitmistManorBasement \(([-.0-9]+), ([-.0-9]+), ([-.0-9]+)')
    x, y, z = map(float, location.groups())
    if z < 7200:
        g.walk([(3191,2296,7274), (3199,2577,7136), (3197,2712,7136)])
        aisle = [(3390,2689,7136), (3460,2582,7136), (3455,2328,7136), (3448,2103,7136), (3471,1915,7136)]
        # When Nels is by the north racks, stay on his side of the shelves.
        if y > 2600 and x < 3280:
            aisle = []  # He is directly ahead at the foot of the stairs.
        elif y > 2600:
            aisle = [(3390,2689,7136), (3450,2790,7136)]
        g.walk(aisle)
    else:
        g.move('approach 028b76', 40)
    private_strike(g, '028b76', 'Nels')
    g.wait(0, 'setstage quest=' + FORM + '0253bf stage=30')
    if z < 7200:
        g.walk(reversed(aisle))
    g.walk([(3197,2712,7136), (3199,2577,7136), (3191,2296,7274), (3195,2100,7408)])
    door(g, '02ca6f', 'SkingradSummitmistManor ')
    guarded(g, 'release')
    door(g, '02be5c', 'SkingradExterior')
    g.shot('released')
    g.save('Released')


def rose(g):
    g.wait(0, 'Course player SkingradExteriorNE', 180)
    time.sleep(4)
    return_by_well(g)
    g.save('AtSanctuary')
    pos = g.move('talk 025050', 50)
    g.dialogue(pos, '0275c1')
    g.shot('blessing')
    g.click(988,655)
    g.save('Blessing')
    pos = g.move('talk 025050')
    g.dialogue(pos, '035df0')
    g.click(939,410)
    g.dialogue(pos, '035df1')
    g.key('2')
    g.dialogue(pos, '035df3')
    g.key('1')
    g.dialogue(pos, '032be9')
    g.shot('rose')
    g.click(988,655)
    g.save('Rose')


def repel_cingor(g):
    if re.search('melee hit committed: actor=' + FORM + '0359bd .*victim=dynamic:player', g.since(0)):
        pos = g.move('stance')
        if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
            g.key('f')
        g.kill('0359bd', 55, reach=120)
        time.sleep(2)
        sheathe(g)


def pond(g):
    from oblivion_campaign_map import travel
    exit_by_well(g)
    travel(g, 'Leyawiin - North East Gate')
    guarded(g, 'pond')
    # Save the Rose for Phillida. Defend with the dagger if Cingor ambushes us.
    repel_cingor(g)
    equip_weapon(g, 'Shadowhunt')
    equip_weapon(g, 'Rose of Sithis', ammo=True)
    g.shot('pond')
    g.save('Pond')


def wait_for_phillida(g):
    import math
    for _ in range(100):
        pos = g.move('locate 015eb0')
        location = g.wait(pos, r'Course location (\w*) \(([-.0-9]+), ([-.0-9]+)')
        if math.hypot(float(location[2]) - 94200, float(location[3]) + 143451) < 185:
            return
        time.sleep(1)
    raise TimeoutError('Phillida did not reach the pond')


def phillida(g):
    g.wait(0, 'Course player LeyawiinExterior15', 180)
    time.sleep(4)
    defend_leyawiin(g, bow_equipped=True, restore_rose=True)
    wait_until(g, 15)
    g.walk([(93829,-143554,73)])
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
        time.sleep(1)
    g.move('sneak')
    g.move('aim 015eb0 55')
    g.shot('lookout')
    g.wait(0, '015eb0 package=' + FORM + '1778e6 .*reason=package-selected', 180)
    wait_for_phillida(g)
    g.move("stand")
    g.walk([(93980,-143558,75), (94135,-143558,78)])
    g.move("sneak")
    # Restore first person after the idle camera starts during the stakeout.
    g.x('mousemove_relative', '8', '0')
    time.sleep(5)
    g.move('aim 015eb0 49')
    g.shot('quarry')
    g.save('Swim')
    pos = g.move('aim 015eb0 49')
    g.x('mousedown', 1, 'sleep', '1.55', 'mouseup', 1)
    g.wait(pos, 'Player arrow released: .*bow=' + FORM + '034897 ammo=' + FORM + '03266d', 6)
    g.wait(pos, 'Player arrow impact: .*target=' + FORM + '015eb0', 6)
    g.wait(pos, 'setstage quest=' + FORM + '0253c1 stage=20')
    g.move('stand')
    g.key('f')
    g.save('Felled')


def signet(g):
    from oblivion_campaign_map import Text, screen
    g.wait(0, 'Course player LeyawiinExterior15', 180)
    g.walk([(94196,-143558,80), (94286,-143482,80)])
    pos = g.move('aim 015eb0 10')
    g.key('space')
    g.wait(pos, 'activation focus: result=object ref=' + FORM + '015eb0', 6)
    time.sleep(.9)
    g.shot('effects')
    reader = Text()
    try:
        for item in ('fingerofadamusphillida', 'imperialwatchofficekey'):
            for x in (706,748,665):
                for y in (571,530,486,443):
                    g.x('mousemove', x, y)
                    time.sleep(.7)
                    tooltip = reader.read(screen().crop((455, y+22, 880, y+65)), 6)
                    print(x, y, tooltip, flush=True)
                    if item in re.sub('[^a-z]', '', tooltip.lower()):
                        break
                else:
                    continue
                break
            else:
                raise RuntimeError('Cannot find ' + item)
            g.shot(item)
            g.click(x,y)
            g.click(470,585)
            time.sleep(.8)
    finally:
        reader.delete(reader.api)
    g.click(1088,639)
    g.wait(pos, 'setstage quest=' + FORM + '0253c1 stage=30', 10)
    g.save('Signet')


def legion_office(g):
    # The duty change can lock the entrance just as we arrive from Leyawiin.
    g.move('step 35913 77602 2969', 30)
    g.move('sneak')
    pos = g.move('use 02c415')
    result = g.wait(pos, 'result=(teleport|lockpick_prompt) ref=' + FORM + '02c415')
    if result[1] == 'lockpick_prompt':
        time.sleep(.7)
        g.x('mousemove', 641, 347, 'click', 1, 'sleep', .46, 'click', 1)
        g.wait(pos, 'result=lockpick_manual_opened ref=' + FORM + '02c415', 8)
    g.wait(pos, 'Course player ICImperialLegionHQMessHall', 90)
    g.move('stand')


def desk(g):
    from oblivion_campaign_map import travel, Text, screen
    g.wait(0, 'Course player Leyawiin(?:CastleEntrance|Exterior15)', 180)
    time.sleep(4)
    defend_leyawiin(g, bow_equipped=True)
    travel(g, 'Imperial City Prison')
    g.walk([(36382,77147,2986), (36165,77445,2961)])
    legion_office(g)
    swing(g, '054698')
    g.walk([(-105,582,-276), (-125,763,-276), (-184,849,-276), (-118,944,-276)])
    g.move('sneak')
    g.move('aim 08696e 28')
    g.shot('desk')
    pos = g.move('use 08696e')
    g.wait(pos, 'result=lockpick_prompt ref=' + FORM + '08696e')
    time.sleep(.7)
    for x, delay in [(566, .46), (641, .55), (716, .46)]:
        g.x('mousemove', x, 347, 'click', 1, 'sleep', delay, 'click', 1)
        time.sleep(.5)
    g.wait(pos, 'result=opened ref=' + FORM + '08696e', 8)
    time.sleep(.7)
    g.click(574,435)
    time.sleep(.8)
    g.shot('contents')
    reader = Text()
    try:
        for x in (325,283,367,241,199,157,409,451,493,535):
            for y in (478,520,562):
                g.x('mousemove', x,y)
                time.sleep(.65)
                label = reader.read(screen().crop((100, y+30, 785, y+55)), 7)
                print(x,y,label,flush=True)
                if 'fingerofadamusphillida' in re.sub('[^a-z]', '', label.lower()):
                    break
            else:
                continue
            break
        else:
            raise RuntimeError('Finger not found')
    finally:
        reader.delete(reader.api)
    g.shot('finger')
    g.click(x,y)
    g.click(816,530)
    g.shot('message')
    g.click(1088,639)
    g.wait(pos, 'setstage quest=' + FORM + '0253c1 stage=40')
    g.move('stand')
    g.walk([(-155,852,-276), (-121,740,-276), (-104,608,-276)])
    door(g, '0546ac', 'ICImperialLegionHQExit01')
    g.save('Desk')


def promotion(g):
    from oblivion_campaign_map import Text, screen
    g.wait(0, 'Course player ICImperialLegionHQExit01', 180)
    time.sleep(4)
    return_by_well(g)
    pos = g.move('talk 025050', 50)
    g.dialogue(pos, '035e00')
    g.shot('promotion')
    g.click(988,655)
    g.save('Promotion')
    pos = g.move('talk 025050')
    g.dialogue(pos, '035e02')
    g.shot('sealed')
    g.click(988,655)
    time.sleep(1)
    g.key('Tab')
    time.sleep(.7)
    g.click(574,435)
    time.sleep(.7)
    g.shot('letters')
    reader = Text()
    try:
        for x in (241,157,199,283,325,367,409,451):
            for y in (562,478,520):
                g.x('mousemove', x,y)
                time.sleep(.7)
                tooltip = reader.read(screen().crop((95,418,630,700)), 6)
                if 'ordersfromlucienlachance' in re.sub('[^a-z]', '', tooltip.lower()):
                    break
            else:
                continue
            break
        else:
            raise RuntimeError('Cannot find Lucien’s orders')
    finally:
        reader.delete(reader.api)
    g.click(x,y)
    g.click(75,531)
    time.sleep(.7)
    g.shot('letter')
    g.x('mousemove', 728,445, 'click', '--repeat', 9, '--delay', 120, 5)
    g.shot('signature')
    g.click(905,152)
    time.sleep(.6)
    g.key('Escape')
    g.wait(pos, 'setstage quest=' + FORM + '0253c2 stage=30', 7)
    g.save('Orders')


def east_gate(g):
    cell = g.wait(0, r'Course player (CheydinhalSanctuary\w*) ', 180)[1]
    if cell == 'CheydinhalSanctuaryTrainingRoom':
        guarded(g, 'leave-training')
        door(g, '04cf80', 'CheydinhalSanctuary ')
        guarded(g, 'well-out')
        door(g, '026e69', 'CheydinhalExterior')
    else:
        exit_by_well(g)
    # The Guardian can force us out through the house instead of the well.
    if "result=teleport ref=" + FORM + "030444" in g.since(0):
        path(g, "abandoned-house", reverse=True)
    else:
        path(g, "east-gate")
    door(g, '007a6c', 'CheydinhalEastGate')
    g.shot('gate')
    g.save('EastGate')


def farragut(g):
    g.wait(0, 'Course player CheydinhalEastGate', 180)
    time.sleep(4)
    equip_weapon(g, 'Silver Dagger')
    path(g, 'farragut')
    g.shot('fort')
    door(g, '0174f5', 'FortFarragut ')
    g.save('Farragut')


def chamber(g):
    g.wait(0, 'Course player FortFarragut ', 180)
    for route, lever, gate in (('lever', '06bddd', '06bc55'), ('pit', '017c7a', '002405')):
        path(g, route)
        pos = g.move('use ' + lever)
        g.wait(pos, 'activate-script ref=' + FORM + gate + ' activator=' + FORM + lever)
    g.save('Chamber')


def mandate(g):
    g.wait(0, 'Course player FortFarragut ', 180)
    pos = g.mark()
    try:
        guarded(g, 'lucien')
    except TimeoutError:
        # Lucien can freeze movement with his greeting just short of the last step.
        if 'actor=' + FORM + '02fd77 info=' + FORM + '02fd92' not in g.since(pos):
            raise
    g.dialogue(pos, '02fd92')
    g.key('3')
    g.dialogue(pos, '032bee')
    for y, info in ((432, '02fd9c'), (410, '091913'), (455, '091914')):
        g.click(939, y)
        g.dialogue(pos, info)
    g.shot('mandate')
    g.click(988, 655)
    g.save('Mandate')


def purify(g, ref):
    sheathe(g)
    try:
        g.move('approach ' + ref, 45)
    except TimeoutError:
        if ref != '0250fe':
            raise
        # Return around the west end of the wall if the previous fight
        # finished by the stairs. The cabinet is accessible from the south.
        pos = g.mark()
        location = g.wait(pos, r'Course player CheydinhalSanctuaryQuarters \([-.0-9]+, ([-.0-9]+), ')
        if float(location[1]) > -300:
            g.walk([(2010,-155,6257), (1825,-140,6257), (1630,-137,6257), (1470,-330,6257), (1400,-620,6257),
                    (1634,-775,6257)])
        g.walk([(2005,-825,6256), (1929,-1090,6256), (1829,-1110,6256)])
        g.move('approach ' + ref, 30)
    g.move('sneak')
    g.move('focus ' + ref + ' 55 100')
    g.shot('last-' + ref)
    g.key('f')
    time.sleep(1)
    # At the quarters landing Telaendril may keep walking at dagger
    # range. Strike before closing the last step if she keeps moving.
    reach = {'0250fc': 100, '025744': 82}.get(ref, 125)
    g.kill(ref, 53, reach=reach, counter=ref == '025744')
    time.sleep(1)
    g.move('stand')
    time.sleep(2)
    g.save('Purified' + ref)


def betrayal(g):
    g.wait(0, 'Course player FortFarragut ', 180)
    g.walk([(-199,-3325,-144), (-328,-3232,-142), (-336,-3036,-144)])
    door(g, '094d1b', 'FortFarragutExterior')
    time.sleep(3)
    return_by_well(g, hour=16)
    purify(g, '025050')


def practice(g):
    g.wait(0, 'Course player CheydinhalSanctuary ', 180)
    # At 18:00 Gogron leaves for dinner. A late start can put him
    # through two doors between drawing the dagger and striking.
    hour = int(g.wait(g.move('clock'), r'Course hour (\d+)')[1])
    if hour >= 17:
        wait_until(g, 16)
    guarded(g, 'hall')
    door(g, '04cf55', 'CheydinhalSanctuaryTrainingRoom')
    for route, ref in zip(('practice', 'dummy', 'alcove'), PURGE[1:4]):
        g.move("sneak")
        guarded(g, route)
        if ref == '025745':
            # M'raaj-Dar sleeps in the quarters until his 17:00 shift.
            pos = g.move('locate ' + ref)
            cell = g.wait(pos, r'Course location (\w+)')[1]
            if cell in ('CheydinhalSanctuaryQuarters', 'CheydinhalSanctuary'):
                hour = int(g.wait(g.move('clock'), r'Course hour (\d+)')[1])
                if hour < 17:
                    g.rest(17 - hour)
                g.wait(pos, 'actor=' + FORM + ref + ' package=' + FORM + '06c66d .*reason=destination-reached', 100)
        purify(g, ref)


def brothers(g):
    g.wait(0, 'Course player CheydinhalSanctuaryTrainingRoom', 180)
    guarded(g, 'practice-exit')
    door(g, '04cf80', 'CheydinhalSanctuary ')
    guarded(g, 'to-quarters')
    door(g, '01846c', 'CheydinhalSanctuaryQuarters')
    descend_quarters(g)
    for ref in PURGE[4:6]:
        purify(g, ref)


def staying_in_quarters(g):
    # The nearby-object API cannot locate her once she travels out of town.
    load = next(e for e in map(json.loads, (g.out / 'events.jsonl').read_text().splitlines())
                if e['event'] == 'load-complete')
    actors = json.loads((g.out / load['live']).read_text())['actor_ai']
    telaendril = next(a for a in actors if a['actor'] == FORM + '0250fc')
    leaving = telaendril['door'] == FORM + '04bbfd' and telaendril['phase'] in (2, 3)
    return telaendril['cell'] == FORM + '04b94f' and not leaving


def vigil(g):
    g.wait(0, 'Course player CheydinhalSanctuaryQuarters', 180)
    # Wait outside the quarters for her evening meal so the bed cannot block a strike.
    sleeping = 'Native NPC furniture: actor=' + FORM + '0250fc ref=' + FORM + '04bbd6 phase=3'
    if staying_in_quarters(g):
        if sleeping in g.since(0):
            exit_room(g, '04bbfd')
            wait_until(g, 22)
            door(g, '01846c', 'CheydinhalSanctuaryQuarters')
            descend_quarters(g)
        else:
            g.move('sneak')
        purify(g, '0250fc')
        return
    exit_room(g, '04bbfd')
    wait_until(g, 1)
    # A weekend trip can run past midnight. Watch for either her
    # sanctuary patrol or her return to the quarters for dinner.
    actor = 'actor=' + FORM + '0250fc package=' + FORM
    patrol = actor + '026f57 .*reason=(destination-reached|bounded-repath-exhausted)'
    dinner = actor + '026f56 .*reason=action-started'
    returning = False
    for night in range(4):
        try:
            g.wait(0, patrol + '|' + dinner, 90)
            break
        except TimeoutError:
            if night == 3:
                raise
            # A full day can skip her entire stay between two trips.
            # Once she starts heading home, meet her at dinner instead.
            if actor + '026f57 ' in g.since(0):
                # Leave the quarters door clear and give her time to
                # reach the quarters before entering.
                g.walk([(2636,996,6384), (2790,1001,6384)])
                pos = g.mark()
                wait_until(g, 21)
                g.wait(pos, actor + '026f5[46] .*reason=action-started', 90)
                returning = True
                break
            g.rest(24)
    pos = g.move('locate 0250fc')
    landing = g.wait(pos, r'Course location (CheydinhalSanctuary(?:Quarters)?) .*?, .*?, ([0-9.]+)')
    if landing[1] == 'CheydinhalSanctuaryQuarters':
        door(g, '01846c', 'CheydinhalSanctuaryQuarters')
        if returning:
            # The unloaded position can still be on the landing.
            # Wait for her to finish walking down to the table.
            time.sleep(16)
            pos = g.move('locate 0250fc')
            landing = g.wait(pos, r'Course location (CheydinhalSanctuaryQuarters) .*?, .*?, ([0-9.]+)')
        if float(landing[2]) < 6320:
            descend_quarters(g)
        purify(g, '0250fc')
        return
    g.walk([(2636,996,6384), (2790,1001,6384), (2928,998,6384)])
    stairs = json.loads((DRIVER / 'paths.json').read_text())['vicente-stairs']
    g.walk(stairs[:11 if float(landing[2]) > 6320 else 16])
    g.move('sneak')
    purify(g, '0250fc')


def perennia(g):
    g.wait(0, 'Course player AppleWatchExterior ', 180)
    time.sleep(4)
    sheathe(g)
    wait_until(g, 7)
    greeting = re.compile('Native dialogue menu: .*info=' + FORM + '002dac')
    pos = g.move('step 5650 150287 26955', interrupt=greeting)
    if not greeting.search(g.since(pos)):
        g.move('focus 0034b6 55 110', 35, interrupt=greeting)
    if not greeting.search(g.since(pos)):
        g.move('talk 0034b6', interrupt=greeting)
    g.dialogue(pos, '002dac')
    g.key('1')
    g.dialogue(pos, '002db8')
    g.shot('gifts')
    g.click(988,655)
    time.sleep(1)
    g.save('GiftList')
    # Let Perennia finish her walk back to the garden before sneaking up.
    g.wait(0, '0034b6 package=' + FORM + '06c462 .*reason=arrival-complete', 60)
    g.move('focus 0034b6 55 85', 45)
    g.move('sneak')
    g.move('focus 0034b6 55 95')
    g.key('f')
    time.sleep(1)
    g.kill('0034b6', 55)
    g.move('stand')
    time.sleep(1)
    g.save('Perennia')


def matthias(g):
    from oblivion_campaign_map import travel
    g.wait(0, 'Course player AppleWatchExterior ', 180)
    time.sleep(4)
    sheathe(g)
    travel(g, 'Imperial City Talos Plaza District')
    wait_until(g, 0)
    guarded(g, 'draconis')
    g.walk([(20058,61121,3531)])
    house = 'ICTalosPlazaMatthiasDraconisHouse'
    door(g, '02c3b1', house + ' ')
    guarded(g, 'draconis-stairs')
    g.move('sneak')
    pos = g.move('use 037dd5')
    g.wait(pos, 'result=lockpick_prompt ref=' + FORM + '037dd5')
    time.sleep(.7)
    g.x('mousemove', 641, 347, 'click', 1, 'sleep', .46, 'click', 1)
    g.wait(pos, 'result=lockpick_manual_opened ref=' + FORM + '037dd5', 8)
    g.wait(pos, 'Course player ' + house + 'Upstairs ', 60)
    g.move('locate 031000')
    g.move('approach 031000', 35)
    g.move('focus 031000 55 115')
    g.shot('matthias')
    g.key('f')
    time.sleep(1)
    g.kill('031000', 55, reach=115)
    g.move('stand')
    g.walk([(2050,2032,7120), (2220,2040,7120), (2350,2030,7120), (2416,1981,7120)])
    door(g, '037de7', house + ' ')
    guarded(g, 'downstairs')
    door(g, '02c28e', 'ICTalosPlazaDistrict')
    guarded(g, 'north-gate')
    g.walk([(22292,67223,3657)])
    door(g, '02c390', 'ICElvenGardensDistrict')
    g.save('Matthias')


def silencer(g):
    from oblivion_campaign_map import travel
    cell = g.wait(0, r'Course player (CheydinhalSanctuary\w*) ', 180)[1]
    if cell == 'CheydinhalSanctuaryQuarters':
        # A returning Telaendril can meet us in the corridor beyond the beds.
        location = g.wait(0, r'Course player CheydinhalSanctuaryQuarters \([-.0-9]+, ([-.0-9]+), ')
        if float(location[1]) < -300:
            g.walk([(1420,-975,6257), (1630,-710,6257)])
        leave_sanctuary(g)
    else:
        height = g.wait(0, r'Course player CheydinhalSanctuary .*?, .*?, ([0-9.]+)')[1]
        if float(height) > 6320:
            g.walk([(3640,877,6384)])
            guarded(g, 'office-return')
        else:
            guarded(g, 'well-exit')
        door(g, '026e69', 'CheydinhalExterior')
    travel(g, 'Fort Farragut')
    path(g, 'hollow')
    g.walk([(131333,100392,10920), (131360,100677,10998), (131387,100950,11101),
            (131435,101448,11210), (131740,101354,11267)])
    g.move('vault 131604 101084 11393', 25)
    door(g, '002906', 'FortFarragut ')
    pos = g.move('talk 02fd77', 35)
    g.dialogue(pos, '02fdb3')
    g.key('3')
    g.dialogue(pos, '032bf3')
    g.shot('silencer')
    g.click(988,655)
    g.save('Silencer')


def shadowmere(g):
    g.wait(0, 'Course player FortFarragut ', 180)
    g.walk([(-328,-3232,-142), (-336,-3036,-144)])
    door(g, '094d1b', 'FortFarragutExterior')
    g.move('vault 131657 101528 11262', 25)
    g.walk([(131432,101430,11204), (131387,100950,11101), (131360,100677,10998),
            (131333,100392,10920)])
    g.move('vault 131306 100029 10977', 25)
    path(g, 'shadowmere')
    g.move('aim 032bf5 75')
    g.shot('shadowmere')
    g.save('RedEyes')


def hero_hill(g):
    g.wait(0, 'Course player FortFarragutExterior', 180)
    path(g, 'hero-hill')
    g.save('Hollow')


def rock(g):
    g.wait(0, 'Course player HeroHill ', 180)
    time.sleep(3)
    pos = g.move('aim 031b43 14')
    # Let the interaction ray catch up with the final camera rotation.
    time.sleep(.8)
    g.key('space')
    g.wait(pos, 'kind=loot result=opened ref=' + FORM + '031b43')
    time.sleep(.8)
    g.shot('hollow-rock')
    g.click(1000,638)
    g.wait(pos, 'setstage quest=' + FORM + '007bf2 stage=10')
    time.sleep(1)
    g.save('Leafrot')


def trek(g, name):
    g.wait(0, 'Course player ', 180)
    import math
    points = json.loads((DRIVER / 'paths.json').read_text())[name]
    for i, point in enumerate(points):
        # Tight turns around rocks need the same precision as interior paths.
        tight = name == 'Camp' and i + 1 < len(points) and math.dist(point, points[i + 1]) < 275
        action = 'step ' if tight else 'trek '
        # At swimming speed the nine-second trek fallback steers back to shore.
        if name == 'River' and point[2] == -100:
            action = 'step '
        if name == 'Farm' and i in (18, 19):
            action = 'vault '
        if name == 'Valley':
            defend_crossing(g, point, action)
        else:
            g.move(action + ' '.join(map(str, point)), 24)
    g.shot(name.lower())
    g.save(name)


def waterside(g):
    from oblivion_campaign_map import travel
    g.wait(0, 'Course player ICElvenGardensDistrict', 180)
    time.sleep(4)
    sheathe(g)
    travel(g, 'Black Waterside Stables')
    trek(g, 'Waterside')


def sibylla(g):
    g.wait(0, 'Course player MuckValleyCavernExterior', 180)
    g.walk([(95905,63934,3205), (96022,63703,3304), (96134,63475,3404)])
    door(g, '01570d', 'MuckValleyCavern ')
    pos = g.mark()
    path(g, 'rat-run')
    death = 'actor=' + FORM + '031002 killer=dynamic:player'
    if death not in g.since(pos):
        g.move('aim 031002 55')
        g.move('approach 031002', 30)
        sheathe(g)
        g.key('f')
        time.sleep(1)
        g.kill('031002', 55, reach=112)
    g.wait(pos, death)
    g.save('Sibylla')


def five_riders(g):
    from oblivion_campaign_map import travel
    g.wait(0, 'Course player MuckValleyCavern ', 180)
    points = json.loads((DRIVER / 'paths.json').read_text())['rat-run']
    g.walk(reversed(points[:-1]))
    g.walk([(-2941,-1529,1030)])
    door(g, '0155f3', 'MuckValleyCavernExterior')
    sheathe(g)
    travel(g, 'Five Riders Stables')
    g.shot('riders')
    g.save('FiveRiders')


def niben(g):
    g.wait(0, 'Course player LeyawiinStables', 180)
    time.sleep(4)
    wait_until(g, 6)
    trek(g, 'Niben')


def andreas(g):
    g.wait(0, 'Course player TheDrunkenDragonExterior', 180)
    door(g, '031387', 'TheDrunkenDragonInn ')
    sheathe(g)
    g.walk([(-37,-134,0), (71,-5,0), (157,8,1), (396,60,1), (425,139,1)])
    pos = g.move('aim 031025 117')
    g.key('space')
    g.dialogue(pos, '002dd4')
    g.shot('andreas')
    g.key('2')
    g.dialogue(pos, '002dd6')
    g.shot('reply')
    g.click(988,655)
    g.walk([(189,-35,1)])
    g.wait(pos, 'melee hit committed: actor=' + FORM + '031025 .*victim=dynamic:player')
    g.key('f')
    time.sleep(1)
    g.kill('031025', 55, reach=105)
    time.sleep(1)
    g.save('Andreas')


def sisters(g):
    from oblivion_campaign_map import travel
    g.wait(0, 'Course player TheDrunkenDragonInn ', 180)
    sheathe(g)
    guarded(g, 'dragon-exit')
    pos = g.mark()
    door(g, '031389', 'TheDrunkenDragonExterior')
    # The mudcrabs and scamps can follow Bendu up the road at different speeds.
    heights = {'06de01': 32, '06de04': 32, '18ada0': 42, '18ada1': 42}
    hit = re.compile('melee hit committed: actor=' + FORM + '(' + '|'.join(heights) + ') .*victim=dynamic:player')
    for point in (None, (127791,-89611,6219), (127777,-89815,6169), (127658,-90026,6085)):
        if point:
            g.move('trek ' + ' '.join(map(str, point)), interrupt=hit)
        time.sleep(4 if point else 5)
        for _ in range(len(heights)):
            attack = hit.search(g.since(pos))
            if not attack:
                break
            stance = g.move('stance')
            if g.wait(stance, r'Course drawn (true|false)')[1] == 'false':
                g.key('f')
                time.sleep(1)
            g.kill(attack[1], heights[attack[1]], reach=110)
            pos = g.mark()
            time.sleep(2)
    sheathe(g)
    travel(g, 'Leyawiin - Castle')
    guarded(g, 'three-sisters')
    g.move('aim 033e33 90')
    g.shot('sisters')
    door(g, '033e33', 'LeyawiinThreeSistersInn ')
    # Step clear of the landing before saving, even if the door spawned us farther back.
    g.walk([(0,-361,1)])
    g.save('Sisters')


def caelia(g):
    g.wait(0, 'Course player LeyawiinThreeSistersInn ', 180)
    guarded(g, 'caelia-stairs')
    wait_until(g, 10)
    door(g, '03850e', 'LeyawiinThreeSistersInnRoom01 ')
    pos = g.move('locate 04f130')
    g.wait(pos, 'Course location LeyawiinThreeSistersInnRoom01 ')
    pos = g.move('talk 04f130')
    g.dialogue(pos, '002dd9')
    g.key('2')
    g.dialogue(pos, '002dda')
    g.shot('caelia')
    g.click(988,655)
    time.sleep(1)
    g.move('sneak')
    g.move('focus 04f130 57 94')
    sheathe(g)
    g.key('f')
    time.sleep(1)
    g.kill('04f130', 57)
    g.move('stand')
    g.wait(pos, 'setstage quest=' + FORM + '03005f stage=30')
    g.save('Caelia')


def defend_leyawiin(g, *, bow_equipped=False, restore_rose=False):
    # Cingor can remain in combat across an overnight stay at the inn.
    if FORM + '0359bd' in pursuers_on_load(g):
        # An ambush can start while equipping Shadowhunt at the pond.
        if bow_equipped:
            equip_weapon(g, 'Silver Dagger')
        g.move('approach 0359bd', 110)
        g.key('f')
        time.sleep(1)
        g.kill('0359bd', 55, reach=120)
        time.sleep(2)
        sheathe(g)
        if bow_equipped:
            equip_weapon(g, 'Shadowhunt')
            if restore_rose:
                equip_weapon(g, 'Rose of Sithis', ammo=True)


def well(g):
    from oblivion_campaign_map import travel
    g.wait(0, 'Course player LeyawiinThreeSistersInnRoom01 ', 180)
    sheathe(g)
    # Leave after dark to avoid combat outside the inn.
    wait_until(g, 1)
    door(g, '03850f', 'LeyawiinThreeSistersInn ')
    stairs = json.loads((DRIVER / 'paths.json').read_text())['caelia-stairs']
    g.walk(reversed(stairs[2:]))
    # Pass east of the late-night patron between the stairs and the door.
    g.walk([(12,-65,0), (23,-236,0), (12,-434,2)])
    door(g, '03850b', 'LeyawiinCathedral')
    defend_leyawiin(g)
    travel(g, 'Castle Skingrad')
    door(g, '0288f5', 'SkingradCastleCourtyard')
    g.walk([(1593,871,1010), (1376,740,1018), (1102,832,1052), (1080,737,1050)])
    g.save('Well')
    pos = g.move('aim 031001 25')
    g.key('space')
    g.wait(pos, 'kind=loot result=opened ref=' + FORM + '031001')
    time.sleep(.8)
    g.shot('well')
    g.click(1000,638)
    g.wait(pos, 'setstage quest=' + FORM + '02ff1e stage=10')
    time.sleep(1)
    g.save('Vows')


def duel(g):
    from oblivion_campaign_map import travel
    g.wait(0, 'Course player SkingradCastleCourtyard', 180)
    g.walk([(1102,832,1052), (1376,740,1018), (1593,871,1010)])
    door(g, '01c83f', ' ')
    travel(g, 'Bruma East Gate')
    guarded(g, 'jghasta')
    door(g, '0303fe', 'BrumaJGhastasHouse ')
    guarded(g, 'jghasta-trapdoor')
    # J'Ghasta can start talking before the first player update downstairs.
    g.save('Training')
    greeting = re.compile('Native dialogue menu: .*info=' + FORM + '05178e')
    pos = g.move('use 0661cb')
    g.wait(pos, 'result=teleport ref=' + FORM + '0661cb')
    g.wait(pos, 'Course player BrumaJGhastasHouseTrainingRoom|' + greeting.pattern, 90)
    for point in ('1410 1661 6962', '1634 1664 6846', '2008 1729 6836'):
        if greeting.search(g.since(pos)):
            break
        g.move('step ' + point, interrupt=greeting)
    g.dialogue(pos, '05178e')
    g.key('2')
    g.dialogue(pos, '05179c')
    g.shot('duel')
    g.click(988,655)
    g.wait(pos, 'melee hit committed: actor=' + FORM + '030149 .*victim=dynamic:player')
    sheathe(g)
    g.key('f')
    time.sleep(1)
    g.kill('030149', 65, reach=100)
    time.sleep(1)
    g.save('Duel')


def waterfront(g):
    from oblivion_campaign_map import travel
    g.wait(0, 'Course player BrumaJGhastasHouseTrainingRoom', 180)
    sheathe(g)
    g.walk([(1410,1661,6962), (1206,1662,6964)])
    door(g, '0661ce', 'BrumaJGhastasHouse ')
    g.walk(reversed(json.loads((DRIVER / 'paths.json').read_text())['jghasta-trapdoor'][:-1]))
    door(g, '03040f', 'BrumaExterior')
    travel(g, 'Imperial City Waterfront')
    g.walk([(17536,44544,295), (17536,44160,310), (17350,43937,482)])
    g.shot('waterfront')
    g.save('Waterfront')


def bridge(g):
    g.wait(0, 'Course player ICWaterfront03', 180)
    g.move('vault 17282 43609 484')
    g.walk([(17021,43418,292)])
    for point in json.loads((DRIVER / 'paths.json').read_text())['swim-south']:
        g.move('trek ' + ' '.join(map(str, point)), 35)
    g.walk([(16978,27254,26), (16986,27070,18)])
    g.save('Bridge')
    pos = g.move('aim 0191f4 12')
    g.key('space')
    g.wait(pos, 'kind=loot result=opened ref=' + FORM + '0191f4')
    time.sleep(.8)
    g.shot('bridge')
    g.click(1000,638)
    g.wait(pos, 'setstage quest=' + FORM + '02ff20 stage=10')
    time.sleep(1)
    g.save('Justice')


def mine(g):
    from oblivion_campaign_map import travel
    g.wait(0, 'Course player PellGateExterior04', 180)
    time.sleep(4)
    # A bandit can follow the swim to the bridge and prevent travel.
    if FORM + '18a572' in pursuers_on_load(g):
        pos = g.move('blocker 18a572 1600')
        if g.wait(pos, r'Course blocked (true|false)')[1] == 'true':
            g.kill('18a572', 52, reach=115, counter=True)
            time.sleep(2)
            sheathe(g)
            g.move('trek 16986 27070 18', 35)
    travel(g, 'Bay Roan Stables')
    pos = g.mark()
    for point in json.loads((DRIVER / 'paths.json').read_text())['mine-trail']:
        g.move('trek ' + ' '.join(map(str, point)), 30)
    g.walk([(67946,-21525,735), (67965,-21397,661)])
    # A slow pursuer can prevent waiting well before its first hit.
    try:
        g.wait(pos, 'melee hit committed: actor=' + FORM + '18adf6 .*victim=dynamic:player', 35)
    except TimeoutError:
        pass
    else:
        sheathe(g)
        g.key('f')
        time.sleep(1)
        g.kill('18adf6', 40, reach=106)
        time.sleep(2)
        sheathe(g)
    wait_until(g, 6)
    g.walk([(67988,-21317,584)])
    door(g, '01752d', 'FloodedMine ')
    time.sleep(4)
    g.shot('mine')
    g.save('Mine')


def shaleez(g):
    g.wait(0, 'Course player FloodedMine ', 180)
    sheathe(g)
    guarded(g, 'shallows')
    for point in ('1000 328 -90', '1033 1264 -192', '1488 1240 -224', '1755 1154 -162'):
        g.move('dive ' + point)
    guarded(g, 'campfire')
    g.move('sneak')
    g.move('aim 03018f 58')
    g.shot('shaleez')
    # Shaleez can already be standing between Bendu and the campfire.
    for x, z in ((3860, 153), (4041, 160)):
        pos = g.move('locate 03018f')
        target = g.wait(pos, r'Course location FloodedMine \(([-.0-9]+),')
        if float(target[1]) < x + 80:
            break
        g.move(f'step {x} 1674 {z}')
    else:
        # The north side of the fire is screened by a timber support.
        if float(target[1]) > 4250:
            g.walk([(4057,1757,162), (4066,1846,158), (4227,1889,158)])
    g.move('focus 03018f 58 94')
    g.key('f')
    time.sleep(1)
    g.kill('03018f', 58)
    g.move('stand')
    time.sleep(1)
    g.save('Shaleez')


def leave_mine(g):
    from oblivion_campaign_map import travel
    g.wait(0, 'Course player FloodedMine ', 180)
    sheathe(g)
    guarded(g, 'leave-fire')
    for point in ('1755 1154 -162', '1488 1240 -224', '1033 1264 -192', '1022 742 -182'):
        g.move('dive ' + point)
    guarded(g, 'leave-mine')
    door(g, '015e4f', 'FloodedMineExterior')
    travel(g, 'Blankenmarch')
    g.shot('return')
    g.save('BlankenmarchReturn')


def coffin(g):
    g.wait(0, 'Course player ', 180)
    guarded(g, 'coffin')
    g.save('Coffin')
    pos = g.move('aim 01922a -20')
    g.key('space')
    g.wait(pos, 'kind=loot result=opened ref=' + FORM + '01922a')
    time.sleep(.8)
    g.shot('coffin')
    g.click(1000,638)
    g.wait(pos, 'setstage quest=' + FORM + '02ff22 stage=10')
    time.sleep(1)
    g.save('Honor')


def days_to_fredas(clock):
    # TES4 package schedules use Gregorian weekdays and zero-based months.
    today = date(clock['year'], clock['month'] + 1, clock['day'])
    return (4 - today.weekday()) % 7


def wait_for_fredas(g):
    # A travel package can still be active a day late. Use the calendar at
    # Olav's, recorded by the automatic save immediately before waiting.
    pos = g.move('clock')
    hour = int(g.wait(pos, r'Course hour (\d+)')[1])
    g.rest((17 - hour) % 24 or 1)
    save = next(e for e in map(json.loads, reversed((g.out / 'events.jsonl').read_text().splitlines()))
                if e['event'] == 'save-complete' and e['save'].endswith('/Autosave.omwsave'))
    clock = json.loads((g.out / save['live']).read_text())['clock']
    days = (days_to_fredas(clock) - int(hour > 17)) % 7
    for _ in range(days):
        g.rest(24)


def olavs(g):
    from oblivion_campaign_map import travel
    g.wait(0, 'Course player FortRedmanExterior', 180)
    # The bandit can catch us several seconds after the last mudcrab.
    pursuers = ('06de04', '06de09', '12f668', '0c46cf')
    hit = re.compile('melee hit committed: actor=' + FORM + '(' + '|'.join(pursuers) + ') .*victim=dynamic:player')
    def retaliate(attack):
        stance = g.move('stance')
        if g.wait(stance, r'Course drawn (true|false)')[1] == 'false':
            g.key('f')
            time.sleep(1)
        g.kill(attack[1], 55 if attack[1] == '0c46cf' else 30, reach=110)

    for attempt in range(len(pursuers)):
        pos = g.mark() if attempt else 0
        try:
            attack = g.wait(pos, hit, 15)
        except TimeoutError:
            break
        retaliate(attack)
    # The last mudcrab may wait in the shallows until we cross the water.
    for point in json.loads((DRIVER / 'paths.json').read_text())['leave-redman']:
        pos = g.move('step ' + ' '.join(map(str, point)), interrupt=hit)
        attack = hit.search(g.since(pos))
        if attack:
            retaliate(attack)
            g.walk([point])
    sheathe(g)
    travel(g, 'Bruma East Gate')
    pos = g.move('talk 030400', 60)
    g.wait(pos, 'result=teleport ref=' + FORM + '030400')
    g.wait(pos, 'Course player BrumaOlavsTapAndTack ', 90)
    wait_for_fredas(g)
    pos = g.move('locate 0359c4')
    if 'Course location BrumaOlavsTapAndTack ' in g.since(pos):
        g.move('aim 0359c4 60')
    g.shot('fredas')
    g.save('Fredas')


def alval(g):
    from oblivion_campaign_map import travel
    g.wait(0, 'Course player BrumaOlavsTapAndTack', 180)
    time.sleep(4)
    # Leave directly from the Fredas stakeout to reach Leyawiin before Alval.
    door(g, '03037c', 'BrumaExterior')
    travel(g, 'Leyawiin - Castle')
    guarded(g, 'uvani')
    repel_cingor(g)
    g.move('sneak')
    door(g, '033e24', 'LeyawiinAlvalUvanisHouse')
    g.move('stand')
    wait_until(g, 17)
    g.move('sneak')
    house = 'LeyawiinAlvalUvanisHouse'
    upstairs = house + '2ndFloor'
    location = g.wait(g.move('locate 0359c4'), r'Course location (\w*) ')[1]
    if location not in (house, upstairs):
        door(g, '033e12', 'LeyawiinExterior15')
        location = g.wait(g.move('locate 0359c4'), r'Course location (\w*) ')[1]
        if location in (house, upstairs):
            # Alval can pass us at the door on his way to dinner.
            door(g, '033e24', house)
    if location == 'LeyawiinExterior14':
        g.move('stand')
        guarded(g, 'uvani-cathedral')
        g.move('approach 0359c4', 45)
        g.move('sneak')
    elif location == 'LeyawiinExterior24':
        g.move('stand')
        travel(g, 'Leyawiin - West Gate')
        g.move('sneak')
    elif location not in ('LeyawiinExterior15', house, upstairs):
        raise RuntimeError(f'Alval left Leyawiin: {location}')
    if location == upstairs:
        stairs = [(47,-99,4), (66,55,2), (189,132,0), (193,328,54), (-15,338,172),
                  (-194,333,242), (-197,142,286), (-234,49,286)]
        g.move('stand')
        g.walk(stairs)
        g.move('sneak')
        pos = g.move('use 03ac85')
        g.wait(pos, 'result=lockpick_prompt ref=' + FORM + '03ac85')
        time.sleep(.7)
        g.x('mousemove', 641, 347, 'click', 1, 'sleep', .46, 'click', 1)
        g.wait(pos, 'result=lockpick_manual_opened ref=' + FORM + '03ac85', 8)
        g.wait(pos, 'Course player ' + upstairs + ' ', 60)
    elif location == house:
        aisle = [(-141,-94,0), (-267,6,0), (-432,15,0), (-590,22,0), (-725,19,0), (-747,-187,0)]
        g.move('stand')
        g.walk(aisle[:-1])
        g.move('sneak')
        g.walk(aisle[-1:])
    g.move('focus 0359c4 62 96')
    g.shot('alval')
    sheathe(g)
    g.key('f')
    time.sleep(1)
    g.kill('0359c4', 62, reach=96)
    if location in (house, upstairs):
        if location == upstairs:
            door(g, '03e1c9', house + ' ')
        g.move('stand')
        route = stairs if location == upstairs else aisle
        g.walk(list(reversed(route)) + [(-32,-218,0)])
        sheathe(g)
        g.move('sneak')
        door(g, '033e12', 'LeyawiinExterior15')
    g.move('stand')
    time.sleep(1)
    g.save('Alval')


def stump(g):
    from oblivion_campaign_map import travel
    g.wait(0, 'Course player LeyawiinExterior(14|15|24)', 180)
    time.sleep(4)
    sheathe(g)
    defend_leyawiin(g)
    travel(g, 'Imperial City Market District')
    g.move('approach 01c5cf', 90)
    g.save('Stump')
    pos = g.move('aim 01c5cf 25')
    g.key('space')
    g.wait(pos, 'kind=loot result=opened ref=' + FORM + '01c5cf')
    time.sleep(.8)
    g.shot('stump')
    g.click(1000,638)
    g.wait(pos, 'setstage quest=' + FORM + '02ff24 stage=10')
    time.sleep(1)
    g.save('Cold')


def wildeye(g):
    from oblivion_campaign_map import travel
    g.wait(0, 'Course player ICMarketDistrict04', 180)
    time.sleep(4)
    travel(g, 'Wildeye Stables')
    wait_until(g, 6)
    trek(g, 'Wildeye')


def gnoll_trail(g, name):
    g.wait(0, 'Course player ', 180)
    hit = re.compile('melee hit committed: actor=' + FORM + '(18ae25|18ae23) .*victim=dynamic:player')
    pos = 0
    for point in json.loads((DRIVER / 'paths.json').read_text())[name]:
        command = 'trek ' + ' '.join(map(str, point))
        g.move(command, 25, interrupt=hit)
        attack = hit.search(g.since(pos))
        if attack:
            sheathe(g)
            g.key('f')
            time.sleep(1)
            g.kill(attack[1], 42, reach=105)
            g.move(command, 25)
            sheathe(g)
        pos = g.mark()
    g.shot(name.lower())
    g.save(name)


def havilstein(g):
    g.wait(0, 'Course player GnollMountain', 180)
    g.move('sneak')
    g.move('aim 188f44 65')
    g.shot('havilstein')
    stance = g.move('stance')
    if g.wait(stance, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
        time.sleep(1)
    g.kill('066a0e', 32, reach=106)
    g.move('stand')
    # Havilstein can wait on the far side of his tent.
    g.move('approach 188f44', 45)
    g.kill('188f44', 60, attempts=24, reach=100)
    time.sleep(2)
    g.save('Havilstein')


def southbound(g):
    from oblivion_campaign_map import travel
    g.wait(0, 'Course player GnollMountain', 180)
    time.sleep(4)
    # A scamp can follow the player into Havilstein's camp.
    if FORM + '18ae25' in pursuers_on_load(g):
        g.kill('18ae25', 45, reach=115, counter=True)
        time.sleep(1.5)
    sheathe(g)
    travel(g, 'Muck Valley Cavern')
    trek(g, 'Southbound')


def arch(g):
    g.wait(0, 'Course player ', 180)
    points = json.loads((DRIVER / 'paths.json').read_text())['Arch']
    for point in points[:11]:
        g.move('trek ' + ' '.join(map(str, point)), 30)
    g.walk(points[11:])
    g.move('aim 0175a8 68')
    g.shot('arch')
    g.save('Arch')


def waterline(g):
    g.wait(0, 'Course player NornalExterior', 180)
    door(g, '0175a8', 'Nornal ')
    guarded(g, 'nornal')
    g.shot('waterline')
    g.save('Waterline')


def submerged(g):
    g.wait(0, 'Course player Nornal ', 180)
    g.walk([(-2880,-28,-95)])
    g.move('dive -3585 -31 -310')
    pos = g.move('aim 025d59 20')
    g.key('space')
    g.wait(pos, 'result=lockpick_prompt ref=' + FORM + '025d59')
    time.sleep(.7)
    g.shot('pins')
    for x, delay in [(566, .46), (641, .55), (716, .46)]:
        g.x('mousemove', x, 347, 'click', 1, 'sleep', delay, 'click', 1)
        time.sleep(.45)
    g.wait(pos, 'result=lockpick_manual_opened ref=' + FORM + '025d59', 4)
    g.walk([(-3310,-32,-70)])
    time.sleep(3)
    g.save('OpenGate')
    g.move('dive -3570 -33 -289')
    g.move('dive -3980 -37 -285')
    pos = g.move('aim 01755b -12')
    g.key('space')
    g.wait(pos, 'kind=loot result=opened ref=' + FORM + '01755b')
    time.sleep(.7)
    g.shot('sunken')
    g.click(1000,638)
    g.wait(pos, 'setstage quest=' + FORM + '02ff26 stage=10')
    g.move('dive -3530 -31 -255')
    g.walk([(-3310,-31,-70)])
    g.save('Kiss')
    g.move('dive -2950 -31 -240')
    g.walk([(-2690,-33,-32)])
    time.sleep(3)
    g.save('Dry')


def lady(g):
    from oblivion_campaign_map import travel
    g.wait(0, 'Course player Nornal ', 180)
    g.walk(reversed(json.loads((DRIVER / 'paths.json').read_text())['nornal']))
    door(g, '01665a', 'NornalExterior')
    # Reach the statue after the evening meal, while Ungolim is still there.
    wait_until(g, 13)
    travel(g, 'Bravil')
    guarded(g, 'lady')
    # Ungolim can strafe across the northern cell boundary while shooting.
    # Move back towards the statue so he retreats further into the plaza.
    for attempt in range(30):
        pos = g.move('locate 03630c')
        loc = g.wait(pos, r'Course location (\w+) \([-.0-9]+, ([-.0-9]+),')
        if loc[1] == 'BravilPlaza' and float(loc[2]) < -32830:
            break
        if attempt == 0:
            g.walk([(64870,-33975,577), (64875,-33515,590)])
        time.sleep(1)
    else:
        raise TimeoutError('Ungolim did not enter the plaza')
    g.move('aim 03630c 70')
    g.shot('lady')
    g.save('Lady')


def ungolim(g):
    g.wait(0, 'Course player BravilPlaza', 180)
    pos = g.mark()
    g.walk([(64870,-33975,577), (64875,-33515,590)])
    stance = g.move('stance')
    if g.wait(stance, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
        time.sleep(1)
    g.kill('03630c', 60, reach=105)
    g.dialogue(pos, '036305')
    g.shot('lucien')
    g.key('1')
    g.dialogue(pos, '0262d5')
    g.key('3')
    g.dialogue(pos, '0262da')
    g.shot('speaker')
    g.click(988,655)
    time.sleep(1)
    if 'Native dialogue menu: actor=' + FORM + '0034b0 info=' + FORM + '03630e' in g.since(pos):
        g.click(988,655)
    g.save('Lead')


def enilroth(g):
    from oblivion_campaign_map import travel
    g.wait(0, 'Course player BravilPlaza', 180)
    time.sleep(4)
    sheathe(g)
    travel(g, 'Anvil Main Gate')
    pos = g.mark()
    guarded(g, 'barrel')
    g.move('sneak')
    g.walk([(-186132,-27692,212)])
    g.move('aim 0262ce 72')
    g.wait(pos, 'package-delivery source=' + FORM + '03630b destination=' + FORM + '0262ce item=' +
           FORM + '00396b count=1', 240)
    g.save('Delivered')
    g.shot('delivery')
    g.move('stand')
    pos = g.move('talk 03630b', 40)
    g.dialogue(pos, '03630f')
    g.key('1')
    g.dialogue(pos, '05402e')
    g.shot('testimony')
    g.click(988,655)
    time.sleep(1)
    g.save('Testimony')


def lighthouse_route(x, y):
    import math
    # Follow the shorter side of the gallery around the beacon. Stop one
    # waypoint short so the keeper himself cannot block the last step.
    ring = [(-195631,-38374,2521), (-195450,-38374,2521), (-195327,-38213,2521),
            (-195351,-38031,2521), (-195493,-37914,2521), (-195671,-37945,2521),
            (-195774,-38061,2521), (-195783,-38252,2521)]
    index = min(range(len(ring)), key=lambda i: math.dist(ring[i][:2], (x, y)))
    if index > len(ring) // 2:
        return ring[:0:-1][:len(ring) - index - 1]
    return ring[1:index]


def keeper(g):
    g.wait(0, 'Course player AnvilArenaCenter', 180)
    # Set out for the docks when Ulfgar starts his lighthouse watch.
    # Waiting at the beacon instead can leave him en route to morning worship.
    time.sleep(4)
    wait_until(g, 19)
    guarded(g, 'docks')
    door(g, '006b97', 'AnvilDockGate')
    guarded(g, 'beacon')
    g.move('aim 035d3b 350')
    g.shot('beacon')
    g.walk([(-196554,-37645,896)])
    door(g, '035d3b', 'AnvilUlfgarFogEyesHouse')
    guarded(g, 'keepersHouse')
    door(g, '035db6', 'AnvilLighthouse ')
    guarded(g, 'spiral')
    door(g, '035dbd', 'AnvilLighthouseUpperRoom')
    guarded(g, 'lantern')
    door(g, '0096c8', 'AnvilExteriorLighthouse ')
    pos = g.move('locate 00bc82')
    location = g.wait(pos, r'Course location AnvilExteriorLighthouse \(([-.0-9]+), ([-.0-9]+)')
    gallery = lighthouse_route(float(location[1]), float(location[2]))
    g.walk(gallery)
    pos = g.move('use 00bc82', 50)
    g.dialogue(pos, '054032')
    g.key('1')
    g.dialogue(pos, '054034')
    g.key('2')
    g.dialogue(pos, '054037')
    g.shot('keeper')
    g.click(988,655)
    g.wait(pos, 'setstage quest=' + FORM + '030060 stage=25')
    if gallery:
        g.walk(reversed(gallery))
        g.walk([(-195631,-38374,2521)])
    g.save('Keeper')


def basement(g):
    g.wait(0, 'Course player AnvilExteriorLighthouse ', 180)
    paths = json.loads((DRIVER / 'paths.json').read_text())
    door(g, '035dbe', 'AnvilLighthouseUpperRoom')
    g.walk(reversed(paths['lantern']))
    door(g, '00967f', 'AnvilLighthouse ')
    g.walk(reversed(paths['spiral']))
    door(g, '00967d', 'AnvilUlfgarFogEyesHouse')
    g.walk([(-174,141,24)])
    door(g, '035db4', 'AnvilExteriorLighthouse ')
    guarded(g, 'cellarEntry')
    g.move('aim 053f1f 0')
    g.shot('entry')
    pos = g.mark()
    door(g, '053f1f', 'AnvilLighthouseBasement')
    g.wait(pos, 'setstage quest=' + FORM + '030060 stage=26')
    g.save('Basement')


def diary(g):
    g.wait(0, 'Course player AnvilLighthouseBasement', 180)
    guarded(g, 'innerDoor')
    g.walk([(-150,962,-57)])
    pos = g.move('use 083913')
    g.wait(pos, 'result=lockpick_prompt ref=' + FORM + '083913')
    time.sleep(.7)
    g.shot('pins')
    for x, delay in [(566, .46), (641, .55), (716, .46)]:
        g.x('mousemove', x, 347, 'click', 1, 'sleep', delay, 'click', 1)
        time.sleep(.5)
    g.wait(pos, 'result=animated ref=' + FORM + '083913', 5)
    time.sleep(2)
    attack = re.compile('melee hit committed: actor=' + FORM + '18afcf .*victim=dynamic:player')
    g.move('sneak')
    for step in ('step -268 957 -57', 'step -358 959 -57'):
        if not attack.search(g.since(pos)):
            g.move(step, interrupt=attack)
        if attack.search(g.since(pos)):
            g.move('stand')
            g.kill('18afcf', 32)
            time.sleep(2)
            sheathe(g)
            pos = g.move('sneak')
            g.move(step)
    g.move('focus 003969 5')
    g.shot('desk')
    pos = g.move('aim 003969 0')
    g.key('space')
    g.wait(pos, 'kind=read result=read ref=' + FORM + '003969')
    time.sleep(.7)
    g.shot('diary')
    g.x('mousemove', 744,602, 'click', '--repeat', 5, '--delay', 650, 1)
    g.wait(pos, 'native book page: .*first=11 pages=11')
    g.shot('lastpage')
    g.click(336,602)
    g.wait(pos, 'kind=take result=taken ref=' + FORM + '003969')
    g.wait(pos, 'setstage quest=' + FORM + '030060 stage=30')
    g.move('stand')
    g.save('Diary')


def speaker(g):
    from oblivion_campaign_map import travel
    g.wait(0, 'Course player AnvilLighthouseBasement', 180)
    guarded(g, 'escapeCellar')
    door(g, '053f1d', 'AnvilExteriorLighthouse ')
    time.sleep(3)
    travel(g, 'Applewatch')
    g.walk([(6058,150231,26890),(5841,150183,26932),(5688,150127,26972)])
    pos = g.move('use 031415')
    g.dialogue(pos, '00566f')
    g.shot('speaker')
    g.click(939,410)
    g.dialogue(pos, '005676')
    g.shot('lucien')
    g.click(988,655)
    g.wait(pos, 'Course player ApplewatchInterior')
    g.save('Speaker')


def ritual(g):
    g.wait(0, 'Course player ApplewatchInterior', 180)
    time.sleep(4)
    dress(g, ('blackhandrobe', 'blackhandhood'), (283, 241, 325, 199, 367, 157, 409))
    wait_until(g, 0)
    g.walk([(156,-324,-156)])
    g.move('focus 003987 63')
    g.shot('midnight')
    pos = g.move('talk 003987')
    g.dialogue(pos, '005670')
    g.shot('topics')
    g.click(939,433)
    g.dialogue(pos, '00567a')
    g.key('2')
    g.dialogue(pos, '00567c')
    g.shot('ritual')
    g.click(988,655)
    g.wait(pos, 'moveto ref=' + FORM + '003988 marker=' + FORM + '005680', 90)
    g.save('Ritual')


def crypt(g):
    g.wait(0, 'Native dialogue menu: .*info=' + FORM + '00566e', 240)
    time.sleep(1)
    g.shot('prayer')
    g.click(988,655)
    g.move('aim 0148eb 140')
    g.wait(0, 'playgroup ref=' + FORM + '0148eb group=equip played=true', 180)
    time.sleep(4)
    g.shot('statue')
    g.wait(0, 'moveto ref=' + FORM + '003988 marker=' + FORM + '0096dc', 100)
    time.sleep(2)
    g.save('Statue')
    g.move('focus 0148ea 5')
    pos = g.move('aim 0148ea 5')
    g.key('space')
    g.wait(pos, 'result=teleport ref=' + FORM + '0148ea')
    g.wait(pos, 'Course player BravilCryptOfTheNightMother', 90)
    g.save('Crypt')


def bellamont(g):
    g.wait(0, 'Course player BravilCryptOfTheNightMother', 180)
    g.move('aim 00922d 72')
    time.sleep(3)
    g.shot('mother')
    g.wait(0, 'say topic=.*info=' + FORM + '0096e3', 180)
    g.move('aim 00398b 70')
    g.shot('betrayal')
    for victim in ('003989', '003988'):
        g.wait(0, 'actor=' + FORM + victim + ' killer=' + FORM + '00398b', 60)
    time.sleep(1)
    g.wait(0, 'startcombat actor=' + FORM + '003987', 45)
    # Combat controls are disabled during the confession.
    pos = g.move('stance')
    if g.wait(pos, r'Course drawn (true|false)')[1] == 'false':
        g.key('f')
        g.wait(g.move('stance'), 'Course drawn true', 3)
    g.save('Betrayal')
    pos = g.mark()
    g.kill('00398b', 60)
    g.wait(pos, 'setstage quest=' + FORM + '030062 stage=40')
    g.save('Defeat')


def listener(g):
    g.wait(0, 'Native dialogue menu: .*info=' + FORM + '009c7b', 240)
    time.sleep(1)
    g.shot('mother')
    for key, info in [('1', '09078f'), ('1', '090792'), ('2', '090796')]:
        g.key(key)
        g.dialogue(0, info)
    g.shot('named')
    g.click(988,655)
    g.wait(0, 'Course player BravilCryptOfTheNightMother')
    g.save('Named')
    g.move('focus 00922d 68')
    pos = g.move('talk 00922d')
    g.dialogue(pos, '090799')
    g.key('2')
    g.dialogue(pos, '09079b')
    g.shot('blade')
    g.click(988,655)
    g.wait(pos, 'Course player CheydinhalSanctuary ', 100)
    g.save('Listener')
    g.move('focus 003987 68')
    pos = g.move('talk 003987')
    g.dialogue(pos, '009c7c')
    g.shot('guidance')
    g.click(988,655)
    time.sleep(1)
    g.save('Whispers')


def petition(g):
    from oblivion_campaign_map import travel
    g.wait(0, 'Course player CheydinhalSanctuary ', 180)
    guarded(g, 'leaveArquen')
    door(g, '026e69', 'CheydinhalExterior')
    time.sleep(3)
    travel(g, 'Bravil')
    guarded(g, 'petition')
    g.move('focus 06bd12 122')
    pos = g.move('aim 06bd12 175')
    g.key('space')
    for topic in ('086708', '086707', '086706', '086705'):
        g.wait(pos, 'say topic=' + FORM + topic + ' info=', 60)
        if topic == '086708':
            g.move('aim 06bd12 320')
        if topic == '086706':
            g.shot('petition')
    time.sleep(2)
    g.save('Petition')


def stipend(g):
    from oblivion_campaign_map import travel
    g.wait(0, 'Course player BravilPlaza', 180)
    time.sleep(4)
    travel(g, 'Cheydinhal - East Gate')
    path(g, 'well')
    door(g, '01e550', 'CheydinhalSanctuary ')
    guarded(g, 'speakerReturn')
    g.save('Reported')
    pos = g.move('talk 003987', 45)
    g.dialogue(pos, '00a09f')
    g.wait(pos, 'additem owner=dynamic:player:.* item=' + FORM + '00000f count=200')
    g.shot('paid')
    g.click(988,655)
    time.sleep(1)
    g.save('Paid')
    pos = g.move('talk 003987', 45)
    g.dialogue(pos, '00a0a0')
    g.shot('refusal')
    g.click(988,655)
    time.sleep(1)
    g.save('Repeat')


def next_week(g):
    g.wait(0, 'Course player CheydinhalSanctuary ', 180)
    time.sleep(4)
    for _ in range(6):
        g.rest(24)
    g.save('DaySix')
    g.rest(24)
    g.shot('week')
    g.save('NextWeek')


def river(g):
    g.wait(0, 'Course player ', 180)
    time.sleep(4)
    # Cross in the dark when a pursuer makes the campsite unsafe.
    pos = g.move('clock')
    hours = (6 - int(g.wait(pos, r'Course hour (\d+)')[1])) % 24
    if hours:
        g.rest(hours, optional=True)
    g.move('vault 147320 -2033 1242', 20)
    trek(g, 'River')


def defend_crossing(g, point, action):
    # An attacker from the bank can still be following us beyond the summit.
    hit = re.compile('melee hit committed: actor=' + FORM + '06de56 .*victim=dynamic:player')
    command = action + ' '.join(map(str, point))
    pos = g.move(command, 24, interrupt=hit)
    if hit.search(g.since(pos)):
        sheathe(g)
        g.key('f')
        time.sleep(1)
        g.kill('06de56', 30)
        if action == 'trek ':
            g.move(command, 24)
        else:
            g.walk([point])


def bank(g):
    g.wait(0, 'Course player ', 180)
    g.walk([(157472,-6432,-100), (157756,-6787,-65), (158015,-7100,67)])
    time.sleep(2)
    discard_spare(g, 'Rusty Iron Cuirass', '0661c1')
    points = json.loads((DRIVER / 'paths.json').read_text())['Bank']
    for i, point in enumerate(points[3:], 3):
        defend_crossing(g, point, 'vault ' if i == 7 else 'step ')
    g.shot('bank')
    g.save('Bank')


def summit(g):
    g.wait(0, 'Course player ', 180)
    # Skirt the outcrop on its east side before turning uphill.
    g.walk([(163816,-11490,797), (163943,-11578,797), (164001,-11631,792),
            (164072,-11781,855), (164099,-11854,851), (164094,-11932,827), (164049,-11991,828)])
    trek(g, 'Summit')


def foothills(g):
    g.wait(0, 'Course player ', 180)
    g.move('vault 160056 -8326 878', 25)
    g.move('vault 160361 -8557 1067', 25)
    trek(g, 'Foothills')


def study(g):
    g.wait(0, 'Course player LeafrotCaveExterior', 180)
    g.walk([(178944,-46464,1408)])
    door(g, '031b41', 'LeafrotCave ')
    g.save('CaveEntrance')
    path(g, 'study')
    path(g, 'journal')
    pos = g.move('aim 03647f 0')
    g.key('space')
    g.wait(pos, 'kind=read result=read ref=' + FORM + '03647f')
    time.sleep(1)
    g.shot('journal')
    g.x('mousemove', 744,602, 'click', '--repeat', 4, '--delay', 550, 1)
    g.shot('hourglass')
    g.click(957,602)
    g.wait(pos, 'setstage quest=' + FORM + '007bf2 stage=20')
    g.save('Discovery')


def inner(g):
    g.wait(0, 'Course player LeafrotCave ', 180)
    g.walk([(-2593,764,1132)])
    path(g, 'inner')
    try:
        g.move('step -1971 -650 1132', 5)
    except TimeoutError:
        # A skeleton can block the narrow doorway without attacking.
        pos = g.move('aim 033d6f 55')
        for _ in range(6):
            g.x('mousedown', 1, 'sleep', '.62', 'mouseup', 1, 'sleep', '.65')
            if 'killer=dynamic:player' in g.since(pos):
                break
        g.move('step -1971 -650 1132')
    door(g, '033d6f', 'LeafrotCave02')
    g.save('InnerCave')


def sands(g):
    g.wait(0, 'Course player LeafrotCave02', 180)
    guarded(g, 'ledge')
    last_y = None
    end = time.monotonic() + 140
    while time.monotonic() < end:
        pos = g.move('locate 036484')
        loc = g.wait(pos, r'Course location LeafrotCave02 \(([-.0-9]+), ([-.0-9]+)')
        x, y = map(float, loc.groups())
        if last_y is not None and abs(x) < 110 and 425 < y < 530 and y > last_y + 5:
            break
        last_y = y
        time.sleep(.24)
    else:
        raise TimeoutError('Celedaen did not pass heading north')
    guarded(g, 'patrol')
    pos = g.move('trail 036484', 35)
    time.sleep(1.6)
    g.x('mousemove', 665,486)
    time.sleep(1)
    g.shot('sands')
    paused = g.mark()
    time.sleep(1.3)
    if 'Course player ' not in g.since(paused):
        g.click(665,486)
        g.click(470,585)
        time.sleep(.6)
        if 'inventory add event: item=' + FORM + '02fb3f' in g.since(pos):
            g.click(1088,639)
    if 'inventory add event: item=' + FORM + '02fb3f' not in g.since(pos):
        # If detected, finish the contract in combat instead of reloading.
        g.move('stand')
        g.move('focus 036484 55 95')
        g.shot('duel')
        g.kill('036484', 55)
    g.wait(pos, 'setstage quest=' + FORM + '007bf2 stage=30')
    g.move('stand')
    g.save('Sands')


def oak(g):
    from oblivion_campaign_map import travel
    g.wait(0, 'Course player LeafrotCave02', 180)
    guarded(g, 'out-hollow')
    door(g, '033d74', 'LeafrotCave ')
    pursuers = pursuers_on_load(g)
    # Either skeleton archer can block the narrow bend on the way back.
    archers = [ref for ref in ('0462c8', '0462c1') if FORM + ref in pursuers]
    if archers:
        route = json.loads((DRIVER / 'paths.json').read_text())['out-leafrot']
        g.walk(route[:3])
        for ref in archers:
            g.move('approach ' + ref, 40)
            g.kill(ref, 52)
        g.move('trek -2667 446 1134', 40)
        g.walk(route[10:])
    else:
        guarded(g, 'out-leafrot')
    door(g, '031b2f', 'LeafrotCaveExterior')
    # A mudcrab from the trail may still prevent travel outside.
    for crab in ('06de9a', '06de54', '06de55'):
        if FORM + crab in pursuers:
            # Combat records can survive all the way from the river bank.
            pos = g.move('blocker ' + crab + ' 6000')
            if g.wait(pos, r'Course blocked (true|false)')[1] != 'true':
                continue
            g.move('approach ' + crab, 120)
            g.kill(crab, 30)
            time.sleep(1.5)  # Finish the swing before putting the blade away.
    sheathe(g)
    travel(g, 'Chorrol South Gate')
    walk_chorrol(g, 'great-oak')
    g.save('Oak')
    pos = g.move('aim 031b44 14')
    g.key('space')
    g.wait(pos, 'kind=loot result=opened ref=' + FORM + '031b44')
    time.sleep(.8)
    g.shot('oak')
    g.click(1000,638)
    g.wait(pos, 'setstage quest=' + FORM + '03005f stage=10')
    time.sleep(1)
    g.save('Kin')


def mountain(g):
    from oblivion_campaign_map import travel
    g.wait(0, 'Course player ChorrolExterior10', 180)
    time.sleep(4)
    # Eugal Belette can ambush us as we take the orders at the Great Oak.
    if FORM + '0234d1' in pursuers_on_load(g):
        g.wait(0, 'melee hit committed: actor=' + FORM + '0234d1 .*victim=dynamic:player', 15)
        if g.wait(g.move('stance'), r'Course drawn (true|false)')[1] == 'false':
            g.key('f')
            time.sleep(1)
        g.kill('0234d1', 55, reach=120, counter=True)
        time.sleep(2)
        sheathe(g)
    travel(g, 'Cloud Ruler Temple')
    trek(g, 'Mountain')


CHAPTERS = {
    'recruitment': (recruit, ['Observed', 'Knife']),
    'road': (inn, ['Bruma', 'Road', 'Inn']),
    'rufio': (rufio, ['Rufio', 'Password']),
    'sanctuary': (sanctuary, ['AbandonedHouse', 'BlackDoor', 'Welcomed']),
    'family': (family, ['Contract']),
    'boarding': (boarding, ['Stowaway']),
    'captain': (captain, ['Escape']),
    'report': (report, ['Band']),
    'offer': (accident_offer, ['Baenlin']),
    'cellar': (cellar, ['Cellar']),
    'accident': (accident, ['Accident']),
    'sufferthorn': (sufferthorn, ['Sufferthorn', 'SewerKey']),
    'drain': (prison_sewer, ['Tunnels']),
    'sewers': (sewers, ['LastSewer']),
    'crossing': (crossing, ['Dungeon']),
    'prison': (prison, ['Cells']),
    'dreth': (dreth, ['Dreth']),
    'scales': (scales, ['Scales', 'Motierre']),
    'chorrol': (chorrol, ['Chorrol']),
    'witness': (stage_death, ['Staged', 'Flight']),
    'antidote': (antidote, ['Following']),
    'escort': (escort, ['Safe']),
    'payment': (payment, ['Payment', 'Keeper']),
    'orders': (orders, ['Wanderer']),
    'talos': (talos, ['Hotel']),
    'augusta': (augusta, ['Augusta']),
    'atraena': (atraena, ['Atraena']),
    'gardens': (gardens, ['Hideout']),
    'faelian': (faelian, ['Private', 'Unseen']),
    'shadowhunt': (shadowhunt, ['Shadowhunt', 'Medicine']),
    'clue': (clue, ['Hint']),
    'potion': (potion, ['Invisibility']),
    'anvil': (anvil, ['Anvil']),
    'west': (west, ['Sutch']),
    'abbey': (abbey, ['Inside']),
    'flooded': (flooded, ['Passage']),
    'mercenaries': (mercenaries, ['Voices']),
    'grate': (grate, ['Grate']),
    'ward': (ward, ['Ward']),
    'roderick': (roderick, ['Roderick']),
    'withdraw': (withdraw, ['Abbey']),
    'invitation': (invitation, ['Regular', 'Whodunit']),
    'skingrad': (skingrad, ['Doorman']),
    'guest': (guest, ['Guest']),
    'matilde': (matilde, ['Alliance', 'Matilde']),
    'night': (night, ['Night']),
    'dovesi': (dovesi, ['DovesiAlone', 'Dovesi']),
    'neville': (neville, ['NevilleAlone', 'Neville']),
    'primo': (primo, ['PrimoAlone', 'Primo']),
    'nels': (nels, ['NelsAlone', 'Released']),
    'rose': (rose, ['AtSanctuary', 'Blessing', 'Rose']),
    'pond': (pond, ['Pond']),
    'phillida': (phillida, ['Swim', 'Felled']),
    'signet': (signet, ['Signet']),
    'desk': (desk, ['Desk']),
    'promotion': (promotion, ['Promotion', 'Orders']),
    'east-gate': (east_gate, ['EastGate']),
    'farragut': (farragut, ['Farragut']),
    'chamber': (chamber, ['Chamber']),
    'mandate': (mandate, ['Mandate']),
    'betrayal': (betrayal, ['Purified025050']),
    'practice': (practice, ['Purified' + ref for ref in PURGE[1:4]]),
    'brothers': (brothers, ['Purified' + ref for ref in PURGE[4:6]]),
    'vigil': (vigil, ['Purified0250fc']),
    'silencer': (silencer, ['Silencer']),
    'shadowmere': (shadowmere, ['RedEyes']),
    'hero-hill': (hero_hill, ['Hollow']),
    'rock': (rock, ['Leafrot']),
    'ridge': (lambda g: trek(g, 'Ridge'), ['Ridge']),
    'plateau': (lambda g: trek(g, 'Plateau'), ['Plateau']),
    'camp': (lambda g: trek(g, 'Camp'), ['Camp']),
    'river': (river, ['River']),
    'bank': (bank, ['Bank']),
    'foothills': (foothills, ['Foothills']),
    'summit': (summit, ['Summit']),
    'valley': (lambda g: trek(g, 'Valley'), ['Valley']),
    'leafrot-trail': (lambda g: trek(g, 'LeafrotTrail'), ['LeafrotTrail']),
    'study': (study, ['CaveEntrance', 'Discovery']),
    'inner': (inner, ['InnerCave']),
    'sands': (sands, ['Sands']),
    'oak': (oak, ['Oak', 'Kin']),
    'mountain': (mountain, ['Mountain']),
    'farm': (lambda g: trek(g, 'Farm'), ['Farm']),
    'gifts': (perennia, ['GiftList', 'Perennia']),
    'matthias': (matthias, ['Matthias']),
    'waterside': (waterside, ['Waterside']),
    'lowlands': (lambda g: trek(g, 'Lowlands'), ['Lowlands']),
    'muck': (lambda g: trek(g, 'Muck'), ['Muck']),
    'sibylla': (sibylla, ['Sibylla']),
    'riders': (five_riders, ['FiveRiders']),
    'niben': (niben, ['Niben']),
    'marsh': (lambda g: trek(g, 'Marsh'), ['Marsh']),
    'blankenmarch': (lambda g: trek(g, 'Blankenmarch'), ['Blankenmarch']),
    'highroad': (lambda g: trek(g, 'HighRoad'), ['HighRoad']),
    'blackwood': (lambda g: trek(g, 'Blackwood'), ['Blackwood']),
    'dragon': (lambda g: trek(g, 'Dragon'), ['Dragon']),
    'andreas': (andreas, ['Andreas']),
    'sisters': (sisters, ['Sisters']),
    'caelia': (caelia, ['Caelia']),
    'well': (well, ['Well', 'Vows']),
    'duel': (duel, ['Training', 'Duel']),
    'waterfront': (waterfront, ['Waterfront']),
    'bridge': (bridge, ['Bridge', 'Justice']),
    'mine': (mine, ['Mine']),
    'shaleez': (shaleez, ['Shaleez']),
    'return': (leave_mine, ['BlankenmarchReturn']),
    'fisherman': (lambda g: trek(g, 'Fisherman'), ['Fisherman']),
    'redman': (lambda g: trek(g, 'Redman'), ['Redman']),
    'coffin': (coffin, ['Coffin', 'Honor']),
    'olavs': (olavs, ['Fredas']),
    'alval': (alval, ['Alval']),
    'stump': (stump, ['Stump', 'Cold']),
    'wildeye': (wildeye, ['Wildeye']),
    'pines': (lambda g: trek(g, 'Pines'), ['Pines']),
    'twodecker': (lambda g: trek(g, 'TwoDecker'), ['TwoDecker']),
    'pass': (lambda g: trek(g, 'Pass'), ['Pass']),
    'easterngate': (lambda g: gnoll_trail(g, 'EasternGate'), ['EasternGate']),
    'snowline': (lambda g: gnoll_trail(g, 'Snowline'), ['Snowline']),
    'gnoll': (lambda g: gnoll_trail(g, 'Gnoll'), ['Gnoll']),
    'havilstein': (havilstein, ['Havilstein']),
    'southbound': (southbound, ['Southbound']),
    'ruins': (lambda g: trek(g, 'Ruins'), ['Ruins']),
    'arch': (arch, ['Arch']),
    'waterline': (waterline, ['Waterline']),
    'sunken': (submerged, ['OpenGate', 'Kiss', 'Dry']),
    'lady': (lady, ['Lady']),
    'ungolim': (ungolim, ['Lead']),
    'enilroth': (enilroth, ['Delivered', 'Testimony']),
    'keeper': (keeper, ['Keeper']),
    'basement': (basement, ['Basement']),
    'diary': (diary, ['Diary']),
    'speaker': (speaker, ['Speaker']),
    'ritual': (ritual, ['Ritual']),
    'crypt': (crypt, ['Statue', 'Crypt']),
    'bellamont': (bellamont, ['Betrayal', 'Defeat']),
    'listener': (listener, ['Named', 'Listener', 'Whispers']),
    'petition': (petition, ['Petition']),
    'stipend': (stipend, ['Reported', 'Paid', 'Repeat']),
    'week': (next_week, ['DaySix', 'NextWeek']),
}


def continuation(directory):
    return resume_course(directory, CHAPTERS)


if __name__ == '__main__':
    run_course(__file__, __doc__, 'brotherhood', 'Dark Brotherhood', CHAPTERS, verify_run,
               ROOT / 'build/db-dec17/Start.omwsave', -100)
