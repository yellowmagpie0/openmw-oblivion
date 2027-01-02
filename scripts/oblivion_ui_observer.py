"""Attach the UI replay's read-only observations to the sewer recordings."""

from pathlib import Path
import re


HELPER = Path(__file__).resolve().parent / "data/oblivion_compat/oblivion_ui_observer.lua"


def change(text, before, after):
    """Reject stale hooks instead of applying an edit in a different phase."""
    if text.count(before) != 1:
        raise ValueError(f"Expected one observer hook for {before!r}, found {text.count(before)}")
    return text.replace(before, after)


def opening(parts):
    text = parts[2]
    marker = "then controls=true print('Fresh passage controls enabled') end"
    text = change(text, marker, marker + "\n if controls and not aligned and frames%3==0 then ui.north() end")
    ids = text.rindex("local ids=", 0, text.index("Fresh escort area clear"))
    text = text[:ids] + "local clearTime=0\n" + text[ids:]
    parts[2] = change(text, " if clear then\n  print('Fresh escort area clear')", """
 clearTime=clear and self.position.y>=2500 and (clearTime+dt) or 0
 if clear then
  if clearTime>=5.5 then print('Fresh escort area clear') end""")
    # A wall rat sometimes leads the player behind the broken pillar.
    # Retrace the south side of the pillar before aiming for the breach.
    parts[4] = change(parts[4], " local approach=crossing", """
 if dead>=3 and self.position.x>1600 and self.position.y<3010 then
  crossing=util.vector3(1560,2885,self.position.z+100)
 elseif dead>=3 and self.position.x>=560 then
  crossing=util.vector3(600,3190,self.position.z+100)
 end
 local approach=crossing""")
    parts[7] = change(parts[7], "(p.y-self.position.y)^2)<100)", "(p.y-self.position.y)^2)<77)")
    # The first rat can run along either side of the landing. Recheck
    # its distance after each turn so we don't keep walking past it.
    marker = "if distance<=130 then print('Substructure rat in reach') end"
    parts[8] = change(parts[8], "aim(rat.position+util.vector3(0,0,100))", "aim(ui.ratGoal(8,rat,distance))")
    parts[8] = change(parts[8], marker, marker + """
 print('UI stair rat '..(distance<=130 and 'strike' or distance<=220 and 'close' or 'advance'))""")
    # Observe the menu itself and the original stack counts. A missing
    # response to the key or a premature Take All must fail the replay.
    parts[9] = change(parts[9], "local expected=nil", """local expected=nil
local menus=require('openmw.interfaces').UI
local original={}""")
    parts[9] = change(parts[9], "expected[id]=inv:countOf(id)+entry[2]",
                      "original[id]=inv:countOf(id) expected[id]=original[id]+entry[2]")
    parts[9] = change(parts[9], "if not looted then", """if not looted then
  local unchanged=true
  for id,count in pairs(original) do if inv:countOf(id)~=count then unchanged=false end end
  if unchanged and distance<90 then
   if menus.getMode()==menus.MODE.Container then print('UI chest open')
   elseif not menus.getMode() then print('UI chest closed') end
  end""")
    # A character arriving at full health consumes the potion but cannot
    # gain health. Do not accept unchanged health for an injured character.
    potion = "if inv:countOf(core.getFormId('Oblivion.esm',0x9310))==0"
    parts[10] = change(parts[10], potion + " and hp>initial then print('Joined potion healed health='..hp) end",
                       potion + """ then
  if hp>initial then print('Joined potion healed health='..hp)
  elseif initial>=Actor.stats.dynamic.health(self).base and hp==initial then
   print('Joined potion consumed at full health='..hp)
  end
 end""")
    text = change(parts[11], "util.vector3(1052,1280,-68)", "util.vector3(1195,1280,-68)")
    point = text.index("util.vector3(1052,1900,-68)")
    marker = "if math.sqrt(d.x*d.x+d.y*d.y)<70 then"
    check = """local zombie=nearby.getObjectByFormId(core.getFormId('Oblivion.esm',0x491fc))
  if math.sqrt(d.x*d.x+d.y*d.y)<70 or zombie and zombie:isValid() and (zombie.position-self.position):length()<=130 then"""
    head, tail = text[:point], text[point:]
    if marker not in tail:
        raise ValueError("Missing zombie approach")
    parts[11] = head + tail.replace(marker, check, 1)


