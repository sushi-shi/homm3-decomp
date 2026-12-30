--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local State = require("../api/state")
local W = require("../api/world")

local unit, item, trait = C.creature, C.item, C.trait
local allKinds: {C.Creature} = {
    unit.greenDragon, unit.goldDragon, unit.diamondDragon, unit.redDragon, unit.blackDragon,
    unit.darknessDragon, unit.boneDragon, unit.ghostDragon, unit.bloodDragon, unit.dracolich,
    unit.gorynych, unit.faerieDragon, unit.rustDragon, unit.crystalDragon, unit.azureDragon,
}

-- Each upper bound is exclusive. The draw includes 100, so the last band ends at 101.
type Band = {upper: C.Amount, unit: C.Creature}
local common: {Band} = {
    {upper = 10, unit = unit.greenDragon}, {upper = 20, unit = unit.redDragon},
    {upper = 30, unit = unit.blackDragon}, {upper = 40, unit = unit.goldDragon},
    {upper = 50, unit = unit.boneDragon}, {upper = 60, unit = unit.ghostDragon},
    {upper = 65, unit = unit.darknessDragon}, {upper = 70, unit = unit.diamondDragon},
    {upper = 75, unit = unit.bloodDragon}, {upper = 80, unit = unit.dracolich},
    {upper = 85, unit = unit.crystalDragon}, {upper = 90, unit = unit.faerieDragon},
    {upper = 95, unit = unit.rustDragon}, {upper = 101, unit = unit.azureDragon},
}
local dead: {Band} = {
    {upper = 45, unit = unit.boneDragon}, {upper = 70, unit = unit.ghostDragon},
    {upper = 90, unit = unit.bloodDragon}, {upper = 101, unit = unit.dracolich},
}
local fire: {Band} = {
    {upper = 60, unit = unit.redDragon}, {upper = 80, unit = unit.blackDragon},
    {upper = 90, unit = unit.darknessDragon}, {upper = 101, unit = unit.rustDragon},
}
local forest: {Band} = {
    {upper = 70, unit = unit.greenDragon}, {upper = 90, unit = unit.goldDragon},
    {upper = 101, unit = unit.diamondDragon},
}
local snow: {Band} = {
    {upper = 25, unit = unit.boneDragon}, {upper = 45, unit = unit.ghostDragon},
    {upper = 65, unit = unit.azureDragon}, {upper = 80, unit = unit.crystalDragon},
    {upper = 90, unit = unit.diamondDragon}, {upper = 101, unit = unit.rustDragon},
}
local swamp: {Band} = {
    {upper = 50, unit = unit.gorynych}, {upper = 85, unit = unit.greenDragon},
    {upper = 101, unit = unit.rustDragon},
}
local rare: {Band} = {
    {upper = 30, unit = unit.faerieDragon}, {upper = 55, unit = unit.rustDragon},
    {upper = 80, unit = unit.crystalDragon}, {upper = 101, unit = unit.azureDragon},
}
local faerie: {Band} = {{upper = 101, unit = unit.faerieDragon}}
local rust: {Band} = {{upper = 101, unit = unit.rustDragon}}

local ground = {dead, common, forest, snow, swamp, common, fire, fire, common, common}
local enchanted = {common, faerie, dead, forest, dead, rare, common, fire, rust, faerie}

local function dragon(terrain: C.Terrain, magic: C.Ground): C.Creature
    if G.roll(1, 100) > 90 then
        return allKinds[G.roll(0, #allKinds - 1) + 1]
    end
    local row = enchanted[magic + 1] or ground[terrain + 1] or common
    local roll = G.roll(0, 100)
    for _, band in ipairs(row) do
        if roll < band.upper then return band.unit end
    end
    return row[#row].unit
end

-- The Gold Tower Arrow strengthens the towers of a besieged hero. A besieger
-- silences them with it, unless they have it too.
local function towers(e: E.HeroNumber, r: E.HeroNumberResult)
    local hero, arrow = e.hero, W.game:artifact(item.miredInNeutrality)
    if not hero or not arrow or not arrow.finished or hero:equipped(arrow.id) == 0 or G.enabled("advanced_classes") then return end
    if e.id == C.side.defender then
        r.value = 2 + hero:skill(C.skill.siegeBallistics)
    elseif r.value == e.base then
        r.value = 0
    end
end

local function wears(stack: W.Stack, artifact: C.Item): boolean
    local hero = stack.hero
    return hero ~= nil and hero:equipped(artifact) > 0
end

local function answer(e: E.StackNumber, r: E.StackNumberResult)
    if not e.ranged and wears(e.stack, item.crimsonShieldOfRetribution) then r.value = C.reply.after end
end

local function secondBlow(e: E.StackNumber, r: E.StackNumberResult)
    if not e.ranged and not e.stack:is(trait.shootingArmy) and wears(e.stack, item.barbarianLordsAxeOfFerocity) then r.value += 1 end
end

local function courage(e: E.StackNumber, r: E.StackNumberResult)
    local stack = e.stack
    if r.value < 1 and stack:is(trait.dragon) and not stack:is(trait.undead) and wears(stack, item.dragonheart) then r.value = 1 end
end

-- The attempt at the battle in which the Dragonheart of a side has called.
local called = State.side("dragonheart.called")

-- The first turn of a side calls a dragon to a hero with the Dragonheart. The
-- hero can still call elementals later.
local function call(e: E.StackTurn, _: E.StackTurnResult)
    local battle = e.battle
    local side = battle.control
    local hero = battle:hero(side)
    if not hero or called:get(side) == battle.attempt then return end
    called:set(side, battle.attempt)
    if hero:equipped(item.dragonheart) == 0 then return end
    local place = battle.place
    local terrain: C.Terrain = if place then place.square.terrain else C.terrain.none
    local kind = W.game:creature(dragon(terrain, battle.ground))
    if not kind then return end
    local count = math.max(1, math.max(1, hero.level * 100) // kind.health)
    local hex = battle:landing(side, kind.id)
    if not hex then return end
    W.ui:log(W.game:phrase(C.phrase.summonCreaturesFormat,
        {hero.name, tostring(count), if count == 1 then kind.name else kind.plural}) or "")
    local stack = battle:summon(side, kind.id, count, hex)
    if stack then stack:mark(trait.summoned, true) end
end

return table.freeze({towers = towers, answer = answer, secondBlow = secondBlow, courage = courage, call = call})
