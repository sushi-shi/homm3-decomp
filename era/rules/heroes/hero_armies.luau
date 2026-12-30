--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local State = require("../api/state")
local W = require("../api/world")

local skill, item = C.skill, C.item

-- A hero who fled comes back with the troops that are left. They are never
-- drawn again.
local returned = State.hero("balanced_army.returned")

type Machine = {read item: C.Item, read skill: C.Skill, read price: number}
local machines: {Machine} = {
    {item = item.ballista, skill = skill.battlefieldBallistics, price = 1500},
    {item = item.ammoCart, skill = skill.siegeBallistics, price = 500},
    {item = item.firstAidTent, skill = skill.firstAid, price = 750},
}
local machineUnit: {C.Creature} = {C.creature.ballista, C.creature.ammoCart, C.creature.firstAidTent}

local function deserves(hero: W.Hero, i: number): boolean
    local machine, kind, subject = machines[i], hero.specialty, hero.specialtySubject
    return hero:skill(machine.skill) > C.mastery.none or hero:wears(machine.item)
        or (kind == C.specialty.secondarySkill and subject == machine.skill)
        or ((kind == C.specialty.creature or kind == C.specialty.creatureUniversal) and subject == machineUnit[i])
end

-- The three stacks of a new army. A specialist's creature is in the last.
export type Stack = number
local stack = table.freeze({first = 1, second = 2, last = 3})

-- Three stacks from the first dwellings of the hero's own town. A favorite
-- creature takes the last place, a weak one the second place as well. The
-- strongest kinds stay in town for recruitment.
local function company(hero: W.Hero, budget: number): {W.Creature?}
    local troops: {W.Creature?} = {}
    for i: Stack = stack.first, stack.last do troops[i] = W.game.rules:bred(hero.profession // 2, i - 1) end
    local kind = hero.specialty
    if kind ~= C.specialty.creature and kind ~= C.specialty.creatureUniversal
        and kind ~= C.specialty.creatureUpgrade then return troops end
    local favorite = W.game:creature(hero.specialtySubject)
    if not favorite or favorite.tier > 6 then return troops end
    -- The map supplies the actual promotion, including nonadjacent
    -- elemental forms.
    local form = favorite
    if favorite.tier > 3 and kind ~= C.specialty.creatureUpgrade then
        local upgrade = favorite.upgrade
        -- If the machines left too little for the promotion, keep the
        -- specialist's basic troop.
        if upgrade and upgrade.tier <= 6 and upgrade.fightValue <= budget then form = upgrade end
    end
    troops[stack.second] = if favorite.tier > 3 then troops[stack.first] else form
    troops[stack.last] = form
    return troops
end

-- Reserve a soldier in each affordable group, specialist first. Pass
-- the unspent share of each group on to the cheaper recruits.
local function distribute(troops: {W.Creature?}, budget: number): {number}
    local counts, prices = {0, 0, 0}, {0, 0, 0}
    for i: Stack = stack.first, stack.last do
        local troop = troops[i]
        if troop then prices[i] = troop.fightValue end
    end
    local balance = budget
    for _, i in ipairs({stack.last, stack.first, stack.second}) do
        if prices[i] > 0 and prices[i] <= balance then
            counts[i] = 1
            balance -= prices[i]
        end
    end
    for _, i in ipairs({stack.last, stack.second}) do
        if counts[i] == 0 then continue end
        local share = if i == stack.last then 3 else 4
        local high = balance * share // 5 // prices[i]
        local extra = G.roll(high // 2, high)
        counts[i] += extra
        balance -= extra * prices[i]
    end
    for i: Stack = stack.first, stack.last do
        if counts[i] == 0 then continue end
        counts[i] += balance // prices[i]
        balance %= prices[i]
    end
    return counts
end

local function draft(hero: W.Hero)
    if not W.game.generated then return end
    local budget = G.measure("limit", 0, {high = 1000000})
    for i, machine in ipairs(machines) do
        if deserves(hero, i) then budget -= machine.price end
    end
    if budget <= 0 then return end
    local troops = company(hero, budget)
    local counts = distribute(troops, budget)
    local army, place = hero.army, 0
    for i: Stack = stack.first, stack.last do
        local troop = troops[i]
        if troop and counts[i] > 0 then
            place += 1
            army:set(place, troop.id, counts[i])
        end
    end
    if place == 0 then return end
    for slot = place + 1, stack.last do army:set(slot, 0, 0) end
    for i, machine in ipairs(machines) do
        if deserves(hero, i) and hero:equipped(machine.item) == 0 then hero:equip(machine.item) end
    end
end

-- Every hero starts with a new army, whatever happened before. Those in the
-- pool too: on the first day one of them can take the place of another.
local function starting(_: E.MapPrepared, _r: E.MapPreparedResult)
    for _, hero in ipairs(W.game.heroes) do draft(hero) end
end

local function recruit(hero: W.Hero)
    if not hero.owner and hero.x <= 0 and not returned:on(hero) then draft(hero) end
end

local function offered(e: E.HeroOffered, _: E.HeroOfferedResult)
    recruit(assert(e.hero))
end

local function weekly(e: E.TurnStarted, _: E.TurnStartedResult)
    if W.game.weekday ~= C.weekday.monday then return end
    for _, hero in ipairs(assert(e.player).tavern) do recruit(hero) end
end

local function fled(e: E.HeroLeft, _: E.HeroLeftResult)
    if e.fled then returned:mark(assert(e.hero), true) end
end

return table.freeze({
    starting = starting, offered = offered, weekly = weekly, fled = fled,
})
