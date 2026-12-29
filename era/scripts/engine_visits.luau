--!strict
--@builtin
-- The plugin objects are present even when all selectable scripts are off.
-- A map can replace them by claiming the visit at a higher priority.
local api = require("./api")
local spells = require("./adventure_spells")
local sphinx = require("./sphinx")
local object = require("./ids").object
local ABYSS, ARENA, GAZEBO, MARKET = 144, 2, 6, 12
local FEE, LESSON = 1000, 2000

local function available(offer: api.AdventureOffer): number
    if offer.used then return 1 end
    if offer.visit.subtype == GAZEBO and offer.visit.wallet.resources[6] < FEE then return 2 end
    return 0
end

local function academy(e: api.AdventureUse, r: api.AdventureUseResult)
    local answer = available(e.offer)
    r.text = "{" .. e.title .. "}" .. e.messages[answer]
    if answer ~= 0 then r.mode = "refuse"; return end
    if e.offer.visit.subtype == ARENA then
        r.mode = "choose"
        r.pick = if e.offer.primary[3] < e.offer.primary[2] then 2 else 1
        for i = 0, 1 do
            local option = r.options[i]
            option.id = i + 1
            option.change.mark = "used"
            option.change.primary[i + 2] = 2
            r.pictures[i].kind, r.pictures[i].id = 33 + i, 2
        end
    else
        local xp = math.floor(e.offer.experienceFactor * LESSON / 10000)
        r.mode, r.pick = "confirm", 1
        local option = r.options[0]
        option.id = 1
        option.change.mark, option.change.experience = "used", xp
        option.change.payment.change[6] = -FEE
        r.pictures[0].kind, r.pictures[0].id = 17, xp
        r.pictures[1].kind, r.pictures[1].id = 6, -100000 - FEE
    end
end

local function shrine(object: number): boolean
    return object >= 88 and object <= 90
end

local function pickup(e: api.AdventureUse, r: api.AdventureUseResult)
    local goods = e.goods
    local money = goods.quantity * goods.unit
    local first = r.options[0]
    first.id = 1
    first.change.mark = "pickup"
    first.change.payment.change[goods.resource] = money
    if goods.kind == "pile" then
        r.mode, r.text = "give", goods.notice
        if goods.notice ~= "" then
            r.pictures[0].kind, r.pictures[0].id = goods.resource, goods.noticeAmount
        end
        return
    end
    local xp = math.max(0, math.floor((money - 500) * e.offer.experienceFactor / 10000))
    local coins = math.floor(money * e.offer.goldValue / 10000)
    local training = math.floor(xp * e.offer.experienceValue / 10000)
    r.mode, r.pick = "select", if coins > training then 1 else 2
    r.text = if goods.prompt ~= "" then goods.prompt else e.messages[0]
    r.options[1].id = 2
    r.options[1].change.mark, r.options[1].change.experience = "pickup", xp
    r.pictures[0].kind, r.pictures[0].id = 6, money
    r.pictures[1].kind, r.pictures[1].id = 17, xp
end

local function use(e: api.AdventureUse, r: api.AdventureUseResult)
    local site = e.offer.visit
    if e.harvest.cached then
        -- A substituted crop remains Mithril without the capture option.
        r.mode, r.pick, r.options[0].id = "give", 1, 1
        r.options[0].change.harvest.collect = true
    elseif e.goods.kind == "pile" or e.goods.kind == "chest" then
        pickup(e,r)
    elseif shrine(site.object) then
        spells.learn(e, r)
    elseif site.object == ABYSS then
        if site.subtype == MARKET then spells.market(e, r)
        elseif site.subtype == ARENA or site.subtype == GAZEBO then academy(e, r) end
    end
end

