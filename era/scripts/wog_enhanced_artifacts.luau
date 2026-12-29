--!strict
--@script 7
--@option 71
-- 7 wog - enhanced artifacts, option 71. Pendants, orbs, the Garb of the Forest Lord, the relics
-- of the undead and diplomacy.
local api = require("./api")
local inventory = require("./inventory")
local heroes = require("./changes").heroes
local ids = require("./ids")
local say = require("./text_wog_7").say
local a,m = ids.artifact,ids.creature
local rarity: {[number]: number} = {
    [66]=1,[67]=1,[68]=1,[95]=1,[96]=2,[103]=3,[104]=3,[107]=2,[101]=2,[102]=3,[100]=2,[105]=2,
}
local buffs = {{100,43},{101,28},{102,41},{105,46},{107,44},{79,30},{80,33},{81,31},{82,32}}
-- The Cloak of the Undead King counts as each of the first three.
local relics = {
    {a.deadMansBoots,m.skeleton},{a.vampiresCowl,m.vampire},{a.amuletOfTheUndertaker,m.walkingDead},
    {a.centaurAxe,m.centaur},{a.shieldOfTheDwarvenLords,m.dwarf},
    {a.breastplateOfPetrifiedWood,m.dendroidGuard},{a.helmOfTheAlabasterUnicorn,m.unicorn},
}
local garb = {{m.warUnicorn,1},{m.dendroidSoldier,2},{m.battleDwarf,4},{m.centaurCaptain,8}}

local function configure(e: api.Artifact, r: api.ArtifactResult)
    -- Line 122 runs after both the map and its monsters (option 769) drew their artifacts.
    if rarity[e.id] then r.rarity, r.late = rarity[e.id], true end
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

-- What the hero casts, before the target resists. The Ring of the Magi replaces its three parts.
local function blast(e: api.HeroBlast, r: api.HeroBlastResult)
    local bonus = 0
    if e.worn[a.ringOfTheMagi]>0 then bonus=50
    else
        for i=0,2 do if e.worn[a.collarOfConjuring+i]>0 then bonus += 5*i+5 end end
    end
    r.damage = math.min(2147483647,e.damage+e.damage*bonus//100)
end

-- A right click on the relic. The script knows a switch for all seven, but offers it only for the
-- boots, because Skeletons are sometimes worth more than Skeleton Warriors.
local function switch(e: api.HeroCommand, r: api.HeroCommandResult)
    if inventory.selected(e)~=a.deadMansBoots or not inventory.toggle(e,r,64) then return end
    local on,off = say("wog.102.on"),say("wog.102.off")
    r.prompt = say("wog.71.switch",{art_name=e.description,
        stat=if r.disable then on else off, rstat=if r.disable then off else on})
end

-- A notice owns steps 1..7. The following change resumes at 9..15
-- with the next pair. Step 8 confirms the complete forest gift.
local function weekly(e: api.Turn, r: api.TurnResult)
    if e.phase~="begin" or e.weekday~=1 or e.day<=1 or not heroes(e,r) then return end
    local hero=e.hero
    local worn=inventory.worn(hero.inventory)
    local first=if e.step==0 then 1 elseif e.step==8 then 8 elseif e.step>8 then e.step-7 else e.step
    for i=first,7 do
        local pair=relics[i]
        local item,unit=pair[1],pair[2]
        if not worn[item] and not (i<=3 and worn[a.cloakOfTheUndeadKing]) then continue end
        if item==a.deadMansBoots and bit32.btest(hero.inventory.switches,64) then continue end
        local count=0
        for slot=0,6 do
            local stack=e.army[slot]
            if stack.unit==unit then count+=stack.count end
        end
        if count<=0 then continue end
        if e.interactive and e.step~=i then
            local prompt=r.prompt
            prompt.kind,prompt.count="notice",1
            prompt.pictures[0].kind,prompt.pictures[0].number=8,item
            prompt.text=say("wog.71.upgrade",{monName=api.name(if count==1 then "unit" else "units",unit),
                heroName=hero.name, whose=say(if hero.female then "wog.whose1" else "wog.whose0"),
                artName=api.name("artifact",item)})
            r.step=i
        else
            for slot=0,6 do
                local stack=e.army[slot]
                if stack.unit==unit and stack.count>0 then
                    r.army[slot].replace,r.army[slot].unit=true,unit+1
                end
            end
            r.step=i+8
        end
        return
    end
    for i=4,7 do if not worn[relics[i][1]] then return end end
    if e.interactive and e.step~=8 then
        local prompt=r.prompt
        prompt.kind,prompt.count,prompt.text="notice",#garb,say("wog.71.join",{heroName=hero.name})
        for i,pair in garb do
            prompt.pictures[i-1].kind,prompt.pictures[i-1].number=21,pair[1]+65536*pair[2]
        end
        r.step=8
        return
    end
    -- The script uses the mine garrison's "Leave Guards" title.
    r.join.count,r.join.leaveGuards=#garb,true
    for i,pair in garb do
        r.join.units[i-1],r.join.amounts[i-1]=pair[1],pair[2]
    end
end

return {onArtifact=configure,onGearPower=power,onGearAuras=aura,onHeroBlast=blast,
        onHeroCommand=api.at(490,switch),onTurn=api.at(1900,weekly)}
