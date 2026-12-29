--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local roster = require("./rival_roster")

local maxStock = 2147483647
local recovery, opening, lessons, restrictDoor = 8, 16, 32, 64
local supplyHeroes, townStock, replaceDoor = 1, 2, 3
local fly, dimensionDoor, cure, curse, haste, slow = 6, 8, 37, 42, 53, 54

-- Starting troops and dwelling stock are separate from daily growth.
local allowances = {
    {name = "None", gold = 0, supplies = 0, opening = 0, dwelling = {0, 0, 0}, attack = 0},
    {name = "Easy", gold = 2000, supplies = 1, opening = 30, dwelling = {45, 35, 26}, attack = 8},
    {name = "Normal", gold = 3000, supplies = 2, opening = 40, dwelling = {60, 40, 30}, attack = 9},
    {name = "Hard", gold = 4000, supplies = 3, opening = 60, dwelling = {80, 50, 35}, attack = 10},
    {name = "Extreme", gold = 5000, supplies = 5, opening = 70, dwelling = {90, 60, 40}, attack = 14},
    {name = "Insane", gold = 7000, supplies = 6, opening = 90, dwelling = {120, 100, 50}, attack = 18},
}

-- The map saves the level in the low three bits, followed by switches
-- and two ten-bit dates. A negative plan defers to the launcher.
local function level(plan: number): number
    local n = bit32.extract(plan, 0, 3)
    return if plan < 0 or n > 5 then 0 else n
end

local function payday(plan: number): number
    return if plan < 0 then 1 else bit32.extract(plan, 8, 10)
end

local function rise(plan: number): number
    return if plan < 0 then 0 else bit32.extract(plan, 18, 10)
end

local function paid(c: E.Challenge): boolean
    return level(c.ai) > 0 and c.day >= payday(c.ai)
end

local function recoveryLevel(plan: number): number
    return if bit32.btest(plan, recovery) then level(plan) else 0
end

local function schedule(e: E.Turn, r: E.TurnResult)
    local settings = e.options.ai
    local doors = bit32.btest(settings, restrictDoor)
    local actors = r.actors
    r.walk = "actors"
    actors.scope = "computers"
    actors.doors = if doors and not e.players[e.player].human then "closed" else "open"
    if e.receipts.assisted == e.day then return end
    actors.claim = true

    local start, increase = payday(settings), rise(settings)
    local rank = level(settings)
    if rank > 0 and rank < 5 and increase == e.day and increase >= start then
        rank += 1
        actors.publish = true
        actors.ai = bit32.replace(settings, rank, 0, 3)
    end
    local function pass(towns: boolean, token: number)
        local entry = actors.passes[actors.count]
        entry.towns = towns
        entry.token = token
        actors.count += 1
    end
    local dayOne = e.day == 1 and rank > 0 and bit32.btest(settings, opening)
    if (rank > 0 and e.day >= start) or dayOne then pass(false, supplyHeroes) end
    if dayOne then pass(true, townStock) end
    if doors then pass(false, replaceDoor) end
end

local function aid(e: E.Turn, r: E.TurnResult)
    local settings = e.options.ai
    if e.phase ~= "begin" or e.player < 0 or settings < 0 then return end
    if e.subject == "summary" and not e.afterActors then
        schedule(e, r)
        return
    end
    if not paid(e.options) then return end
    local rank = level(settings)
    local bonus = allowances[rank + 1]
    if not roster.computer(e) then
        if e.subject == "summary" and e.interactive and e.receipts.notice ~= e.day
            and (e.day == payday(settings) or e.day == rise(settings)) then
            r.chat = T.rival_difficulty.aidChanged({level = bonus.name})
            r.dailyNotice = true
        end
        return
    end
    if e.subject == "summary" then
        if e.memory[0] ~= e.day and e.receipts.paid ~= e.day then r.walk = "heroesThenSummary" end
    elseif e.subject == "hero" and e.memory[0] ~= e.day then
        r.hero.movement = G.measure("duration", 0, {
            rank = rank, level = e.hero.level, high = maxStock - math.max(0, e.hero.movement),
        })
        r.memory[0].write = true
        r.memory[0].value = e.day
    elseif e.subject == "afterHeroes" then
        for i = 0, C.resource.gold do
            local amount = if i == C.resource.gold then bonus.gold else bonus.supplies
            r.payment.change[i] = math.min(amount, maxStock - math.max(0, e.wallet.resources[i]))
        end
        r.memory[0].write = true
        r.memory[0].value = e.day
    end
end

