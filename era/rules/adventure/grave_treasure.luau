--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Site = require("./site_codes")
local minor, major = 4, 8

local function scan(e: E.MapScan, r: E.MapScanResult)
    if e.stage ~= "stock" then return end
    r.count = 1
    r.kinds[0] = Site.corpse
end

local function burial(e: E.MapSite, r: E.MapSiteResult)
    if e.stage ~= "stock" or e.object ~= Site.corpse then return end
    local roll = G.roll(1, 100)
    r.action = "artifact"
    r.quality = if roll <= 50 then "treasure" elseif roll <= 85 then "minor" else "major"
end

local function sentinel(e: E.Guardian, r: E.GuardianResult)
    local scale = G.measure("power", 100, {rank = e.day, level = e.difficulty, low = 100, high = 10000})
    r.monster = C.creature.skeletonWarrior
    r.attack = scale // 10
    r.defense = scale // 10
    r.hp = 3 * scale
    r.speed = math.min(4 * scale // 100, 30)
    r.minimum = scale // 2
    r.maximum = scale
    r.counters = 3 * scale // 100
    r.spells = math.min(r.counters, 5)
    r.free = true
    r.twice = e.quality == minor or e.quality == major
    r.around = e.quality == major

    local text = T.skeleton_artifacts
    local powers = text.powers()
    if r.twice then powers ..= " " .. text.twice() end
    if r.around then powers ..= " " .. text.area() end
    r.description = " " .. powers
    r.prompt = text.challenge({powers = powers})
end

local function reinforce(e: E.Reinforce, r: E.ReinforceResult)
    if e.charges <= 0 or e.hp < 5 then return end
    r.creature = C.creature.skeleton
    r.count = e.hp // 5
    r.radius = 10
    r.notice = T.skeleton_artifacts.reinforce()
end

return table.freeze({ scan = scan, burial = burial, sentinel = sentinel, reinforce = reinforce })
