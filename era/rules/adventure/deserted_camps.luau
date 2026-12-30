--!strict
-- A band that was beaten or has fled leaves a camp. The hero can search it at
-- once, and it is gone when the hero leaves. The goods depend on the troops who
-- lived there and on their price, of which a band that fled leaves one half.
local C = require("../api/catalog")
local E = require("../api/events")
local W = require("../api/world")
local Bands = require("./departed_bands")
local Tally = require("../economy/tally")
local words = require("../api/text").monster_resources

local U, R = C.creature, C.resource
local most = 2147483647
local march = 100

local supplies: {[C.Creature]: C.Resource} = {
    [U.treefolk] = R.wood, [U.briarTreefolk] = R.wood, [U.woodElf] = R.wood, [U.grandElf] = R.wood,
    [U.stoneGolem] = R.ore, [U.ironGolem] = R.ore, [U.dwarf] = R.ore, [U.battleDwarf] = R.ore,
    [U.genie] = R.mercury, [U.caliph] = R.mercury, [U.devil] = R.mercury, [U.archDevil] = R.mercury,
    [U.redDragon] = R.sulfur, [U.blackDragon] = R.sulfur, [U.rustDragon] = R.sulfur,
    [U.greaterTitan] = R.gems, [U.faerieDragon] = R.gems, [U.crystalDragon] = R.crystal,
    [U.goldGolem] = R.gold, [U.diamondGolem] = R.mithril, [U.diamondDragon] = R.mithril,
}

-- What a camp of this value holds: one material and gold, or more gold alone.
local function loot(creature: C.Creature, value: number): Tally.Bundle
    local kind = supplies[creature] or (if value >= 4000 then R.ore else R.gold)
    if kind == R.mithril and not W.game.rules.mithril then kind = R.gems end
    if kind == R.gold then return {[R.gold] = value // 10} end
    local unit = if kind == R.wood or kind == R.ore then 1000 elseif kind == R.mithril then 8000 else 2000
    return {[kind] = math.min(250, 1 + value // unit), [R.gold] = value // 18}
end

-- The computer weighs the goods against the movement.
local function worthwhile(goods: Tally.Bundle): boolean
    local value = -march
    for id = R.first, R.last do
        value += (goods[id] or 0) * (if id == R.gold then 1 elseif id == R.wood or id == R.ore then 100 else 250)
    end
    return value > 0
end

local function search(e: E.Visited, _: E.VisitedResult)
    local hero, band = e.hero, Bands.departed(e)
    local owner = if hero then hero.owner else nil
    if not hero or not owner or not band then return end
    local price = band.count * band.creature:cost(R.gold)
    local value = if band.fled then price // 2 else price
    if value < 10 or price > most or hero.movement < march then return end
    local goods = loot(band.creature.id, value)
    for id = R.first, R.last do
        if owner:resource(id) > most - (goods[id] or 0) then return end
    end
    if e.human then
        if not W.ui:ask(words.search({goods = Tally.changes(goods), march = march})) then return end
    elseif not worthwhile(goods) then
        return
    end
    hero.movement -= march
    for id = R.first, R.last do
        local amount = goods[id] or 0
        if amount > 0 then owner:give(id, amount) end
    end
end

return table.freeze({search = search, meet = Bands.meet})
