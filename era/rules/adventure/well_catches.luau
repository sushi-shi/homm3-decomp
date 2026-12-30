--!strict
local C = require("../api/catalog")
local Combat = require("../api/combat")
local E = require("../api/events")
local G = require("../api/game")
local Site = require("../api/site")
local State = require("../api/state")
local W = require("../api/world")
local words = require("../api/text").fishing_well

local gold, mithril = C.resource.gold, C.resource.mithril
local item, creature, picture = C.item, C.creature, C.picture
local largest = 2147483647

-- What the chest of a well holds.
export type Content = number
local content = table.freeze({
    reinforcements = 1, gold = 2, resources = 3, artifact = 4, retraining = 5, trap = 6, scroll = 7,
})
-- What a well holds is drawn once, when the map begins. Numbers that can be
-- missing are kept one higher.
local hoard = State.object("fishing_well.hoard") :: State.Saved<W.Object, Content>
local unlucky = State.object("fishing_well.place")
local lore = State.object("fishing_well.lore") :: State.Saved<W.Object, C.Saved>
local relic = State.object("fishing_well.artifact") :: State.Saved<W.Object, C.Saved>
local parchment = State.object("fishing_well.scroll") :: State.Saved<W.Object, C.Saved>
local quantity = State.object("fishing_well.quantity") :: State.Saved<W.Object, C.Amount>
local material = State.object("fishing_well.resource") :: State.Saved<W.Object, C.Resource>
local severity = State.object("fishing_well.severity")

-- Every well has its own catches for a month. `left` has a bit for each one
-- that is still in the water, `pending` names the one on the line.
type Catch = "oddity" | "beast" | "chest" | "tunnel"
local catches: {Catch} = {"oddity", "beast", "chest", "tunnel"}
-- What is in the water at first. Only the wells of a generated map have a tunnel.
export type Stock = number
local stock = table.freeze({fixedMap = 7, randomMap = 15})
local month = State.object("fishing_well.month")
local left = State.object("fishing_well.left") :: State.Saved<W.Object, Stock>
local pending = State.object("fishing_well.pending") :: State.Saved<W.Object, C.Row>

local function thisMonth(): number
    return (W.game.day - 1) // 28 + 1
end

local function pick(list: {number}): number
    return if #list == 0 then creature.none else list[1 + G.roll(0, #list - 1)]
end

local function wells(kind: C.Object): {W.Object}
    local list: {W.Object} = {}
    for _, one in ipairs(W.game:objects(kind)) do
        if one.site ~= C.object.pyramid or one.variant == C.landmark.well then table.insert(list, one) end
    end
    return list
end

local function begin(_: E.MapPrepared, _: E.MapPreparedResult)
    local spells: {number} = {}
    local gear: {number} = {}
    for id = 0, C.spell.lastCombatSpell do
        local one = W.game:spell(id)
        if one and one.sold then table.insert(spells, id) end
    end
    for id = item.centaursAxe, item.barbarianLordsAxeOfFerocity do
        local one = W.game:artifact(id)
        if one and not one.banned and not one.disabled and id ~= item.artifactLock and id ~= item.highlightedSlot then
            table.insert(gear, id)
        end
    end
    for _, kind in ipairs({C.object.magicWell, C.object.pyramid}) do
        for _, well in ipairs(wells(kind)) do
            hoard:set(well, G.roll(content.reinforcements, content.scroll))
            unlucky:set(well, G.roll(0, 6))
            lore:set(well, 1 + pick(spells))
            relic:set(well, 1 + pick(gear))
            parchment:set(well, 1 + pick(spells))
            quantity:set(well, G.roll(3, 8))
            material:set(well, G.roll(C.resource.wood, C.resource.gold))
            severity:set(well, G.roll(1, 3))
        end
    end
end

