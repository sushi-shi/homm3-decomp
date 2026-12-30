--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Site = require("./site_codes")
local A = require("./site_offers")
local W = require("../api/world")
local journal = require("./cave_journal")

local trapped, upgrade, materials = 1, 2, 3
local rare = table.freeze({C.resource.mercury, C.resource.sulfur, C.resource.crystal, C.resource.gems})

local function enable(_e: E.Coffers, r: E.CoffersResult)
    r.traps = true
end

local function fill(e: E.ChestFill, r: E.ChestFillResult)
    if e.subtype ~= 1 then return end
    local seed = r.rolls
    local trapChance = G.measure("chance", 0)
    local training = trapChance + (10000 - trapChance) * 3 // 5
    local roll = A.percentile(trapChance, training)
    seed[0] = if roll <= trapChance then trapped elseif roll <= training then upgrade else materials
    if seed[0] == trapped then
        seed[5] = G.roll(0, 3)
        r.artifacts = true
    end

    -- Every chest needs a fallback if the map bans its artifacts or
    -- the visitor has no troops within the training budget.
    local bonus = G.roll(1, 100)
    seed[1] = if bonus <= 2 then 6 elseif bonus <= 9 then 5 else G.roll(2, 4)
    seed[2] = rare[1 + G.roll(0, 3)]
    seed[3] = if seed[1] <= 2 then 3 elseif seed[1] == 3 then 1
        elseif seed[1] == 4 then 2 * G.roll(0, 1) else G.roll(0, 3)
end

local function trap(cache: E.AdventureCache, r: E.AdventureUseResult): boolean
    local seed = cache.rolls
    if seed[6] < C.item.centaurAxe or seed[7] < C.item.centaurAxe then return false end
    local text = T.trapped_chests
    if cache.available < 2 then
        r.mode = "refuse"
        r.text = text.full()
        return true
    end
    local change = A.offer(r, "give")
    change.mark = "cache"
    change.prize = "artifacts"
    A.picture(r.pictures[0], A.artifact, seed[6])
    A.picture(r.pictures[1], A.artifact, seed[7])
    if cache.mastery[C.skill.luck] >= 3 or cache.mastery[C.skill.intelligence] >= 3 then
        r.text = text.disarmed()
    else
        local effect = seed[5]
        local condition = if effect == 0 then text.disease() elseif effect == 1 then text.poison()
            elseif effect == 2 then text.weakness() else text.slow()
        change.curses = bit32.lshift(1, effect)
        r.text = text.curse({condition = condition})
    end
    return true
end

local function trainingOffer(e: E.AdventureUse, r: E.AdventureUseResult, amount: number): boolean
    local visit, cache = e.offer.visit, e.cache
    local gold = G.measure("reward", 0, {rank = amount})
    local budget = G.measure("limit", gold)
    local slot, best = -1, 0
    for i = 0, #visit.army - 1 do
        local stack = visit.army[i]
        if stack.unit < 0 or stack.count <= 0 or cache.upgrades[i] < 0 or cache.upgrades[i] == stack.unit then continue end
        local cost = cache.prices[i] * stack.count
        if cost > best and cost <= budget then
            best = cost
            slot = i
        end
    end
    if slot < 0 then return false end

    A.prizes(r, if best >= gold then 2 else 1)
    r.options[0].change.payment.change[C.resource.gold] = gold
    local training = r.options[1].change
    training.prize = "upgrade"
    training.prizeId = slot
    local old = visit.army[slot]
    r.text = T.trapped_chests.upgrade({
        troops = A.troops(old.unit, old.count),
        upgrade = G.name(if old.count == 1 then "unit" else "units", cache.upgrades[slot]),
    })
    A.picture(r.pictures[0], C.resource.gold, gold)
    A.picture(r.pictures[1], A.unit, cache.upgrades[slot])
    return true
end

local function treasure(e: E.AdventureUse, r: E.AdventureUseResult)
    local visit = e.offer.visit
    if visit.object ~= Site.chest or visit.subtype ~= 1 then return end
    local seed = e.cache.rolls
    if seed[0] == 0 then
        r.mode = "refuse"
        return
    end
    if seed[0] == trapped and trap(e.cache, r) then return end
    local amount = seed[1] * (if journal.mastered(W.game:hero(visit.hero), journal.wealth) then 2 else 1)
    if seed[0] == upgrade and trainingOffer(e, r, amount) then return end

    local material, stat = seed[2], seed[3]
    if material < 0 or material >= 6 or stat < 0 or stat >= 4 then
        r.mode = "refuse"
        return
    end
    local take = A.offer(r, "give")
    take.mark = "cache"
    take.payment.change[material] = 2 * amount
    A.picture(r.pictures[0], material, 2 * amount)
    local increase = if amount >= 5 then 2 else 1
    if e.offer.primary[stat] > 127 - increase then
        r.text = T.trapped_chests.cache()
        return
    end
    A.prizes(r, if visit.level >= 5 then 2 else 1)
    r.options[1].change.primary[stat] = increase
    A.picture(r.pictures[1], A.attack + stat, increase)
    r.text = T.trapped_chests.lesson()
end

-- Bit order matches the four conditions stored with the chest.
local spells = table.freeze({73, 71, 45, 54})
local function curse(e: E.ChestCurse, r: E.ChestCurseResult)
    for i, spell in ipairs(spells) do
        if bit32.btest(e.mask, bit32.lshift(1, i - 1)) then r.spells[i - 1] = spell end
    end
    r.duration = 255
end

return table.freeze({ enable = enable, fill = fill, treasure = treasure, curse = curse })
