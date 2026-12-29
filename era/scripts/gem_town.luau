--!strict
--@option always
-- The town menu that other mods fill (gem_town_menu.erm), window 500. It opens
-- with its button on the town screen or the key in gem_main.json.
local api=require("./api")
local words=require("./text_buttons").say

local function buttons(e:api.ScreenControls,r:api.ScreenControlsResult)
    if e.screen~="town" then return end
    local one=r.items[r.count]
    one.name,one.sprite,one.help="gem_town_menu","t_option.def",""
    one.needsTownMenu=true
    one.hint=api.picture("t_option.def",0,0)
    one.x,one.y,one.width,one.height=163,387,64,22
    r.count+=1
end
local function screen(e: api.ScreenCommand, r: api.ScreenCommandResult)
    if e.screen ~= "town" then return end
    if e.device == "keyboard" and e.down and e.townShortcut then
        r.action, r.panel = "panel", "townMenu"
    elseif e.button == "gem_town_menu" and e.device == "left" and not e.down then
        r.action, r.panel = "panel", "townMenu"
    elseif e.button == "gem_town_menu" and e.device == "right" and e.down then
        r.action, r.popup, r.notice = "notice", true, words("gem.town.menurmb")
    end
end

return {onScreenControls=buttons,onScreenCommand=screen}
