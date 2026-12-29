--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local words = T.freelancers
local unit = C.creature

local function available(id: number): boolean
    if id >= unit.catapult and id <= unit.arrowTowers then return false end
    if id >= unit.emissaryOfWar and id <= unit.emissaryOfLore then return false end
    if id >= unit.paladinA and id <= unit.astralSpiritD then return false end
    return id ~= unit.notUsed1 and id ~= unit.notUsed2 and id ~= unit.notUsed3 and id ~= unit.notUsed4
end

-- All guilds draw without replacement from the same weekly pool.
local function roster(e: E.Contracts, r: E.ContractsResult)
    local pool: {number} = {}
    for id = 0, #e.units - 1 do
        if e.units[id] and available(id) then table.insert(pool, id) end
    end
    local left = #pool
    for i = 0, #r.offers - 1 do
        if left == 0 then
            r.offers[i] = -1
        else
            local choice = G.roll(0, left - 1) + 1
            r.offers[i] = pool[choice]
            pool[choice] = pool[left]
            left -= 1
        end
    end
end

local function quote(e: E.Freelancers, r: E.FreelancersResult)
    r.count = G.measure("growth", 0, {rank = e.day, level = e.tier + 1, low = 1, high = 4095})
    r.cost = math.clamp(e.price * r.count // 25, 1, 2147483647 - 100000)
    r.line = words.price({count = r.count, gold = r.cost, unit = if r.count == 1 then e.one else e.many})
end

local replies: {[string]: () -> string} = {
    busy = words.busy, noEnemy = words.noEnemy, nobody = words.soldOut,
    leave = words.farewell, tooPoor = words.tooPoor, confirm = words.confirm,
    thanks = words.departed, still = words.newTarget, refund = words.refund,
    whichHero = words.chooseHero, unknownHero = words.unavailable, heroAway = words.unavailable,
    ownSelf = words.unavailable, ownHero = words.unavailable, whichPlayer = words.chooseKingdom,
    betrayed = words.betrayed,
}

local function talk(e: E.HirerTalk, r: E.HirerTalkResult)
    if e.topic == "guild" then
        r.text = words.welcome()
        r.names[0] = words.sell()
        r.details[0] = words.sellHint()
        r.names[1] = words.hire()
        r.details[1] = words.hireHint()
    elseif e.topic == "offers" then
        r.text = words.chooseCompany()
        r.names[0] = words.leave()
    elseif e.topic == "whom" then
        r.text = words.target()
        r.names[0] = words.hero()
        r.details[0] = words.heroHint()
        r.names[1] = words.kingdom()
        r.details[1] = words.kingdomHint()
    elseif e.topic == "huntHero" then
        r.text = words.huntHero({hero = e.name})
    elseif e.topic == "huntPlayer" then
        r.text = words.huntKingdom({kingdom = e.name})
    elseif e.topic == "words" then
        r.names[0] = words.cry()
        r.text = words.cryPrompt()
    else
        r.text = replies[e.topic]()
    end
end

return table.freeze({roster = roster, quote = quote, talk = talk})
