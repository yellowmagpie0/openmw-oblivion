-- Read-only observations for the UI replays. The host sends
-- ordinary input based on these lines. Never set player controls or game state.
local camera = require('openmw.camera')
local core = require('openmw.core')
local nearby = require('openmw.nearby')
local self = require('openmw.self')
local Actor = require('openmw.types').Actor
local vec = require('openmw.util').vector3
local ui = {}

local function object(id)
    return nearby.getObjectByFormId(core.getFormId('Oblivion.esm', id))
end

local function nearest(ids, radius)
    local target
    for _, id in ipairs(ids) do
        local actor = object(id)
        if actor and actor:isValid() and actor.cell == self.cell and not Actor.isDead(actor) then
            local distance = (actor.position - self.position):length()
            if distance < radius then
                target, radius = actor, distance
            end
        end
    end
    return target, radius
end

local function units(radians)
    -- The generated replay profile uses 0.05 camera sensitivity.
    return math.max(-8192, math.min(8192, math.floor(radians * 5120 + .5)))
end

local function view()
    local transform = camera.getViewTransform():inverse()
    local eye = transform:apply(vec(0, 0, 0))
    return eye, transform:apply(vec(0, 0, -1)) - eye
end

local function pitch(v)
    return math.atan2(v.z, math.sqrt(v.x * v.x + v.y * v.y))
end

-- Shopkeepers can move while serving. Observe the direction for the
-- replay's normal camera, movement and activation inputs.
local function approach(id, label, reach)
    if core.isWorldPaused() then return end
    local merchant = object(id)
    if not merchant or not merchant:isValid() or merchant.cell ~= self.cell then return end
    local eye, f = view()
    local d = merchant.position + vec(0, 0, 67) - eye
    local x = units(math.atan2(f.y * d.x - f.x * d.y, f.x * d.x + f.y * d.y))
    local y = units(pitch(f) - pitch(d))
    local distance = (merchant.position - self.position):length()
    local action = 'align'
    if math.abs(x) < 390 and math.abs(y) < 530 then
        if distance < reach then action = 'ready'
        elseif distance < 190 then action = 'step'
        else action = 'walk' end
    end
    print(string.format('%s aim x=%d y=%d range=%.1f', label, x, y, distance))
    print(label .. ' approach ' .. action)
end

function ui.approachMerchant(id)
    -- Edgar can stand across the counter, about 128 units from
    -- the player. Keep a margin within the game's 150-unit reach.
    approach(id, 'Merchant', 140)
end

-- Older Fire and Steel recordings wait for these exact observations.
function ui.approachSmith()
    approach(0x234fc, 'Smith', 110)
end

function ui.greetBaurus(baurus, x, y)
    local distance = (baurus.position - self.position):length()
    local action = 'wait'
    if not core.isWorldPaused() then
        if math.abs(x) > 360 or math.abs(y) > 460 then action = 'turn'
        elseif distance > 145 then action = 'approach'
        elseif distance > 105 then action = 'step'
        else action = 'talk' end
    end
    print('UI Baurus ' .. action .. ' distance=' .. distance .. ' player=' .. tostring(self.position)
        .. ' target=' .. tostring(baurus.position))
end

function ui.north()
    local _, v = view()
    local gain = camera.getMode() == camera.MODE.FirstPerson and 1 or 2
    print('Fresh passage aim x=' .. units(math.atan2(-v.x, v.y) * gain) .. ' y=' .. units(pitch(v)))
    if math.abs(v.x) < .012 and v.y > .96 and math.abs(v.z) < .03 then
        print('Fresh passage facing north')
    end
end

function ui.status(segment)
    if segment == 49 then
        local menus = require('openmw.interfaces').UI
        local mode = menus.getMode()
        if mode == menus.MODE.Dialogue then print('UI torch dialogue')
        elseif not mode and not core.isWorldPaused() then print('UI torch play') end
    end
    local stats = Actor.stats.dynamic
    local heal = stats.health(self).current < (segment == 11 and 65 or 49) and stats.magicka(self).current >= 19
    print('UI weapon ' .. (Actor.getStance(self) == Actor.STANCE.Weapon and 'drawn' or 'sheathed'))
    print('UI view ' .. (camera.getMode() == camera.MODE.FirstPerson and 'first' or 'third'))
    print('UI response ' .. (core.isWorldPaused() and 'continue' or heal and 'heal' or 'fight'))
