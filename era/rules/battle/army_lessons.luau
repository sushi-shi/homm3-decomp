--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Policy = require("../world/roster_policy")
local N = require("../api/numbers")
local W = require("../api/world")
local Combat = require("../api/combat")
local c, skill, item = C.creature, C.skill, C.item

local function insight(hero: E.DeployLeader): number
    local points = hero.skills[skill.eagleEye]
    if hero.specialty == skill.eagleEye then points += 1 end
    if hero.worn[item.birdOfPerception] then points += 1 end
    if hero.worn[item.stoicWatchman] then points += 1 end
    if hero.worn[item.emblemOfCognizance] then points += 2 end
    return points
end

local function tactical(e: E.BattleWeighed, r: E.BattleWeighedResult)
    local hero = e.hero
    if not hero then return end
    if hero:skill(skill.eagleEye) > 0 or (hero.specialty == C.specialty.skill and hero.specialtySubject == skill.eagleEye)
        or hero:wears(item.birdOfPerception) or hero:wears(item.stoicWatchman)
        or hero:wears(item.emblemOfCognizance) then r.tactical = true end
end

local function suppress(e: E.BattleDeploy, r: E.BattleDeployResult)
    if e.stage ~= "opening" or e.leaders[0].id < 0 or e.leaders[1].id < 0 then return end
    local margin = insight(e.leaders[0]) - insight(e.leaders[1])
    if margin == 0 then return end
    local loser = if margin > 0 then 1 else 0
    local schools = e.leaders[loser].skills
    for id = skill.fireMagic, skill.earthMagic do
        r.skillChanges[loser * #schools + id] = -math.min(schools[id], math.abs(margin))
    end
end

local function suppressionHint(e: E.Description, r: E.DescriptionResult)
    local text = T.elemental_suppression
    if e.kind == "skill" and e.id == skill.eagleEye then
        r.text = if e.rank == 0 then text.skill() else text.training({rank = e.rankName, points = e.rank})
    elseif e.kind == "specialty" and e.ability == 0 and e.subject == skill.eagleEye then
        r.text = text.specialty()
    elseif e.kind == "artifact" and e.id >= item.birdOfPerception and e.id <= item.emblemOfCognizance then
        local close = string.find(r.text, "}", 1, true)
        local title = if close then string.sub(r.text, 1, close) .. "\n\n" else ""
        r.text = title .. text.artifact({points = if e.id == item.emblemOfCognizance then 2 else 1})
    end
end

local function guardHint(e: E.Description, r: E.DescriptionResult)
    if e.kind == "creature" and e.id == c.warZealot then
        local chance = G.measure("chance", 0, {creature = c.warZealot, quantity = 1})
        r.text ..= " " .. T.interceptors.hint({chance = tostring(chance / 100) .. "%"})
    end
end

-- Each eligible stack gets one attempt in formation order. The first
-- success absorbs the spell even if its mirror finds no legal recipient.
local function intercept(e: E.BattleAction, r: E.BattleActionResult)
    if e.stage ~= "redirect" or e.target.unit == c.warZealot then return end
    for i = 0, #e.guards - 1 do
        local guard = e.guards[i]
        if guard.generation == 0 or guard.unit ~= c.warZealot or not guard.mirror then continue end
        local chance = G.measure("chance", 0, {creature = guard.unit, quantity = guard.count})
        if chance <= 0 or not N.succeeds(chance) then continue end
        r.redirect = true
        r.through = i
        r.redirectCue.sound = "MIRRORIM.wav"
        r.redirectCue.effect = C.effect.magicChannelSuck
        r.redirectCue.delay = 100
        if G.roll(1, 100) <= guard.chance then
            local choices: {number} = {}
            for slot = 0, #e.receivers - 1 do
                if e.receivers[slot] > 0 then table.insert(choices, slot) end
            end
            if #choices > 0 then
                r.reflect = true
                local pick = if #choices == 1 then 1 else 1 + G.roll(0, #choices - 1)
                r.destination = choices[pick]
            end
        end
        return
    end
end

local function trainRecruits(e: E.Turn, r: E.TurnResult)
    if e.phase ~= "begin" or e.day <= 1 or e.player < 0 then return end
    if e.subject == "summary" then
        r.walk = "heroes"
        r.refresh = e.players[e.player].localHuman
        return
    end
    local hero = e.hero
    if e.subject ~= "hero" or hero.faction < 0 or hero.faction > 8 or hero.faction == 4
        or (hero.faction == 8 and Policy.neutralTown()) or not Combat.soldier(hero.upgraded) then return end
    for i = 0, #e.army - 1 do
        local stack = e.army[i]
        if stack.count > 0 and stack.unit ~= hero.upgraded and (stack.unit == c.peasant or stack.unit == hero.basic) then
            local change = r.army[i]
            change.replace = true
            change.unit = hero.upgraded
            change.upgrade = true
        end
    end
end

-- The first two species of a friendly line are pupil and graduate.
-- Other teachers may participate on both sides.
type Line = {number}
type Pair = {Line}
local rivals: {Pair} = {
    {{c.angel, c.archangel, c.supremeArchangel}, {c.devil, c.archDevil, c.hellBaron}},
    {{c.titan, c.lordOfThunder}, {c.blackDragon, c.darknessDragon}},
    {{c.genie, c.masterGenie}, {c.efreeti, c.efreetSultan}},
    {{c.orc, c.orcChieftain, c.boar}, {c.woodElf, c.grandElf, c.pegasus, c.silverPegasus}},
    {{c.pixie, c.sprite}, {c.imp, c.familiar}},
    {{c.greenDragon, c.goldDragon, c.diamondDragon}, {c.boneDragon, c.ghostDragon, c.bloodDragon}},
    {{c.rustDragon}, {c.gorgon, c.mightyGorgon}},
    {{c.cavalier, c.champion}, {c.blackKnight, c.dreadKnight}},
}
local schools: {Pair} = {
    {{c.mage, c.archMage, c.enchanter}, {c.monk, c.zealot, c.warZealot}},
    {{c.archer, c.marksman, c.sharpshooter, c.arcticSharpshooter, c.lavaSharpshooter},
        {c.woodElf, c.grandElf, c.sharpshooter, c.arcticSharpshooter, c.lavaSharpshooter}},
    {{c.griffin, c.royalGriffin, c.firebird, c.phoenix, c.sacredPhoenix},
        {c.roc, c.thunderbird, c.firebird, c.phoenix, c.sacredPhoenix}},
    {{c.efreeti, c.efreetSultan, c.fireMessenger}, {c.fireElemental, c.energyElemental, c.fireMessenger}},
}

-- The health of a whole line in an army, and of its pupils.
local function health(army: W.Army, line: Line): (number, number)
    local total, pupils = 0, 0
    for _, troop in ipairs(army.troops) do
        local unit = W.game:creature(troop.creature)
        if unit and table.find(line, unit.id) then
            local hp = troop.count * unit.health
            total += hp
            if unit.id == line[1] then pupils += hp end
        end
    end
    return total, pupils
end

local function teach(army: W.Army, line: Line, pupils: number, teachers: number, roll: number): string
    if pupils <= 0 or roll > math.clamp(teachers * 5 // pupils, 1, 25) then return "" end
    for _, troop in ipairs(army.troops) do
        if troop.creature == line[1] then troop:become(line[2]) end
    end
    return "\n" .. T.creature_relationships.trained({
        pupils = G.name("units", line[1]), veterans = G.name("units", line[2]),
    })
end

local function quarrel(hero: W.Hero, army: W.Army, pair: Pair)
    local morale = hero.moraleBonus
    if morale <= -3 or health(army, pair[1]) == 0 or health(army, pair[2]) == 0 then return end
    local risk = G.measure("chance", 1400, {rank = hero:skill(skill.diplomacy), level = hero:skill(skill.luck)})
    if not N.succeeds(math.min(10000, risk * (1 - math.min(0, morale)))) then return end
    hero.moraleBonus = morale - 1
    W.ui:message(T.creature_relationships.quarrel({
        first = G.name("units", pair[1][1]), second = G.name("units", pair[2][1]), hero = hero.name,
    }))
end

local function study(hero: W.Hero, army: W.Army, pair: Pair)
    local first, firstPupils = health(army, pair[1])
    local second, secondPupils = health(army, pair[2])
    if first == 0 or second == 0 or (firstPupils == 0 and secondPupils == 0) then return end
    -- One roll for both schools. Splitting a stack never changes the odds.
    local roll = G.roll(1, 100)
    local note = teach(army, pair[1], firstPupils, second, roll)
    note ..= teach(army, pair[2], secondPupils, first, roll)
    if note ~= "" then W.ui:message(T.creature_relationships.training({hero = hero.name}) .. note) end
end

local function camp(e: E.TurnStarted, _: E.TurnStartedResult)
    local player = e.player
    if not player then return end
    for _, hero in ipairs(W.game.heroes) do
        local army = hero.army
        if hero.owner ~= player or not army then continue end
        for _, pair in ipairs(rivals) do quarrel(hero, army, pair) end
        for _, pair in ipairs(schools) do study(hero, army, pair) end
    end
end

return table.freeze({
        tactical = tactical,
    suppress = suppress,
    suppressionHint = suppressionHint,
    guardHint = guardHint,
    intercept = intercept,
    trainRecruits = trainRecruits,
    camp = camp,
})
