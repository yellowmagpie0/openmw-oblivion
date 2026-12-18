-- Each leg uses normal movement and nearby activation. Never edit quest state.
local self = require('openmw.self')
local core = require('openmw.core')
local nearby = require('openmw.nearby')
local types = require('openmw.types')
local util = require('openmw.util')
local route = require('scripts.campaign_steps')
local index, elapsed, delay, refresh = 1, 0, 1, 0
local path, waypoint

local function onFrame(dt)
    if core.isWorldPaused() or not route[index] then return end
    assert(not types.Actor.isDead(self), 'Campaign player died')
    delay = delay - dt
    if delay > 0 then return end
    elapsed = elapsed + dt
    assert(elapsed < 45, 'Campaign stalled on leg ' .. index)
    local step = route[index]
    local target
    if step.ref then
        target = nearby.getObjectByFormId(core.getFormId('Oblivion.esm', step.ref))
        if not target or not target:isValid() or not target.position then return end
    end
    local dest = target and target.position or util.vector3(step.x, step.y, step.z)
    local delta = dest - self.position
    if delta.x^2 + delta.y^2 < step.radius^2 and math.abs(delta.z) < (step.height or 160) then
        self.controls.movement = 0
        if target then target:activateBy(self) end
        print('Campaign leg complete ' .. index)
        index, elapsed, delay, refresh, path = index + 1, 0, step.delay or 1, 0, nil
        if not route[index] then print('Campaign route complete') end
        return
    end
    refresh = refresh - dt
    if refresh <= 0 then
        local _, result = nearby.findPath(self.position, dest)
        path, waypoint, refresh = result, 1, 1
    end
    while path and waypoint <= #path and (path[waypoint] - self.position):length() < 65 do
        waypoint = waypoint + 1
    end
    local aim = (path and path[waypoint] or dest) - self.position
    local turn = math.atan2(aim.x, aim.y) - self.rotation:getYaw()
    turn = math.atan2(math.sin(turn), math.cos(turn))
    self.controls.yawChange = util.clamp(turn, -dt*6, dt*6)
    self.controls.run = true
    self.controls.movement = math.abs(turn) < .75 and 1 or 0
end

return {engineHandlers = {onFrame = onFrame}}
