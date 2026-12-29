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

local function initialAbilities(faction: number): number
    return bit32.lshift(1,start[faction+1])
end

-- WoG 27 (WOG_51_NPC_GetSummonerSkillPower).
local function summoner(rank: number, power: number): number
    local weight = if rank==0 then 1 else rank^rank
    local v = math.floor((power*weight+1)/(weight+1)+0.5)
    local result = 0
    while v/2 > 0.35 do
        result += 1
        v /= 2
    end
    return result
end

local function gear(c: api.Commander, id: number): boolean
    for i = 0,5 do if c.equipment[i] == id then return true end end
    return false
end

-- One row per skill, one number per level: attack, defense, percent of
-- health and damage, magic power, speed, magic resistance.
local plain = {{2,5,9,15,25},{4,10,18,30,50},{10,25,45,70,100},{10,25,45,70,100},
               {1,3,6,14,29},{1,2,3,4,6},{5,15,35,60,90}}
-- WoG 27 replaces the table (OnGameEnter, 7771384).
local better = {{4,10,18,30,50},{8,20,36,60,100},{20,50,90,140,200},{20,50,90,140,200},
                {2,5,10,20,40},{2,3,5,7,9},{10,20,40,65,90}}
-- "advanced classes skills" 11663 writes three rows of the table of the game.
if api.profile.advanced_classes ~= nil then
    plain[1],plain[2],plain[7] = {3,7,12,18,25},{3,7,12,18,25},{5,10,15,25,35}
end

local function tables(enhanced: boolean): {{number}}
    return if enhanced then better else plain
end

-- The numbers of a Commander before skills and artifacts.
local function base(n: api.Commander, enhanced: boolean): {number}
    local health = 40+n.level*20+n.healthOffset
    local damage = 12+n.level*4+n.damageOffset
    return {5+n.stones[1],5+n.stones[2],health,damage,1+n.stones[0],
            (if enhanced then 5 else 4)+n.stones[3],5}
end

-- Stat, current bonus and victories left until the next point.
local function increase(id: number, won: number): (number, number, number)
    if id==146 or id==154 then return (if id==146 then 1 else 2), 5+won//6, 6-won%6 end
    if id==147 or id==148 then return (if id==147 then 3 else 4), 12+won, 1 end
    if id==150 or id==151 then return (if id==150 then 5 else 6), 1+won//10, 10-won%10 end
    return 0,0,0
end

-- NPC::CalcSkill for all seven of them.
local function grown(n: api.Commander, from: {number}, enhanced: boolean,
                     captions: {[number]:api.CommanderGearText}?): {number}
    local values,bonuses,s = table.clone(from),tables(enhanced),n.skills
    local ring = gear(n,155)
    local function grow(i: number, amount: number)
        if i==3 or i==4 then values[i] += values[i]*amount//100
        else values[i] += amount end
    end
    -- Slava's Ring gives the second level's bonus in place of a lower one.
    for i = 1,7 do
        local skill = if i==7 then n.resistanceRank else s[i-1]
        if skill>0 and not (ring and skill<2) then grow(i,bonuses[i][skill]) end
    end
    local worn = false
    for i = 0,5 do
        local id,t = n.equipment[i],n.battles[i]
        local index,bonus,remaining = increase(id,t)
        if captions and id>=146 then
            local line = captions[i]
            line.row = 226+id-146
            if index>0 then line.first,line.second,line.third = bonus,bonus+1,remaining end
        end
        if id==155 and not worn then
            worn = true
            for j = 1,7 do
                local skill = if j==7 then n.resistanceRank else s[j-1]
                if skill<2 then grow(j,bonuses[j][2]) end
            end
        elseif index>0 then
            grow(index,bonus)
        end
    end
    return values
end

return table.freeze({tables=tables, base=base, grown=grown, classes=classes, skills=skills, ability=ability, pairs=pairsById, has=has,
                     count=count, initialAbilities=initialAbilities, summoner=summoner, gear=gear})
