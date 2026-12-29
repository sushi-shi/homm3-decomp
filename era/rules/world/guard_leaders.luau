--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local U = C.creature
local Guard = require("./guard_helpers")

local function leader(_e: E.NeutralLeader, r: E.NeutralLeaderResult)
    if G.feature() == "wandering_leaders" and G.enabled("led_neutrals") then return end
    r.lead = G.enabled("led_neutrals") or Guard.drawChance(G.measure("chance", 0), 4)
end

local function visitor(e: E.Visitor, r: E.VisitorResult)
    if e.level < 10 then return end
    local chance = G.measure("chance", 0, {level = e.level})
    if not Guard.drawChance(chance, 100) then return end
    r.commander = if e.officer >= 0 then e.officer else G.roll(U.paladinD, U.astralSpiritD)
    r.text = T.guard_champions.arrival()
end

local function visitorStats(e: E.VisitorStats, r: E.VisitorStatsResult)
    local t = r.stats
    local week = 1 + math.max(0, e.options.day - 1) // 7
    t.attack = math.clamp(2 * e.attack + week, 0, 2147483647)
    t.defense = math.clamp(2 * e.defense + week, 0, 2147483647)
    t.hp = math.clamp((e.health // 9 + 200 * e.level + 100 * week + 50) // 2, 0, 5000000)
    local speed = e.level // 10 + 1 + G.roll(0, 1)
    if t.hp >= 500000 then speed += 1 end
    if t.hp >= 1000000 then speed += 1 end
    if t.hp >= 5000000 then speed += 1 end
    t.speed = math.max(0, speed)
    t.low = math.clamp(e.health // 275 + 5 * e.level + 5 + G.roll(0, 30), 0, 2147483647)
    t.high = math.clamp(e.health // 200 + 5 * e.level + 31 + G.roll(0, 55), t.low, 2147483647)

    local wards = {30, 31, 32, 33}
    local count = if e.level >= 35 then 3 elseif e.level >= 25 then 2 else 1
    for i = 1, count do
        local pos = 1 + G.roll(i - 1, 3)
        wards[i], wards[pos] = wards[pos], wards[i]
        r.protections[i - 1] = wards[i]
    end
    local shield = G.roll(0, 2)
    if e.level >= 25 and shield >= 1 then r.protections[3] = 28 end
    if e.level >= 30 and shield <= 1 then r.protections[4] = 27 end
end

local function share(base: number, other: number, percent: number): number
    return math.min(2147483647, base + other * percent // 100)
end

local function mirror(e: E.OfficerStats, r: E.OfficerStatsResult)
    local rival = e.mirror
    if e.ai or (e.visited and e.commander) or rival.hp <= 0 or rival.speed <= 0 then return end
    local t = r.stats
    if e.commander then
        t.attack = share(0, rival.attack, G.roll(20, 130))
        t.defense = share(0, rival.defense, G.roll(20, 130))
        t.hp = share(0, rival.hp, G.roll(30, 140))
        local damage = G.roll(40, 160)
        t.low = share(0, rival.low, damage)
        t.high = share(0, rival.high, damage)
        t.speed = math.max(4, share(1, rival.speed, G.roll(30, 90)))
    else
        t.attack = share(t.attack, rival.attack, G.roll(30, 100))
        t.defense = share(t.defense, rival.defense, G.roll(30, 100))
        t.hp = share(t.hp, rival.hp, G.roll(40, 120))
        t.low = share(t.low, rival.low, G.roll(50, 130))
        t.high = share(t.high, rival.high, G.roll(50, 150))
        t.speed = math.min(2147483647, t.speed + 1)
    end
end

return table.freeze({leader = leader, visitor = visitor, visitorStats = visitorStats, mirror = mirror})