end

-- If a patrol catches up during the healing sequence, aim, defend, then
-- recheck health. These are targets for the recorded Imperial character.
local patrols = { [20] = {0x38818}, [39] = {0x3b518}, [43] = {0x3b52f, 0x3b52e, 0x3b541, 0x3b543} }
function ui.recovery(segment)
    local sustained = 0
    return function(hp)
        local hostile, distance = nearest(patrols[segment], segment == 39 and 1250 or 275)
        local action = 'rest'
        local x, y = 0, 0
        local mp = Actor.stats.dynamic.magicka(self).current
        if hp < 79.95 or core.isWorldPaused() then sustained = 0 end
        if core.isWorldPaused() then
            action = 'continue'
        elseif hostile then
            local eye, v = view()
            local height = segment == 20 and 35 or segment == 39 and 68 or 73
            local goal = hostile.position + vec(0, 0, height)
            if segment == 39 and self.position.x < 3870 and distance > 280 then
                goal = vec(3945, 1390, self.position.z + 90)
            end
            local d = goal - eye
            x = units(math.atan2(v.y * d.x - v.x * d.y, v.x * d.x + v.y * d.y))
            y = units(pitch(v) - pitch(d))
            if hp < 35 and mp >= 19 then action = 'cast'
            elseif math.abs(x) > 900 or math.abs(y) > 1050 then action = 'turn'
            elseif distance > 109 then action = 'go'
            else action = 'hit' end
        elseif hp >= 79.95 then
            sustained = sustained + 1
            if sustained >= 16 then print('UI recovery done ' .. segment) end
        elseif mp >= 19 then
            action = 'cast'
        end
        print(string.format('UI recovery aim x=%d y=%d', x, y))
        print('UI recovery ' .. action)
    end
end

-- A patrol can reach the player before the two rats on the other side
-- of the corner. Keep the original target unless an attacker is closer.
function ui.westThreat(target, distance)
    local patrol, d = nearest({0x38175, 0x38176, 0x38818}, math.min(distance or 170, 170))
    if patrol then return patrol, d end
    return target, distance
end

function ui.rat(segment, original, id)
    if segment == 24 or segment == 25 then
        local first, second = object(0x38174), object(0x159832)
        assert(first and second and first:isValid() and second:isValid(), 'Missing lower patrol')
        -- Either one may arrive first. Segment 25 always selects the live
        -- one if there is one. Its victory gate requires both deaths.
        if Actor.isDead(first) then return segment == 24 and first or second end
        if Actor.isDead(second) then return segment == 24 and second or first end
        if (first.position - self.position):length() < (second.position - self.position):length() then
            return first
        end
        return second
    end
    local distance = (original.position - self.position):length()
    if segment == 14 and not Actor.isDead(original) then
        -- Either guard can leave the north opening and pin the player
        -- against the chest before the original target comes into reach.
        return nearest({0x38171, 0x38172}, math.min(distance, 178)) or original
    elseif (segment == 17 or segment == 19) and not Actor.isDead(original) then
        -- The west patrol can intercept us in the low corridor or block
        -- the route south at the root. Finish the original rat before
        -- advancing, even when we had to fight the patrol first.
        return nearest({0x38818}, math.min(distance, 178)) or original
    elseif id == 0x38176 and not Actor.isDead(original) then
        -- The lower patrol can reach the upper pillar before the guard.
        return nearest({0x38175, 0x38818, 0x159838}, math.min(distance, 198)) or original
    elseif id == 0x38171 then
        return nearest({0x38175}, Actor.isDead(original) and 485 or math.min(485, distance)) or original
    end
    return original
end

-- The guard can stay on the ledge above the low corridor. A swing
-- from below sometimes connects but pushes it out of reach.
function ui.guardApproach(rat, distance)
    if rat.position.z > self.position.z + 80 and distance < 202 then
        -- Jump to clear the wall. Aim before takeoff and compensate
        -- for the height gained by the time the spell is released.
        return rat.position - vec(0,0,18), 'flare'
    end
    return rat.position + vec(0,0,35), distance > 111 and 'run' or 'fight'
