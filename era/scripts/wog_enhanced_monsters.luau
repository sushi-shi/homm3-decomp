--!strict
--@script 28
--@option 50
-- WoG 50, Enhanced Monsters.
local api = require("./api")
local stats = require("./monster_stats")
local say = require("./text_wog_28").say

local function setup(_: api.FactionSetup, r: api.FactionSetupResult)
    r.options.enhanced = true
end

-- FU7060 renews these 100-round spells at setup, round start and the first action.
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
    -- More retaliations, given before the first action of each round.
    if u == 96 or u == 97 or u == 135 or u == 143 or u == 168 then r.counters = 1
    elseif u == 156 then r.counters = 2 end
    if u == 54 or u == 55 or u == 153 then r.reach = 30 end
    if u == 159 then r.decay = true end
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

local function magic(e: api.MagicExposure, r: api.MagicExposureResult)
    local s = e.spell
    local fire = s == 11 or s == 13 or s == 21 or s == 22 or s == 26 or s == 29
    if (e.unit == 141 and fire) or (e.unit == 159 and
        (fire or s == 16 or s == 20 or s == 17 or s == 19 or s == 57 or s == 18 or s == 23)) then
        r.percent = 200
    end
end

type Power = {spell: number, chance: number, level: number, against: string?, hold: boolean?, times: number?,
    by: ("current" | "attacker" | "touch")?}

-- FU7061: "level" must be higher than the protection of the victim.
local function immune(e: api.Instinct, p: Power): boolean
    local against, kind = p.against, e.kind
    if against == "dead" and not e.living or against == "mind" and e.mindproof or against == "fire" and e.fireproof
        or against == "lightning" and (kind == 113 or kind == 125)
        or against == "ice" and (kind == 115 or kind == 123)
        or against == "arrow" and (e.fireproof or kind >= 112 and kind <= 115 or kind >= 123 and kind <= 129) then
        return true
    end
    local guard, u = 0, e.other
    if u == 26 or u == 82 or u == 132 or e.ward == 1 or e.ward == 2 then guard = 3 end
    if u == 27 or e.ward == 3 then guard = 4 end
    if u == 83 or u == 121 or u == 151 or u == 155 or e.ward == 4 then guard = 5 end
    return p.level <= guard
end

-- "hold": the victim cannot retaliate, and waits if its turn comes next.
local melee: {[number]: Power} = {
    [58]={spell=73,chance=20,level=2,against="dead"},
    [60]={spell=74,chance=10,level=4,against="dead",hold=true},
    [61]={spell=74,chance=20,level=4,against="dead",hold=true},
    [80]={spell=54,chance=20,level=2,against="dead",hold=true},
    [26]={spell=71,chance=20,level=6,against="dead"},
    [27]={spell=70,chance=20,level=3,hold=true},
    [82]={spell=21,chance=20,level=3,against="fire",hold=true,times=1},
    [132]={spell=16,chance=20,level=3,against="ice",hold=true,times=4,by="attacker"},
    [133]={spell=15,chance=20,level=3,against="arrow",hold=true,times=6,by="attacker"},
    [40]={spell=17,chance=20,level=2,against="lightning",hold=true,times=1},
    [83]={spell=80,chance=20,level=6,hold=true},
    [108]={spell=1,chance=20,level=6,against="dead",hold=true},
    [68]={spell=50,chance=20,level=4,against="mind",by="touch"},
}
local ranged: {[number]: Power} = {
    [74]={spell=45,chance=10,level=2,by="attacker"},
    [75]={spell=45,chance=20,level=2,by="attacker"},
    [100]={spell=73,chance=10,level=2,against="dead"},
    [101]={spell=73,chance=20,level=2,against="dead"},
    [170]={spell=78,chance=100,level=6},
    [171]={spell=21,chance=100,level=6,times=1},
}

local function power(value: number): number
    return math.clamp(value,1,2147483647)
end

local function cast(p: Power, r: api.InstinctResult, points: number)
    r.spell, r.rank, r.power = p.spell, 1, power(points)
    r.by = p.by or "current"
end

