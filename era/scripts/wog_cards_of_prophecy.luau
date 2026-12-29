--!strict
--@script 44
--@option 34
-- WoG 34. The Cards of Prophecy change the primary skills of their hero for one battle.
local api = require("./api")
local say = require("./text_wog_44").say
local cards = require("./ids").artifact.cardsOfProphecy
-- The Fool: which skill each skill becomes, in the order of his variants, lines 238 to 264.
local fool = {
    "0132","1023","1032","1203","1230","1302","1320","2103","2130","3102","3120",
    "0213","0231","0312","0321","2013","2031","3012","3021","2301","2310","3201","3210"
}

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "artifact" and e.id == cards then r.text ..= say("wog.34.desc") end
end

-- Lines 101 to 138. An ace turned over takes a point, the others add 1 to 5.
local function suit(e: api.BattlePrepare, r: api.BattlePrepareResult, card: number)
    local i, change = card%4, card//4
    if change == 0 then change = -1 end
    r.change[i] += change
    r.notice = say("134018", {
        Z2 = say(tostring(134002 + math.max(0, change))) .. say(tostring(134008 + i)),
        Z3 = say(tostring(134012 + i)), Z4 = e.hero,
        Z5 = say(if change < 0 then "134017" else "134016"), X3 = change})
end

local function shuffle(e: api.BattlePrepare, r: api.BattlePrepareResult)
    local p = e.power
    local variants: {string} = {}
    for j, order in fool do
        if j <= 3 or (j <= 11 and p[0] >= 1) or (j > 11 and j <= 19 and p[1] >= 1)
            or (p[0] >= 1 and p[1] >= 1) then
            table.insert(variants, order)
        end
    end
    local chosen = variants[1 + api.draw(0, #variants - 1)]
    for i = 0, 3 do r.change[i] = p[string.byte(chosen, i+1) - 48] end
end

local pictures = {[24]="134023", [25]="134025", [26]="134026", [27]="134027", [28]="134028", [29]="134029"}

local function single(value: number): number
    return string.unpack("<f", string.pack("<f", value)) :: number
end

local function prophecy(e: api.BattlePrepare, r: api.BattlePrepareResult)
    if e.stage ~= "effects" or e.remote or not e.cards then return end
    local p = e.power
    for i = 0, 3 do r.change[i] = p[i] end
    r.artifact = cards
    local card = api.drawApart(0, if e.difficulty <= 1 then 25 else 29)
    if card < 24 then suit(e, r, card)
    elseif card == 24 then
        local average = (p[0]+p[1]+p[2]+p[3]+3)//4
        for i = 0, 3 do r.change[i] = average end
    elseif card == 25 then shuffle(e, r)
    else
        local which = card - 26
        local minimum = if which >= 2 then 1 else 0
        local bonus = (p[which] + 2 - minimum)//3
        for i = 0, 3 do r.change[i] = if i == which then minimum else p[i] + bonus end
    end
    if card >= 24 then r.notice = say(pictures[card], {Z1 = e.hero}) end
    -- Lines 296 to 316. Intelligence scales the actual change of stored
    -- Knowledge. Only the unused share of added mana returns after combat.
    local knowledge = r.change[3] % 256
    if not e.unsignedStats and knowledge >= 128 then knowledge -= 256 end
    local factor = string.unpack("<f", string.pack("<i4", e.intelligenceBits)) :: number
    local mana = math.modf(single(single(factor * 10) * (knowledge - p[3])))
    r.mana = math.clamp(mana, -math.max(0, e.mana), 32767 - e.mana)
    local share = if e.mysticism > 0 then 90 - 10 * e.mysticism else 100
    r.borrowed = if r.mana > 0 then r.mana * share // 100 else r.mana
    for i = 0, 3 do r.change[i] -= p[i] end
end

return {onBattlePrepare=api.at(440, prophecy), onDescription=describe}
