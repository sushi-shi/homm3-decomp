--!strict
--@library
-- Partial sets are evaluated on distinct equipped pieces. A combined artifact
-- replaces its components, so the two arrangements can give different powers.
local api = require("./api")
local spell = require("./ids").spell
local sets: {[string]:{number}} = {
    dragon={41,42,43,44,39,40}, orbs={79,80,81,82}, tomes={86,87,88,89},
    honor={49,50,51,108}, fortune={45,46,47,48},
    light={103,13,22,25,9,98}, dark={104,14,20,26,8,56},
    basilisk={10,15,19,27}, veil={57,58,59}, pegasus={97,69,99},
    titan={12,18,24,30}, devil={11,17,23,29,101}, angels={31,32,33,34,35,36},
    eagle={63,64,65}, battle={7,16,100,28,21}, glass={52,53},
    mage={163,168,165}, warrior={161,162,169}, traveler={164,166,167},
    diplomacy={66,67,68}, magi={76,77,78},
}
local titles: {[string]: string}={
    dragon="Dragon's Fire", orbs="Elemental Unity", tomes="The Wizard's Knowledge",
    honor="The Champion's Honor", fortune="The Adventurer's Fidelity",
    light="Priest of the Light", dark="Darzog's Armor", basilisk="Basilisk Venom Teeth",
    veil="Veil of Light", pegasus="Pegasus Harness", titan="Titan's Thunder",
    devil="Archdevil's Suite", angels="Angelic Alliance", eagle="Vision of the Eagle",
    battle="Battle Mage's War Dress", glass="Ancient Spyglass", mage="Mage",
    warrior="Warrior", traveler="Adventurer", diplomacy="Vestments of Authority", magi="Ring of the Magi",
}
local bonuses: {[string]: {[number]: {number}}}={
    dragon={[3]={0,0,3,3},[4]={4,1,1,1},[5]={1,4,1,1},[6]={2,2,2,2}},
    tomes={[2]={0,0,3,3},[3]={0,0,5,0}},
    light={[3]={0,0,3,3},[5]={2,2,2,2},[6]={4,4,4,4}},
    dark={[3]={0,0,3,3},[4]={2,0,0,0},[5]={2,2,2,2},[6]={4,4,4,4}},
    basilisk={[2]={0,0,0,2},[3]={2,2,2,2},[4]={3,3,3,3}},
    devil={[3]={1,1,1,1},[4]={2,2,0,0}},
    angels={[6]={2,2,2,2}},
    battle={[3]={2,2,0,0},[4]={1,1,1,1},[5]={2,2,2,2}},
    glass={[2]={1,1,1,1}},
}
local rarity: {[number]:number}={}
for group,items in {{112,114},{49,78,97,103,68,116,117,109,111,113,110,66,57,71},
                     {22,38,98,70,59,115,123},{108}} do
    for _,id in items do rarity[id]=group end
end
local change: {[number]:{number}}={
    [135]={3,3,2,2},[138]={0,0,5,0},[161]={1,1,1,1},[162]={6,-3,-3,-3},
    [163]={0,2,0,0},[164]={1,0,1,0},[165]={-1,-1,6,0},[166]={1,1,1,1},
    [167]={-1,-1,-1,-1},[169]={1,1,0,0},[170]={0,0,3,3},
}
local function artifact(e: api.Artifact, r: api.ArtifactResult)
    r.rarity=rarity[e.id] or r.rarity
    local delta=change[e.id]
    if delta then
        for i,n in delta do
        r.stats[i-1]+=n end
    end
end

local function count(worn:{read boolean},items:{number}):number
    local n=0
    for _,id in items do if worn[id] then n+=1 end end
    return n
end

