--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local controls = require("./enhancement_controls")
local Preferences = require("./preferences")

local function trainingButton(e: E.ScreenControls, r: E.ScreenControlsResult)
    if e.screen == "town" and Preferences.on("upgrades") then
        controls.imageButton(e, r, "upgrade_armies", "t_upgrall.def", T.town_training.upgradeHint(), 304, 452, 60, 30)
    end
end

local function price(costs: {number}, wallet: E.Wallet?): string
    local text = T.town_training
    local names: {() -> string} = {text.wood, text.mercury, text.ore, text.sulfur, text.crystal, text.gems, text.gold}
    local parts: {string} = {}
    for i = #costs, 1, -1 do
        local cost = costs[i]
        if cost <= 0 then continue end
        local line = tostring(cost) .. " " .. names[i]()
        if wallet and wallet.resources[i - 1] < cost then
            line ..= " " .. text.shortage({amount = cost - wallet.resources[i - 1]})
        end
        table.insert(parts, line)
    end
    return if #parts == 0 then text.free() else table.concat(parts, ", ")
end

local function affordable(offer: E.UpgradeOffer, wallet: E.Wallet, total: {number}): boolean
    for i = 0, #offer.price - 1 do
        if total[i + 1] + offer.price[i] > wallet.resources[i] then return false end
    end
    return true
end

local function training(e: E.ScreenCommand, r: E.ScreenCommandResult)
    if e.screen ~= "town" or e.device ~= "left" or e.upgrades.wallet.player < 0
        or not Preferences.on("upgrades") then return end
    local all = controls.pressed(e, "upgrade_armies")
    local first, last = 0, 13
    if not all then
        if not e.down or not e.heldA then return end
        if e.role == "garrison" then
            last = 6
        elseif e.role == "visitor" then
            first = 7
        elseif e.role == "garrisonSlot" or e.role == "visitorSlot" then
            if e.slot < 0 or e.slot >= 7 then return end
            first = e.slot + (if e.role == "visitorSlot" then 7 else 0)
            last = first
        else
            return
        end
    end
    local text = T.town_training
    local total = {0, 0, 0, 0, 0, 0, 0}
    local list = ""
    local found = false
    for i = first, last do
        local offer = e.upgrades.units[i]
        if offer.count <= 0 or offer.target < 0 then continue end
        -- Mass orders leave skeletons for necromancy and preserve promoted dragons.
        if last > first and (offer.source == C.creature.skeleton
            or (offer.source == C.creature.diamondDragon and offer.target == C.creature.faerieDragon)) then continue end
        if not affordable(offer, e.upgrades.wallet, total) then continue end
        for j = 0, #offer.price - 1 do total[j + 1] += offer.price[j] end
        r.selected[i] = true
        found = true
        if all then
            local unit = G.name(if offer.count == 1 then "unit" else "units", offer.target)
            local info = {count = offer.count, slot = i % 7 + 1, unit = unit}
            list ..= "\n" .. (if i < 7 then text.garrison(info) else text.visitor(info))
        end
    end
    if found then
        r.action = "upgrade"
        if all then
            r.prompt.kind = "question"
            r.prompt.text = text.confirm({price = price(total, nil), stacks = list})
        end
    elseif all then
        r.action = "notice"
        r.notice = text.none()
    end
end

local function trainingHint(e: E.ScreenHint, r: E.ScreenHintResult)
    if e.kind ~= "upgrade" or not Preferences.on("upgrades") then return end
    local costs: {number} = {}
    for i = 0, #e.offer.price - 1 do table.insert(costs, e.offer.price[i]) end
    r.message = T.town_training.offer({
        after = e.after, before = e.before, count = e.offer.count, price = price(costs, e.wallet),
    })
end

local function vortexRate(): number
    return G.measure("power", 100)
end

local function vortexDescription(e: E.Description, r: E.DescriptionResult)
    local dungeon, vortex = 5, 21
    if e.kind == "building" and e.id == dungeon and e.subject == vortex then
        r.text = T.manual_vortex.capacity({rate = vortexRate()})
    end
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

local function vortex(e: E.Clicked, r: E.ClickedResult)
    local town, player, ui, text = e.town, e.player, W.ui, T.manual_vortex
    if not town or town.faction ~= C.faction.dungeon then return end
    local picture = {C.picture.dungeonBuilding, 21}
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
        local row = ui:pick(text.chooseHero(), {visitor.name, governor.name})
        if not row then return end
        hero = if row == 1 then visitor else governor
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
    trainingButton = trainingButton, training = training, trainingHint = trainingHint,
    vortexMana = vortexMana, vortex = vortex, vortexDescription = vortexDescription, menuButton = menuButton, menuClick = menuClick, menuKey = menuKey,
})
