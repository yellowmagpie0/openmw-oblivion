"""Play the Fighters Guild from Bendu's earned Imperial City sewer exit."""
import time

from oblivion_campaign_map import travel
from oblivion_campaign_runtime import FORM, ROOT, run_course, verified_states
from verify_fighters_guild_anvil_entry import check_entry
from verify_noon_inscription import form, require, verify_events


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
        elif not saving and names == CHAPTERS['associate'][1]:
            check_entry(state, 0, None, joined=False, cell=0x5E3D)
            require(state['player']['actor_values']['health.current'] > 0, 'Expected a living player')
        else:
            raise ValueError(f'Unexpected checkpoint {path.name}')
        print('Verified', path.name, flush=True)
    return path


CHAPTERS = {
    'associate': (associate, ['FightersGuildBeforeJoining', 'FightersGuildAssociate']),
}


if __name__ == '__main__':
    run_course(__file__, __doc__, 'fighters', 'Fighters Guild', CHAPTERS, verify_run,
               ROOT / 'build/mq-dec16/escort01/user/saves/Bendu_Olo/Shore.omwsave', -100)
