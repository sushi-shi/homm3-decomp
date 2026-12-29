--!strict
local E = require("../api/events")
local G = require("../api/game")
local W = require("../api/world")
local roster = require("./rival_roster")

local function wild(e: E.Turn, r: E.TurnResult)
    if e.phase ~= "begin" or not e.first or e.weekday ~= 1 or e.week < 2 or e.week == e.handicapWeek then return end
    if e.subject == "summary" then
        r.walk = "objects"
        r.claimWeek = true
        r.objects.count = 1
        local monsters = r.objects.rows[0]
        monsters.kind = 54
        monsters.subtype = -1
        monsters.exposedOnly = true
        monsters.together = false
    elseif e.subject == "object" and e.site.kind == 54 then
        local m = e.monster
        if m.tier < 0 or m.noGrowth or m.count < 1 or m.count >= 4000 or e.week < (m.tier + 1) // 2 then return end
        local extra = G.measure("growth", m.growth, {
            level = m.tier + 1, low = if e.week > 4 then 1 else 0, high = 4000 - m.count,
        })
        if extra > 0 then r.monster.count = m.count + extra end
    end
end

local function aggression(_e: E.Scenario, r: E.ScenarioResult)
    r.searchDistance = 64000
    r.searchSlot = 0
end

-- The computer's first heroes arrive with experience.
local function veterans(e: E.TurnStarted, _: E.TurnStartedResult)
    if not e.first or W.game.day ~= 1 then return end
    for _, hero in ipairs(W.game.heroes) do
        local owner = hero.owner
        if not owner or owner.human or not owner.alive then continue end
        local gain = G.measure("reward", 0, {rank = W.game.difficulty, level = hero.level, high = 1000000})
        if gain > 0 then hero:addExperience(gain) end
    end
end

local function targets(e: E.AITown, r: E.AITownResult)
    if not e.rival or not (e.neutral or e.human) then return end
    if G.enabled("hostile_ai") then r.value = if e.neutral then 500000 else 5000000 end
    if G.enabled("town_intelligence") then r.radius = 5 end
end

-- Top up the first ally who needs help. A player can give only its
-- surplus, so the next ally cannot send the same supplies back.
local reserve = {20, 10, 20, 10, 10, 10, 5000, 10}
local function share(e: E.Turn, r: E.TurnResult)
    if e.phase ~= "settle" or e.subject ~= "summary" or not roster.computer(e) then return end
    local team = e.players[e.player].team
    if team < 0 then return end
    for step = 1, #e.players - 1 do
        local id = (e.player + step) % #e.players
        local ally = e.players[id]
        if not ally.alive or ally.human or ally.team ~= team then continue end
        for i, minimum in ipairs(reserve) do
            local stock = 2147483647 - ally.capacity[i - 1]
            local surplus = e.wallet.resources[i - 1] - minimum
            if stock >= minimum or surplus <= 0 then continue end
            r.transfer.amount[i - 1] = math.min(minimum - stock, surplus)
            r.transfer.enabled = true
            r.transfer.to = id
        end
        if r.transfer.enabled then return end
    end
end

return table.freeze({wild = wild, aggression = aggression, veterans = veterans, targets = targets, share = share})
