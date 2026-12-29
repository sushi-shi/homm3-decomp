--!strict
local E = require("../api/events")
local G = require("../api/game")
local unit = require("../api/catalog").creature
local text = require("../api/text").long_reach

local function options(e: E.Preferences, r: E.PreferencesResult)
    if e.applied then return end
    r.title = text.title()
    r.flags[0].bit = 1
    r.flags[0].label = text.allowAI()
end

local function simulate(e: E.BattleSimulation, r: E.BattleSimulationResult)
    if G.setting(G.feature()) == 0 then return end
    if e.troops[unit.pikeman] > 0 or e.troops[unit.halberdier] > 0 then
        r.tactical = true
    end
end

local function reach(creature: number): number
    if creature == unit.pikeman then return 1 end
    if creature == unit.halberdier then return 2 end
    return 0
end

local function describe(e: E.Description, r: E.DescriptionResult)
    if e.kind == "creature" and reach(e.id) > 0 then
        r.text ..= "\n" .. text.hint()
    end
end

-- The cursor, computer player and final order all ask this same question.
local function thrust(e: E.StackAction, r: E.StackActionResult)
    if not e.alternate or e.impaired or e.distance ~= 2 then return end
    if not e.enemy or not e.living or e.machine then return end
    if e.computer and G.setting(G.feature()) == 0 then return end

    local strength = reach(e.creature)
    if strength == 0 then return end
    local damage = G.measure("power", math.min(e.remaining, e.count * strength), {
        creature = e.creature, quantity = e.count, high = e.remaining,
    })
    if damage == 0 then return end
    r.action = "damage"
    r.damage = damage
    r.rank = e.remaining - damage
    r.hover = text.strike({attacker = e.name, defender = e.targetName, damage = damage})
    r.cue.message = r.hover
end

return table.freeze({options = options, simulate = simulate, thrust = thrust, describe = describe})