end

-- This patrol sometimes reaches the far side of the rock wall before
-- we enter the cavern. Follow the southern passage from the next leg,
-- then return to its entrance so the regular corridor checks still run.
function ui.cavernApproach(target, distance)
    local p, r = self.position, target.position
    if Actor.isDead(target) then
        if p.x < 1090 then return p, 'regrouped' end
        if p.y > 2020 then return vec(2020, 1890, p.z + 100), 'run' end
        if p.y > 1690 then return vec(1930, 1570, p.z + 100), 'run' end
        return vec(905, 1600, p.z + 100), 'run'
    end
    if distance > 240 and r.x > 1070 then
        if p.x < math.min(r.x - 125, 1840) then
            if p.x < 640 then return vec(760, 1790, p.z + 100), 'run' end
            if p.y > 1690 then return vec(p.x + 60, 1510, p.z + 100), 'run' end
            return vec(math.min(p.x + 420, r.x), p.x < 1400 and 1540 or 1635, p.z + 100), 'run'
        end
        -- Follow the patrol through the opening west of the pillar.
        if r.y > 1930 and p.y < 1950 then return vec(2040, 2040, p.z + 100), 'run' end
    end
    return r + vec(0, 0, 35), distance > 111 and 'run' or 'fight'
end

local aroundPillar = {
    vec(-3030,4470,-260), vec(-3360,4469,-260), vec(-3510,4240,-255), vec(-3450,3930,-254),
    vec(-3670,3920,-254), vec(-3828,4048,-254), vec(-4115,3980,-258),
}

local aroundTunnel = {
    vec(-3517,1999,-445), vec(-3475,2133,-445), vec(-3358,2289,-445), vec(-3190,2287,-445),
    vec(-3026,2311,-445), vec(-2849,2300,-445), vec(-2734,2189,-445), vec(-2695,2068,-445),
    vec(-2738,1879,-445), vec(-2719,1708,-445), vec(-2733,1537,-445), vec(-2741,1304,-445),
    vec(-2744,1197,-445), vec(-2759,1091,-445),
}

local cursor = {}
local function waypoint(segment, path, margin)
    local index = cursor[segment] or 1
    if path[index] and (path[index] - self.position):length() < margin then
        index = index + 1
        cursor[segment] = index
    end
    return path[index], index
end

