--!strict
-- WoG 190. The extra tents and specialist spells last for one combat.
local api = require("./api")
local function setup(e: api.FieldHospital, r: api.FieldHospitalResult)
    if e.rank == 0 then return end
    local added = if e.upgraded then 1 else e.level // 4 + 1
    r.tents += if e.specialist then 2 * added else added
    r.spells = if e.specialist then e.rank else 0
    r.cure = e.rank
end
return {onFieldHospital=setup}
