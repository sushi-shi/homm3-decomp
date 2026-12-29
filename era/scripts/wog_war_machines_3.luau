--!strict
--@script 5
--@option 73
-- 5 wog - enhanced war machines 3, option 73. Heroes buy and lead any number of ballistas, ammo carts and
-- first aid tents. Smithies and factories get new ones on Mondays.
local api = require("./api")
local tent = require("./ids").creature.firstAidTent
local say = require("./text_wog_5").say
local pay = require("./changes").pay

local function rules(_: api.MachineRules, r: api.MachineRulesResult)
    r.numbers = true
    r.prices[0],r.prices[1],r.prices[2] = 1500,750,750
end

-- The Field Hospital brings fewer tents with this option.
local function scenario(_: api.Scenario, r: api.ScenarioResult)
    r.upgradedTent = true
end

local function delivery(offer: api.StockOffer, day: number): number
    if offer.counter == "none" then return 0 end
    if offer.counter == "factory" then return 2 end
    if not offer.built then return 1 end
    local stock = if day == 1 then 0 else offer.stock
    return if stock <= 148 then stock+2 else stock
end

-- Reserve against what earlier lines left in the purse. The selector
-- supplies exact quantities for people. Computers take all they can afford.
local function buy(e: api.StockOrder, r: api.StockOrderResult, slot: number)
    local offer = e.offers[slot]
    if not offer.built then return end
    local count = math.min(offer.room,offer.stock)
    for resource = 0, 6 do
        local price = offer.price[resource]
        if price > 0 then
            local available = e.wallet.resources[resource]+r.payment.change[resource]
            count = math.min(count,math.max(0,available//price))
        end
    end
    if e.human then
        if offer.selected > count then return end
        count = offer.selected
    end
    if count == 0 then return end
    for resource = 0, 6 do
        pay(e.wallet,r.payment,resource,offer.price[resource]*count)
    end
    r.quantities[slot] = count
end

local function order(e: api.StockOrder, r: api.StockOrderResult)
    if e.phase == "weekly" or e.phase == "founded" then
        r.action = "refill"
        for slot = 0, 2 do
            local offer = e.offers[slot]
            if e.phase == "founded" and offer.counter ~= "none" then r.quantities[slot] = 1
            else r.quantities[slot] = delivery(offer,e.day) end
        end
        return
    end
    if e.phase == "morning" or e.hero < 0 then return end
    if e.town >= 0 and e.wallet.player ~= e.owner then return end
    if e.phase == "evening" and (e.day % 3 ~= 0 or (e.garrison and e.visitor)) then return end
    if e.human and e.step ~= "selection" then
        r.action = "browse"
        return
    end
    -- Own the visit even at zero stock. There must be no second sale.
    r.action = "deliver"
    if e.town < 0 then
        buy(e,r,2) -- Tent
        buy(e,r,0) -- Ballista
        buy(e,r,1) -- Cart
    elseif e.slot >= 0 then
        buy(e,r,e.slot)
    else
        local first = if e.phase == "visit" then "smithy" else "yard"
        for slot = 0, 2 do
            if e.offers[slot].counter == first then buy(e,r,slot) end
        end
        for slot = 0, 2 do
            if e.offers[slot].counter ~= first then buy(e,r,slot) end
        end
    end
end

local function number(e: api.MachineNumber, r: api.MachineNumberResult)
    if e.bank then return end
    -- A hero who leads wild creatures has machines for their hit points.
    local owned = if e.crowd>0 then 1+math.max(1,e.crowd//10//25//3) else e.owned
    r.count = e.amount+math.max(owned-1,0)
end

-- The tent draws again after a spell of the hero.
local function heal(e: api.BattleAction, r: api.BattleActionResult)
    if e.actor.unit ~= tent or e.actor.count == 0 then return end
    if e.stage == "order" and e.order == "melee" and not e.battle.placement then
        r.command = "cancel"
        return
    end
    local last = e.treatment
    if e.stage ~= "turn" and not (e.stage == "concluding" and e.order == "spell" and last.reroll > 0) then
        return
    end
    local aid = e.aid
    local bonus = if aid.specialist then 2*aid.level else 0
    local low = math.max(1, (aid.skill+1+bonus)*e.actor.count)
    local high = math.max(low, ((aid.skill+1)*25+bonus)*e.actor.count)
    -- Replace only this rule's roll when the hero casts a spell.
    local held, care = last.power - last.reroll, r.treatment
    care.reroll = api.draw(low, high)
    care.power = held + care.reroll
    care.low, care.high = held+low, held+high
    care.machines, r.prepare = true, true
end

local function range(low: number, high: number): string
    return if low == high then tostring(high) else low .. "-" .. high
end

local function treatment(e: api.TentNote, r: api.TentNoteResult)
    r.text = say("wog.73.healed",{healing=range(e.low,e.high),resurrection=range(e.few,e.many)})
end

local function count(e: api.MachineCount, r: api.MachineCountResult)
    if e.kind == "kingdom" then r.text = say("wog.73.map_info",{hero=e.name})
    else r.text = say("wog.73.hero_info",{hero=e.name,wm_num=e.count}) .. " " .. e.title end
end

return {onScenario=scenario,onMachineRules=rules,onStockOrder=api.at(50,order),onMachineNumber=number,
        onBattleAction=api.at(50,heal),onTentNote=treatment,onMachineCount=count}
