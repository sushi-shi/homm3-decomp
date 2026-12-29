--!strict
--@script 72
--@option 106
-- WoG 106 (script 72). A hero whom nobody may hire becomes Asmodeus. He
-- commands the army of an attacker who wears the Hourglass, for a piece of the soul.
local api = require("./api")
local ids = require("./ids")
local profession = require("./game_ids").profession
local say = require("./text_wog_72").say
local skill, spell = ids.skill, ids.spell
local HOURGLASS = ids.artifact.hourglassOfTheEvilHour

local function artifact(e: api.Artifact, r: api.ArtifactResult)
    if e.id == HOURGLASS then r.cost, r.rarity = 2*r.cost, 2 end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.id ~= HOURGLASS then return end
    if e.kind == "artifactName" then
        r.text = say(106002)
    elseif e.kind == "artifact" then
        r.text = say(106003)
    end
end

local function prepare(e: api.Asmodeus, r: api.AsmodeusResult)
    -- The last unavailable hero in the script's list takes the role.
    for _, id in {ids.hero.xeron, ids.hero.kilgor, ids.hero.roland} do
        if e.spare[id] then r.leader = id end
    end
    -- Earlier saves can already have assigned Orrin and accumulated spoils.
    if e.restoring and e.spare[ids.hero.orrin] then r.leader = ids.hero.orrin end
    if r.leader < 0 then
        r.notice = say(106001)
        return
    end
    r.name = say(106007)
    r.level, r.experience, r.stats = 31, 600000, 13
    for i, id in {skill.wisdom, skill.sorcery, skill.fireMagic, skill.leadership, skill.resistance,
        skill.luck, skill.intelligence, skill.archery, skill.ballistics, skill.offence} do
        r.skills[i-1] = id
    end
    for _, id in {spell.fireWall, spell.berserk, spell.inferno, spell.fireShield, spell.fireball,
                  spell.sacrifice, spell.armageddon} do
        r.spells[id] = true
    end
    r.commanderAbsent = true -- CO:E0, line 112
    if r.leader == ids.hero.kilgor then
        r.profession, r.specialty = profession.demoniac, skill.resistance
    elseif r.leader == ids.hero.roland then
        r.profession, r.specialty = profession.heretic, skill.sorcery
    end
end

local function hourglass(e: api.Hourglass, r: api.HourglassResult)
    if e.human and e.equipped then r.prompt = say(106004) end
end

local function offering(e: api.Offering, r: api.OfferingResult)
    r.increase = e.victory and e.stat < 95
    -- A retreat and a surrender both leave the surviving troops with the summoner.
    r.forfeit = not e.victory and not e.escaped
    local texts = {hrname=e.name, hisher=say(if e.female then "wog.whose1" else "wog.whose0"),
                   rpower=e.power-1}
    if e.empty or r.forfeit then
        r.imps, r.gift = 3, say(106008, texts)
    end
    if e.power > 1 and e.power <= 249 then
        r.cost = 1
        r.notice = say(if e.power ~= e.current then 106009 else 106010, texts)
    else
        r.surrenderItem, r.devils = true, 3
        r.notice = say(106011, texts)
    end
end

return {onArtifact=artifact, onDescription=describe, onAsmodeus=prepare, onHourglass=hourglass,
        onOffering=offering}
