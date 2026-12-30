--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local Draw = require("./world_draws")
local Origins = require("../heroes/hero_origins")
local U, S, R, fate = C.creature, C.skill, C.resource, C.fate
local game = W.game

-- Higher difficulties burden a person more.
local function burdened(owner: W.Player?): boolean
    return Draw.succeeds("random_starts", if owner and owner.human then Draw.owner.person else Draw.owner.computer,
        game.difficulty)
end

-- What a town cannot build: the highest level of its guild, the resource silo,
-- in a Fortress the Glyphs of Fear, or the upgrade of the dwelling of a tier.
type Ban = number
local ban = table.freeze({
    guild = 0, silo = 1,
    tierOne = 2, tierTwo = 3, tierThree = 4, tierFour = 5, tierFive = 6, tierSix = 7, tierSeven = 8,
})

-- Three passes over all towns. A building that stands, or that the town
-- cannot have anyway, wastes the draw.
local function buildings(_: E.MapPrepared, _: E.MapPreparedResult)
    if game.campaign then return end
    for _ = 1, 3 do
        for _, object in ipairs(game:objects(C.object.town)) do
            local town = object.town
            if not town or town.goal or not burdened(town.owner) then continue end
            local faction = town.faction
            local pick: Ban = G.roll(ban.guild, ban.tierSeven)
            if pick == ban.guild then
                town:forbid(if faction == C.faction.castle then C.building.mageGuild4
                    elseif faction == C.faction.stronghold or faction == C.faction.fortress then C.building.mageGuild3
                    else C.building.mageGuild5)
            elseif pick == ban.silo then
                town:forbid(if faction == C.faction.fortress then C.building.glyphsOfFear else C.building.resourceSilo)
            else
                town:forbid(35 + pick) -- the upgraded dwelling of the tier
            end
        end
    end
end

-- Visit prohibitions leave compulsory routes, prisons and resources accessible.
local curses: {C.Fate} = {
    fate.lockedPlace, fate.losesGold, fate.losesMana, fate.slowed, fate.waterWheelForbidden, fate.dwellingForbidden,
    fate.arenaForbidden, fate.powerSchoolForbidden, fate.gardenOfRevelationForbidden, fate.libraryForbidden,
    fate.defenseTowerForbidden, fate.mercCampForbidden, fate.magicSchoolForbidden, fate.universityForbidden,
    fate.warSchoolForbidden, fate.witchHutForbidden, fate.mysticalGardenForbidden,
    fate.thievesDenForbidden, fate.fountainOfYouthForbidden, fate.sepulcherForbidden, fate.hillFortForbidden,
    fate.shrineForbidden, fate.lighthouseForbidden, fate.landCartographerForbidden,
    fate.undergroundCartographerForbidden, fate.waterCartographerForbidden, fate.blackMarketForbidden,
    fate.obeliskForbidden, fate.pillarOfFireForbidden, fate.tradingPostForbidden, fate.pyramidForbidden,
    fate.observatoryForbidden, fate.sanctuaryForbidden, fate.scholarForbidden, fate.stablesForbidden,
    fate.treeOfKnowledgeForbidden, fate.tavernForbidden, fate.magicWellForbidden,
}
local penalties: {[C.Fate]: C.Amount} = {
    [fate.lockedPlace] = -1, -- any place on the body, the game draws one
    [fate.losesGold] = 50, [fate.losesMana] = 3, [fate.slowed] = 50}
