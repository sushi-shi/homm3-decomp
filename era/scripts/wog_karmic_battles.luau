--!strict
--@setting 1
-- WoG 38. Set to 2 for Tougher Karmic Battles.
local api = require("./api")
local draw = require("./framework").draw
local c = require("./ids").creature
local pairs = {
    {c.peasant,c.pixie}, {c.sprite,c.halfling},
    {c.airElemental,c.boar,c.rogue}, {c.stormElemental,c.ghost,c.ghost},
    {c.waterElemental,c.mummy,c.nomad}, {c.iceElemental,c.airMessenger,c.sylvanCentaur},
    {c.fireElemental,c.fireMessenger,c.sharpshooter}, {c.energyElemental,c.earthMessenger,c.waterMessenger},
    {c.earthElemental,c.arcticSharpshooter,c.werewolf}, {c.magmaElemental,c.lavaSharpshooter,c.troll},
    {c.psychicElemental,c.warZealot,c.sorceress}, {c.magicElemental,c.nightmare,c.enchanter,c.hellSteed},
    {c.firebird,c.gorynych}, {c.phoenix,c.gorynych},
}
local function fixed(e: api.Karma, counter: number): number
    local _, bit = draw(e.seed,0,1)
    if counter < 140 then
        local group = pairs[counter//10+1]
        local index = if #group == 2 then bit else e.random[0]%#group
        local unit = group[index+1]
        return if e.expanded or unit < 150 then unit else group[1]
    end
    if bit == 0 and e.expanded then return c.supremeArchangel+e.random[1]%9 end
    local unit = c.azureDragon+e.random[1]%5
    return if unit == c.enchanter and e.expanded then c.dracolich else unit
end
local function karma(e: api.Karma, r: api.KarmaResult, setting: number)
    local counter = math.min(2147483647,math.max(1,e.counter) + (if e.roll > 0 then 1 else 0))
    local multiplier = if setting == 2 then 2 else 1
    r.counter = counter
    if not e.human then
        local rank = counter//10+1
        r.bonus = math.min(2147483647,rank*rank*100*multiplier)
        return
    end
    if e.roll == 0 then return end
    if e.roll >= 8 then
        local unit = fixed(e,counter)
        for i = 0,1 do
            local stack = r.stacks[i]
            stack.unit, stack.count = unit, math.min(1000000,counter*multiplier)
            stack.hex, stack.pick = 73+i*34, e.seed
        end
        return
    end
    local first, step, stacks, size = 5, 34, 6, 1
    if e.roll > 5 then first, step, stacks, size = 91,0,1,4
    elseif e.roll > 3 then first, stacks, size = 39,3,2 end
    local rank = math.min(13,counter//10)
    -- VR:B maps every nonzero number to true, including negative values.
    local tier = rank//2 + (if rank == 6 then 0 else 7)
    for i = 0,stacks-1 do
        local pos = first+i*step
        local seed = (pos*2-step)*(i+1)-10000000+e.seed
        local _, faction = draw(seed,0,7)
        local stack = r.stacks[i]
        stack.unit = e.roster[faction*14+tier]
        stack.count = math.min(1000000,counter*size*multiplier)
        stack.hex, stack.pick = pos, seed%2147483648
    end
end
return {onKarma=karma}
