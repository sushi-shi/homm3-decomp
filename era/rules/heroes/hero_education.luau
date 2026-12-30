--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Chance = require("../api/numbers")
local State = require("../api/state")
local W = require("../api/world")
local spell = require("./hero_spells").id
local skill = C.skill

-- What a hero with Eagle Eye takes home, by the pictures of the question.
export type Discovery = number
local discovery = table.freeze({first = 1, second = 2})

-- The list of study_scrolls: into the guild, or a lesson from a scroll.
export type Desk = number
local desk = table.freeze({guild = 1, firstLesson = 2})

-- Experience a hero has learned to teach and has not taught yet.
local tutoring = State.career("experience_exchange.credit")

local function credit(rank: C.Mastery, level: number): number
    return G.measure("reward", 0, {rank = rank, level = level})
end

local function lessonSize(rank: C.Mastery): number
    return G.measure("power", 0, {rank = rank, low = 1})
end

local function award(e: E.LevelGained, _: E.LevelGainedResult)
    local hero = assert(e.hero)
    local rank = hero:skill(skill.magicScholar)
    if rank <= C.mastery.none or e.level <= 0 then return end
    local total = tutoring:get(hero) + credit(rank, e.level)
    if total <= Chance.maximum then tutoring:set(hero, total) end
end

