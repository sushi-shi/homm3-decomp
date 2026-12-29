--!strict
-- ERA Scripts 741. Resolve interceptors in stack order.
local api = require("./api")
local zealot = require("./ids").creature.warZealot
local text = require("./english").es741

local function modify(e: api.Creature, r: api.CreatureResult)
    if e.id == zealot then r.fight = r.fight * 105 // 100 end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "creature" and e.id == zealot then r.text ..= text.desc end
end

local function redirect(e: api.Intercept, r: api.InterceptResult)
    if e.target == zealot or e.candidate ~= zealot or not e.mirror or e.roll >= e.count then return end
    r.take = true
    r.redirect = e.reflect < e.chance
end
return { onCreature = modify, onDescription = describe, onIntercept = redirect }
