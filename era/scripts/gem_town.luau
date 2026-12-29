--!strict
-- Open with the tilde key or right-click the town name.
local api=require("./api")
local add=require("./gem_functions").button
local key=require("./keys")
local core=require("./gem_core")

local function screen(e:api.ScreenInput,r:api.ScreenInputResult)
    if e.screen=="town" and e.down and ((e.device=="keyboard" and e.key==key.TILDE) or
        (e.device=="right" and e.widget==149)) then
        r.action="townMenu"
    end
end

local function menu(e:api.TownMenu,r:api.TownMenuResult)
    if api.profile.gem_spell_research and e.city.guild and core.enabled(e.city.options,core.flag.research) then
        add(r,"gem.research","Spell research","Review eligible spells. Click a scroll in the Mage Guild to pay for research.")
    end
    if api.profile.gem_settings then
        add(r,"gem.settings","Game Enhancement settings","Adjust Game Enhancement rules for this save.")
    end
end

local function command(e:api.TownCommand,r:api.TownCommandResult)
    if e.key=="gem.settings" then r.action="settings"
    elseif e.key=="gem.research" then r.action="research" end
end

return {onScreenInput=screen,onTownMenu=menu,onTownCommand=command}
