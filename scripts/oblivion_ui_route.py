"""Adapt the sewer regression's ordinary input to a title start with live menus.

Keep each edit in its original segment. The assembler combines many independent
recordings, so an edit in one recording must never shift the others. The compact
ranges below refer to actions within a single source segment, including its
'ready' wait and the final F7/F8 transition. Validate the recording before use.
"""

from copy import deepcopy
import hashlib
import json
import re

from oblivion_ui_regression import build_scenario


# The assembler has no symbolic IDs for individual key presses. Bind the
# segment slices to the input sequence, independent of directories or builds.
RECORDED_ACTIONS = "a4e748c55ebb2b1a3ab5f801e94d30f6b93ebe1931dea2b22109fcc1857648d9"


def sleep(seconds):
    return {"type": "sleep", "seconds": seconds}


def key(value):
    return {"type": "key", "value": value}


def button(value):
    return {"type": "gamepad_button", "value": value}


def tap(direction):
    return [button("dpad_" + direction), sleep(.25)]


def hold(value, seconds):
    return {"type": "key_hold", "value": value, "seconds": seconds}


def press(value):
    return {"type": "key_down", "value": value}


def release(value):
    return {"type": "key_up", "value": value}


def wait(pattern, timeout=110, *, fresh=False):
    action = {"type": "wait_log", "pattern": pattern, "timeout_seconds": timeout, "abort_on_failure": True}
    if fresh:
        action["after_start"] = True
    return action


def snap(name):
    return {"type": "screenshot", "name": name + ".png", "capture": "xvfb"}


def aim(label):
    return {"type": "mouse_move", "x": 0, "y": 0, "from_log": {
        "path": "process.log", "pattern": label + r" aim x=(?P<x>-?\d+) y=(?P<y>-?\d+)"}}


def branch(label, timeout, **cases):
    pattern = label + " (?P<choice>" + "|".join(cases) + ")"
    return {"type": "branch_on_log", "pattern": pattern, "timeout_seconds": timeout, "cases": cases}


def repeat(pattern, steps, limit, timeout, cleanup=None, *, fresh=False):
    action = {"type": "repeat_until_log", "pattern": pattern, "actions": steps, "after_start": fresh,
              "maximum_iterations": limit, "timeout_seconds": timeout, "abort_on_failure": True}
    if cleanup is not None:
        action["cleanup_actions"] = cleanup
    return action


def hit(held, recovery):
    return [{"type": "mouse_down", "button": 1}, sleep(held), MOUSE_UP, sleep(recovery)]


MOUSE_UP = {"type": "mouse_up", "button": 1}
WEAPON = branch("UI weapon", 8, drawn=[sleep(.05)], sheathed=[key("f"), sleep(1.1)])
FIRST_PERSON = branch("UI view", 15, first=[sleep(.2)], third=[key("r"), sleep(.8)])
DISMISS = [sleep(.42), key("Return"), sleep(.35)]
RESPONSE = branch("UI response", 12, **{"continue": DISMISS, "fight": [sleep(.01)],
                                        "heal": [key("c"), sleep(1.53)]})
DIALOGUE = "Native dialogue options ready: topics="
CHARGEN = "setstage quest=content:oblivion.esm:02466e stage="
TUTORIAL = "setstage quest=content:oblivion.esm:01e723 stage="


def title_start():
    # Reuse the logo and intro gates from the screenshot sweep. The continuous
    # course runs without a sound device and gates on the assembled model.
    opening = []
    for action in build_scenario("wide", False)["actions"]:
        if action.get("pattern", "").startswith("M10 native music"):
            break
        if action.get("name") not in ("logo.png", "intro.png"):
            opening.append(action)
    else:
        raise ValueError("Missing intro handoff")
    # Name the new Imperial through the controller editor. Confirm the
    # character separately, after closing the name field.
    name = [button("y"), sleep(1)]
    for direction in ("up", "right", "up", "down", "down", "right", "up"):
        name.extend([button("dpad_" + direction), sleep(.35)])
    return [
        *opening, wait(r"M11 player assembled: sex=male view=portrait parts=[1-9]\d+"), sleep(2),
        {**snap("create"), "minimum_mean": .24, "wait_for_image_seconds": 45, "abort_on_failure": True},
        *name, snap("character-name"), button("a"), sleep(.8), button("b"), sleep(.8), snap("confirm-race"),
        button("dpad_down"), sleep(.5), button("a"), wait(TUTORIAL + "10"), sleep(.7), snap("tutorial"), key("Return"),
        wait("'Autosave' is saved"),
        # Visit Gameplay and capture the normal-difficulty setting before play.
        sleep(1.5), key("Escape"), wait("TES4 UI text check: menu=pausemenu labels="), sleep(.45),
        *([key("Down"), sleep(.25)] * 3), key("Return"),
        wait("TES4 UI text check: menu=optionsmenu labels="), sleep(.5), key("Return"),
        wait("TES4 UI text check: menu=gameplaymenu labels="), sleep(.45),
        snap("settings-normal"),
        *([key("Escape"), sleep(.66)] * 3), snap("settings-restored"),
    ]


