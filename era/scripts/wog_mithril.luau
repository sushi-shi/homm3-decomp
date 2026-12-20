--!strict
--@setting 7
-- WoG 149 enables display. Add 1 for purchases (36), 2 for piles and fires
-- (170), 4 for weekly deliveries (171). The two placement clocks are independent.
local api = require("./api")
local ids = require("./ids")
local draw = require("./framework").draw
local o, res = ids.object, ids.resource

local function setup(_: api.Scenario, r: api.ScenarioResult)
    r.mithril = true
end

local function find(e: api.MithrilFind, r: api.MithrilFindResult, setting: number)
    if e.site == "income" then
        if bit32.btest(setting, 1) then r.gold = math.min(2147483647, e.amount * 100) end
    elseif e.site == "mine" then
        r.doubled = bit32.btest(setting, 1) and e.bonus > 0 and not e.locked
    elseif e.site == "resource" or e.site == "campfire" then
        if not bit32.btest(setting, 2) then return end
        if e.interval > 0 then
            r.interval = e.interval - 1
        elseif e.site == "campfire" or (e.amount >= 2 and e.amount <= 9) then
            r.bars = e.amount
            if e.site == "resource" and (e.resource == res.gold or e.resource == res.wood or e.resource == res.ore) then
                r.bars = math.floor(e.amount / 2) + 1
            end
            r.interval = e.roll % 36
        end
    elseif bit32.btest(setting, 4) then
        r.doubled = e.bonus > 0 and e.site ~= "garden"
        if e.site ~= "wheel" and e.roll % 12 == 11 then
            r.bars = if e.site == "garden" then 5 else e.amount * (if r.doubled then 2 else 1)
        end
    end
end

local fields = {o.holyGround, o.cloverField, o.evilFog, o.fieryFields, o.lucidPools, o.magicClouds,
    o.rocklands, o.magicPlains, o.cursedGround}
local names = {"Holy Ground", "Clover Field", "Evil Fog", "Fiery Fields", "Lucid Pools", "Magic Clouds",
    "Rocklands", "Magic Plains", "Cursed Ground"}
local function enhance(e: api.Enhance, r: api.EnhanceResult, setting: number)
    if not bit32.btest(setting, 1) or e.balance < 1 then return end
    local site = e.object
    if site == o.mine then
        if e.existing or not e.allied or e.current < 0 or e.current > 6 then return end
        r.action, r.value = "mine", 7
        r.price = if e.current == res.gold then 7 else 4
        r.prompt = "Double mine production for seven days"
        if e.changing then
            r.price = ({1, 3, 1, 3, 3, 3, 5})[e.current + 1]
            r.prompt = "Protect the mine against a change of resource"
        end
    elseif site == o.creatureGenerator1 or site == o.creatureGenerator4 then
        if not e.allied or e.options == 0 then return end
        if site == o.creatureGenerator4 then
            if e.subtype ~= 0 or e.current ~= ids.creature.airElemental then return end
            r.price = 4
        else
            r.price = (if e.level <= 3 then 1 elseif e.level <= 5 then 2 else 3) * (if e.evolved then 2 else 1)
        end
        r.action, r.prompt = "upgrade", "Upgrade the creatures produced by this dwelling"
    elseif site == o.shipyard then
        if not e.owned or e.existing then return end
        r.action, r.price, r.prompt = "lighthouse", 3, "Build a lighthouse beside the shipyard"
    elseif site == o.town then
        if not e.owned or e.noTerrain then return end
        r.action, r.prompt = "terrain", "Select the magical terrain for sieges here."
        for i, name in names do
            local cost = if i <= 7 then 1 else 3
            if cost > e.balance then break end
            r.choices[i - 1] = name .. " (" .. cost .. " Mithril)"
            if i - 1 == e.choice then r.price, r.value = cost, fields[i] end
        end
        if e.choice == -1 then return end
        if r.price == 0 then r.action = "skip" end
        return
    elseif not e.nearHero then
        return
    elseif site == o.witchHut or (site >= o.shrineOfMagicIncantation and site <= o.shrineOfMagicThought) then
        if not e.visited or e.options < 1 or e.current < 0 then return end
        if site == o.witchHut then
            r.action, r.price, r.prompt = "skill", 2, "Replace the Witch Hut lesson"
        else
            r.action, r.price, r.prompt = "shrine", e.level, "Replace the shrine spell"
        end
        local _, index = draw(e.roll, 0, e.options - 1)
        r.value = index
    elseif site == o.windmill or site == o.waterWheel then
        if e.existing then return end
        r.action, r.price, r.prompt = "mill", 5, "Double weekly production"
    elseif site == o.university then
        if e.existing then return end
        r.action, r.price, r.prompt = "study", 4, "Open advanced classes at the university"
    elseif site == o.monolithOneWayEntrance or site == o.monolithTwoWay then
        r.action, r.price, r.prompt = "reveal", 1, "Reveal the area around all possible exits"
    else
        return
    end
    if r.price > e.balance then r.action = "skip" end
    r.prompt ..= " for " .. r.price .. " Mithril? You have " .. e.balance .. "."
end

local function study(e: api.University, r: api.UniversityResult, setting: number)
    if not bit32.btest(setting, 1) then return end
    for i = 0, 3 do
        local skill = e.offered[i]
        if e.skill[skill] == 1 then
            if r.first < 0 then
                r.first = skill
            elseif skill ~= r.first then
                r.second = skill
                break
            end
        end
    end
    if e.human and r.first >= 0 then
        r.price = 3000
        r.prompt = if e.gold >= r.price then "Improve a Basic skill to Advanced for 3,000 gold?"
            else "You need 3,000 gold to study an Advanced skill."
    end
end

return {onScenario=setup, onMithrilFind=find, onEnhance=enhance, onUniversity=study}
