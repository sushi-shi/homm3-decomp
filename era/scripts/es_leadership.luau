--!strict
--@setting 2
--@option 766
-- ERA Scripts 766. The setting is the weekly percentage per skill rank.
local skill = require("./ids").skill
local say = require("./text_es766").say
local function share(percent: number, rank: number): number
    return math.clamp(percent, 0, 100) * rank
end
local api = require("./api")

local changes = require("./changes")

local function grow(e: api.Turn, r: api.TurnResult, percent: number)
    if e.phase ~= "ready" or e.weekday ~= 1 or e.week <= 1 then return end
    if not changes.heroes(e, r) then return end
    local rate = share(percent, e.hero.skills[skill.leadership])
    if rate <= 0 then return end
    for i = 0, 6 do
        local stack = e.army[i]
        if stack.living then
            changes.grow(stack, r.army[i], stack.count * rate // 100)
        end
    end
end

local function describe(e: api.Description, r: api.DescriptionResult, percent: number)
    if e.kind == "skill" and e.id == skill.leadership and e.rank > 0 then
        r.text ..= say("es.766.desc", {percent = share(percent, e.rank)})
    end
end

return { onTurn = api.at(2600, grow), onDescription = describe }