def opening(segment, a):
    if segment == 1:
        # The original recording advanced a dialogue with the stick before
        # selecting it. Wait for the spoken response and its topics instead.
        ready = wait(DIALOGUE + "[12] ", 90, fresh=True)
        return [*title_start(), *a[3:33], ready, *a[33:35], *a[39:41], ready, *a[41:43],
                *a[47:49], ready, *a[49:53], ready, *a[53:55], *a[59:]]
    if segment == 2:
        north = [wait("Fresh passage aim x=", 12, fresh=True), aim("Fresh passage"), sleep(.35)]
        # Approaching the escort can interrupt either the patrol or an inner
        # movement leg with a tutorial. Resume the interrupted leg on Return.
        intercept, patrol = a[94:96]
        intercept["actions"][0]["pattern"] += "|UI response continue"
        inner = intercept["actions"][1]["actions"]
        inner.insert(0, RESPONSE)
        intercept["actions"] = [RESPONSE, intercept["actions"][0], RESPONSE, *intercept["actions"][1:]]
        patrol["actions"].insert(0, RESPONSE)
        for action in inner + patrol["actions"]:
            if "Fresh escort movement stop" in action.get("pattern", ""):
                action["pattern"] += "|UI response continue|Fresh escort area clear"
        # The loop already requires a fresh full-health observation. Waiting
        # for a second one leaves the character idle if another rat arrives
        # during the cooldown. Let the next combat leg handle that rat.
        recovery, duplicate = a[98:100]
        if recovery["pattern"] != duplicate["pattern"] or not recovery["after_start"]:
            raise ValueError("Missing escort health gate")
        recovery["actions"][-1] = sleep(2.5)
        return [*a[:4], *(north * 4), wait("Fresh passage facing north", 30), *a[4:94],
                wait(TUTORIAL + "28", 45), sleep(.72), snap("tutorial-28"), key("Return"), sleep(.25),
                intercept, patrol, RESPONSE, RESPONSE, *a[96:98], recovery, RESPONSE, RESPONSE, *a[100:]]
    if segment == 3:
        a[5]["actions"].insert(0, RESPONSE)
        return [*a[:6], RESPONSE, RESPONSE, *a[6:]]
    if segment == 4:
        for action in a[3:5]:
            action["actions"].insert(0, RESPONSE)
        return [a[0], RESPONSE, RESPONSE, *a[1:5], RESPONSE, RESPONSE, *a[5:]]
    if segment == 5:
        return [*a[:3], RESPONSE, RESPONSE, key("F3"), sleep(1), snap("s5-magic"), *a[23:]]
    if segment == 7:
        return [*a[:10], FIRST_PERSON, *a[11:41], *tap("right"), snap("s7-weapons"),
                *a[42:45], *tap("left"), *a[46:84], RESPONSE, RESPONSE, *a[84:]]
    if segment == 8:
        fight = a[9]
        align = fight["actions"][0]
        if "Substructure rat facing" not in align["pattern"]:
            raise ValueError("Unexpected Substructure rat recording")
        choose = branch("UI stair rat", 15, strike=hit(.28, .75),
                        close=[hold("w", .28)], advance=[hold("w", .8)])
        fight.update(maximum_iterations=90, timeout_seconds=480, actions=[RESPONSE, align, choose])
        return [*a[:3], FIRST_PERSON, a[4], WEAPON, *a[5:]]
    if segment == 9:
        # Sliding off the stairs can displace a straight approach by more
        # than the chest's activation radius. Aim again between short steps.
        if "Substructure chest in range" not in a[35]["pattern"]:
            raise ValueError("Unexpected Substructure chest recording")
        approach = repeat(a[35]["pattern"], [*a[28:33], hold("w", .48)], 90, 200, fresh=True)
        # Reopen the same chest in place. Do not advance to the next key
        # unless the expected mode and all eight stack counts agree.
        exercise = []
        for value, state in (("space", "open"), ("a", "open"), ("Tab", "closed"),
                             ("space", "open"), ("space", "closed"), ("space", "open")):
            exercise.extend((key(value), sleep(.4), wait("UI chest " + state, 30, fresh=True)))
        return [*a[:34], approach, *a[37:69], *exercise, sleep(1.), snap("s9-chest"), button("x"), *a[70:]]
    if segment == 10:
        # MQ01:34 queues the spell tab lesson for the next player menu.
        # It opens over inventory on this route and consumes the first A.
        # Equip armor and the axe, then use the potion on the next tab.
        return [*a[:2], RESPONSE, RESPONSE, a[2], key("F2"), wait(TUTORIAL + "36", 30), sleep(.8),
                snap("s10-spell-tab-lesson"), *DISMISS, *tap("right"), *tap("right"),
                snap("s10-apparel"), *a[28:33], *tap("down"), *a[33:37], *tap("left"),
                a[38], key("End"), sleep(.35), *a[39:43], *(tap("right") * 2), *a[57:60],
                *(tap("right") * 2), *a[62:]]
    return a


