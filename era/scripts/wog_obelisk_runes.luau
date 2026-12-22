--!strict
-- WoG 43. The host stores a rune per obelisk and preserves mana across the cast.
local api = require("./api")
local spell = require("./ids").spell
local util = require("./visits")
local function rune(e: api.Rune, r: api.RuneResult)
    local id = e.spell
    if id == 0 then
        local choices: {number} = {}
        for i = 1,9 do if e.allowed[i] then table.insert(choices,i) end end
        if #choices == 0 then return end
        id = choices[e.roll%#choices+1]
    end
    r.spell = id
    if e.human then
        r.prompt, r.cast = "Cast " .. util.spell[id] .. " at no cost?", true
    elseif id == spell.fly or id == spell.waterWalk then r.cast = true
    else r.mana = 10 end
end
return {onRune=rune}
