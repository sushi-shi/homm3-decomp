--!strict
-- The two ways to earn from Estates beside the gold of the game itself.
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local State = require("../api/state")
local W = require("../api/world")
local words = require("../api/text").estate_income

local R, estates = C.resource, C.skill.estates

-- Each rank adds a permanent line of produce to the same estate. A weekly
-- harvest varies the size of the delivery, never its owner or its goods. The
-- first line is drawn once and counts from 1.
local materials = {R.wood, R.mercury, R.ore, R.sulfur, R.crystal, R.gems}
local field = State.hero("town_estates.field")

local function harvest(hero: W.Hero, owner: W.Player, rank: number)
    local first, last = field:get(hero), field:get(hero)
    if first == 0 then first, last = 1, #materials end
    -- One die for the field and for the size of the delivery.
    local throw = G.roll(1, 2 * (last - first + 1)) - 1
    local start, measure = first + throw // 2, 1 + throw % 2
    for i = 0, rank - 1 do
        local id = materials[(start + i - 1) % #materials + 1]
        owner:give(id, measure * (if id == R.wood or id == R.ore then 2 else 1))
    end
    field:set(hero, start)
end

local function land(e: E.TurnStarted, _: E.TurnStartedResult)
    local owner, day = e.player, W.game.day
    if not owner or day <= 1 then return end
    for _, hero in ipairs(owner.allHeroes) do
        local rank = math.min(3, hero:skill(estates))
        if rank == 0 then continue end
        owner:give(R.gold, hero.level * rank * 5)
        if W.game.weekday == 1 then harvest(hero, owner, rank) end
    end
end

-- What an estate can grow. Timber brings wood and ore, and the rotation goes
-- through all of them in a week, with Mithril in its own place. An estate that
-- digs for Mithril finds it with Luck and rotates on all other days.
local timber, gold, rotate, dig = 1, 6, 7, 8
local produce = {R.wood, R.mercury, R.sulfur, R.crystal, R.gems, R.gold, -1}
-- 0 for a new estate. A junior's single estate is drawn, and only a specialist
-- keeps it after level ten. Everything else is an order.
local crop = State.hero("estate_income.crop")
local drawn = State.hero("estate_income.drawn")

local function specialist(hero: W.Hero): boolean
    return hero.specialty == C.specialty.secondarySkill and hero.specialtySubject == estates
end

-- No Luck and bad Luck count as one point.
--
-- Original bug: the text promises 10% a day for each point of Luck, but the die
-- has eleven faces, from 0 to 10. One point finds Mithril on 18% of the days.
local function lucky(hero: W.Hero): number return math.clamp(hero.luck, 1, 10) end
local function lowest(): number return if G.enabled("original_fixes") then 1 else 0 end

local function ship(owner: W.Player, kind: number, coins: number)
    if kind == timber then
        owner:give(R.wood, 1)
        owner:give(R.ore, 1)
    elseif kind == gold or kind == rotate then
        coins += 350
    else
        owner:give(produce[kind], 1)
    end
    if coins > 0 then owner:give(R.gold, coins) end
end

local function deliver(hero: W.Hero, owner: W.Player, rank: number)
    local game = W.game
    local expert, mithril = specialist(hero), game.rules.mithril
    local coins = math.min(if expert then 5000 else 2000, hero.experience // (1000 * 2 ^ (3 - rank)))
    -- Whoever sits inside a town only sends the gold.
    for _, town in ipairs(owner.towns) do
        if town.garrison == hero then
            if coins > 0 then owner:give(R.gold, coins) end
            return
        end
    end
    local kind, single = crop:get(hero), drawn:on(hero)
    if single and (expert or hero.level < 10) then
        ship(owner, kind, coins)
        return
    end
    if kind == 0 and hero.level < 10 then
        local lot = G.roll(1, 6)
        crop:set(hero, lot)
        drawn:mark(hero, true)
        ship(owner, lot, coins)
        return
    end
    if kind == 0 or single then
        -- From level ten on a hero with Expert Estates digs for Mithril. A
        -- specialist and everybody else rotates.
        kind = if rank == 3 and mithril and not expert then dig else rotate
        crop:set(hero, kind)
        drawn:mark(hero, false)
    end
    if kind ~= rotate and kind ~= dig then
        ship(owner, kind, coins)
        return
    end
    local today = (game.day - 1) % 7 + 1
    if mithril and (kind == dig and G.roll(lowest(), 10) <= lucky(hero) or today == rotate) then
        owner:give(R.mithril, 1)
        if coins > 0 then owner:give(R.gold, coins) end
    else
        ship(owner, today, coins)
    end
end

local function income(e: E.TurnStarted, _: E.TurnStartedResult)
    local owner = e.player
    if not owner or W.game.day <= 1 then return end
    for _, hero in ipairs(owner.allHeroes) do
        local rank = math.min(3, hero:skill(estates))
        if rank > 0 then deliver(hero, owner, rank) end
    end
end

-- The list of an expert, in the order of the English names.
local orders = {4, 5, gold, 2, dig, rotate, 3, timber}
local names = {
    words.timber, words.mercury, words.sulfur, words.crystal, words.gems, words.gold, words.rotate,
}

local function label(kind: number, hero: W.Hero): string
    return if kind == dig then words.mithril({chance = (lucky(hero) + 1 - lowest()) * 100 // (11 - lowest())}) else names[kind]()
end

local function choices(hero: W.Hero): {number}
    local found: {number} = {}
    if hero:skill(estates) < 3 or (hero.level < 10 and not specialist(hero)) then return found end
    local current = if drawn:on(hero) then -1 else crop:get(hero)
    for _, kind in ipairs(orders) do
        if kind ~= current and (kind ~= dig or W.game.rules.mithril) then table.insert(found, kind) end
    end
    return found
end

-- Whether there was a list to show.
local function command(hero: W.Hero): boolean
    local found, rows: {string} = choices(hero), {}
    if #found == 0 then return false end
    for i, kind in ipairs(found) do rows[i] = label(kind, hero) end
    local title = words.heading({hero = hero.name})
    if crop:on(hero) and not drawn:on(hero) then title ..= "\n" .. label(crop:get(hero), hero) end
    local choice = W.ui:pick(title, rows)
    if choice then
        crop:set(hero, found[choice])
        drawn:mark(hero, false)
    end
    return true
end

local function announce(e: E.HeroServices, r: E.HeroServicesResult)
    if #choices(assert(e.hero)) > 0 then r.title = words.service() end
end

local function serve(e: E.ServiceChosen, _: E.ServiceChosenResult)
    command(assert(e.hero))
end

-- A click on the picture of the skill opens the same list.
local function click(e: E.Clicked, r: E.ClickedResult)
    local hero, current = e.hero, W.game.current
    local owner = if hero then hero.owner else nil
    if not hero or not owner or not current or owner.color ~= current.color or not owner.present
        or W.ui.held >= 0 then return end
    r.handled = command(hero)
end

return table.freeze({land = land, income = income, announce = announce, serve = serve, click = click})