def choose_spell(name, *keys):
    selection = [step for value in keys for step in (key(value), sleep(.24))]
    return [key("F3"), sleep(.85), *selection, key("Return"), sleep(.5), snap(name), key("Tab"), sleep(.56)]


def fight(a, strike, *, walk=False, stride=.76, ledge=False):
    """Replace fixed approach steps and a single swing with a gated approach."""
    if a[strike]["type"] != "mouse_down" or "Joined northern" not in a[strike + 6]["pattern"]:
        raise ValueError("Unexpected sewer attack recording")
    target = a[strike - 5:strike]
    cases = dict(fight=hit(1.45, 1.03), run=[press("w"), sleep(stride), release("w")], align=[sleep(.02)])
    if ledge:
        cases["flare"] = [*choose_spell("ledge-flare", "Home", "Down", "Down"), *target,
                          key("e"), sleep(.06), key("c"), sleep(2.4),
                          *choose_spell("ledge-heal", "Home", "Down", "Down", "Down")]
    loop = repeat(a[strike + 6]["pattern"], [RESPONSE, *target, branch("UI target", 15, **cases)],
                  170, 680, [MOUSE_UP, release("w")])
    if walk:
        return [WEAPON, press("Shift_L"), loop, release("Shift_L")]
    return [WEAPON, loop]


def corridor(a, label, start, end, stride=1.38):
    """Keep steering around pillars and tunnels as wandering creatures move."""
    advance = [press("w"), sleep(stride), release("w")]
    choose = branch(label, 18, run=advance, hit=hit(1.42, 1.13), align=[sleep(.02)])
    steps = [RESPONSE, aim(label), *a[start + 2:start + 5], choose]
    return [WEAPON, repeat(a[end]["pattern"], steps, 240, 950, [MOUSE_UP, release("w")])]


def heal(segment):
    # A surviving enemy can interrupt both the recovery cast and a wait.
    choose = branch("UI recovery", 45, **{
        "continue": [key("Return"), sleep(.67)], "rest": [sleep(1.5)], "cast": [key("c"), sleep(2.5)],
        "hit": hit(1.5, 1.05), "go": [hold("w", .6)], "turn": [sleep(.25)],
    })
    return [WEAPON, repeat(f"UI recovery done {segment}", [aim("UI recovery"), sleep(.5), choose],
                           280, 1100, [MOUSE_UP, release("w")])]


def rest(segment):
    return [key("t"), sleep(1.), snap(f"wait-{segment}"), key("Return"), sleep(5.)]


