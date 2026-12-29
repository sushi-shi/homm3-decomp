--!strict
--@option 756
-- ERA Scripts 756 by Algor. Damage scales with the defender's Ballistics.
local api = require("./api")
local skill = require("./ids").skill
local say = require("./text_es756").say

local function defend(e: api.FortificationDamage, r: api.FortificationDamageResult)
    r.damage = r.damage * (100 + 10 * e.ballistics) // 100
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "skill" and e.id == skill.ballistics then
        r.text = say(if e.rank == 0 then "es.756.name" else "es.756.desc" .. e.rank)
    end
end

return { onFortificationDamage = defend, onDescription = describe }
