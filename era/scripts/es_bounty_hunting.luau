--!strict
--@option 725
-- ERA Scripts 725
local api = require("./api")
local reborn = require("./es_reborn")
local say = require("./text_es725").say

-- Lines 30 to 33.
local function board(e: api.BountyBoard, r: api.BountyBoardResult)
    r.slots = math.min(8, e.tiles // 5000 + 1)
end

-- Lines 217 to 227 and what a new gang costs and brings.
local function bounty(e: api.Bounty, r: api.BountyResult)
    if e.day < 8 or e.day < e.nextDay or api.draw(1, 100) > 25 then return end
    r.spawn = true
    r.reward = ((e.day-1) // 7 + 1) * 750
    r.experience = e.day * 300
    -- Lines 313 to 319 draw once per month even after HE:A4 runs out of space.
    r.equipment = (e.day-1) // 28 + 1
    r.patrol = 10
    r.nextDay = e.day + 3
    r.grant.wood, r.grant.ore, r.grant.gold = 30, 30, 30000
    r.grant.mercury, r.grant.sulfur, r.grant.crystal, r.grant.gems = 15, 15, 15, 15
end

-- Lines 288 to 310, after the experience.
local function kit(e: api.RogueKit, r: api.RogueKitResult)
    r.book = e.knowledge > 3
    r.learns = e.book or r.book or (e.specialty == 3 and e.subject >= 0 and e.subject < 70)
    if not r.learns then return end
    r.spells = e.knowledge // 3 + 1
    r.maxLevel = math.max(2, math.min(5, e.knowledge, e.wisdom + 2))
end

-- Line 316: a treasure or a minor artifact.
local function gift(e: api.RogueGift, r: api.RogueGiftResult)
    r.rarity = api.draw(1, 2) * 2
end

-- Lines 322 to 342.
local substitute = {[120]=123, [121]=127, [145]=125, [146]=129}
-- VR arithmetic wraps at 32 bits. HE:C0 writes the entire count into the slot.
local function signed(value: number): number
    return (value + 2147483648) % 4294967296 - 2147483648
end

local function army(e: api.RogueArmy, r: api.RogueArmyResult)
    local budget = signed(e.day * 1300)
    for i = 0, 3 do
        local town = api.draw(0, 9)
        local unit = town * 14 + api.draw(0, 9)
        if unit >= 126 then unit += 11 end
        unit = substitute[unit] or unit
        local fight = math.max(1, e.fight[unit])
        local count = math.max(1, budget // (4-i) // fight)
        budget = signed(budget - count * fight)
        r.units[i], r.counts[i] = unit, count
    end
end

-- Lines 123 to 136, once for every gang.
local function reinforce(e: api.RogueDay, r: api.RogueDayResult)
    if e.phase == "income" then
        r.grant.wood, r.grant.ore, r.grant.gold = 2, 2, 1000
        r.grant.mercury, r.grant.sulfur, r.grant.crystal, r.grant.gems = 1, 1, 1, 1
        r.experience = 300
        return
    end
    for i = 0, 6 do
        if e.tier[i] >= 0 then r.increase[i] = api.draw(0, math.max(0, 4 - e.tier[i])) end
    end
end

-- A fugitive can still earn the bounty. A tavern slot or a blocked
-- home square rules out recruitment without invalidating the gold.
local function reward(e: api.BattleReward, r: api.BattleRewardResult)
    if e.stage ~= "final" then return end
    if not e.finishHeroes or e.winner < 0 or e.loser < 0 or e.bounty == 0 then return end
    r.claim = true
    -- Lines 572-578 exclude both prizes for computers with a full roster.
    if not e.human and not e.room then return end
    if not e.human and e.canHire and (e.loserLevel > e.level or e.loserLevel >= 15) then
        r.hire = true
        return
    end
    r.payment.change[6] = e.bounty
    if e.interactive then
        r.offer = if e.canHire then "captive" else "gold"
        r.title = say("opt725.r.t1")
        r.prompt = say("opt725.r.t2") .. say(if e.canHire then "opt725.r.t3" else "opt725.r.t4")
        for i = 1, 4 do r.hints[i-1] = say("opt725.r.h" .. i) end
    end
end

local function news(e: api.BountyNews, r: api.BountyNewsResult)
    if e.kind == "wanted" then
        r.lines[0], r.lines[1] = say("opt725.b.t1"), say("opt725.b.t2", {HeroName=e.hero})
        r.lines[2], r.lines[3] = say("opt725.b.t3"), say("opt725.b.t4", {Bounty=e.reward})
        r.close = say("opt725.b.h1")
    elseif e.kind == "kingdom" then
        r.lines[0], r.lines[1] = say("opt725.f.t1"), say("opt725.f.t2")
        r.close = say("opt725.f.h1")
    else
        r.message = say("opt725.e")
    end
end

-- Line 283 rerolls the leader of a gang without the option for mortal heroes
-- too. With the option its own script answers.
local alone = api.profile.es_mortal_heroes == nil
local function rebirth(e: api.Rebirth, r: api.RebirthResult)
    if alone then reborn.rebirth(e, r) end
end
local function skills(e: api.RebornSkills, r: api.RebornSkillsResult)
    if alone then reborn.skills(e, r) end
end
local function specialty(e: api.RebornText, r: api.RebornTextResult)
    if alone then reborn.describe(e, r) end
end
return { onBountyBoard = board, onBounty = bounty, onRogueKit = kit, onRogueGift = gift, onRogueArmy = army,
    onRogueDay = reinforce, onBattleReward = api.at(400, reward), onBountyNews = news,
    onRebirth = rebirth, onRebornSkills = skills, onRebornText = specialty }
