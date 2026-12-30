--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local N = require("../api/numbers")
local State = require("../api/state")
local W = require("../api/world")
local Abyss = require("../scenario/abyss")

local sorcery, text = C.skill.sorcery, T.treasure_sense
local picture, gold = C.picture, C.resource.gold

local function extra(resource: C.Resource, level: number, mastery: C.Mastery): number
    if mastery < C.mastery.advanced then return 0 end
    return G.measure("reward", 0, {
        rank = mastery, level = level, resource = resource, quantity = 1, high = 32767,
    })
end

-- A player can turn the line about the find off.
local muted = State.player("messages.sorcery")

-- Sorcery finds more in chests and piles.
local function enrich(e: E.Taking, _: E.TakingResult)
    local hero, place = e.hero, e.object
    local owner = if hero then hero.owner else nil
    if not hero or not place or not owner then return end
    local rank: C.Mastery = hero:skill(sorcery)
    if rank < C.mastery.advanced then return end
    if place.site == C.object.treasureChest and place.variant == C.chest.ordinary and place.artifact < 0 then
        place.amount = math.min(7500, place.amount + 500 * (rank - 1))
    elseif place.site == C.object.resource then
        local id = place.resource
        local more = extra(id, hero.level, rank) * (if id == gold then 100 else 1)
        if more <= 0 then return end
        place.amount += more
        if e.human and not muted:on(owner) then
            W.ui:message(text.bonus({amount = more, resource = W.game:resourceName(id) or ""}),
                {id, place.amount})
        end
    end
end

local site = C.object
-- The game tells about these itself once the player knows them.
local known = {
    site.shrine1, site.shrine2, site.shrine3, site.witchHut, site.treeOfKnowledge, site.university,
    site.creatureBank, site.sepulcher, site.dragonCity, site.derelictShip, site.shipwreck,
}
-- These a hero can visit from afar.
local afar = {
    site.trainingGrounds, site.powerSchool, site.gardenOfRevelation,
    site.mysticalGarden, site.waterWheel, site.windmill, site.warehouse,
}
local prizes = {
    site.resource, site.campfire, site.artifact, site.spellScroll, site.scholar, site.pyramid, site.shipwreckSurvivor,
    site.flotsam, site.seaChest, site.wagon, site.deadGuy, site.leanTo, site.warriorTomb,
}

-- Better scouts look farther, but never to the other level of the map.
local function reaches(hero: W.Hero, owner: W.Player, place: W.Object): boolean
    local home, rank: C.Mastery = hero.square, hero:skill(sorcery)
    if not home or rank == 0 or place.kind ~= place.site or place.z ~= home.z or not owner:sees(place.square) then return false end
    local reach = G.measure("limit", 0, {rank = rank, level = hero.level, high = 1000})
    return (home.x - place.x) ^ 2 + (home.y - place.y) ^ 2 < reach * reach
end

-- What a visit would bring now: a kind of picture and its number. Nothing for
-- a site that has no more to give to this hero.
local function gain(hero: W.Hero, place: W.Object): (C.Picture, C.Amount)
    local kind = place.site
    if kind == site.trainingGrounds then return picture.experience, place:experience(hero) end
    if kind == site.powerSchool then return picture.primarySkillPower, if place:visitedBy(hero) then 0 else 1 end
    if kind == site.gardenOfRevelation then return picture.primarySkillKnowledge, if place:visitedBy(hero) then 0 else 1 end
    return place.resource, place.amount
end

-- They teach a primary skill, and no player owns them.
local function school(kind: C.Object): boolean
    return kind == site.trainingGrounds or kind == site.powerSchool or kind == site.gardenOfRevelation
end

-- Sites with a flag are worth a visit for the flag alone.
local function claimable(owner: W.Player, place: W.Object): boolean
    local kind = place.site
    return G.enabled("harvest_sites") and place.owner ~= owner and not school(kind)
end

local function call(hero: W.Hero, owner: W.Player, place: W.Object)
    hero:meet(place)
    if G.enabled("harvest_sites") and place.owner == owner then owner:reveal(place.square, 3) end
end

local function visit(hero: W.Hero, owner: W.Player, place: W.Object): boolean
    local kind, amount: C.Amount = gain(hero, place)
    if amount <= 0 and place.site == site.mysticalGarden then place:markKnown(owner) end
    if amount <= 0 and not claimable(owner, place) then return false end
    local name = if place.site == site.warehouse then Abyss.title(place) else place.name
    local pictures = if amount > 0 then {kind, amount} else {}
    if hero:skill(sorcery) < C.mastery.expert then W.ui:popup(name, pictures)
    elseif W.ui:ask(text.visit({site = name}), pictures) then
        call(hero, owner, place)
        W.ui:refresh()
    end
    return true
