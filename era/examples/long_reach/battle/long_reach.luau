--!strict
local E = require("../api/events")
local Combat = require("../api/combat")
local G = require("../api/game")
local C = require("../api/catalog")
local H = require("../api/hex")
local Options = require("../api/options")
local W = require("../api/world")
local text = require("../api/text").long_reach
local unit = C.creature

-- What the player can switch on, a bit for each.
export type Option = number
local option = table.freeze({computer = 1})
local settings = Options.of("long_reach")

local function options(_: E.SetupReady, _r: E.SetupReadyResult)
    settings.choose(text.title(), {{bit = option.computer :: Option, label = text.allowAI()}})
end

-- The cursor, the computer and the final order all ask this same question.
local function thrust(stack: W.Stack, target: W.Stack, _computer: boolean): Combat.Offer?
    if H.gap(stack, target) ~= 2 or not target:is(C.trait.alive) or target:is(C.trait.undead) then return nil end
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
            target:lose(damage, C.effect.none)
        end,
    }
end

local reach = Combat.order({
    units = {unit.pikeman, unit.halberdier},
    target = "enemy",
    alternate = true,
    computer = function() return settings.has(option.computer :: Option) end,
    hint = function(_unit: number): string return text.hint() end,
    weigh = thrust,
})

return table.freeze({option = option, options = options, simulate = reach.simulate, offer = reach.propose,
    thrust = reach.perform, describe = reach.describe})
