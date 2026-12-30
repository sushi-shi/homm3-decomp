--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local Site = require("../api/site")
local State = require("../api/state")
local W = require("../api/world")
local words = require("../api/text").forgotten_shrine

local blessings = {C.spell.shield, C.spell.airShield, C.spell.fireShield, C.spell.protectionFromAir, C.spell.protectionFromFire, C.spell.protectionFromWater, C.spell.protectionFromEarth, C.spell.antiMagic, C.spell.backlash, C.spell.bless, C.spell.bloodLust, C.spell.precision, C.spell.toughSkin, C.spell.prayer, C.spell.mirth, C.spell.fortune, C.spell.tailWind, C.spell.slayer, C.spell.frenzy, C.spell.counterstroke}
local expert = C.mastery.expert
-- The spell that waits for the next battle, 0 for none.
local prayer = State.hero("forgotten_shrine.spell") :: State.Saved<W.Hero, C.Spell>

local function visit(hero: W.Hero, _: W.Object, owner: W.Player): boolean
    local ui = W.ui
    local waiting = prayer:get(hero)
    if waiting ~= C.spell.summonBoat then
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
    local spell = if hero then prayer:get(hero) else C.spell.summonBoat
    if spell ~= C.spell.summonBoat then W.ui:message(words.recall({spell = G.name("spell", spell)})) end
end

-- One message for both sides.
local function announce(e: E.HeroFights, _: E.HeroFightsResult)
    if not e.human then return end
    local lines: {string} = {}
    local pictures: {number} = {}
    local function add(hero: W.Hero?)
        local spell = if hero then prayer:get(hero) else C.spell.summonBoat
        if not hero or spell == C.spell.summonBoat then return end
        table.insert(lines, words.invoke({hero = hero.name, spell = G.name("spell", spell)}))
        table.insert(pictures, C.picture.spell)
        table.insert(pictures, spell)
    end
    add(e.hero)
    add(e.opponent)
    if #lines == 0 then return end
    local text = table.concat(lines, "\n")
    for color = C.color.first, C.color.last do
        local player = W.game:player(color)
        if player and player.human and player:message(text, pictures) then return end
    end
end

-- Terrain and immunities decide which stacks receive the blessing.
local function bless(e: E.BattleSetup, _: E.BattleSetupResult)
    local battle = e.battle
    local inhibited = false
    for side = C.side.attacker, C.side.defender do
        local hero = battle:hero(side)
        if hero and hero:wears(C.item.orbOfInhibition) then inhibited = true end
    end
    if inhibited then return end
    local rounds = G.measure("duration", 0, {low = 1, high = 100})
    for side = C.side.attacker, C.side.defender do
        local hero = battle:hero(side)
        local spell = if hero then prayer:get(hero) else C.spell.summonBoat
        if spell == C.spell.summonBoat then continue end
        for _, stack in ipairs(battle:stacks(side)) do
            local machine = stack.creature >= C.creature.catapult and stack.creature <= C.creature.arrowTower
            if stack.alive and not machine and stack:accepts(spell, side) then stack:affect(spell, rounds, expert) end
        end
    end
end

local function part(e: E.HeroFought, _: E.HeroFoughtResult)
    prayer:set(e.hero, C.saved.none)
end

local site = Site.define("forgotten_shrine", {{
    subtype = C.landmark.shrine, name = words.name, hint = words.hint, visit = visit,
    spent = function(hero: W.Hero, _: W.Object): string?
        local spell = prayer:get(hero)
        return if spell ~= C.spell.summonBoat then words.awaiting({spell = G.name("spell", spell)}) else nil
    end,
    worth = function(_: W.Hero, _: W.Object): number return 600 end,
}})
return table.freeze({
    look = site.look, weigh = site.weigh, visit = site.visit,
    recall = recall, announce = announce, bless = bless, part = part,
})
