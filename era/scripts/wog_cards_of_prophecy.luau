--!strict
-- WoG 34. Only the first 26 or 30 cards occur in the released decks.
local api = require("./api")
local stats = {"Attack","Defense","Spell Power","Knowledge"}
-- All non-identity permutations, in the order of the Fool's variants.
local fool = {
    "0132","1023","1032","1203","1230","1302","1320","2103","2130","3102","3120",
    "0213","0231","0312","0321","2013","2031","3012","3021","2301","2310","3201","3210"
}

local function prophecy(e: api.Prophecy, r: api.ProphecyResult)
    local p = e.power
    local card = e.pick % (if e.difficulty <= 1 then 26 else 30)
    r.card = card
    for i = 0,3 do r.power[i] = p[i] end
    if card < 24 then
        local i, change = card%4, card//4
        if change == 0 then change = -1 end
        r.power[i] += change
        r.notice = stats[i+1] .. string.format(" %+d",change)
    elseif card == 24 then
        local average = (p[0]+p[1]+p[2]+p[3]+3)//4
        for i = 0,3 do r.power[i] = average end
        r.notice = "Balance brings all four skills to the same level."
    elseif card == 25 then
        local variants: {string} = {}
        for j,perm in fool do
            if j <= 3 or (j <= 11 and p[0] >= 1) or (j > 11 and j <= 19 and p[1] >= 1)
                or (p[0] >= 1 and p[1] >= 1) then
                table.insert(variants,perm)
            end
        end
        local chosen = variants[1+e.shuffle%#variants]
        for i = 0,3 do r.power[i] = p[string.byte(chosen,i+1)-48] end
        r.notice = "The Fool shuffles your primary skills."
    else
        local which = card-26
        local minimum = if which >= 2 then 1 else 0
        local bonus = (p[which]+2-minimum)//3
        for i = 0,3 do r.power[i] = if i == which then minimum else p[i]+bonus end
        r.notice = stats[which+1] .. " strengthens your other skills."
    end
    for i = 0,3 do r.power[i] = math.clamp(r.power[i],if i < 2 then 0 else 1,99) end
end

return {onProphecy=prophecy}
