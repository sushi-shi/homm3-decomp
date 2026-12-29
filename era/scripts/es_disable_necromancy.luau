--!strict
--@option always
-- ERA Scripts, Disable Necromancy. Control-click on either hero screen.
local api = require("./api")
local skill = require("./ids").skill
local say = require("./text_interface_disable_necromancy").say

local function click(e: api.HeroCommand, r: api.HeroCommandResult)
    if e.control ~= "skill" or e.part ~= "icon" or e.slot >= 8 or not e.ctrl or not e.down
        or e.right or e.held >= 0 or e.owner < 0 or e.owner ~= e.viewer
        or (e.view ~= "hero" and e.view ~= "meeting")
        or e.skill ~= skill.necromancy or e.mastery == 0 then return end
    r.disable = not e.disabled
    if e.phase == "start" then
        r.action = "confirm"
        r.prompt = "{" .. say(if e.disabled then "es.interface.dn2" else "es.interface.dn1") .. "}"
    elseif e.phase == "accept" then
        r.action = "preference"
    end
end

return { onHeroCommand = api.at(300, click) }
