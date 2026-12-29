--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local U = C.creature
local Draw = require("./world_draws")
local Restrictions = require("./scenario_restrictions")

local function heroes(e: E.GenerationHeroes, r: E.GenerationHeroesResult)
    for id = 0, #r.allowed - 1 do
        if e.original then
            r.allowed[id] = e.classic[id] and (e.campaign or not e.special[id])
        else
            r.allowed[id] = e.campaign or (e.expansion[id] and not e.special[id])
        end
    end
end

local function seat(e: E.GenerationSeat, r: E.GenerationSeatResult)
    r.legal = bit32.band(e.legal, if e.original then 0xff else 0x1ff)
    r.town = e.town
    r.hero = -1
    r.bonus = e.bonus
    if not e.saved then return end
    if r.town < 0 and e.savedTown >= 0 and e.savedTown < 9 and bit32.btest(r.legal, bit32.lshift(1, e.savedTown)) then
        r.town = e.savedTown
    end
    if r.bonus == 3 and e.savedBonus >= 0 and e.savedBonus <= 3 then r.bonus = e.savedBonus end
    if r.town >= 0 and e.savedHero >= 0 and e.savedHero < 156 then r.hero = e.savedHero end
end

local function selection(e: E.GenerationSelection, r: E.GenerationSelectionResult)
    local seats = table.create(9, 0)
    for pos = 0, #e.towns - 1 do
        local town = e.towns[pos]
        if town >= 0 then seats[town + 1] = bit32.bor(seats[town + 1], bit32.lshift(1, pos)) end
        r.chosen[pos] = -1
    end
    for id = 0, #r.players - 1 do
        local class = e.classes[id]
        local mask = if class >= 0 then seats[class // 2 + 1] else 0
        if e.generated and not (e.roster[id] and e.preview[id]) then mask = 0 end
        r.players[id] = bit32.band(mask, e.players[id])
    end

    -- Resolve every live choice before considering anyone's remembered hero.
    local used: {[number]: boolean} = {}
    for pass = 1, 2 do
        local choices = if pass == 1 then e.chosen else e.remembered
        for pos = 0, #choices - 1 do
            local id = choices[pos]
            if r.chosen[pos] < 0 and id >= 0 and not used[id] and bit32.btest(r.players[id], bit32.lshift(1, pos)) then
                r.chosen[pos] = id
                used[id] = true
            end
        end
    end
end

local summonBoat, scuttleBoat, fly, waterWalk, dimensionDoor, townPortal = 0, 1, 6, 7, 8, 9
local function spells(e: E.GenerationSpells, r: E.GenerationSpellsResult)
    for id = 0, #e.levels - 1 do
        local level = e.levels[id]
        -- Travel gets its own scroll draw. Level seven excludes water
        -- travel from landlocked maps, including school-based boxes.
        if not e.water and (id == summonBoat or id == scuttleBoat or id == waterWalk) then
            level = 7
        elseif id == fly or id == waterWalk or id == dimensionDoor or id == townPortal then
            level = 6
        end
        local available = not e.disabled[id] and not Restrictions.bannedScroll(id) and level >= 1
        r.levels[id] = level
        r.scrolls[id] = available and e.hasSchool[id] and level <= 6
        r.boxes[id] = available and level <= 5
    end
end

local function residents(e: E.GenerationDwelling, r: E.GenerationDwellingResult)
    for i = 0, #r.creatures - 1 do
        r.creatures[i] = if i == 0 or e.kind == 20 then e.creatures[i] else -1
    end
    local frames = if e.frames > 0 and e.frames <= e.limit then e.frames else e.standard
    r.frame = if e.frame >= 0 and e.frame < frames then e.frame elseif e.variant < frames then e.variant else -1
    r.imageFrame = if e.imageFrame >= 0 and e.imageFrame <= 65535 then e.imageFrame else 0
end

local defaultFeatures = {
    "world_generation", "stack_experience", "battle_training", "army_training",
    "basic_ranks", "elite_training", "banner_orders",
}
local function defaults(e: E.CreatureDefaults, r: E.CreatureDefaultsResult)
    if not Draw.owns(defaultFeatures) then return end
    if G.enabled("world_generation") then
        r.tiers[U.iceElemental] = 2
        r.tiers[U.magmaElemental] = 4
        r.tiers[U.energyElemental] = 3
    end
    if e.generating then return end
    -- Rank training grants a Centaur the use of its bow later.
    r.shots[U.centaur] = if e.ranks then 0 else 12
    if e.ranks then r.shooters[U.centaur] = true end
    r.shots[U.centaurCaptain] = 12
end

return table.freeze({
    heroes = heroes, seat = seat, selection = selection, spells = spells, residents = residents, defaults = defaults,
})
