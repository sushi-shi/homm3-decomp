--!strict
-- ERA Scripts 756 by Algor. Damage scales with the defender's Ballistics.
local api = require("./api")
local skill = require("./ids").skill
local text = require("./english").es756
local levels = { text.desc1, text.desc2, text.desc3 }

local function defend(e: api.FortificationDamage, r: api.FortificationDamageResult)
    r.damage = r.damage * (100 + 10 * e.ballistics) // 100
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "skill" and e.id == skill.ballistics then
        r.text = if e.rank == 0 then text.name else levels[e.rank]
    end
end

return { onFortificationDamage = defend, onDescription = describe }
