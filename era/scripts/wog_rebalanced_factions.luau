--!strict
--@setting 7
-- WoG 37, 198, 199. Add 1 to balance creatures, 2 for hero specialties
-- and starting skills, 4 for starting armies and future recruits.
local api = require("./api")
local hero = require("./rebalanced_heroes")
local m = require("./ids").creature

local function creature(e: api.Creature, r: api.CreatureResult, setting: number)
    if not bit32.btest(setting, 1) then return end
    local id = e.id
    if not e.policy.neutral and id == m.halfling then
        r.defense += 2
        r.shots = math.max(0, r.shots-10)
        r.speed += 1
        r.maxDamage -= 1
    elseif id == 46 or id == 47 then
        r.growth += 1
    elseif id == 53 then
        r.defense += 1
        r.hitPoints += 10
        r.cost[6] += 50
    elseif id == 101 then
        r.twice = true
        r.attack -= 1
        r.defense -= 2
        r.maxDamage -= 2
        r.cost[6] += 20
    elseif not e.policy.enhanced then
        if id == 42 or id == 43 then r.growth += 5
        elseif id == 44 then
            r.defense += 1
            r.hitPoints += 2
            r.cost[6] += 10
        elseif id == 45 then
            r.defense += 1
            r.hitPoints += 2
            r.maxDamage += 1
            r.twice = true
        elseif id == 49 then
            r.hitPoints += 5
            r.maxDamage += 1
            r.cost[6] += 20
        elseif id == 51 then r.cost[6] -= 25
        elseif id == 55 then r.cost[6] -= 600
        elseif id == 109 then
            r.attack += 2
            r.defense += 1
        elseif id == 111 then
            r.attack += 2
            r.hitPoints += 50
            r.speed += 2
            r.cost[6] += 500
        elseif id == m.phoenix and not e.policy.conflux then r.hitPoints -= 50 end
    end
end

local function mature(e: api.Mature, r: api.MatureResult, setting: number)
    if not bit32.btest(setting, 1) or e.policy.enhanced then return end
    r.unit,r.hp,r.gold = m.wyvernMonarch,20,25
    r.stage = if e.day >= 22 then 2 elseif e.day >= 15 then 1 else 0
end

local function fort(e: api.HillFort, r: api.HillFortResult, setting: number)
    if not bit32.btest(setting, 1) or e.policy.neutral then return end
    if e.creature == m.masterGremlin then r.upgrade = m.halfling
    elseif e.creature == m.halfling then r.upgrade = m.masterGremlin
    elseif not e.policy.rampart then
        if e.creature == 133 then r.upgrade,r.free = 134,true
        elseif e.creature == 134 then r.upgrade,r.free = 135,true
        elseif e.creature == 135 then r.upgrade,r.free = 133,true end
    end
end

local function prepare(e: api.HeroStart, r: api.HeroStartResult, setting: number)
    hero.prepare(e,r,setting)
    if not e.random or not bit32.btest(setting, 4) then return end
    local h = e.hero
    for i = 0, 6 do
        local id = r.unit[i]
        if h >= 16 and h <= 31 then
            if id == 16 then r.unit[i],r.count[i] = if h == 17 then 17 else 14, 5
            elseif id == 18 then r.unit[i],r.count[i] = 14,10 end
        elseif h >= 32 and h <= 47 and id == 32 then
            if h == 34 then r.unit[i],r.count[i] = 33,2 else r.unit[i] = 30 end
        elseif h >= 48 and h <= 63 and e.policy.enhanced and id == 44 then r.count[i] = 3
        elseif h >= 65 and h <= 79 and id == 58 then r.unit[i],r.count[i] = 60,3
        elseif h == 112 and id == 106 then r.unit[i],r.count[i] = 98,15
        elseif h == 114 and id == 100 then r.unit[i],r.count[i] = 98,12 end
    end
    if h == 1 then
        r.unit[1], r.count[1], r.unit[2], r.count[2] = 2,5,3,1
    elseif h == 64 then
        for i = 0, 2 do r.unit[i],r.count[i] = 59, if i == 1 then 4 else 5 end
    elseif h == 71 or h == 87 or h == 100 then
        r.unit[2],r.count[2] = -1,0
        if h == 71 then r.unit[1],r.count[1] = -1,0 end
    elseif h == 113 then
        r.unit[2],r.count[2],r.unit[3],r.count[3] = 99,1,99,1
    elseif h == 114 then
        r.unit[2],r.count[2] = 101,1
    end
end

return {onCreature=creature, onHillFort=fort, onMature=mature, onHeroStart=prepare,
    onLegacyBonus=hero.bonus, onChampion=hero.champion, onRecruits=hero.recruits, onHeroNote=hero.hint}
