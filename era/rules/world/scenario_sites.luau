--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local U = C.creature
local Draw = require("./world_draws")

local cartographer, dwelling, chest = 13, 17, 101
local dwellingRules = {"neighboring_recruits", "upgraded_dwellings"}

local function scan(e: E.MapScan, r: E.MapScanResult)
    if G.feature() == "no_cartographers" then
        if e.stage ~= "replace" then return end
        r.kinds[0] = cartographer
    elseif G.feature() == "rich_chests" then
        if e.stage ~= "replace" then return end
        r.kinds[0] = chest
    else
        if e.stage ~= "settle" or not Draw.owns(dwellingRules) then return end
        r.kinds[0] = dwelling
    end
    r.count = 1
end

local function darkness(_e: E.MapSite, r: E.MapSiteResult)
    r.action = "darkness"
end

local function closeShop(e: E.AdventureEnter, r: E.AdventureEnterResult)
    if e.visit.object ~= cartographer then return end
    r.block = true
    r.text = T.no_cartographers.closed()
end

local function richChest(e: E.MapSite, r: E.MapSiteResult)
    if e.subtype ~= 0 then return end
    local rank = Draw.prizeRank(2)
    if rank == 0 then return end
    r.action = "chest"
    -- Each chest stores its purse in four bits, in multiples of 500 gold.
    r.gold = G.measure("reward", 0, {rank = rank, low = 500, high = 7500}) // 500 * 500
end

local function promotions(_e: E.FactionSetup, r: E.FactionSetupResult)
    r.options.dwellings = true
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

local function offers(r: E.MapSiteResult, unit: number): boolean
    for i = 0, #r.recruits - 1 do
        if r.recruits[i].unit == unit then return true end
    end
    return false
end

local function invite(r: E.MapSiteResult, unit: number)
    if offers(r, unit) then return end
    local count = G.measure("growth", 0, {
        of = "neighboring_recruits", creature = unit, quantity = 1, high = 32767,
    })
    if count == 0 then return end

    local defenders, slot = 0, 0
    if table.find(guarded, unit) then
        defenders = G.measure("power", count, {
            of = "neighboring_recruits", creature = unit, quantity = count, high = 32767,
        })
        if defenders > 0 then
            while slot < #r.guards and r.guards[slot].unit >= 0 do slot += 1 end
            if slot == #r.guards then return end
        end
    end
    for i = 1, #r.recruits - 1 do
        local stock = r.recruits[i]
        if stock.unit >= 0 then continue end
        r.action = "dwelling"
        stock.unit = unit
        stock.count = count
        if defenders > 0 then
            r.guards[slot].unit = unit
            r.guards[slot].count = defenders
        end
        return
    end
end

local function residents(e: E.MapSite, r: E.MapSiteResult)
    if not Draw.owns(dwellingRules) then return end
    local current = r.recruits[0].unit
    if G.enabled("upgraded_dwellings") and e.upgrade >= 0 and not offers(r, e.upgrade)
        and e.level == e.upgradeLevel and e.upgradeFight < G.measure("limit", 0, {of = "upgraded_dwellings"})
        and Draw.succeeds("upgraded_dwellings") then
        r.action = "dwelling"
        r.recruits[0].unit = e.upgrade
        if e.level >= 4 then
            for i = 0, #r.guards - 1 do
                local guard = r.guards[i]
                if guard.unit == current and guard.count > 0 then guard.unit = e.upgrade end
            end
        end
    end

    local host = r.recruits[0].unit
    if not G.enabled("neighboring_recruits") or host < 0 then return end
    for _, family in ipairs(families) do
        if not table.find(family, host) then continue end
        for _, unit in ipairs(family) do
            if e.expanded or unit < U.supremeArchangel then invite(r, unit) end
        end
        return
    end
end

return table.freeze({
    scan = scan, darkness = darkness, closeShop = closeShop, richChest = richChest,
    promotions = promotions, residents = residents,
})
