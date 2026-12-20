--!strict
-- ERA Scripts 725
local api = require("./api")

local function bounty(e: api.Bounty, r: api.BountyResult)
    local capacity = math.min(8, e.tiles // 5000 + 1)
    if e.human and e.day >= math.max(8, e.nextDay) and e.active < capacity and e.roll < 25 then
        r.spawn = true
        r.reward = math.min(1000000, ((e.day-1) // 7 + 1) * 750)
        r.experience = math.min(1000000, e.day * 300)
        r.equipment = math.min(64, (e.day-1) // 28 + 1)
        r.patrol = 10
        r.nextDay = e.day + 3
        r.grant.wood, r.grant.ore, r.grant.gold = 30, 30, 30000
        r.grant.mercury, r.grant.sulfur, r.grant.crystal, r.grant.gems = 15, 15, 15, 15
    end
end

local function army(e: api.RogueArmy, r: api.RogueArmyResult)
    local budget = e.day * 1300
    local substitute = {[120]=123, [121]=127, [145]=125, [146]=129}
    for i = 0, 3 do
        local draw = e.draws[i]
        local unit = draw // 10 * 14 + draw % 10
        if unit >= 126 then unit += 11 end
        unit = substitute[unit] or unit
        local fight = math.max(1, e.fight[unit])
        local count = math.clamp(budget // (4-i) // fight, 1, 32767)
        budget -= count * fight
        r.units[i], r.counts[i] = unit, count
    end
    r.book = e.knowledge > 3
    r.spells = math.min(50, e.knowledge // 3 + 1)
    r.maxLevel = math.max(2, math.min(e.knowledge, e.wisdom + 2))
end

local function reinforce(e: api.RogueDay, r: api.RogueDayResult)
    r.grant.wood, r.grant.ore, r.grant.gold = 2, 2, 1000
    r.grant.mercury, r.grant.sulfur, r.grant.crystal, r.grant.gems = 1, 1, 1, 1
    r.experience = 300
    for i = 0, 6 do
        if e.tier[i] >= 0 then r.increase[i] = e.rolls[i] % math.max(1, 5-e.tier[i]) end
    end
end

local function reward(e: api.BountyReward, r: api.BountyRewardResult)
    r.offer = e.human and e.freeSlot
    r.hire = not e.human and e.freeSlot and (e.loser > e.winner or e.loser >= 15)
    r.payment = e.gold
end

return { onBounty = bounty, onRogueArmy = army, onRogueDay = reinforce, onBountyReward = reward }
