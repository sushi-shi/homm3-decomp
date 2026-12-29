--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local Menu = require("./landmark_menu")
local Site = require("./landmark_sites")

local unit = C.creature
local text = T.transformation_altar
local investment, faction = 1, 2
local rates = {100, 75, 66, 50, 33, 25, 10, 0}
local neutral = {
    {unit.halfling},
    {unit.rogue},
    {unit.mummy},
    {unit.sharpshooter},
    {unit.arcticSharpshooter, unit.lavaSharpshooter, unit.goldGolem},
    {unit.enchanter, unit.sorceress, unit.diamondGolem},
    {unit.faerieDragon},
    {unit.faerieDragon},
}

-- Each faction has one column even if the neutral column offers several units.
type Group = {slot: number, current: number, factions: number, columns: {{number}}}

local function destinations(e: E.Visit, slot: number): Group?
    local troop = e.troops[slot]
    local id = troop.unit
    if id < 0 or id >= #e.costs or troop.count == 0 or troop.level < 0 or troop.level > 7
        or (id >= unit.catapult and id <= unit.arrowTowers)
        or (id >= unit.ghost and id <= unit.emissaryOfLore)
        or (id >= unit.paladinA and id <= unit.astralSpiritD)
        or (e.expanded and e.fight[id] > e.fight[unit.darknessDragon]) then
        return nil
    end
    local tier = troop.level
    if tier >= 6 and e.expanded and e.fight[id] >= e.fight[unit.bloodDragon] then tier = 7 end
    local columns: {{number}} = {}
    local factions = 0
    for i = 1, #Site.towns do columns[i] = {} end
    local function add(town: number, target: number)
        if target < 0 or target >= #e.costs or e.costs[target] < 0 or e.health[target] <= 0 then return end
        local options = columns[town + 1]
        if #options == 0 then factions += 1 end
        table.insert(options, target)
    end
    for town = 0, 8 do
        if tier == 7 then
            add(town, unit.supremeArchangel + town)
        elseif tier == 6 and town == 1 and G.enabled("rampart_dragons") then
            add(town, unit.greenDragon)
        else
            add(town, e.basic[7 * town + tier])
        end
    end
    if tier == 6 and e.expanded then
        add(9, unit.gorynych)
    else
        for _, target in ipairs(neutral[tier + 1]) do add(9, target) end
    end
    if factions < 2 then return nil end
    local current = if troop.faction < 0 then 9 else troop.faction
    return {slot = slot, current = current, factions = factions, columns = columns}
end

local function invest(e: E.Visit, r: E.VisitResult, available: number, count: number): number?
    local rows: {Menu.Row} = {}
    for _, rate in ipairs(rates) do
        local cost = available * rate // 100
        if #rows > 0 and rows[#rows].detail == cost then continue end
        local quote = if cost > 0 then text.invest({mana = cost}) else text.randomFactions()
        local score = if cost == 0 then 1 elseif cost >= 25 and cost <= e.mana * 3 // 4 then cost else 0
        table.insert(rows, Menu.row(cost + 1, cost, quote, score))
    end
    local index = Menu.pick(e, r, investment, text.transform({count = count}), rows)
    if not index then return nil end
    return rows[index].detail
end

local function chooseFaction(e: E.Visit, r: E.VisitResult, groups: {Group}): number?
    local rows: {Menu.Row} = {}
    for i, town in ipairs(Site.towns) do
        local count = 0
        for _, group in ipairs(groups) do
            if group.current == i - 1 then continue end
            if #group.columns[i] == 0 then
                count = 0
                break
            end
            count += 1
        end
        if count > 0 then
            local quote = text.faction({count = count, faction = town})
            table.insert(rows, Menu.row(i, count, quote, if i - 1 == e.town then 20 else count))
        end
    end
    local index = Menu.pick(e, r, faction, text.chooseFaction(), rows)
    if not index then return nil end
    return rows[index].id - 1
end

local function draw(group: Group, chosen: number, chance: number): number
    -- Six tickets split evenly among one, two or three units. A paid
    -- miss is distributed only among the other eligible factions.
    local others = group.factions - 1
    local total = if chance == 0 then group.factions else 100 * others
    local roll = G.roll(0, 6 * total - 1)
    local result: number? = nil
    for i, options in ipairs(group.columns) do
        if #options == 0 then continue end
        local weight = if chance == 0 then 1 elseif i - 1 == chosen then chance * others else 100 - chance
        local tickets = 6 * weight
        if roll < tickets then
            result = options[1 + roll % #options]
            break
        end
        roll -= tickets
    end
    assert(result ~= nil, "Incomplete transformation table")
    return result
end

local function transform(e: E.Visit, r: E.VisitResult)
    if not Site.claim(e, r) then return end
    r.requireArmy = true
    if e.state[0] == e.week then return Menu.refuse(r, text.closed()) end
    local groups: {Group} = {}
    for slot = 0, #e.troops - 1 do
        local group = destinations(e, slot)
        if group then table.insert(groups, group) end
    end
    if #groups == 0 then return Menu.refuse(r, text.noTroops()) end
    local limit = G.measure("limit", 0, {low = 1, high = 100})
    local available = math.clamp(e.mana, 0, limit)
    local chance = e.memo[0]
    if e.phase ~= faction then
        local paid = invest(e, r, available, #groups)
        if paid == nil then return end
        chance = paid
        r.memo[0] = chance
    end
    if chance < 0 or chance > available then return Menu.refuse(r, text.noMana()) end
    local chosen = -1
    if chance > 0 then
        local town = chooseFaction(e, r, groups)
        if town == nil then return end
        chosen = town
    end

    local changed = 0
    for _, group in ipairs(groups) do
        if group.current == chosen then continue end
        local target = draw(group, chosen, chance)
        local troop = e.troops[group.slot]
        if target == troop.unit then continue end
        local edit = r.stacks[group.slot]
        edit.kind = "retrain"
        edit.unit = target
        edit.count = troop.count
        changed += 1
    end
    r.mana -= chance
    r.state[0] = e.week
    r.closed = true
    r.refresh = "dialog"
    r.prompt = text.result({count = changed})
    r.sound = "TELPTOUT.wav"
end

return table.freeze({transform = transform})
