--!strict
--@library
local api = require("./api")

local classes = {"Paladin","Hierophant","Temple Guardian","Succubus","Soul Eater",
    "Brute","Ogre Leader","Shaman","Astral Spirit"}
local skills = {"Attack","Defense","Health","Damage","Magic","Speed"}
local powers = {"Pierce defense","Fear","Maximum damage","No retaliation","Shooting",
    "Endless retaliation","Attack all adjacent","Fire Shield","Block","Double strike",
    "Paralysis","Regeneration","Death stare","Charge","Flight"}
local pairsById = {{0,1},{0,2},{0,3},{0,4},{0,5},{1,2},{1,3},{1,4},{1,5},
                   {2,3},{2,4},{2,5},{3,4},{3,5},{4,5}}
local start = {5,7,4,14,1,3,8,12,0}

local function ability(index: number, enhanced: boolean): string
    if enhanced and index == 12 then return "Poison" end
    if enhanced and index == 7 then return "Magic Mirror" end
    return powers[index+1]
end

local function has(bits: number, position: number): boolean
    return bit32.extract(bits,position)==1
end

local function count(npc: api.Commander, level: number): number
    local n = 0
    for i = 0,5 do if npc.skills[i] >= level then n += 1 end end
    return n
end

local function begin(c: api.MutableCommander, faction: number, enhanced: boolean)
    c.status,c.faction = "alive",faction
    if enhanced then c.abilities = bit32.bor(c.abilities,bit32.lshift(1,start[faction+1])) end
end

local function gear(c: api.Commander, id: number): boolean
    for i = 0,5 do if c.equipment[i] == id then return true end end
    return false
end

return table.freeze({classes=classes, skills=skills, ability=ability, pairs=pairsById, has=has,
                     count=count, begin=begin, gear=gear})
