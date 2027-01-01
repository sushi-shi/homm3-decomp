--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local N = require("../api/numbers")
local W = require("../api/world")
local words = require("../api/text").witch_huts

local gold, picture = C.resource.gold, C.picture

-- The second rank costs a fee. A person can also ask to forget the skill.
-- True if the hero has learned a rank.
local function teach(hero: W.Hero, owner: W.Player, human: boolean, skill: C.Skill): boolean
    local ui, rank, name = W.ui, hero:skill(skill), G.name("skill", skill)
    local pictures = {picture.secondarySkill,
        N.skillPicture(skill, math.clamp(if rank == C.mastery.basic then C.mastery.advanced else rank,
            C.mastery.basic, C.mastery.expert))}
    if rank == 0 then
        if hero.freeSkills < 1 then
            if human then ui:message(words.full({skill = name}), pictures) end
            return false
        end
        if human and not ui:ask(words.basic({skill = name}), pictures) then return false end
        hero:setSkill(skill, C.mastery.basic)
        return true
    elseif rank == C.mastery.basic then
        local fee = G.measure("cost", 0)
        table.insert(pictures, gold)
        table.insert(pictures, fee)
        if owner:resource(gold) < fee then
            if human then ui:message(words.poor({skill = name, gold = fee}), pictures) end
            return false
        end
        if human and not ui:ask(words.advanced({skill = name, gold = fee}), pictures) then return false end
        owner:take(gold, fee)
        hero:setSkill(skill, C.mastery.advanced)
        return true
    elseif human and ui:ask(words.forget({skill = name}), pictures) then
        hero:setSkill(skill, C.mastery.none)
        ui:message(words.removed({skill = name}), pictures)
    end
    return false
end

local function visit(e: E.Visiting, r: E.VisitingResult)
    local hero, place = e.hero, e.object
    local owner = if hero then hero.owner else nil
    if not hero or not place or not owner or place.site ~= C.object.witchHut then return end
    local skill = place.lesson
    if skill < 0 then return end
    r.handled = true
    place:markKnown(owner)
    -- Whoever learns the skill here can pay for the next rank at once.
    local first = hero:skill(skill) == 0
    if teach(hero, owner, e.human, skill) and first then teach(hero, owner, e.human, skill) end
    if e.human then W.ui:refresh() end
end

return table.freeze({visit = visit})
