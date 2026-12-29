--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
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

local function copies(items: {number}, relic: number): number
    local count = 0
    for i = 0, #items - 1 do
        if items[i] == relic then count += 1 end
    end
    return count
end

local function recruit(e: E.Turn, join: E.TurnJoin, factor: number)
    local h = e.hero
    for _, company in ipairs(companies) do
        if bit32.btest(h.inventory.switches, company.mask) then continue end
        local pieces = copies(h.inventory.body, company.relic)
        if pieces == 0 then continue end
        local base = companySize(company, h.skills[C.skill.wisdom], h.raw[1])
        if base == 0 then continue end
        local amount = math.min(maxRecruits, base * pieces * factor)
        local total = amount
        for i = 0, #e.army - 1 do
            if e.army[i].unit == company.unit then total += e.army[i].count end
        end
        if total > maxStack then continue end
        join.units[join.count] = company.unit
        join.amounts[join.count] = amount
        join.count += 1
    end
    if join.count > 0 then join.individual = true end
end

local function allowance(difficulty: number): number
    return G.measure("limit", maxStack, { level = math.clamp(difficulty, 0, 4), low = 1 })
end

local function earnings(e: E.Turn, factor: number): number
    local bag = e.hero.inventory
    -- The standalone dividend supplies the equipped Emblem's payment.
    local pieces = if G.enabled("weekly_dividend") then 0 else copies(bag.body, a.emblemOfCognizance)
    if G.enabled("backpack") then pieces += copies(bag.pack, a.emblemOfCognizance) end
    if pieces == 0 then return 0 end
    local soldiers = 0
    for i = 0, #e.army - 1 do soldiers += e.army[i].count end
    if soldiers == 0 then return 0 end
    local each = G.measure("reward", 0, { high = 1000000 })
    local perCopy = math.min(soldiers * each * factor, allowance(e.difficulty) * 100)
    local room = maxStack - math.max(0, e.wallet.resources[C.resource.gold])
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

local function training(_e: E.Scenario, r: E.ScenarioResult)
    r.speciesTraining = true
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
    describe = describe, training = training, medal = medal,
})
