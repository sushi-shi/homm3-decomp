--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local controls = require("./enhancement_controls")

local function trainingButton(e: E.ScreenControls, r: E.ScreenControlsResult)
    if e.screen == "town" and controls.enabled(e.enhancements, controls.flags.upgrades) then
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
        or not controls.enabled(e.enhancements, controls.flags.upgrades) then return end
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
    if e.kind ~= "upgrade" or not controls.enabled(e.enhancements, controls.flags.upgrades) then return end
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

local function vortex(e: E.ManaVortex, r: E.ManaVortexResult)
    local text = T.manual_vortex
    if e.choosing then
        r.recipient = "choose"
        r.text = text.chooseHero()
        return
    end
    if e.popup then
        local charge = if e.available then text.charged() else text.used()
        r.text = text.capacity({rate = vortexRate()}) .. "\n\n" .. charge
        return
    end
    r.action = "block"
    if not e.activate and e.human then return end
    if not e.owned then
        r.text = text.ownerOnly()
    elseif not e.present then
        r.text = text.noHero()
    elseif not e.available then
        r.text = text.unavailable()
    else
        local target = math.clamp(e.maximum * vortexRate() // 100, 0, 32767)
        if e.mana >= target then
            r.text = text.full({hero = e.name})
        else
            r.action = "confirm"
            r.mana = target
            if e.activate then r.text = text.confirm({hero = e.name, mana = target - e.mana}) end
        end
    end
end

local function menuButton(e: E.ScreenControls, r: E.ScreenControlsResult)
    if e.screen == "town" then
        controls.imageButton(e, r, "town_services", "t_option.def", T.town_services.openHint(), 163, 387, 64, 22, true)
    end
end

local function menuCommand(e: E.ScreenCommand, r: E.ScreenCommandResult)
    if e.screen ~= "town" then return end
    if controls.pressed(e, "town_services") or (e.device == "keyboard" and e.down and e.key == "tilde") then
        r.action = "panel"
        r.panel = "townMenu"
    end
end

return table.freeze({
    trainingButton = trainingButton, training = training, trainingHint = trainingHint,
    vortex = vortex, vortexDescription = vortexDescription, menuButton = menuButton, menuCommand = menuCommand,
})
