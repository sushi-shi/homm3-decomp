--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local Site = require("../api/site")
local State = require("../api/state")
local W = require("../api/world")
local words = require("../api/text").forgotten_shrine

local blessings = {27, 28, 29, 30, 31, 32, 33, 34, 36, 41, 43, 44, 46, 48, 49, 51, 53, 55, 56, 58}
local expert = 3
-- The spell that waits for the next battle, 0 for none.
local prayer = State.hero("forgotten_shrine.spell")

local function visit(hero: W.Hero, _: W.Object, owner: W.Player): boolean
    local ui = W.ui
    local waiting = prayer:get(hero)
    if waiting ~= 0 then
        ui:message(words.alreadyBlessed({spell = G.name("spell", waiting)}))
        return true
    end
    local minimum = G.measure("cost", 0, {low = 1})
    if hero.movement < minimum then
        ui:message(words.needMovement({movement = minimum}))
        return true
    end
    local available: {number} = {}
    for _, id in ipairs(blessings) do
        local one = W.game:spell(id)
        if one and one.sold then table.insert(available, id) end
    end
    if #available == 0 then
        ui:message(words.silent())
        return true
    end
    if owner.human and not ui:ask(words.confirm({movement = hero.movement})) then return true end
    local spell = available[1 + G.roll(0, #available - 1)]
    prayer:set(hero, spell)
    hero.movement = 0
    ui:message(words.blessed({spell = G.name("spell", spell)}), {C.picture.spell, spell})
    return true
end

-- A click on the word above the specialty tells of the prayer.
local function recall(e: E.Clicked, _: E.ClickedResult)
    local hero = e.hero
    local spell = if hero then prayer:get(hero) else 0
    if spell ~= 0 then W.ui:message(words.recall({spell = G.name("spell", spell)})) end
end

-- One message for both sides.
local function announce(e: E.ArmiesMeet, _: E.ArmiesMeetResult)
    if not e.human then return end
    local lines: {string} = {}
    local pictures: {number} = {}
    local function add(hero: W.Hero?)
        local spell = if hero then prayer:get(hero) else 0
        if not hero or spell == 0 then return end
        table.insert(lines, words.invoke({hero = hero.name, spell = G.name("spell", spell)}))
        table.insert(pictures, C.picture.spell)
        table.insert(pictures, spell)
    end
    add(e.hero)
    add(e.rival)
    if #lines == 0 then return end
    local text = table.concat(lines, "\n")
    for color = 0, 7 do
        local player = W.game:player(color)
        if player and player.human and player:message(text, pictures) then return end
    end
end

-- Terrain and immunities decide which stacks receive the blessing.
local function bless(e: E.BattleSetup, _: E.BattleSetupResult)
    local battle = e.battle
    local inhibited = false
    for side = 0, 1 do
        local hero = battle:hero(side)
        if hero and hero:wears(C.item.orbOfInhibition) then inhibited = true end
    end
    if inhibited then return end
    local rounds = G.measure("duration", 0, {low = 1, high = 100})
    for side = 0, 1 do
        local hero = battle:hero(side)
        local spell = if hero then prayer:get(hero) else 0
        if spell == 0 then continue end
        for _, stack in ipairs(battle:stacks(side)) do
            local machine = stack.creature >= C.creature.catapult and stack.creature <= C.creature.arrowTowers
            if stack.alive and not machine and stack:accepts(spell, side) then stack:affect(spell, rounds, expert) end
        end
    end
end

local function part(e: E.ArmiesPart, _: E.ArmiesPartResult)
    if e.hero then prayer:set(e.hero, 0) end
    if e.rival then prayer:set(e.rival, 0) end
end

local site = Site.define("forgotten_shrine", {{
    subtype = Site.subtypes.shrine, name = words.name, hint = words.hint, visit = visit,
    spent = function(hero: W.Hero, _: W.Object): string?
        local spell = prayer:get(hero)
        return if spell ~= 0 then words.awaiting({spell = G.name("spell", spell)}) else nil
    end,
    worth = function(_: W.Hero, _: W.Object): number return 600 end,
}})
return table.freeze({
    look = site.look, weigh = site.weigh, visit = site.visit,
    recall = recall, announce = announce, bless = bless, part = part,
})
