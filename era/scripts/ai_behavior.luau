--!strict
--@setting 100
--@option always
-- Percentage of Human AI's usual recovery after computer-only battles.
local api = require("./api")
local settings = require("./ai_settings")
local conf = settings.values
local id = require("./ids")
local s, m = id.skill,id.creature
local bad = {s.scouting,s.eagleEye,s.estates,s.scholar,s.navigation,s.ballistics,s.artillery,s.firstAid,
    s.learning,s.fireMagic,s.waterMagic,s.sorcery,s.luck,s.tactics,s.resistance,s.archery,s.leadership,
    s.diplomacy,s.necromancy,s.mysticism}
local good = {s.offence,s.earthMagic,s.armorer,s.archery,s.wisdom,s.airMagic,s.waterMagic,s.pathfinding,
    s.logistics,s.leadership,s.diplomacy,s.tactics,s.resistance,s.intelligence}
local machines={s.ballistics,s.artillery,s.firstAid}

local function adapt(event:api.HeroLevel,result:api.HeroLevelResult)
    local e,r=event.rival,result.study
    if event.phase~="learned" or not e.active or api.profile.human_ai==nil
        or not conf.replaceSkills or e.rank<1 then return end
    -- OnAfterHeroGainLevel sees the new skill. Compare natural mastery
    -- only, excluding any ranks lent by equipped artifacts.
    result.action="retrain"
    if not e.bare then return end
    local town,skills=event.profession//2,{}
    for i=0,27 do skills[i]=e.skills[i] end
    local tactics=town==4 or town==6 or town==7
    local remagic=api.profile.es_remagic~=nil
    local function preserve(skill:number):boolean
        if e.ability==0 and e.subject==skill and skill~=s.navigation and skill~=s.eagleEye and
            skill~=s.estates and skill~=s.artillery and skill~=s.firstAid then return true end
        if skill==s.leadership then return town~=4 end
        if skill==s.diplomacy then return e.rank==1 and (skills[s.leadership]>0 or town==3) end
        if skill==s.tactics then return tactics end
        if skill==s.resistance then return town==1 end
        if skill==s.archery then return town==2 or town==6 end
        if skill==s.waterMagic then return remagic end
        if skill==s.necromancy then return town==4 end
        return false
    end
    local function learn(skill:number):boolean
        if skills[skill]>0 then return false end
        if skill==s.archery then return town==2 or town==6 end
        if skill==s.resistance then return town==1 end
        if skill==s.tactics then return tactics end
        if skill==s.diplomacy then return skills[s.leadership]>0 end
        -- Lines 445-461 exit when ReMagic is on. The specialty check in
        -- the else branch runs only when it is off, despite the comment.
        if skill==s.airMagic then return not remagic and e.ability==3 and bit32.btest(e.schools,1) end
        if skill==s.waterMagic then return remagic and e.ability==3 and bit32.btest(e.schools,4) end
        return true
    end
    local function write(skill:number,level:number)
        skills[skill]=level
        r.skill[r.steps],r.level[r.steps]=skill,level
        r.steps+=1
    end
    for _,skill in bad do
        local level=skills[skill]
        if level==0 or preserve(skill) then continue end
        for _,target in good do
            if learn(target) then
                write(skill,0)
                if api.profile.wog_warfare and table.find(machines,skill) then
                    for _,member in machines do if skills[member]>0 then write(member,0) end end
                end
                write(target,level)
                break
            end
        end
    end
end

local single = settings.single

-- Troops come back after a battle without humans. One in three of the first
-- tier is lost, one in four of the second and one in five of the third.
local function recover(e:api.ArmyRecovery,r:api.ArmyRecoveryResult)
    if e.phase~="recover" or api.profile.human_ai==nil or conf.recover<1 then return end
    -- Lines 126-127 use a real for the percentage. ERM rounds both the
    -- division and the product to single precision before truncating.
    local rate=single(conf.recover/100)
    for i=0,6 do
        local old,now=e.original[i],e.survivors[i]
        if old.unit<0 or (old.unit~=now.unit and now.unit>=0 and now.unit~=m.werewolf) then continue end
        local lost=old.count-now.count
        if lost<1 then continue end
        local eligible=if old.tier>=0 and old.tier<3 then lost*(old.tier+2)//(old.tier+3) else lost
        -- Line 130 caps even an INI percentage above 100 at actual losses.
        r.restore[i]=math.min(lost,math.floor(single(single(eligible)*rate)))
    end
