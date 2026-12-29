--!strict
--@script 65
--@option 13
-- WoG 13 (script 65). A game of cards in every tavern of the map. The hero keeps
-- the score of won games: 10 are too many. personal: the score, and the day it
-- became too high.
local api = require("./api")
local actions = require("./visit_actions")
local school = require("./academies")
local say = require("./text_wog_65").say
local TAVERN, GOLD, FORTUNE = 98, 6, 51
local go = actions.again

local function luckOf(e: api.Visit): number
    local luck = e.mastery[9] + e.luck
    for id = 45, 48 do
        for slot = 0, 18 do if e.worn[slot] == id then luck += 1; break end end
    end
    for slot = 0, 18 do if e.worn[slot] == 108 then luck += 3; break end end
    return luck
end

-- Line 105. Four days without a visit take two games off the score, every
-- further four days one more. It may fall below zero.
local function arrive(e: api.Visit, r: api.VisitResult)
    local score, last = e.personal[0], e.personal[1]
    if last > 0 and (e.day-last)//4 >= 1 then
        score -= (e.day-last)//4 + 1
        last = e.day
    end
    r.personal[0], r.personal[1] = score, last
    go(r, 18)
    if e.movement < 300 then
        r.prompt = say(113002)
    elseif e.choice == 1 then
        if score >= 10 then r.prompt = say(113001,{hname=e.heroName}) else r.phase = 13 end
    end
end

-- Line 154.
local function measure(e: api.Visit, r: api.VisitResult)
    local luck, fortune = luckOf(e), e.learned[FORTUNE]
    for slot = 0, 18 do
        if e.worn[slot] == 85 then luck, fortune = 0, false; break end
        if e.wornSpells[slot] == FORTUNE then fortune = true end
    end
    r.memo[1] = luck
    local air = e.mastery[15]
    if fortune and e.mana >= (if air == 0 then 7 else 5) then
        school.ask(r, 14, say(113008,{Z205=say(113004+air)}), {9,FORTUNE})
    else
        go(r, 15)
    end
end

local function mood(e: api.Visit, r: api.VisitResult)
    local luck = e.memo[1]
    go(r, 16)
    if luck == 0 then return end
    local text = if luck < 0 then 113009+math.min(-luck,4) else 113013+math.min(luck,8)
    r.prompt = say(text,{luck=luck})
    for i = 0, math.min(math.abs(luck),3)-1 do
        r.pictures[i].kind, r.pictures[i].id = if luck < 0 then 13 else 11, 1
    end
end

local function stakes(e: api.Visit, r: api.VisitResult)
    local low = 100*e.memo[0]
    if e.wallet.resources[GOLD] < low then
        r.prompt = say(113022)
        go(r, 18)
    elseif e.wallet.resources[GOLD] < 10*low then
        school.ask(r, 17, say(113023), {36,low})
    else
        school.show(r, say(113024), {36,low}, {36,10*low})
        r.action, r.phase = "choose", 20
    end
end

-- Line 268.
local function play(e: api.Visit, r: api.VisitResult, stake: number)
    local luck, score = e.memo[1], e.personal[0]
    r.luck, r.movement = -e.luck, e.movement-4
    -- Lines 282 and 351 to 357: T, the generator that is not the game's.
    local result = api.drawApart(1,100) + 7*luck
    local loser = say(if luck < 0 then 113025 elseif luck > 0 then 113026 else 113027)
    local winner = say(if luck < 0 then 113029 else 113028)
    go(r, 18)
    if result <= 30 then
        school.show(r, say(113030,{you1=loser, stake=stake}), {13,1})
        r.payment.change[GOLD] = -stake
        if score > 1 then score -= 2 end
        if score == 1 then score = 0 end
    elseif result <= 60 then
        stake //= 2
        school.show(r, say(113031,{you1=loser, stake=stake}), {13,1})
        r.payment.change[GOLD] = -stake
        if score > 0 then score -= 1 end
    elseif result <= 75 then
        school.show(r, say(113032,{you1=loser}), {36,0})
    elseif result <= 95 then
        school.show(r, say(113033,{you2=winner, stake=stake}), {GOLD,stake})
        r.payment.change[GOLD] = stake
        score += 1
    else
        local prize = 100+api.draw(0,8)
        stake *= 2
        local cards = say(113034+api.draw(0,5))
        school.show(r, say(113040,{gcards=cards, stake=stake}), {GOLD,stake}, {8,prize})
        r.artifact, r.payment.change[GOLD] = prize, stake
        score += 2
        if result > 100 then
            -- The more luck, the sooner the others cry foul.
            local unit = api.drawApart(0,144)
            if unit == 122 or unit == 124 or unit == 126 or unit == 128 then unit = api.drawApart(0,121) end
            if result+api.drawApart(0,50)-100 > 40 then
                r.phase, r.memo[1], r.memo[2], r.memo[3] = 21, unit, stake, prize
            end
        end
    end
    r.personal[0] = score
    if score >= 10 then r.personal[1] = e.day end
end

local function visit(e: api.Visit, r: api.VisitResult)
    local phase = e.phase
    if phase == 0 then
        local players = 2+api.draw(0,3)
        if e.movement < 300 then
            go(r, 11)
        else
            school.ask(r, 11, say(113000,{players=players}))
        end
        r.memo[0] = players
    elseif phase == 11 then
        arrive(e, r)
    elseif phase == 13 then
        measure(e, r)
    elseif phase == 14 then
        go(r, 15)
        if e.choice == 0 then return end
        local air = e.mastery[15]
        local cost = if air == 0 then 7 else 5
        r.mana, r.memo[1] = e.mana-cost, e.memo[1]+math.max(air,1)
        school.show(r, say(113009), {35,-cost})
    elseif phase == 15 then
        mood(e, r)
    elseif phase == 16 then
        stakes(e, r)
    elseif phase == 17 then
        if e.choice == 1 then play(e, r, 100*e.memo[0]) else go(r, 18) end
    elseif phase == 20 then
        play(e, r, (if e.choice == 0 then 100 else 1000)*e.memo[0])
    elseif phase == 21 then
        school.ask(r, 22, say(113041,{players=e.memo[0]}), {21,e.memo[0]*65536+e.memo[1]})
    elseif phase == 22 and e.choice == 0 then
        school.show(r, say(113042), {36,e.memo[2]}, {8,e.memo[3]})
        r.payment.change[GOLD], r.returnPrize = -e.memo[2], true
        go(r, 18)
    elseif phase == 22 then
        r.prompt = say(113043)
        go(r, 23)
    elseif phase == 23 then
        r.action, r.phase, r.enemy, r.quantity = "battle", 18, e.memo[1], e.memo[0]
    elseif phase == 18 then
        school.ask(r, 19, say(113003))
    elseif phase == 19 then
        r.reply = if e.choice == 1 then "enterTavern" else "cancel"
    end
end

return {onVisit=actions.site(TAVERN, visit)}
