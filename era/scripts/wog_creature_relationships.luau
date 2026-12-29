--!strict
--@script 31
--@option 47
-- WoG 47. Every morning the creatures of a human's hero that hate each other may
-- fight, and those that practice together may upgrade.
local api = require("./api")
local say = require("./text_wog_31").say

-- Lines 24 to 38
local enemies = {
    {{12,13,150},{54,55,153}}, {{41,152},{83,155}}, {{36,37},{52,53}},
    {{88,89,140},{18,19,20,21}}, {{118,119},{42,43}}, {{26,27,151},{68,69,154}},
    {{135},{102,103}}, {{10,11},{66,67}}
}
-- Lines 47 to 53. The first of each side becomes the second.
local friends = {
    {{34,35,136},{8,9,169}}, {{2,3,137,170,171},{18,19,137,170,171}},
    {{4,5,130,131,158},{92,93,130,131,158}}, {{52,53,164},{114,129,164}}
}

-- One creature's health in each slot, less than 0 for the second side, which also
-- gets those that belong to both.
local function sides(e: api.CompanyRelations, pair: {{number}}): ({number}, number, number)
    local health: {number} = {}
    local first, second = 0, 0
    for i = 0, 6 do
        local t = e.troops[i]
        local hp = t.hp * t.count
        health[i] = 0
        if table.find(pair[1], t.unit) then health[i] = hp; first += hp end
        if table.find(pair[2], t.unit) then health[i] = -hp; second += hp end
    end
    return health, first, second
end

local function single(value: number): number
    return (string.unpack("<f", string.pack("<f", value))) :: number
end

-- Lines 142 to 196
local function resolve(e: api.CompanyRelations, r: api.CompanyRelationsResult, health: {number},
                       first: number, second: number, percent: number): string
    local left = {second * percent // 100, first * percent // 100}
    local excess = {0, 0}
    local stacks = {0, 0}
    for i = 0, 6 do
        if health[i] ~= 0 then stacks[if health[i] > 0 then 1 else 2] += 1 end
    end
    local ratio = single(single(single(second) / first) * 100)
    local rate = {single(single(percent * ratio) / 10), single(single(percent / ratio) * -1000)}
    local lost = ""
    for i = 0, 6 do
        if health[i] == 0 then continue end
        local k = if health[i] > 0 then 1 else 2
        local damage = left[k]
        if stacks[k] > 1 then
            damage = math.modf(math.modf(single(single(health[i]) * rate[k])) / 1000)
        end
        -- A creature killed only in part died for the damage that comes next.
        if excess[k] <= damage then
            damage -= excess[k]
            excess[k] = 0
        else
            excess[k] -= damage
            damage = 0
        end
        local t = e.troops[i]
        local part = damage % t.hp
        local killed = math.min(damage // t.hp + (if part > 0 then 1 else 0), t.count)
        if killed > 0 then
            lost ..= `\n{killed} {api.name(if killed > 1 then "units" else "unit", t.unit)}`
        end
        r.counts[i] -= killed
        if r.counts[i] == 0 then r.units[i] = -1 end
        left[k] -= killed * t.hp
        if part > 0 then excess[k] += t.hp - part end
        stacks[k] -= 1
    end
    return lost
end

-- Lines 102 to 117 and 198 to 219
local function hatred(e: api.CompanyRelations, r: api.CompanyRelationsResult, pair: {{number}})
    local health, first, second = sides(e, pair)
    if first == 0 or second == 0 then return end
    -- The script header specifies the hero's negative morale. HE:R0
    -- reads the hero's temporary value, independent of army composition.
    local gloom = 1 - math.min(0, e.morale)
    local chance = 14 - 2*e.diplomacy
    local roll = api.draw(1, 100)
    local who = {Z1 = e.hero}
    if roll > chance * gloom then
        if roll <= 14 * gloom then r.notes[0] = say("147008", who) end
        return
    end
    r.notes[0] = say(if roll > chance then "147009" else "147010", who)
    if e.luck > 0 then r.notes[1] = say("147011", who) end
    r.notes[2] = say("147007", {Z2 = resolve(e, r, health, first, second, 10 - e.luck)})
end

-- Lines 63 to 99
local function practice(e: api.CompanyRelations, r: api.CompanyRelationsResult, pair: {{number}})
    local _, first, second = sides(e, pair)
    if first == 0 or second == 0 then return end
    local total = {first, second}
    local rolls = {api.draw(0, 99), api.draw(0, 99)}
    local notes: {string} = {}
    for k, side in pair do
        local base, count = 0, 0
        for i = 0, 6 do
            local troop = e.troops[i]
            if troop.unit == side[1] then
                base += troop.hp * troop.count
                count += troop.count
            end
        end
        if base == 0 or rolls[k] >= math.min(25, math.max(1, total[3-k]*5 // base)) then continue end
        for i = 0, 6 do
            if r.units[i] == side[1] then r.units[i] = side[2] end
        end
        local from = api.name(if count == 1 then "unit" else "units", side[1])
        local to = api.name(if count == 1 then "unit" else "units", side[2])
        local note = if k == 1 then
            say("147004", {Z1 = e.hero, Z3 = from, Z7 = say(if count == 1 then "147000" else "147002"), Z4 = to})
            else say("147005", {Z1 = e.hero, Z5 = from, Z8 = say(if count == 1 then "147001" else "147003"), Z6 = to})
        table.insert(notes, note)
    end
    if #notes > 0 then r.notes[0] = say("147006", {Z1 = e.hero, Z2 = table.concat(notes, " ")}) end
end

local function relations(e: api.CompanyRelations, r: api.CompanyRelationsResult)
    if e.pair < #enemies then hatred(e, r, enemies[e.pair + 1])
    else practice(e, r, friends[e.pair - #enemies + 1]) end
end

return {onCompanyRelations=relations}
