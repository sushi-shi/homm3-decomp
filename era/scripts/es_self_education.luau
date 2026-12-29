--!strict
--@option 747
-- ERA Scripts 747.
local api = require("./api")
local learning = require("./ids").skill.learning
local say = require("./text_es747").say

local function study(e: api.StudyMovement, r: api.StudyMovementResult)
    if e.survivors < 2 or e.movement <= 0 or (e.limit > 0 and e.level >= e.limit) then return end
    local schools = if e.inTown then e.buildings else 0
    local points = e.learning * 10 + schools * (e.learning + 5)
    if points == 0 then return end
    r.consume = true
    r.experience = e.movement // 100 * points
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "skill" and e.id == learning and e.rank > 0 then
        r.text ..= say("es.747.desc", {percent=e.rank * 10})
    end
end

return { onStudyMovement = study, onDescription = describe }
