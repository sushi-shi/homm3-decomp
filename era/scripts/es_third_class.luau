--!strict
--@setting 20
--@disables es_custom_primary
--@option 733
-- ERA Scripts 733. The setting is the percentage chance of a class skill.
local api = require("./api")
local adventurers = require("./ac_growth").adventurer
local say = require("./text_es733").say

-- One row per faction, then one per path. Attack, defense, power,
-- knowledge, warrior skills, wanderer skills and magic skills.
local rates = {
    {3,3,3,3,3,2,3}, {2,4,3,3,3,3,2}, {1,2,4,5,2,2,4},
    {4,3,3,2,3,3,2}, {2,2,4,4,2,3,3}, {3,2,4,3,3,2,3},
    {5,3,2,2,3,3,2}, {1,5,3,3,3,2,3}, {2,3,3,4,2,4,2},
    {3,3,1,1,6,4,2}, {2,2,2,2,4,4,4}, {1,1,3,3,2,4,6},
}
local paths = {1,0,1,1,1,1,0,2,2,0,0,1,0,1,2,2,2,2,1,0,0,1,0,0,2,2,2,0}
local classSkills = {
    6,4,24, 23,2,26, 1,18,7, 19,9,14, 12,21,17, 22,13,25, 20,3,15, 27,0,16, 10,11,8,
}
local forbidden = {
    18,8,19, 14,10,20, 14,27,22, 16,9,27, 13,16,9, 15,16,9, 21,16,23, 14,26,1, 26,19,27,
}

local function identity(e: api.ClassIdentity, r: api.ClassIdentityResult)
    local a = e.ability
    if a == 0 then
        r.path = paths[e.subject + 1] or 1
        r.removeBook = e.subject == 27
    elseif a == 3 then
        r.path = 2
    elseif a == 1 or a == 4 or a == 6 or a == 7 then
        r.path = 0
    else
        r.path = 1
    end
    -- Advanced Classes switches the third class itself off, but too late for
    -- the paths ("80 wog - disable options.erm", line 51), and makes its
    -- Adventurers wanderers ("advanced classes skills.erm", lines 232 to 240).
    if api.profile.advanced_classes ~= nil and adventurers[e.hero] then r.path = 1 end
    r.name = say("es.733.names." .. ((e.profession // 2) * 3 + r.path))
end

local function machine(skill: number): boolean
    return skill == 10 or skill == 20 or skill == 27
end

-- Lines 174 to 330 and 361 to 392.
local function offer(e: api.HeroLevel, r: api.HeroLevelResult, chance: number)
    if e.solo or (e.career and not e.started and not e.setup) then return end
    local phase = if e.career and e.started then "prepare" else "award"
    if e.phase ~= phase then return end
    r.action = "choices"
    local race = e.profession // 2
    local faction, path = rates[race+1], rates[10+e.path]
    local index = 3*race + e.path + 1
    -- The combined faction and path weights total twenty in both tables.
    local function draw(offset: number, n: number): number
        local x = api.draw(0, 99) // 5
        for i = 1, n-1 do
            x -= faction[offset+i] + path[offset+i]
            if x < 0 then return i-1 end
        end
        return n-1
    end
    r.primary = draw(0, 4)
    local used, machines = 0, false
    for i = 0, 27 do
        if e.levels[i] > 0 then
            if e.warfare and machine(i) then machines = true else used += 1 end
        end
    end
    if machines then used += 1 end
    local room = used < e.limit
    local taken = {-1, -1, -1}
    local function allowed(skill: number): boolean
        -- Restrictions on a new skill do not prevent improving a skill
        -- that the map or campaign has already given to this hero.
        if e.levels[skill] > 0 then return e.levels[skill] < 3 end
        return room and not e.forbidden[skill] and skill ~= forbidden[index] and (skill ~= 5 or not e.land)
            and (skill ~= 12 or race == 4) and (skill ~= 6 or race ~= 4)
    end
    local warfare = false
    local pool: {number} = {}
    local remaining = 0
    local function step(slot: number, level: number, group: number)
        if taken[slot] >= 0 or (level == 0 and not room) then
            -- 733 still rolls against the previous search position on
            -- skipped alternatives. Keep later random events in order.
            remaining -= 1
            if remaining >= 0 then api.draw(0, remaining) end
            return
        end
        table.clear(pool)
        for i = 0, 27 do
            if e.levels[i] == level and allowed(i) and i ~= taken[1] and i ~= taken[2]
                and not (warfare and machine(i)) and (group < 0 or paths[i+1] == group) then
                table.insert(pool, i)
            end
        end
        remaining = #pool
        if remaining == 0 then return end
        remaining = 1 + api.draw(0, remaining-1)
        taken[slot] = pool[remaining]
    end

    local group = draw(4, 3)
    step(1, 2, -1)
    step(1, 1, -1)
    step(1, 0, group)
    step(1, 0, -1)
    local own = classSkills[index]
    if api.draw(0, 99) < chance and allowed(own) then taken[1] = own end
    warfare = e.warfare and machine(taken[1])

    group = draw(4, 3)
    step(2, 1, -1)
    step(2, 0, group)
    step(2, 2, -1)
    step(2, 0, -1)
    warfare = warfare or (e.warfare and machine(taken[2]))

    group = draw(4, 3)
    step(3, 0, group)
    step(3, 1, -1)
    step(3, 2, -1)
    step(3, 0, -1)

    for i = 0, 2 do r.options[i] = taken[i+1] end
    -- Lines 161 to 171.
    if not e.human then
        local wish = api.draw(0, 2)
        r.selected = if r.options[wish] >= 0 then wish else 0
    end
end

-- Lines 426 to 447.
local function title(e: api.HeroSheet, r: api.HeroSheetResult)
    if e.view ~= "level" or e.places ~= 3 then return end
    r.news = say("es.733.newLv", {hero=e.hero})
    r.level = if e.level >= e.cap then say("es.733.lv1", {lv=e.level})
        else say("es.733.lv2", {lv=e.level, maxLv=e.cap})
    r.profession = e.profession
    r.primary = say("es.733.ps", {ps=e.primary})
    r.offers = say(if e.offers > 0 then "es.733.newSkill" else "es.733.noSkill")
    r.heroHint, r.skillHint = say("es.733.rmb"), say("es.733.lmb")
end
return { onClassIdentity = identity, onHeroLevel = api.at(420, offer), onHeroSheet = api.at(100, title) }
