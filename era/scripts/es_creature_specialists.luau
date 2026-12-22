--!strict
-- ERA Scripts 740. The script rounds attack up and defense down.
local api = require("./api")
local m = require("./ids").creature
local text = require("./english").es740

local function specialty(e: api.CreatureSpecialty, r: api.CreatureSpecialtyResult)
    if e.machine then return end
    r.replace = true
    r.speed = 1
    r.attack = math.max(0, (e.level + 1) // 2)
    r.defense = math.max(0, e.level // 2)
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "specialty" and (e.ability == 1 or e.ability == 4) and e.subject ~= m.ballista then
        r.text = text.spec
    end
end

return { onCreatureSpecialty = specialty, onDescription = describe }
