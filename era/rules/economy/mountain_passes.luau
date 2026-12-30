--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local State = require("../api/state")
local words = require("../api/text").pass_garrisons
local unit, item, material, spell = C.creature, C.item, C.resource, C.spell
local garrison = C.object.garrison

-- What this rule knows of a gate on a square: it put the gate there and
-- nobody has beaten the garrison yet, or the garrison was beaten once.
export type Standing = number
local standing = table.freeze({none = 0, wild = 1, beaten = 2})
local gates = State.object("pass_garrisons.gate") :: State.Saved<W.Object, Standing>

-- ----------------------------------------------------- closing the passes

local function clear(x: number, y: number, z: number): boolean
    local square = W.game:square(x, y, z)
    return square ~= nil and square.clear
end

-- How many passes are closed.
export type Spacing = number
local spacing = table.freeze({none = 0, few = 1, several = 2, all = 3})
-- The rows of the question for it.
export type Answer = number
local answer = table.freeze({none = 1, few = 2, several = 3, all = 4})
-- How a gate lies on the map.
export type Direction = number
local direction = table.freeze({across = 1, upright = 2})

-- Across the pass, and on either approach. Transpose for an upright gate.
--    ..+..
--    #+@+#
--    ..+..
local function narrow(x: number, y: number, z: number, dx: number, dy: number): boolean
    for _, step in ipairs({-1, 1}) do
        local wall = W.game:square(x + 2 * step * dx, y + 2 * step * dy, z)
        if not wall or not wall.blocked then return false end
        if not clear(x + step * dx, y + step * dy, z) or not clear(x + step * dy, y + step * dx, z) then return false end
    end
    return true
end

