--!strict
--@library
-- Difficulty Mod 4133-4882. Each preference sees the result of earlier
-- swaps, including any item the backpack was too full to receive.
local api = require("./api")
local book = require("./ids").artifact.spellBook

-- Inclusive runs of mutually competing artifacts, in the script's order.
local right = {7,12,35,35,38,38,128,128,146,146,148,148}
local left = {13,18,34,34,39,39,154,154,157,157}
local head = {19,24,36,36,44,44,123,124,149,149}
local head20 = {19,24,123,124,149,149}
local head21 = {20,24,123,124,149,149}
local head22 = {19,24,36,36,123,124,149,149}
local head124 = {19,24,36,36,44,44,149,149}
local body = {25,31,40,40,147,147}
local cloak = {72,72,42,42,78,78,55,55,58,58,109,109,83,83,68,68,99,99}
local boots = {56,56,59,59,90,90,98,98,32,32,41,41,151,151}
local neck = {33,33,54,54,43,43,66,66,71,71,76,76,97,97,100,108,150,150}

local function prefer(id: number, group: {number}, magic: boolean?)
    return {item=id, group=group, magic=magic}
end

local order = {
    prefer(8,right), prefer(38,right), prefer(9,right), prefer(10,right), prefer(11,right),
    prefer(128,right), prefer(35,right), prefer(12,right),
    prefer(14,left), prefer(15,left), prefer(16,left), prefer(17,left), prefer(39,left),
    prefer(34,left), prefer(18,left),
    prefer(20,head20), prefer(21,head21), prefer(22,head22), prefer(23,head22), prefer(44,head),
    prefer(24,head,true), prefer(124,head124,true), prefer(36,head),
    prefer(26,body,true), prefer(27,body,true), prefer(28,body,true), prefer(31,body), prefer(29,body,true),
    prefer(40,body), prefer(30,body,true),
    prefer(42,cloak), prefer(99,cloak), prefer(72,cloak), prefer(32,boots), prefer(98,boots),
    prefer(43,neck,true), prefer(97,neck), prefer(33,neck), prefer(108,neck),
}
local rings = {67,110,113}
local idle = {63,64,65,52,53,84,85,111,112,114,115,116,117}
local twins = {46,47,48,49,50,51,60,61,62,73,74,75,79,80,81,82,86,87,88,89,91,92,93,126,127}

local function visit(e: api.TurnActor, r: api.TurnActorResult)
    local inventory = e.hero.inventory
    local worn: {[number]:number} = {}
    local pack: {[number]:number} = {}
    for i=0,18 do
        local id = inventory.body[i]
        if id >= 0 then worn[id] = (worn[id] or 0)+1 end
    end
    for i=0,63 do
        local id = inventory.pack[i]
        if id >= 0 then pack[id] = (pack[id] or 0)+1 end
    end
    for i=e.cursor+1,#order do
        local row = order[i]
        if pack[row.item] ~= 1 or worn[row.item] or (row.magic and not worn[book]) then continue end
        local previous = -1
        for j=1,#row.group,2 do
            for id=row.group[j],row.group[j+1] do
                if id ~= row.item and worn[id] == 1 then previous = id end
            end
        end
        r.action, r.item, r.previous, r.cursor = "prefer", row.item, previous, i
        return
    end
    local cursor = #order
    for group, list in {rings,idle,twins} do
        local keep = if group == 3 then 1 else 0
        for _,id in list do
            cursor += 1
            if cursor <= e.cursor or (worn[id] or 0) <= keep then continue end
            if group == 1 and (worn[id] ~= 1 or pack[id]) then continue end
            r.action, r.item, r.keep, r.cursor = "stow", id, keep, cursor
            return
        end
    end
end

return {visit=visit}
