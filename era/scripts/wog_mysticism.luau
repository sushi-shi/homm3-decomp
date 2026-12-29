--!strict
-- WoG 35. Forecasts are available with Week of Monsters enabled.
local api = require("./api")
local function replenish(e: api.Mysticism,r: api.MysticismResult)
    if e.rank == 0 or e.mana >= e.limit then return end
    local extra = e.limit*e.rank//20-1-e.rank
    if e.specialist then extra += e.limit*e.level//200 end
    if not e.human then extra *= 2 end
    r.mana = math.clamp(e.mana+extra,1,e.limit)
end
local function predict(e: api.Divination, r: api.DivinationResult)
    if e.kind == "week" then
        r.allow = e.rank >= 1
    elseif e.kind == "guild" then
        local maximum = if e.town == 6 or e.town == 7 then 3
            elseif e.town == 0 then 4 else 5
        if e.rank < 2 or e.guild < 1 or e.guild >= maximum then return end
        r.prompt = "Use all remaining mana and movement to see the spells of " .. e.name .. "?"
        r.allow,r.movement,r.mana = true,true,e.mana
    elseif e.kind == "hero" then
        if e.rank < 3 or e.mana < 5 or e.dist2 >= (e.radius+1)^2 then return end
        r.allow,r.mana = true,5
        r.prompt = "Spend 5 spell points to learn the skills, equipment, spells and army of " .. e.name .. "?"
    end
end
return {onMysticism=replenish,onDivination=predict}