local function burdens(_: E.MapPrepared, _: E.MapPreparedResult)
    if game.campaign then return end
    for _ = 1, 3 do
        for _, hero in ipairs(game.heroes) do
            if not hero.owner and not hero.available or not burdened(hero.owner) then continue end
            local kind = curses[1 + G.roll(0, #curses - 1)]
            hero:afflict(kind, penalties[kind] or 0, G.measure("duration", 0, {low = 1, high = 999}))
        end
    end
end

local patrols: {[C.Resource]: {{C.Creature}}} = {
    [R.mercury] = {{U.gog, U.hellHound, U.imp}, {U.zombie, U.wight, U.skeleton}},
    [R.sulfur] = {{U.harpy, U.beholder, U.troglodyte}, {U.primitiveLizardman, U.serpentFly, U.gnoll}},
    [R.crystal] = {{U.dwarf, U.woodElf, U.centaur}, {U.goblinWolfRider, U.orc, U.goblin}},
    [R.gems] = {{U.stoneGargoyle, U.stoneGolem, U.apprenticeGremlin}, {U.lightCrossbowman, U.griffin, U.pikeman}},
    [R.gold] = {{U.stormElemental, U.sprite, U.iceElemental}, {U.rogue, U.halfling, U.nomad}},
}
-- A mine's subtype is its resource. An abandoned mine has another one.
local function mines(_: E.MapPrepared, _: E.MapPreparedResult)
    local size = math.max(1, game.size * game.layers // 32)
    for _, mine in ipairs(game:objects(C.object.mine)) do
        local army = mine.guards
        if not army or mine.owner or #army.troops > 0 then continue end
        local choices = patrols[mine.subtype]
        if not choices or not Draw.succeeds("guarded_mines") then continue end
        local guards = choices[1 + G.roll(0, 1)]
        local ranks = if mine.subtype == R.gold then {2, 3, 1} else {2, 1, 3}
        local counts: {number} = {}
        local complete = true
        for i, unit in ipairs(guards) do
            local minimum = G.measure("power", size, {rank = ranks[i], low = 1, high = 2147483647 // 6})
            counts[i] = math.min(1000000, G.roll(minimum, 2 * minimum))
            if not game:creature(unit) then complete = false end
        end
        -- A patrol takes post only when this game has all its creatures.
        if complete then
            for i, unit in ipairs(guards) do army:add(unit, counts[i]) end
        end
    end
end

-- An upgraded creature breeds like its basic form.
local function growth(_: E.MapPrepared, _: E.MapPreparedResult)
    for id = 0, U.last do
        local unit = game:creature(id)
        if unit and unit.growth >= 3 then
            unit.growth = G.measure("growth", unit.growth, {rank = G.roll(0, 10000), low = 1, high = 1000})
        end
    end
    for faction = 0, 8 do
        for level = 1, 7 do
            local basic = game.rules:bred(faction, level - 1)
            local upgraded = game.rules:bred(faction, level + 6)
            if basic and upgraded then upgraded.growth = basic.growth end
        end
    end
end

local military = {S.archery, S.leadership, S.siegeBallistics, S.battleTactics, S.battlefieldBallistics, S.offense, S.defense, S.luck, S.firstAid}
local general = {S.pathfinding, S.logistics, S.scouting, S.diplomacy, S.navigation, S.eagleEye, S.estates, S.magicScholar, S.learning}
local magical = {S.wisdom, S.mysticism, S.schoolOfAirMagic, S.schoolOfWaterMagic, S.schoolOfFireMagic, S.schoolOfEarthMagic, S.intelligence, S.sorcery, S.magicResistance}
local pools = {military, general, magical}

local function draw(pool: {C.Skill}, faction: C.Faction): C.Skill
    local skill = pool[1 + G.roll(0, #pool - 1)]
    if faction == C.faction.necropolis and (skill == S.leadership or skill == S.diplomacy or skill == S.wisdom) then
        return S.necromancy
    end
    return skill
end

-- The skill that suits a creature specialist, by what the creature does best.
local function drill(id: C.Creature): C.Skill
    if id == U.ballista then return S.battlefieldBallistics end
    if id == U.firstAidTent then return S.firstAid end
    local unit = game:creature(id)
    if not unit or unit.attack == unit.defense and not unit.ranged then return S.battleTactics end
    return if unit.ranged then S.archery elseif unit.attack > unit.defense then S.offense else S.defense
end

local function study(id: C.Spell, faction: C.Faction): C.Skill
    local spell = game:spell(id)
    local schools = if spell then spell.schools else 0
    return if bit32.btest(schools, C.school.water) then S.schoolOfWaterMagic
        elseif bit32.btest(schools, C.school.fire) then S.schoolOfFireMagic
        elseif bit32.btest(schools, C.school.air) then S.schoolOfAirMagic
        elseif bit32.btest(schools, C.school.earth) then S.schoolOfEarthMagic else draw(magical, faction)
end

local function banned(id: C.Skill): boolean
    local skill = game:skill(id)
    return skill == nil or skill.banned
end

local function train(hero: W.Hero)
    local faction: C.Faction, kind, subject = Origins.home(hero), hero.specialty, hero.specialtySubject
    local pool = general
    local first: C.Skill
    if kind == C.specialty.secondarySkill and game:skill(subject) then
        first = subject
        for _, group in ipairs(pools) do
            if table.find(group, subject) then pool = group end
        end
        if subject == S.necromancy then pool = magical end
    elseif kind == C.specialty.creature or kind == C.specialty.creatureUniversal
        or kind == C.specialty.creatureUpgrade then
        pool = military
        first = drill(subject)
    elseif kind == C.specialty.spell then
        pool = magical
        first = study(subject, faction)
    else
        first = draw(general, faction)
    end
    if G.enabled("mixed_skills") then pool = pools[1 + G.roll(0, 2)] end
    local second = draw(pool, faction)

    -- A banned skill gives way to the other one. Twice the same is Advanced.
    if banned(first) then first = second end
    if banned(first) then return end
    if banned(second) then second = first end
    for id = 0, S.last do
        if hero:skill(id) > 0 then hero:setSkill(id, 0) end
    end
    local rank = if first == second then C.mastery.advanced else C.mastery.basic
    hero:setSkill(first, rank)
    hero:setSkill(second, rank)
    if (first == S.magicScholar or second == S.magicScholar) and not hero:wears(C.item.spellbook) then
        hero:equip(C.item.spellbook)
    end
end

local function training(_: E.MapRead, _: E.MapReadResult)
    if game.campaign then return end
    for _, hero in ipairs(game.heroes) do
        if not hero.authored and not hero.captive then train(hero) end
    end
end

return table.freeze({buildings = buildings, burdens = burdens, mines = mines, growth = growth, training = training})
