--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local N = require("../api/numbers")
local State = require("../api/state")
local W = require("../api/world")
local chest = require("./new_chests")
local journal = require("./cave_journal")
local words = require("../api/text").trapped_chests

-- What lies in the chest. Every chest holds materials too, if the map bans its
-- artifacts or the visitor has no troops to train.
export type Filling = number
local filling = table.freeze({nothing = 0, trappedArtifacts = 1, upgrade = 2, materials = 3})
local gold, picture = C.resource.gold, C.picture
local rare = table.freeze({C.resource.mercury, C.resource.sulfur, C.resource.crystal, C.resource.gems})

local kind = State.object("trapped_chests.kind") :: State.Saved<W.Object, Filling>
local size = State.object("trapped_chests.size")
local material = State.object("trapped_chests.material") :: State.Saved<W.Object, C.Resource>
local lesson = State.object("trapped_chests.lesson") :: State.Saved<W.Object, C.Primary>
local trap = State.object("trapped_chests.trap")
-- A treasure and a minor artifact, 0 for none.
local prizes: {State.Saved<W.Object, C.Item>} =
    {State.object("trapped_chests.first"), State.object("trapped_chests.second")}

-- The curses that wait for a hero's next battle, a bit for each.
local curses = State.hero("trapped_chests.curses")
local spells = table.freeze({C.spell.disease, C.spell.poison, C.spell.weakness, C.spell.muckAndMire})
local conditions = {words.disease, words.poison, words.weakness, words.slow}

local function begin(_: E.MapPrepared, _: E.MapPreparedResult)
    for _, place in ipairs(chest.all(C.chest.trapped)) do
        local trapChance = G.measure("chance", 0)
        local training = trapChance + (10000 - trapChance) * 3 // 5
        local roll = G.roll(1, 10000)
        local content = if roll <= trapChance then filling.trappedArtifacts
            elseif roll <= training then filling.upgrade else filling.materials
        kind:set(place, content)
        if content == filling.trappedArtifacts then
            trap:set(place, G.roll(0, 3))
            for quality, prize in ipairs(prizes) do
                local id = W.game:drawArtifact(quality)
                local artifact = if id then W.game:artifact(id) else nil
                if id and artifact and artifact.quality == quality then prize:set(place, id) end
            end
        end
        local bonus = G.roll(1, 100)
        local amount = if bonus <= 2 then 6 elseif bonus <= 9 then 5 else G.roll(2, 4)
        size:set(place, amount)
        material:set(place, rare[1 + G.roll(0, 3)])
        -- Four materials come with Attack or Spell Power.
        lesson:set(place, if amount <= 2 then C.primary.knowledge elseif amount == 3 then C.primary.defense
            elseif amount == 4 then 2 * G.roll(0, 1) else G.roll(C.primary.attack, C.primary.knowledge))
    end
end

-- Nothing if the chest has no artifacts, else whether it is open now.
local function spring(hero: W.Hero, place: W.Object, human: boolean): boolean?
    local first, second = prizes[1]:get(place), prizes[2]:get(place)
    if first == 0 or second == 0 then return nil end
    if hero.packRoom < 2 then
        if human then W.ui:message(words.full()) end
        return false
    end
    local text = words.disarmed()
    if hero:skill(C.skill.luck) < C.mastery.expert and hero:skill(C.skill.intelligence) < C.mastery.expert then
        local effect = trap:get(place)
        curses:set(hero, bit32.bor(curses:get(hero), bit32.lshift(1, effect)))
        text = words.curse({condition = conditions[effect + 1]()})
    end
    if human then W.ui:message(text, {picture.artifact, first, picture.artifact, second}) end
    hero:equip(first)
    hero:equip(second)
    return true
end