def dungeon(segment, a):
    if segment == 11:
        # The zombie is approached with the weapon drawn. Wait for actual
        # facing and defeat, including interruptions for fatigue tutorials.
        align = repeat(a[170]["pattern"], a[165:170], 24, 120, fresh=True)
        swing = [a[184], sleep(1.22), a[186], sleep(.72)]
        steps = [RESPONSE, *a[174:179], *swing, RESPONSE, *swing]
        attack = repeat(a[266]["pattern"], steps, 14, 240, [a[186]])
        return [*a[:3], WEAPON, *a[3:5], RESPONSE, RESPONSE, *a[5:105], *a[106:111], RESPONSE,
                *a[145:150], WEAPON, *a[150:155], *a[165:170], align, *a[171:174], attack, RESPONSE, *a[264:]]
    if segment == 12:
        return [*a[:3], *rest(segment), *a[8:]]
    if segment == 13:
        return [*a[:3], *corridor(a, "UI pillar", 3, 239), *a[241:]]
    if segment in (14, 17):
        return [*a[:3], *fight(a, 37, ledge=segment == 17), *a[41:]]
    if segment == 15:
        steps = a[3]["actions"]
        steps[7]["seconds"] = .33
        steps[9]["seconds"] = .76
        steps[11]["pattern"] += "|UI response continue"
        choose = branch("UI rat", 12, fight=steps[6:10] * 2, approach=[sleep(.01)])
        steps[6:10] = [choose, RESPONSE]
        steps.append(RESPONSE)
        return [*a[:3], WEAPON, press("Shift_L"), a[3], release("Shift_L"), *a[4:]]
    if segment == 16:
        return [*a[:2], WEAPON, *a[2:44], *fight(a, 78), *a[82:90], *fight(a, 124), *a[128:136],
                *rest(segment), *a[141:149], *corridor(a, "UI path", 149, 385), *a[387:394],
                *fight(a, 428), *a[432:]]
    if segment == 18:
        return [*a[:3], *corridor(a, "UI west", 3, 137), *a[139:]]
    if segment in (19, 21):
        return [*a[:3], *fight(a, 110, walk=segment == 19, stride=1.05 if segment == 19 else .76), *a[114:]]
    if segment == 20:
        return [*a[:3], *heal(segment), *a[9:]]
    if segment == 22:
        return [*a[:3], *rest(segment), *a[4:]]
    if segment == 23:
        return [*a[:3], *corridor(a, "UI descent", 3, 171, stride=.72), *a[173:]]
    if segment in (24, 25):
        # Both rats can patrol the far side of the east tunnel. The first
        # check reports the encounter or its location, the second requires
        # both actors to be dead even if they moved together.
        strike = 219 if segment == 24 else 185
        for step in a:
            if "Joined northern rat dead" in step.get("pattern", ""):
                label = "Joined northern (?:rat dead|patrol ahead)" if segment == 24 else "Joined northern patrol both dead"
                step["pattern"] = step["pattern"].replace("Joined northern rat dead", label)
            if step.get("name", "").startswith("segment24-phase2-joined-actual-root-attacker-victory"):
                step["name"] = "segment24-east-patrol.png"
        before = a[:strike - 107]
        if segment == 24:
            a[103]["pattern"] = a[103]["pattern"].replace(
                "Joined corridor waypoint 3 reached", "Joined (?:corridor waypoint 3 reached|northern patrol intercepted)")
            before = [*a[:3], *corridor(a, "UI patrol", 3, 103), *a[105:strike - 107]]
        else:
            # The patrol can end inside the first waypoint. Its arrival
            # then precedes "ready" and no first-waypoint aim is emitted.
            before = [*a[:3], *corridor(a, "UI east", 3, 69, stride=.55), *a[71:strike - 107]]
        return [*before, *fight(a, strike, walk=True), *a[strike + 4:]]
    if segment == 26:
        return [*a[:3], *corridor(a, "UI cave", 3, 681), *a[683:]]
    if segment == 28:
        for i, step in enumerate(a):
            if "Joined corridor waypoint 5 reached" in step.get("pattern", ""):
                a[i] = repeat(step["pattern"], [RESPONSE, press("w"), sleep(.45)], 50, 165)
    return a