-- Each hero spends one movement point per whole lesson. Unused credit
-- stays with the tutor even after a change in rank.
local function teach(teacher: W.Hero, student: W.Hero, balance: number, human: boolean)
    local rank = teacher:skill(skill.magicScholar)
    local owner = teacher.owner
    if rank < C.mastery.basic or balance <= 0 or not owner or owner ~= student.owner then return end
    local size = lessonSize(rank)
    local saved = tutoring:get(teacher)
    local cost = math.min(teacher.movement, student.movement, math.min(balance, saved, student.experienceRoom) // size)
    if cost <= 0 then return end
    local experience = cost * size
    if human and not W.ui:ask(T.experience_exchange.offer({
        teacher = teacher.name, student = student.name, experience = experience, movement = cost,
    })) then return end
    teacher.movement -= cost
    student.movement -= cost
    tutoring:set(teacher, saved - experience)
    student:addExperience(experience, true)
end

-- What a hero earns by the first lesson is worth something at the next meeting.
local function meet(e: E.HeroesMeet, _: E.HeroesMeetResult)
    local hero, other = assert(e.hero), assert(e.other)
    local first, second = tutoring:get(hero), tutoring:get(other)
    teach(hero, other, first, e.human)
    teach(other, hero, second, e.human)
end

-- Add a line to what the game says about each rank of a skill.
local function extend(id: C.Skill, note: (rank: C.Mastery) -> string)
    local lesson = W.game:skill(id)
    if not lesson then return end
    for rank: C.Mastery = C.mastery.basic, C.mastery.expert do
        lesson:setText(rank, lesson:text(rank) .. "\n" .. note(rank))
    end
end

local function tutoringText(_: E.Configuring, _r: E.ConfiguringResult)
    extend(skill.magicScholar, function(rank: C.Mastery): string
        return T.experience_exchange.tutoring({credit = credit(rank, 10), experience = lessonSize(rank)})
    end)
end

local function studyLimit(rank: C.Mastery): number
    return G.measure("limit", 0, {rank = rank, high = 4})
end

-- Both Scholar and Eagle Eye draw from the spells this map allows.
local function candidates(hero: W.Hero, rank: C.Mastery, wisdom: C.Mastery): {C.Spell}
    local highest = math.min(studyLimit(rank), wisdom + 2)
    local pool: {C.Spell} = {}
    local id = spell.first
    local s = W.game:spell(id)
    while s do
        if s.level >= 1 and s.level <= highest and id ~= spell.titansLightningBolt and not s.banned and not hero:knows(id) then
            table.insert(pool, id)
        end
        id += 1
        s = W.game:spell(id)
    end
    return pool
end

local function takeOne(pool: {C.Spell}): C.Spell
    local index = 1 + G.roll(0, #pool - 1)
    local id = pool[index]
    pool[index] = pool[#pool]
    table.remove(pool)
    return id
end

local function eagle(e: E.LevelGained, _: E.LevelGainedResult)
    local hero = assert(e.hero)
    local rank = hero:rank(skill.eagleEye)
    local owner = hero.owner
    if e.setup or not owner or rank < C.mastery.basic then return end
    local text = T.eagle_eye_lessons
    if not hero.book then
        owner:message(text.needsBook())
        return
    end
    local pool = candidates(hero, rank, hero:rank(skill.wisdom))
    if #pool == 0 then
        owner:message(text.noSpells())
        return
    end
    local learned = takeOne(pool)
    if owner.present and #pool > 0 then
        local second = takeOne(pool)
        local choice: Discovery? = owner:choose(text.chooseSpell(), {C.picture.spell, learned, C.picture.spell, second})
        if not choice then return end
        if choice == discovery.second then learned = second end
    else
        owner:message(text.revealed(), {C.picture.spell, learned})
    end
    hero:teach(learned)
end

local function eagleText(_: E.Configuring, _r: E.ConfiguringResult)
    extend(skill.eagleEye, function(rank: C.Mastery): string
        return T.eagle_eye_lessons.skill({level = studyLimit(rank)})
    end)
end

local function chance(rank: C.Mastery): number
    return G.measure("chance", 0, {rank = rank})
end

local function research(e: E.TurnStarted, _: E.TurnStartedResult)
    local player = assert(e.player)
    if W.game.day <= 1 or W.game.weekday ~= C.weekday.monday then return end
    for _, hero in ipairs(player.allHeroes) do
        local rank = hero:skill(skill.magicScholar)
        if not hero.book or rank < C.mastery.basic then continue end
        local pool = candidates(hero, rank, hero:skill(skill.wisdom))
        if #pool == 0 or not Chance.succeeds(chance(rank)) then continue end
        local learned = takeOne(pool)
        hero:teach(learned)
        W.ui:message(T.scholar.discovery({hero = hero.name}), {C.picture.spell, learned})
    end
end

local function scholarText(_: E.Configuring, _r: E.ConfiguringResult)
    extend(skill.magicScholar, function(rank: C.Mastery): string
        return T.scholar.skill({chance = Chance.percentage(chance(rank)), level = studyLimit(rank)})
    end)
end

local function learn(e: E.LevelGained, r: E.LevelGainedResult)
    local hero = assert(e.hero)
    local rank = hero:rank(skill.learning)
    if e.setup or not hero.owner or rank < C.mastery.basic then return end
    local eligible: {C.Primary} = {}
    for stat = C.primary.attack, C.primary.knowledge do
        if hero:primaryRoom(stat) > 0 then table.insert(eligible, stat) end
    end
    if #eligible == 0 or not Chance.succeeds(chance(rank)) then return end
    local chosen = eligible[1 + G.roll(0, #eligible - 1)]
    hero:improve(chosen, 1)
    r.note = T.learning.granted({stat = W.game:primaryName(chosen)})
end

local function learningText(_: E.Configuring, _r: E.ConfiguringResult)
    extend(skill.learning, function(rank: C.Mastery): string
        return T.learning.skill({chance = Chance.percentage(chance(rank))})
    end)
end

-- Worn pieces come before those in the backpack.
local function pieces(hero: W.Hero): {W.Piece}
    local all = table.clone(hero.worn)
    for _, piece in ipairs(hero.pack) do table.insert(all, piece) end
    return all
end

-- A lesson costs gold and the scroll. The list lets the hero look into the
-- guild as well.
local function study(e: E.Clicked, r: E.ClickedResult)
    local game, ui, words = W.game, W.ui, T.study_scrolls
    local hero, player, town = e.hero, game.current, assert(e.town)
    if e.slot > C.building.mageGuild5 or not hero or not player or hero.owner ~= player or town.owner ~= player
        or not hero.book then return end
    local reach = hero:rank(skill.wisdom) + 2
    while reach > 0 and town:scrolls(reach) == 0 do reach -= 1 end
    local learned = false
    while true do
        local offers: {[C.Spell]: number}, copies: {[C.Spell]: W.Piece} = {}, {}
        local order: {C.Spell}, rows: {string} = {}, {words.visit()}
        for _, piece in ipairs(pieces(hero)) do
            local id = piece.spell
            local scroll = game:spell(id)
            if not scroll or copies[id] or scroll.banned or id == spell.titansLightningBolt or hero:knows(id)
                or scroll.level < 1 or scroll.level > reach then continue end
            offers[id] = G.measure("cost", scroll:mana(C.mastery.none))
            copies[id] = piece
            table.insert(order, id)
        end
        table.sort(order)
        for _, id in ipairs(order) do
            table.insert(rows, words.offer({gold = offers[id], spell = G.name("spell", id)}))
        end
        if #order == 0 then
            r.handled = learned
            return
        end
        local row: Desk? = ui:pick(words.title(), rows)
        if row == desk.guild then
            r.handled = false
            return
        end
        r.handled = true
        if not row then return end
        local id = order[row - 1]
        if not player:take(C.resource.gold, offers[id]) then
            ui:message(words.insufficientGold())
        elseif copies[id]:remove() then
            hero:teach(id)
            learned = true
        end
    end
end

return table.freeze({
    award = award, meet = meet, tutoringText = tutoringText,
    eagle = eagle, eagleText = eagleText,
    research = research, scholarText = scholarText,
    learn = learn, learningText = learningText,
    study = study,
})
