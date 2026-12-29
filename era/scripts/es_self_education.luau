--!strict
-- ERA Scripts 747. The 2.306 award adds buildEfficiency once. The separate
-- totalBuildEffect accumulator is never used in the award.
local api = require("./api")
local learning = require("./ids").skill.learning
local text = require("./english").es747

local function study(e: api.StudyMovement, r: api.StudyMovementResult)
    if e.survivors < 2 or e.movement <= 0 or (e.limit > 0 and e.level >= e.limit) then return end
    if not e.inTown and e.learning == 0 then return end
    local points = e.learning * 10
    if e.inTown then points += e.learning + 5 end
    r.consume = true
    r.experience = e.movement // 100 * points
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "skill" and e.id == learning and e.rank > 0 then
        r.text ..= (string.gsub(text.desc, "@percent@", tostring(e.rank * 10)))
    end
end

return { onStudyMovement = study, onDescription = describe }
