--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local unit = C.creature

local function active(): boolean
    return G.feature() == "tougher_karma" or not G.enabled("tougher_karma")
end

local function prepare(e: E.BattlePrepare, r: E.BattlePrepareResult)
    if e.stage ~= "encounter" or e.attacker < 0 or not active() then return end
    r.setEncounter = true
    r.counter = math.max(1, e.encounter.counter)
    r.roll = G.roll(0, 9)
    if r.roll == 0 then return end
    r.counter = math.min(2147483647, r.counter + 1)
    if e.encounter.human then r.seed = G.roll(1, 1000000000) end
end

-- Replay the encounter's minstd_rand stream from the saved seed. Use
-- equally sized buckets and redraw the short tail, even for one option.
local function draws(seed: number): (number) -> number
    local state = math.max(1, seed % 2147483647)
    return function(count: number): number
        local width = 2147483645 // count
        repeat
            state = state * 48271 % 2147483647
        until state - 1 < count * width
        return (state - 1) // width
    end
end

-- Repeated entries give a creature a larger share of its band.
local bands = {
    {unit.peasant, unit.pixie},
    {unit.sprite, unit.halfling},
    {unit.airElemental, unit.boar, unit.rogue},
    {unit.stormElemental, unit.ghost, unit.ghost},
    {unit.waterElemental, unit.mummy, unit.nomad},
    {unit.iceElemental, unit.airMessenger, unit.sylvanCentaur},
    {unit.fireElemental, unit.fireMessenger, unit.sharpshooter},
    {unit.energyElemental, unit.earthMessenger, unit.waterMessenger},
    {unit.earthElemental, unit.arcticSharpshooter, unit.werewolf},
    {unit.magmaElemental, unit.lavaSharpshooter, unit.troll},
    {unit.psychicElemental, unit.warZealot, unit.sorceress},
    {unit.magicElemental, unit.nightmare, unit.enchanter, unit.hellSteed},
    {unit.firebird, unit.gorynych},
    {unit.phoenix, unit.gorynych},
}

local function neutral(e: E.BattleDeploy, level: number, pick: (number) -> number): number
    local choices: {number} = {}
    local function consider(id: number)
        if e.footprint[id] > 0 then table.insert(choices, id) end
    end
    if level < #bands then
        for _, id in ipairs(bands[level + 1]) do consider(id) end
    else
        if pick(2) == 1 then
            for id = unit.supremeArchangel, unit.sacredPhoenix do consider(id) end
        end
        if #choices == 0 then
            for id = unit.azureDragon, unit.rustDragon do consider(id) end
            consider(unit.dracolich)
        end
    end
    return if #choices == 0 then -1 else choices[pick(#choices) + 1]
end

local function deploy(e: E.BattleDeploy, r: E.BattleDeployResult)
    local encounter = e.encounter
    if e.stage ~= "reinforce" or not encounter.human or encounter.roll == 0
        or encounter.counter <= 0 or not active() then return end

    local pick = draws(encounter.seed)
    local room = 0
    for i = 21, 40 do
        if e.vacant[i] then room += 1 end
    end
    local taken: {[number]: boolean} = {}
    local function open(hex: number): boolean
        return hex > 0 and hex < 186 and hex % 17 ~= 0 and hex % 17 ~= 16
            and not e.blocked[hex] and not taken[hex]
    end

    local used = 0
    local function add(id: number, count: number, start: number)
        if room == 0 or id < 0 or e.footprint[id] == 0 then return end
        -- A wide defender's front cell is immediately left of its anchor.
        local offset = if e.footprint[id] == 2 then -1 else 0
        local spaces: {number} = {}
        for hex = start, start + 7 do
            if open(hex) and open(hex + offset) then table.insert(spaces, hex) end
        end
        if #spaces == 0 then return end
        local hex = spaces[pick(#spaces) + 1]
        taken[hex] = true
        taken[hex + offset] = true
        local stack = r.arrivals.stacks[used]
        stack.unit = id
        stack.count = math.min(1000000, count)
        stack.hex = hex
        stack.ally = false
        room -= 1
        used += 1
    end

    local level = encounter.counter // 10
    local troops = encounter.counter
    if G.feature() == "tougher_karma" then
        troops = G.measure("growth", troops, {low = 1, high = 1000000})
    end
    if encounter.roll >= 8 then
        local id = neutral(e, level, pick)
        add(id, troops, 73)
        add(id, troops, 107)
        return
    end

    local groups = if encounter.roll > 5 then 1 elseif encounter.roll > 3 then 3 else 6
    local start = if groups == 1 then 91 elseif groups == 3 then 39 else 5
    troops *= if groups == 1 then 4 elseif groups == 3 then 2 else 1
    level = math.min(level, 13)
    local dwelling = level // 2 + (if level >= 7 then 7 else 0)

    -- Choose the entire roster before looking for landing spaces. A rematch
    -- keeps these choices even if different hexes are free this time.
    local roster: {number} = {}
    for i = 1, groups do roster[i] = e.roster[pick(8) * 14 + dwelling] end
    for i = 1, groups do add(roster[i], troops, start + (i - 1) * 34) end
end

local function settle(e: E.BattleReward, r: E.BattleRewardResult)
    if not active() or e.attacker < 0 then return end
    if e.stage == "defeat" then
        r.setCounter = true
        r.counter = 1
    elseif e.stage == "adventure" and not e.encounter.human and e.winner == e.attacker
        and e.encounter.counter > 0 and e.encounter.roll ~= 0 then
        -- Computer battles skip the wave and award experience once on victory.
        local rank = e.encounter.counter // 10 + 1
        r.field.amount = G.measure("reward", 0, {rank = rank})
        if r.field.amount > 0 then r.field.kind = "experience" end
    end
end

return table.freeze({prepare = prepare, deploy = deploy, settle = settle})
