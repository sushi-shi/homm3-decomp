--!strict
-- ERA Scripts 882. The guard gains one ability for each artifact tier.
local api = require("./api")
local c = require("./ids").creature
local text = require("./english").es882
local question = {text.m1, text.m2, text.m3}
local abilities = {"No retaliation.", " Strikes twice.", " Attacks all around."}

local function seed(e: api.Corpse, r: api.CorpseResult)
    r.quality = if e.roll < 50 then "treasure" elseif e.roll < 85 then "minor" else "major"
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
    r.prompt = question[e.quality]
    r.description = text.desc .. table.concat(abilities, "", 1, e.quality)
end

local function summon(e: api.Reinforce, r: api.ReinforceResult)
    if e.charges <= 0 then return end
    r.creature = c.skeleton
    r.count = e.hp // 5
    r.notice = text.b1
end
return { onCorpse = seed, onGuardian = guard, onReinforce = summon }
