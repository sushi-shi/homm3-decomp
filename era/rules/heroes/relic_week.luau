--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local Inventory = require("./relic_inventory")
local Gifts = require("./relic_gifts")
local Roster = require("./companion_roster")

local a, m, spell = C.item, C.creature, Inventory.spell
local text = T.artifact_boost
local maxStack = 2147483647

-- A continuation identifies either the next weekly service or the precise
-- offer on the screen. The skill and creature travel with the question so
-- accepting never draws a second time.
local step = {
    recruits = 0, duplicate = 1, earnings = 2, survey = 3, training = 4, lesson = 5,
    boots = 6, school = 7, ring = 8, orb = 9, ogres = 10,
    buySteps = 11, buyTroops = 12, faceOgres = 13, learnSchool = 100, twice = 200, freeAttack = 400,
}

type Prize = "stow" | "spell" | "lesson" | "reveal" | "encounter" | "twice" | "freeAttack"
local function grant(prize: E.TurnPrize, kind: Prize, id: number, amount: number)
    prize.kind = kind
    prize.id = id
    prize.amount = amount
end

local function question(r: E.TurnResult, relic: number, receipt: number, message: string)
    r.step = receipt
    r.prompt.kind = "question"
    r.prompt.count = 1
    r.prompt.pictures[0].kind = 8
    r.prompt.pictures[0].number = relic
    r.prompt.text = message
end

local ranged = {
    [m.archer] = m.marksman, [m.woodElf] = m.grandElf, [m.gremlin] = m.masterGremlin,
    [m.gog] = m.magog, [m.beholder] = m.evilEye, [m.orc] = m.orcChieftain,
    [m.lizardman] = m.lizardWarrior, [m.airElemental] = m.stormElemental,
}

local function graduate(unit: number, sight: boolean, will: boolean, doubled: boolean): number?
    if sight and ranged[unit] then return ranged[unit] end
    if will then
        if unit == m.peasant then return m.rogue end
        if unit == m.goldGolem then return m.diamondGolem end
        if unit == m.ironGolem then return if doubled then m.diamondGolem else m.goldGolem end
        if unit == m.stoneGolem then return if doubled then m.goldGolem else m.ironGolem end
    end
    return nil
end

-- Pass no draft when deciding whether to offer the Diplomat's Ring trade.
local function firstTier(e: E.Turn, factor: number, r: E.TurnResult?): boolean
    local found = false
    for i = 0, #e.army - 1 do
        local stack = e.army[i]
        if stack.level ~= 0 or stack.count <= 0 or stack.count == maxStack then continue end
        found = true
        if r then
            local growth = math.min(stack.count, Gifts.allowance(e.difficulty)) * factor
            r.army[i].count = math.min(maxStack - stack.count, growth)
        end
    end
    return found
end

