--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local Army = require("./landmark_armies")
local Menu = require("./landmark_menu")
local Site = require("./landmark_sites")

local item, unit, resource = C.item, C.creature, C.resource
local text = T.junk_merchant

type Reward = "materials" | "recruits" | "artifact" | "spell" | "power" | "vision" | "mana" | "experience"
type Trade = {read reward: Reward, read id: number, read amount: number}

local function trade(reward: Reward, id: number, amount: number): Trade
    return {reward = reward, id = id, amount = amount}
end

local function gold(amount: number): Trade
    return trade("materials", resource.gold, amount)
end

local recipes: {read [number]: Trade?} = {
    [item.centaurAxe] = trade("recruits", unit.centaurCaptain, 50),
    [item.shieldOfTheDwarvenLords] = trade("recruits", unit.battleDwarf, 15),
    [item.bucklerOfTheGnollKing] = trade("artifact", item.targOfTheRampagingOgre, 1),
    [item.helmOfTheAlabasterUnicorn] = trade("materials", resource.gems, 5),
    [item.breastplateOfPetrifiedWood] = trade("power", 2, 1),
    [item.cloverOfFortune] = gold(1500),
    [item.cardsOfProphecy] = gold(1500),
    [item.ladybirdOfLuck] = gold(1500),
    [item.badgeOfCourage] = gold(1500),
    [item.crestOfValor] = gold(1500),
    [item.glyphOfGallantry] = gold(1500),
    [item.speculum] = trade("vision", 0, 30),
    [item.spyglass] = gold(1830),
    [item.amuletOfTheUndertaker] = gold(600),
    [item.vampiresCowl] = gold(2500),
    [item.deadMansBoots] = gold(2000),
    [item.surcoatOfCounterpoise] = gold(4000),
    [item.birdOfPerception] = trade("recruits", unit.royalGriffin, 15),
    [item.statesmansMedal] = trade("materials", resource.crystal, 10),
    [item.diplomatsRing] = trade("materials", resource.gems, 10),
    [item.ambassadorsSash] = trade("materials", resource.mercury, 10),
    [item.necklaceOfOceanGuidance] = trade("materials", resource.wood, 15),
    [item.angelWings] = trade("recruits", unit.supremeArchangel, 2),
    [item.charmOfMana] = trade("mana", 0, 0),
    [item.collarOfConjuring] = trade("spell", 54, 1),
    [item.recantersCloak] = gold(2500),
    [item.spiritOfOppression] = gold(2000),
    [item.hourglassOfTheEvilHour] = gold(500),
    [item.sphereOfPermanence] = trade("experience", 0, 2000),
    [item.orbOfVulnerability] = trade("artifact", item.orbOfTheFirmament, 1),
    [item.pendantOfNegativity] = trade("spell", 17, 1),
    [item.legsOfLegion] = trade("materials", resource.ore, 15),
}

local function rewardName(deal: Trade): string
    local id, amount = deal.id, deal.amount
    if deal.reward == "recruits" then
        return text.troops({count = amount, troops = G.name("units", id)})
    elseif deal.reward == "artifact" then
        return G.name("artifact", id)
    elseif deal.reward == "spell" then
        return text.learn({spell = G.name("spell", id)})
    elseif deal.reward == "power" then
        return text.power({points = amount})
    elseif deal.reward == "vision" then
        return text.vision({radius = amount})
    elseif deal.reward == "mana" then
        return text.mana({points = amount})
    elseif deal.reward == "experience" then
        return text.experience({amount = amount})
    end
    return text.resource({amount = amount, resource = Site.goods[id + 1]})
end

local function payable(e: E.Visit, deal: Trade): boolean
    local id, amount = deal.id, deal.amount
    if deal.reward == "recruits" then
        return Army.recruit(e, nil, id, amount)
    elseif deal.reward == "artifact" then
        return Site.allowedItem(e, id)
    elseif deal.reward == "spell" then
        return e.spellbook and e.allowed[id] and not e.learned[id]
    elseif deal.reward == "power" then
        return math.max(e.power[id], e.base[id]) < 99
    elseif deal.reward == "mana" then
        return e.mana >= 0 and e.mana < 32767
    elseif deal.reward == "experience" then
        return e.experience <= Site.maxInt - amount
    elseif deal.reward == "materials" then
        return e.wallet.resources[id] <= Site.maxInt - amount
    end
    return true
end

local function pay(e: E.Visit, r: E.VisitResult, deal: Trade)
    local id, amount = deal.id, deal.amount
    if deal.reward == "materials" then
        r.payment.change[id] = amount
        r.refreshFunds = true
    elseif deal.reward == "vision" then
        r.reveal = amount
        if amount > 0 then r.refresh = "afterMessage" end
    elseif deal.reward == "mana" then
        r.mana += amount
    elseif deal.reward == "recruits" then
        Army.recruit(e, r, id, amount)
    elseif deal.reward == "experience" then
        r.experience = amount
    elseif deal.reward == "artifact" then
        r.artifact = id
        r.stow = true
    elseif deal.reward == "spell" then
        r.spell = id
    elseif deal.reward == "power" then
        r.power[id] = amount
    end
end

local function barter(e: E.Visit, r: E.VisitResult)
    if not Site.claim(e, r) then return end
    local rows: {Menu.Row} = {}
    local deals: {Trade} = {}
    local listed: {[number]: boolean} = {}
    local buyout = gold(G.measure("reward", 0, {low = 1}))
    for slot = 0, #e.items - 1 do
        local packed = e.items[slot]
        if packed.id < 0 or bit32.extract(e.memo[slot // 22], slot % 22) ~= 0 then continue end
        local key = packed.id + 1
        local name: string
        local deal: Trade
        if packed.id == item.spellScroll then
            if packed.scroll < 0 or packed.scroll >= #e.allowed then continue end
            key = 200 + packed.scroll
            name = text.scroll({spell = G.name("spell", packed.scroll)})
            deal = buyout
        else
            local recipe = recipes[packed.id]
            if not recipe then continue end
            name = G.name("artifact", packed.id)
            deal = recipe
        end
        if listed[key] then continue end
        listed[key] = true
        if not payable(e, deal) then
            if not payable(e, buyout) then continue end
            deal = buyout
            key += 500
        end
        if deal.reward == "mana" then
            -- A change in the hero's remaining capacity invalidates the quote.
            deal = trade("mana", 0, G.measure("power", 0, {low = 1, high = 32767 - e.mana}))
            key = 20000 + deal.amount
        end
        local quote = text.offer({item = name, reward = rewardName(deal)})
        table.insert(rows, Menu.row(key, slot, quote, 1))
        table.insert(deals, deal)
    end
    if #rows == 0 then
        if e.phase == 0 then Menu.refuse(r, text.noGoods()) end
        return
    end
    local index = Menu.pick(e, r, 1, text.chooseTrade(), rows)
    if not index then return end
    r.remove = rows[index].detail
    local sold = e.items[r.remove]
    -- Selling leaves a hole in the pack. Mark every copy in its original
    -- slot so this visit can continue without offering the same goods twice.
    for i = 0, #e.items - 1 do
        local packed = e.items[i]
        if packed.id == sold.id and packed.scroll == sold.scroll then
            local cell = i // 22
            r.memo[cell] = bit32.bor(r.memo[cell], bit32.lshift(1, i % 22))
        end
    end
    pay(e, r, deals[index])
    Menu.again(r, 2)
end

return table.freeze({barter = barter})
