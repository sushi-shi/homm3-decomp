--!strict
--@setting 1
-- ERA Scripts 771. The profile value selects skill groups as in INI key 7.
-- Rates correspond to keys 100 and 1 through 6, in thousandths.
local api = require("./api")
local ids = require("./ids")
local skill = ids.skill
local difficulty, hero, aiHero, town, aiTown, mine, spread = 1, 300, 300, 300, 300, 300, 400
local factors = {80, 100, 130, 160, 200}

local function rate(human: boolean, diff: number, normal: number, computer: number): number
    if not human then return computer end
    if difficulty <= 0 then return normal end
    return normal * difficulty * factors[diff + 1] // 100
end

local function ban(e: api.TownBan, r: api.TownBanResult)
    if e.roll >= rate(e.human, e.difficulty, town, aiTown) then return end
    if e.pick == 0 then
        r.building = if e.town == 0 then 3 elseif e.town == 6 or e.town == 7 then 2 else 4
    elseif e.pick == 1 then
        r.building = if e.town == 7 then 22 else 15
    else
        r.building = 35 + e.pick
    end
end

-- Map from the WoG visit restrictions to the affected object types.
local sites: {[number]: {number}} = {
    [22]={109}, [23]={17,20,216,217,218}, [24]={4}, [25]={61}, [26]={32}, [28]={41},
    [29]={23}, [30]={51}, [31]={47}, [32]={104}, [33]={107}, [34]={113}, [37]={55},
    [39]={97}, [40]={31}, [41]={84}, [42]={35}, [43]={88,89,90}, [44]={42},
    [45]={13}, [46]={13}, [47]={13}, [48]={7}, [50]={57}, [51]={60}, [52]={99},
    [53]={63}, [54]={62}, [55]={58}, [56]={80}, [57]={81}, [58]={94}, [59]={102},
    [60]={95}, [61]={49},
}
local subtype = {[45]=1, [46]=2, [47]=0, [53]=0}

local function restrict(e: api.Hindrance, r: api.HindranceResult)
    if e.roll >= rate(e.human, e.difficulty, hero, aiHero) then return end
    r.duration = 999
    if e.effect == 36 then r.lock = true
    elseif e.effect == 27 then r.mana = 3
    elseif e.effect == 49 then r.movement = 50
    elseif e.effect == 35 then r.gold = 50
    else
        local n = if e.effect == 38 then 61 else e.effect
        r.subtype = subtype[n] or -1
        for i, site in sites[n] do r.unavailable[i - 1] = site end
    end
end

local guards = {
    [1]={{44,46,42},{58,60,56}}, [3]={{72,74,70},{100,104,98}},
    [4]={{16,18,14},{86,88,84}}, [5]={{30,32,28},{2,4,0}},
    [6]={{127,119,123},{143,138,142}},
}

local function defend(e: api.MineGuard, r: api.MineGuardResult)
    local choices = guards[e.resource]
    if e.roll >= mine or not choices then return end
    local units = choices[if e.variant then 2 else 1]
    local size = e.width * e.layers // 32
    local amounts = if e.resource == 6 then {4,8,2} else {4,2,8}
    for i, id in units do
        r.units[i - 1] = id
        local low = amounts[i] * size
        r.counts[i - 1] = low + e.draws[i - 1] * (low + 1) // 32768
    end
end

local function vary(e: api.VaryGrowth, r: api.VaryGrowthResult)
    r.paired = spread > 0
    if e.growth * spread < 1000 then return end
    local change = e.roll * (2 * spread + 1) // 32768 - spread
    local delta = math.sign(change) * (e.growth * math.abs(change) // 1000)
    r.growth = math.clamp(e.growth + delta, 1, 1000)
end

local pools = {
    {1,6,10,19,20,22,23,9,27}, {0,2,3,4,5,11,13,18,21}, {7,8,15,16,14,17,24,25,26},
}
local group = {2,1,2,2,2,2,1,3,3,1,1,3,2,2,3,3,3,3,2,1,1,2,1,1,3,3,1,2}
local function roll(faction: number, pool: number, offset: number): number
    local id = pools[pool][offset + 1]
    if faction == ids.town.necropolis and (id == 6 or id == 4 or id == 7) then return skill.necromancy end
    return id
end

local function skills(e: api.StartSkills, r: api.StartSkillsResult, mode: number)
    if mode < 1 or mode > 3 then return end
    local kind = 2
    local first = roll(e.faction, 2, e.first)
    if e.ability == 0 and group[e.subject + 1] then
        first, kind = e.subject, group[e.subject + 1]
    elseif e.ability == 1 or e.ability == 4 or e.ability == 6 then
        kind = 1
        if e.unit == 146 then first = 20
        elseif e.unit == 147 then first = 27
        elseif e.ranged then first = 1
        elseif e.attack > e.defense then first = 22
        elseif e.attack < e.defense then first = 23
        else first = 19 end
    elseif e.ability == 3 then
        kind = 3
        if bit32.btest(e.schools, 4) then first = 16
        elseif bit32.btest(e.schools, 2) then first = 14
        elseif bit32.btest(e.schools, 1) then first = 15
        elseif bit32.btest(e.schools, 8) then first = 17 end
    end
    if mode == 2 and e.auxiliary then kind = 2 end
    if mode == 3 then kind = 1 + e.branch end
    r.first, r.second = first, roll(e.faction, kind, e.second)
    r.book = r.first == skill.scholar or r.second == skill.scholar
end

return { onTownBan = ban, onHindrance = restrict, onMineGuard = defend,
    onVaryGrowth = vary, onStartSkills = skills }
