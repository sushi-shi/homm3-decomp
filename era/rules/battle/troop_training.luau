--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local N = require("./battle_numbers")
local c = C.creature
local trainingBanner = 5

-- Any of the first six features enables persistent stacks. Neutral-only
-- battles use the same rank sheet without keeping a hero's army records.
local owners = table.freeze({
    "stack_experience", "battle_training", "basic_ranks", "elite_training", "banner_orders", "army_training",
    "neutral_training", "guard_talents", "veteran_guards",
})

local function handles(): boolean
    local current = G.feature()
    for _, name in ipairs(owners) do
        if current == name then return true end
        if G.enabled(name) then return false end
    end
    return false
end

local function enable(_e: E.Scenario, r: E.ScenarioResult)
    if not handles() then return end
    r.persistentRanks = true
    r.battleTraining = G.enabled("battle_training")
    if G.enabled("basic_ranks") then r.basicRanks = true end
    if G.enabled("elite_training") then r.halfSeventh = true end
end

local function rates(e: E.TrainingRates, r: E.TrainingRatesResult)
    if not handles() then return end
    local d = e.difficulty
    r.rates.army = (d + 1) * 100
    r.rates.garrison = if d == 0 then 10 else d * 25
    r.rates.base = if d == 0 then 50 else d * 100
    r.rates.human = 100
end

local function budget(e: E.TrainingBudget, r: E.TrainingBudgetResult)
    if not handles() then return end
    local total = 0
    for id = 0, #e.owned - 1 do
        if not e.owned[id] then continue end
        local delta = e.current[id] - e.baseline[id] + e.rates.base
        local gain = math.max(0, delta * e.rates.army // 100)
        r.army[id] = math.min(N.maximum, gain)
        total += gain
    end
    r.garrison = math.min(N.maximum, total * e.rates.garrison // 100)
end

-- Some imported stacks have the high bit set in their unsigned XP word.
local function points(experience: number): number
    return if experience < 0 then experience + 4294967296 else experience
end

local function position(profile: E.StackProfileResult, xp: number): number
    if xp == profile.steps[11] then return 11 end
    local rank = 0
    while rank < 10 and xp >= profile.steps[rank + 1] do rank += 1 end
    return rank
end

local function advanced(unit: number): boolean
    return (unit >= c.azureDragon and unit <= c.rustDragon)
        or (unit >= c.supremeArchangel and unit <= c.sacredPhoenix)
        or (unit >= c.emissaryOfWar and unit <= c.emissaryOfLore)
        or unit == c.dracolich
end

local steps = table.freeze({0, 1000, 2000, 3200, 4600, 6200, 8000, 10000, 12200, 14700, 17500})
local reserve = table.freeze({12250, 21000, 26250, 28000, 26250, 21000, 12250, 14700})
local portion = table.freeze({50, 45, 40, 35, 30, 25, 20, 20})

local function profile(e: E.StackProfile, r: E.StackProfileResult)
    if not handles() then return end
    -- A Metamorph keeps its original thresholds in every form. The extra
    -- reserve at rank ten absorbs recruits without granting new abilities.
    local current = if advanced(e.creature) then 8 else e.tier
    local tier = if e.metamorphTier > 0 then e.metamorphTier else current
    local limit = if tier == 8 then 147000 else tier * steps[11]
    for i, threshold in ipairs(steps) do
        r.steps[i - 1] = threshold * limit // steps[11]
    end
    r.steps[11] = limit + reserve[tier]
    r.rank = position(r, points(e.experience))
    r.single = limit * portion[tier] // 100
    if e.creature == c.skeleton or e.creature == c.skeletonWarrior then
        r.share = 50
    elseif e.halfSeventh and current >= 7 then
        r.share = G.measure("reward", 100, {of = "elite_training", rank = current, high = 100})
    else
        r.share = 100
    end
end

local function train(e: E.StackTraining, r: E.StackTrainingResult)
    if not handles() then return end
    local p, amount = e.profile, e.value
    local limit = p.steps[11]
    local xp = points(e.experience)
    if e.mode == "set" then
        xp = amount
    elseif e.mode == "add" then
        xp += amount
    elseif e.mode == "rank" or e.mode == "offset" then
        local rank = math.clamp(amount + (if e.mode == "offset" then p.rank else 0), 0, 11)
        r.changedRank = rank ~= p.rank
        xp = p.steps[rank]
    elseif e.mode == "shift" then
        -- Keep the progress earned within the old rank up to the new rank's end.
        local old = math.min(p.rank, 10)
        local rank = old + amount
        if rank < 0 then
            xp = 0
        elseif rank > 10 then
            xp = limit
        else
            local ceiling = if rank == 10 then limit else p.steps[rank + 1] - 1
            xp = math.min(ceiling, p.steps[rank] + xp - p.steps[old])
        end
    elseif e.mode == "grant" then
        xp += math.max(0, amount)
    elseif e.mode == "hero" or e.mode == "drill" then
        -- Drill budgets already include their rate. The banner boosts
        -- the award after the per-battle limit has been applied.
        local rate = if e.mode == "hero" then e.rate else 100
        local scaled = math.modf(amount * rate * p.share / 10000)
        local gain = math.min(p.single, scaled)
        xp += gain
        if e.banner == trainingBanner then xp += math.modf(gain / 2) end
    end
    r.experience = math.clamp(xp, 0, limit)
end

local function lesson(e: E.BattleAction, r: E.BattleActionResult)
    if e.stage == "measure" and e.training and not e.battle.placement
        and e.actor.generation ~= 0 and e.actor.life == "alive" then
        r.measure = e.order == "melee" or e.order == "shoot" or e.order == "cast"
    end
end

local function award(e: E.BattleExperience, r: E.BattleExperienceResult)
    if not handles() or e.troops < 1 then return end
    local p = e.profile
    local tier = if e.elite then 8 else e.tier
    local rate = G.measure("reward", e.rate * p.share, {of = "battle_training", rank = tier, high = 100000000})
    -- The host supplies the quotient and remainder of fight value per
    -- survivor. Apply tier and banner fractions before rounding the gain.
    local factor = (if e.banner == trainingBanner then 3 else 2) * rate
    local remainder = N.divideProduct(e.defeated, factor, e.troops, 0)
    local gain = (e.defeatedShares * factor + remainder) // (20000 * tier)
    r.experience = math.clamp(e.experience + gain, 0, p.steps[11])
    r.rank = position(p, r.experience)
    r.promoted = math.min(10, r.rank) > math.min(10, p.rank)
    if r.promoted then r.notice = T.stack_experience.promoted() end
end

local function settlement(e: E.BattleReward, r: E.BattleRewardResult)
    if e.stage == "final" and e.training then
        r.ranks = if e.surrendered then "both" else "survivors"
    end
end

return table.freeze({
    handles = handles,
    enable = enable,
    rates = rates,
    budget = budget,
    points = points,
    profile = profile,
    train = train,
    lesson = lesson,
    award = award,
    settlement = settlement,
})