end

local function lesson(hero: W.Hero, place: W.Object, pictures: {number}): string?
    local skill, spell = place.lesson, if place.spell >= 0 then W.game:spell(place.spell) else nil
    if place.talent >= 0 then
        table.insert(pictures, N.statPicture(place.talent))
        table.insert(pictures, 1)
    elseif skill >= 0 then
        table.insert(pictures, picture.secondarySkill)
        table.insert(pictures, N.skillPicture(skill, 1 + math.min(2, hero:skill(skill))))
    elseif spell then
        table.insert(pictures, picture.spell)
        table.insert(pictures, spell.id)
        local learned = place.site == site.pyramid and hero:knows(spell.id)
        return if learned then text.knownSpell({spell = spell.name}) else spell.name
    end
    return nil
end

local function prize(hero: W.Hero, place: W.Object): (string, {number})
    local message, pictures = place.name, {} :: {number}
    local line = lesson(hero, place, pictures)
    local artifact = if place.artifact >= 0 then W.game:artifact(place.artifact) else nil
    if artifact then
        table.insert(pictures, picture.artifact)
        table.insert(pictures, artifact.id)
        line = if place.site == site.artifact then artifact.description else nil
    end
    for id = 0, C.resource.mithril do
        local amount = place:holds(id)
        if amount <= 0 then continue end
        table.insert(pictures, id)
        table.insert(pictures, amount)
        local bonus = if place.site == site.resource then extra(id, hero.level, hero:skill(sorcery)) else 0
        if bonus > 0 then line = text.extra({amount = bonus * (if id == gold then 100 else 1)}) end
    end
    if #pictures == 0 then return text.emptySite({site = message}), pictures end
    if line and line ~= "" then message ..= "\n" .. line end
    local guards = place.guards
    if guards then
        message ..= "\n\n" .. (W.game:phrase(C.phrase.armyHelpPrefix, {}) or "")
        for _, troop in ipairs(guards.troops) do
            message ..= "\n" .. text.guard({
                count = troop.count, troops = G.name(if troop.count == 1 then "unit" else "units", troop.creature),
            })
        end
    end
    return message, pictures
end

local function inspect(e: E.Clicked, r: E.ClickedResult)
    local hero, owner, place = e.hero, e.player, e.object
    if not hero or not owner or hero.owner ~= owner or not place or place.square == hero.square
        or not reaches(hero, owner, place) then return end
    local kind = place.site
    if table.find(known, kind) then place:markKnown(owner)
    elseif table.find(afar, kind) then r.handled = visit(hero, owner, place)
    elseif kind == site.sign or kind == site.oceanBottle then
        r.handled = true
        W.ui:popup(place.inscription, {})
    elseif kind == site.treasureChest and place.variant == C.chest.ordinary then
        local artifact: C.Item, amount: C.Amount = place.artifact, place.amount
        local pictures = if artifact >= 0 then {picture.artifact, artifact}
            else {gold, amount, picture.experience, amount - 500}
        if artifact < 0 and amount <= 500 then return end
        r.handled = true
        W.ui:popup(place.name, pictures)
    elseif table.find(prizes, kind) and (kind ~= site.pyramid or place.variant == C.landmark.pyramid) then
        r.handled = true
        W.ui:popup(prize(hero, place))
    end
end

-- The heroes of the computer look around when its turn begins and once more
-- when it ends.
local function scout(e: E.TurnStarted | E.TurnEnded)
    local owner = e.player
    if not owner or owner.human then return end
    local scouts: {W.Hero} = {}
    for _, hero in ipairs(owner.heroes) do
        if hero:skill(sorcery) > 0 then table.insert(scouts, hero) end
    end
    if #scouts == 0 then return end
    for _, kind in ipairs(known) do
        for _, place in ipairs(W.game:objects(kind)) do
            for _, hero in ipairs(scouts) do
                if reaches(hero, owner, place) then place:markKnown(owner) end
            end
        end
    end
    for _, kind in ipairs(afar) do
        for _, place in ipairs(W.game:objects(kind)) do
            for _, hero in ipairs(scouts) do
                if hero.owner ~= owner or hero:skill(sorcery) < C.mastery.expert
                    or not reaches(hero, owner, place) then continue end
                local _, amount = gain(hero, place)
                if amount > 0 or claimable(owner, place) then call(hero, owner, place) end
            end
        end
    end
end
local function dawn(e: E.TurnStarted, _: E.TurnStartedResult) scout(e) end
local function dusk(e: E.TurnEnded, _: E.TurnEndedResult) scout(e) end

return table.freeze({inspect = inspect, enrich = enrich, dawn = dawn, dusk = dusk})
