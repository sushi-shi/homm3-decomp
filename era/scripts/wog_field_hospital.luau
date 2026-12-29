--!strict
--@script 14
--@option 190
-- WoG 190. More tents, a real Cure from each tent, and spells for a specialist.
-- "Animate Dead" in the original's comments is Resurrection: spell 38 comes with
-- Advanced First Aid and spell 39, Animate Dead, with Expert.
local api = require("./api")
local function setup(e: api.FieldHospital, r: api.FieldHospitalResult)
    -- A specialist without the skill still gets Cure.
    if e.specialist then r.spells = math.max(1, e.rank) end
    if e.rank == 0 then return end
    local added = if e.upgraded then 1 else e.level // 4 + 1
    r.tents += if e.specialist then 2 * added else added
    r.cure = e.rank
end
return {onFieldHospital=setup}
