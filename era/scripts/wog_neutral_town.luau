--!strict
-- WoG 67. Neutral Conflux. Needs the expansion creature table.
local api = require("./api")
local ids = require("./ids")
local unit, hero = ids.creature, ids.hero
local base = {138,140,164,194,193,195,168}
local elite = {143,142,166,144,136,172,135}
local levels: {[number]: number} = {}
for i = 1, 7 do levels[base[i]], levels[elite[i]] = i-1, i-1 end

local function setup(e: api.FactionSetup, r: api.FactionSetupResult)
    r.options.neutral = e.expanded
end
local function roster(e: api.TownRoster, r: api.TownRosterResult)
    if e.expanded and e.town == ids.town.conflux then
        r.basic, r.upgrade = base[e.tier+1], elite[e.tier+1]
    end
end

local function creature(e: api.Creature, r: api.CreatureResult)
    local id = e.id
    if not e.expanded or not levels[id] then return end
    r.town, r.tier = ids.town.conflux, levels[id]
    if id == unit.fireMessenger or id == unit.airMessenger then
        local air = id == unit.airMessenger
        r.cost[6] = if air then 300 else 250
        r.fight, r.value, r.growth, r.horde = e.peerFight, e.peerValue, e.peerGrowth, e.peerHorde
        r.speed, r.attack, r.defense = if air then 8 else 5, if air then 10 else 8, 8
        r.minDamage, r.maxDamage = if air then 4 else 3, if air then 6 else 5
        r.hitPoints, r.twice, r.flying, r.morale, r.alive = 30, true, air, true, true
        r.freeAttack, r.mindImmune, r.wide, r.fireImmune = false, false, false, false
    elseif id == 143 then r.growth, r.cost[6] = 14, 90
    elseif id == 138 then r.growth = 14
    elseif id == 140 then r.growth = 7
    elseif id == 144 then r.growth = 4
    elseif id == 193 or id == 136 then r.growth = 3
    elseif id == 168 then r.cost[6], r.cost[1] = 3200, 1
    elseif id == 135 then
        r.hitPoints, r.minDamage, r.speed = 300, 30, 15
        r.cost[6], r.cost[1], r.cost[3] = 5000, 5, 0
        r.fight, r.value = e.peerFight*6//5, e.peerValue*6//5
    end
end

local function champion(e: api.Champion, r: api.ChampionResult)
    if not e.policy.neutral then return end
    if e.hero == hero.pasis then
        r.kind, r.target, r.attack, r.defense, r.damage = 4,194,2,1,2
        r.title, r.detail = "Werewolves", "Werewolves and Trolls gain +2 Attack, +1 Defense and +2 Damage."
    elseif e.hero == hero.thunar then
        r.kind, r.target, r.title, r.detail = 0,13,"Estates","Estates increases by 5% per level."
    elseif e.hero == hero.ignissa then
        r.kind, r.target, r.title, r.detail = 0,20,"Artillery","Improves Ballista Attack and Defense with level."
    elseif e.hero == hero.lacus then
        r.kind, r.target, r.title, r.detail = 5,2,"Speed","All troops receive +2 Speed."
    elseif e.hero == hero.monere then
        r.kind, r.target, r.attack, r.defense, r.damage = 4,193,3,3,3
        r.title, r.detail = "Sorceresses", "Sorceresses and Enchanters gain +3 Attack, Defense and Damage."
    elseif e.hero == hero.erdamon then
        r.kind, r.target, r.title, r.detail = 0,23,"Armorer","Armorer improves by 5% per level."
    elseif e.hero == hero.fiur then
        r.kind, r.target, r.title, r.detail = 1,166,"Messengers","Fire and Air Messengers improve with level."
    elseif e.hero == hero.kalt then
        r.kind, r.target, r.title, r.detail = 0,21,"Learning","Improves Learning and gains 100 experience per day."
    end
end

local function bonus(e: api.LegacyBonus, r: api.LegacyBonusResult)
    if e.policy.neutral and e.hero == hero.kalt then r.experience += 100 end
end

local function prepare(e: api.HeroStart, r: api.HeroStartResult)
    if not e.policy.neutral then return end
    if e.hero == hero.erdamon then r.skill[19], r.skill[23] = 0, 2 end
    for i = 0, 6 do
        if r.unit[i] == 118 then r.unit[i] = 138
        elseif r.unit[i] == 112 then r.unit[i] = 140
        elseif r.unit[i] == 115 then r.unit[i] = 164 end
    end
end

local function recruits(e: api.Recruits, r: api.RecruitsResult)
    if not e.policy.neutral or e.hero < 128 or e.hero > 143 then return end
    r.unit[0],r.low[0],r.high[0] = 138,30,45
    r.unit[1],r.low[1],r.high[1] = 140,2,6
    r.unit[2],r.low[2],r.high[2] = -1,0,0
end

-- Map generator templates. Exchange the visible object while keeping its
-- entrance and original walkable squares. Ignore the Natural Calamity.
local elemental = {59,69,72,71,70,60,61}
local neutral = {73,75,16,98,97,99,91}
local upgraded = {78,77,7,79,66,92,65}
local alternate: {[number]: number} = {[7]=2, [47]=3, [16]=4, [13]=5}
local natives = {118,112,115,114,113,120,130}
local upgrades = {119,127,123,129,125,121,131}
local function convert(e: api.Settlement, r: api.SettlementResult)
    if not e.policy.neutral then return end
    local advanced = e.policy.dwellings and e.roll == 3
    local i = alternate[e.site] or table.find(elemental,e.site)
    if i then
        r.site, r.unit = if advanced then upgraded[i] else neutral[i], if advanced then elite[i] else base[i]
    else
        local j = table.find(neutral,e.site) or table.find(upgraded,e.site)
        if j then
            r.site, r.unit = elemental[j], if advanced then upgrades[j] else natives[j]
        end
    end
end

local function fort(e: api.HillFort, r: api.HillFortResult)
    if not e.policy.neutral then return end
    local t = table.find(natives,e.creature)
    if t then r.upgrade = upgrades[t] end
end

return {onFactionSetup=setup, onTownRoster=roster, onCreature=creature, onChampion=champion,
    onLegacyBonus=bonus, onHeroStart=prepare, onRecruits=recruits, onSettlement=convert, onHillFort=fort}
