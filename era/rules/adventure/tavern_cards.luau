--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local V = require("./quest_visit")

local words = T.tavern_gambling
local gold = C.resource.gold
local item = C.item
local fortune = 51
local patrons = {C.creature.rogue, C.creature.ogre, C.creature.orcChieftain,
    C.creature.swordsman, C.creature.nomad, C.creature.troll}
local start, join, castFortune, stake, dispute, decision, brawl, leave = 0, 1, 2, 3, 4, 5, 6, 7

local function wager(players: number, tier: number): number
    -- Five regulars at most. Reserve room for a doubled stake and a cash prize.
    return players * G.measure("cost", 0, {rank = tier, low = 1, high = (2147483647 - 5000) // 10})
end

local function travel(): number
    return G.measure("duration", 0, {low = 1})
end

local function bonus(): number
    return G.measure("power", 0, {high = 100})
end

local function luck(e: E.Visit): number
    if V.worn(e, item.hourglassOfTheEvilHour) then return 0 end
    local points = e.mastery[C.skill.luck] + e.luck
    for id = item.stillEyeOfTheDragon, item.ladybirdOfLuck do
        if V.worn(e, id) then points += 1 end
    end
    if V.worn(e, item.pendantOfCourage) then points += 3 end
    return points
end

local function suspicion(e: E.Visit): number
    local elapsed = math.max(0, e.day - e.personal[1]) // 4
    return math.clamp(e.personal[0] - elapsed - (if elapsed > 0 then 1 else 0), 0, 10)
end

local function spellCost(e: E.Visit): number
    if not e.allowed[fortune] or V.worn(e, item.hourglassOfTheEvilHour) then return 0 end
    local cost = if e.mastery[C.skill.airMagic] > 0 then 5 else 7
    if e.mana < cost then return 0 end
    if e.spellbook and (e.learned[fortune] or V.worn(e, item.tomeOfAirMagic)) then return cost end
    for i = 0, #e.wornSpells - 1 do
        if e.wornSpells[i] == fortune then return cost end
    end
    return 0
end

-- Keep the cash and pendant in the visit until the player collects or
-- forfeits them. A brawl only decides the winnings, the wager is spent once.
local function prize(e: E.Visit, r: E.VisitResult)
    local amount, relic = r.memo[2], r.memo[3]
    if V.canBuy(e, relic) then
        if V.hasRoom(e) then
            r.artifact = relic
            r.stow = true
        else
            amount += math.clamp(e.worth[relic] // 4, 0, 5000)
        end
    end
    local payout = V.credit(e, gold, amount)
    r.payment.change[gold] = payout
    V.again(r, leave, if r.stow then words.collectArtifact({artifact = G.name("artifact", relic), gold = payout})
        else words.collect({gold = payout}))
end

local function play(e: E.Visit, r: E.VisitResult)
    local bet = wager(e.memo[0], if e.choice == 1 then 2 else 1)
    local movement = travel()
    local mana = e.memo[1]
    local doubt = suspicion(e)
    if e.choice < 0 or bet > e.wallet.resources[gold] or e.movement < movement
        or (mana ~= 0 and mana ~= spellCost(e)) or doubt >= 10 then
        r.reply = "enterTavern"
        return
    end
    local good = luck(e) + (if mana ~= 0 then math.max(1, e.mastery[C.skill.airMagic]) else 0)
    local roll = G.roll(1, 100) + bonus() * good
    r.mana = e.mana - mana
    r.movement = e.movement - movement
    r.luck = -e.luck
    local change = if roll <= 30 then -2 elseif roll <= 60 then -1
        elseif roll <= 75 then 0 elseif roll <= 95 then 1 else 2
    r.personal[0] = math.clamp(doubt + change, 0, 10)
    r.personal[1] = e.day
    if change < 0 then
        local loss = -change * bet // 2
        r.payment.change[gold] = -loss
        V.again(r, leave, words.lose({gold = loss}))
        return
    elseif change == 0 then
        V.again(r, leave, words.draw())
        return
    end
    r.memo[2] = if change == 2 then G.measure("reward", bet, {high = 2147483647 - 5000}) else bet
    r.memo[3] = -1
    if change == 2 then
        local prizes: {number} = {}
        for id = item.pendantOfDispassion, item.pendantOfCourage do
            if V.canBuy(e, id) then table.insert(prizes, id) end
        end
        if #prizes > 0 then r.memo[3] = prizes[1 + G.roll(0, #prizes - 1)] end
    end
    if roll > 100 and roll + G.roll(0, 50) > 140 then
        r.memo[1] = patrons[1 + G.roll(0, #patrons - 1)]
        V.again(r, dispute)
    else
        prize(e, r)
    end
end

local function visit(e: E.Visit, r: E.VisitResult)
    if not V.claim(e, r, V.sites.tavern) then return end
    if not e.human or e.phase == leave then
        r.reply = "enterTavern"
        return
    end
    local players = if e.phase == start then 2 + bit32.bxor(e.seed, e.hero + 13 * e.day) % 4 else e.memo[0]
    if e.phase == start then
        local low, movement = wager(players, 1), travel()
        local doubt = suspicion(e)
        if doubt >= 10 then
            V.again(r, leave, words.refused())
        elseif e.movement < movement or e.wallet.resources[gold] < low then
            r.reply = "enterTavern"
        else
            r.memo[0] = players
            V.ask(r, join, words.join({movement = movement, players = players, suspicion = doubt, wager = low}))
        end
    elseif e.phase == join or e.phase == castFortune then
        if e.phase == join and e.choice == 0 then
            r.reply = "enterTavern"
            return
        end
        local cost = spellCost(e)
        if e.phase == join and cost > 0 then
            V.ask(r, castFortune, words.fortune({mana = cost}))
            V.picture(r.pictures[0], V.icon.spell, fortune)
            return
        end
        r.memo[1] = if e.phase == castFortune and e.choice ~= 0 then cost else 0
        r.action = "offer"
        r.phase = stake
        r.prompt = words.chooseWager({bonus = bonus()})
        r.choices[0] = words.wager({gold = wager(players, 1)})
        local high = wager(players, 2)
        if e.wallet.resources[gold] >= high then r.choices[1] = words.wager({gold = high}) end
    elseif e.phase == stake then
        play(e, r)
    elseif e.phase == dispute then
        local troops = V.troopName(e.memo[1], players)
        local prompt = if e.memo[3] >= 0 then words.accusedArtifact({
            artifact = G.name("artifact", e.memo[3]), count = players, gold = e.memo[2], troops = troops,
        }) else words.accused({count = players, gold = e.memo[2], troops = troops})
        V.ask(r, decision, prompt)
    elseif e.phase == decision then
        if e.choice ~= 0 then V.fight(r, brawl, e.memo[1], players) else r.reply = "enterTavern" end
    elseif e.phase == brawl and e.victory then
        prize(e, r)
    end
end

return table.freeze({visit = visit})
