--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")

-- Preserve the usual 1200, 800 and 600 sided dice. A custom rate can
-- require a separate roll to keep all twelve finds equally likely.
local function draw(chance: number): number
    if chance == 0 then return 0 end
    if chance >= 4 and 120000 % chance == 0 then
        return G.roll(1, 120000 // chance)
    end
    if G.roll(1, 10000) > chance then return 0 end
    return G.roll(1, 12)
end

local function find(e: E.ScoutLand, r: E.ScoutLandResult)
    if e.water or not e.open or e.rank <= 0 then return end
    local n = draw(G.measure("chance", 0, {rank = math.min(e.rank, 3)}))
    if n == 0 or n > 12 or (not e.human and n > 10) then return end
    local text = T.trail_finds
    local hero = {hero = e.hero}
    if n == 1 then
        r.find = "mana"
        r.amount = 20
        r.notice = text.magicSpring(hero)
    elseif n == 2 then
        r.find = "resource"
        r.kind = C.resource.gold
        r.amount = G.roll(1, 25) * 100
        r.notice = text.buriedPurse(hero)
    elseif n == 3 or n == 4 then
        r.find = "resource"
        r.kind = G.roll(0, 5)
        local amount = G.roll(1, 3) + (if n == 4 then 3 else 0)
        r.amount = if r.kind == C.resource.ore or r.kind == C.resource.wood then 2 * amount else amount
        r.notice = text.abandonedCart(hero)
    elseif n == 5 then
        r.find = "recruits"
    elseif n == 6 then
        r.find = "morale"
        r.amount = 1
        r.notice = text.goodNews(hero)
    elseif n == 7 then
        r.find = "luck"
        r.amount = 1
        r.notice = text.clover(hero)
    elseif n == 8 then
        r.find = "experience"
        r.amount = (e.level + G.roll(0, 20)) * 50
        r.notice = text.fieldManual(hero)
    elseif n == 9 then
        r.find = "movement"
        r.amount = 400
        r.notice = text.shortcut(hero)
    elseif n == 10 then
        r.find = "sight"
        r.amount = 16 + 3 * e.rank
        r.notice = text.lookout(hero)
    elseif n == 11 then
        r.find = "patrol"
    else
        r.find = "camp"
    end
end

local function excluded(id: number): boolean
    local unit = C.creature
    return (unit.notUsed1 <= id and id <= unit.notUsed4 and id % 2 == 0)
        or (unit.catapult <= id and id <= unit.arrowTowers)
        or (unit.emissaryOfWar <= id and id <= unit.emissaryOfLore)
        or (unit.paladinA <= id and id <= unit.astralSpiritD)
end

local function stray(e: E.Stray, r: E.StrayResult)
    local tier = if e.week < 2 then 2 elseif e.week < 3 then 5 else 6
    local units = e.units
    local dragon = units.fight[C.creature.bloodDragon]
    local ceiling = if dragon > 0 then dragon else 12000
    local candidates: {number} = {}
    for id = 0, #units.fight - 1 do
        if excluded(id) then continue end
        if units.high[id] > 0 and units.tier[id] >= 0 and units.tier[id] <= tier
            and units.fight[id] > 0 and units.fight[id] < ceiling then
            table.insert(candidates, id)
        end
    end
    if #candidates == 0 then return end
    local unit = candidates[1 + G.roll(0, #candidates - 1)]
    if not units.available[unit] then return end
    r.unit = unit
    r.count = if e.find == "recruits" then units.growth[unit]
        elseif e.find == "patrol" then units.low[unit] else units.high[unit]
end

local function meeting(e: E.ScoutBand, r: E.ScoutBandResult)
    if e.count <= 0 then return end
    local text = T.trail_finds
    local troops = if e.count == 1 then e.singular else e.plural
    if e.find == "recruits" then
        r.notice = text.recruits({count = e.count, hero = e.hero, troops = troops})
    elseif e.find == "patrol" then
        r.notice = text.patrol({count = e.count, troops = troops})
    else
        r.notice = text.camp({count = e.count, troops = troops})
    end
end

return table.freeze({ find = find, stray = stray, meeting = meeting })
