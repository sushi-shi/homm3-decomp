--!strict
-- A companion of its own: every hero travels with a Mentor who learns from
-- the experience of the hero, fights in every battle and always comes back.
local C = require("../api/catalog")
local Combat = require("../api/combat")
local E = require("../api/events")
local Hex = require("../api/hex")
local State = require("../api/state")
local W = require("../api/world")
local words = require("../api/text").field_mentor
local ui = W.ui

-- What a Mentor can learn at the fifth promotion.
export type Lesson = number
local lesson = table.freeze({none = 0, doubleStrike = 1, noRetaliation = 2})
-- The drills of the other promotions.
export type Exercise = number
local exercise = table.freeze({none = 0, offensive = 1, defensive = 2})

-- What the Mentor of a hero keeps, also on the next map of a campaign.
local experience = State.career("mentor.experience")
local level = State.career("mentor.level")
local attack, defense = State.career("mentor.attack"), State.career("mentor.defense")
local talent = State.career("mentor.talent") :: State.Saved<W.Hero, Lesson>
local last, balanced = State.career("mentor.drill") :: State.Saved<W.Hero, Exercise>, State.career("mentor.balanced")
local mostLevels, mostRanks = 10, 4

-- The first promotion costs 500 experience, the second another 1,000 ...
local function needed(promotions: number): number
    return 250 * promotions * (promotions + 1)
end

local function drill(hero: W.Hero, asking: W.Player?)
    local a, d = attack:get(hero), defense:get(hero)
    if a == mostRanks and d == mostRanks then return end
    -- The computer prefers the weaker skill. So does a full one.
    local first = d == mostRanks or a <= d
    if asking and a < mostRanks and d < mostRanks then
        local picked: Exercise? = asking:choose(words.drill(),
            {C.picture.primarySkillAttack, 3, C.picture.primarySkillDefense, 3})
        first = picked ~= exercise.defensive
    end
    local chosen: Exercise = if first then exercise.offensive else exercise.defensive
    balanced:mark(hero, last:get(hero) > 0 and last:get(hero) ~= chosen)
    last:set(hero, chosen)
    if first then attack:set(hero, a + 1) else defense:set(hero, d + 1) end
end

local function learned(e: E.Learned, _: E.LearnedResult)
    local hero = assert(e.hero)
    local owner = hero.owner
    local asking = if owner and owner.present and not e.setup then owner else nil
    experience:set(hero, math.max(0, experience:get(hero) + e.gained))
    while level:get(hero) < mostLevels and experience:get(hero) >= needed(level:get(hero) + 1) do
        local reached = level:get(hero) + 1
        level:set(hero, reached)
        -- The first promotion brings health, the fifth a talent.
        if reached == 5 then
            local taught = not asking or asking:ask(words.talent())
            talent:set(hero, if taught then lesson.doubleStrike else lesson.noRetaliation)
        elseif reached > 1 then
            drill(hero, asking)
        end
    end
end

local function numbers(hero: W.Hero): {attack: number, defense: number, health: number, low: number, high: number, speed: number}
    local n = level:get(hero)
    return {
        attack = 6 + 3 * attack:get(hero), defense = 6 + 3 * defense:get(hero),
        health = 40 + 12 * n + (if n > 0 then 30 else 0), low = 6 + n, high = 10 + n,
        speed = if balanced:on(hero) then 7 else 6,
    }
end

-- Heroes add their own skills to the troops. The Mentor has no place in the
-- army, so nothing has to be done when the battle is over.
local function join(e: E.BattleSetup, _: E.BattleSetupResult)
    local battle = assert(e.battle)
    for side = 0, 1 do
        local hero = battle:hero(side)
        local hex = Hex.nearest(if side == C.side.attacker then 88 else 98, function(at) return battle:free(at) end)
        local mentor = if hero and hex then battle:summon(side, Combat.commanderOf(C.faction.castle, side), 1, hex) else nil
        if not hero or not mentor then continue end
        local n = numbers(hero)
        mentor.attack, mentor.defense = n.attack + hero:primary(C.primary.attack),
            n.defense + hero:primary(C.primary.defense)
        mentor.health, mentor.speed = n.health, n.speed
        mentor.minDamage, mentor.maxDamage = n.low, n.high
        mentor.casts, mentor.shots = 0, 0
        mentor:mark(C.trait.shootingArmy, false)
        mentor:mark(C.trait.flyingArmy, false)
        mentor:mark(C.trait.twoAttacks, talent:get(hero) == lesson.doubleStrike)
        mentor:mark(C.trait.freeAttack, talent:get(hero) == lesson.noRetaliation)
    end
end

-- The paper estimate of the game knows no Mentor.
local function engage(e: E.Engaging, r: E.EngagingResult)
    if e.people == 0 and not r.decided and (e.attacker or e.defender) then r.play = true end
end

local function button(_e: E.ScreenOpened, _: E.ScreenOpenedResult)
    local one = ui:button("Mentor", "bttnNPC.def", 316, 17)
    if one then one.hint = words.hint() end
end

local function click(e: E.Clicked, r: E.ClickedResult)
    local hero = e.hero
    if not hero or e.button ~= "Mentor" then return end
    r.handled = true
    if e.right then
        ui:popup(words.training())
        return
    end
    local n = numbers(hero)
    ui:message(words.sheet({
        level = level:get(hero) + 1, experience = experience:get(hero), attack = n.attack, defense = n.defense,
        health = n.health, low = n.low, high = n.high, speed = n.speed,
    }))
end

return table.freeze({lesson = lesson, exercise = exercise, learned = learned, join = join, engage = engage,
    button = button, click = click})