end

-- Pit Fiends are worth a fifth more to the computer, which then keeps them
-- until they become Pit Lords.
local function appeal(e:api.Creature,r:api.CreatureResult)
    if e.id==m.pitFiend and conf.demonFarm then r.value+=r.value//5 end
end

local function sacrifice(e:api.AISacrifice,r:api.AISacrificeResult)
    if not conf.demonFarm or e.demonHP<1 then return end
    local pits,best,room=0,0,false
    for i=0,6 do
        local stack=e.army[i]
        if stack.unit==m.pitLord then pits+=stack.count end
        if stack.unit<0 or stack.unit==m.demon or stack.unit==m.hornedDemon then room=true end
    end
    if pits<1 then return end
    for i=0,6 do
        local t=e.army[i]
        if t.unit<0 or t.hp<1 or not t.alive or t.tier>=(if t.faction==3 then 2 else 5) then continue end
        if e.specialty>=0 and (t.unit==e.specialty or t.unit==e.specialtyUpgrade) then continue end
        -- Each Pit Lord can pay for 50 HP of whole creatures. In a full
        -- army the chosen stack must open a slot for its replacements.
        local count=math.min(t.count,pits*50//t.hp)
        local power=count*t.hp
        if (room or count==t.count) and power>=e.demonHP and power>best then
            best,r.slot,r.count=power,i,count
        end
    end
    r.demons=math.min(2147483647,best//e.demonHP)
end

local function bits(value:number):number
    return (string.unpack("<f",string.pack("<I4",value)) :: any) :: number
end

-- Necromancy after a battle without humans. The game's own raising is lost
-- there because it counts the army that was just wiped out.
local function raise(e:api.AINecromancy,r:api.AINecromancyResult)
    -- Line 59 calls this only when the AI battle plugin is absent.
    if conf.necromancy<1 then return end
    local factor=math.min(1,single(bits(e.factor)*single(conf.necromancy/100)))
    local count,health=0,0
    for i=0,6 do
        local foe=e.enemies[i]
        if foe.unit>=0 then
            count+=foe.count
            health+=foe.count*foe.hp
        end
    end
    local kind=if e.cloak then math.clamp(e.skill,1,3) else 0
    local raised=math.floor(single(single(count)*factor))
    if raised<1 then return end
    raised=math.min(raised,math.floor(single(single(health)*factor))//math.max(1,e.health[kind]))
    r.unit=({[0]=m.skeleton,m.walkingDead,m.wight,m.lich})[kind]
    r.count=math.clamp(raised-1,0,2147483647)
    r.improved=math.clamp(raised*2//3-1,0,2147483647)
end

local function trade(e: api.Turn, r: api.TurnResult)
    if e.phase ~= "end" or e.subject ~= "summary" or not conf.trade or not settings.active(e) then return end
    -- The prices of a trading post, whatever markets the player owns.
    local proceeds = 0
    for i = 0, 5 do
        local bulk = i == 0 or i == 2
        local excess = e.wallet.resources[i] - (if bulk then conf.ordinary else conf.rare)
        if excess > 0 then
            r.payment.change[i] = -excess
            proceeds += excess * (if bulk then 75 else 150)
        end
    end
    r.payment.change[6] = math.min(proceeds, 2147483647, 2147483647 - e.wallet.resources[6])
end

local function passage(e:api.AIPassage,r:api.AIPassageResult)
    -- A trip through the monolith costs one point of movement.
    r.visits=if e.previous-e.current==1 then e.visits+1 else 0
    r.stop=r.visits>2
end

return {onScenario=settings.load,onCreature=appeal,onHeroLevel=api.at(400,adapt),onArmyRecovery=api.at(200, recover),onAISacrifice=sacrifice,onAINecromancy=raise,onTurn=api.at(1600, trade),onAIPassage=passage}
