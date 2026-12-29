--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")

local unit, skill = C.creature, C.skill
local specialty = table.freeze({secondary = 0, troops = 1, spell = 3, fixedTroops = 4, promotion = 6})

local function draft(e: E.StartingArmy, r: E.StartingArmyResult)
    if not e.generated or (e.tavern and e.returnDay ~= 0) then return end
    local troop = -1
    if e.ability == specialty.promotion then
        troop = e.result
    elseif e.ability == specialty.troops or e.ability == specialty.fixedTroops then
        troop = e.subject
    end
    local talent = if e.ability == specialty.secondary then e.subject else -1
    r.machines[0] = e.artillery > 0 or troop == unit.ballista or talent == skill.artillery
    r.machines[1] = e.siege > 0 or troop == unit.ammoCart or talent == skill.ballistics
    r.machines[2] = e.aid > 0 or troop == unit.firstAidTent or talent == skill.firstAid

    local equipment = (if r.machines[0] then 1500 else 0)
        + (if r.machines[1] then 500 else 0) + (if r.machines[2] then 750 else 0)
    r.budget = math.max(0, G.measure("limit", 0, {high = 1000000}) - equipment)

    -- The map supplies the actual promotion, including nonadjacent elemental
    -- forms. The highest tier stays in town for recruitment.
    if troop < 0 or e.tier < 0 or e.tier >= 6 then return end
    local promote = e.tier >= 3 or (e.neutralUpgrades and troop >= unit.enchanter)
    local upgrade = e.result >= 0 and e.resultTier < 6
    local form = if promote and upgrade then e.result else troop
    r.creatures[1] = if e.tier < 3 then form else r.creatures[0]
    r.creatures[2] = form
    -- If the machines left too little for the promotion, keep the
    -- specialist's basic troop in every slot that would have used it.
    if upgrade and e.resultFight > r.budget then
        for i = 0, #r.creatures - 1 do
            if r.creatures[i] == e.result then r.creatures[i] = troop end
        end
    end
end

local function distribute(e: E.ArmyBudget, r: E.ArmyBudgetResult)
    -- Reserve a soldier in each affordable group, specialist first. Pass
    -- the unspent share of each group on to the cheaper recruits.
    local balance = e.budget
    for _, slot in ipairs({2, 0, 1}) do
        local cost = e.fight[slot]
        if cost > 0 and cost <= balance then
            r.counts[slot] = 1
            balance -= cost
        end
    end
    for _, slot in ipairs({2, 1}) do
        if r.counts[slot] == 0 then continue end
        local cost = e.fight[slot]
        local share = if slot == 2 then 3 else 4
        local high = balance * share // 5 // cost
        local extra = G.roll(high // 2, high)
        r.counts[slot] += extra
        balance -= extra * cost
    end
    for slot = 0, 2 do
        if r.counts[slot] == 0 then continue end
        local cost = e.fight[slot]
        r.counts[slot] += balance // cost
        balance %= cost
    end
end

return table.freeze({specialty = specialty, draft = draft, distribute = distribute})
