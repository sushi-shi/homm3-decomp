--!strict
-- Orders for spies, behind a click on the Scouting of a hero:
--
--     no spy -> waits -> on the way -> in a town -> waits
--                 ^                      | caught
--                 +---- next level <-----+
local C = require("../api/catalog")
local E = require("../api/events")
local T = require("../api/text")
local W = require("../api/world")
local Spy = require("./spy_operations")
local game, ui, words = W.game, W.ui, T.espionage
local scouting = C.skill.scouting

local function train(e: E.LevelGained, _: E.LevelGainedResult)
    local hero = e.hero
    if hero and hero:skill(scouting) > C.mastery.none then Spy.trained:mark(hero, true) end
end

local function left(e: E.HeroLeft, _: E.HeroLeftResult)
    if e.hero and not e.fled then Spy.forget(e.hero) end
end

local function recall(hero: W.Hero)
    Spy.place:set(hero, C.saved.none)
    Spy.guards:set(hero, C.flag.no)
end

-- A guard has no business in a town that his side has lost.
local function fallen(e: E.TownCaptured, _: E.TownCapturedResult)
    local guard = if e.town then Spy.guardian(e.town) else nil
    if guard then recall(guard) end
end

type Row = {read label: string, read run: () -> ()}

-- The last row does nothing and is marked at first.
local function menu(question: string, rows: {Row})
    local labels: {string} = {}
    for _, row in ipairs(rows) do table.insert(labels, row.label) end
    table.insert(labels, words.cancel())
    local row = rows[ui:radio(question, labels, #labels) or 0]
    if row then row.run() end
end

-- A line without the spaces around it, nothing if that is all.
local function line(text: string, title: string): string?
    local answer = ui:input(text, title, 63)
    if not answer then return nil end
    local first, last = 1, #answer
    while first <= last and string.byte(answer, first) <= 32 do first += 1 end
    while last >= first and string.byte(answer, last) <= 32 do last -= 1 end
    return if last < first then nil else string.lower(string.sub(answer, first, last))
end

-- Of towns with the same name the first on the map counts. Only towns that the
-- player may know of are looked at.
local function townNamed(owner: W.Player, name: string): W.Town?
    local found: W.Town? = nil
    for _, town in ipairs(game.towns) do
        local lord = town.owner
        local known = lord == owner or (owner:sees(town.square) and not (lord and owner:allied(lord)))
        if known and string.lower(town.name) == name and (not found or town.square.id < found.square.id) then
            found = town
        end
    end
    return found
end

local function post(hero: W.Hero, owner: W.Player, guard: boolean)
    local name = line(if guard then words.whichTown() else words.whichTarget(), words.townName())
    if not name then return end
    local town = townNamed(owner, name)
    if not town or (town.owner == owner) ~= guard or (guard and Spy.guardian(town)) then
        ui:message(if guard then words.invalidPost() else words.invalidTarget())
        return
    end
    Spy.place:set(hero, town.id + 1)
    Spy.guards:mark(hero, guard)
    Spy.departed:set(hero, game.day)
    local days = Spy.travel(guard)
    ui:message(if days == 1 then words.arriveTomorrow({town = town.name})
        else words.arriveLater({days = days, town = town.name}))
end

local function spellNamed(name: string): W.Spell?
    for id = C.spell.first, C.spell.summonAirElemental do
        local spell = game:spell(id)
        if spell and id ~= C.spell.titansLightningBolt and string.lower(spell.name) == name then return spell end
    end
    return nil
end

local function copyScroll(hero: W.Hero, town: W.Town)
    local name = line(words.whichSpell(), words.spellName())
    if not name then return end
    local spell = spellNamed(name)
    if not spell then ui:message(words.unknownSpell())
    elseif hero.packRoom < 1 and not hero:canWear(C.item.spellScroll) then ui:message(words.noRoom())
    else
        Spy.carryOut(hero, town, "scroll", spell.id)
        ui:refresh()
    end
end

local function theft(hero: W.Hero, town: W.Town)
    local rows: {Row} = {}
    for id: C.Resource = C.resource.first, C.resource.mithril do
        table.insert(rows, {label = Spy.resource(id), run = function() Spy.carryOut(hero, town, "resource", id) end})
    end
    table.insert(rows, {label = words.scroll(), run = function() copyScroll(hero, town) end})
    menu(words.whichGoods(), rows)
end

local function raid(hero: W.Hero, town: W.Town)
    local rows: {Row} = {}
    for level: C.Amount = 0, 6 do
        table.insert(rows, {label = words.level({level = level + 1}),
            run = function() Spy.carryOut(hero, town, "dwelling", level) end})
    end
    menu(words.whichDwelling(), rows)
end

local function missions(hero: W.Hero, town: W.Town)
    local rank = hero:skill(scouting)
    local rows: {Row} = {{label = words.withdraw(), run = function()
        recall(hero)
        ui:message(words.withdrawn({town = town.name}))
    end}}
    local function add(label: string, run: () -> ()) table.insert(rows, {label = label, run = run}) end
    local function job(what: Spy.Job): () -> ()
        return function() Spy.carryOut(hero, town, what, Spy.aim.none) end
    end
    if not Spy.guards:on(hero) then
        add(words.requestReport(), job("report"))
        if town.owner then add(words.steal(), function() theft(hero, town) end) end
        if rank >= C.mastery.advanced then add(words.sabotage(), job("sabotage")) end
        if rank >= C.mastery.expert then
            add(words.attackGarrison(), job("garrison"))
            add(words.attackDwelling(), function() raid(hero, town) end)
        end
    end
    menu(words.operations({count = Spy.successes:get(hero), town = town.name}), rows)
end

local function orders(e: E.Clicked, r: E.ClickedResult)
    local hero = e.hero
    local owner = if hero then hero.owner else nil
    if e.slot ~= scouting or not hero or not owner or owner ~= e.player or ui.held >= C.item.first then return end
    r.handled = true
    if not Spy.trained:on(hero) then
        ui:message(words.recruit())
        return
    end
    local town = game:town(Spy.place:get(hero) - 1)
    if town and Spy.guards:on(hero) and town.owner ~= owner then
        recall(hero)
        town = nil
    end
    if not town then
        local rows: {Row} = {{label = words.infiltrate(), run = function() post(hero, owner, false) end}}
        if hero:skill(scouting) >= C.mastery.expert then
            table.insert(rows, {label = words.protect(), run = function() post(hero, owner, true) end})
        end
        menu(words.post(), rows)
        return
    end
    local guard, lord = Spy.guards:on(hero), town.owner
    local days = Spy.travel(guard) - Spy.waited(hero)
    if days > 0 then ui:message(words.enRoute({days = days, town = town.name}))
    elseif not guard and lord and (lord == owner or owner:allied(lord)) then
        recall(hero)
        ui:message(words.friendly({town = town.name}))
    else missions(hero, town) end
end

return table.freeze({train = train, left = left, fallen = fallen, orders = orders})
