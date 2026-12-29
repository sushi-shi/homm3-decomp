--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local Lessons = require("./landmark_lessons")
local Site = require("./landmark_sites")

local id = Site.id
local mushrooms = T.magic_mushrooms
type Caption = {read name: () -> string, read hint: () -> string}
local captions: {read [number]: Caption} = {
    [id.dwelling] = T.mysterious_dwelling,
    [id.merchant] = T.junk_merchant,
    [id.tower] = T.arcane_tower,
    [id.air] = {name = mushrooms.airName, hint = mushrooms.airHint},
    [id.water] = {name = mushrooms.waterName, hint = mushrooms.waterHint},
    [id.altar] = T.transformation_altar,
    [id.stones] = T.summoning_stones,
    [id.earth] = {name = mushrooms.earthName, hint = mushrooms.earthHint},
    [id.alms] = T.alms_house,
    [id.fire] = {name = mushrooms.fireName, hint = mushrooms.fireHint},
    [id.academy] = T.battle_academy,
    [id.palace] = T.palace_of_dreams,
    [id.skull] = T.living_skull,
    [id.market] = T.market_of_time,
    [id.school] = T.school_of_wizardry,
    [id.mirror] = T.mirror,
}

local function describe(e: E.Landmark, r: E.LandmarkResult)
    if not Site.owns(e.id) then return end
    local site = captions[e.id]
    r.name = site.name()
    r.hint = site.hint()
    if e.id == id.market then r.attach = "marketOfTime" end
    r.weekly = e.id == id.tower or e.id == id.altar
    r.playerRecords = e.id == id.skull
    r.filterSpells = e.id == id.merchant or e.id == id.school
    r.lendsMastery = Site.schools[e.id] ~= nil
    r.portal = e.id == id.mirror
    if e.id == id.academy then r.lessons = "early"
    elseif e.id == id.school then r.lessons = "late" end
end

local function almsValue(offer: E.AdventureOffer, view: E.LandmarkView): number
    local visit = offer.visit
    local value = if visit.level <= 1 then 500 else 0
    for i = 0, C.resource.gold do
        if visit.wallet.resources[i] == 0 then value += 50 end
    end
    for i = 0, 3 do
        if view.base[i] == Site.minimum(i) then value += 300 end
    end
    return value
end

local function towerValue(view: E.LandmarkView): number
    for gain = 0, 3 do
        for loss = 0, 3 do
            if view.base[gain] < 99 and view.base[loss] - view.base[gain] >= 2 then
                return 500
            end
        end
    end
    return 0
end

-- Map popups and computer priorities must agree about which visits are spent.
local function inspect(e: E.AdventureQuery, r: E.AdventureQueryResult)
    local view = e.landmark
    local site = view.site
    if not Site.owns(site) then return end
    if e.purpose ~= "value" and e.purpose ~= "hint" and e.purpose ~= "popup" then return end
    local offer = e.offer
    local coins = offer.visit.wallet.resources[C.resource.gold]
    local record = view.personal[0]
    local status = ""
    local value = 0
    if site == id.dwelling then
        if record < 0 then status = T.mysterious_dwelling.purchased()
        elseif coins > 0 then value = 1500 end
    elseif site == id.alms then
        if record ~= 0 then status = T.alms_house.served()
        else value = almsValue(offer, view) end
    elseif site == id.altar or site == id.tower then
        if view.state[0] == view.week then
            status = if site == id.altar then T.transformation_altar.visited() else T.arcane_tower.visited()
        else
            value = if site == id.altar then 400 else towerValue(view)
        end
    elseif site == id.stones then
        if view.state[0] == view.day then status = T.summoning_stones.visited()
        else value = 1000 end
    elseif site == id.academy or site == id.school then
        if record == view.day then
            status = if site == id.school then T.school_of_wizardry.lessonTaken() else T.battle_academy.lessonTaken()
        elseif site == id.school and view.personal[1] == view.day then
            status = T.school_of_wizardry.copying()
        else
            value = Lessons.value(offer, view, if site == id.academy then 0 else 2)
        end
    elseif site == id.mirror then
        if view.canTravel then value = 450 end
    elseif site == id.merchant then
        if view.backpack > 0 then value = 250 end
    elseif site == id.palace then
        if record ~= view.day and coins >= 5000 and coins >= G.measure("cost", 0, {low = 1}) then
            value = 100
        end
    elseif site == id.skull then
        if view.state[0] ~= view.week then status = T.living_skull.freeVision() end
    elseif Site.schools[site] then
        if record > view.day then status = T.magic_mushrooms.active()
        elseif offer.book then value = 800 end
    end

    r.handled = true
    if e.purpose == "value" then
        r.value = value
    else
        local caption = captions[site]
        r.hint = caption.name() .. "\n\n" .. (if status == "" then caption.hint() else status)
    end
end

return table.freeze({describe = describe, inspect = inspect})
