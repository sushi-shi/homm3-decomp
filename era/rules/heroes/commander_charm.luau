--!strict
-- A Succubus wins some of the wild creatures over for good. An Astral Spirit
-- sends some troops of an enemy hero home until the fight is over.
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local State = require("../api/state")
local W = require("../api/world")
local Commanders = require("./commanders")
local Numbers = require("./commander_numbers")
local game, ui = W.game, W.ui
local nobody = C.creature.none

type Row = {State.Saved<W.Hero>}
local function row(name: string): Row
    local fields: Row = {}
    for i = 1, 7 do fields[i] = State.hero(name .. "." .. tostring(i)) end
    return table.freeze(fields)
end
-- What waits for a hero at home, by the place it left. The unit is one more
-- than its number, `C.saved.none` for nobody.
local units, counts = row("commander.lured"), row("commander.luredCount")

-- Splitting a species among several stacks must preserve its total levy.
-- Give out the whole shares, then the largest fractions in army order.
local function levy(army: W.Army, percent: number): ({C.Creature}, {number})
    local kinds, take = {nobody, nobody, nobody, nobody, nobody, nobody, nobody}, {0, 0, 0, 0, 0, 0, 0}
    local fractions = {0, 0, 0, 0, 0, 0, 0}
    for _, troop in ipairs(army.troops) do
        local scaled = troop.count * percent
        kinds[troop.slot] = troop.creature
        take[troop.slot], fractions[troop.slot] = scaled // 100, scaled % 100
    end
    for i = 1, 7 do
        local unit = kinds[i]
        if unit < C.creature.first or (table.find(kinds, unit) or i) < i then continue end
        local sum: C.Amount = 0
        for j = i, 7 do
            if kinds[j] == unit then sum += fractions[j] end
        end
        while sum >= 100 do
            local best = i
            for j = i + 1, 7 do
                if kinds[j] == unit and fractions[j] > fractions[best] then best = j end
            end
            take[best] += 1
            fractions[best] = 0
            sum -= 100
        end
    end
    return kinds, take
end

-- The computer takes only what fits: a stack of the kind or a free place.
local function fit(army: W.Army, kinds: {C.Creature}, take: {number})
    local held: {[C.Creature]: boolean} = {}
    local free: C.Amount = 7
    for _, troop in ipairs(army.troops) do
        held[troop.creature] = true
        free -= 1
    end
    for i = 1, 7 do
        if take[i] == 0 or held[kinds[i]] then continue end
        if free == 0 then
            take[i] = 0
        else
            held[kinds[i]] = true
            free -= 1
        end
    end
end

local function lure(hero: W.Hero, foe: W.Army, percent: number)
    local _, take = levy(foe, percent)
    for _, troop in ipairs(foe.troops) do
        local count = take[troop.slot]
        -- A single creature never adds up to a whole one, so nobody is left
        -- without troops.
        if count == 0 then continue end
        units[troop.slot]:set(hero, troop.creature + 1)
        counts[troop.slot]:set(hero, count)
        troop.count -= count
    end
end

local function meet(e: E.HeroFights, _: E.HeroFightsResult)
    if G.enabled("advanced_classes") then return end
    local hero, foe, opponent, player = e.hero, e.foe, e.opponent, e.player
    local c = Commanders.alive(hero)
    if not c or not player then return end
    local n = Numbers.measure(c, 0, 0)
    if e.side == C.side.attacker and not opponent and not e.enemy and n.bribe > 0 then
        local kinds, take = levy(foe, n.bribe)
        if not player.present then fit(hero.army, kinds, take) end
        hero:winOver(foe, take, game:cell("znpc00.txt", Commanders.line.charmed, Commanders.column.text) or "")
    elseif opponent and not opponent.guest and n.lure > 0 then
        local attacker = if e.side == C.side.attacker then player else e.enemy
        if attacker and attacker.present then lure(opponent, foe, n.lure) end
    end
end

-- The log of the battle begins with those who were sent home.
local headings = {"wnd.combat.army_decreased_defender", "wnd.combat.army_decreased_attacker"}
local function tell(e: E.BattleStarted, _: E.BattleStartedResult)
    local battle = e.battle
    for side = C.side.attacker, C.side.defender do
        local hero = battle:hero(side)
        if not hero or hero.guest then continue end
        local names: {string} = {}
        for i = 1, 7 do
            local unit = game:creature(units[i]:get(hero) - 1)
            local count = counts[i]:get(hero)
            if unit and count > 0 then
                table.insert(names, tostring(count) .. " " .. (if count == 1 then unit.name else unit.plural))
            end
        end
        if #names > 0 then
            ui:log(game:wording(headings[side + 1]) or "")
            ui:log(table.concat(names, ", ") .. ".")
        end
    end
end

-- They come back to a hero who has won, first to the places they left.
local function part(e: E.HeroFought, _: E.HeroFoughtResult)
    local hero = e.hero
    for i = 1, 7 do
        local unit, count = units[i]:get(hero) - 1, counts[i]:get(hero)
        if unit < C.creature.first then continue end
        units[i]:set(hero, C.saved.none)
        counts[i]:set(hero, 0)
        if not e.won or not hero.owner then continue end
        local home: W.Troop? = nil
        local empty = true
        for _, troop in ipairs(hero.army.troops) do
            if troop.slot ~= i then continue end
            empty = false
            if troop.creature == unit then home = troop end
        end
        if home then
            home.count += count
        elseif not (empty and hero.army:set(i, unit, count)) and not hero.army:add(unit, count) then
            hero:offerTroops(unit, count)
        end
    end
end

return table.freeze({meet = meet, tell = tell, part = part})
