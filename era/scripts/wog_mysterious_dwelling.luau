--!strict
-- WoG 15. The monsters depend on both the calendar and the visitor's level.
local api = require("./api")
local util = require("./visits")

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 3 then
        r.name = "Mysterious Creature Dwelling"
        r.hint = "Hire seven groups of troops from your homeland once per hero."
    end
end

local function visit(e: api.Visit, r: api.VisitResult)
    if e.site ~= 3 then return end
    if e.personal[0] > 0 then r.prompt = "You have already hired an army."; return end
    if not e.human then
        local unit = e.troops[5].unit
        if unit == -1 then unit = if e.expanded then 159 + e.roll[0]%15 else e.roster[0] end
        if unit < 0 or e.costs[unit] < 0 then return end
        local count = math.max(1, (if e.state[0] == 0 then 300 else 150) // math.max(1,e.health[unit]))
        if unit > 159 and unit < 164 then count = 1 end
        local slot = 5
        for i = 0, 5 do if r.units[i] == -1 then slot = i; break end end
        if r.counts[slot]+count > 2147483647 then return end
        r.units[slot], r.counts[slot] = unit, r.counts[slot]+count
        r.funds[6], r.personal[0] = -math.min(e.funds[6], e.costs[unit]*count), 1
        return
    end
    local level, age = e.level//3, e.day//14
    local cap = math.clamp(math.max(level, age), 0, 6)
    local variant = if level < age then e.day//7%2 else level%3
    local price = 0
    local list: {string} = {}
    local recruits: {number} = {}
    local counts: {number} = {}
    for i = 0, 6 do
        local tier, elite = e.roll[i*2]%(cap+1), e.roll[i*2+1]%2
        if tier == cap and variant == 0 then elite = 0 end
        local unit = e.roster[tier+7*elite]
        if unit < 0 or e.costs[unit] < 0 then return end
        local count = (7-tier)*2-elite+3
        price += count*e.costs[unit]
        table.insert(list, tostring(count) .. " " .. util.unit[unit])
        recruits[i], counts[i] = unit, count
    end
    if e.phase == 0 then
        r.action, r.phase = "menu", 1
        r.prompt, r.choices[0] = table.concat(list, ", "), "Hire for " .. tostring(price) .. " gold"
        return
    end
    if price > e.funds[6] then r.prompt = "You need more gold."; return end
    for i = 0, 6 do
        if not util.add(e, r, recruits[i], counts[i]) then
            for j = 0, 6 do r.units[j], r.counts[j] = e.troops[j].unit, e.troops[j].count end
            r.prompt = "There is no room in your army."
            return
        end
    end
    r.funds[6], r.personal[0], r.state[0] = -price, 1, 1
end
return {onLandmark=register, onVisit=visit}
