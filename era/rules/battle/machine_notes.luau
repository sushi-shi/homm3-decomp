--!strict
-- What a player reads and decides about the war machines of a hero.
--
--     place   14         15          16          17
--             Ballista   Ammo Cart   First Aid   Catapult
--
-- These are the places on the hero screen and at a meeting of two heroes.
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local W = require("../api/world")
local Commanders = require("../heroes/commanders")
local M = require("./machine_profiles")
local game, ui = W.game, W.ui

type Machine = M.Machine
-- The slot of a click on a machine, one less than its place.
type Slot = number
local slot = table.freeze({ballista = 13, cart = 14, tent = 15, catapult = 16})
local machines: {Machine} = {"ballista", "cart", "tent", "catapult"}
local items: {[Machine]: number} = {
    ballista = C.item.ballista, cart = C.item.ammoCart, tent = C.item.firstAidTent, catapult = C.item.catapult,
}

local function name(machine: Machine, count: number): string
    local kind = game:machine(M.creatures[machine])
    if not kind then return "" end
    return if count > 1 then kind.plural else kind.name
end

local function title(hero: W.Hero, machine: Machine, count: number): string
    return T.machine_upgrades.title({
        level = if machine == "catapult" then hero:skill(M.proficiency.catapult) else M.level(hero, machine),
        machine = name(machine, count),
    })
end

local function strength(hero: W.Hero, machine: Machine): string
    return M.strength(machine, M.level(hero, machine), hero.level, hero:skill(M.proficiency[machine]))
end

-- A Hierophant and an Ogre Leader bring a machine for an empty place.
local function supplied(hero: W.Hero, machine: Machine): boolean
    if Commanders.kept:get(hero) == Commanders.record.none then return false end
    local faction = Commanders.read(hero).faction
    return (machine == "tent" and faction == Commanders.class.hierophant)
        or (machine == "ballista" and faction == Commanders.class.ogre)
end

-- The machine of a click, and whether the hero has one.
local function clicked(e: E.Clicked): (Machine?, boolean)
    local machine, hero = machines[e.slot - slot.ballista + 1], e.hero
    if not machine or not hero then return nil, false end
    local piece = hero:holds(e.slot + 1)
    return machine, piece ~= nil and piece.artifact == items[machine]
end

-- What Machine Upgrades tells of a machine, for a rule with a card of its own.
local function card(hero: W.Hero, machine: Machine): string
    return title(hero, machine, 1) .. "\n\n" .. strength(hero, machine)
end

-- The right button explains a machine. The left one asks whether it stays at
-- home, but counted machines are divided at a meeting that way.
local function manage(e: E.Clicked, r: E.ClickedResult)
    local hero = e.hero
    local machine, equipped = clicked(e)
    if not hero or not machine or (not equipped and not supplied(hero, machine)) then return end
    local heading, picture = title(hero, machine, 1), {C.picture.artifact, items[machine]}
    if e.right then
        r.handled = true
        ui:popup(card(hero, machine), picture)
        return
    end
    local owner = hero.owner
    if not owner or owner ~= e.player or not owner.present
        or (e.screen == "meeting" and game.rules.machines > 1 and machine ~= "catapult") then return end
    r.handled = true
    local text, facts = T.machine_upgrades, {hero = hero.name, machine = name(machine, 1)}
    local away = M.away[machine]
    if ui:ask(heading .. "\n\n" .. (if away:on(hero) then text.deploy(facts) else text.leave(facts)), picture) then
        away:mark(hero, not away:on(hero))
    end
end

-- Ctrl with a click on a machine of the hero screen gives it up.
local function discard(e: E.Clicked, r: E.ClickedResult)
    local hero = e.hero
    local machine, equipped = clicked(e)
    if not hero or not machine or not equipped or machine == "catapult" then return end
    local owner, unit = hero.owner, M.creatures[machine]
    if not owner or owner ~= e.player or not owner.present then return end
    r.handled = true
    local item = G.name("artifact", items[machine])
    if ui:ask(T.machine_capture.discard({item = item, quantity = hero:machines(unit)}), {C.picture.artifact, items[machine]}) then
        hero:setMachines(unit, 0)
        ui:refresh()
    end
end

-- With counted machines the right button tells how many there are.
local function count(e: E.Clicked, r: E.ClickedResult)
    local hero = e.hero
    local machine = clicked(e)
    if not hero or not machine or machine == "catapult" then return end
    r.handled = true
    local unit = M.creatures[machine]
    local number = hero:machines(unit)
    ui:popup(T.machine_stock.inventory({count = number, hero = hero.name, machine = name(machine, number)}),
        {C.picture.monster, unit + 65536 * math.min(number, 32767)})
end

-- The button of the quest log on the map lists them all.
local function list(e: E.Clicked, r: E.ClickedResult)
    local hero = e.hero
    if not hero then return end
    r.handled = true
    local pictures: {number}, captions: {string} = {}, {}
    for i = 1, 3 do
        table.insert(pictures, C.picture.artifact)
        table.insert(pictures, items[machines[i]])
        table.insert(captions, tostring(hero:machines(M.creatures[machines[i]])))
    end
    ui:popup(T.machine_stock.title({hero = hero.name}), pictures, captions)
end

-- ------------------------------------------------------------ in a battle

local function hint(e: E.Describing, r: E.DescribingResult)
    local battle = game.battle
    local stack = if battle then battle:at(e.slot) else nil
    local hero = if stack then stack.owner else nil
    local machine = if stack then M.kinds[stack.creature] else nil
    if not battle or not stack or not hero or not machine
        or (machine == "catapult" and (battle.fort > C.fort.none or not battle.machines)) then return end
    r.text ..= " " .. title(hero, machine, stack.count)
end

-- The window of a machine tells what its level means. A cart gives back no
-- more than the spell points that the hero had at the beginning.
local function describe(e: E.BattleSetup, _: E.BattleSetupResult)
    local battle = e.battle
    if battle.quick then return end
    for side = C.side.attacker, C.side.defender do
        local hero = battle:hero(side)
        for _, stack in ipairs(if hero then battle:stacks(side) else {}) do
            local machine = M.kinds[stack.creature]
            if not hero or not machine or not stack.alive or (machine == "catapult" and battle.fort > C.fort.none) then continue end
            local usual = if machine == "catapult" then "" else stack.powers
            local text = (if usual == "" then "" else usual .. "\n") .. strength(hero, machine)
            if machine == "cart" then
                text ..= " " .. T.machine_upgrades.manaLimit({mana = math.min(hero.mana, hero.maxMana)})
            end
            stack.powers = text
        end
    end
end

return table.freeze({
    card = card, manage = manage, discard = discard, count = count, list = list, hint = hint, describe = describe,
})
