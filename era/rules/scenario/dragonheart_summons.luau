--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")

local unit = C.creature
local allKinds = {
    unit.greenDragon, unit.goldDragon, unit.diamondDragon, unit.redDragon, unit.blackDragon,
    unit.darknessDragon, unit.boneDragon, unit.ghostDragon, unit.bloodDragon, unit.dracolich,
    unit.gorynych, unit.faerieDragon, unit.rustDragon, unit.crystalDragon, unit.azureDragon,
}

-- Each upper bound is exclusive. The draw includes 100, so the last band ends at 101.
type Band = {upper: number, unit: number}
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

local function dragon(terrain: number, magic: number): number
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

local function relic(e: E.BattleRelic, r: E.BattleRelicResult)
    local worn, item = e.worn, C.item
    if e.moment == "towers" then
        if e.relics[1] and worn[item.goldTowerArrow] > 0 and not G.enabled("advanced_classes") then
            r.shots = if e.defending then 2 + e.ballistics else 0
        end
    elseif e.moment == "answer" and worn[item.crimsonShieldOfRetribution] > 0 then
        r.retaliate = true
    elseif e.moment == "strike" and not e.shooting and worn[item.barbarianLordsAxeOfFerocity] > 0 then
        r.extraStrike = true
    elseif e.moment == "morale" and worn[item.dragonheart] > 0 and e.dragon and not e.undead then
        r.cheerful = true
    elseif e.moment == "summon" and worn[item.dragonheart] > 0 then
        r.unit = dragon(e.terrain, e.magic)
        r.health = math.max(1, e.level * 100)
    end
end

return table.freeze({relic = relic})
