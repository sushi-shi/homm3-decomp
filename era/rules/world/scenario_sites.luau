--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local U = C.creature
local Draw = require("./world_draws")
local Policy = require("./roster_policy")
local Settlements = require("./settlements")

local cartographer = C.object.cartographer
local game = W.game

-- Where the entrance and the walls fit, a Cover of Darkness takes the place
-- of the shop. The others are closed.
local function darkness(_: E.MapPrepared, _r: E.MapPreparedResult)
    for _, shop in ipairs(game:objects(cartographer)) do shop:replace(C.object.coverOfDarkness, 0) end
end

local function closeShop(e: E.Visiting, r: E.VisitingResult)
    local shop = e.object
    if not shop or shop.site ~= cartographer then return end
    r.handled = true
    if e.human then W.ui:message(T.no_cartographers.closed()) end
end

-- Ordinary chests hold up to 2,000 gold when the map begins.
local function richChests(_: E.MapPrepared, _r: E.MapPreparedResult)
    for _, chest in ipairs(game:objects(C.object.treasureChest)) do
        if chest.subtype ~= C.chest.ordinary or (chest.artifact or -1) >= 0
            or chest.amount > 2000 then continue end
        local rank: C.Row = Draw.prizeRank(2)
        if rank > 0 then
            -- Each chest stores its purse in multiples of 500 gold.
            chest.amount = G.measure("reward", 0, {rank = rank, low = 500, high = 7500}) // 500 * 500
        end
    end
end

-- A guest's stock and guards use its own creature type, independent of
-- the original dwelling's stock or faction.
local families = {
    {U.halfling, U.peasant}, {U.boar, U.nomad, U.rogue}, {U.mummy, U.werewolf},
    {U.sharpshooter, U.arcticSharpshooter, U.lavaSharpshooter},
    {U.enchanter, U.sorceress, U.warZealot},
    {U.hellSteed, U.nightmare}, {U.gorynych, U.troll},
}
local guarded = {
    U.arcticSharpshooter, U.lavaSharpshooter, U.enchanter, U.sorceress,
    U.warZealot, U.hellSteed, U.nightmare, U.troll,
}

local function lives(home: W.Object, unit: C.Creature): boolean
    for slot = 0, 3 do
        if home:unit(slot) == unit then return true end
    end
    return false
end

-- A relative moves into a free place. The dangerous ones bring guards, who
-- need a free place among the defenders.
local function invite(home: W.Object, unit: C.Creature)
    if lives(home, unit) or not game:creature(unit) then return end
    local count = G.measure("growth", 0, {
        of = "neighboring_recruits", creature = unit, quantity = 1, high = 32767,
    })
    local empty: C.Row = 0
    for slot = 3, 1, -1 do
        if home:unit(slot) == U.none then empty = slot end
    end
    if count == 0 or empty == 0 then return end

    local army, defenders, place: C.Row = home.guards, 0, 0
    if army and table.find(guarded, unit) then
        defenders = G.measure("power", count, {
            of = "neighboring_recruits", creature = unit, quantity = count, high = 32767,
        })
        if defenders > 0 then
            local taken: {[number]: boolean} = {}
            for _, troop in ipairs(army.troops) do taken[troop.slot] = true end
            place = 1
            while taken[place] do place += 1 end
            if place > 7 then return end
        end
    end
    home:populate(empty, unit, count)
    if army and place > 0 then army:set(place, unit, defenders) end
end

local function improve(home: W.Object, host: W.Creature): C.Creature
    local better = if Policy.neutralTown() then host.nativeUpgrade else host.upgrade
    if not better or host.goal or lives(home, better.id) or host.tier ~= better.tier
        or better.fightValue >= G.measure("limit", 0, {of = "upgraded_dwellings"})
        or not Draw.succeeds("upgraded_dwellings") then return host.id end
    home:populate(0, better.id, home:recruits(0) or 0)
    local army = home.guards
    if army and host.tier >= 5 then
        for _, troop in ipairs(army.troops) do
            if troop.creature == host.id then troop:become(better.id) end
        end
    end
    return better.id
end

-- Dwellings without an owner get other residents. One that has just become
-- part of the neutral town keeps those of its new kind.
local function residents(_: E.MapPrepared, _r: E.MapPreparedResult)
    for _, home in ipairs(game:objects(C.object.creatureGenerator1)) do
        if Settlements.convert(home) or home.owner then continue end
        local first = game:creature(home:unit(0) or U.none)
        if not first then continue end
        local host = first.id
        if G.enabled("upgraded_dwellings") then host = improve(home, first) end
        if not G.enabled("neighboring_recruits") then continue end
        for _, family in ipairs(families) do
            if not table.find(family, host) then continue end
            for _, unit in ipairs(family) do invite(home, unit) end
            break
        end
    end
end

return table.freeze({
    darkness = darkness, closeShop = closeShop, richChests = richChests, residents = residents,
})