-- Use world landmarks only while a wall blocks the approach. The camera
-- tracks the live creature again as soon as it is in reach.
function ui.ratGoal(segment, rat, distance)
    local p, r = self.position, rat.position
    local goal = r + vec(0, 0, 35)
    if segment == 8 then
        -- A rat rounding the north side can stop behind the stone corner.
        -- Clear its east edge before turning toward the upper landing.
        if p.x < 846 and p.y < 490 and r.y > 570 and distance > 150 then
            goal = vec(905, 486, p.z + 100)
        else
            goal = r + vec(0, 0, 100)
        end
    elseif segment == 14 then
        -- The patrol can be on our side of the opening. Only go north
        -- to clear the wall if the rat is actually past it.
        if r.x > 70 and r.y < 3800 and distance > 150 then
            -- Pass west of the timber post at the bottom of the slope.
            -- When the rat waits south of the post, cross to the east
            -- side before turning back or the approach repeats forever.
            if p.x < -65 and p.y < 3665 then
                goal = vec(-119, 3730, p.z + 100)
            elseif r.y < 3620 and p.x < 70 and p.y < 3800 then
                goal = vec(132, 3720, p.z + 100)
            end
        elseif r.x > 70 and r.y >= 3800 and r.y <= 4130 and p.y < 4020 and distance > 125 then
            -- A rat in the east alcove can stay behind the chest. Pass
            -- the timber post first and approach up the east wall.
            if p.y < 3665 and p.x < -65 then
                goal = vec(-119, 3730, p.z + 100)
            elseif p.x < 110 then
                goal = vec(153, 3750, p.z + 100)
            end
        elseif r.y > 3910 and p.y < 3910 and distance > 230 then
            goal = vec(-150, 3960, p.z + 100)
        elseif r.y > 4130 and r.x > -90 and distance > 145 then
            if p.y < 4090 then goal = vec(-198, 4140, p.z + 96)
            elseif p.y < 4195 then goal = vec(-131, 4250, p.z + 96) end
        end
    elseif segment == 15 and r.y > 4380 and p.y < 4320 and distance > 170 then
        if p.x > -650 then goal = vec(-711, 4180, p.z + 100)
        else goal = vec(-718, 4380, p.z + 100) end
    elseif segment == 16 and p.x > -2700 and r.x < -2700 and distance > 150 then
        if p.y < 4420 and p.z < -290 then goal = vec(-2500, 4515, p.z + 100)
        elseif p.y >= 4420 or p.z < -290 then goal = vec(-2765, 4508, p.z + 100) end
    elseif (segment == 19 or segment == 21) and r.x > -3290 then
        -- Either encounter can find a rat still east of the column.
        -- Stay on that side when coming from the ramp. From the west
        -- room, return through the open northern passage first.
        if distance > 175 then
            if p.x < -3350 and p.y < 4390 then goal = vec(-3470,4470,p.z + 100)
            elseif p.x < -3100 or (p.x > -2950 and p.y > 4390 and r.x < -2950) then
                goal = vec(-3030,4470,p.z + 100)
            end
        end
    elseif segment == 19 then
        local nextPoint, index = waypoint(segment, aroundPillar, 62)
        if nextPoint and distance > 225 and (r - nextPoint):length() < distance + 115 then
            goal = vec(nextPoint.x, nextPoint.y, p.z + 100)
        end
        if r.x > -3910 and r.x < -3500 and r.y < 3660 and p.x < -3350 and p.y < 4090
                and p.y > 3550 and distance > 155 then
            goal = vec(-3455, 3432, p.z + 95)
        end
        -- The western root divides the room. Follow the open northern
        -- passage used by the next descent when the rat is on its far side.
        if r.x < -4660 and r.y < 3780 and p.x < -3900 and distance > 150 then
            if p.x > -4540 then goal = vec(-4600,3984,p.z + 100)
            elseif p.x > -4690 then goal = vec(-4730,3866,p.z + 100) end
        elseif r.x < -4230 and r.y < 3660 and p.x < -3900 and p.y > 3570 and distance > 160 then
            if p.x > -4360 then goal = vec(-4440, 3978, p.z + 100)
            else goal = vec(-4450, 3450, p.z + 100) end
        end
        if index <= 4 and p.y < 3840 and p.y > 3550 and r.y < 3510 and distance > 155 then
            goal = vec(-3415, 3510, p.z + 92)
        end
        -- The western passage also crosses this band. Once past the
        -- pillar, turning back east here wedges the player against it.
        if index <= 4 and p.x < -3460 and p.y > 4010 and p.y < 4190 and r.y < 4110 then
            goal = vec(-3440, 3890, p.z + 95)
            distance = math.max(distance, 240)
        end
    elseif segment == 24 then
        if r.x > -4310 and distance > 176 then
            if p.x < -3650 then goal = vec(math.min(-3575, p.x + 225), 1926, p.z + 94)
            elseif p.x < -3545 then goal = vec(-3499, 1997, p.z + 94) end
        elseif p.y < 2180 and r.y > 2250 and distance > 155 then
            goal = vec(-4520, p.y < 2000 and 2025 or 2280, p.z + 94)
        end
    elseif segment == 25 then
        -- The survivor can still be in the west alcove after the other
        -- rat intercepted us. Retrace the passage on the level floor
        -- before turning north. The eastern tunnel goes behind a wall.
        if r.x < -3500 and r.y > 1700 and p.x < -3430 then
            if r.x < -4320 and p.x > -4400 and distance > 165 then
                goal = vec(-4490, 1925, p.z + 94)
            end
            return goal, distance
        end
        local nextPoint, index = waypoint(segment, aroundTunnel, 72)
        if nextPoint and distance > 280 then goal = vec(nextPoint.x, nextPoint.y, p.z + 100) end
        if index >= 11 and r.x < -2950 and r.y > 1100 and r.y < 1700 then
            goal = r + vec(0, 0, 35)
            if p.x > -2900 and distance > 160 then goal = vec(-2963, 1589, p.z + 94) end
        end
    end
    return goal, distance
