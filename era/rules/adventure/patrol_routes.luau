--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Goods = require("./mission_goods")

local function scatter(e: E.MapScan, r: E.MapScanResult)
    if e.stage == "scatter" then r.scatter = math.min(1000000, e.squares // 36) end
end

local function bundle(resource: number): number
    return if resource == C.resource.gold then 200 else Goods.dailyProduction(resource)
end

type Encounter = "stash" | "merchant" | "instructor" | "mentor" | "ghost"
    | "necromancer" | "hoarder" | "conflict" | "assassins"
local encounters: {Encounter} = {
    "stash", "merchant", "instructor", "mentor", "ghost", "necromancer", "hoarder", "conflict", "assassins",
}

-- Roll the terms once, when placing the site. Merchants request a real
-- artifact from the map's pool and complete their quote on the second pass.
local function seed(e: E.MapSite, r: E.MapSiteResult)
    if e.stage ~= "scatter" then return end
    local kind: Encounter = if e.artifact < 0 then encounters[G.roll(0, #encounters - 1) + 1] else "merchant"
    if kind == "merchant" and e.artifact < 0 then
        r.action = "artifact"
        r.quality = "common"
        return
    end

    r.action = "encounter"
    local site = r.site
    site.kind = kind
    site.unit = -1
    site.other = -1
    if kind == "stash" then
        site.resource = G.roll(0, 6)
        local size = G.roll(5, 13)
        site.unit = G.roll(0, 7) * 14 + size - 5
        site.subtype = G.roll(15, 25)
        site.quantity = size * bundle(site.resource)
    elseif kind == "merchant" then
        site.subtype = e.artifact
        site.resource = G.roll(0, 6)
        local rate = if site.resource == C.resource.gold then 1000 else 2 * bundle(site.resource)
        site.quantity = e.rarity * rate
    elseif kind == "instructor" then
        site.subtype = G.roll(0, 3)
        site.variant = G.roll(0, 4)
        site.quantity = G.roll(0, 1)
    elseif kind == "mentor" then
        site.subtype = G.roll(0, 3)
        site.variant = G.roll(1, 3)
        site.resource = G.roll(0, 6)
        site.quantity = site.variant * 5 * bundle(site.resource)
    elseif kind == "ghost" then
        site.quantity = G.roll(1, 5)
    elseif kind == "necromancer" then
        site.subtype = G.roll(0, 3)
        site.quantity = G.roll(1, 3)
        site.variant = G.roll(0, 2)
    elseif kind == "hoarder" then
        site.quantity = G.roll(75, 125)
    elseif kind == "conflict" then
        local faction = G.roll(0, 8)
        local enemy = (faction + 3 + G.roll(0, 3)) % 9
        local tier = G.roll(0, 6)
        site.unit = e.troops[faction * 14 + tier + 7 * G.roll(0, 1)]
        local rank = math.min(6, tier + 1 + G.roll(0, 2))
        site.other = e.troops[enemy * 14 + rank + 7 * G.roll(0, 1)]
        if site.unit < 0 or site.other < 0 then
            r.action = "none"
            return
        end
        site.quantity = G.roll(4, 12)
    elseif kind == "assassins" then
        site.subtype = math.clamp(e.day, 1, 999970) + G.roll(10, 30)
        site.quantity = G.roll(50, 100) * site.subtype // 500 * 500
        site.resource = C.resource.gold
    end
end

-- Each Scouting rank or instrument extends the search by four squares.
-- 22 18 10 14 23
-- 17  6  2  7 19
-- 13  5  @  3 11
-- 21  9  4  8 15
-- 25 16 12 20 24
local path = {
    {0, 0}, {0, -1}, {1, 0}, {0, 1}, {-1, 0},
    {-1, -1}, {1, -1}, {1, 1}, {-1, 1},
    {0, -2}, {2, 0}, {0, 2}, {-2, 0},
    {1, -2}, {2, 1}, {-1, 2}, {-2, -1},
    {-1, -2}, {2, -1}, {1, 2}, {-2, 1},
    {-2, -2}, {2, -2}, {2, 2}, {-2, 2},
}

local function range(rank: number): number
    return G.measure("limit", 5, {rank = rank, low = 1, high = #path})
end

local function search(e: E.Turn, r: E.TurnResult)
    if e.phase ~= "ready" or e.day <= 1 or e.player < 0 or not e.players[e.player].alive then return end
    if e.subject == "summary" then
        if e.step == 0 then
            r.scatter = true
            r.step = 1
        elseif e.step == 1 and e.reply == 1 then
            r.walk = "roster"
        end
        return
    end
    if e.subject ~= "hero" or e.step ~= 0 then return end

    local scope, glass = false, false
    local body = e.hero.inventory.body
    for i = 0, #body - 1 do
        if body[i] == C.item.speculum then scope = true end
        if body[i] == C.item.spyglass then glass = true end
    end
    local rank = math.clamp(e.hero.skills[C.skill.scouting], 0, 3)
    if scope then rank += 1 end
    if glass then rank += 1 end
    r.search.count = range(rank)
    for i = 0, r.search.count - 1 do
        r.search.dx[i] = path[i + 1][1]
        r.search.dy[i] = path[i + 1][2]
    end
end

local function describe(e: E.Description, r: E.DescriptionResult)
    if e.kind ~= "artifact" or (e.id ~= C.item.speculum and e.id ~= C.item.spyglass) then return end
    local extra = range(1) - range(0)
    if extra > 0 then
        r.text = T.night_patrols.searchRange({description = r.text, squares = extra})
    end
end

return table.freeze({scatter = scatter, seed = seed, search = search, describe = describe})
