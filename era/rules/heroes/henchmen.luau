--!strict
-- The Henchman of a hero: one creature that left the army to serve the hero
-- alone. It fights beside the troops, grows with the battles it survives and
-- with the days and levels of the hero, and can bear a Warlord's Banner. Its
-- record is five saved fields, and four of them stay with the hero for the
-- next map of a campaign. The engine knows nothing of them. A rule that needs
-- a Henchman requires this module:
--
--     local h = Henchmen.of(hero)
--     if h and h.status == "active" then ... end
local C = require("../api/catalog")
local G = require("../api/game")
local State = require("../api/state")
local W = require("../api/world")
local Ranks = require("../battle/stack_ranks")
local Training = require("../battle/troop_training")
local game = W.game

--     new ----- chosen -----> active ----- falls -----> dead
--      |                       ^  |  ^--- revived ---'   |
--      | refused       chosen  |  | dismissed            | dismissed
--      '----------> declined --'  '-----> declined <-----'
export type Status = "new" | "declined" | "active" | "dead"

export type Henchman = {
    status: Status,
    unit: C.Creature,
    experience: number,    -- of its own battles
    training: number,      -- its points of stack experience
    order: Training.Order,          -- of its Warlord's Banner
}

-- How the status is saved. `none` is a new hero, who has only zeros.
export type Record = number
local record = table.freeze({none = 0, declined = 1, active = 2, dead = 3})
local states: {Status} = {"declined", "active", "dead"}
-- The creature is one more than its number.
local status, unit = State.career("henchman.status") :: State.Saved<W.Hero, Record>, State.career("henchman.unit")
local experience, banner = State.career("henchman.experience"),
    State.career("henchman.banner") :: State.Saved<W.Hero, Training.Order>
local training = State.hero("henchman.training")

local function enabled(): boolean
    return G.provider("henchmen") == "wog_henchmen"
end

local function enhanced(): boolean
    return G.enabled("enhanced_henchmen") or G.enabled("henchman_settings")
end

-- The record of a hero, also without a Henchman. Nothing when this game has
-- none at all.
local function of(hero: W.Hero?): Henchman?
    if not hero or hero.guest or not enabled() then return nil end
    local h: Henchman = {
        status = states[status:get(hero)] or "new", unit = unit:get(hero) - 1, experience = experience:get(hero),
        training = training:get(hero), order = banner:get(hero),
    }
    -- The next map of a campaign can be one of an edition without the creature.
    if h.unit >= C.creature.first and not game:creature(h.unit) then
        h.status, h.unit, h.experience, h.training = "new", C.creature.none, 0, 0
    end
    return h
end

local function save(hero: W.Hero, h: Henchman)
    status:set(hero, table.find(states, h.status) or record.none)
    unit:set(hero, h.unit + 1)
    experience:set(hero, h.experience)
    training:set(hero, h.training)
    banner:set(hero, h.order)
end

-- What a hero may not take along to the next map of a campaign: a Henchman
-- who is not enhanced, and a banner where troops have no ranks.
local function trim(hero: W.Hero)
    if not enhanced() then
        for _, field in ipairs({unit, status, experience, banner}) do field:set(hero, C.saved.none) end
    elseif not Ranks.lasting() then
        banner:set(hero, Training.order.none)
    end
end

-- ------------------------------------------------------------- the rates

-- The rates in the order in which they are saved. The last three are yes or
-- no, `C.flag`.
export type Rate = number
local rate = table.freeze({
    victory = 1, random = 2, share = 3, level = 4, day = 5, computer = 6, ranks = 7, free = 8, anywhere = 9,
})

-- How a Henchman grows. The player can set the rates of an enhanced one for a
-- map, see henchman_settings.luau.
export type Rates = {
    victory: number,    -- experience for each battle it survives,
    random: number,     -- up to this much more,
    share: number,      -- and this percentage of the root of what the hero earns
    level: number,      -- for each level of the hero after the first
    day: number,        -- for each day after the first
    computer: number,   -- percentage that one of the computer learns
    ranks: boolean,     -- it has a rank and can bear a banner,
    free: boolean,      -- and starts with one
    anywhere: boolean,  -- the hero revives it anywhere and not only in a town
}
local yes, no = C.flag.yes, C.flag.no
local limits: {[Rate]: number} = table.freeze({1000, 1000, 100, 1000, 1000, 1000, yes, yes, yes})
local usual: {[Rate]: number} = table.freeze({6, 4, 5, 10, 1, 100, yes, no, no})
-- The rates of this map, each one more than its number. Zero is the usual
-- one, which reads as `unset`.
local unset = -1
local kept: {State.Global} = {}
for i = 1, #limits do kept[i] = State.game("henchman.rate." .. tostring(i)) end

local function rates(): Rates
    local better = enhanced()
    local values: {[Rate]: number} = table.clone(usual)
    for i, field in ipairs(kept) do
        local value = if better then field:get() - 1 else unset
        if value >= 0 and value <= limits[i] then values[i] = value end
    end
    local ranks = better and Ranks.lasting() and values[rate.ranks] == yes
    return {
        victory = values[rate.victory], random = values[rate.random],
        share = if better then values[rate.share] else 0, level = values[rate.level],
        day = values[rate.day], computer = values[rate.computer],
        ranks = ranks, free = ranks and values[rate.free] == yes,
        anywhere = better and values[rate.anywhere] == yes,
    }
end

local function setRates(values: {[Rate]: number})
    -- bare number: the least of every rate, most of them are amounts
    for i, field in ipairs(kept) do field:set(1 + math.clamp(values[i], 0, limits[i])) end
    -- Whoever has a Henchman or a banner already keeps the record.
    if not rates().free or game.day > 1 then return end
    for _, hero in ipairs(game.heroes) do
        if status:get(hero) == record.none and banner:get(hero) == Training.order.none then
            banner:set(hero, Training.order.health)
        end
    end
end

-- ------------------------------------------------------------ in a battle

-- The number of its stack, `C.saved.none` without one.
local post = State.side("henchman.stack")

local function stack(battle: W.Battle, side: C.Side): W.Stack?
    return if post:get(side) > C.saved.none then battle:stack(post:get(side)) else nil
end

local function leads(one: W.Stack): boolean
    return post:get(one.side) == one.id
end

return table.freeze({
    record = record, rate = rate,
    enhanced = enhanced, of = of, save = save, trim = trim, rates = rates, setRates = setRates,
    limits = limits, post = post, stack = stack, leads = leads,
})
