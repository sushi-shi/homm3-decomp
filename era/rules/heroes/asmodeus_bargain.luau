--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local Inventory = require("./relic_inventory")

local hourglass = C.item.hourglassOfTheEvilHour
local text = T.hourglass

local function relic(e: E.Artifact, r: E.ArtifactResult)
    if e.id ~= hourglass then return end
    r.cost = G.measure("cost", r.cost, { high = 1000000 })
    r.rarity = 2
end

local function describe(e: E.Description, r: E.DescriptionResult)
    if e.id ~= hourglass then return end
    if e.kind == "artifactName" then r.text = text.name() end
    if e.kind == "artifact" then r.text = text.effect({ artifact = text.name() }) end
end

local skill, spell = C.skill, Inventory.spell
local skills = {
    skill.wisdom, skill.sorcery, skill.fireMagic, skill.leadership, skill.resistance,
    skill.luck, skill.intelligence, skill.archery, skill.ballistics, skill.offence,
}
local spells = {
    spell.fireWall, spell.berserk, spell.inferno, spell.fireShield, spell.fireball, spell.sacrifice, spell.armageddon,
}

local function demon(_e: E.Asmodeus, r: E.AsmodeusResult)
    r.name = text.demon()
    r.profession = 7 -- Heretic
    r.level = 31
    r.experience = 600000
    r.stats = 13
    for i, id in ipairs(skills) do r.skills[i - 1] = id end
    for _, id in ipairs(spells) do r.spells[id] = true end
end

local function bargain(e: E.Hourglass, r: E.HourglassResult)
    if e.human and e.equipped then r.prompt = text.bargain() end
end

local function offering(e: E.Offering, r: E.OfferingResult)
    r.increase = e.victory and e.stat < 95
    r.forfeit = not e.victory and not e.escaped
    if e.empty or r.forfeit then
        r.imps = G.measure("reward", 0, { low = 1, high = 7 })
        local gift = { count = r.imps, hero = e.name }
        r.gift = if r.imps == 1 then text.oneImp(gift) else text.manyImps(gift)
    end
    if e.power > 1 and e.power <= 249 then
        r.cost = 1
        r.notice = text.payment({ hero = e.name, power = e.power - 1 })
    else
        r.surrenderItem = true
        r.devils = 3
        r.notice = text.forfeiture()
    end
end

return table.freeze({ relic = relic, describe = describe, demon = demon, bargain = bargain, offering = offering })
