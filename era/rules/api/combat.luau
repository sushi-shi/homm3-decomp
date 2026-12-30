--!strict
local E = require("./events")
local C = require("./catalog")
local W = require("./world")
local unit = C.creature

-- ------------------------------------------------------ kinds of creatures

-- The creatures of the game itself, neutral ones included. The war machines
-- and all that WoG added have the numbers behind them.
local function original(id: C.Creature): boolean
    return id >= unit.first and id < unit.catapult
end

-- Four numbers between the elementals that no creature uses.
local function placeholder(id: C.Creature): boolean
    return id == unit.notUsed1 or id == unit.notUsed2 or id == unit.notUsed3 or id == unit.notUsed4
end

-- The Azure, Crystal, Faerie and Rust Dragon, which no town breeds.
local function neutralDragon(id: C.Creature): boolean
    return id >= unit.azureDragon and id <= unit.rustDragon
end

-- The creatures of the eighth level that WoG added, from the Supreme Archangel
-- to the Sacred Phoenix. Each faction has one.
local function eighthLevel(id: C.Creature): boolean
    return id >= unit.supremeArchangel and id <= unit.sacredPhoenix
end
local function eighthOf(faction: C.Faction): C.Creature
    return unit.supremeArchangel + faction
end
local function eighthFaction(id: C.Creature): C.Faction
    return id - unit.supremeArchangel
end

-- The Emissaries of War, Peace, Mana and Lore.
local function emissary(id: C.Creature): boolean
    return id >= unit.emissaryOfWar and id <= unit.emissaryOfLore
end

-- The Commanders. Each faction has one, and each comes twice: nine creatures
-- for the attacker and then nine for the defender. With a side only its own.
local commanders = 9
local function commander(id: C.Creature, side: C.Side?): boolean
    if side then
        local first = unit.paladinA + commanders * side
        return id >= first and id < first + commanders
    end
    return id >= unit.paladinA and id <= unit.astralSpiritD
end
-- Without a side the attacker's, which looks the same.
local function commanderOf(faction: C.Faction, side: C.Side?): C.Creature
    return unit.paladinA + commanders * (side or C.side.attacker) + faction
end
-- The faction that a Commander belongs to, on either side.
local function commanderFaction(id: C.Creature): C.Faction
    return (id - unit.paladinA) % commanders
end

local function angel(id: C.Creature): boolean
    return id == unit.angel or id == unit.archangel or id == unit.supremeArchangel
end
local function devil(id: C.Creature): boolean
    return id == unit.devil or id == unit.archDevil or id == unit.hellBaron
end
-- They feed on their victims: the Vampire Lord and the Blood Dragon drain life,
-- and a Ghost grows by those it kills.
local function drainsLife(id: C.Creature): boolean
    return id == unit.nosferatu or id == unit.bloodDragon or id == unit.ghost
end

-- A shot of these also hits the troops around its target: the death cloud of the
-- Liches and the fire of a Magog.
local function deathCloud(id: C.Creature): boolean
    return id == unit.lich or id == unit.powerLich or id == unit.dracolich
end
local function burstingShot(id: C.Creature): boolean
    return id == unit.magog or deathCloud(id)
end

-- The troops of an army: neither a placeholder nor a piece of a siege, an
-- Emissary or a Commander.
local siege = {unit.catapult, unit.ballista, unit.firstAidTent, unit.ammoCart, unit.arrowTower}
local function soldier(id: C.Creature): boolean
    return id >= 0 and id <= unit.dracolich and not placeholder(id) and not table.find(siege, id)
        and not emissary(id) and not commander(id)
end

-- The creatures of the towns from Castle to Fortress stand in rows of fourteen,
-- one for each faction, and an upgraded one follows its basic form. Those of
-- the Conflux come next, in no such order and with placeholders between them.
--
--     place   0  1 | 2  3 | ... | 12  13
--     level     1  |   2  | ... |    7
local function native(faction: C.Faction, place: number): C.Creature
    return faction * 14 + place
end

-- ------------------------------------------------------------- the two sides

local function enemy(side: C.Side): C.Side
    return 1 - side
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
    order = order, played = played, tactical = tactical, enemy = enemy,
    soldier = soldier, original = original, placeholder = placeholder, neutralDragon = neutralDragon,
    eighthLevel = eighthLevel, eighthOf = eighthOf, eighthFaction = eighthFaction, emissary = emissary,
    commander = commander, commanderOf = commanderOf, commanderFaction = commanderFaction,
    angel = angel, devil = devil, drainsLife = drainsLife,
    deathCloud = deathCloud, burstingShot = burstingShot, native = native,
})
