-- Drive the local player only. Read a new instruction after each acknowledgement.
local self = require('openmw.self')
local core = require('openmw.core')
local vfs = require('openmw.vfs')
local camera = require('openmw.camera')
local util = require('openmw.util')
local nearby = require('openmw.nearby')
local types = require('openmw.types')
local controls = require('openmw.interfaces').Controls
local route, waypoint, refresh, elapsed
local reach, seen, op, point, actor, height, last, stuck
local poll, trace, sneak = 0, 0, false

local function finish()
    self.controls.movement, self.controls.sideMovement, self.controls.jump = 0, 0, false
    op = nil
    print('Course arrived ' .. seen)
end

local function read()
    local f = vfs.open('course.txt')
    local line = f:read('*l')
    f:close()
    if not line or line == '' or line == seen then return end
    refresh, elapsed = 0, 0
    seen, last, stuck, point, actor = line, self.position, 0, nil, nil
    local a = {}
    for s in line:gmatch('%S+') do a[#a+1] = s end
    op = a[2]
    if op == 'trek' or op == 'vault' or op == 'step' or op == 'dive' then
        point = util.vector3(tonumber(a[3]), tonumber(a[4]), tonumber(a[5]))
    elseif op == 'defend' then
        -- Gate reinforcements have dynamic references. Only approach a
        -- living actor of the requested base, never a nearby ally.
        local base = core.getFormId('Oblivion.esm', tonumber(a[3], 16))
        local nearest = 2200
        for _, candidate in ipairs(nearby.actors) do
            if candidate.recordId == base and not types.Actor.isDead(candidate) then
                local distance = (candidate.position - self.position):length()
                if distance < nearest then nearest, actor = distance, candidate end
            end
        end
        height, reach = 45, 110
        if not actor then finish() end
    elseif op == 'blocker' then
        local id = core.getFormId('Oblivion.esm', tonumber(a[3], 16))
        local target = nearby.getObjectByFormId(id)
        local blocked = target and target:isValid() and types.Actor.objectIsInstance(target)
            and not types.Actor.isDead(target) and (target.position - self.position):length() < tonumber(a[4])
        print('Course blocked ' .. tostring(blocked or false))
        finish()
    elseif op == 'clock' then
        print('Course hour ' .. math.floor(core.getGameTime()/3600)%24)
        finish()
    elseif op == 'stance' then
        print('Course drawn ' .. tostring(types.Actor.getStance(self) == types.Actor.STANCE.Weapon))
        finish()
    elseif op == 'stand' or op == 'sneak' or op == 'idle' then
        sneak = op == 'sneak'
        finish()
    else
        actor = nearby.getObjectByFormId(core.getFormId('Oblivion.esm', tonumber(a[3], 16)))
        height = tonumber(a[4]) or 50
        reach = tonumber(a[5]) or 96
        if not actor or not actor:isValid() then
            op = nil
            print('Course unavailable ' .. seen)
        elseif op == 'locate' then
            print('Course location ' .. actor.cell.name .. ' ' .. tostring(actor.position))
            finish()
        end
    end
end

local function frame(dt)
    if core.isWorldPaused() then return end
    poll, trace = poll - dt, trace - dt
    if trace <= 0 then
        trace = 1
        print('Course player ' .. self.cell.name .. ' ' .. tostring(self.position) .. ' hp=' ..
            types.Actor.stats.dynamic.health(self).current)
    end
    if poll <= 0 then
        poll = .08
        read()
    end
    controls.overrideMovementControls(op ~= nil or sneak)
    if not op and not sneak then return end
    local c = self.controls
    c.movement, c.sideMovement, c.sneak, c.run, c.jump = 0, 0, sneak, not sneak, false
    if not op then return end
    if actor and not actor:isValid() then
        print('Course unavailable ' .. seen)
        op = nil
        return
    end
    local diff = (point or actor.position) - self.position
    local dist = math.sqrt(diff.x^2 + diff.y^2)
    if op == 'trail' then
        local yaw = math.atan2(diff.x, diff.y) - self.rotation:getYaw()
        yaw = math.atan2(math.sin(yaw), math.cos(yaw))
        sneak = diff:length() < 215
        c.sneak, c.run = sneak, not sneak
        c.yawChange = util.clamp(yaw, -dt*8, dt*8)
        c.movement = math.abs(yaw) < .65 and 1 or 0
        if diff:length() < 165 and actor.cell.name == self.cell.name then
            actor:activateBy(self)
            finish()
        end
        return
    end
    if op == 'defend' and types.Actor.isDead(actor) then
        finish()
        return
    end
    if op == 'focus' or op == 'aim' or op == 'defend' then
        local v = camera.getViewTransform():apply(actor.position + util.vector3(0, 0, height))
        local yaw = math.atan2(v.x, -v.z)
        local pitch = -math.atan2(v.y, math.sqrt(v.x^2 + v.z^2))
        c.yawChange = util.clamp(yaw, -dt*8, dt*8)
        c.pitchChange = util.clamp(pitch, -dt*5, dt*5)
        if op ~= 'aim' and dist > reach then
            c.movement = math.abs(yaw) < .5 and (op == 'defend' and 1 or .75) or 0
        elseif math.abs(yaw) < .08 and math.abs(pitch) < .10 then
            if op == 'defend' then print('Course in reach ' .. seen) end
            finish()
        end
        return
    end
    elapsed = elapsed + dt
    -- Let the player skirt an occupied waypoint while keeping activation range fixed.
    if (op ~= 'talk' and op ~= 'approach' or actor.cell.name == self.cell.name)
        and dist < (actor and 125 or op == 'trek' and 100 or (elapsed > 8 and 56 or 34)) and math.abs(diff.z) < (op == 'approach' and 70 or actor and 305 or 90) then
        if op == 'use' or op == 'talk' then actor:activateBy(self) end
        finish()
        return
    end
    if op == 'talk' or op == 'approach' or (op == 'trek' and elapsed > 9) then
        refresh = refresh - dt
        if refresh <= 0 then
            if actor then print('Course speaker ' .. actor.cell.name .. ' ' .. tostring(actor.position)) end
            if actor and not self.cell:isInSameSpace(actor) then
                op = nil
                print('Course unavailable ' .. seen)
                return
            end
            local _, points = nearby.findPath(self.position, point or actor.position, {destinationTolerance=actor and 80 or 0})
            route, waypoint, refresh = points, 1, 1
        end
        while route and waypoint <= #route and (route[waypoint] - self.position):length() < 50 do
            waypoint = waypoint + 1
        end
        if route and route[waypoint] then diff = route[waypoint] - self.position end
    end
    local yaw = math.atan2(diff.x, diff.y) - self.rotation:getYaw()
    yaw = math.atan2(math.sin(yaw), math.cos(yaw))
    c.yawChange = util.clamp(yaw, -dt*7, dt*7)
    c.movement = math.abs(yaw) < .75 and 1 or 0
    if (self.position - last):length() > 18 then last, stuck = self.position, 0 end
    stuck = stuck + dt
    if stuck > 1.8 then
        c.sideMovement = math.floor(stuck/1.6)%2 == 0 and .85 or -.85
        c.jump = stuck%1.6 < .25
    end
    if op == 'vault' and c.movement > 0 and dist > 110 and dist < 222 then
        c.jump = elapsed%1.3 < .35
    end
    if types.Actor.isSwimming(self) then
        local goal = op == 'dive' and camera.getPosition() + diff
            or self.position + util.vector3(diff.x, diff.y, math.max(150, dist*.8))
        local v = camera.getViewTransform():apply(goal)
        c.pitchChange = util.clamp(-math.atan2(v.y, math.sqrt(v.x^2 + v.z^2)), -dt*4, dt*4)
        c.jump = op ~= 'dive'
    end
end
return {engineHandlers = {onFrame = frame}}
