--!strict
--@option always
-- TrainerX, lib/custom battlefield.erm. F2 during a battle opens nine
-- battlefields to choose from, with their bonuses and their picture. Two people
-- who fight each other cannot choose (line 11).
local api=require("./api")
local engine=require("./wog_engine")
local w=require("./window")

local first,border=2,42
local random,okay=38,30722

local function input(e: api.ScreenCommand, r: api.ScreenCommandResult)
    if e.down and e.screen == "battle" and e.key == "F2" and e.localSide and not e.people
        and not engine.on(engine.option.noCheats) then
        r.action, r.entry, r.selection = "trainer", "terrain", -1
    end
end

-- The value 0 is the chosen battlefield from 1 to 9.
local function window(e: api.Window,r: api.WindowResult)
    if e.window~="battlefield" then return end
    if e.action=="press" then
        local now=if e.item>=border then e.item-border+1 else e.item-first+1
        if now<1 or now>9 then return end
        local old=e.values[0]
        if now~=old then
            if old>=1 and old<=9 then w.frame(r,border+old-1,0) end
            w.frame(r,border+now-1,1)
            r.values[0],r.sound=now,"Button.wav"
        end
    elseif e.action=="release" and e.item==okay then
        r.close="accept"
    elseif e.action=="release" and e.item==random then
        r.values[0],r.close=api.draw(1,9),"accept"
    end
end

return {onScreenCommand=api.at(350, input),onWindow=window}
