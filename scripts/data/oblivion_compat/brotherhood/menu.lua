local menu = require('openmw.menu')
local vfs = require('openmw.vfs')
local last, timer = '', 0
local function frame(dt)
    timer = timer - dt
    if timer > 0 then return end
    timer = .2
    local file = vfs.open('save.txt')
    local name = file:read('*l')
    file:close()
    if not name or name == '' or name == last then return end
    if name == 'quit' then menu.quit() return end
    if menu.getState() == menu.STATE.Running then
        last = name
        menu.saveGame(name, name .. '.omwsave')
        print('Course saved ' .. name)
    end
end
return {engineHandlers = {onFrame = frame}}
