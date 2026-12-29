--!strict
-- WoG 50, Enhanced Monsters. Combat rolls are supplied by the battle.
local api = require("./api")
local stats = require("./monster_stats")

local function setup(_: api.FactionSetup, r: api.FactionSetupResult)
    r.options.enhanced = true
end

local wards = {
    [130]=29,[131]=29,[40]=30,[41]=30,[152]=30,[93]=30,
    [54]=31,[55]=31,[153]=31,[12]=32,[13]=32,[150]=32,
    [96]=33,[97]=33,[156]=33,[17]=55,[11]=27,[21]=28,[24]=36,[25]=36,
}
local function perk(e: api.MonsterPerk, r: api.MonsterPerkResult)
    local u = e.unit
    if wards[u] then
        r.spell = wards[u]
        r.rank = if u == 17 then 3 elseif r.spell >= 30 and r.spell <= 33 then 2 else 1
    end
    if u == 96 or u == 97 or u == 135 or u == 143 or u == 168 then r.counters += 1
    elseif u == 156 then r.counters += 2 end
    if u == 54 or u == 55 or u == 153 then r.reach = 30 end
    if u == 159 then r.decay = true end
    if u == 140 then r.furious = 30 end
    if e.trained then
        if u == 97 or u == 156 then r.penetration = 40 end
        if u == 142 then r.slowImmune = true end
    end
end

local function loss(e: api.TroopLoss, r: api.TroopLossResult)
    if e.unit == 159 and e.count > 100 then
        local hundreds = e.count//100
        r.lost = hundreds * math.min(10,hundreds)
    end
end

local function physical(e: api.Damage, r: api.DamageResult)
    if e.defender == 69 and e.attacker ~= 69 then r.damage //= 2 end
end

local function magic(e: api.MagicExposure, r: api.MagicExposureResult)
    local s = e.spell
    local fire = s == 11 or s == 13 or s == 21 or s == 22 or s == 26 or s == 29
    if (e.unit == 141 and fire) or (e.unit == 159 and
        (fire or s == 16 or s == 20 or s == 17 or s == 19 or s == 57 or s == 18 or s == 23)) then
        r.percent = 200
    end
end

local function protection(unit: number, antiMagic: number): number
    if unit == 83 or unit == 121 or unit == 151 or unit == 155 then return 5 end
    if unit == 27 then return math.max(antiMagic,4) end
    if unit == 26 or unit == 82 or unit == 132 then return math.max(antiMagic,3) end
    return antiMagic
end

-- Columns are spell, required spell level, percent chance. A Wyvern
-- inflicts damage directly, without casting the old dummy spell.
local melee = {
    [58]={73,2,20}, [60]={74,4,10}, [61]={74,4,20}, [80]={54,2,20},
    [26]={71,6,20}, [27]={70,3,20}, [82]={21,3,20}, [83]={80,6,20},
    [132]={16,3,20}, [133]={15,3,20}, [40]={17,2,20}, [108]={-1,6,20}, [68]={50,4,20},
}
local ranged = {
    [74]={45,2,10}, [75]={45,2,20}, [100]={73,2,10}, [101]={73,2,20},
    [170]={78,6,100}, [171]={21,6,100},
}
local function hit(e: api.MonsterHit, r: api.MonsterHitResult)
    local u,t = e.unit,e.target
    if t == 141 and e.active and not e.sourceFireImmune and protection(u,e.sourceProtection) < 1 then
        r.curse = true
    end
    local rule = if e.ranged then ranged[u] else melee[u]
    if not rule or e.roll >= rule[3] or protection(t,e.antiMagic) >= rule[2] then return end
    local spell = rule[1]
    if spell == 73 or spell == 74 or spell == 54 or spell == 71 or u == 108 then
        if not e.living then return end
    elseif u == 82 and e.fireImmune or u == 68 and e.mindImmune then return
    elseif u == 40 and (t == 113 or t == 125) then return
    elseif u == 132 and (t == 115 or t == 123) then return
    elseif u == 133 and (t >= 112 and t <= 115 or t >= 123 and t <= 129) then return end

    r.spell = spell
    r.turns = 3
    r.suppress = e.active and not e.ranged and u ~= 58 and u ~= 108
    local points = 0
    if spell == 21 then
        r.area = true
        points = 10 * (if u == 171 then math.max(1,e.count//2) else e.count)
    elseif u == 132 then points = e.count*40
    elseif u == 133 then points = e.count*60
    elseif u == 40 or u == 108 then points = e.count*10
    elseif u == 83 then points = e.count*15 end
    r.damage = math.min(points,2147483647)
end

local elementals = {
    [112]={53,28}, [114]={43,29}, [115]={41,36}, [113]={46,27},
    [127]={53,28}, [129]={43,29}, [123]={41,36}, [125]={46,27},
}
local function recover(e: api.MonsterRecovery, r: api.MonsterRecoveryResult)
    local u = e.unit
    if u == 110 then r.healing = 20
    elseif u == 111 then r.healing = 30
    elseif u == 144 and e.count < e.original then
        r.revive = true
        r.wound = 1+e.roll%31
    elseif elementals[u] and e.roll < 30 then
        r.spell = elementals[u][if e.roll < 15 then 1 else 2]
        r.rank = if u >= 123 then 2 else 1
        r.turns = if u < 123 or (u == 127 and e.roll >= 15) then 3 else 5
    end
end

return {onFactionSetup=setup, onCreature=stats.change, onDescription=stats.description,
    onMonsterPerk=perk, onTroopLoss=loss, onDamage=physical, onMagicExposure=magic,
    onMonsterHit=hit, onMonsterRecovery=recover}
