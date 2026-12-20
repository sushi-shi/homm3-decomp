--!strict
-- ERA Scripts 796. Ctrl-click a worn item or one of the displayed backpack items.
local api = require("./api")
local a = require("./ids").artifact
local t = require("./english").es796
local format = require("./messages").format
local scale = {80, 100, 130, 160, 200}
local value = {[2]=500, [4]=750, [8]=1500, [16]=3000}

local function consume(e: api.Sacrifice, r: api.SacrificeResult)
    local manual = e.phase == "manual"
    local rate = if manual then 100 else scale[e.difficulty + 1]
    if e.item == a.spellScroll and e.spell >= 0 and e.level > 0 then
        if e.phase == "morning" and (e.passId ~= 0 or e.mana * 5 >= e.capacity) then return end
        if e.phase == "battle" then
            local limit = 10 - e.passId * 5
            if e.playerLevel - e.opponentLevel > limit then return end
            if e.mana >= e.capacity * (40 + 20 * e.passId) // 100 then return end
        end
        r.mana = 15 * e.level * rate // 100
        r.prompt = format(t.scroll, {spell=e.name, sp=r.mana})
    elseif e.item == a.warlordsBanner then
        if not manual and (e.phase ~= "morning" or e.passId ~= 1 or e.bonus >= 500) then return end
        r.move, r.days = 500 * rate // 100, 3 * rate // 100
        r.prompt = t.banner
    else
        local base = value[e.quality]
        if not base then return end
        if not manual then
            if e.phase ~= "morning" or e.passId ~= 2 or e.playerLevel >= 15 then return end
            if e.quality > 4 or e.component or (146 <= e.item and e.item <= 170) then return end
        end
        r.experience = (base * (20 + e.learning) // 20) * rate // 100
        r.prompt = format(t.art, {exp=r.experience})
    end
    r.consume = true
end
return { onSacrifice = consume }
