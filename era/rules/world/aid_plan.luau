--!strict
-- What the person chose for the computer players of this map. Other rules
-- read it here.
local C = require("../api/catalog")
local G = require("../api/game")
local State = require("../api/state")
local W = require("../api/world")
local game = W.game

-- How much aid the computer gets.
export type Rank = number
local rank = table.freeze({none = 0, easy = 1, normal = 2, hard = 3, extreme = 4, insane = 5})

-- A day of the map, or none at all.
export type Day = number
local day = table.freeze({never = 0})

-- The bits of a saved plan. `chosen` says that there is one.
type Option = number
local option = table.freeze({none = 0, chosen = 1, recovery = 2, opening = 4, lessons = 8, doors = 16})

-- Daily aid starts on day `first` and rises by one rank on day `rise`.
export type Plan = {
    level: Rank, first: C.Amount, rise: Day,
    recovery: boolean, opening: boolean, lessons: boolean, doors: boolean,
}

local function slot(name: string)
    local level, first, rise = State.game(name .. ".level") :: State.Global<Rank>, State.game(name .. ".first"),
        State.game(name .. ".rise") :: State.Global<Day>
    local options = State.game(name .. ".options") :: State.Global<Option>
    return table.freeze({
        read = function(): Plan?
            local flags = options:get()
            if flags == 0 then return nil end
            return {
                level = level:get(), first = first:get(), rise = rise:get(),
                recovery = bit32.btest(flags, option.recovery), opening = bit32.btest(flags, option.opening),
                lessons = bit32.btest(flags, option.lessons), doors = bit32.btest(flags, option.doors),
            }
        end,
        write = function(plan: Plan?)
            level:set(if plan then plan.level else 0)
            first:set(if plan then plan.first else 0)
            rise:set(if plan then plan.rise else 0)
            options:set(if plan then option.chosen + (if plan.recovery then option.recovery else 0)
                + (if plan.opening then option.opening else 0) + (if plan.lessons then option.lessons else 0)
                + (if plan.doors then option.doors else 0) else 0)
        end,
    })
end

local chosen, coming = slot("rival_aid"), slot("rival_aid.coming")
local changed = State.game("rival_aid.changed")

local Aid = {rank = rank, day = day}

function Aid.none(): Plan
    return {level = 0, first = 1, rise = day.never, recovery = false, opening = false, lessons = false, doors = false}
end

-- A change waits for the next day, so that all players of a day get the same.
function Aid.current(): Plan?
    return if game.day > changed:get() then coming.read() or chosen.read() else chosen.read()
end

function Aid.choose(plan: Plan)
    chosen.write(plan)
    coming.write(nil)
end

function Aid.change(plan: Plan)
    changed:set(game.day)
    coming.write(plan)
end

function Aid.changedToday(): boolean
    return changed:get() == game.day
end

-- The rank whose daily aid is due, none before the first day.
function Aid.paid(): Rank
    local plan = Aid.current()
    return if plan and game.day >= plan.first then plan.level else 0
end

-- Whether a hero of the computer may be taught a spell.
function Aid.allowed(id: C.Spell): boolean
    -- Original bug: this help brings spells that the map or an option forbids.
    local spell = game:spell(id)
    return not G.enabled("original_fixes") or spell ~= nil and spell.sold
end

return table.freeze(Aid)
