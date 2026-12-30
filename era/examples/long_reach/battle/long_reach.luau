--!strict
local E = require("../api/events")
local Combat = require("../api/combat")
local G = require("../api/game")
local C = require("../api/catalog")
local H = require("../api/hex")
local W = require("../api/world")
local text = require("../api/text").long_reach
local unit = C.creature

local function options(e: E.Preferences, r: E.PreferencesResult)
    if e.stage ~= "flags" then return end
    r.title = text.title()
    r.flags[0].bit = 1
    r.flags[0].label = text.allowAI()
end

-- The cursor, the computer and the final order all ask this same question.
local function thrust(stack: W.Stack, target: W.Stack, _computer: boolean): Combat.Offer?
    if H.gap(stack, target) ~= 2 or not target:is(C.trait.living) or target:is(C.trait.undead) then return nil end
    local life, count = target.life, stack.count
    local strength = if stack.creature == unit.halberdier then 2 else 1
    local damage = G.measure("power", math.min(life, count * strength), {
        creature = stack.creature, quantity = count, high = life,
    })
    if damage == 0 then return nil end
    return {
        hover = text.strike({attacker = stack.name, defender = target.name, damage = damage}),
        -- The computer finishes off the weakest.
        value = math.max(0, 1000000 - (life - damage)),
        act = function(_battle: W.Battle)
            target:lose(damage, -1)
        end,
    }
end

local reach = Combat.order({
    units = {unit.pikeman, unit.halberdier},
    target = "enemy",
    alternate = true,
    computer = function() return G.setting(G.feature()) ~= 0 end,
    hint = function(_unit: number): string return text.hint() end,
    weigh = thrust,
})

return table.freeze({options = options, simulate = reach.simulate, offer = reach.propose, thrust = reach.perform,
    describe = reach.describe})