local holy = {
    { spell = spell.destroyUndead, wisdom = 1 }, { spell = spell.cure, wisdom = 0 },
    { spell = spell.resurrection, wisdom = 2 }, { spell = spell.bless, wisdom = 0 },
    { spell = spell.prayer, wisdom = 2 },
}
local function holySpell(h: E.TurnHero): number?
    local pool: {number} = {}
    for _, lesson in ipairs(holy) do
        if not h.spells[lesson.spell] and h.skills[C.skill.wisdom] >= lesson.wisdom then
            table.insert(pool, lesson.spell)
        end
    end
    if #pool == 0 then return nil end
    return pool[G.roll(0, #pool - 1) + 1]
end

local function school(h: E.TurnHero, r: E.TurnResult): boolean
    local pool: {number} = {}
    for id = C.skill.fireMagic, C.skill.earthMagic do
        if h.skills[id] < 3 and (not h.full or h.skills[id] > 0) then table.insert(pool, id) end
    end
    if #pool == 0 then return false end
    local lesson = pool[G.roll(0, #pool - 1) + 1]
    question(r, a.garnitureOfInterference, step.learnSchool + lesson,
        text.tradeGarniture({ skill = G.name("skill", lesson) }))
    return true
end

local twice, freeHit = 32768, 65536
local function orb(e: E.Turn, r: E.TurnResult): boolean
    local both = bit32.bor(twice, freeHit)
    local pool: {number} = {}
    for i = 0, #e.army - 1 do
        local stack = e.army[i]
        if stack.count > 0 and Roster.eligible(stack.unit) and bit32.band(e.hero.attributes[i], both) ~= both then
            table.insert(pool, i)
        end
    end
    if #pool == 0 then return false end
    local index = pool[G.roll(0, #pool - 1) + 1]
    local unit = e.army[index].unit
    local flags = bit32.band(e.hero.attributes[index], both)
    local two = flags == freeHit or (flags == 0 and G.roll(0, 1) == 1)
    local args = { units = G.name("units", unit) }
    question(r, a.orbOfInhibition, (if two then step.twice else step.freeAttack) + unit,
        if two then text.tradeDoubleStrike(args) else text.tradeFreeAttack(args))
    return true
end

-- Declining resumes immediately at the next service. Accepting consumes
-- the worn copy and returns the next step for a fresh inventory snapshot.
local function resume(e: E.Turn, r: E.TurnResult, factor: number, movement: number): number?
    local receipt = e.step
    if receipt < step.buySteps or receipt == step.faceOgres then return receipt end
    if not e.interactive then return nil end
    local relic: number
    local order: number
    if receipt == step.buySteps then
        relic = a.bootsOfPolarity
        order = step.school
    elseif receipt == step.buyTroops then
        relic = a.diplomatsRing
        order = step.orb
    elseif receipt >= step.learnSchool and receipt < step.twice then
        relic = a.garnitureOfInterference
        order = step.ring
    elseif receipt >= step.twice then
        relic = a.orbOfInhibition
        order = step.ogres
    else
        return nil
    end
    if e.reply == 0 then return order end
    local slot = Inventory.slot(e.hero.inventory.body, relic)
    if slot < 0 then return nil end
    if relic == a.bootsOfPolarity then
        r.hero.movement = movement
    elseif relic == a.diplomatsRing then
        if not firstTier(e, factor, r) then return nil end
    elseif relic == a.garnitureOfInterference then
        grant(r.hero.prize, "lesson", receipt - step.learnSchool, 0)
    else
        local two = receipt < step.freeAttack
        local unit = receipt - (if two then step.twice else step.freeAttack)
        if unit > m.dracolich then return nil end
        grant(r.hero.prize, if two then "twice" else "freeAttack", unit, 0)
    end
    r.use.gain = "exchange"
    r.use.slot = slot
    r.step = order
    return nil
end

local function powers(e: E.Turn, r: E.TurnResult)
    if not Inventory.weekly(e, r) then return end
    local h = e.hero
    local bag = h.inventory
    local function worn(id: number): boolean
        return Inventory.slot(bag.body, id) >= 0
    end
    local factor = if worn(a.surcoatOfCounterpoise) then 2 else 1
    local movement = if e.interactive and worn(a.bootsOfPolarity)
        then math.min(Gifts.movement() * factor, maxStack - math.max(0, h.movement)) else 0
    local order = resume(e, r, factor, movement)
    if order == nil then return end

    if order <= step.recruits then
        Gifts.recruit(e, r.join, factor)
        if r.join.count > 0 then
            r.step = step.duplicate
            return
        end
    end
    if order <= step.duplicate and worn(a.deadMansBoots)
        and Inventory.slot(bag.pack, -1) >= 0 and Inventory.slot(bag.pack, a.deadMansBoots) < 0 then
        grant(r.hero.prize, "stow", a.deadMansBoots, 0)
        r.step = step.earnings
        return
    end
    if order <= step.earnings then
        local amount = Gifts.earnings(e, factor)
        if amount > 0 then
            r.payment.change[C.resource.gold] = amount
            r.step = step.survey
            return
        end
    end
    if order <= step.survey and h.placed and worn(a.stoicWatchman) then
        grant(r.hero.prize, "reveal", 0, if factor == 2 then 42 else 30)
        r.step = step.training
        return
    end
    if order <= step.training then
        local sight, will = worn(a.pendantOfSecondSight), worn(a.pendantOfFreeWill)
        for i = 0, #e.army - 1 do
            if e.army[i].count == 0 then continue end
            local upgrade = graduate(e.army[i].unit, sight, will, factor == 2)
            if upgrade then
                Inventory.upgrade(r.army[i], upgrade)
                r.step = step.lesson
            end
        end
        if r.step ~= 0 then return end
    end
    if order <= step.lesson and worn(a.pendantOfHoliness) and worn(a.spellBook) then
        local lesson = holySpell(h)
        if lesson then
            grant(r.hero.prize, "spell", lesson, 0)
            r.step = step.boots
            return
        end
    end
    if order <= step.boots and movement > 0 then
        question(r, a.bootsOfPolarity, step.buySteps, text.tradeBoots({ movement = movement }))
        return
    end
    if e.interactive and order <= step.school and worn(a.garnitureOfInterference) and school(h, r) then return end
    if e.interactive and order <= step.ring and worn(a.diplomatsRing) and firstTier(e, factor, nil) then
        question(r, a.diplomatsRing, step.buyTroops, text.tradeRing())
        return
    end
    if e.interactive and order <= step.orb and worn(a.orbOfInhibition) and orb(e, r) then return end
    if h.placed and worn(a.targOfTheRampagingOgre) then
        local count = 30 * factor
        if e.interactive and order ~= step.faceOgres then
            r.step = step.faceOgres
            r.prompt.kind = "notice"
            r.prompt.text = text.ogresArrive({ count = count })
        else
            grant(r.hero.prize, "encounter", m.ogre, count)
        end
    end
end

return table.freeze({ powers = powers })
