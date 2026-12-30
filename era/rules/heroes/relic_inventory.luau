--!strict
local E = require("../api/events")
local State = require("../api/state")
local W = require("../api/world")

-- The weekly gifts of worn relics that a hero has stopped, one bit for each.
local stopped = State.hero("relic_gifts.stopped")

local spell = require("../api/catalog").spell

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

local function slot(items: {number}, id: number): number
    for i = 0, #items - 1 do
        if items[i] == id then return i end
    end
    return -1
end

-- Right-click asks for confirmation. The second call updates the preference
-- after the game has checked the owner, physical slot and current switch.
local function toggle(e: E.HeroCommand, r: E.HeroCommandResult, mask: number): boolean
    if e.control ~= "artifact" or not e.right or not e.down or e.held >= 0 or e.artifact.packed
        or e.owner < 0 or e.owner ~= e.viewer or (e.view ~= "hero" and e.view ~= "meeting")
        or (e.phase ~= "start" and e.phase ~= "accept") then return false end
    r.mask = mask
    r.disable = not bit32.btest(e.artifact.switches, mask)
    r.action = if e.phase == "start" then "confirm" else "preference"
    local hero = W.game:hero(e.hero)
    if e.phase == "accept" and hero then
        local others = bit32.band(stopped:get(hero), bit32.bnot(mask))
        stopped:set(hero, if r.disable then bit32.bor(others, mask) else others)
    end
    return e.phase == "start"
end

local function paused(hero: W.Hero, mask: number): boolean
    return bit32.btest(stopped:get(hero), mask)
end

-- The heroes whose relics work on this first morning of a week.
local function monday(e: E.TurnStarted): {W.Hero}
    local player = e.player
    return if player and W.game.day > 1 and W.game.weekday == 1 then player.allHeroes else {}
end

return table.freeze({ spell = spell, append = append, slot = slot, toggle = toggle, paused = paused, monday = monday })
