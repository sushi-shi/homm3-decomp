--!strict
local E = require("./events")
local unit = require("./catalog").creature

-- Army creatures exclude placeholders, siege pieces and character slots.
local excluded = {
    unit.notUsed1, unit.notUsed2, unit.notUsed3, unit.notUsed4,
    unit.catapult, unit.ballista, unit.firstAidTent, unit.ammoCart, unit.arrowTowers,
    unit.emissaryOfWar, unit.emissaryOfPeace, unit.emissaryOfMana, unit.emissaryOfLore,
}
local function soldier(id: number): boolean
    return id >= 0 and id <= unit.dracolich and (id < unit.paladinA or id > unit.astralSpiritD)
        and not table.find(excluded, id)
end

-- Force a tactical battle only when a participating army can use the order.
local function tactical(units: {number}, computer: (() -> boolean)?)
    return function(e: E.BattleSimulation, r: E.BattleSimulationResult)
        if r.tactical or (computer and not computer()) then return end
        for _, id in ipairs(units) do
            if e.troops[id] > 0 then
                r.tactical = true
                return
            end
        end
    end
end

export type Order = {
    read units: {number},
    read target: "enemy" | "ally",
    read alternate: boolean?,
    read computer: (() -> boolean)?,
    read hint: (unit: number) -> string?,
    read use: (E.StackAction, E.StackActionResult) -> (),
}

local function order(def: Order)
    local function use(e: E.StackAction, r: E.StackActionResult)
        if e.impaired or e.enemy ~= (def.target == "enemy") then return end
        if not table.find(def.units, e.creature) then return end
        if e.computer then
            if def.computer and not def.computer() then return end
        elseif def.alternate and not e.alternate then
            return
        end
        def.use(e, r)
        if r.action ~= "none" and r.cue.message == "" then r.cue.message = r.hover end
    end

    local function describe(e: E.Description, r: E.DescriptionResult)
        if e.kind ~= "creature" or not table.find(def.units, e.id) then return end
        local hint = def.hint(e.id)
        if hint and hint ~= "" then r.text ..= (if r.text == "" then "" else "\n") .. hint end
    end

    return table.freeze({use = use, simulate = tactical(def.units, def.computer), describe = describe})
end

-- A pure modifier sees the current accumulated amount on both paths.
-- Only a committed change can supply a combat cue.
export type Modifier = (hit: E.DamageContext, current: number) -> number
local function damage(adjust: Modifier, cue: ((E.DamageContext, E.BattleCue) -> ())?)
    local function apply(e: E.BattleDamage, r: E.BattleDamageResult)
        local amount = adjust(e.hit, r.damage)
        if amount == r.damage then return end
        r.damage = amount
        if cue then cue(e.hit, r.cue) end
    end

    local function estimate(e: E.BattleEstimate, r: E.BattleEstimateResult)
        r.damage = adjust(e.hit, r.damage)
    end

    return table.freeze({apply = apply, estimate = estimate})
end

return table.freeze({order = order, tactical = tactical, damage = damage, soldier = soldier})