end

function ui.leavePillar(step, point)
    local p = self.position
    if step == 1 and p.x > -3350 then
        -- The east rat can retreat all the way down to the lower floor.
        -- Take the same ramp as on the outward approach before turning
        -- west. A diagonal shortcut runs into the side of the landing.
        if p.x > -2680 and p.z < -275 then
            if p.x > -2550 and p.y < 4550 then return vec(-2450,4650,p.z + 100) end
            if p.y < 4500 then return vec(-2630,4585,p.z + 100) end
            return vec(-2690,4530,p.z + 100)
        end
        if p.y < 4390 then return vec(-3030,4470,p.z + 100) end
        return vec(-3410,4469,p.z + 100)
    end
    return vec(point.x,point.y,p.z + 100)
end


function ui.returnPath(points)
    local p = self.position
    if p.y < 4110 and p.x < -3650 then
        return {vec(math.min(-3720, p.x),3978,-254), vec(-3780,3978,-254), vec(-3630,3910,-254),
                vec(-3450,3930,-254), vec(-3450,4130,-254)}
    elseif p.x < -3340 then
        -- Stop on the west side before the final turn. Overlapping arrival
        -- radii can consume the next target while W is still being released.
        return {vec(-3450,p.y,-254), vec(-3450,4080,-254), vec(-3450,4215,-254),
                vec(-3450,4350,-254), vec(-3376,4478,-260)}
    end
    return points
end

-- If both rats run past the column, retrace the open east side before
-- turning south. The first waypoint still needs to be reached in person.
function ui.westApproach(step, point)
    local p = self.position
    if step == 1 and p.y > 3790 then
        -- A long chase can end north of the partition. Walk back across
        -- the open landing before taking the south passage at its east end.
        if p.y > 4130 and p.x > -158 then return vec(-244,4220,p.z+100) end
        if p.y > 4040 then return vec(-201,3990,p.z+100) end
        if p.x < -160 then return vec(-90,p.y,p.z+100) end
        return vec(-128,3690,p.z+100)
    end
    return vec(point.x,point.y,p.z+100)
end

-- The second cavern goblin can stop on either side of a pillar. Line
-- up the single-use scroll from the ledge before opening the spell list.
function ui.cavernShot(target)
    local p = self.position
    local aim = target.position + vec(0,0,72)
    local ray = nearby.castRay(p + vec(0,0,95), target.position + vec(0,0,48), {ignore=self})
    if not ray.hit or ray.hitObject == target then
        print('UI cavern shot clear')
    elseif p.x < 4440 then
        print('UI cavern shot advance')
        -- The patrol can leave the player west of the ledge. Follow the
        -- approach from the corridor before aiming down at the target.
        return vec(4589, 2872, p.z + 100)
    else
        print('UI cavern shot sidestep')
    end
    return aim
end

function ui.eastApproach(step, point)
    local p = self.position
    if step == 1 and p.x < -4320 then
        -- A chase can end south of the passage. The raised lip at
        -- (-4400,1870) blocks an oblique approach from this side.
        -- Rejoin the level part of the floor before turning east.
        if p.y < 1900 then return vec(-4550,1945,p.z+100) end
        if p.y > 1980 then return vec(-4525,1915,p.z+100) end
        return vec(-4130,1920,p.z+100)
    end
    return vec(point.x,point.y,p.z+100)
end

