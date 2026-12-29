--!strict
--@script 68
--@option 110
-- WoG 110 (script 68). Four mushrooms, each with Expert skill in one school of
-- magic until Monday. The game then gives back the old rank.
local api = require("./api")
local actions = require("./visit_actions")
local school = require("./academies")
local say = require("./text_wog_68").say
type Mushroom = {skill: number, hint: number, texts: number}
local mushrooms: {[number]: Mushroom} = {
    [18] = {skill=16, hint=110000, texts=110008},
    [29] = {skill=14, hint=110002, texts=110011},
    [23] = {skill=17, hint=110004, texts=110014},
    [14] = {skill=15, hint=110006, texts=110017},
}

local function register(e: api.Landmark, r: api.LandmarkResult)
    local m = mushrooms[e.id]
    if m then r.name = say(m.hint) end
end

local function hint(e: api.LandmarkView): string?
    local m = mushrooms[e.site]
    if m then return say(if e.personal[0] == e.week then m.hint+1 else m.hint) end
    return nil
end

local function visit(e: api.Visit, r: api.VisitResult)
    local m = mushrooms[e.site]
    if not m then return end
    local visited = e.personal[0] == e.week
    if not visited and school.full(e, m.skill) then
        if e.human then r.prompt = school.fullMessage() end
        return
    end
    local expert = not visited and e.mastery[m.skill] == 3
    if e.human then
        r.prompt = say(if expert then m.texts elseif visited then m.texts+1 else m.texts+2)
        if not visited then r.pictures[0].kind, r.pictures[0].id = 20, 3*m.skill+5 end
    end
    if expert or visited then return end
    r.skill, r.rank, r.temporary = m.skill, 3, true
    r.personal[0] = e.week
end
return {onLandmark=register, onAdventureQuery=actions.hint(hint), onVisit=actions.sites(mushrooms, visit)}
