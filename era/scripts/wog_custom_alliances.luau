--!strict
--@script 9
--@option 69
-- WoG 69. New alliances before the first turn, with any combination of colours.
local api = require("./api")
local say = require("./text_wog_9").say

local function colour(i: number): string
    return say(tostring(169006 + i))
end

-- Lines 185 to 199. The first player adds "Free for all", the third "Set 2 alliances" and so on.
local function count(e: api.Alliances, r: api.AlliancesResult)
    r.ask, r.title = "one", say("169016")
    local players = 0
    for i = 0, 7 do
        if e.active[i] then
            players += 1
            if players == 1 then r.options[0] = say("169019")
            elseif players > 2 then r.options[players-1] = say("169020", {["Y-3"] = players - 1}) end
        end
    end
end

-- Lines 72 to 90
local function join(e: api.Alliances, r: api.AlliancesResult, i: number, team: number)
    local label = say("169005", {X1 = team + 1})
    r.text ..= if string.find(r.text, label, 1, true) then ", " else "\n" .. label .. ": "
    r.text ..= colour(i) .. say(if e.human[i] then "169015" else "169014")
    r.teams[i] = team
end

-- Lines 92 to 180. "left" is the number of alliances still without players.
local function team(e: api.Alliances, r: api.AlliancesResult)
    local free: {number} = {}
    for i = 0, 7 do
        r.teams[i] = e.teams[i]
        if e.active[i] and e.teams[i] < 0 then table.insert(free, i) end
    end
    r.text, r.total, r.left, r.round = e.text, e.total, e.left, e.round
    if r.round == 0 then
        r.total = if e.answer == 0 then #free else e.answer
        r.left, r.round = r.total, 1
    elseif e.answer > 0 then
        local rest: {number} = {}
        for _, i in free do
            if bit32.btest(e.answer, bit32.lshift(1, i)) then join(e, r, i, r.total - r.left)
            else table.insert(rest, i) end
        end
        free = rest
        r.left -= 1
        r.round += 1
    end
    r.left = math.min(r.left, #free)
    if r.round <= r.total and r.left ~= #free and r.left >= 2 then
        r.ask, r.title = "some", say("169018", {X16 = r.round})
        for _, i in free do r.options[i] = colour(i) end
        return
    end
    if r.round <= r.total then
        -- The players left get an alliance each, or all of them the last one.
        for _, i in free do
            join(e, r, i, r.total - r.left)
            if r.left > 1 then r.left -= 1 end
        end
    end
    r.ask, r.title = "confirm", r.text .. say("169017")
end

local function alliances(e: api.Alliances, r: api.AlliancesResult)
    if e.step == "start" then
        r.ask, r.title = "pair", say("169004")
        r.options[0], r.options[1] = say("169000"), say("169002")
        r.hints[0], r.hints[1] = say("169001"), say("169003")
    elseif e.step == "count" then count(e, r)
    else team(e, r) end
end

return {onAlliances = alliances}
