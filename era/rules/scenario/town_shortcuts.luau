--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local Preferences = require("./preferences")

local function trainingButton(_: E.ScreenOpened, _r: E.ScreenOpenedResult)
    if not Preferences.on("upgrades") then return end
    local words = T.town_training.upgradeHint()
    local button = W.ui:button("upgrade_armies", "t_upgrall.def", 304, 452)
    if button then button.hint, button.help = words, words end
end

-- With a player, tell what the treasury lacks.
local function price(costs: {number}, player: W.Player?): string
    local text = T.town_training
    local names: {() -> string} = {text.wood, text.mercury, text.ore, text.sulfur, text.crystal, text.gems, text.gold}
    local parts: {string} = {}
    for i = #costs, 1, -1 do
        local cost = costs[i]
        if cost <= 0 then continue end
        local line = tostring(cost) .. " " .. names[i]()
        local stock = if player then player:resource(i - 1) else cost
        if stock < cost then line ..= " " .. text.shortage({amount = cost - stock}) end
        table.insert(parts, line)
    end
    return if #parts == 0 then text.free() else table.concat(parts, ", ")
end

local function costOf(from: W.Creature, into: W.Creature, count: number): {number}
    local costs: {number} = {}
    for resource = 0, C.resource.gold do
        table.insert(costs, count * from:trainingCost(into.id, resource))
    end
    return costs
end

type Offer = {troop: W.Troop, target: W.Creature}

-- Everything the treasury can pay for, stack by stack.
local function trainAll(player: W.Player, town: W.Town, stacks: {W.Troop}, mass: boolean): ({Offer}, {number})
    local total = {0, 0, 0, 0, 0, 0, 0}
    local offers: {Offer} = {}
    for _, troop in ipairs(stacks) do
        local from, target = W.game:creature(troop.creature), town:training(troop.creature)
        if not from or not target then continue end
        -- Mass orders leave skeletons for necromancy and preserve promoted dragons.
        if mass and (from.id == C.creature.skeleton
            or (from.id == C.creature.diamondDragon and target.id == C.creature.faerieDragon)) then continue end
        local costs = costOf(from, target, troop.count)
        local affordable = true
        for i, cost in ipairs(costs) do
            if total[i] + cost > player:resource(i - 1) then affordable = false end
        end
        if not affordable then continue end
        for i, cost in ipairs(costs) do total[i] += cost end
        table.insert(offers, {troop = troop, target = target})
    end
    return offers, total
end

local function pay(player: W.Player, offers: {Offer}, total: {number})
    for i, cost in ipairs(total) do
        if cost > 0 then player:take(i - 1, cost) end
    end
    for _, offer in ipairs(offers) do offer.troop:become(offer.target.id) end
    W.ui:refresh()
end

-- Those inside the town, under their leader or alone, and those at the gate.
local function armies(player: W.Player, town: W.Town): ({W.Troop}, {W.Troop})
    local governor, visitor = town.garrison, town.visitor
    local inside: {W.Troop}, guests: {W.Troop} = {}, {}
    local home = if governor then governor.army else town.army
    if home and (not governor or governor.owner == player) then inside = home.troops end
    if visitor and visitor.owner == player and visitor.army then guests = visitor.army.troops end
    return inside, guests
end

local function trainButton(e: E.Clicked, r: E.ClickedResult)
    local player, town, text = e.player, e.town, T.town_training
    if not player or not town or town.owner ~= player or not Preferences.on("upgrades") then return end
    r.handled = true
    local inside, guests = armies(player, town)
    local stacks = table.clone(inside)
    for _, troop in ipairs(guests) do table.insert(stacks, troop) end
    local offers, total = trainAll(player, town, stacks, true)
    if #offers == 0 then
        W.ui:message(text.none())
        return
    end
    local list = ""
    for _, offer in ipairs(offers) do
        local count = offer.troop.count
        local info = {count = count, slot = offer.troop.slot, unit = G.name(if count == 1 then "unit" else "units", offer.target.id)}
        list ..= "\n" .. (if table.find(inside, offer.troop) then text.garrison(info) else text.visitor(info))
    end
    if W.ui:ask(text.confirm({price = price(total, nil), stacks = list})) then pay(player, offers, total) end
end

-- The stack in a place from 0, or all of them for a portrait.
local function standing(stacks: {W.Troop}, slot: number): {W.Troop}
    local chosen: {W.Troop} = {}
    for _, troop in ipairs(stacks) do
        if slot < 0 or troop.slot == slot + 1 then table.insert(chosen, troop) end
    end
    return chosen
end

