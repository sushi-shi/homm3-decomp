--!strict
-- ERA Scripts 768
local api = require("./api")
local text = require("./english").es768
local format = require("./messages").format

local specialists: {[number]: number} = {
    [38]=1, [111]=5, [60]=3, [94]=4,
    [15]=6, [70]=6, [52]=6, [79]=6, [84]=6, [18]=6, [47]=6, [142]=6, [143]=6,
}
local rich = {26, 27, 68, 69, 82, 83, 132, 133, 134, 135, 151, 154, 155, 196}
local rareOnly = {34, 35, 36, 37, 52, 53, 82, 83, 117, 120, 121, 130, 131, 133, 134,
    135, 136, 151, 155, 158, 193}
local precious = {34, 35, 36, 37, 120, 121, 134, 136, 193}
local natural: {[number]: number} = {
    [52]=1, [53]=1, [130]=1, [131]=1, [158]=1,
    [82]=3, [83]=3, [135]=3, [155]=3, [133]=4, [117]=5, [151]=5,
}
local thresholds = {{5, 4000, 4}, {9, 8000, 7}, {15, 16000, 11}, {20, 32000, 16},
    {30, 64000, 23}, {50, 128000, 37}, {100, 256000, 69}, {200, 512000, 135}}

local function reward(e: api.Encounter, r: api.EncounterResult)
    if e.artifact >= 7 or e.outcome == "joined" then return end
    local mon = e.creature
    local specialist = specialists[e.heroId] or -1
    local total = e.count * e.price
    if e.outcome == "released" then total //= 2 end
    local divisor = 24
    if mon == 16 or mon == 17 or specialist == 6 then divisor = 18 end
    if mon == 116 then divisor = 10 end
    if table.find(rich, mon) then divisor = 12 end
    local group = e.group % (if total < 2000 then 3 elseif total < 4000 then 4 else 5)
    local favor = specialist > 0 and specialist < 6 and e.favor >= 4
    if favor then group = 3 end
    if group == 0 and mon ~= 116 then divisor = 18 end
    local gold = total // divisor
    if gold < 1 then return end
    r.resources[6] += gold

    local wood, ore = mon == 22 or mon == 23, mon == 32 or mon == 33
    if wood then group = 1 elseif ore then group = 2 elseif mon == 116 then group = 0
    elseif table.find(rareOnly, mon) then group = 3 end
    local amount = total // 1000
    for _, step in thresholds do
        if amount >= step[1] then amount = total // step[2] + step[3] end
    end
    if wood or ore then amount = 2 * amount + 1 end
    amount = math.min(amount, 250)
    if group == 4 then amount //= 2 end
    if group == 1 or group == 2 or group == 4 then
        local common = if group == 2 or (group == 4 and e.group >= 30) then 2 else 0
        r.resources[common] += amount
    end
    if group >= 3 then
        local id = ({1, 3, 4, 5, 7})[1 + e.rare % (if e.mithril and total >= 10000 then 5 else 4)]
        if group == 3 and favor then id = specialist end
        local extra = amount // 2
        if natural[mon] then id, extra = natural[mon], amount + 1 end
        if id == specialist then extra += extra // 5 + 1 end
        if e.mithril and table.find(precious, mon) then id, extra = 7, amount // 8 + 1
        elseif id == 7 then extra = amount // 10 end
        r.resources[id] += extra
    end

    r.cost = 500
    r.collect = e.movement < r.cost
    if not e.human then return end
    r.prompt = format(text.ask, {mon=e.monster})
    r.once = format(text.opt1, {movement=e.movement})
    r.skip, r.always, r.never = text.opt2, text.opt3, text.opt4
    r.result = format(if e.outcome == "released" then text.fled else text.defeated,
        {hero=e.hero, mon=e.monster})
end

local function reminder(_e: api.LootReminder, r: api.LootReminderResult)
    r.prompt = text.enable .. "?"
end
return { onEncounter = reward, onLootReminder = reminder }
