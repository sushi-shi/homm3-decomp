--!strict
-- ERA Scripts 764. The source starts with 4000 fight value, before machine costs.
local api = require("./api")
local c = require("./ids").creature
local skill = require("./ids").skill
local neutral: {[number]: number} = {
    [138]=143, [140]=142, [164]=166, [194]=144, [193]=136, [195]=172, [168]=135,
}
local elemental: {[number]: number} = {[114]=129, [113]=125, [120]=121}

local function roster(e: api.StartingArmy, r: api.StartingArmyResult)
    if not e.generated or (e.tavern and e.returnDay > e.day) then return end
    local mon = if e.ability == 6 then e.result elseif e.ability == 1 or e.ability == 4 then e.subject else -1
    if mon >= 0 and (mon < c.catapult or mon > 149) and e.tier >= 0 and e.tier < 6 then
        if mon < 112 and e.tier > 2 then mon = bit32.bor(mon, 1) end
        mon = elemental[mon] or mon
        if e.neutralUpgrades then mon = neutral[mon] or mon end
        r.creatures[1] = if e.tier < 3 then mon else r.creatures[0]
        r.creatures[2] = mon
    end
    local spec = if e.ability == 0 then e.subject else -1
    r.machines[0] = e.artillery > 0 or mon == c.ballista or spec == skill.artillery
    r.machines[1] = e.siege > 0 or mon == c.ammoCart or spec == skill.ballistics
    r.machines[2] = e.aid > 0 or mon == c.firstAidTent or spec == skill.firstAid
    r.budget = 4000
    if r.machines[0] then r.budget -= 1500 end
    if r.machines[1] then r.budget -= 500 end
    if r.machines[2] then r.budget -= 750 end
end

local function roll(limit: number, draw: number): number
    local low = math.max(1, limit // 2)
    return low + (math.max(0, limit - low) + 1) * draw // 32768
end

local function count(e: api.ArmyBudget, r: api.ArmyBudgetResult)
    if e.fight[0] <= 0 or e.fight[1] <= 0 or e.fight[2] <= 0 then return end
    r.counts[2] = roll(e.budget * 3 // 5 // e.fight[2], e.third)
    local budget = math.max(0, e.budget - r.counts[2] * e.fight[2])
    r.counts[1] = roll(budget * 4 // 5 // e.fight[1] - 1, e.second)
    r.counts[0] = math.max(1, (budget - r.counts[1] * e.fight[1]) // e.fight[0])
end

return { onStartingArmy = roster, onArmyBudget = count }
