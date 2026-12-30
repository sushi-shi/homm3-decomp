--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local State = require("../api/state")
local W = require("../api/world")

-- The weekly gifts of worn relics that a hero has stopped, one bit for each.
local stopped = State.hero("relic_gifts.stopped")

local spell = C.spell

-- A note of a rule below what the game says about an artifact, once and only
-- as long as there is room.
local function append(id: number, note: string)
    local artifact = W.game:artifact(id)
    if not artifact then return end
    local text = artifact.description
    if #text + 2 + #note <= 639 and not string.find(text, note, 1, true) then
        artifact.description = text .. "\n\n" .. note
    end
end

-- A right click on a worn relic asks whether its weekly gift shall stop, or
-- begin again. `prompt` gets the text for either way.
local function toggle(e: E.Clicked, r: E.ClickedResult, relic: number, mask: number,
    prompt: (stop: boolean, description: string) -> string)
    local hero = e.hero
    local piece = if hero then hero:holds(e.slot + 1) else nil
    if r.handled or not hero or not hero.owner or not hero.owner.present or not piece or piece.artifact ~= relic
        or W.ui.held >= 0 then return end
    r.handled = true
    local bits = stopped:get(hero)
    local stop = not bit32.btest(bits, mask)
    if W.ui:ask(prompt(stop, piece.description), {C.picture.artifact, relic}) then
        stopped:set(hero, bit32.bxor(bits, mask))
    end
end

local function paused(hero: W.Hero, mask: number): boolean
    return bit32.btest(stopped:get(hero), mask)
end

-- The heroes whose relics work on this first morning of a week.
local function monday(e: E.TurnStarted): {W.Hero}
    local player = e.player
    return if player and W.game.day > 1 and W.game.weekday == 1 then player.allHeroes else {}
end

return table.freeze({ spell = spell, append = append, toggle = toggle, paused = paused, monday = monday })
