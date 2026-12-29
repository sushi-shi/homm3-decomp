--!strict
--@option 768
-- ERA Scripts 768
local api = require("./api")
local artifact = require("./ids").artifact
local say = require("./text_es768").say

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

local function reward(e: api.AdventureEnd, r: api.AdventureEndResult)
    local band = e.encounter
    if band.outcome ~= "defeated" and band.outcome ~= "fled" then return end
    -- A gift replaces all resources. Check this and skip free units
    -- before even the specialist's roll (line 98).
    local total = band.count * band.price
    if band.artifact >= artifact.centaurAxe or total <= 0 then return end
    local mon = band.creature
    local specialist = specialists[e.visit.hero] or -1
    local expert = specialist > 0 and specialist < 6
    local favor = expert and api.draw(1, 10) >= 4
    if band.outcome == "fled" then total //= 2 end
    local divisor = 24
    if mon == 16 or mon == 17 or specialist == 6 then divisor = 18 end
    if mon == 116 then divisor = 10 end
    if table.find(rich, mon) then divisor = 12 end
    local group = api.draw(0, 4)
    if total < 4000 then group = api.draw(0, 3) end
    if total < 2000 then group = api.draw(0, 2) end
    if favor then group = 3 end
    if group == 0 and mon ~= 116 then divisor = 18 end
    local mixed = if group == 4 then api.draw(1, 2) else 0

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
    -- Dendroids always leave wood, whatever the draw for the mixed kind was (line 147).
    local common = if group == 2 or group == 4 and mixed == 2 then 2 else 0
    local id, extra = 0, 0
    if group >= 3 then
        local rare = api.draw(1, if e.mithril then 5 else 4)
        if total < 10000 then rare = api.draw(1, 4) end
        id = ({1, 3, 4, 5, 7})[rare]
        if group == 3 and favor then id = specialist end
        extra = amount // 2
        if natural[mon] then id, extra = natural[mon], amount + 1 end
        if id == specialist then extra += extra // 5 + 1 end
        if e.mithril and table.find(precious, mon) then id, extra = 7, amount // 8 + 1
        elseif id == 7 then extra = amount // 10 end
    end
    -- Line 191 drops the entire award if the gold share rounded down
    -- to zero. All the resource draws above have already happened.
    local gold = total // divisor
    if gold < 1 then return end
    local loot = r.change.payment.change
    loot[6] += gold
    if group ~= 0 and group ~= 3 then loot[common] += amount end
    if extra > 0 then loot[id] += extra end

    local offer = r.search
    offer.cost = math.min(500, math.max(0, e.movement))
    if not e.visit.human then
        offer.mode = if e.movement < 500 then "take" else "skip"
        return
    end
    r.text = say(if band.outcome == "fled" then "es.768.fled" else "es.768.defeated",
        {hero=e.name, mon=band.name})
    if e.preference == -1 or e.preference == 1 then
        offer.mode = if e.preference == 1 then "take" else "skip"
        return
    end
    offer.mode = "ask"
    offer.focus = if e.preference == 2 then 1 else 0
    offer.prompt = say("es.768.ask", {mon=band.name})
    local choices = offer.options
    choices[0].label = say("es.768.opt1", {movement=e.movement})
    choices[1].label, choices[2].label, choices[3].label = say("es.768.opt2"), say("es.768.opt3"), say("es.768.opt4")
    choices[0].accept, choices[2].accept = true, true
    choices[1].preference, choices[2].preference, choices[3].preference = 2, 1, -1
end

local function reminder(_e: api.LootReminder, r: api.LootReminderResult)
    r.prompt, r.enable, r.leave = say("es.768.select"), say("es.768.enable"), say("es.768.exit")
end
return { onAdventureEnd = api.at(768, reward), onLootReminder = reminder }