-- WoG's HE:Y visit curses (DHVC_Table). The three kinds of Cartographer
-- can be cursed separately. Object 63 also carries unrelated WoG sites.
local bans: {[number]: number} = {
    [object.waterWheel]=22,
    [object.creatureGenerator1]=23, [object.creatureGenerator4]=23,
    [object.randomDwelling]=23, [217]=23, [218]=23,
    [object.arena]=24, [object.starAxis]=25, [object.gardenOfRevelation]=26,
    [object.learningStone]=27, [object.libraryOfEnlightenment]=28,
    [object.marlettoTower]=29, [object.mercenaryCamp]=30, [object.schoolOfMagic]=31,
    [object.university]=32, [object.schoolOfWar]=33, [object.witchHut]=34,
    [object.subterraneanGate]=35, [object.treasureChest]=36, [object.mysticalGarden]=37,
    [object.resource]=38, [object.denOfThieves]=39, [object.fountainOfYouth]=40,
    [object.crypt]=41, [object.hillFort]=42, [object.shrineOfMagicIncantation]=43,
    [object.shrineOfMagicGesture]=43, [object.shrineOfMagicThought]=43,
    [object.lighthouse]=44, [object.blackMarket]=48, [object.monolithOneWayEntrance]=49,
    [object.monolithOneWayExit]=49, [object.obelisk]=50, [object.pillarOfFire]=51,
    [object.tradingPost]=52, [object.prison]=54, [object.redwoodObservatory]=55,
    [object.sanctuary]=56, [object.scholar]=57, [object.stables]=58,
    [object.treeOfKnowledge]=59, [object.tavern]=60, [object.magicWell]=61,
    [object.whirlpool]=62,
}

local function curse(kind: number, subtype: number): number?
    if kind == object.cartographer then
        return ({[0]=47, 45, 46})[subtype]
    elseif kind == object.newWogObjects and subtype == 0 then
        return 53
    end
    return bans[kind]
end

local function blocked(e: api.AdventureQuery): boolean
    local site, gate = e.offer.visit, e.access
    if gate.haunted then
        local player = site.wallet.player
        if gate.garrison and gate.owner == player then return false end
        local age = site.day - gate.destroyed
        return age < gate.duration or age == gate.duration and gate.destroyer ~= player
    end
    local id = curse(site.object, site.subtype)
    return id ~= nil and gate.fates[id]
end

local function query(e: api.AdventureQuery, r: api.AdventureQueryResult)
    if e.purpose == "access" then
        r.handled, r.blocked = true, blocked(e)
        return
    end
    local site = e.offer.visit
    if e.purpose ~= "value" then return end
    if shrine(site.object) or site.object == ABYSS and site.subtype == MARKET then
        r.handled, r.value = true, spells.value(e.offer)
    elseif site.object == ABYSS and (site.subtype == ARENA or site.subtype == GAZEBO) then
        r.handled = true
        if available(e.offer) ~= 0 then return end
        if site.subtype == ARENA then
            r.value = math.floor(e.offer.experienceValue * 2 * e.offer.experienceIncrement / 10000)
        else
            local worth = (e.offer.experienceValue * LESSON - e.offer.goldValue * FEE) / 10000
            r.value = if worth < 0 then math.ceil(worth) else math.floor(worth)
        end
    end
end

local function enter(e: api.AdventureEnter, r: api.AdventureEnterResult)
    local site = e.visit.object
    if site == object.monster then
        r.task = "monsters"
    elseif site == object.crypt or site == object.derelictShip or site == object.shipwreck then
        r.task = "remember"
    end
end

local function finish(e: api.AdventureEnd, r: api.AdventureEndResult)
    if not e.arrived then return end
    local site = e.visit
    if site.object == object.dragonUtopia then
        if e.sameObject and site.human and e.currentPlayer then r.task = "town" end
    elseif site.object == object.monster then
        r.task, r.forget = "monsters", e.remaining ~= object.monster
    elseif site.object == object.monolithTwoWay and not site.human then
        r.task = "passage"
    elseif site.object == object.blackMarket or site.object == object.refugeeCamp then
        r.task = "remember"
    end
end

return {onVisit=api.at(-1000, sphinx.visit),
        onAdventureEnter=api.at(-500, enter), onAdventureEnd=api.at(-500, finish),
        onAdventureUse=api.at(-1000, use), onAdventureQuery=api.at(-1000, query)}
