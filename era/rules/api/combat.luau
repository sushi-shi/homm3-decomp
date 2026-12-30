--!strict
local E = require("./events")
local C = require("./catalog")
local W = require("./world")

-- ------------------------------------------------------------- the two sides

local function enemy(side: C.Side): C.Side
    return 1 - side
end

-- Whether this is a Commander that fights on a side.
local function commands(id: C.Creature, side: C.Side): boolean
    return C.creatures.commander(id) and C.creatures.commanderSide(id) == side
end

-- ----------------------------------------------------------- battles on paper

-- The game works out a battle between computers on paper, where nobody gives
-- a special order. Ask for a real one if a side passes the test.
local function played(test: (hero: W.Hero?, army: W.Army) -> boolean)
    return function(e: E.Engaging, r: E.EngagingResult)
        if e.people == 0 and not r.play then r.play = test(e.attacker, e.army) or test(e.defender, e.foe) end
    end
end

-- The same if a side brings one of these creatures.
local function tactical(units: {C.Creature}, computer: (() -> boolean)?)
    return played(function(_: W.Hero?, army: W.Army): boolean
        if computer and not computer() then return false end
        for _, troop in ipairs(army.troops) do
            if table.find(units, troop.creature) then return true end
        end
        return false
    end)
end

-- ---------------------------------------------------------------- orders

-- What an order would do: the line that describes it, how much the computer
-- wants it, and the deed itself.
export type Offer = {
    read hover: string,
    read value: C.Amount,
    read cursor: ("cast" | "sacrifice" | "heal")?,
    read act: (battle: W.Battle) -> (),
    -- The deed tells about itself.
    read quiet: boolean?,
}
export type Order = {
    read units: {C.Creature},
    read target: "enemy" | "ally",
    read alternate: boolean?,
    read computer: (() -> boolean)?,
    read hint: (unit: C.Creature) -> string?,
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
            or not (def.anyone or C.creatures.soldier(target.creature)) then return nil end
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

    local function describe(_: E.Configuring, _r: E.ConfiguringResult)
        for _, id in ipairs(def.units) do
            local creature, hint = W.game:creature(id), def.hint(id)
            if creature and hint and hint ~= "" then
                creature.ability ..= (if creature.ability == "" then "" else "\n") .. hint
            end
        end
    end

    return table.freeze({propose = propose, perform = perform, simulate = tactical(def.units, def.computer), describe = describe})
end

return table.freeze({
    order = order, played = played, tactical = tactical, enemy = enemy, commands = commands,
})
