--!strict
local C = require("../api/catalog")
local G = require("../api/game")
local Site = require("../api/site")
local State = require("../api/state")
local W = require("../api/world")
local Names = require("./landmark_sites")
local words = require("../api/text").transformation_altar

local unit = C.creature
-- The week of the last sacrifice at each altar, from 1.
local used = State.object("transformation_altar.week")
local rates = {100, 75, 66, 50, 33, 25, 10, 0}
local neutral = {
    {unit.halfling},
    {unit.rogue},
    {unit.mummy},
    {unit.sharpshooter},
    {unit.arcticSharpshooter, unit.lavaSharpshooter, unit.goldGolem},
    {unit.enchanter, unit.sorceress, unit.diamondGolem},
    {unit.faerieDragon},
    {unit.faerieDragon},
}

-- What a troop can become. Each faction has the column of its own number, and
-- one more is for the neutral troops, even if it offers several units.
export type Column = number
local column = table.freeze({none = -1, neutral = 9})
-- The level above those that a town breeds, counted from 0.
local eighth: C.Amount = 7
type Group = {troop: W.Troop, faction: Column, factions: number, columns: {{C.Creature}}}

local function destinations(troop: W.Troop): Group?
    local game = W.game
    local id = troop.creature
    local kind = game:creature(id)
    local expanded = game:creature(unit.dracolich) ~= nil
    local function strength(other: C.Creature): number
        local one = game:creature(other)
        return if one then one.fightValue else 0
    end
    if not kind or kind.tier < 1 or kind.tier > 8
        or (id >= unit.catapult and id <= unit.arrowTower)
        or (id >= unit.ghost and id <= unit.emissaryOfLore)
        or (id >= unit.paladinA and id <= unit.astralSpiritD)
        or (expanded and kind.fightValue > strength(unit.darknessDragon)) then
        return nil
    end
    local tier = kind.tier - 1
    if tier >= C.townDwelling.tier7 and expanded and kind.fightValue >= strength(unit.bloodDragon) then
        tier = eighth
    end
    local columns: {{number}} = {}
    local factions = 0
    for i = 1, #Names.towns do columns[i] = {} end
    local function add(town: Column, target: C.Creature)
        local one = game:creature(target)
        if not one or one.health <= 0 then return end
        local options = columns[town + 1]
        if #options == 0 then factions += 1 end
        table.insert(options, target)
    end
    for town: C.Faction = 0, C.faction.last do
        if tier == eighth then
            add(town, unit.supremeArchangel + town)
        elseif tier == C.townDwelling.tier7 and town == C.faction.rampart and G.enabled("rampart_dragons") then
            add(town, unit.greenDragon)
        else
            local one = game.rules:bred(town, tier)
            if one then add(town, one.id) end
        end
    end
    if tier == C.townDwelling.tier7 and expanded then
        add(column.neutral, unit.gorynych)
    else
        for _, target in ipairs(neutral[tier + 1]) do add(column.neutral, target) end
    end
    if factions < 2 then return nil end
    return {troop = troop, faction = if kind.faction < 0 then column.neutral else kind.faction,
        factions = factions, columns = columns}
end

-- The spell points to spend. The computer keeps a quarter of its mana.
local function invest(hero: W.Hero, human: boolean, available: number, count: number): number?
    local costs: {number} = {}
    local rows: {string} = {}
    for _, rate in ipairs(rates) do
        local cost = available * rate // 100
        if costs[#costs] == cost then continue end
        table.insert(costs, cost)
        table.insert(rows, if cost > 0 then words.invest({mana = cost}) else words.randomFactions())
    end
    if human then
        local row = W.ui:pick(words.transform({count = count}), rows)
        return if row then costs[row] else nil
    end
    for _, cost in ipairs(costs) do
        if cost >= 25 and cost <= hero.mana * 3 // 4 then return cost end
    end
    return 0
end

-- The faction all stacks shall turn to. The computer prefers its own.
local function chooseFaction(hero: W.Hero, human: boolean, groups: {Group}): Column?
    local factions: {Column} = {}
    local rows: {string} = {}
    local best: Column? = nil
    local most = 0
    for i, town in ipairs(Names.towns) do
        local count = 0
        for _, group in ipairs(groups) do
            if group.faction == i - 1 then continue end
            if #group.columns[i] == 0 then
                count = 0
                break
            end
            count += 1
        end
        if count == 0 then continue end
        table.insert(factions, i - 1)
        table.insert(rows, words.faction({count = count, faction = town}))
        local score = if i - 1 == hero.profession // 2 then 20 else count
        if score > most then best, most = i - 1, score end
    end
    if not human then return best end
    if #rows == 0 then return nil end
    local row = W.ui:pick(words.chooseFaction(), rows)
    return if row then factions[row] else nil
end

local function draw(group: Group, chosen: Column, chance: number): C.Creature
    -- Six tickets split evenly among one, two or three units. A paid
    -- miss is distributed only among the other eligible factions.
    local others = group.factions - 1
    local total = if chance == 0 then group.factions else 100 * others
    local roll = G.roll(0, 6 * total - 1)
    for i, options in ipairs(group.columns) do
        if #options == 0 then continue end
        local weight = if chance == 0 then 1 elseif i - 1 == chosen then chance * others else 100 - chance
        local tickets = 6 * weight
        if roll < tickets then return options[1 + roll % #options] end
        roll -= tickets
    end
    return group.troop.creature
end

local function spent(_: W.Hero, altar: W.Object): string?
    return if used:get(altar) == Site.week() then words.visited() else nil
end

local function visit(hero: W.Hero, altar: W.Object, owner: W.Player): boolean
    if used:get(altar) == Site.week() then return Site.refuse(words.closed()) end
    local human = owner.human
    local groups: {Group} = {}
    local army = hero.army
    for _, troop in ipairs(if army then army.troops else {}) do
        local group = destinations(troop)
        if group then table.insert(groups, group) end
    end
    if #groups == 0 then return Site.refuse(words.noTroops()) end
    local limit = G.measure("limit", 0, {low = 1, high = 100})
    local chance = invest(hero, human, math.clamp(hero.mana, 0, limit), #groups)
    if not chance then return true end
    local chosen: Column = column.none
    if chance > 0 then
        local town = chooseFaction(hero, human, groups)
        if not town then return human end
        chosen = town
    end

    hero.mana -= chance
    used:set(altar, Site.week())
    local changed = 0
    for _, group in ipairs(groups) do
        if group.faction == chosen then continue end
        local target = draw(group, chosen, chance)
        if target ~= group.troop.creature and group.troop:become(target) then changed += 1 end
    end
    W.ui:refresh()
    W.ui:sound("TELPTOUT.wav")
    W.ui:message(words.result({count = changed}))
    return true
end

return Site.define("transformation_altar", {{
    subtype = C.landmark.altar, name = words.name, hint = words.hint, spent = spent, visit = visit,
    worth = function(_: W.Hero, _: W.Object): number return 400 end,
}})
