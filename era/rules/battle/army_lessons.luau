--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Policy = require("../world/roster_policy")
local N = require("../api/numbers")
local W = require("../api/world")
local Combat = require("../api/combat")
local Artifacts = require("../heroes/artifact_kinds")
local Origins = require("../heroes/hero_origins")
local c, skill, item = C.creature, C.skill, C.item

local function insight(hero: W.Hero): number
    local points = hero:skill(skill.eagleEye)
    if hero.specialty == C.specialty.secondarySkill and hero.specialtySubject == skill.eagleEye then points += 1 end
    if hero:wears(item.birdOfPerception) then points += 1 end
    if hero:wears(item.stoicWatchman) then points += 1 end
    if hero:wears(item.emblemOfCognizance) then points += 2 end
    return points
end

local tactical = Combat.played(function(hero: W.Hero?, _: W.Army): boolean
    return hero ~= nil and (hero:skill(skill.eagleEye) > 0
        or (hero.specialty == C.specialty.secondarySkill and hero.specialtySubject == skill.eagleEye)
        or hero:wears(item.birdOfPerception) or hero:wears(item.stoicWatchman)
        or hero:wears(item.emblemOfCognizance))
end)

-- In a battle the hero with less insight casts from every school with so many
-- ranks fewer.
local function suppress(e: E.HeroNumber, r: E.HeroNumberResult)
    local battle, hero = W.game.battle, e.hero
    if not battle or not hero then return end
    local first, second = battle:hero(C.side.attacker), battle:hero(C.side.defender)
    if not first or not second or (hero ~= first and hero ~= second) then return end
    local margin = insight(if hero == first then second else first) - insight(hero)
    if margin > 0 then r.value = math.max(0, r.value - margin) end
end

local function suppressionHint(_: E.Configuring, _r: E.ConfiguringResult)
    local text, game = T.elemental_suppression, W.game
    local eagleEye = game:skill(skill.eagleEye)
    if eagleEye then
        eagleEye.name = text.skill()
        for rank = 1, 3 do eagleEye:setText(rank, text.training({rank = game:rankName(rank), points = rank})) end
    end
    game.rules:describeSpecialty(C.specialty.secondarySkill, skill.eagleEye, text.specialty())
    for _, id in ipairs(Artifacts.helps.eagleEye) do
        local artifact = game:artifact(id)
        if not artifact then continue end
        local before = artifact.description
        local close = string.find(before, "}", 1, true)
        local title = if close then string.sub(before, 1, close) .. "\n\n" else ""
        artifact.description = title .. text.artifact({points = if id == item.emblemOfCognizance then 2 else 1})
    end
end

local function guardHint(_: E.Configuring, _r: E.ConfiguringResult)
    local zealot = W.game:creature(c.warZealot)
    if not zealot then return end
    local chance = G.measure("chance", 0, {creature = c.warZealot, quantity = 1})
    zealot.ability ..= " " .. T.interceptors.hint({chance = tostring(chance / 100) .. "%"})
end

-- Each eligible stack gets one attempt in formation order. The first
-- success absorbs the spell even if its mirror finds no legal recipient.
local function intercept(e: E.SpellReaches, r: E.SpellReachesResult)
    local battle, target, side = e.battle, e.target, e.side
    if target.creature == c.warZealot or r.taker ~= target.id then return end
    for _, guard in ipairs(battle:stacks(Combat.enemy(side))) do
        if guard.creature ~= c.warZealot or not guard.alive or guard.disabled or guard.control == side
            or guard:effect(C.spell.backlash) == 0 or not guard:accepts(e.spell, side) then continue end
        local chance = G.measure("chance", 0, {creature = c.warZealot, quantity = guard.count})
        if chance <= 0 or not N.succeeds(chance) then continue end
        r.taker = guard.id
        W.ui:sound("MIRRORIM.wav")
        guard:show(C.effect.magicChannelSuck)
        if G.roll(1, 100) > guard.mirror then return end
        local choices: {number} = {}
        for _, stack in ipairs(battle:stacks(side)) do
            if stack.alive and stack.control == side and stack.creature ~= c.arrowTower and stack:accepts(e.spell, Combat.enemy(side)) then
                table.insert(choices, stack.id)
            end
        end
        if #choices == 1 then r.mirror = choices[1] elseif #choices > 1 then r.mirror = choices[G.roll(1, #choices)] end
        return
    end
