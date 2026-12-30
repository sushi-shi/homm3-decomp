--!strict
-- What the person chose for the computer players of this map. Other rules
-- read it here.
local G = require("../api/game")
local State = require("../api/state")
local W = require("../api/world")
local game = W.game

-- `level` is 0 none to 5 insane. Daily aid starts on day `first` and rises
-- by one level on day `rise`, 0 for never.
export type Plan = {
    level: number, first: number, rise: number,
    recovery: boolean, opening: boolean, lessons: boolean, doors: boolean,
}

local function slot(name: string)
    local level, first, rise = State.game(name .. ".level"), State.game(name .. ".first"), State.game(name .. ".rise")
    local options = State.game(name .. ".options")
    return table.freeze({
        read = function(): Plan?
            local flags = options:get()
            if flags == 0 then return nil end
            return {
                level = level:get(), first = first:get(), rise = rise:get(), recovery = bit32.btest(flags, 2),
                opening = bit32.btest(flags, 4), lessons = bit32.btest(flags, 8), doors = bit32.btest(flags, 16),
            }
        end,
        write = function(plan: Plan?)
            level:set(if plan then plan.level else 0)
            first:set(if plan then plan.first else 0)
            rise:set(if plan then plan.rise else 0)
            options:set(if plan then 1 + (if plan.recovery then 2 else 0) + (if plan.opening then 4 else 0)
                + (if plan.lessons then 8 else 0) + (if plan.doors then 16 else 0) else 0)
        end,
    })
end

local chosen, coming = slot("rival_aid"), slot("rival_aid.coming")
local changed = State.game("rival_aid.changed")

local Aid = {}

function Aid.none(): Plan
    return {level = 0, first = 1, rise = 0, recovery = false, opening = false, lessons = false, doors = false}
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

-- The level whose daily aid is due, 0 before the first day.
function Aid.paid(): number
    local plan = Aid.current()
    return if plan and game.day >= plan.first then plan.level else 0
end

-- Whether a hero of the computer may be taught a spell.
function Aid.allowed(id: number): boolean
    -- Original bug: this help brings spells that the map or an option forbids.
    local spell = game:spell(id)
    return not G.enabled("original_fixes") or spell ~= nil and spell.sold
end

return table.freeze(Aid)