-- The dearest training that the gold in the chest pays for.
local function pupil(hero: W.Hero, budget: number): (W.Troop?, W.Creature?, number)
    local troop: W.Troop? = nil
    local better: W.Creature? = nil
    local best = 0
    for _, one in ipairs(hero.army.troops) do
        local creature = W.game:creature(one.creature)
        local next = if creature then creature.upgrade else nil
        if not creature or not next or next.id == creature.id then continue end
        local cost = (next:cost(gold) - creature:cost(gold)) * one.count
        if cost > best and cost <= budget then troop, better, best = one, next, cost end
    end
    return troop, better, best
end

-- What the visitor chooses, for the hero or the troops.
export type Benefit = number
local benefit = table.freeze({goods = 1, training = 2})

-- Nothing without troops to train, else whether the chest is open now.
local function train(hero: W.Hero, owner: W.Player, human: boolean, amount: number): boolean?
    local coins = G.measure("reward", 0, {rank = amount})
    local troop, better, cost = pupil(hero, G.measure("limit", coins))
    if not troop or not better then return nil end
    local choice: Benefit? = if cost >= coins then benefit.training else benefit.goods
    if human then
        choice = W.ui:choose(words.upgrade({
            troops = tostring(troop.count) .. " " .. G.name(if troop.count == 1 then "unit" else "units", troop.creature),
            upgrade = G.name(if troop.count == 1 then "unit" else "units", better.id),
        }), {gold, coins, picture.monster, better.id}, true)
    end
    if not choice then return false end
    if choice == benefit.goods then journal.pay(owner, gold, coins) else troop:become(better.id) end
    return true
end

local function supply(hero: W.Hero, owner: W.Player, human: boolean, place: W.Object, amount: number): boolean
    local resource, stat = material:get(place), lesson:get(place)
    local increase: C.Amount = if amount >= 5 then 2 else 1
    if hero:primaryRoom(stat) < increase then
        if human then W.ui:message(words.cache(), {resource, 2 * amount}) end
        journal.pay(owner, resource, 2 * amount)
        return true
    end
    local choice: Benefit? = if hero.level >= 5 then benefit.training else benefit.goods
    if human then
        choice = W.ui:choose(words.lesson(), {resource, 2 * amount, N.statPicture(stat), increase}, true)
    end
    if not choice then return false end
    if choice == benefit.goods then journal.pay(owner, resource, 2 * amount) else hero:improve(stat, increase) end
    return true
end

local function visit(e: E.Visiting, r: E.VisitingResult)
    local hero, place, owner = chest.visitor(e, C.chest.trapped)
    if not hero or not place or not owner then return end
    r.handled = true
    local content = kind:get(place)
    if content == filling.nothing then return end
    local amount = size:get(place) * (if journal.mastered(hero, journal.discipline.wealth) then 2 else 1)
    local open: boolean? = nil
    if content == filling.trappedArtifacts then open = spring(hero, place, e.human)
    elseif content == filling.upgrade then open = train(hero, owner, e.human, amount) end
    if open == nil then open = supply(hero, owner, e.human, place, amount) end
    if open then
        kind:set(place, filling.nothing)
        chest.empty(place, e.human)
    end
end

local function curse(e: E.BattleSetup, _: E.BattleSetupResult)
    for side = 0, 1 do
        local hero = e.battle:hero(side)
        local mask = if hero and hero.owner then curses:get(hero) else 0
        if mask == 0 then continue end
        for _, stack in ipairs(e.battle:stacks(side)) do
            -- Machines and towers do not breathe.
            if not stack.alive or stack:is(C.trait.catapult) then continue end
            for i, spell in ipairs(spells) do
                if bit32.btest(mask, bit32.lshift(1, i - 1)) then stack:affect(spell, 255, C.mastery.basic) end
            end
        end
    end
end

-- The battle ends what the chest had in store.
local function recover(e: E.HeroFought, _: E.HeroFoughtResult)
    if curses:on(e.hero) then curses:set(e.hero, 0) end
end

return table.freeze({begin = begin, visit = visit, curse = curse, recover = recover})