def ranged_encounter(a):
    # Fire the scroll before switching to Flare. The scroll disappears when
    # spent, so return to the first row before choosing the healing spell.
    target = a[11]["actions"][:5]
    position = branch("UI cavern shot", 12, clear=[sleep(.05)], advance=[hold("w", .54)],
                      sidestep=[hold("d", .5)])
    line_up = repeat("UI cavern shot clear", [*target, position, sleep(.18)], 15, 52, fresh=True)
    cast = repeat(a[13]["pattern"], [*target, key("c"), sleep(2.25)], 9, 100, fresh=True)
    return [a[0], WEAPON, *a[7:11], line_up, *choose_spell("ranged-scroll", "End"), *target, *target, key("c"),
            sleep(3.6), snap("s42-bolt"), *choose_spell("ranged-flare", "Home", "Down", "Down"), cast,
            *choose_spell("ranged-heal", "Home", "Down", "Down", "Down"), *a[14:]]


def caverns(segment, a):
    if segment in (31, 33):
        choice = branch("UI target", 25, fight=hit(1.54, 1.08), run=[hold("w", .87)], align=[sleep(.25)])
        loop = repeat(a[206]["pattern"], [RESPONSE, *a[3:8], choice], 170, 640, [MOUSE_UP, release("w")])
        regroup = []
        if segment == 33:
            move = branch("UI target", 25, run=[hold("w", .87)], align=[sleep(.25)], regrouped=[sleep(.1)])
            regroup.append(repeat("UI cavern regrouped", [*a[3:8], move], 70, 360, [release("w")]))
        return [*a[:3], WEAPON, loop, *regroup, key("F5"), sleep(2.8), *a[206:]]
    if segment in (32, 34, 37):
        return [a[0], RESPONSE, RESPONSE, RESPONSE, *a[1:]]
    if segment == 38:
        return [a[0], WEAPON, *a[14:75], RESPONSE, RESPONSE, *a[75:]]
    if segment == 39:
        return [*a[:3], *heal(segment), *a[8:263], sleep(.65), snap("s39-chest"), button("x"), *a[263:]]
    if segment == 40:
        return [*a[:3], key("F2"), sleep(.83), *(tap("right") * 3), sleep(.3), snap("s40-potions"),
                *([button("a"), sleep(.38)] * 3), snap("s40-after"), key("Tab"), *a[16:]]
    if segment == 41:
        attack = a[214]
        cases = attack["actions"][0]["cases"]
        cases["attack"][8]["seconds"] = 1.5
        cases["attack"][10]["seconds"] = .94
        cases["wait"] = cases["move"]
        # A low-health prompt can intercept a cast. Sample the game again
        # after each attempt so the patrol loop can dismiss that prompt.
        cases["continue"] = DISMISS
        cases["heal"] = [release("w"), MOUSE_UP, {"type": "mouse_up", "button": 3}, key("c"), sleep(1.5)]
        decision = attack["actions"][0]
        decision["pattern"] = decision["pattern"].replace("heal|", "continue|heal|", 1)
        attack.update(maximum_iterations=210, timeout_seconds=600)
        return [*a[:210], WEAPON, *a[210:]]
    if segment == 42:
        return ranged_encounter(a)
    if segment == 43:
        return [*a[:3], *heal(segment), *a[19:]]
    if segment == 45:
        # Inventory remembers the Potions tab from segment 40.
        return [*a[:3], key("F2"), sleep(1), sleep(.64), snap("s45-hands"),
                *([button("a"), sleep(.48)] * 2), key("Tab"), *a[12:]]
    if segment == 46:
        # The shaman's staff can trigger the low-health tutorial during
        # the walk. Release movement to dismiss it or cast before resuming.
        for n in range(8, 12):
            prefix = f"Joined corridor waypoint {n} "
            start = next(i for i, step in enumerate(a) if prefix + "aim x=" in step.get("pattern", ""))
            end = next(i for i, step in enumerate(a) if prefix + "reached" in step.get("pattern", ""))
            mouse, down, settled, up = a[start + 1:start + 5]
            if mouse["type"] != "mouse_move" or a[end - 1:end + 2:2] != [press("w"), release("w")]:
                raise ValueError(f"Unexpected shaman approach at waypoint {n}")
            move = [RESPONSE, mouse, down, settled, up, press("w"), sleep(.58), release("w")]
            leg = repeat(a[end]["pattern"], move, 90, 310, [release("w"), up])
            a[start + 1:end + 2] = [leg]
        a.insert(a.index(key("F5")), RESPONSE)
    return a