local original: {[C.Creature]: C.Creature} = {
    [creature.iceElemental] = creature.waterElemental,
    [creature.magmaElemental] = creature.earthElemental,
    [creature.stormElemental] = creature.airElemental,
    [creature.energyElemental] = creature.fireElemental,
    [creature.enchanter] = creature.archMage,
    [creature.sharpshooter] = creature.grandElf,
    [creature.arcticSharpshooter] = creature.sharpshooter,
    [creature.lavaSharpshooter] = creature.sharpshooter,
    [creature.gorynych] = creature.chaosHydra,
    [creature.warZealot] = creature.zealot,
    [creature.santaGremlin] = creature.masterGremlin,
    [creature.sacredPhoenix] = creature.phoenix,
}

-- The upgraded creatures of the game have odd numbers, each behind its basic
-- form. Two elementals have such a number without being one.
local function upgraded(unit: C.Creature): boolean
    return unit > 0 and unit < creature.azureDragon and unit % 2 == 1
        and unit ~= creature.earthElemental and unit ~= creature.waterElemental
end

local function beforeUpgrade(unit: C.Creature): C.Creature
    if original[unit] then return original[unit] end
    if unit >= creature.supremeArchangel and unit < creature.sacredPhoenix then
        return creature.archangel + (unit - creature.supremeArchangel) * 14
    end
    if upgraded(unit) then
        return unit - 1
    end
    return creature.none
end

local function count(number: number, unit: C.Creature): string
    return G.name(if number == 1 then "unit" else "units", unit)
end

-- The place in the army that this well always touches.
local function victim(hero: W.Hero, well: W.Object): W.Troop?
    for _, troop in ipairs(hero.army.troops) do
        if troop.slot == 1 + unlucky:get(well) then return troop end
    end
    return nil
end

local function collect(owner: W.Player, resource: C.Resource, amount: number): number
    local gain = math.min(amount, largest - math.max(0, owner:resource(resource)))
    owner:give(resource, gain)
    return gain
end

-- What hangs on the line. The junk goes by the list below, and where nothing
-- comes of a catch there is a bowl as well.
export type Curiosity = number
local curiosity = table.freeze({
    junk = 0, lastJunk = 17, tent = 18, supper = 19, bowl = 20, lostGold = 21, storm = 22, secondBowl = 23,
    spell = 24, gnome = 25, lastGnome = 27, passenger = 28, lastPassenger = 30,
})
local finds = {
    "a soggy sandwich", "a single boot", "a rusty sword", "a lamb chop", "a fistful of mud",
    "a mossy stone", "a tiny trout", "a bucket with no bottom", "a mermaid's comb",
    "another fishing line", "a worm", "a bottle full of echoes", "a dragon's scale",
    "a sun hat", "an anchor", "an angry duck", "a lost cork", "an electric eel",
}

local function gnome(hero: W.Hero, owner: W.Player, troop: W.Troop?)
    local ui = W.ui
    local unit = if troop then W.game:creature(troop.creature) else nil
    local bid = 0
    if troop and unit and troop.free and #hero.army.troops > 1 and unit:cost(gold) > 0 then
        bid = G.measure("reward", math.min(largest, troop.count * unit:cost(gold)),
            {high = largest - math.max(0, owner:resource(gold))})
    end
    if not troop or not unit or bid == 0 then
        ui:message(words.noOffer())
        return
    end
    if not ui:ask(words.sellTroops({count = troop.count, gold = bid, troops = count(troop.count, unit.id)})) then return end
    troop.count = 0
    owner:give(gold, bid)
    ui:refresh()
    ui:message(words.sold())
end

