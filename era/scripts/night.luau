--!strict
--@library
-- Map order and prices for ERA Scripts 795.
local api = require("./api")
local say = require("./text_es795").say

-- Start at @, then the four cardinal neighbors, then the diagonals.
-- The last sixteen cells are visited in groups of four in the outer ring.
-- 22 18 10 14 23
-- 17  6  2  7 19
-- 13  5  @  3 11
-- 21  9  4  8 15
-- 25 16 12 20 24
local dx = {0,0,1,0,-1,-1,1,1,-1,0,2,0,-2,1,2,-1,-2,-1,2,1,-2,-2,2,2,-2}
local dy = {0,-1,0,1,0,-1,-1,1,1,-2,0,2,0,-2,1,2,-1,-2,-1,2,1,-2,-2,2,2}
local function placement(e: api.MapScan, r: api.MapScanResult)
    if e.stage == "scatter" then r.scatter = math.min(1000000, e.squares // 36) end
end

-- Every living seat makes one attempt, even if it has no heroes. The
-- second step takes the current roster, which may change during a fight.
local function patrol(e: api.Turn, r: api.TurnResult)
    if e.phase ~= "ready" or e.day <= 1 or e.player < 0 or not e.players[e.player].alive then return end
    if e.subject == "summary" then
        if e.step == 0 then r.scatter, r.step = true, 1
        elseif e.step == 1 and e.reply == 1 then r.walk = "roster" end
        return
    end
    if e.subject ~= "hero" or e.step ~= 0 then return end
    local scope, glass = false, false
    for i = 0, 18 do
        local id = e.hero.inventory.body[i]
        if id == 52 then scope = true end
        if id == 53 then glass = true end
    end
    local bonus = (if scope then 1 else 0) + (if glass then 1 else 0)
    local reach = 5 + 4*(math.clamp(e.hero.skills[3], 0, 3) + bonus)
    r.search.count = reach
    for i = 0, reach-1 do r.search.dx[i], r.search.dy[i] = dx[i+1], dy[i+1] end
end

local function scale(res: number): number
    return if res == 6 then 200 elseif res == 0 or res == 2 then 2 else 1
end

-- FU7916, lines 299 to 372. A merchant needs an artifact first, so the game
-- draws one and asks again.
local function seed(e: api.MapSite, r: api.MapSiteResult)
    if e.stage ~= "scatter" then return end
    local s = r.site
    local draw = api.draw
    local kind = if e.artifact < 0 then draw(1, 9) else 2
    if kind == 2 and e.artifact < 0 then
        r.action, r.quality = "artifact", "common"
        return
    end
    r.action = "encounter"
    s.unit, s.other = -1, -1
    if e.artifact >= 0 then
        s.kind = "merchant"
        s.subtype, s.resource = e.artifact, draw(0, 6)
        s.quantity = e.rarity * 1000
        if s.resource ~= 6 then s.quantity = s.quantity * scale(s.resource) // 500 end
        return
    end
    if kind == 1 then
        s.kind = "stash"
        s.resource = draw(0, 6)
        s.quantity = draw(5, 13)
        s.unit = draw(0, 7) * 14 + s.quantity - 5
        s.subtype = draw(15, 25)
        s.quantity *= scale(s.resource)
    elseif kind == 3 then
        s.kind = "instructor"
        s.subtype, s.variant, s.quantity = draw(0, 3), draw(0, 4), draw(0, 1)
    elseif kind == 4 then
        s.kind = "mentor"
        s.subtype, s.variant, s.resource = draw(0, 3), draw(1, 3), draw(0, 6)
        s.quantity = s.variant * 5 * scale(s.resource)
    elseif kind == 5 then
        s.kind = "ghost"
        s.quantity = draw(1, 5)
    elseif kind == 6 then
        s.kind = "necromancer"
        s.subtype, s.quantity, s.variant = draw(0, 3), draw(1, 3), draw(0, 2)
    elseif kind == 7 then
        s.kind = "hoarder"
        s.quantity = draw(75, 125)
    elseif kind == 8 then
        s.kind = "conflict"
        local town = draw(0, 8)
        local enemy = (town + 3 + draw(0, 3)) % 9
        local tier, elite = draw(0, 6), draw(0, 1)
        local level = math.min(6, tier + 1 + draw(0, 2))
        local veteran = draw(0, 1)
        s.unit = e.troops[town*14 + tier + elite*7]
        s.other = e.troops[enemy*14 + level + veteran*7]
        if s.unit < 0 or s.other < 0 then r.action = "none" end
        s.quantity = draw(4, 12)
    else
        s.kind = "assassins"
        s.subtype = e.day + draw(10, 30)
        s.quantity = draw(50, 100) * s.subtype // 500 * 500
        s.resource = 6
    end
end

-- Lines 50 to 62.
local function description(e: api.Description, r: api.DescriptionResult)
    local range = 0
    if e.kind == "skill" and e.id == 3 then range = e.rank * 4 end
    if e.kind == "artifact" and (e.id == 52 or e.id == 53) then range = 4 end
    if range > 0 then r.text ..= say("es.795.desc", {range = range}) end
end

return table.freeze({placement=placement, seed=seed, patrol=patrol, description=description})
