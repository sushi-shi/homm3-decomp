--!strict
--@library
local api=require("./api")
local data=require("./ac_heroes")
local talents=require("./ac_talents")

-- 28956 to 29560. The names and descriptions come from the mod's HeroSpec.txt.
local function champion(e:api.Champion,r:api.ChampionResult)
    r.picture=data.pictures[e.hero] or e.hero
    local pair=data.traits[e.hero]
    if pair then r.kind,r.target=pair[1],pair[2] end
end

-- 28956 to 29521. The numbers of creatures are drawn here in the order of the script.
local function preset(e:api.HeroPreset,r:api.HeroPresetResult)
    -- Only initialized heroes draw starting armies.
    if e.absent then return end
    local row=data.presets[e.hero]
    if not row then return end
    if row.skills then for i,step in row.skills do r.skill[i-1],r.level[i-1]=step[1],step[2] end end
    if row.spells then for i,step in row.spells do r.spell[i-1],r.known[i-1]=step[1],step[2]==1 end end
    if row.grandmaster then r.grandmaster=row.grandmaster end
    if row.commanderAbility then r.commanderAbilities=bit32.lshift(1,row.commanderAbility) end
    if row.primary then for i,n in row.primary do r.primary[i-1]=n end end
    if row.gear then
        for _,item in row.gear do
            if item==0 then r.book=true else r.machines[item-4]=true end
        end
    end
    if row.army then
        for _,unit in row.army do
            local low,high=unit[3],unit[4]
            r.unit[unit[1]],r.count[unit[1]]=unit[2],if low<high then low+api.draw(0,high-low) else low
        end
    end
end

-- 9977 ACM_Hero_GetSpecMonster. A Ballista keeps the game's own bonus.
local function creature(e:api.CreatureSpecialty,r:api.CreatureSpecialtyResult)
    if e.machine then return end
    local level=math.max(1,e.level)
    r.replace=true
    if e.creature==130 then
        r.health=2*level-52
        return
    end
    local attack,defense,damage,percent=talents.stats(level,e.tier,e.attack,e.defense)
    r.speed=1
    r.attack,r.defense,r.damage=math.min(attack,1000),math.min(defense,1000),math.min(damage,1000)
    r.health=math.min(math.floor(talents.single(talents.single(e.health/100)*percent)),10000000)
end

return {champion=champion,preset=preset,creature=creature}