-- Rejoin the tunnel where the fight ended. A rat can lead the player
-- behind the stone wall south of waypoint 11. Return through the arch.
function ui.corridor(segment, points, aim, report)
    local label = ({[13]='UI pillar', [16]='UI path', [18]='UI west',
                    [23]='UI descent', [24]='UI patrol', [25]='UI east', [26]='UI cave'})[segment]
    local step, best = 1, math.huge
    local lower = false
    if segment == 26 then
        lower = self.position.y < 1570 and self.position.x < -2950
        for i, point in ipairs(points) do
            local distance = (point - self.position):length()
            if distance < best then best, step = distance, i end
        end
    end
    return function()
        local p = self.position
        local future = points[step]
        -- A rat can reach the player as soon as the second point is passed.
        -- Hand control to the encounter without reporting a false arrival.
        if segment == 24 and step == 3 and nearest({0x38174, 0x159832}, 140) then
            report('Joined northern patrol intercepted')
            step, future = step + 1, nil
        end
        if lower then
            step = 11
            if p.y < 1500 and p.x < -3020 then future = vec(-3085,1543,p.z)
            elseif p.x < -2850 then future = vec(-2790,1590,p.z)
            else lower, future = false, points[step] end
        end
        if not future then
            report(label .. ' aim x=0 y=0')
            report(label .. ' align')
            return
        end
        local d = future - p
        local target, radius
        local reach = 138
        if segment == 13 and step >= 4 then
            -- A rat sometimes runs down the steps before the room encounter.
            -- Keep the current waypoint until the path is clear again.
            target, radius = nearest({0x38173, 0x38171, 0x38172}, step >= 5 and 245 or 100)
            reach = 110
        elseif segment == 16 then
            target, radius = nearest({0x38176, 0x38818, 0x159838, 0x38175}, step >= 4 and 338 or 221)
        elseif segment == 18 then
            -- A second rat may follow the first up the ramp. Step clear
            -- of the timber on the left before crossing the lower floor.
            target, radius = nearest({0x38818, 0x38175, 0x159838}, 185)
            reach = 111
            if step == 1 then
                if p.x > -1580 and p.y > 4715 then future = vec(-1626,4660,p.z)
                -- When the guard was already dead, the previous fight
                -- can end south of the pillar. Retrace the west side
                -- before turning east toward the foot of the ramp.
                elseif p.x < -2860 and p.y < 4200 then future = vec(-2988,4260,p.z)
                elseif p.x < -2730 and p.y < 4430 then future = vec(-2749,4500,p.z) end
            end
        elseif segment == 23 then
            -- A rat coming up the steps can push the player past the
            -- bend. Deal with contact and then steer back to that point.
            target, radius = nearest({0x38174, 0x159832}, 158)
        elseif segment == 25 or segment == 26 and step == 1 and p.x < -4320 then
            -- The surviving rat can block the doorway before the east
            -- approach starts. Clear contact before advancing the route.
            if segment == 25 then target, radius = nearest({0x38174, 0x159832}, 138) end
            future = ui.eastApproach(step, future)
        end
        if step == 15 and p.y > 1020 and p.x > -2745 then future = vec(-2765,1035,p.z) end
        local margin = (segment == 23 or segment == 24) and 55 or 63
        if not target and not lower and math.sqrt(d.x*d.x + d.y*d.y) < margin then
            report('Joined corridor waypoint ' .. step .. ' reached ' .. tostring(p))
            step = step + 1
        end
        local x, y = aim(target and target.position + vec(0,0,35) or vec(future.x,future.y,p.z+100))
        report(label .. ' aim x=' .. x .. ' y=' .. y)
        report(label .. ' ' .. (math.abs(x) >= 850 and 'align' or target and radius < reach and 'hit' or 'run'))
    end
end

function ui.escortPassage(step, point, aim)
    local foe = nearest({0x1770c, 0x17752}, 118)
    local p = self.position
    local delta = point - p
    local x, y = aim(foe and foe.position + vec(0, 0, 75) or vec(point.x, point.y, p.z + 100))
    local action = ui.bankAction(false, point, x)
    if foe then
        action = math.abs(x) < 400 and math.abs(y) < 540 and 'strike' or 'align'
    elseif math.abs(x) < 500 and (step == 6 and delta:length() < 90
        or step == 7 and delta.z > 45 and delta:length() < 160) then
        action = 'jump'
    end
    print('UI passage ' .. action)
    return x, y
end

function ui.stairs(point, rat)
    -- The collision edge of the stone stairs lies inside the navigation mesh.
    if self.position.y > 426 and rat.position.y > 925 then
        -- Stay on the approach to the lower bank across the old x boundary.
        if self.position.y >= 996 and self.position.z > rat.position.z + 64 then
            return rat.position
        end
        if self.position.x < -905 then
            if self.position.y < 996 then return vec(-1004,1036,6543) end
            return rat.position
        end
    end
    return point