local curse: Power = {spell=42,chance=100,level=1,against="fire",by="touch"}
-- Haste, Bloodlust, Bless or Stoneskin with a roll below 15, a shield with the
-- next 15.
local elementals = {
    [112]={53,28}, [114]={43,29}, [115]={41,36}, [113]={46,27},
    [127]={53,28}, [129]={43,29}, [123]={41,36}, [125]={46,27},
}

-- Before the attack the victims of a power lose their retaliations; the Boar
-- may frenzy.
local function aim(e: api.Instinct, r: api.InstinctResult)
    local p = melee[e.unit]
    if p and e.unit ~= 58 and e.unit ~= 108 and e.roll < p.chance and not immune(e,p) then r.hold = true end
    if e.unit == 140 and e.roll < 30 then r.spell, r.rank, r.power = 56, 1, 1 end
end

-- At each harm that a shot does, before it counts.
local function shot(e: api.Instinct, r: api.InstinctResult)
    local p = ranged[e.unit]
    if not p then return end
    if e.roll >= p.chance or immune(e,p) then return end
    cast(p,r,if e.unit == 171 then e.count//2 elseif e.unit == 170 then 1 else 3)
end

-- The harm itself. "unit" is who strikes, as the script finds it.
local function harm(e: api.Instinct, r: api.InstinctResult)
    if e.other == 69 and e.unit ~= 69 and e.count > 0 then
        r.halve = true
        r.note = say(150000,{["Y-2"]=e.count//2})
    end
end

local function blow(e: api.Instinct, r: api.InstinctResult)
    local p, u = melee[e.unit], e.unit
    if not p or e.roll >= p.chance or immune(e,p) then return end
    cast(p,r,if p.times then e.count*p.times else 3)
    r.hold = p.hold == true
    if u == 83 then
        r.damage = power(e.count*15)
        r.note = say(150002,{V7005=r.damage})
    elseif u == 108 then
        r.damage, r.effect = power(e.count*10), 8
        r.note = say(150003,{V7005=r.damage})
    elseif u == 68 then
        r.effect, r.note = 30, say(150004)
    end
end

-- The target strikes back with a roll of its own.
local function answer(e: api.Instinct, r: api.InstinctResult)
    local p, u = melee[e.unit], e.unit
    if not p or e.roll >= p.chance or immune(e,p) then return end
    cast(p,r,if p.times then e.count*p.times-1 else 3)
    if u == 83 then
        r.damage = power(e.count*15)
        r.note = say(150005,{["Y-3"]=r.damage})
    elseif u == 108 then
        r.damage, r.effect = power(e.count*10), 8
        r.note = say(150006,{["Y-3"]=r.damage})
        r.hold = true
    elseif u == 68 then
        -- CastSpell already plays Sorrow over the affected stack.
        r.by, r.note = "attacker", say(150007)
    end
end

-- Whoever attacks or shoots a Mummy. The text and the picture come in any case.
local function avenge(e: api.Instinct, r: api.InstinctResult)
    if not immune(e,curse) then cast(curse,r,3) end
    r.effect, r.always, r.note = 40, true, say(150008)
end

-- After an action the next stack is already up. The abilities work for that one.
local function rest(e: api.Instinct, r: api.InstinctResult)
    local u, pair = e.unit, elementals[e.unit]
    if (u == 110 or u == 111) and e.luck < 5 and e.wounds > 0 then
        r.heal = if u == 110 then 20 else 30
        r.spell, r.rank, r.power = 1, 0, 1
        r.effect, r.note = 79, say(150009,{Y5=math.min(e.wounds,r.heal)})
    elseif pair and e.begun and e.roll < 30 then
        local better = u >= 123
        r.spell = pair[if e.roll < 15 then 1 else 2]
        r.rank = if better then 2 else 1
        r.power = if not better or (u == 127 and e.roll >= 15) then 3 else 5
    elseif u == 144 and e.count < e.initial then
        r.revive, r.wound = true, api.draw(1,30)
    end
end

local steps = {aim=aim, shot=shot, harm=harm, blow=blow, answer=answer, curse=avenge, rest=rest}
local function instinct(e: api.Instinct, r: api.InstinctResult)
    steps[e.step](e,r)
end

return {onFactionSetup=setup, onCreature=stats.change, onDescription=stats.description,
    onMonsterPerk=perk, onTroopLoss=loss, onMagicExposure=magic, onInstinct=instinct}
