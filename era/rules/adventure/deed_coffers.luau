--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local N = require("../api/numbers")
local State = require("../api/state")
local W = require("../api/world")
local chest = require("./new_chests")
local journal = require("./cave_journal")
local words = require("../api/text").deed_chests

-- What lies in the chest.
export type Filling = number
local filling = table.freeze({nothing = 0, deed = 1, tomes = 2, scroll = 3})
local gold, picture = C.resource.gold, C.picture

-- What lies in the chest, and the square of the mine that a deed names,
-- counted from 1. One number decides about the tomes and the
-- level of the scroll. A spell waits for each level, 0 for none.
local kind = State.object("deed_chests.kind") :: State.Saved<W.Object, Filling>
local claim = State.object("deed_chests.mine") :: State.Saved<W.Object, C.Saved>
local seed = State.object("deed_chests.seed")
local coins = State.object("deed_chests.gold")
local spells: {State.Saved<W.Object, C.Spell>} = {}
for level = 1, 5 do spells[level] = State.object("deed_chests.spell" .. tostring(level)) end

-- Nobody owns the mine and nobody holds it.
local function vacant(mine: W.Object): boolean
    local guards = mine.guards
    return mine.owner == nil and mine.resource >= 0 and (not guards or #guards.troops == 0)
end

local function begin(_: E.MapPrepared, _: E.MapPreparedResult)
    local mines: {W.Object} = {}
    for _, mine in ipairs(W.game:objects(C.object.mine)) do
        if vacant(mine) then table.insert(mines, mine) end
    end
    local shelf: {{C.Spell}} = {{}, {}, {}, {}, {}}
    for id = 0, C.spell.lastCombatSpell do
        local spell = W.game:spell(id)
        if spell and spell.sold and id ~= C.spell.titansLightningBolt and shelf[spell.level] then
            table.insert(shelf[spell.level], id)
        end
    end
    for _, place in ipairs(chest.all(C.chest.deed)) do
        local chance = G.measure("chance", 0)
        local books = chance + (10000 - chance) // 2
        local roll = G.roll(1, 10000)
        local content = if roll <= chance and #mines > 0 then filling.deed
            elseif roll <= books then filling.tomes else filling.scroll
        kind:set(place, content)
        if content == filling.deed then claim:set(place, mines[G.roll(1, #mines)].id + 1) end
        seed:set(place, G.roll(1, 65535))
        for level, list in ipairs(shelf) do
            if #list > 0 then spells[level]:set(place, list[G.roll(1, #list)]) end
        end
        -- A master of Wealth doubles this.
        coins:set(place, G.measure("reward", 100 * G.roll(0, 6), {high = 2147483647 // 2}))
    end
end

-- A deed is good for its own mine alone. If that has changed hands, or would
-- be the last that the player lacks, the chest holds something else.
local function estate(owner: W.Player, id: number): W.Object?
    local found: W.Object? = nil
    local others = 0
    for _, mine in ipairs(W.game:objects(C.object.mine)) do
        local lord = mine.owner
        if mine.resource >= 0 and not (lord and lord.color == owner.color) then others += 1 end
        if mine.id == id and vacant(mine) then found = mine end
    end
    return if others >= 2 then found else nil
end

-- The skills that a tome could raise. War machine skills that share a place
-- take turns.
local function subjects(hero: W.Hero): {number}
    local list: {number} = {}
    for _, id in ipairs(hero.skillOrder) do
        local rank = hero:skill(id)
        if rank >= C.mastery.basic and rank < C.mastery.expert then table.insert(list, id) end
    end
    table.sort(list)
    return list
end

-- Nothing if there are no two skills to choose from, else whether the chest
-- is open now.
local function study(hero: W.Hero, human: boolean, number: number): boolean?
    local skills = subjects(hero)
    local count = #skills
    if count < 2 then return nil end
    local first = number % count
    local second = (first + 1 + (number // count) % (count - 1)) % count
    local pair = {skills[1 + first], skills[1 + second]}
    local choice: number? = if hero:skill(pair[2]) > hero:skill(pair[1]) then 2 else 1
    if human then
        local lines: {string} = {}
        local pictures: {number} = {}
        for i, id in ipairs(pair) do
            local rank, name = hero:skill(id), G.name("skill", id)
            lines[i] = if rank == C.mastery.basic then words.advanced({skill = name}) else words.expert({skill = name})
            table.insert(pictures, picture.secondarySkill)
            table.insert(pictures, N.skillPicture(id, rank + 1))
        end
        choice = W.ui:choose(words.chooseTome({first = lines[1], second = lines[2]}), pictures, true)
    end
    if not choice then return false end
    local id = pair[choice]
    hero:setSkill(id, hero:skill(id) + 1)
    if human then W.ui:message(words.studied({skill = G.name("skill", id)})) end
    return true
end

-- What the hero takes from a chest with a scroll.
export type Boon = number
local boon = table.freeze({scroll = 1, spellPoints = 2})

local function read(hero: W.Hero, owner: W.Player, human: boolean, place: W.Object): boolean
    local number = seed:get(place)
    local chance = 1 + number % 10 + hero.level % 5
    local bonus = if chance >= 14 then 2 elseif chance >= 10 then 1 else 0
    local tier = math.clamp(hero.level // 10 + 1 + bonus, 1, 5)
    local amount = coins:get(place) * (if journal.mastered(hero, journal.discipline.wealth) then 2 else 1)
    local mana = G.measure("power", 0, {level = tier, high = 32767})
    -- The spell points are those of the full tier even if no scroll of it is there.
    local rank = tier
    local found: W.Spell? = nil
    while rank > 0 and not found do
        local id = spells[rank]:get(place)
        local spell = if id > 0 then W.game:spell(id) else nil
        if spell and spell.sold then found = spell else rank -= 1 end
    end
    if not found or hero.packRoom < 1 then
        if human then
            W.ui:message(words.gainMana({gold = amount, mana = mana}), {gold, amount, picture.mana, mana})
        end
        journal.pay(owner, gold, amount)
        hero.mana = math.min(32767, hero.mana + mana)
        return true
    end
    local choice: Boon? = boon.scroll
    if human then
        choice = W.ui:choose(words.chooseScroll({gold = amount, spell = found.name, mana = mana}),
            {picture.spell, found.id, picture.mana, mana}, true)
    end
    if not choice then return false end
    journal.pay(owner, gold, amount)
    if choice == boon.scroll then hero:giveScroll(found.id) else hero.mana = math.min(32767, hero.mana + mana) end
    return true
end

local function visit(e: E.Visiting, r: E.VisitingResult)
    local hero, place, owner = chest.visitor(e, C.chest.deed)
    if not hero or not place or not owner then return end
    r.handled = true
    local content = kind:get(place)
    if content == filling.nothing then return end
    local open: boolean? = nil
    local mine = if content == filling.deed then estate(owner, claim:get(place) - 1) else nil
    if mine then
        if e.human then W.ui:message(words.claim({mine = mine.name}), {mine.resource, mine.yield}) end
        mine:claim(owner)
        if e.human then W.ui:look(mine.square, 1000) end
        open = true
    elseif content ~= filling.scroll then
        open = study(hero, e.human, seed:get(place))
    end
    if open == nil then open = read(hero, owner, e.human, place) end
    if open then
        kind:set(place, filling.nothing)
        chest.empty(place, e.human)
    end
end

return table.freeze({begin = begin, visit = visit})