-- Re-read the hero after experience, since Knowledge or Intelligence
-- may have increased the number of spell points that fit.
local function magic(e: E.TurnActor, r: E.TurnActorResult)
    local h = e.hero
    local room = math.clamp(math.min(32767, h.maxMana) - h.mana, 0, 32767)
    r.action = "magic"
    r.mana = G.measure("power", 0, {rank = level(e.options.ai), level = h.level, high = room})
    if bit32.btest(e.options.ai, lessons) then
        r.book = true
        r.count = 4
        r.spells[0] = slow
        r.spells[1] = cure
        r.spells[2] = curse
        r.spells[3] = haste
    end
end

local function supply(e: E.TurnActor, r: E.TurnActorResult)
    local c = e.options
    local rank = level(c.ai)
    local row = allowances[rank + 1]
    if e.token == townStock then
        r.action = "grow"
        for i, count in ipairs(row.dwelling) do
            if e.town.dwelling[i - 1] then
                local room = math.max(0, 32767 - e.town.population[i - 1])
                r.troops[i - 1] = math.min(room, count + (if c.doubled then 50 else 0))
            end
        end
    elseif e.token == replaceDoor and e.hero.spells[dimensionDoor] then
        r.action = "exchange"
        r.forget = dimensionDoor
        r.count = 1
        r.spells[0] = fly
    elseif e.token == supplyHeroes then
        if e.cursor ~= 0 then
            magic(e, r)
            return
        end
        r.action = "supply"
        local daily = paid(c)
        local start = c.day == 1 and bit32.btest(c.ai, opening)
        for i = 0, #e.army - 1 do
            local stack = e.army[i]
            if stack.count <= 0 or stack.level < 0 or stack.level >= 7 then continue end
            local extra = 0
            if start and stack.level < 2 and stack.count < 100 then
                extra = row.opening + (if c.doubled then 75 else 0)
            end
            if daily and (rank == 5 or c.day % 2 == 0) then
                extra += G.measure("growth", 0, {
                    rank = rank, level = stack.level + 1, high = maxStock - stack.count - extra,
                })
            end
            r.troops[i] = extra
        end
        if daily then
            local limit = if e.levelLimit > 0 then math.min(e.levelLimit, 74) else 74
            if e.hero.level < limit then
                r.experience = G.measure("reward", 0, {
                    rank = rank, level = e.hero.level, high = maxStock - math.max(0, e.hero.experience),
                })
            end
            r.cursor = 1
        end
    end
end

local function extraLevels(e: E.HeroLevel, r: E.HeroLevelResult)
    if e.phase ~= "lessons" or not e.rival.active or not paid(e.rival.options) then return end
    local rank = level(e.rival.options.ai)
    local points = rank // 2 + (if rank % 2 == 1 then G.roll(0, 1) else 0)
    for _ = 1, points do
        local stats: {number} = {}
        for i = 0, #e.room - 1 do
            if e.room[i] > r.gains[i] and r.gains[i] < 3 then table.insert(stats, i) end
        end
        if #stats == 0 then return end
        local pick = stats[1 + G.roll(0, #stats - 1)]
        r.gains[pick] += 1
        r.action = "grant"
    end
end

local function officers(e: E.OfficerStats, r: E.OfficerStatsResult)
    local rank = level(e.options.ai)
    if not e.ai or not e.commander or rank == 0 then return end
    local divisor = if paid(e.options) then 1 else 2
    local function increase(value: number, percent: number): number
        return math.min(maxStock, value * (100 + percent // divisor) // 100)
    end
    local stats = r.stats
    stats.attack = math.min(maxStock, stats.attack + allowances[rank + 1].attack // divisor)
    stats.defense = math.min(maxStock, stats.defense + (5 + 5 * rank) // divisor)
    stats.hp = increase(stats.hp, 50 + 50 * rank)
    stats.low = increase(stats.low, 25 + 25 * rank)
    stats.high = increase(stats.high, 25 + 25 * rank)
    r.clear = true
end

local function difficultyNote(e: E.DifficultyMenu, r: E.DifficultyMenuResult)
    local settings = e.options.ai
    local first, increase = payday(settings), rise(settings)
    local rank = level(settings)
    local name = allowances[rank + 1].name
    local text = T.rival_difficulty
    local summary = if rank == 0 then text.aid({level = name})
        elseif increase > e.options.day and rank < 5 then
            text.increasingAid({first = first, level = name, rise = increase})
        else text.dailyAid({first = first, level = name})
    r.text = if e.note then summary elseif e.locked then text.locked({summary = summary})
        else text.changeSettings({summary = summary})
end

return table.freeze({
    aid = aid, supply = supply, extraLevels = extraLevels, officers = officers,
    difficultyNote = difficultyNote, recoveryLevel = recoveryLevel,
})
