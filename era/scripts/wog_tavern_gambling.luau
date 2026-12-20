--!strict
-- WoG 13. Reputation is shared by every tavern visited by this hero.
local api = require("./api")

local function play(e: api.CardGame, r: api.CardGameResult)
    r.score,r.last = e.score,e.last
    if e.last>0 and e.day-e.last>=4 then
        r.score -= (e.day-e.last)//4+1
        r.last = e.day
    end
    if e.movement<300 then r.result = "The card players have gone home for the day."
        return
    end
    if r.score>=10 then r.result = "The bartender asks you to stop winning for a few days."
        return
    end
    r.allow = true
    r.low,r.high = 100*e.players,1000*e.players
    r.luck = e.skill+e.luck+e.trinkets
    if e.hourglass then r.luck = 0
    elseif e.fortune then
        r.cost = if e.air==0 then 7 else 5
        if e.cast and e.mana>=r.cost then r.luck += math.max(e.air,1) end
    end
    local stake = if e.high then r.high else r.low
    if stake>e.gold then r.result = "You cannot afford the stake."
        return
    end
    if not e.deal then return end
    r.spent = 4
    local result = e.roll+r.luck*7
    if result<=30 then
        r.gold = -stake
        if r.score>1 then r.score-=2 end
        if r.score==1 then r.score-=1 end
        r.result = "You lose the entire stake."
    elseif result<=60 then
        r.gold = -(stake//2)
        if r.score>0 then r.score-=1 end
        r.result = "You lose half your stake."
    elseif result<=75 then r.result = "A draw. You recover your stake."
    elseif result<=95 then
        r.gold = stake
        r.score += 1
        r.result = "You win the stake."
    else
        r.gold = stake*2
        r.score += 2
        r.prize = e.prize
        r.result = "You win twice your stake and an artifact."
        r.fight = result>100 and result+e.extra>140
    end
    if r.score>=10 then r.last = e.day end
end

return {onCardGame=play}
