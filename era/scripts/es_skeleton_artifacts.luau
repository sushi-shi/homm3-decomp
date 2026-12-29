--!strict
--@option 882
-- ERA Scripts 882. The guard gains one ability for each artifact tier.
local api = require("./api")
local scan = require("./site_scan")
local ids = require("./ids")
local c = ids.creature
local say = require("./text_es882").say

local corpse = ids.object.corpse

local function seed(_: api.MapSite, r: api.MapSiteResult)
    local roll = api.draw(0, 99)
    r.action = "artifact"
    r.quality = if roll < 50 then "treasure" elseif roll < 85 then "minor" else "major"
end

local function guard(e: api.Guardian, r: api.GuardianResult)
    local scale = 100 + e.day * e.difficulty
    r.monster = c.skeletonWarrior
    r.attack, r.defense = scale // 10, scale // 10
    r.speed, r.hp = 4 * scale // 100, 3 * scale
    r.minimum, r.maximum = scale // 2, scale
    r.counters = 3 * scale // 100
    r.spells = math.min(r.counters, 5)
    r.free, r.twice, r.around = true, e.quality >= 2, e.quality >= 3
    r.prompt = say("opt882.m" .. e.quality)
    r.description = say("es.882.desc")
    for i = 0, e.quality - 1 do
        r.description ..= say("es.882.ability." .. i) .. say("es.period")
    end
end

local function summon(e: api.Reinforce, r: api.ReinforceResult)
    if e.charges <= 0 then return end
    r.creature = c.skeleton
    r.count = e.hp // 5
    r.notice = say("opt882.b1")
end
return {
    onMapScan = scan.only("stock", {corpse}),
    onMapSite = seed,
    onGuardian = guard,
    onReinforce = summon,
}
