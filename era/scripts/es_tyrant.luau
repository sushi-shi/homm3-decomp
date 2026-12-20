--!strict
-- ERA Scripts 770. Eligible for a vacant color only when a neutral town exists.
local api = require("./api")
local format = require("./messages").format
local t = require("./english").es770
local function claim(e: api.Tyrant, r: api.TyrantResult)
    if e.towns == 0 then return end
    r.take, r.taverns, r.mines, r.unguarded = true, true, true, true
    r.heroes = math.min(e.difficulty + 2, e.limit)
    local f = e.difficulty + e.towns
    r.resources.wood, r.resources.ore = f * 5, f * 5
    r.resources.mercury, r.resources.sulfur = f * 3, f * 3
    r.resources.crystal, r.resources.gems = f * 3, f * 3
    r.resources.gold = f * 10000
    r.message = format(t.msg, {tyrant=e.name})
end
return { onTyrant = claim }
