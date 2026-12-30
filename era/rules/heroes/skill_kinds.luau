--!strict
-- Secondary skills that belong together.
local C = require("../api/catalog")
local skill = C.skill

-- The skills of the war machines: Ballistics, Artillery and First Aid.
local function machine(id: C.Skill): boolean
    return id == skill.siegeBallistics or id == skill.battlefieldBallistics or id == skill.firstAid
end
-- Fire, Air, Water and Earth Magic.
local function school(id: C.Skill): boolean
    return id >= skill.schoolOfFireMagic and id <= skill.schoolOfEarthMagic
end

return table.freeze({machine = machine, school = school})