-- With A held, a click trains one stack, and one on a portrait the army.
local function trainStack(e: E.Clicked, r: E.ClickedResult)
    local player, town, item = e.player, e.town, e.item :: string
    local host = item == "garrison" or item == "garrisonSlot"
    if not player or not town or town.owner ~= player or not (host or item == "visitor" or item == "visitorSlot")
        or not W.ui:pressed(C.key.a) or not Preferences.on("upgrades") then return end
    local inside, guests = armies(player, town)
    local whole = e.slot < 0
    local offers, total = trainAll(player, town, standing(if host then inside else guests, e.slot), whole)
    if #offers == 0 then return end
    r.handled = true
    pay(player, offers, total)
end

local function trainingHint(e: E.Describing, r: E.DescribingResult)
    local from = W.game:creature(e.id)
    if not from or not e.town or not Preferences.on("upgrades") then return end
    local target = e.town:training(e.id) or from.upgrade
    if not target then return end
    local kind: "unit" | "units" = if e.amount == 1 then "unit" else "units"
    r.text = T.town_training.offer({
        after = G.name(kind, target.id), before = G.name(kind, from.id), count = e.amount,
        price = price(costOf(from, target, e.amount), e.player),
    })
end

local function vortexRate(): number
    return G.measure("power", 100)
end

local function vortexDescription(_: E.Configuring, _r: E.ConfiguringResult)
    W.game.rules:setBuildingText(C.faction.dungeon, C.building.manaVortex, T.manual_vortex.capacity({rate = vortexRate()}))
end

-- The charge waits for a person's choice. The computer takes it by itself.
local function vortexMana(e: E.HeroNumber, r: E.HeroNumberResult)
    local hero, town = e.hero, W.game:town(e.id)
    if not hero or not town then return end
    local owner = hero.owner
    r.value = hero.mana
    if owner and owner == town.owner and not owner.human and town.vortex then
        r.value = math.max(hero.mana, math.clamp(e.base * vortexRate() // 100, 0, 32767))
    end
end

-- The hero who takes the charge, if there are two.
export type Taker = number
local taker = table.freeze({visiting = 1, garrisoned = 2})

local function vortex(e: E.Clicked, r: E.ClickedResult)
    local town, player, ui, text = e.town, e.player, W.ui, T.manual_vortex
    if not town or town.faction ~= C.faction.dungeon then return end
    -- The right button asks to tear the building down where a player may.
    if e.right and G.enabled("demolition") then return end
    local picture = {C.picture.dungeonBuilding, C.building.manaVortex}
    if e.right then
        r.handled = true
        ui:popup(text.capacity({rate = vortexRate()}) .. "\n\n" .. (if town.vortex then text.charged() else text.used()), picture)
        return
    end
    if town.owner ~= player then return end
    r.handled = true
    local visitor, governor = town.visitor, town.garrison
    if visitor and visitor.owner ~= player then visitor = nil end
    if governor and governor.owner ~= player then governor = nil end
    local hero = visitor or governor
    if visitor and governor and town.vortex then
        local row: Taker? = ui:pick(text.chooseHero(), {visitor.name, governor.name})
        if not row then return end
        hero = if row == taker.visiting then visitor else governor
    end
    if not hero then
        ui:message(text.noHero(), picture)
    elseif not town.vortex then
        ui:message(text.unavailable(), picture)
    else
        local target = math.clamp(hero.maxMana * vortexRate() // 100, 0, 32767)
        if hero.mana >= target then
            ui:message(text.full({hero = hero.name}), picture)
        elseif ui:ask(text.confirm({hero = hero.name, mana = target - hero.mana}), picture) then
            hero.mana = target
            town.vortex = false
            ui:sound("view.wav")
        end
    end
end

local function menuButton(_: E.ScreenOpened, _r: E.ScreenOpenedResult)
    local words = T.town_services.openHint()
    local button = W.ui:button("town_services", "t_option.def", 163, 387)
    if not button then return end
    button.hint = words
    button.help = words
    button.beside = true
end

local function menuClick(_: E.Clicked, r: E.ClickedResult)
    r.handled = W.ui:open("townMenu")
end

local function menuKey(_: E.KeyPressed, r: E.KeyPressedResult)
    r.handled = W.ui:open("townMenu")
end

return table.freeze({
    taker = taker, trainingButton = trainingButton, trainButton = trainButton, trainStack = trainStack, trainingHint = trainingHint,
    vortexMana = vortexMana, vortex = vortex, vortexDescription = vortexDescription, menuButton = menuButton, menuClick = menuClick, menuKey = menuKey,
})