def approach(parts, segment, phase=1):
    text = parts[segment]
    begin = text.index(f"local function phase{phase}()") if phase > 1 else 0
    i = text.index("local step=1", begin)
    j = text.index(" if step<=#points then", i)
    end = text.index(" if frame%15==0 then", j)
    bind = f"local observe=ui.corridor({segment},points,aim,print)"
    parts[segment] = text[:i] + bind + text[i + len("local step=1"):j] + " observe()\n" + text[end:]


def lower_patrol(parts):
    marker = "if Actor.isDead(rat) then print('Joined northern rat dead') end"
    parts[24] = change(parts[24], marker, """if Actor.isDead(rat) then
  print('Joined northern rat dead')
 elseif rat.position.x> -3480 and self.position.x< -3850 and distance>570 then
  print('Joined northern patrol ahead')
 end""")
    parts[25] = change(parts[25], marker, "if Actor.isDead(rat) then print('Joined northern patrol both dead') end")


def targets(parts):
    # The original aim point at standing eye level misses most rats.
    for n, text in enumerate(parts):
        height = 72 if n == 11 else 35
        text = text.replace("aim(rat.position+util.vector3(0,0,100))", f"aim(rat.position+util.vector3(0,0,{height}))")
        text = text.replace("target.position+util.vector3(0,0,100)", "target.position+util.vector3(0,0,35)")
        marker = "if f then print('Joined northern rat facing') end"
        reach = 111 if n in (14, 19, 21, 24, 25, 31, 33) else 137
        action = f"distance>{reach} and 'run' or 'fight'"
        if n in (17, 33):
            helper = "guardApproach" if n == 17 else "cavernApproach"
            text = change(text, "local x,y,f=aim(rat.position+util.vector3(0,0,35))",
                          f"local goal,action=ui.{helper}(rat,distance)\n local x,y,f=aim(goal)")
            if n == 33:
                text = change(text, marker, marker + "\n if action=='regrouped' then print('UI cavern regrouped') end")
            action = "action"
        parts[n] = text.replace(marker, marker + "\n if frame%2==0 then print('UI target '.."
                                f"(math.abs(x)>=960 and 'align' or {action})) end")
    for n, form in ((14, "0x38173"), (16, "0x38171"), (16, "0x38176"), (17, "0x38175"),
                    (19, "0x159838"), (24, "0x159832"), (25, "0x38174")):
        marker = f"local rat=nearby.getObjectByFormId(core.getFormId('Oblivion.esm',{form}))"
        parts[n] = change(parts[n], marker, marker + f"\n rat=ui.rat({n},rat,{form})")
    for n in (14, 16, 19, 21, 24, 25):
        text = parts[n]
        start = text.index("local function phase6()") if n == 16 else 0
        marker = "local x,y,f=aim(rat.position+util.vector3(0,0,35))"
        replacement = f"local goal\n goal,distance=ui.ratGoal({n},rat,distance)\n local x,y,f=aim(goal)"
        parts[n] = text[:start] + change(text[start:], marker, replacement)
    marker = "local nearThreat=target and distance<=350"
    text = change(parts[15], marker, "target,distance=ui.westThreat(target,distance)\n " + marker
                  + "\n print('UI rat '..(target and distance<=170 and 'fight' or 'approach'))")
    text = change(text, "if nearThreat then approach=target.position+util.vector3(0,0,35)",
                  "if nearThreat then approach=ui.ratGoal(15,target,distance)")
    text = change(text, "approach=util.vector3(points[step].x,points[step].y,self.position.z+100)",
                  "approach=ui.westApproach(step,points[step])")
    parts[15] = change(text, "if movingTime>=.25 or (target and distance<=150) or cleared then",
                       "if movingTime>=.62 or (target and distance<=150) or cleared or step>#points then")
    phase = parts[20].index("local function phase3()")
    leg = change(parts[20][:phase], "local step=1", "points=ui.returnPath(points)\nlocal step=1")
    parts[20] = leg + parts[20][phase:]
    parts[22] = change(parts[22], "aim(util.vector3(p.x,p.y,self.position.z+100))",
                       "aim(ui.leavePillar(step,p))")
    for n in (20, 39, 43):
        marker = "if hp>=79.99 then print('Joined zombie health restored') end"
        text = change(parts[n], "local previous=nil", f"local recovery=ui.recovery({n})\nlocal previous=nil")
        parts[n] = change(text, marker, marker + "\n recovery(hp)")
    for old, new in (("homeDistance>100 and (tagged or closeOther)", "homeDistance>520 and closeOther"),
                     ("target and distance<=150", "target and distance<=111"),
                     ("and distance and distance<=150", "and distance and distance<=111"),
                     ("elseif hp<55 and mp>=19", "elseif hp<67 and mp>=19")):
        parts[41] = change(parts[41], old, new)
    parts[42] = change(parts[42], "aim(rat.position+util.vector3(0,0,35))", "aim(ui.cavernShot(rat))")
    parts[44] = change(parts[44], "elseif distance<=150 then choice='attack'",
                       "elseif distance<=111 then choice='attack'")