def confirm_choice(kind):
    return [key("Return"), sleep(.6), snap(f"confirm-{kind}"), key("Down"), sleep(.45), key("Return")]


def birthsign():
    result = [
        sleep(.35), snap("room49"), wait(DIALOGUE + "3 ", 130), sleep(.5), snap("gods"), key("Return"),
        wait("character_menu command=showbirthsignmenu"), sleep(1.2), snap("birth"), key("End"), sleep(.7),
        snap("warrior"), *confirm_choice("birthsign"),
    ]
    for n in range(4):
        result.extend([wait(DIALOGUE, 65, fresh=True), sleep(.6), snap(f"emperor{n}"), key("Return")])
    return [
        *result, wait(CHARGEN + "50", 120), sleep(1), snap("response50"),
        # Escape opens Pause over the topic list. Use the dialogue's
        # Back action, and require unpaused play before quicksaving.
        wait(DIALOGUE + "2 services=1", 60), sleep(.5), snap("baurus"),
        branch("UI torch", 12, dialogue=[key("BackSpace")], play=[sleep(.05)]),
        wait("UI torch play", 20, fresh=True),
        sleep(.87), key("F5"), sleep(1), snap("early-birthsign"),
    ]


def baurus(a):
    def reply(n):
        return [wait(DIALOGUE, 95, fresh=True), sleep(.72), snap(f"baurus-{n}"), key("Return")]

    # Baurus can be behind the player when the fight ends. A full turn
    # takes several relative mouse movements. The earlier conversation
    # with him before the ambush must not satisfy this wait.
    greeting = a[5]["pattern"] + " info=content:oblivion.esm:01e8dd"
    follow = branch("UI Baurus", 15, turn=[aim("Baurus activation"), sleep(.48)],
                    approach=[hold("w", .54), sleep(.3)], step=[hold("w", .21), sleep(.35)],
                    talk=[key("space"), sleep(.85)], wait=[sleep(.35)])
    result = [*a[:5], wait(CHARGEN + "86"), repeat(greeting, [follow], 115, 160),
              snap("baurus-approach"), wait(greeting)]
    for i in range(6, 35, 6):
        result.extend(reply(i))
        if i < 30:
            result.append(a[i + 5])
    # MQ01 opens a quest update on top of the class list. Acknowledge it
    # before moving the selection. Baurus resumes after the class is chosen.
    # His preceding goodbye can finish while the class menu is open.
    # Sending Back here can pause the game between the two greetings.
    result.extend([a[35], wait(TUTORIAL + "84", 20), a[36], snap("class-tutorial"), *DISMISS,
                   a[37], key("End"), sleep(.6), key("Up"), sleep(.7), a[130],
                   *confirm_choice("class"), *a[132:134], a[155]])
    for i in range(156, 173, 6):
        result.extend(reply(i))
        if i < 168:
            result.append(a[i + 5])
    result.extend([a[173], sleep(8)])
    for i in range(3):
        result.extend([snap(f"deliver{i}"), RESPONSE, sleep(1.5)])
    return [*result, a[174], *a[176:]]


