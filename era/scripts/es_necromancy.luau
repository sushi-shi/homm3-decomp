--!strict
--@option 751
-- ERA Scripts 751 by D'yacon. Apply the usual hero and item bonuses afterwards.
local api = require("./api")
local skill = require("./ids").skill
local say = require("./text_es751").say
local percent = { 15, 30, 50 }

local function casualties(e: api.BattleResult, r: api.BattleResultResult)
    if e.stage == "casualties" then r.raiseFrom = "own" end
end

local function factor(e: api.Necromancy, r: api.NecromancyResult)
    if e.mastery > 0 then r.percent = percent[e.mastery] end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "skill" and e.id == skill.necromancy and e.rank > 0 then
        r.text = say("es.751.desc" .. e.rank)
    end
end

return { onBattleResult = api.at(490, casualties), onNecromancy = factor, onDescription = describe }