def exit_route(parts):
    marker = "print('Adaptive route complete')"
    text = change(parts[55], marker, marker + "\n  print('UI passage align')")
    parts[55] = change(text, "local x,y=aim(util.vector3(p.x,p.y,self.position.z+100))",
                       "local x,y=ui.escortPassage(step,p,aim)")
    marker = "print(string.format('Baurus activation aim x=%d y=%d',x,y))"
    parts[62] = change(parts[62], marker, marker + "\n  ui.greetBaurus(b,x,y)")
    parts[64] = change(parts[64], "5011.9,9344.1,-1440", "5055.0,9344.1,-1440")
    text = parts[65]
    for relation in ("<=", ">"):
        marker = "(rat.position-self.position):length()" + relation
        text = change(text, marker + "100", marker + "97")
    text = change(text, "local point=approachPath[approachCursor]",
                  "local point=ui.stairs(approachPath[approachCursor],rat)")
    # The last waypoint can be reached while waiting for the camera to settle.
    # Finish that iteration without taking another step over the edge.
    marker = "print('Adaptive route complete')"
    text = change(text, marker, marker + "\n  print('UI bridge stop')")
    marker = "local x,y=aim(util.vector3(p.x,p.y,self.position.z+100))"
    parts[65] = change(text, marker, marker + "\n  x,y=ui.bridge(step,x,y,aim)")
    text = change(parts[66], "local step=1", "local step=1\nlocal bankSteps=nil")
    text = change(text, " frame=frame+1", """ frame=frame+1
 if not bankSteps and (frame==5 or frame%30==0) then
  local route,count=ui.returnBank(points)
  if route then
   points=route
   bankSteps=count
   print('Adaptive route ready')
  end
 end
 if not bankSteps then return end""")
    text = change(text, " if frame==5 then print('Adaptive route ready') end\n", "")
    text = change(text, "math.sqrt(d.x*d.x+d.y*d.y)<25",
                  "math.sqrt(d.x*d.x+d.y*d.y)<25 and (step>bankSteps or math.abs(d.z)<60)")
    marker = "print('Adaptive route complete')"
    text = change(text, marker, marker + "\n  print('UI bank align')")
    marker = "print(string.format('Adaptive route aim x=%d y=%d point=%d',x,y,step))"
    parts[66] = change(text, marker, marker + "\n  print('UI bank '..ui.bankAction(foe,p,x,step>bankSteps))")
    text = change(parts[67], "local p=points[step]", "local p=ui.upperTunnel(step,points[step])")
    index = text.index("local step=1")
    marker = "frame=frame+1"
    if marker not in text[index:]:
        raise ValueError("Missing grate approach")
    text = text[:index] + text[index:].replace(marker, marker + "\n ui.grate(step,frame,points[step])", 1)
    marker = "cameraFrame=cameraFrame+1"
    parts[67] = change(text, marker, marker + "\n if n>=2 and cameraFrame%3==0 then ui.status(n) end")


def adapt_observer(source):
    # The scenario runner expands its command and embedded files with
    # str.format. Edit plain Lua and quote literal table braces exactly once.
    chunks = re.split(r"^(?=local function segment\d+\(\)\n)", source.format(), flags=re.MULTILINE)
    if len(chunks) != 68 or any(not chunks[n].startswith(f"local function segment{n}()") for n in range(1, 68)):
        raise ValueError("Expected 67 scoped sewer observers")
    opening(chunks)
    lower_patrol(chunks)
    targets(chunks)
    approach(chunks, 13)
    approach(chunks, 16, 5)
    approach(chunks, 18)
    approach(chunks, 23)
    approach(chunks, 24)
    approach(chunks, 25)
    approach(chunks, 26)
    chunks[41] = change(chunks[41], " if done then choice='done'", """ if core.isWorldPaused() then choice='continue'
 elseif done then choice='done'""")
    chunks[41] = change(chunks[41], "if done then print('Patrol controlled encounter complete') end",
                        "if choice=='done' then print('Patrol controlled encounter complete') end")
    exit_route(chunks)
    header = "local ui=(function()\n" + HELPER.read_text() + "\nend)()\n"
    return (header + "".join(chunks)).replace("{", "{{").replace("}", "}}")