end

function ui.bridge(step, x, y, aim)
    local action = 'step'
    if step >= 11 then
        -- Either goblin can intercept the crossing. The rats can follow
        -- onto the bridge too, but do not chase them over the edge.
        local foe, distance = nearest({0x66a02, 0x66a03}, 185)
        local rat = nearest({0x666a7, 0x66a04}, math.min(distance, 97))
        if rat then
            x, y = aim(rat.position + vec(0,0,25))
            action = math.abs(x) > 850 and 'turn' or 'strike'
        elseif foe then
            x, y = aim(foe.position + vec(0,0,58))
            action = math.abs(x) > 850 and 'turn' or distance <= 111 and 'strike' or 'step'
        end
    end
    print('UI bridge ' .. action)
    return x, y
end

function ui.returnBank(points)
    local p = self.position
    if p.z < points[1].z - 32 then
        -- The channel lies below the stone rim. Take the navigable slope
        -- back to the recorded route when the player has dropped down.
        local status, path = nearby.findPath(p, points[1], {
            agentBounds = Actor.getPathfindingAgentBounds(self),
            includeFlags = nearby.NAVIGATOR_FLAGS.Walk + nearby.NAVIGATOR_FLAGS.Swim,
            destinationTolerance = 16,
        })
        print('UI lower bank route status ' .. tostring(status) .. ' points=' .. #path)
        if status ~= nearby.FIND_PATH_STATUS.Success or #path < 2 then return nil end
        local route = {}
        for _, point in ipairs(path) do
            if (point - p):length() > 24 then table.insert(route, point) end
        end
        local count = #route
        for _, point in ipairs(points) do table.insert(route, point) end
        return route, count
    end
    local route
    if p.x < -905 and p.y > 428 then
        route = {vec(-997,510,6542), vec(-997,360,6542), vec(-892,354,6582),
                 vec(-786,353,6612), vec(-686,350,6612), vec(-549,348,6542)}
        if p.y > 889 then table.insert(route, 1, vec(-1005,921,6543)) end
    elseif p.y > 1065 then
        -- If the rat came down the opposite bank, retrace the narrow side
        -- of the stone rim. A diagonal from the fight catches on its lip.
        route = {vec(-509,1030,6543), vec(-519,867,6543)}
        if p.y > 1340 then table.insert(route, 1, vec(-495,1295,6543)) end
    else
        return points, 0
    end
    for _, point in ipairs(points) do table.insert(route, point) end
    return route, 0
end

function ui.bankAction(foe, point, x, bank)
    if math.abs(x) > 800 then return 'align' end
    if foe then return 'strike' end
    local d = point - self.position
    if d.x*d.x + d.y*d.y > 95*95 then return 'walk' end
    -- The last rat can lead the player into the channel, 110 units
    -- below the rim. Jump at the wall, after turning towards the bank.
    if bank and d.z > 75 then return 'jump' end
    return 'step'
end

function ui.upperTunnel(step, point)
    -- Finish the northward turn before aiming east. A short third
    -- stride leaves the player pressed against the inside corner.
    local p = self.position
    if step == 4 and p.x < 415 and p.y < 2010 then
        return vec(393,2035,p.z + 100)
    end
    return point
end

local lastChannelX
function ui.grate(step, frame, target)
    if frame % 2 == 0 and not (self.cell and self.cell.isExterior) then
        local blocked = step == 1 and frame > 152 and self.position.y > 1687 and self.position.y < 1704
        print('Gate act ' .. (blocked and 'activate' or 'walk'))
        -- A stride can end below either raised lip. At the second seam
        -- let a moving player step over it before requesting a jump.
        local p = self.position
        local first = step == 5 and p.x > 718 and p.x < 746
        local second = step == 6 and p.x > 1636 and p.x < 1660
            and lastChannelX and math.abs(p.x - lastChannelX) < 1
        local below = p.z < 6880 and (first or second)
        lastChannelX = p.x
        local close = target and (p.x-target.x)^2 + (p.y-target.y)^2 < 220^2
        print('Channel act ' .. (below and 'jump' or close and 'step' or 'run'))
    end
end

return ui