local function oddity(hero: W.Hero, well: W.Object, owner: W.Player)
    local ui = W.ui
    local kind: Curiosity = G.roll(curiosity.junk, curiosity.lastPassenger)
    local spell = lore:get(well) - 1
    local magic = if spell >= 0 then W.game:spell(spell) else nil
    if kind < #finds then
        ui:message(words.caught({catchName = finds[kind + 1]}))
    elseif kind == curiosity.tent and hero:machines(creature.firstAidTent) == 0 then
        hero:equip(item.firstAidTent)
        ui:message(words.tent())
    elseif kind == curiosity.lostGold then
        local loss = math.min(G.roll(2, 10), math.max(0, owner:resource(gold)))
        owner:take(gold, loss)
        ui:refresh()
        ui:message(words.lostGold({gold = loss}))
    elseif kind == curiosity.supper then
        hero.moraleBonus = math.min(127, hero.moraleBonus + 1)
        ui:message(words.supper())
    elseif kind == curiosity.storm then
        hero.moraleBonus = math.max(-128, hero.moraleBonus - 1)
        ui:message(words.storm())
    elseif kind == curiosity.spell and magic and magic.sold and hero.book and not hero:knows(spell) then
        hero:teach(spell)
        ui:message(words.learnSpell({spell = G.name("spell", spell)}), {picture.spell, spell})
    elseif kind >= curiosity.gnome and kind <= curiosity.lastGnome then
        gnome(hero, owner, victim(hero, well))
    elseif kind >= curiosity.passenger then
        local passengers: {number} = {}
        for id = 0, creature.troll do
            local one = W.game:creature(id)
            if one and one.health > 0 and not Combat.neutralDragon(id) then
                table.insert(passengers, id)
            end
        end
        local unit = pick(passengers)
        if unit < 0 then return end
        ui:message(words.passenger())
        if not hero.army:add(unit, 1) then hero:offerTroops(unit, 1) end
    else
        ui:message(words.bowl())
    end
end

