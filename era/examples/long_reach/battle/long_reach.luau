--!strict
local E = require("../api/events")
local Combat = require("../api/combat")
local G = require("../api/game")
local unit = require("../api/catalog").creature
local text = require("../api/text").long_reach

local function options(e: E.Preferences, r: E.PreferencesResult)
    if e.applied then return end
    r.title = text.title()
    r.flags[0].bit = 1
    r.flags[0].label = text.allowAI()
end

-- The cursor, computer player and final order all ask this same question.
local function thrust(e: E.StackAction, r: E.StackActionResult)
    if e.distance ~= 2 or not e.living or e.machine then return end
    local strength = if e.creature == unit.halberdier then 2 else 1
    local damage = G.measure("power", math.min(e.remaining, e.count * strength), {
        creature = e.creature, quantity = e.count, high = e.remaining,
    })
    if damage == 0 then return end
    r.action = "damage"
    r.damage = damage
    r.rank = e.remaining - damage
    r.hover = text.strike({attacker = e.name, defender = e.targetName, damage = damage})
end

local reach = Combat.order({
    units = {unit.pikeman, unit.halberdier},
    target = "enemy",
    alternate = true,
    computer = function() return G.setting(G.feature()) ~= 0 end,
    hint = function(_unit: number): string return text.hint() end,
    use = thrust,
})

return table.freeze({options = options, simulate = reach.simulate, thrust = reach.use, describe = reach.describe})
