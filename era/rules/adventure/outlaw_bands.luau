--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Goods = require("./mission_goods")
local words = T.bounty_hunting

local function board(e: E.BountyBoard, r: E.BountyBoardResult)
    r.slots = math.clamp(e.tiles // 5000 + 1, 1, 8)
end

local function recruit(e: E.Bounty, r: E.BountyResult)
    if e.day < 8 or e.day < e.nextDay or G.roll(1, 4) ~= 1 then return end
    local week = (e.day - 1) // 7 + 1
    r.spawn = true
    r.reward = G.measure("reward", 0, {rank = week, low = 1})
    r.experience = math.min(2147483647, e.day * 300)
    r.equipment = math.min(64, (e.day - 1) // 28 + 1)
    r.patrol = 10
    r.nextDay = math.min(2147483647, e.day + G.measure("duration", 0, {low = 1}))
    Goods.supply(r.grant, 30, 15, 30000)
end

local function kit(e: E.RogueKit, r: E.RogueKitResult)
    local specialist = e.specialty == 3 and e.subject >= 0 and e.subject < 70
    r.book = e.knowledge > 3
    r.learns = e.book or r.book or specialist
    if r.learns then
        r.spells = math.clamp(e.knowledge // 3 + 1, 1, 70)
        r.maxLevel = math.clamp(math.min(e.knowledge, e.wisdom + 2), 2, 5)
    end
end

local function gift(_e: E.RogueGift, r: E.RogueGiftResult)
    r.rarity = 2 * G.roll(1, 2)
end

-- The first eight factions each have ten consecutive creatures in the
-- first five tiers. Conflux and the wandering troops have gaps.
local extraTroops = {
    {112, 113, 114, 115, 116, 117, 118, 119, 123, 127},
    {137, 138, 139, 140, 141, 142, 143, 144, 125, 129},
}

local function army(e: E.RogueArmy, r: E.RogueArmyResult)
    local budget = e.day * 1300
    for i = 0, 3 do
        local group = G.roll(0, 9)
        local slot = G.roll(0, 9)
        local unit = if group < 8 then group * 14 + slot else extraTroops[group - 7][slot + 1]
        if e.fight[unit] <= 0 then unit = C.creature.rogue end
        local value = math.max(1, e.fight[unit])
        r.units[i] = unit
        r.counts[i] = math.clamp(budget // (4 - i) // value, 1, 1000000)
        budget -= r.counts[i] * value
    end
end

local function provision(e: E.RogueDay, r: E.RogueDayResult)
    if e.phase == "income" then
        Goods.supply(r.grant, 2, 1, 1000)
        r.experience = 300
        return
    end
    for i = 0, #e.tier - 1 do
        if e.tier[i] >= 0 then
            local limit = G.measure("growth", 0, {level = e.tier[i] + 1, high = 1000000})
            r.increase[i] = math.min(100, G.roll(0, limit))
        end
    end
end

local function news(e: E.BountyNews, r: E.BountyNewsResult)
    r.close = words.close()
    if e.kind == "wanted" then
        r.lines[0] = words.wanted()
        r.lines[1] = e.hero
        r.lines[2] = words.bounty()
        r.lines[3] = words.reward({gold = e.reward})
    elseif e.kind == "kingdom" then
        r.lines[0] = words.townTaken()
        r.lines[1] = words.newKingdom()
    else
        r.message = words.disbanded()
    end
end

local function claim(e: E.BattleReward, r: E.BattleRewardResult)
    if e.stage ~= "final" or not e.finishHeroes or e.winner < 0 or e.loser < 0 or e.bounty <= 0 then
        return
    end
    local captive = e.defeated and not e.retreated and not e.surrendered and e.canHire and e.room
    r.claim = true
    if not e.human and captive and (e.loserLevel > e.level or e.loserLevel >= 15) then
        r.hire = true
        return
    end

    local gold = C.resource.gold
    r.payment.change[gold] = math.min(e.bounty, Goods.room(e.wallet, gold))
    if not e.interactive then return end

    r.offer = if captive then "captive" else "gold"
    r.title = words.earned()
    r.prompt = if captive then words.chooseReward() else words.collectReward()
    r.hints[0] = words.leader()
    r.hints[1] = words.gold()
    r.hints[2] = words.recruit()
    r.hints[3] = words.collect()
end

return table.freeze({
    board = board, recruit = recruit, kit = kit, gift = gift,
    army = army, provision = provision, news = news, claim = claim,
})