end

local function trainRecruits(e: E.TurnStarted, _: E.TurnStartedResult)
    local player, game = e.player, W.game
    if not player or game.day == 1 then return end
    for _, hero in ipairs(player.allHeroes) do
        local faction = Origins.home(hero)
        local basic, veteran =
            game.rules:bred(faction, C.townDwelling.tier1), game.rules:bred(faction, C.townDwelling.upgraded1)
        if faction == C.faction.necropolis or (faction == C.faction.conflux and Policy.neutralTown()) or not veteran
            or not Combat.soldier(veteran.id) then continue end
        for _, troop in ipairs(hero.army.troops) do
            local unit = troop.creature
            if unit ~= veteran.id and (unit == c.peasant or (basic and unit == basic.id)) then
                troop:train(veteran.id)
            end
        end
    end
    W.ui:refresh()
end

-- The first two species of a friendly line are pupil and graduate.
-- Other teachers may participate on both sides.
type Learner = number
local learner = table.freeze({pupil = 1, graduate = 2})
type Line = {C.Creature}
type Pair = {Line}
local rivals: {Pair} = {
    {{c.angel, c.archangel, c.supremeArchangel}, {c.devil, c.archDevil, c.hellBaron}},
    {{c.greaterTitan, c.lordOfThunder}, {c.blackDragon, c.darknessDragon}},
    {{c.genie, c.caliph}, {c.efreet, c.efreetSultan}},
    {{c.orc, c.orcChieftain, c.boar}, {c.woodElf, c.grandElf, c.pegasus, c.silverPegasus}},
    {{c.pixie, c.sprite}, {c.imp, c.familiar}},
    {{c.greenDragon, c.goldDragon, c.diamondDragon}, {c.boneDragon, c.ghostDragon, c.bloodDragon}},
    {{c.rustDragon}, {c.copperGorgon, c.bronzeGorgon}},
    {{c.cavalier, c.champion}, {c.blackKnight, c.blackLord}},
}
local schools: {Pair} = {
    {{c.mage, c.archMage, c.enchanter}, {c.monk, c.zealot, c.warZealot}},
    {{c.lightCrossbowman, c.heavyCrossbowman, c.sharpshooter, c.arcticSharpshooter, c.lavaSharpshooter},
        {c.woodElf, c.grandElf, c.sharpshooter, c.arcticSharpshooter, c.lavaSharpshooter}},
    {{c.griffin, c.royalGriffin, c.firebird, c.phoenix, c.sacredPhoenix},
        {c.roc, c.thunderbird, c.firebird, c.phoenix, c.sacredPhoenix}},
    {{c.efreet, c.efreetSultan, c.fireMessenger}, {c.fireElemental, c.energyElemental, c.fireMessenger}},
}

-- The health of a whole line in an army, and of its pupils.
local function health(army: W.Army, line: Line): (C.Amount, C.Amount)
    local total: C.Amount, pupils: C.Amount = 0, 0
    for _, troop in ipairs(army.troops) do
        local unit = W.game:creature(troop.creature)
        if unit and table.find(line, unit.id) then
            local hp = troop.count * unit.health
            total += hp
            if unit.id == line[learner.pupil] then pupils += hp end
        end
    end
    return total, pupils
end

local function teach(army: W.Army, line: Line, pupils: C.Amount, teachers: C.Amount, roll: C.Amount): string
    if pupils <= 0 or roll > math.clamp(teachers * 5 // pupils, 1, 25) then return "" end
    for _, troop in ipairs(army.troops) do
        if troop.creature == line[learner.pupil] then troop:become(line[learner.graduate]) end
    end
    return "\n" .. T.creature_relationships.trained({
        pupils = G.name("units", line[learner.pupil]), veterans = G.name("units", line[learner.graduate]),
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
    local roll: C.Amount = G.roll(1, 100)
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
