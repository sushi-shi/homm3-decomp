--!strict
--@library
-- WoG 38. Karma grows with the battles against wandering monsters and brings creatures of its own.
local api = require("./api")
local draw = require("./framework").draw
local c = require("./ids").creature
local fits = require("./battle_cells").fits
local rampart = 1

local pairs = {
    {c.peasant,c.pixie}, {c.sprite,c.halfling},
    {c.airElemental,c.boar,c.rogue}, {c.stormElemental,c.ghost,c.ghost},
    {c.waterElemental,c.mummy,c.nomad}, {c.iceElemental,c.airMessenger,c.sylvanCentaur},
    {c.fireElemental,c.fireMessenger,c.sharpshooter}, {c.energyElemental,c.earthMessenger,c.waterMessenger},
    {c.earthElemental,c.arcticSharpshooter,c.werewolf}, {c.magmaElemental,c.lavaSharpshooter,c.troll},
    {c.psychicElemental,c.warZealot,c.sorceress}, {c.magicElemental,c.nightmare,c.enchanter,c.hellSteed},
    {c.firebird,c.gorynych}, {c.phoenix,c.gorynych},
}

-- Lines 47 to 64. One battle of ten has no karma and does not count.
local function begin(e: api.BattlePrepare, r: api.BattlePrepareResult)
    if e.stage ~= "encounter" or e.attacker < 0 then return end
    r.setEncounter = true
    r.counter, r.roll = math.max(1, e.encounter.counter), api.draw(0, 9)
    if r.roll == 0 then return end
    r.counter = math.min(2147483647, r.counter + 1)
    if e.encounter.human then r.seed = api.draw(math.min(2147483647, r.counter + 1000000), 2147483647) end
end

-- Lines 119 to 150. Pick from actual openings in the eight-cell band,
-- leaving space for the other half of a wide defender and earlier bands.
type Positions = {occupied: {[number]: boolean}, room: number}
local function place(board: api.BattleDeploy, taken: Positions, stack: api.GuardHex,
                     unit: number, count: number, hex: number, seed: number)
    if unit < 0 or board.footprint[unit] == 0 or taken.room == 0 then return end
    local offset = if board.footprint[unit] == 2 then -1 else 0
    local free: {number} = {}
    for pos = hex, hex+7 do
        if fits(board, taken.occupied, pos, offset) then table.insert(free, pos) end
    end
    if #free == 0 then return end
    local _, index = draw(seed, 0, #free-1)
    local pos = free[index+1]
    taken.room -= 1
    taken.occupied[pos], taken.occupied[pos+offset] = true, true
    stack.unit, stack.count, stack.hex = unit, math.min(1000000, count), pos
end

-- Lines 153 to 242. Two equal stacks.
local function calculated(board: api.BattleDeploy, taken: Positions, r: api.BattleArrivals, multiplier: number)
    local e = board.encounter
    local _, bit = draw(e.seed, 0, 1)
    local unit = 0
    if e.counter < 140 then
        local group = pairs[e.counter//10+1]
        unit = group[1 + (if #group == 2 then bit else api.draw(0, #group-1))]
    elseif bit == 0 then
        unit = api.draw(c.supremeArchangel, c.sacredPhoenix)
    else
        unit = api.draw(c.azureDragon, c.enchanter)
        if unit == c.enchanter then unit = c.dracolich end
    end
    for i = 0, 1 do place(board, taken, r.stacks[i], unit, e.counter*multiplier, 73 + i*34, e.seed) end
end

-- Lines 67 to 116
local function troops(board: api.BattleDeploy, out: api.BattleDeployResult, multiplier: number)
    if board.stage ~= "reinforce" then return end
    local e, r = board.encounter, out.arrivals
    if not e.human or e.roll == 0 or e.counter == 0 then return end
    local taken: Positions = {occupied = {}, room = 0}
    for i = 21, 40 do
        if board.vacant[i] then taken.room += 1 end
    end
    if e.roll >= 8 then return calculated(board, taken, r, multiplier) end
    local first, step, stacks, size = 5, 34, 6, 1
    if e.roll > 5 then first, step, stacks, size = 91, 0, 1, 4
    elseif e.roll > 3 then first, stacks, size = 39, 3, 2 end
    local level = math.min(13, e.counter//10)
    -- Only the upper seven ranks draw from upgraded dwellings.
    local upgraded = level >= 7
    for i = 0, stacks-1 do
        local hex = first + i*step
        local seed = (hex*2-step)*(i+1) - 10000000 + e.seed
        local _, town = draw(seed, 0, 7)
        local unit = board.roster[town*14 + level//2 + (if upgraded then 7 else 0)]
        if town == rampart and level >= 12 and api.profile.wog_rampart_dragons then
            unit = if upgraded then c.goldDragon else c.greenDragon
        end
        place(board, taken, r.stacks[i], unit, e.counter*size*multiplier, hex, seed)
    end
end

-- Lines 266 to 272
local function reward(e: api.BattleReward, r: api.BattleRewardResult, multiplier: number)
    if e.stage == "defeat" and e.attacker >= 0 then
        r.setCounter, r.counter = true, 1
    elseif e.stage == "adventure" and not e.human and e.encounter.counter > 0 then
        local rank = e.encounter.counter//10 + 1
        r.field.kind, r.field.amount = "experience", math.min(2147483647, rank*rank*100*multiplier)
    end
end

return {begin = begin, troops = troops, reward = reward}