def escort(segment, a):
    if segment == 49:
        # With the UI enabled the Emperor interrupts the approach. Hold
        # movement until the birthsign and his response have both completed.
        return [*a[:854], *birthsign(), *a[854:]]
    if segment == 50:
        # The next two recordings walk into the conversation just completed.
        # Move only the read-only observer forward, using its normal hotkeys.
        result = a[:108]
        for n in (51, 52, 53):
            result.extend([*a[160:], wait(f"Escape outer segment {n} ready", 45), sleep(1)])
        return result
    if segment in (51, 52):
        return []
    if segment == 53:
        return [*a[:3], *a[7:]]
    if segment == 56:
        # Wait for the escort at F, then close the distance to the Emperor.
        i = next(i for i, step in enumerate(a) if step.get("pattern") == CHARGEN + "54")
        ready = dict(a[i], pattern=CHARGEN + "52")
        approach = repeat(CHARGEN + "54", [hold("w", .74), sleep(1.1)], 8, 55)
        return [*a[:i], ready, approach, *a[i:]]
    if segment == 55:
        # Stop for the right-angle turn into the narrow passage. Running
        # during camera correction can wedge the player on the east wall.
        steps = a[3]["actions"]
        if steps[0].get("values") != ["Shift_L", "w"]:
            raise ValueError("Missing escort passage run")
        steps.pop(0)
        steps.insert(0, RESPONSE)
        steps.append(branch("UI passage", 25, align=[sleep(.1)], walk=[hold("w", .94)], step=[hold("w", .31)],
                            jump=[press("w"), sleep(.12), key("e"), sleep(.65), release("w")], strike=hit(1.28, .8)))
        a[3]["cleanup_actions"].append(MOUSE_UP)
    if segment == 60:
        return [*a[:12], wait(CHARGEN + "73"), sleep(1),
                repeat(a[12]["pattern"], [hold("w", .82), sleep(.38)], 12, 55), *a[12:]]
    if segment == 62:
        return baurus(a)
    if segment == 65:
        # The observer can see an attacker on the approach to waypoint
        # 11, before the screenshot that separates these two loops.
        for bridge in (a[3], a[7]):
            steps = bridge["actions"]
            stride = steps.pop()
            if stride["type"] != "key_hold" or stride["value"] != "w":
                raise ValueError("Missing bridge approach")
            steps.append(branch("UI bridge", 25, step=[stride], strike=hit(1.55, 1),
                                turn=[sleep(.22)], stop=[release("w")]))
            steps.insert(0, RESPONSE)
            bridge["cleanup_actions"].append(MOUSE_UP)
        for attack in a[8:10]:
            # The first low-health notice can arrive after the final
            # bridge step, during either the approach or a swing.
            attack["actions"].insert(0, RESPONSE)
            attack.update(timeout_seconds=510, maximum_iterations=205)
    if segment == 66:
        steps = a[3]["actions"]
        if steps[-5].get("value") != "w" or steps[-4]["type"] != "mouse_down":
            raise ValueError("Missing sewer bank approach")
        # Retain the attack for creatures in range. Keep moving between
        # encounters, and slow to the recorded stride near a bend.
        steps[-5:] = [branch("UI bank", 25, align=[sleep(.1)], strike=steps[-5:],
                             jump=[press("w"), sleep(.13), key("e"), sleep(.55), release("w"), sleep(.5)],
                             walk=[hold("w", .93)], step=[steps[-5]])]
        steps.insert(0, RESPONSE)
    if segment == 67:
        a[29]["actions"].append(branch("Gate act", 30, activate=[key("space"), sleep(1.8)], walk=[sleep(.001)]))
        # At low frame rates holding Run through two camera samples can
        # send the player in circles around a waypoint. Turn while still,
        # then use short, unmodified strides for the last few steps.
        steps = a[30]["actions"]
        run = steps.pop(0)
        if run != {"type": "keys_down", "values": ["Shift_L", "w"]}:
            raise ValueError("Missing upper tunnel run")
        stop = [release("w"), release("Shift_L")]
        steps.append(branch("Channel act", 30, jump=[run, sleep(.13), key("e"), sleep(.8), *stop],
                            run=[run, sleep(.8), *stop], step=[hold("w", .26)]))
        a[71]["timeout_seconds"] = 180
        a[72]["timeout_seconds"] = 260
        # F5 can finish before SDL reports key release. Anchor the receipt
        # to the outdoor tutorial milestone, excluding every earlier save.
        saved = wait(TUTORIAL + r"100\b(?s:.*?)'Quicksave' is saved", 85)
        return [
            *a[:56], sleep(1), key("Up"), sleep(.6), a[56], *([key("Down"), sleep(.62)] * 3), a[69],
            key("Return"), *a[71:74], wait(TUTORIAL + "100", 240), sleep(2), snap("outdoors"),
            key("Return"), sleep(3), snap("exterior-after-notice"), *a[74:75],
            saved, *a[75:], sleep(2), snap("outside-hud"),
            key("F1"), sleep(2), snap("outside-stats"), key("Tab"), sleep(1), *quit_game("outside"),
        ]
    return a


