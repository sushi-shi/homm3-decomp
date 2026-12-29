--!strict
--@option 880
-- ERA Scripts 880. Shift-click the mage guild to study scrolls in spell ID order.
local api = require("./api")
local say = require("./text_es880").say

local function command(e: api.ScreenCommand, r: api.ScreenCommandResult)
    if e.screen == "town" and e.role == "guild" and e.localSide and e.device == "left" and not e.down and e.shift then
        r.action = "study"
    end
end

-- A declined or unaffordable scroll still counts as offered. Rebuild the
-- remaining choices from the visitor's inventory after every dialog.
local function quote(e: api.GuildQuote, r: api.GuildQuoteResult)
    if e.view ~= "scroll" then return end
    if e.hero < 0 then
        r.message = say("es.880.noHero")
        return
    elseif not e.hasBook then
        r.message = say("es.880.noBook")
        return
    end
    local any = false
    for id = 0, 69 do
        local item = e.student.spells[id]
        if item.asked then
            any = true
        elseif item.slot > 0 and not item.known and item.level <= e.student.guild then
            local one = r.lesson
            one.offer, one.spell, one.price = true, id, item.mana * item.mana * 5
            one.ask = say("es.880.ask", {gold=one.price})
            one.insufficient = say("es.880.cantAfford")
            return
        end
    end
    if not any then r.message = say("es.880.noScroll") end
end

return { onScreenCommand = api.at(880, command), onGuildQuote = quote }
