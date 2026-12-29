--!strict
--@option 770
-- ERA Scripts 770. Eligible for a vacant color only when a neutral town exists.
local api = require("./api")
local say = require("./text_es770").say
local function claim(e: api.Tyrant, r: api.TyrantResult)
    if e.towns == 0 then return end
    r.take, r.taverns, r.mines, r.unguarded = true, true, true, true
    r.heroes = math.min(e.difficulty + 2, e.limit)
    local f = e.difficulty + e.towns
    r.resources.wood, r.resources.ore = f * 5, f * 5
    r.resources.mercury, r.resources.sulfur = f * 3, f * 3
    r.resources.crystal, r.resources.gems = f * 3, f * 3
    r.resources.gold = f * 10000
    r.message = say("es.770.msg", {tyrant=e.name})
end
return { onTyrant = claim }
