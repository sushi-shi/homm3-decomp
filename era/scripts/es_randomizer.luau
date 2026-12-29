--!strict
--@setting 1
--@option 771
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
    if api.draw(0, 999) >= rate(e.human, e.difficulty, town, aiTown) then return end
    local pick = api.draw(0, 8)
    if pick == 0 then
        r.building = if e.town == 0 then 3 elseif e.town == 6 or e.town == 7 then 2 else 4
    elseif pick == 1 then
        r.building = if e.town == 7 then 22 else 15
    else
        r.building = 35 + pick
    end
end

-- Lines 84 to 101. Five of the forbidden visits are replaced: the Learning Stone by a
-- loss of mana, the monoliths by one of movement, the subterranean gate by one of gold,
-- the Treasure Chest by a locked slot and the resources by the Magic Well.
local replaced: {[number]: number} = {[36]=2, [38]=61, [27]=6, [49]=10, [35]=4}
local value: {[number]: number} = {[2]=-1, [6]=3, [10]=50, [4]=50}
local function restrict(e: api.Hindrance, r: api.HindranceResult)
    if api.draw(0, 999) >= rate(e.human, e.difficulty, hero, aiHero) then return end
    local n = api.draw(22, 60)
    n = replaced[n] or n
    r.kind, r.value, r.days = n, value[n] or 0, 999
end

local guards = {
    [1]={{44,46,42},{58,60,56}}, [3]={{72,74,70},{100,104,98}},
    [4]={{16,18,14},{86,88,84}}, [5]={{30,32,28},{2,4,0}},
    [6]={{127,119,123},{143,138,142}},
}

local function defend(e: api.MineGuard, r: api.MineGuardResult)
    local choices = guards[e.resource]
    if api.draw(0, 999) >= mine or not choices then return end
    local size = e.width * e.layers // 32
    -- Lines 131 to 147: eight, four and two times the size of the map, each up
    -- to doubled, and then one of two kinds of guards.
    local eight, four, two = size * 8, size * 4, size * 2
    eight += api.draw(0, eight)
    four += api.draw(0, four)
    two += api.draw(0, two)
    local units = choices[1 + api.draw(0, 1)]
    local counts = if e.resource == 6 then {four, eight, two} else {four, two, eight}
    for i, id in units do
        r.units[i - 1], r.counts[i - 1] = id, counts[i]
    end
end

local function vary(e: api.VaryGrowth, r: api.VaryGrowthResult)
    r.paired = spread > 0
    if e.growth * spread < 1000 then return end
    local change = api.draw(0, 2 * spread) - spread
    local delta = math.sign(change) * (e.growth * math.abs(change) // 1000)
    r.growth += delta
end

local pools = {
    {1,6,10,19,20,22,23,9,27}, {0,2,3,4,5,11,13,18,21}, {7,8,15,16,14,17,24,25,26},
}
local group = {2,1,2,2,2,2,1,3,3,1,1,3,2,2,3,3,3,3,2,1,1,2,1,1,3,3,1,2}
local function roll(faction: number, pool: number): number
    local id = pools[pool][1 + api.draw(0, 8)]
    if faction == ids.town.necropolis and (id == 6 or id == 4 or id == 7) then return skill.necromancy end
    return id
end

local function skills(e: api.StartSkills, r: api.StartSkillsResult, mode: number)
    if mode < 1 or mode > 3 then return end
    local kind = 2
    local first = roll(e.faction, 2)
    if mode == 3 then kind = api.draw(1, 3) end
    if e.ability == 0 and group[e.subject + 1] then
        api.draw(0, 8) -- line 169 draws before it only looks the group up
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
    local own = e.ability == 0 or e.ability == 1 or e.ability == 3 or e.ability == 4 or e.ability == 6
    if mode == 2 and own and api.draw(0, 1) == 1 then kind = 2 end
    if mode == 3 and own then kind = api.draw(1, 3) end
    r.first, r.second = first, roll(e.faction, kind)
    r.book = r.first == skill.scholar or r.second == skill.scholar
end

return { onTownBan = ban, onHindrance = restrict, onMineGuard = defend,
    onVaryGrowth = vary, onStartSkills = skills }