def quit_game(label):
    return [key("Escape"), sleep(1), snap(label + "-pause"), *([key("Down"), sleep(.6)] * 4),
            key("Return"), sleep(1), snap(label + "-quit"), key("End"), sleep(.6), press("Return")]


def stabilize(segment, actions):
    """Scope retries to the current movement leg and preserve all failure gates."""
    dismiss = branch("UI response", 16, **{"continue": DISMISS, "fight": [sleep(.025)], "heal": [sleep(.025)]})
    for i in reversed(range(1, len(actions))):
        step = actions[i]
        pattern = step.get("pattern", "")
        if step["type"] == "wait_log" and "M16 native cast release:" in pattern and actions[i - 1].get("value") == "c":
            actions.insert(i - 1, dismiss)
        if segment in (10, 47):
            # The bow lesson can arrive just after closing inventory, and
            # stage 73 after the final healing cast or during the approach
            # to the shaman. A pending notice blocks F5 and camera movement.
            if step.get("value") == "F5":
                actions.insert(i, dismiss)
            elif segment == 47 and step["type"] == "repeat_until_log" and "Joined northern rat" in pattern:
                step["actions"].insert(0, dismiss)
                # A low-fatigue power attack may only deal one point.
                # Allow enough camera samples for repeated swings.
                if "dead" in pattern:
                    step["maximum_iterations"] = 80
    for action in actions:
        if action["type"] != "wait_log":
            continue
        action["abort_on_failure"] = True
        pattern = action["pattern"]
        if "Joined potion healed" in pattern:
            action["pattern"] = pattern.replace("Joined potion healed",
                                                "Joined potion healed|Joined potion consumed at full health=")
        for text, seconds in (("M16 native cast release:", 95), ("facing", 265), ("reached", 265),
                              ("health restored", 390), ("Joined northern rat dead", 180)):
            if text in pattern:
                action["timeout_seconds"] = seconds
    if segment in (22, 39):
        # The fight can end on either side of the pillar or the rolling
        # logs. Re-aim after each short walk to correct for sliding on them.
        i = next(i for i, a in enumerate(actions) if "Joined corridor waypoint 1 reached" in a.get("pattern", ""))
        mouse, down, settled, up, _, walk, reached, stop = actions[i - 6:i + 2]
        if mouse["type"] != "mouse_move" or walk != press("w") or stop != release("w"):
            raise ValueError(f"Unexpected corridor movement in segment {segment}")
        steps = [mouse, down, settled, up, walk, sleep(.42 if segment == 39 else .55), stop]
        actions[i - 1:i + 2] = [repeat(reached["pattern"], steps, 185, 360, [stop, up])]
    if segment == 20:
        # The recovery fight can carry the player past one or more points.
        for n in range(1, 6):
            needle = f"Joined corridor waypoint {n} aim x="
            start = next(i for i, a in enumerate(actions) if needle in a.get("pattern", ""))
            reached = actions[start]["pattern"].replace("aim x=", "reached")
            end = next(i for i in range(start, len(actions)) if actions[i].get("pattern") == reached)
            cleanup = actions[end + 1]
            actions[start:end + 2] = [repeat(reached, actions[start:end + 1], 1, 355, [cleanup])]
    return actions


def split_segments(actions):
    result = {1: []}
    for action in actions:
        match = re.fullmatch(r"Escape outer segment (\d+) ready", action.get("pattern", ""))
        if match:
            index = int(match.group(1))
            if index != len(result) + 1:
                raise ValueError(f"Unexpected outer segment {index}")
            result[index] = []
        result[len(result)].append(action)
    if len(result) != 67:
        raise ValueError(f"Expected 67 sewer segments, found {len(result)}")
    return result


def adapt_actions(actions):
    payload = json.dumps(actions, sort_keys=True, separators=(",", ":")).encode()
    if hashlib.sha256(payload).hexdigest() != RECORDED_ACTIONS:
        raise ValueError("The sewer recording changed. Recheck the affected UI input segments.")
    result = []
    for segment, part in split_segments(deepcopy(actions)).items():
        if segment <= 10:
            adapted = opening(segment, part)
        elif segment <= 30:
            adapted = dungeon(segment, part)
        elif segment <= 48:
            adapted = caverns(segment, part)
        else:
            adapted = escort(segment, part)
        result.extend(stabilize(segment, adapted))
    return result
