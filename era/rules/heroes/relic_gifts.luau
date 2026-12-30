--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local W = require("../api/world")
local Inventory = require("./relic_inventory")

local a, m, gift = C.item, C.creature, Inventory.gift
local text = T.artifact_boost
local maxStack = 2147483647
local maxRecruits = 32767 -- The army join decision receives a signed short.
type Company = { relic: C.Item, unit: C.Creature, count: number, mask: number } -- its bit of `Inventory.gift`
local companies: {Company} = {
    { relic = a.birdOfPerception, unit = m.royalGriffin, count = 6, mask = bit32.lshift(1, gift.royalGriffins) },
    { relic = a.sphereOfPermanence, unit = m.bronzeGorgon, count = 1, mask = bit32.lshift(1, gift.bronzeGorgons) },
    { relic = a.orbOfVulnerability, unit = m.archMage, count = 1, mask = bit32.lshift(1, gift.archMages) },
    { relic = a.pendantOfLife, unit = m.sprite, count = 24, mask = bit32.lshift(1, gift.sprites) },
    { relic = a.pendantOfDeath, unit = m.zombieLord, count = 12, mask = bit32.lshift(1, gift.zombieLords) },
}

local function recruitment(e: E.Clicked, r: E.ClickedResult)
    for _, company in ipairs(companies) do
        Inventory.toggle(e, r, company.relic, company.mask, function(stop: boolean, description: string): string
            local args = {description = description}
            return if stop then text.stopRecruitment(args) else text.startRecruitment(args)
        end)
    end
end

local function companySize(company: Company, wisdom: C.Mastery, defense: number): number
    if company.unit ~= m.archMage and company.unit ~= m.bronzeGorgon then return company.count end
    return G.measure("growth", company.count, {
        rank = if company.unit == m.archMage then wisdom else C.mastery.none,
        level = if company.unit == m.bronzeGorgon and defense > 0 and defense <= 249 then defense else 0,
        high = maxRecruits, creature = company.unit, quantity = company.count,
    })
end

-- The companies that answer the hero's relics this week.
local function recruit(hero: W.Hero, factor: number)
    local army = hero.army
    for _, company in ipairs(companies) do
        if Inventory.paused(hero, company.mask) then continue end
        local base = companySize(company, hero:skill(C.skill.wisdom), hero:rawPrimary(C.primary.defense))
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

local effects: {[C.Item]: () -> string} = {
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

local function describe(_: E.Configuring, _r: E.ConfiguringResult)
    local append = Inventory.append
    for _, company in ipairs(companies) do
        local count = companySize(company, C.mastery.none, 0)
        local unit = if count == 1 then G.name("unit", company.unit) else G.name("units", company.unit)
        local args = { count = count, unit = unit }
        append(company.relic, if company.unit == m.archMage then text.wisdomRecruits(args)
            elseif company.unit == m.bronzeGorgon then text.defenseRecruits(args)
            else text.weeklyRecruits(args))
    end
    for id = a.spellbook, a.dragonheart do
        local effect = effects[id]
        if effect then append(id, effect()) end
    end
    append(a.emblemOfCognizance, if G.enabled("backpack") then text.backpackPay() else text.soldierPay())
    append(a.bootsOfPolarity, text.boots({ movement = movement() }))
end

-- A click on the hall. The hero inside pays before the one at the gate. Who
-- declines comes to the plans of the town as usual.
local function medal(e: E.Clicked, r: E.ClickedResult)
    local town, player = e.town, e.player
    if not town or not player or not player.present or town.owner ~= player or e.slot < C.building.villageHall
        or e.slot > C.building.capitolHall then return end
    local function carrier(hero: W.Hero?): W.Piece?
        if not hero or hero.owner ~= player then return nil end
        for _, piece in ipairs(hero.worn) do
            if piece.artifact == a.statesmansMedal then return piece end
        end
        return nil
    end
    local inside = carrier(town.garrison)
    local payment = inside or carrier(town.visitor)
    if not payment then return end
    local faction, b = town.faction, C.building
    local special = if faction == C.faction.rampart or faction == C.faction.necropolis then b.specialBuilding
        elseif faction == C.faction.dungeon then b.extra1 else b.extra0
    local plan: {C.Building} = {}
    for _, id in ipairs({b.dwelling0, b.dwelling0Upg, special, b.resourceSilo}) do
        if not town:has(id) and town:possible(id) then table.insert(plan, id) end
    end
    if #plan == 0 then return end
    local count = {count = #plan}
    local question = if inside then text.tradeGarrisonMedal(count) else text.tradeVisitorMedal(count)
    if not W.ui:ask(question, {C.picture.artifact, a.statesmansMedal}) then return end
    r.handled = true
    if not payment:remove() then return end
    for _, id in ipairs(plan) do town:build(id, true) end
    W.ui:refresh()
end

return table.freeze({
    recruitment = recruitment, recruit = recruit, allowance = allowance, earnings = earnings, movement = movement,
    describe = describe, medal = medal,
})
