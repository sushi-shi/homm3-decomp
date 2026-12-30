--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local N = require("../api/numbers")
local State = require("../api/state")
local W = require("../api/world")
local Sailing = require("../heroes/hero_sailing")
local words = require("../api/text").scholars

local gold, picture = C.resource.gold, C.picture
-- The fate that closes every scholar's door.
local shunned = C.fate.scholarForbidden
-- A bit for each player who has heard what a scholar teaches.
local heard = State.object("scholars.heard")

-- A scholar teaches a primary skill, a secondary skill or a spell.
type Subject = {read kind: "talent" | "skill" | "spell", read id: C.Id, read name: string}

local function subject(scholar: W.Object): Subject?
    if scholar.talent >= 0 then return {kind = "talent", id = scholar.talent, name = W.game:primaryName(scholar.talent)} end
    if scholar.lesson >= 0 then return {kind = "skill", id = scholar.lesson, name = G.name("skill", scholar.lesson)} end
    if scholar.spell >= 0 then return {kind = "spell", id = scholar.spell, name = G.name("spell", scholar.spell)} end
    return nil
end

local function icon(topic: Subject, rank: C.Mastery): {number}
    if topic.kind == "talent" then return {N.statPicture(topic.id), 1} end
    if topic.kind == "skill" then return {picture.secondarySkill, N.skillPicture(topic.id, math.clamp(rank, 1, 3))} end
    return {picture.spell, topic.id}
end

-- Why the hero cannot take the lesson, whatever it costs.
local function obstacle(hero: W.Hero, topic: Subject): string?
    if topic.kind == "talent" then
        return if hero:primaryRoom(topic.id) < 1 then words.maximum() else nil
    elseif topic.kind == "skill" then
        local rank: C.Mastery = hero:skill(topic.id)
        if rank >= C.mastery.expert then return words.mastered() end
        return if rank == 0 and hero.freeSkills == 0 then words.full() else nil
    end
    local spell = W.game:spell(topic.id)
    if not hero.book then return words.bookRequired() end
    if hero:knows(topic.id) then return words.known() end
    return if spell and hero:skill(C.skill.wisdom) < spell.level - 2 then words.wisdomRequired() else nil
end

local function price(hero: W.Hero, topic: Subject): number
    local rank: C.Mastery, level: C.Amount, tuition: C.Amount = 0, 0, 250
    if topic.kind == "skill" then
        rank, tuition = hero:skill(topic.id), 500
    elseif topic.kind == "spell" then
        local spell = W.game:spell(topic.id)
        level = if spell then spell.level else 0
        tuition = if level ~= 0 then 200 else 0
    end
    return G.measure("cost", tuition, {rank = rank, level = level}) * (100 - hero.bargain) // 100
end

local function visit(e: E.Visiting, r: E.VisitingResult)
    local hero, scholar = e.hero, e.object
    local owner = if hero then hero.owner else nil
    local topic = if scholar and scholar.kind == C.object.scholar then subject(scholar) else nil
    if not hero or not owner or not scholar or not topic then return end
    r.handled = true
    local ui = W.ui
    if hero:afflicted(shunned) then
        if e.human then ui:message(words.refused()) end
        return
    end
    heard:set(scholar, bit32.bor(heard:get(scholar), bit32.lshift(1, owner.color)))
    local cost = price(hero, topic)
    local reason = obstacle(hero, topic) or (if owner:resource(gold) < cost then words.poor() else nil)
    if e.human then
        local rank = if topic.kind == "skill" then hero:skill(topic.id) else 0
        local pictures = icon(topic, rank + 1)
        table.insert(pictures, gold)
        table.insert(pictures, cost)
        local text = words.lesson({subject = topic.name, gold = cost})
        if reason then
            ui:message(text .. "\n\n" .. reason, pictures)
            return
        end
        if not ui:ask(text, pictures) then return end
    elseif reason then
        return
    end
    owner:take(gold, cost)
    if topic.kind == "talent" then hero:improve(topic.id, 1)
    elseif topic.kind == "skill" then hero:setSkill(topic.id, hero:skill(topic.id) + 1)
    else hero:teach(topic.id) end
    ui:refresh()
    scholar:remove(true)
end

local function inspect(e: E.Looking, r: E.LookingResult)
    local scholar, player = e.object, e.player
    if not e.popup or not scholar or not player or scholar.kind ~= C.object.scholar
        or not bit32.btest(heard:get(scholar), bit32.lshift(1, player.color)) then return end
    local topic = subject(scholar)
    if not topic then return end
    r.text = words.subject({subject = topic.name})
    local shown = icon(topic, C.mastery.expert)
    r.pictures[0].kind, r.pictures[0].number = shown[1], shown[2]
end

-- Some obelisks make way for scholars. The four primary skills come before
-- the secondary ones.
-- What a scholar can teach: the primary skills and behind them the secondary ones.
local function topicOf(skill: C.Skill): C.Id
    return C.primary.count + skill
end

local function settle(_: E.MapPrepared, _: E.MapPreparedResult)
    -- The die has only as many sides as the odds need.
    local chance, sides, rest = G.measure("chance", 0), 10000, 0
    rest = chance
    while rest ~= 0 do sides, rest = rest, sides % rest end
    local dry = Sailing.dry()
    for _, stone in ipairs(W.game:objects(C.object.obelisk)) do
        if G.roll(1, 10000 // sides) > chance // sides then continue end
        local topic: C.Id = G.roll(0, 31)
        if dry and topic == topicOf(C.skill.navigation) then topic = topicOf(C.skill.logistics) end
        if not stone:replace(C.object.scholar, C.subtype.usual) then continue end
        if topic < C.primary.count then stone.talent = topic else stone.lesson = topic - C.primary.count end
    end
end

return table.freeze({visit = visit, inspect = inspect, settle = settle})
