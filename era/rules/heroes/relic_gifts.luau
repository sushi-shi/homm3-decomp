--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local W = require("../api/world")
local Inventory = require("./relic_inventory")

local a, m = C.item, C.creature
local text = T.artifact_boost
local maxStack = 2147483647
local maxRecruits = 32767 -- The army join decision receives a signed short.
type Company = { relic: number, unit: number, count: number, mask: number }
local companies: {Company} = {
    { relic = a.birdOfPerception, unit = m.royalGriffin, count = 6, mask = bit32.lshift(1, 7) },
    { relic = a.sphereOfPermanence, unit = m.mightyGorgon, count = 1, mask = bit32.lshift(1, 8) },
    { relic = a.orbOfVulnerability, unit = m.archMage, count = 1, mask = bit32.lshift(1, 9) },
    { relic = a.pendantOfLife, unit = m.sprite, count = 24, mask = bit32.lshift(1, 10) },
    { relic = a.pendantOfDeath, unit = m.zombie, count = 12, mask = bit32.lshift(1, 11) },
}

local function recruitment(e: E.HeroCommand, r: E.HeroCommandResult)
    for _, company in ipairs(companies) do
        if e.artifact.item == company.relic and Inventory.toggle(e, r, company.mask) then
            local args = { description = e.description }
            r.prompt = if r.disable then text.stopRecruitment(args) else text.startRecruitment(args)
        end
    end
end

local function companySize(company: Company, wisdom: number, defense: number): number
    if company.unit ~= m.archMage and company.unit ~= m.mightyGorgon then return company.count end
    return G.measure("growth", company.count, {
        rank = if company.unit == m.archMage then wisdom else 0,
        level = if company.unit == m.mightyGorgon and defense > 0 and defense <= 249 then defense else 0,
        high = maxRecruits, creature = company.unit, quantity = company.count,
    })
end

-- The companies that answer the hero's relics this week.
local function recruit(hero: W.Hero, factor: number)
    local army = hero.army
    for _, company in ipairs(companies) do
        if Inventory.paused(hero, company.mask) then continue end
        local base = companySize(company, hero:skill(C.skill.wisdom), hero:rawPrimary(1))
        local amount = math.min(maxRecruits, base * hero:equipped(company.relic) * factor)
        if amount == 0 or army:count(company.unit) + amount > maxStack then continue end
        if not army:add(company.unit, amount) then hero:offerTroops(company.unit, amount) end
    end
end

local function allowance(): number
    return G.measure("limit", maxStack, { level = W.game.difficulty, low = 1 })
end

local function earnings(hero: W.Hero, player: W.Player, factor: number): number
    -- The standalone dividend supplies the equipped Emblem's payment.
    local pieces = if G.enabled("weekly_dividend") then 0 else hero:equipped(a.emblemOfCognizance)
    if G.enabled("backpack") then pieces += hero:packed(a.emblemOfCognizance) end
    if pieces == 0 then return 0 end
    local soldiers = 0
    for _, troop in ipairs(hero.army.troops) do soldiers += troop.count end
    if soldiers == 0 then return 0 end
    local each = G.measure("reward", 0, { high = 1000000 })
    local perCopy = math.min(soldiers * each * factor, allowance() * 100)
    local room = maxStack - math.max(0, player:resource(C.resource.gold))
    return math.min(room, perCopy * pieces)
end

local function movement(): number
    return G.measure("duration", 0)
end

local effects: {[number]: () -> string} = {
    [a.surcoatOfCounterpoise] = text.surcoat,
    [a.deadMansBoots] = text.spareBoots,
    [a.pendantOfTotalRecall] = text.experience,
    [a.stoicWatchman] = text.watchman,
    [a.pendantOfSecondSight] = text.secondSight,
    [a.pendantOfHoliness] = text.holiness,
    [a.pendantOfDispassion] = text.dispassion,
    [a.pendantOfFreeWill] = text.freeWill,
    [a.garnitureOfInterference] = text.garniture,
    [a.diplomatsRing] = text.ring,
    [a.orbOfInhibition] = text.orb,
    [a.targOfTheRampagingOgre] = text.shield,
    [a.statesmansMedal] = text.medal,
}

local function describe(e: E.Description, r: E.DescriptionResult)
    if e.kind ~= "artifact" then return end
    for _, company in ipairs(companies) do
        if company.relic ~= e.id then continue end
        local count = companySize(company, 0, 0)
        local unit = if count == 1 then G.name("unit", company.unit) else G.name("units", company.unit)
        local args = { count = count, unit = unit }
        if company.unit == m.archMage then
            Inventory.append(r, text.wisdomRecruits(args))
        elseif company.unit == m.mightyGorgon then
            Inventory.append(r, text.defenseRecruits(args))
        else
            Inventory.append(r, text.weeklyRecruits(args))
        end
    end
    local effect = effects[e.id]
    if effect then
        Inventory.append(r, effect())
    elseif e.id == a.emblemOfCognizance then
        Inventory.append(r, if G.enabled("backpack") then text.backpackPay() else text.soldierPay())
    elseif e.id == a.bootsOfPolarity then
        Inventory.append(r, text.boots({ movement = movement() }))
    end
end

local function medal(e: E.TownCommand, r: E.TownCommandResult)
    if e.origin ~= "activate" or e.step ~= "start" or e.building < 10 or e.building > 13 then return end
    local home = Inventory.slot(e.works.garrison, a.statesmansMedal)
    local payer = if home >= 0 then home else Inventory.slot(e.works.visitor, a.statesmansMedal)
    if payer < 0 then return end
    local faction = e.city.faction
    local special = if faction == 1 or faction == 4 then 17 elseif faction == 5 then 22 else 21
    local plan = r.construction
    for _, id in ipairs({30, 37, special, 15}) do
        if e.works.available[id] then
            plan.buildings[plan.count] = id
            plan.count += 1
        end
    end
    if plan.count == 0 then return end
    r.action = "construct"
    plan.payer = if home >= 0 then "garrison" else "visitor"
    plan.slot = payer
    plan.prompt.kind = "question"
    plan.prompt.count = 1
    plan.prompt.pictures[0].kind = 8
    plan.prompt.pictures[0].number = a.statesmansMedal
    plan.prompt.text = if home >= 0 then text.tradeGarrisonMedal({ count = plan.count })
        else text.tradeVisitorMedal({ count = plan.count })
end

return table.freeze({
    recruitment = recruitment, recruit = recruit, allowance = allowance, earnings = earnings, movement = movement,
    describe = describe, medal = medal,
})
