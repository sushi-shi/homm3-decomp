--!strict
-- WoG option 71. Pendants, orbs, the Forest Lord set and diplomacy.
local api = require("./api")
local ids = require("./ids")
local a,m = ids.artifact,ids.creature
local upgrades = {a.centaurAxe, a.shieldOfTheDwarvenLords, a.helmOfTheAlabasterUnicorn,
    a.breastplateOfPetrifiedWood, a.amuletOfTheUndertaker, a.vampiresCowl, a.deadMansBoots}
local units = {m.centaur,m.dwarf,m.unicorn,m.dendroidGuard,m.walkingDead,m.vampire,m.skeleton}
local rarity: {[number]: number} = {
    [66]=1,[67]=1,[68]=1,[95]=1,[96]=2,[103]=3,[104]=3,[107]=2,[101]=2,[102]=3,[100]=2,[105]=2,
}
local buffs = {{100,43},{101,28},{102,41},{105,46},{107,44},{79,30},{80,33},{81,31},{82,32}}

local function configure(e: api.Artifact, r: api.ArtifactResult)
    if rarity[e.id] then r.rarity = rarity[e.id] end
    if e.id == a.pendantOfLife then r.cost=5000
    elseif e.id == a.pendantOfDeath then r.cost=4000 end
end

local function power(e: api.GearPower, r: api.GearPowerResult)
    local w = e.worn
    local points = 0
    for i=66,68 do if w[i]>0 then points+=1 end end
    r.diplomacy = math.min(3,e.diplomacy+points)
    if points==3 then r.strength=3 end
    if e.unit<0 then return end
    if e.living and w[a.pendantOfLife]>0 then
        local l = e.level
        r.health += if l<5 then (l+1)*(l+2)//2 else (l-4)*25
    elseif e.undead and w[a.pendantOfDeath]>0 then
        r.attack += 5
        r.defense += 5
        r.speed += 1
    elseif not e.living and not e.undead and w[a.sphereOfPermanence]>0 then r.health += 10 end
end

local function aura(e: api.GearAuras, r: api.GearAurasResult)
    r.mastery,r.duration = 0,50
    for i,pair in buffs do
        if e.worn[pair[1]]>0 then r.friendly[i-1]=pair[2] end
    end
    if e.worn[a.orbOfVulnerability]>0 then r.hostile[0]=73 end
end

local function damage(e: api.MagicDamage, r: api.MagicDamageResult)
    if not e.caster then return end
    local bonus = 0
    if e.collar then bonus += 5 end
    if e.ring then bonus += 10 end
    if e.cape then bonus += 15 end
    if e.magi then bonus=50 end
    r.damage = math.min(2147483647,r.damage+r.damage*bonus//100)
end

local function toggle(e: api.GearToggle,r: api.GearToggleResult)
    for i,id in upgrades do if id==e.item then r.mask=2^(i-1) end end
end

local function weekly(e: api.WeeklyGear,r: api.WeeklyGearResult)
    if e.phase~=0 then return end
    local set=true
    for i,id in upgrades do
        local worn = e.worn[id]>0 or (i>4 and e.worn[a.cloakOfTheUndeadKing]>0)
        if i<=4 and not worn then set=false end
        if worn and not bit32.btest(e.disabled,2^(i-1)) then
            for j=0,6 do
                if e.troops[j].unit == units[i] then r.units[j] = units[i]+1 end
            end
        end
    end
    if set then
        for i,id in {m.warUnicorn,m.dendroidSoldier,m.battleDwarf,m.centaurCaptain} do
            r.gifts[4+i].unit,r.gifts[4+i].count=id,2^(i-1)
        end
    end
end

return {onArtifact=configure,onGearPower=power,onGearAuras=aura,onMagicDamage=damage,
        onGearToggle=toggle,onWeeklyGear=weekly}
