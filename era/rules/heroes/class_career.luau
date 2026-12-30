--!strict
-- The career of the advanced classes: when it is looked at, and what a level
-- brings beside the skills.
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local Career = require("../api/career")
local N = require("../api/numbers")
local W = require("../api/world")
local A = require("./class_traits")
local B = require("./class_blueprints")
local Careers = require("./careers")
local Facts = require("./class_facts")
local Officers = require("./officer_classes")
local Paths = require("./career_progression")
local Records = require("./class_records")
local Windows = require("./class_windows")

local rules: Career.Rules = {
    stand = Paths.stand, choose = Paths.choose,
    -- Losing one of two tracks is no promotion.
    promoted = function(hero: W.Hero, now: Career.Standing, before: {read path: A.Path, read level: C.Mastery})
        if now.level > before.level or bit32.btest(now.path, bit32.bnot(before.path)) then
            Windows.promotion(hero, now.path, now.level, now.about)
        end
    end,
}
local career = Career.bind(rules)

local function review(hero: W.Hero, ask: boolean)
    Career.review(rules, hero, ask)
end

-- Other clothes can change the points.
local function dressed(e: E.Equipped, _: E.EquippedResult)
    if not e.hero.guest and Careers.path:get(e.hero) > 0 then Career.review(rules, e.hero, false) end
end

-- Only a class from before this level opens its higher offers.
local rising = Careers.one("rising")
local function gained(e: E.LevelGained, r: E.LevelGainedResult)
    rising:set(e.hero, if e.setup or not e.hero.owner then 0 else Paths.promotable(e.hero))
    career.gained(e, r)
end

local function cap(e: E.HeroNumber, r: E.HeroNumberResult)
    local hero = assert(e.hero)
    if bit32.btest(rising:get(hero), bit32.lshift(1, e.id)) then r.value = math.max(r.value, hero:rank(e.id) + 1) end
end

-- A level can improve a machine. The computer learns one of the first grade,
-- a person needs the Badges of Honor, which can bring a primary skill too.
local function improve(hero: W.Hero, level: number)
    local owner, ui = hero.owner, W.ui
    local leader = Facts.leader(hero)
    if owner and owner.human then
        local text = T.advanced_classes.workshop
        local count = A.count(A.sets.Honor, leader.worn)
        if count < 2 then return end
        if A.chance(if count == 4 then 50 else 20) then
            local id = G.roll(0, Records.upgrade.last)
            local grade = Careers.machine[id]
            local old = grade:get(hero)
            if old == 0 or (old == Records.grade.first and A.chance(50)) then
                local design = B.design(id)
                grade:set(hero, old + 1)
                if owner.present then
                    ui:message(text.honorUpgrade({upgrade = design.name, level = old + 1, effect = design.effect}))
                end
            end
        end
        if count >= 3 and A.chance(25) then
            local stat = G.roll(C.primary.attack, C.primary.knowledge)
            if hero:primaryRoom(stat) > 0 then
                if owner.present then ui:message(text.honorSkill(), {N.statPicture(stat), 1}) end
                hero:improve(stat, 1)
            end
        end
    elseif level > 5 and level <= 50 then
        for _ = 1, level do
            local id = G.roll(0, Records.upgrade.last)
            if Careers.machine[id]:get(hero) == 0 and B.trained(leader, B.design(id).grades[Records.grade.first]) then
                Careers.machine[id]:set(hero, Records.grade.first)
                break
            end
        end
    end
end

local function lessons(e: E.LevelGained, _: E.LevelGainedResult)
    local owner = e.hero.owner
    if not owner or (e.setup and owner.human) then return end
    if not owner.human then Officers.lesson(e.hero, e.level) end
    improve(e.hero, e.level)
end

return table.freeze({
    review = review, dressed = dressed, prepared = career.prepared, morning = career.morning, gained = gained, settled = career.settled,
    opened = career.opened, title = career.title, inspect = career.inspect, cap = cap, lessons = lessons,
})
