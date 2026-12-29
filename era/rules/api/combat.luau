--!strict
local E = require("./events")
local C = require("./catalog")
local W = require("./world")
local unit = C.creature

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

-- The game works out a battle between computers on paper, where nobody gives
-- a special order. Ask for a real one if a side passes the test.
local function played(test: (hero: W.Hero?, army: W.Army) -> boolean)
    return function(e: E.Engaging, r: E.EngagingResult)
        if e.people == 0 and not r.play then r.play = test(e.attacker, e.army) or test(e.defender, e.foe) end
    end
end

-- The same if a side brings one of these creatures.
local function tactical(units: {number}, computer: (() -> boolean)?)
    return played(function(_: W.Hero?, army: W.Army): boolean
        if computer and not computer() then return false end
        for _, troop in ipairs(army.troops) do
            if table.find(units, troop.creature) then return true end
        end
        return false
    end)
end

-- What an order would do: the line that describes it, how much the computer
-- wants it, and the deed itself.
export type Offer = {
    read hover: string,
    read value: number,
    read cursor: ("cast" | "sacrifice" | "heal")?,
    read act: (battle: W.Battle) -> (),
    -- The deed tells about itself.
    read quiet: boolean?,
}
export type Order = {
    read units: {number},
    read target: "enemy" | "ally",
    read alternate: boolean?,
    read computer: (() -> boolean)?,
    read hint: (unit: number) -> string?,
    -- Officers and war machines may be the target too.
    read anyone: boolean?,
    -- The cursor, the computer and the final order all ask this. It must not
    -- change or draw anything. Nothing means that the order is not possible.
    read weigh: (stack: W.Stack, target: W.Stack, computer: boolean) -> Offer?,
}
type Ask = {
    read battle: W.Battle, read stack: W.Stack, read target: W.Stack, read alternate: boolean, read computer: boolean,
}

local function order(def: Order)
    local function offer(e: Ask): Offer?
        local stack, target = e.stack, e.target
        if not table.find(def.units, stack.creature) then return nil end
        if e.computer then
            if def.computer and not def.computer() then return nil end
        elseif def.alternate and not e.alternate then
            return nil
        end
        local side, copy = e.battle.control, C.trait.clone
        if (target.side ~= side and target.control ~= side) ~= (def.target == "enemy") then return nil end
        if stack.disabled or stack:effect(C.spell.berserk) > 0 or stack:effect(C.spell.hypnotize) > 0
            or stack:is(copy) or target:is(copy)
            or not (def.anyone or soldier(target.creature)) then return nil end
        return def.weigh(stack, target, e.computer)
    end

    local function propose(e: E.Proposing, r: E.ProposingResult)
        if r.hover ~= "" then return end
        local found = offer(e)
        if not found then return end
        r.hover = found.hover
        r.cursor = found.cursor or "cast"
        r.value = math.max(0, found.value)
    end

    local function perform(e: E.Performing, r: E.PerformingResult)
        if r.handled then return end
        local found = offer(e)
        if not found then return end
        r.handled = true
        if not found.quiet then W.ui:log(found.hover) end
        found.act(e.battle)
    end

    local function describe(e: E.Description, r: E.DescriptionResult)
        if e.kind ~= "creature" or not table.find(def.units, e.id) then return end
        local hint = def.hint(e.id)
        if hint and hint ~= "" then r.text ..= (if r.text == "" then "" else "\n") .. hint end
    end

    return table.freeze({propose = propose, perform = perform, simulate = tactical(def.units, def.computer), describe = describe})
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

return table.freeze({order = order, played = played, tactical = tactical, damage = damage, soldier = soldier})
