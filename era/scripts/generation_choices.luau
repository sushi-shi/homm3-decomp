--!strict
--@library
local api = require("./api")

-- A generated preview may have an empty hero mask. Resolve the roster
-- independently, before the picker applies the map's own restrictions.
local function heroes(e: api.GenerationHeroes, r: api.GenerationHeroesResult)
    for id = 0, 155 do
        if e.original then
            r.allowed[id] = e.classic[id] and (e.campaign or not e.special[id])
        else
            r.allowed[id] = e.campaign or (e.expansion[id] and not e.special[id])
        end
    end
end

local function seat(e: api.GenerationSeat, r: api.GenerationSeatResult)
    r.legal = bit32.band(e.legal, if e.original then 0xff else 0x1ff)
    r.town, r.bonus, r.hero = e.town, e.bonus, -1
    if not e.saved then return end
    if e.town == -1 and e.savedTown >= 0 and e.savedTown < 9
        and bit32.band(r.legal, 2^e.savedTown) ~= 0 then
        r.town = e.savedTown
    end
    if e.bonus == 3 and e.savedBonus >= 0 and e.savedBonus <= 3 then
        r.bonus = e.savedBonus
    end
    if r.town ~= -1 and e.savedHero >= 0 and e.savedHero < 156 then
        r.hero = e.savedHero
    end
end

-- Classes 0/1 belong to Castle, 2/3 to Rampart, and so on. Keep all
-- 156 candidates. The game presents at most 20 on a single page.
local function selection(e: api.GenerationSelection, r: api.GenerationSelectionResult)
    local towns: {[number]: number} = {}
    for pos = 0, 7 do
        local town = e.towns[pos]
        if town >= 0 then towns[town] = (towns[town] or 0) + 2^pos end
        r.chosen[pos] = -1
    end
    for id = 0, 155 do
        local players = towns[math.floor(e.classes[id] / 2)] or 0
        if e.generated and not (e.roster[id] and e.preview[id]) then players = 0 end
        r.players[id] = bit32.band(players, e.players[id])
    end

    -- A live choice takes priority over a remembered hero, regardless
    -- of seat. Within each pass the first eligible seat keeps a tie.
    local reserved: {[number]: boolean} = {}
    for pass = 1, 2 do
        local source = if pass == 1 then e.chosen else e.remembered
        for pos = 0, 7 do
            local id = source[pos]
            if id < 0 or reserved[id] or r.chosen[pos] >= 0 then continue end
            if bit32.band(r.players[id], 2^pos) ~= 0 then
                r.chosen[pos] = id
                reserved[id] = true
            end
        end
    end
end

return {heroes=heroes, seat=seat, selection=selection}
