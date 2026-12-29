--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local words = require("../api/text").pass_garrisons
local unit, item, material = C.creature, C.item, C.resource

local function density(e: E.GarrisonPlan, r: E.GarrisonPlanResult)
    local box = r.box
    box.kind, box.count, box.start = "radio", 4, math.clamp(e.last, 0, 3)
    box.text = words.density()
    box.rows[0], box.rows[1] = words.none(), words.few()
    box.rows[2], box.rows[3] = words.several(), words.all()
end

-- Two flank companies and five centre stacks. Roll within one terrain so
-- expanding its roster cannot change another terrain's distribution.
local function company(wing: number, flank: number, core: number, line: number)
    return {wing = wing, flank = flank, core = core, line = line}
end

local rosters = {
    {
        company(unit.powerLich,1,unit.lich,2), company(unit.wraith,6,unit.lich,2),
        company(unit.vampireLord,2,unit.lich,2), company(unit.powerLich,1,unit.skeletonWarrior,13),
        company(unit.ghost,13,unit.mummy,6),
    },
    {
        company(unit.enchanter,1,unit.sorceress,1), company(unit.enchanter,1,unit.nomad,8),
        company(unit.sorceress,1,unit.hellSteed,1),
    },
    {
        company(unit.marksman,4,unit.archer,9), company(unit.zealot,1,unit.monk,3),
        company(unit.grandElf,3,unit.woodElf,6), company(unit.sharpshooter,3,unit.sharpshooter,5),
        company(unit.warZealot,1,unit.warZealot,1), company(unit.silverPegasus,3,unit.woodElf,6),
        company(unit.royalGriffin,3,unit.archer,9), company(unit.zealot,3,unit.crusader,3),
        company(unit.sylvanCentaur,3,unit.centaurCaptain,12),
    },
    {
        company(unit.santaGremlin,5,unit.masterGremlin,6), company(unit.archMage,2,unit.mage,3),
        company(unit.arcticSharpshooter,2,unit.arcticSharpshooter,2),
        company(unit.stormElemental,3,unit.iceElemental,5), company(unit.obsidianGargoyle,12,unit.archMage,1),
        company(unit.naga,1,unit.masterGremlin,6), company(unit.masterGenie,1,unit.masterGremlin,6),
    },
    {
        company(unit.lizardWarrior,5,unit.lizardman,8), company(unit.dragonFly,6,unit.lizardWarrior,5),
        company(unit.wyvern,1,unit.lizardman,7), company(unit.lizardWarrior,6,unit.mightyGorgon,1),
    },
    {
        company(unit.orcChieftain,4,unit.orc,6), company(-1,0,unit.cyclopsKing,1),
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
        company(unit.efreetSultan,1,unit.magog,3), company(unit.hornedDemon,5,unit.gog,7),
    },
}

local function recruit(e: E.Garrison, r: E.GarrisonResult)
    local choices = rosters[e.terrain + 1]
    if not choices then return end
    local pick = choices[G.roll(1, #choices)]
    r.wings, r.flanks, r.center, r.line = pick.wing, pick.flank, pick.core, pick.line
end

local function reinforce(e: E.GarrisonWeek, r: E.GarrisonWeekResult)
    for i = 0, #e.count - 1 do
        if e.count[i] > 0 then r.add[i] = G.measure("growth", e.count[i], {low = 1, high = 1000000}) end
    end
end

local rocks = {84,75,21,75,66,75,84,79}
local posts = {10,13,30,44,47,61,64,78,81,95,112,115,129,132,146,149,166,180,183}
local function field(e: E.GarrisonField, r: E.GarrisonFieldResult)
    local obstacle = rocks[e.terrain + 1]
    if not obstacle then return end
    for i, hex in ipairs(posts) do
        local slot = r.rocks[i - 1]
        slot.id, slot.hex = obstacle, hex
    end
end

local fire = {{45,3},{46,3},{79,1},{97,3},{98,1},{113,1},{147,3},{148,3},{181,1},{182,1}}
local ice = {{29,3},{79,3},{131,1},{181,1}}
local barriers = {43,27,9,179,163,145,114,98,80}
local function defend(e: E.GarrisonFight, r: E.GarrisonFightResult)
    if e.round == 0 then
        for row = 0, 10 do
            r.mines[2*row], r.mines[2*row+1] = row*17+14, row*17+15
        end
        return
    end
    r.forget = true
    if e.terrain == 1 or e.terrain == 4 then
        r.sand = 32
    elseif e.round % 2 == 1 then
        if e.terrain == 7 or e.terrain == 3 then
            local spells = if e.terrain == 7 then fire else ice
            local slots = if e.terrain == 7 then r.walls else r.cold
            for i, position in ipairs(spells) do
                local slot = slots[i - 1]
                slot.hex, slot.mastery = position[1], position[2]
            end
        else
            for i, hex in ipairs(barriers) do r.fields[i - 1] = hex end
        end
    end
end

local treasures = {
    item.centaurAxe, item.blackshardOfTheDeadKnight, item.shieldOfTheDwarvenLords,
    item.shieldOfTheYawningDead, item.helmOfTheAlabasterUnicorn, item.skullHelmet,
    item.breastplateOfPetrifiedWood, item.ribCage, item.deadMansBoots, item.bowOfElvenCherrywood,
    item.bowstringOfTheUnicornsMane, item.stoicWatchman, item.badgeOfCourage,
    item.ringOfTheWayfarer, item.ringOfVitality, item.ringOfLife,
}

local function bundle(low: number, high: number): (number, number)
    local kind = G.roll(0, if G.enabled("mithril") then 6 else 5)
    if kind == material.gold then kind = material.mithril end
    local common = kind == material.wood or kind == material.ore
    return kind, if common then G.roll(low, high) else G.roll(2, 4)
end

local function loot(_e: E.GarrisonLoot, r: E.GarrisonLootResult)
    r.first, r.firstCount = bundle(5, 8)
    local minimum = G.measure("reward", 0, {low = 1, high = 536870911})
    r.gold = G.roll(minimum, 2 * minimum)
    local bonus = G.roll(1, 5)
    if bonus == 1 then r.firstCount *= 2
    elseif bonus == 2 then r.gold *= 2
    elseif bonus == 3 then r.second, r.secondCount = bundle(3, 7)
    elseif bonus == 4 then r.artifact = treasures[G.roll(1, #treasures)] end
    r.message = words.loot()
end

return table.freeze({
    density = density, recruit = recruit, reinforce = reinforce, field = field, defend = defend, loot = loot,
})
