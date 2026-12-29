--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")

-- Both week options use the same calendar. A profile containing both
-- should make just one draw, using the wandering rules.
local function active(): boolean
    return G.feature() == "wandering_weeks" or not G.enabled("wandering_weeks")
end

local function sample(choices: {number}): number
    if #choices == 0 then return -1 end
    return choices[1 + G.roll(0, #choices - 1)]
end

local function eligible(e: E.CalendarPlan, id: number, ceiling: number): boolean
    return id >= 0 and id < #e.ordinary and e.ordinary[id] and e.wandering[id] > 0
        and e.levels[id] >= 0 and e.levels[id] <= 6 and e.values[id] > 0 and e.values[id] <= ceiling
end

-- Choose a player, then a hero, then a distinct creature kind. Splitting
-- a stack across seven slots still gives its kind a single entry.
local function deployed(e: E.CalendarPlan, ceiling: number): number
    local leaders: {{number}} = {}
    local roster: {{number}} = {}
    for i = 1, #e.alive do leaders[i] = {} end
    for hero = 0, #e.owners - 1 do
        local owner = e.owners[hero]
        if owner < 0 or owner >= #e.alive or not e.alive[owner] then continue end
        local kinds: {number} = {}
        for slot = 0, 6 do
            local id = e.troops[7 * hero + slot]
            if eligible(e, id, ceiling) and not table.find(kinds, id) then
                table.insert(kinds, id)
            end
        end
        if #kinds > 0 then
            table.insert(roster, kinds)
            table.insert(leaders[owner + 1], #roster)
        end
    end
    local seats: {number} = {}
    for seat, heroes in ipairs(leaders) do
        if #heroes > 0 then table.insert(seats, seat) end
    end
    local player = sample(seats)
    if player < 0 then return -1 end
    local hero = sample(leaders[player])
    return sample(roster[hero])
end

local function drawCreature(e: E.CalendarPlan, fromArmy: boolean): number
    local azure = e.values[C.creature.azureDragon]
    local ceiling = if azure > 0 then azure else 2147483647
    if fromArmy then
        local subject = deployed(e, ceiling)
        if subject >= 0 then return subject end
        local blood = e.values[C.creature.bloodDragon]
        ceiling = (if blood > 0 then blood else 12000) - 1
    end

    local last = -1
    if e.current == "monster" or e.current == "player" then
        last = e.subject
    elseif e.previous == "monster" or e.previous == "player" then
        last = e.preceding
    end
    local choices: {number} = {}
    for id = 0, #e.ordinary - 1 do
        if id ~= last and eligible(e, id, ceiling) then table.insert(choices, id) end
    end
    if #choices == 0 and eligible(e, last, ceiling) then table.insert(choices, last) end
    return sample(choices)
end

local function schedule(e: E.CalendarPlan, r: E.CalendarPlanResult)
    if not active() or e.phase == "seer" or e.story.requested then return end
    if e.phase == "sample" then
        r.kind = "monster"
    elseif e.grail then
        r.kind = "inferno"
    elseif e.current == "monster" then
        r.kind = "resource"
    elseif e.current == "resource" then
        r.kind = "player"
    else
        r.kind = "monster"
    end
    if e.phase == "refresh" and r.kind == e.pending then
        r.decision = "keep"
        return
    end
    r.decision = "set"
    if r.kind == "resource" then
        r.subtype = G.roll(0, 6)
    elseif r.kind == "inferno" then
        r.subtype = C.creature.imp
    else
        local subject = drawCreature(e, r.kind == "player")
        if subject < 0 then
            r.decision = "pass"
        else
            r.subtype = subject
        end
    end
end

local week = T.monster_weeks
local resources = table.freeze({week.wood, week.mercury, week.ore, week.sulfur, week.crystal, week.gems, week.gold})
local stats = table.freeze({week.attack, week.defense, week.minDamage, week.maxDamage, week.health, week.speed, week.growth})

local function resourceWeek(e: E.Calendar, r: E.CalendarResult)
    local id = e.subtype
    if id < 0 or id >= #resources then return end
    r.production = G.measure("growth", 1, {level = e.week, low = 1, high = 100, resource = id, quantity = 1})
    r.placements = G.measure("limit", e.width, {level = e.week, high = 48, resource = id, quantity = 1})
    r.minimum = G.measure("reward", 3, {level = e.week, low = 1, high = 4095, resource = id, quantity = 1})
    r.maximum = G.measure("reward", 6, {level = e.week, low = r.minimum, high = 4095, resource = id, quantity = 1})

    local title = week.resource({resource = resources[id + 1]()})
    local production = if r.production == 1 then week.usual()
        elseif r.production == 2 then week.double() else week.multiply({factor = r.production})
    local report = title .. "\n" .. production
    if r.placements > 0 then report ..= " " .. week.supplies() end
    r.forecast = title
    r.report = report
end

local function creatureWeek(e: E.Calendar, r: E.CalendarResult)
    local title = week.creature({creature = e.single})
    local report = title .. "\n" .. e.plural
    if e.kind == "inferno" then
        r.companion = C.creature.familiar
        report ..= " " .. week.companions({familiars = e.familiars})
    end
    for i = 0, #e.stats - 1 do
        if e.stats[i] <= 0 then continue end
        local bonus = G.measure(if i == 6 then "growth" else "power", e.stats[i], {
            level = e.week, high = 1000000, creature = e.subtype, quantity = 1,
        })
        r.extra[i] = bonus
        if bonus > 0 then report ..= "\n" .. stats[i + 1]({amount = bonus}) end
    end
    r.forecast = title
    r.report = report

    local ceiling = if e.dragon > 0 then e.dragon else 12000
    if e.value >= ceiling or e.subtype == C.creature.ghost then return end
    r.refugees = true
    r.placements = G.measure("limit", e.width, {level = e.week, high = 48, creature = e.subtype, quantity = 1})
    local growth = math.clamp(e.stats[6] + r.extra[6], 0, 2147483647)
    local count = G.measure("reward", growth, {level = e.week, low = 1, high = 4095, creature = e.subtype, quantity = 1})
    r.minimum = count
    r.maximum = count
    r.wandering = G.feature() == "wandering_weeks"
    r.hostility = 4
    r.ceiling = 10
    if e.banner then r.bannerOdds = 10 end
end

local function describe(e: E.Calendar, r: E.CalendarResult)
    if not active() then return end
    if e.phase == "notice" then
        local text = if e.first then week.first() else e.report
        if e.seer ~= "" and G.enabled("mysticism") then
            text ..= "\n\n" .. T.mysticism.weekReminder({hero = e.seer, forecast = e.next})
        end
        r.text = text
    elseif e.kind == "resource" then
        resourceWeek(e, r)
    elseif e.kind ~= "ordinary" then
        creatureWeek(e, r)
    end
end

local function endTurn(e: E.ScreenCommand, r: E.ScreenCommandResult)
    if active() and e.screen == "adventure" and e.device == "right" and e.down and e.role == "endTurn" then
        r.action = "panel"
        r.panel = "week"
    end
end

return table.freeze({ schedule = schedule, describe = describe, endTurn = endTurn })