local function ensemble(e:api.Ensemble,r:api.EnsembleResult)
    if e.worn[e.item] and not e.inspect then return end
    for key,items in sets do
        if not table.find(items,e.item) then continue end
        local n=count(e.worn,items)
        local bonus=bonuses[key]
        if e.inspect then
            local lines={string.format("{%s}  %d / %d",titles[key],n,#items)}
            for i,item in items do r.pieces[i-1]=item end
            if bonus then
                table.insert(lines,"\nAttack / Defense / Power / Knowledge")
                for i=1,#items do
                    local row=bonus[i]
                    if row then table.insert(lines,string.format("%d pieces   %+d / %+d / %+d / %+d",i,row[1],row[2],row[3],row[4])) end
                end
            end
            r.text=table.concat(lines,"\n")
        elseif bonus and bonus[n+1] then
            for i,v in bonus[n+1] do r.stats[i-1]=if e.equip then v else -v end
        end
        return
    end
end

local function reward(e: api.RelicReward,r:api.RelicRewardResult)
    local h=e.leader
    local luck=count(h.worn,sets.fortune)==4
    r.relic=-1
    for i,items in {sets.warrior,sets.mage,sets.traveler} do
        local path=2^(i-1)
        local n=h.victories[i-1]
        r.victories[i-1]=n+(if n<h.level and count(h.worn,items)==3 then 1 else 0)
        if r.relic>=0 or h.level<20 or not h.human then continue end
        if not luck and (h.career.path~=path or h.career.level<4) then continue end
        local roll=e.roll[i-1]
        if h.career.level==5 and bit32.btest(h.career.path,path) then roll+=1 end
        if api.profile.wog_commanders~=nil then roll+=1 end
        if h.worn[47] then roll+=1 end
        if roll<98 then continue end
        for _,id in items do
            if bit32.btest(e.claimed,2^(id-161)) then continue end
            r.relic=id
            r.text="You found a piece of the "..({"Warrior","Mage","Adventurer"})[i].." set."
            break
        end
    end
end

local function efficiency(h: api.Adventurer):number
    local n=count(h.worn,sets.honor)
    return if n>=4 then 40 elseif n==3 then 10 else 0
end

local function battle(e:api.BattleTraining,r:api.BattleTrainingResult)
    local h,b=e.leader,r.sets
    local w=h.worn
    local function crit(chance:number,damage:number)
        r.critical+=chance
        r.spellCrit+=chance
        r.criticalDamage+=damage
        r.spellCritDamage+=damage
    end
    local n=count(w,sets.warrior)
    if n==3 then
        local bonus=h.victories[0]//3
        r.critical+=bonus
        r.criticalDamage+=bonus
    end
    if count(w,sets.mage)==3 then r.spellCrit+=h.victories[1]//2 end
    if w[168] then
        r.luck+=1
        r.morale+=1
    end
    if w[162] then
        r.minDamage+=1
        r.maxDamage+=1
    end
    if w[163] then b.shield=50 end
    if w[167] then r.health+=10 end
    for _,id in {164,169,168} do if w[id] then b.slow+=1 end end
    if w[103] then b.living=2 end
    if w[104] then b.undead=1 end
    if w[13] then b.novice=true end
    if w[15] then b.reflect=1 end
    if w[100] then b.turns=1 end
    if w[139] then b.power+=50 end
    n=count(w,sets.dragon)
    if n>=4 then
        crit(5,0)
        b.flame=50
    end
    if n>=5 then
        crit(0,20)
        b.flame+=100
    end
    if n==6 then b.power+=20 end
    n=count(w,sets.orbs)
    if n>=2 then r.spellCritDamage+=10 end
    if n>=3 then
        b.power+=10
        r.strength+=3
    end
    if n==4 then
        b.power+=15
        r.strength+=7
        r.pierce+=5
    end
    n=count(w,sets.tomes)
    if n>=3 then b.doubleCast=if n==4 then 100 else 50 end
    n=count(w,sets.honor)
    if n>=2 then b.enemyLuck+=1 end
    if n>=3 then b.enemyMorale+=1 end
    if n==4 then
        b.fearless=true
        b.champion=true
    end
    n=count(w,sets.fortune)
    if n>=2 then b.enemyMorale+=1 end
    if n>=3 then
        b.enemyLuck+=1
        r.critical+=5
        r.spellCrit+=10
    end
    if n==4 then b.uncapped=true end
    n=count(w,sets.light)
    if n>=4 then crit(5,10) end
    if n>=5 then b.spell[spell.resurrection]=50 end
    if n==6 then
        b.power+=20
        b.spell[spell.destroyUndead]=50
        b.bless=true
    end
    n=count(w,sets.dark)
    if n>=4 then crit(0,10) end
    if n>=5 then b.spell[spell.animateDead]=50 end
    if n==6 then
        b.power+=20
        b.spell[spell.deathRipple]=50
        b.curse=true
    end
    n=count(w,sets.angels)
    if n>=4 then crit(5,5) end
    if n>=5 then
        r.speed+=1
        r.morale+=1
        r.health+=5
    end
    if n==6 then
        b.power+=10
        r.health+=15
        r.speed+=1
    end
    n=count(w,sets.veil)
    if n>=1 then
        b.diminish=5
        b.ward=5
    end
    if n>=2 then b.ward=10 end
    if n==3 then
        b.diminish,b.ward=15,20
        b.mirror=true
        b.element=1+e.roll[4]%4
    end
    n=count(w,sets.pegasus)
    if n==3 then
        b.speed=2
        b.dodge=15
    end
    n=count(w,sets.devil)
    if n>=3 then b.flat=50 end
    if n>=4 then
        b.fire=20
        b.flat+=100
    end
    if n==5 then b.extras=25 end
    n=count(w,sets.basilisk)
    if n>=3 then r.strength+=5 end
    if n==4 then b.poison=true end
    n=count(w,sets.battle)
    if n>=4 then
        b.earth=20
        b.spell[spell.bloodlust]=50
    end
    if n==5 then b.vitality=5 end
    r.critical=math.min(r.critical,100)
    r.spellCrit=math.min(r.spellCrit,100)
    r.spellCritDamage=math.min(r.spellCritDamage,1000)
end

return {artifact=artifact,ensemble=ensemble,efficiency=efficiency,reward=reward,battle=battle,
    count=count,sets=sets}