-- Each row of the map takes one gate across and one upright at most. From
-- the first pass on, one of every so many is closed, or a run of them.
local function close(density: Spacing)
    local game = W.game
    local period = math.min(7, math.max(1, game.size // 36)) + 5
    local first = if density == 1 then period elseif density == 2 then period - 3 else 1
    local ordinal, built = 0, 0
    for z = 0, game.layers - 1 do
        for y = 2, game.size - 3 do
            local done = {false, false}
            for x = 2, game.size - 3 do
                if not clear(x, y, z) then continue end
                for way: Direction = 1, 2 do
                    local dx, dy = 2 - way, way - 1
                    if done[way] or not narrow(x, y, z, dx, dy) then continue end
                    done[way] = true
                    ordinal += 1
                    if ordinal >= first then
                        local square = game:square(x, y, z)
                        -- One in three gates lies under an anti-magic field.
                        if square and square:gate(way == 2, G.roll(0, 2) == 2) then
                            built += 1
                            local gate = square.object
                            if gate then gates:set(gate, standing.wild) end
                        end
                    end
                    if built >= 200 then return end
                    if ordinal == period then ordinal = 0 end
                    break
                end
            end
        end
    end
end

local function plan(_: E.MapRead, _: E.MapReadResult)
    local choice: Answer? = W.ui:pick(words.density(), {words.none(), words.few(), words.several(), words.all()})
    if choice and choice > 1 then close(choice - 1) end
end

-- ----------------------------------------------------------- the troops

-- Two flank companies and five centre stacks. Roll within one terrain so
-- expanding its roster cannot change another terrain's distribution.
local function company(wing: C.Creature, flank: number, core: C.Creature, line: number)
    return {wing = wing, flank = flank, core = core, line = line}
end

local rosters = {
    {
        company(unit.powerLich,1,unit.lich,2), company(unit.wraith,6,unit.lich,2),
        company(unit.nosferatu,2,unit.lich,2), company(unit.powerLich,1,unit.skeletonWarrior,13),
        company(unit.ghost,13,unit.mummy,6),
    },
    {
        company(unit.enchanter,1,unit.sorceress,1), company(unit.enchanter,1,unit.nomad,8),
        company(unit.sorceress,1,unit.hellSteed,1),
    },
    {
        company(unit.heavyCrossbowman,4,unit.lightCrossbowman,9), company(unit.zealot,1,unit.monk,3),
        company(unit.grandElf,3,unit.woodElf,6), company(unit.sharpshooter,3,unit.sharpshooter,5),
        company(unit.warZealot,1,unit.warZealot,1), company(unit.silverPegasus,3,unit.woodElf,6),
        company(unit.royalGriffin,3,unit.lightCrossbowman,9), company(unit.zealot,3,unit.crusader,3),
        company(unit.sylvanCentaur,3,unit.eliteCentaur,12),
    },
    {
        company(unit.santaGremlin,5,unit.masterGremlin,6), company(unit.archMage,2,unit.mage,3),
        company(unit.arcticSharpshooter,2,unit.arcticSharpshooter,2),
        company(unit.stormElemental,3,unit.iceElemental,5), company(unit.obsidianGargoyle,12,unit.archMage,1),
        company(unit.nagaSentinel,1,unit.masterGremlin,6), company(unit.caliph,1,unit.masterGremlin,6),
    },
    {
        company(unit.advancedLizardman,5,unit.primitiveLizardman,8), company(unit.dragonFly,6,unit.advancedLizardman,5),
        company(unit.wyvern,1,unit.primitiveLizardman,7), company(unit.advancedLizardman,6,unit.bronzeGorgon,1),
    },
    {
        company(unit.orcChieftain,4,unit.orc,6), company(-1,0,unit.cyclopsLord,1),
        company(unit.orcChieftain,4,unit.cyclops,1), company(unit.roc,1,unit.orcChieftain,5),
        company(unit.orc,7,unit.ogreMage,1),
    },
    {
        company(unit.evilEye,3,unit.beholder,5), company(unit.medusaQueen,2,unit.medusa,3),
        company(unit.medusaQueen,2,unit.evilEye,3), company(unit.harpyHag,5,unit.evilEye,3),
        company(unit.medusa,3,unit.minotaur,1), company(unit.evilEye,3,unit.infernalTroglodyte,14),
    },
    {
        company(unit.magog,4,unit.gog,6), company(unit.lavaSharpshooter,2,unit.lavaSharpshooter,2),
        company(unit.efreetSultan,1,unit.magog,3), company(unit.dualHornedDemon,5,unit.gog,7),
    },
}

-- Wings on both ends and five centre stacks between them.
local function man(gate: W.Object, army: W.Army)
    local ground = gate.square
    local choices = if ground then rosters[ground.terrain + 1] else nil
    if not choices then return end
    local pick = choices[G.roll(1, #choices)]
    for slot = 1, 7 do
        if slot > 1 and slot < 7 then
            army:set(slot, pick.core, pick.line)
        elseif pick.flank > 0 then
            army:set(slot, pick.wing, pick.flank)
        end
    end
end

local function dawn(_: E.DayStarted, _: E.DayStartedResult)
    local game = W.game
    if game.weekday ~= 1 then return end
    for _, gate in ipairs(game:objects(garrison)) do
        local army = gate.guards
        if gates:get(gate) ~= standing.wild or not army then continue end
        if game.day == 1 then
            if not gate.owner and #army.troops == 0 then man(gate, army) end
        elseif gate.owner then
            gates:set(gate, 0)
        else
            for _, troop in ipairs(army.troops) do
                troop.count += G.measure("growth", troop.count, {low = 1, high = 1000000})
            end
        end
    end
end

-- ------------------------------------------------------------ the battle

-- The gate whose defenders a person fights with or against.
local function defended(battle: W.Battle): W.Object?
    local gate = battle.place
    if not gate or gate.site ~= garrison or gates:get(gate) == 0 then return nil end
    return if battle:human(0) or battle:human(1) then gate else nil
end

local rocks: {C.Obstacle} = {84,75,21,75,66,75,84,79}
local posts: {C.Hex} = {10,13,30,44,47,61,64,78,81,95,112,115,129,132,146,149,166,180,183}
local function field(e: E.FieldLaid, r: E.FieldLaidResult)
    local gate = defended(e.battle)
    local ground = if gate then gate.square else nil
    local obstacle = if ground then rocks[ground.terrain + 1] else nil
    if not obstacle then return end
    r.own, r.tactics = true, false
    for _, hex in ipairs(posts) do e.battle:obstruct(obstacle, hex) end
end

local fire = {{45,3},{46,3},{79,1},{97,3},{98,1},{113,1},{147,3},{148,3},{181,1},{182,1}}
local ice = {{29,3},{79,3},{131,1},{181,1}}
local barriers: {C.Hex} = {43,27,9,179,163,145,114,98,80}
local function leader(battle: W.Battle): W.Stack?
    for _, stack in ipairs(battle:stacks(1)) do
        if stack.alive then return stack end
    end
    return nil
end

-- Two columns of mines lie before the defenders.
local function mines(caster: W.Stack)
    for row = 0, 10 do
        caster:trap(spell.landMine, row * 17 + 14)
        caster:trap(spell.landMine, row * 17 + 15)
    end
end

-- One shooter of the attacker forgets how to shoot.
local function confuse(battle: W.Battle, caster: W.Stack)
    local shooters: {W.Stack} = {}
    for _, stack in ipairs(battle:stacks(0)) do
        local creature = W.game:creature(stack.creature)
        if stack.alive and creature and creature.ordinary and stack:is(C.trait.shootingArmy)
            and stack:accepts(spell.forgetfulness, 1) then table.insert(shooters, stack) end
    end
    if #shooters > 0 then caster:cast(spell.forgetfulness, shooters[G.roll(1, #shooters)].hex, 1, 3) end
end

local function defend(e: E.RoundStarted, _: E.RoundStartedResult)
    local battle = e.battle
    local gate = defended(battle)
    local ground = if gate then gate.square else nil
    local caster = leader(battle)
    if not ground or not caster or ground.terrain > 7 then return end
    if battle.round == 1 then
        mines(caster)
        return
    end
    local terrain = ground.terrain
    if terrain == C.terrain.sand or terrain == C.terrain.swamp then
        caster:cast(spell.quicksand, 32, 3, 3)
    elseif battle.round % 2 == 0 then
        if terrain == C.terrain.lava then
            for _, place in ipairs(fire) do caster:cast(spell.fireWall, place[1], place[2], 3) end
        elseif terrain == C.terrain.snow then
            for _, place in ipairs(ice) do caster:cast(spell.frostRing, place[1], place[2], 3) end
        else
            for i = 1, #barriers, 3 do caster:cast(spell.stoneWall, barriers[i], 3, 3) end
        end
    end
    if caster.alive then confuse(battle, caster) end
end

local treasures: {C.Item} = {
    item.centaursAxe, item.blackshardOfTheDeadKnight, item.shieldOfTheDwarvenLords,
    item.shieldOfTheYawningDead, item.helmOfTheAlabasterUnicorn, item.skullHelmet,
    item.breastplateOfPetrifiedWood, item.ribCage, item.deadMansBoots, item.bowOfElvenCherrywood,
    item.bowstringOfTheUnicornsMane, item.stoicWatchman, item.badgeOfCourage,
    item.ringOfTheWayfarer, item.ringOfVitality, item.ringOfLife,
}

local function bundle(low: number, high: number): (C.Resource, number)
    local kind = G.roll(0, if G.enabled("mithril") then 6 else 5)
    if kind == material.gold then kind = material.mithril end
    local common = kind == material.wood or kind == material.ore
    return kind, if common then G.roll(low, high) else G.roll(2, 4)
end

-- What the conqueror finds beyond some gold and goods.
export type Extra = number
local extra = table.freeze({moreGoods = 1, moreGold = 2, otherGoods = 3, treasure = 4, nothing = 5})

-- The first conqueror of a gate finds spoils after leaving its window. A
-- hero who loses is gone before this.
local function loot(e: E.Visited, _: E.VisitedResult)
    local hero, gate = e.hero, e.object
    local owner = if hero then hero.owner else nil
    if not hero or not gate or not owner or gate.site ~= garrison or gates:get(gate) ~= standing.wild then return end
    if gate.owner ~= owner then return end
    gates:set(gate, standing.beaten)

    local first, count = bundle(5, 8)
    local minimum = G.measure("reward", 0, {low = 1, high = 536870911})
    local gold = G.roll(minimum, 2 * minimum)
    local second: C.Resource, more, artifact: C.Item = -1, 0, -1
    local bonus: Extra = G.roll(1, 5)
    if bonus == 1 then count *= 2
    elseif bonus == 2 then gold *= 2
    elseif bonus == 3 then second, more = bundle(3, 7)
    elseif bonus == 4 then artifact = treasures[G.roll(1, #treasures)] end
    if artifact >= 0 then
        local kind = W.game:artifact(artifact)
        if not kind or kind.banned or kind.disabled then
            artifact = -1
            gold *= 2
        end
    end
    if e.human then
        local pictures = {material.gold, gold, first, count}
        if artifact >= 0 or second >= 0 then
            table.insert(pictures, if artifact >= 0 then 8 else second)
            table.insert(pictures, if artifact >= 0 then artifact else more)
        end
        W.ui:message(words.loot(), pictures)
    end
    owner:give(first, count)
    if second >= 0 then owner:give(second, more) end
    owner:give(material.gold, gold)
    if artifact >= 0 then hero:equip(artifact) end
    if e.human then W.ui:refresh() end
end

return table.freeze({
    standing = standing, spacing = spacing, answer = answer, direction = direction, extra = extra,
    plan = plan, dawn = dawn, field = field, defend = defend, loot = loot,
})
