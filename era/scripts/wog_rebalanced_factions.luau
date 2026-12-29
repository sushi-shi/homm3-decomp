--!strict
--@setting 7
--@script 41
--@option 37&1 198&2 199&4
-- WoG 37, 198, 199. Add 1 to balance creatures, 2 for hero specialties
-- and starting skills, 4 for starting armies and future recruits.
local api = require("./api")
local hero = require("./rebalanced_heroes")
local m = require("./ids").creature
local say = require("./text_wog_41").say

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

-- Add the same total at daybreak and when the scenario table is rebuilt.
local function mature(e: api.Turn, r: api.TurnResult, setting: number)
    if (e.phase ~= "day" and e.phase ~= "restore") or e.subject ~= "summary" then return end
    if e.day < 15 or not bit32.btest(setting, 1) or e.policy.enhanced then return end
    local stages = if e.day >= 22 then 2 else 1
    r.creature.unit = m.wyvernMonarch
    r.creature.hp, r.creature.gold = 20 * stages, 25 * stages
end

local function fort(e: api.HillFort, r: api.HillFortResult, setting: number)
    if e.mapSetup or not bit32.btest(setting, 1) or e.policy.neutral then return end
    if e.creature == m.masterGremlin then r.upgrade = m.halfling
    elseif e.creature == m.halfling then r.upgrade = m.masterGremlin
    elseif not e.policy.rampart and e.creature >= 133 and e.creature <= 135 then
        -- Option 820 runs after line 230. It replaces the cycle but not
        -- the temporary reduction to level zero at the Hill Fort (240).
        r.free = true
        if api.profile.es_additional_upgrades == nil then
            r.upgrade = if e.creature == 135 then 133 else e.creature + 1
        end
    end
end

-- Lines 182 and 206. The texts of script 28 are set before.
local function describe(e: api.Description, r: api.DescriptionResult, setting: number)
    if e.kind == "creature" and bit32.btest(setting, 1) and
        (e.id == 101 or e.id == 45 and api.profile.wog_enhanced_monsters == nil) then
        r.text ..= say("wog.37.monDesc")
    end
end

local function setup(_: api.FactionSetup, r: api.FactionSetupResult, setting: number)
    if bit32.btest(setting, 2) and api.profile.advanced_classes == nil then r.options.heroes = true end
end

-- ERA Scripts' library, line 57: on a random map the balanced starting armies
-- of option 764 switch option 199 off.
local function armies(setting: number, random: boolean): number
    return if random and api.profile.es_balanced_army ~= nil then bit32.band(setting, 3) else setting
end

local function recruits(e: api.Recruits, r: api.RecruitsResult, setting: number)
    hero.recruits(e, r, armies(setting, e.random))
end

-- Line 701 runs while the scripts load. A map's own skills, spells and troops for a hero win.
local function prepare(e: api.HeroStart, r: api.HeroStartResult, setting: number)
    if not e.loading then return end
    setting = armies(setting, e.random)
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

return {onFactionSetup=setup, onDescription=describe, onCreature=creature, onHillFort=fort, onTurn=api.at(4000, mature), onHeroStart=prepare,
    onLegacyBonus=hero.bonus, onChampion=hero.champion, onRecruits=recruits, onHeroNote=hero.hint}