local function chest(hero: W.Hero, well: W.Object, owner: W.Player)
    local ui = W.ui
    if not ui:ask(words.openChest()) then return end
    local kind = hoard:get(well)
    local troop = victim(hero, well)
    local base = if troop then beforeUpgrade(troop.creature) else creature.none
    if kind == content.retraining and base < 0 then kind = content.trap end
    local id, scroll, amount: C.Amount = relic:get(well) - 1, parchment:get(well) - 1, math.max(3, quantity:get(well))
    local magic = if scroll >= 0 then W.game:spell(scroll) else nil
    if kind == content.reinforcements and troop and troop.count < largest then
        local more = G.measure("growth", troop.count, {low = troop.count}) - troop.count
        if more == 0 then return end
        troop.count += more
        ui:message(words.reinforcements({count = more, troops = count(more, troop.creature)}))
    elseif kind == content.resources then
        local currency = material:get(well)
        if currency == gold then currency = if G.enabled("mithril") then mithril else C.resource.gems end
        local gain = collect(owner, currency, amount)
        ui:refresh()
        ui:message(words.resources(), {currency, gain})
    elseif kind == content.artifact and id >= 0 and hero:equip(id) then
        ui:message(words.artifact({artifact = G.name("artifact", id)}), {picture.artifact, id})
    elseif kind == content.retraining and troop then
        local unit = troop.creature
        for _, other in ipairs(hero.army.troops) do
            if other.creature == unit and other.free then hero.army:set(other.slot, base, other.count) end
        end
        ui:message(words.retrained({troops = G.name("units", unit), untrained = G.name("units", base)}))
    elseif kind == content.trap then
        local size = if troop then troop.count else 0
        local vulnerable = if #hero.army.troops > 1 then size else size - 1
        local loss = math.min(vulnerable, math.max(1, size // 10) * severity:get(well))
        if not troop or loss <= 0 then
            ui:message(words.trapMiss())
            return
        end
        local unit = troop.creature
        troop.count -= loss
        ui:message(words.trapHit({count = loss, troops = count(loss, unit)}))
    elseif kind == content.scroll and magic and magic.sold and hero:giveScroll(scroll) then
        ui:message(words.scroll({spell = G.name("spell", scroll)}), {picture.spell, scroll})
    else
        local gain = collect(owner, gold, amount * 100)
        ui:refresh()
        ui:message(words.recoverGold({gold = gain}))
    end
end

-- A dead end of the tunnel has a treasure and its guardian.
local function deadEnd(hero: W.Hero, owner: W.Player)
    local expanded = W.game:creature(creature.supremeArchangel) ~= nil
    local unit = if expanded then G.roll(creature.supremeArchangel, creature.sacredPhoenix) else creature.blackDragon
    local mineral: C.Resource, spoils: C.Amount, coins: C.Amount =
        G.roll(C.resource.wood, C.resource.gems), G.roll(4, 8), G.roll(2000, 4000)
    if not W.ui:ask(words.challenge({guardian = G.name("unit", unit)})) or not hero:fight(unit, 1) then return end
    local stones, money = collect(owner, mineral, spoils), collect(owner, gold, coins)
    W.ui:refresh()
    W.ui:message(words.hoard(), {mineral, stones, gold, money})
end

local function tunnel(hero: W.Hero, well: W.Object, owner: W.Player)
    if not W.ui:ask(words.dive()) then return end
    -- A covered well or the tunnel's own mouth is a dead end.
    local mouths = if unlucky:get(well) > 1 then {} else wells(C.object.magicWell)
    local mouth = if #mouths > 0 then mouths[1 + G.roll(0, #mouths - 1)] else nil
    local square = if mouth and mouth.kind == C.object.magicWell and mouth.square ~= well.square
        then mouth.square else nil
    if square then
        W.ui:sound("telptout.wav")
        if hero:teleport(square) then
            W.ui:message(words.current())
            return
        end
    end
    deadEnd(hero, owner)
end

local function fight(hero: W.Hero, well: W.Object, owner: W.Player)
    local won = hero:fight(creature.waterElemental, 8)
    pending:set(well, 0)
    if won then collect(owner, gold, 1200) end
end

-- A catch is on the line until the hero has dealt with it, so leaving the
-- game in between cannot draw another one.
local function land(hero: W.Hero, well: W.Object, owner: W.Player)
    local catch = catches[pending:get(well)]
    if catch == "beast" then
        fight(hero, well, owner)
        return
    end
    pending:set(well, 0)
    if catch == "oddity" then oddity(hero, well, owner)
    elseif catch == "chest" then chest(hero, well, owner)
    elseif catch == "tunnel" then tunnel(hero, well, owner) end
end

local function visit(hero: W.Hero, well: W.Object, owner: W.Player): boolean
    if not owner.human then return false end
    local ui = W.ui
    if month:get(well) ~= thisMonth() then
        month:set(well, thisMonth())
        left:set(well, if W.game.generated then stock.randomMap else stock.fixedMap)
        pending:set(well, 0)
    end
    if pending:get(well) == 0 then
        if hero.movement <= 0 then
            ui:message(words.noMovement())
            return true
        end
        if not ui:ask(words.castLine()) then return true end
        local deck: {number} = {}
        for i = 1, #catches do
            if bit32.btest(left:get(well), bit32.lshift(1, i - 1)) then table.insert(deck, i) end
        end
        if #deck == 0 then
            ui:message(words.emptyWell())
            return true
        end
        local drawn = deck[G.roll(1, #deck)]
        left:set(well, bit32.bxor(left:get(well), bit32.lshift(1, drawn - 1)))
        pending:set(well, drawn)
        hero.movement -= math.min(5000, hero.movement)
    end
    land(hero, well, owner)
    return true
end

local site = Site.define("fishing_well", {{
    subtype = C.landmark.well, also = C.object.magicWell, shared = {first = false, hint = true},
    name = words.name, visit = visit,
    hint = function(): string return if W.game.generated then words.randomMap() else words.fixedMap() end,
}})
return table.freeze({look = site.look, weigh = site.weigh, visit = site.visit, follow = site.follow, begin = begin})
