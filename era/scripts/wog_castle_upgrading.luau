--!strict
--@script 33
--@option 45
-- WoG 45. Town investment remains with the town after a change of owner.
local api = require("./api")
local say = require("./text_wog_33").say
local economy = require("./economy")

local function reserve(e: api.TownIncome, r: api.TownIncomeResult)
    economy.income(r, e.reserve)
end

-- The rare resource of towns whose best unit needs none.
local defaults = {5,4,5,1,1,3,4,3,1}
local function special(price: {read [number]: number}): number
    for _,resource in {1,3,4,5} do
        if price[resource]>0 then return resource end
    end
    return -1
end
local function step(growth: number): number
    return math.clamp((growth+1)//2,1,10)
end

local function daily(e: api.TownProject, r: api.TownProjectResult)
    if e.day <= 1 or not e.computer or e.locked then return end
    local chance = api.draw(1, 1000)
    if chance > 150 then return end
    r.action = "lock"
    if chance <= 50 then
        if e.hall and e.reserve <= 999000 then
            r.action, r.slot, r.increase = "grant", -1, 1000
        end
        return
    end
    local slot = api.draw(0, 6)
    local tier = e.tiers[slot]
    if tier.built and tier.issued < 16000 then
        r.action, r.slot = "grant", slot
        r.increase = math.min(step(tier.growth), 16000 - tier.issued)
    end
end

local function invest(e: api.TownProject, r: api.TownProjectResult)
    if e.step == "daily" then
        daily(e, r)
        return
    end
    r.action = "notice"
    local note = if e.locked then say("wog.45.alreadyBuilt") else ""
    if e.step == "menu" then
        for i = 0, 6 do
            if e.tiers[i].built then
                r.action = "choose"
                r.message = say("wog.45.mainCreaturesMsg", {requirementMsg = note})
                return
            end
        end
        r.message = say("wog.45.noOneUpgDwelling")
        return
    end

    local hall = e.step == "hall"
    local tier = e.tiers[if hall then 6 else e.slot]
    if hall and not e.hall then
        r.message = say("wog.45.noCityHall")
        return
    end
    if not hall and not tier.built then return end

    r.slot = if hall then -1 else e.slot
    local issued = if hall then e.reserve else tier.issued
    local rare = special(tier.price)
    local increase = if hall then 1000 else step(tier.growth - tier.weekBonus)
    local room = (if hall then 1000000 else 16000) - issued
    r.increase = math.clamp(room, 0, increase)
    if hall then
        local n = 5 + issued // 1000
        r.cost[6] = 1000 * n
        if e.mithril then
            r.cost[7] = n
        else
            r.cost[0], r.cost[2] = n, n
            r.cost[if rare >= 0 then rare else defaults[e.faction+1]] = n
        end
    else
        local multiple = issued // increase + 1
        for _,id in {0, 2} do
            r.cost[id] = if tier.price[id] < 5 then 5 * multiple else tier.price[id]
        end
        local factor = 5 * increase
        local gold = tier.price[6] * factor * multiple * (if e.sale then 2 else 1) // 100 * 100
        if gold > 2147483647 or (rare > 0 and tier.price[rare] * factor > 2147483647) then
            r.increase = 0
            r.message = say("wog.45.noResToUpgradeUpgDwelling")
            return
        end
        r.cost[6] = gold
        if rare > 0 then r.cost[rare] = tier.price[rare] * factor end
    end

    if not e.locked then
        local affordable = r.increase > 0
        for i = 0, 7 do
            if r.cost[i] > 0 and e.wallet.resources[i] < r.cost[i] then affordable = false end
        end
        if affordable then
            r.action = "buy"
        else
            note = say(if hall then "wog.45.noResToUpgradeGoldReserve" else "wog.45.noResToUpgradeUpgDwelling")
        end
    end
    if hall then
        r.message = say("wog.45.mainGoldReserveMsg", {requirementMsg=note, gold=issued})
            .. say("wog.45.upgrGoldReserveMsg", {gold=r.increase})
    else
        r.message = say("wog.45.upgradeDwellingMsg", {requirementMsg=note, count=issued, growth=r.increase})
    end
end

local function note(e: api.TownNote, r: api.TownNoteResult)
    r.message = if e.kind=="dwellings" then say("wog.45.hintTownPic")
        elseif e.kind=="hall" then say("wog.45.hintHallPic")
        elseif e.kind=="growth" then say("wog.45.hintRMC",{number=e.number})
        else r.message
end

return {onTownProject=invest, onTownNote=note, onTownIncome=api.at(100, reserve)}
