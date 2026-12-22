--!strict
-- WoG 106. Asmodeus commands the attacking army for a price.
local api = require("./api")
local ids = require("./ids")
local skill,spell = ids.skill,ids.spell
local candidates = {ids.hero.xeron, ids.hero.kilgor, ids.hero.roland}

local function artifact(e: api.Artifact, r: api.ArtifactResult)
    if e.id == ids.artifact.hourglassOfTheEvilHour then
        r.cost,r.rarity = 2*r.cost,2
    end
end

local function hourglass(e: api.Hourglass, r: api.HourglassResult)
    if not e.human or not e.equipped then return end
    for i,id in candidates do
        if e.spare[i-1] then r.leader = id end
    end
    if r.leader < 0 then return end
    r.prompt = "Summon Asmodeus to command your army? His price is one point of Spell Power. " ..
        "If you cannot pay, he takes the Hourglass and sends three Devils."
    r.name = "Asmodeus"
    r.level,r.experience,r.stats = 31,600000,math.min(95,13+e.summoned)
    r.mana = r.stats*20
    for _,id in {skill.wisdom,skill.sorcery,skill.fireMagic,skill.leadership,skill.resistance,
        skill.luck,skill.intelligence,skill.archery,skill.ballistics,skill.offence} do
        r.mastery[id] = 3
    end
    for _,id in {spell.fireWall,spell.berserk,spell.inferno,spell.fireShield,spell.fireball,
                 spell.sacrifice,spell.armageddon} do
        r.spells[id] = true
    end
end

local function offering(e: api.Offering, r: api.OfferingResult)
    r.increase = e.victory and e.stat < 95
    if e.empty then r.imps = 3 end
    if e.power > 1 and e.power <= 249 then
        r.cost,r.notice = 1,"Asmodeus collects one point of Spell Power."
    else
        r.surrenderItem,r.devils = true,3
        r.notice = "Asmodeus takes the Hourglass and sends three Devils to collect his debt."
    end
end

return {onArtifact=artifact,onHourglass=hourglass,onOffering=offering}
