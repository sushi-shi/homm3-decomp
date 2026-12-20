--!strict
--@library
-- The six advanced classes are sets of warrior (1), mage (2) and adventurer (4).
local api = require("./api")
local data = require("./ac_data")
local has = bit32.btest

local names = {[0]="No class","Warrior","Mage","Battlemage","Adventurer","Hunter","Druid"}
local titles = {"Chaplain","Pathfinder","Seeker","Apostate","Doomed","Outlaw","Raider","Wanderer","Enchanter"}
local explorers: {[number]: boolean} = {}
for _, id in {3,8,15,23,27,29,43,47,48,60,69,70,78,79,84,85,91,94,106,109,122,123,124,142,143} do
    explorers[id]=true
end
local affinities: {[number]: {number}} = {
    [4]={-7,0,7},[9]={5,0,-5},[107]={1,1,0},[108]={1,1,0},
}
for _,id in {35,59,61,77,95,120,137,139} do affinities[id]={6,-4,0} end
for _,id in {69,70,78,79} do affinities[id]={2,-4,2} end
local classSet={{161,162,169},{163,168,165},{164,166,167}}
local classSkills={
    "Archery, Leadership, Luck, Ballistics, Warfare, Artillery, Offense, Armorer, Resistance",
    "Wisdom, Mysticism, Fire, Air, Water, Earth, Scholar, Intelligence, Sorcery",
    "Pathfinding, Logistics, Scouting, Diplomacy, Nobility, Eagle Eye, Estates, Learning, First Aid",
}

local function template(e: api.HeroTemplate,r: api.HeroTemplateResult)
    local rule=data.heroes[e.hero]
    if not rule then return end
    local skills,army=rule.skills,rule.army
    if skills then
        for i=0,1 do r.skills[i],r.ranks[i]=skills[2*i+1],skills[2*i+2] end
    end
    if army then
        for _,a in army do
            local slot=a[1]
            r.unit[slot],r.low[slot],r.high[slot]=a[2],a[3],a[4]
        end
    end
    if rule.book~=nil then r.book=rule.book end
    if not r.book then r.spell=-1
    elseif rule.spell then r.spell=rule.spell end
end

local function describe(e: api.Description,r: api.DescriptionResult)
    if e.kind=="skill" and data.skills[e.id] then
        r.text=data.skills[e.id][e.rank+1] or r.text
    end
end
local function study(e: api.SkillStudy,r: api.SkillStudyResult)
    r.text=data.skills[e.skill][e.rank+1]
end

local function review(e: api.CareerReview, r: api.CareerReviewResult, flags: number)
    local ten=e.limit>=10
    local master,grand=if ten then 45 else 35,if ten then 72 else 58
    r.thresholds[0],r.thresholds[1]=if ten then 20 else 10,if ten then 30 else 20
    r.thresholds[2],r.thresholds[3]=master,grand
    local bonus=if e.worn[49] then 1 else 0
    if e.commander==16 then bonus+=e.kills//25 end
    if has(flags,2) then
        for _,level in {20,22,25,27,30} do if e.level>=level then bonus+=1 end end
    end
    local affinity=affinities[e.hero]
    local row={}
    for i,mask in {1,2,4} do
        local score=bonus
        if affinity then score+=affinity[i] end
        if has(e.medals,mask) then score+=1 end
        local pieces=classSet[i]
        if e.worn[pieces[1]] and e.worn[pieces[2]] and e.worn[pieces[3]] then score+=5 end
        for skill=0,27 do
            local rank=e.skills[skill]
            if rank>0 then
                local weights=data.weights[skill]
                score+=weights[i]
                if rank>=4 and weights[4]==mask then score+=2 end
            end
        end
        r.points[i-1]=math.min(10000,score)
        table.insert(row,string.format("%s   %d / %d",names[mask],score,if score>=master then grand else master))
    end

    local chosen=e.chosen
    if not e.wait then
        -- Upstream takes the last eligible item in automatic mode.
        local automatic=0
        for _,id in {1,2,4,3,5,6} do
            local compatible=id~=chosen and bit32.band(id,chosen)==chosen
            for i,mask in {1,2,4} do
                if has(id,mask) and r.points[i-1]<master then compatible=false end
            end
            if compatible then r.candidates[id],automatic=true,id end
        end
        if automatic~=0 then
            if e.answer>=1 and r.candidates[e.answer] then chosen=e.answer
            elseif has(flags,16) and e.human then r.ask=e.answer<0
            else chosen=automatic end
        end
    end
    r.chosen=chosen
    local active=0
    for i,mask in {1,2,4} do
        if has(chosen,mask) and r.points[i-1]>=master then active+=mask end
    end
    r.path=active
    r.level=if active~=0 then 4 else 0
    if (active==1 and r.points[0]>=grand) or (active==2 and r.points[1]>=grand)
        or (active==4 and r.points[2]>=grand) then r.level=5 end
    r.name=if active==0 then names[0] else (if r.level==5 then "Grandmaster " else "Master ")..names[active]
    if explorers[e.hero] then r.title=titles[e.profession//2+1] end

    local available={}
    for skill=0,27 do
        local mask=data.weights[skill][4]
        local rank=e.skills[skill]
        r.permitted[skill]=rank>=3 and rank<5 and
            (has(flags,32) or ((mask==0 or has(active,mask)) and rank<r.level))
        if r.permitted[skill] then table.insert(available,data.skills[skill][1]) end
    end
    r.sheet="{"..r.name.."}\n\n"..table.concat(row,"\n")..string.format(
        "\n\nAdept %d   Expert %d   Master %d   Grandmaster %d\n\nEach learned skill adds class points. Master skills add two points to their own class.",
        r.thresholds[0],r.thresholds[1],master,grand)
    r.sheet..=string.format("\n\nAttacking victories %d   Heroes defeated %d",e.battles,e.defeated)
    r.details="{"..r.name.."}\n\n"
    for i,mask in {1,2,4} do
        if active==0 or has(active,mask) then r.details..="{"..names[mask].."}\n"..classSkills[i].."\n\n" end
    end
    if #available>0 then r.details..="Eligible for promotion\n"..table.concat(available,", ") end
    if active==3 or active==5 or active==6 then
        r.details..="\n\nA mixed class can master both skill groups. Grandmaster needs a single path."
    end
end

local function level(e: api.CareerLevel, r: api.CareerLevelResult)
    local town=data.towns[e.hero//16] or data.towns[e.profession//2]
    if e.phase=="primary" then
        if e.hero==25 and e.level==50 then r.power=2 end
        if explorers[e.hero] then
            local roll=e.roll[0]%100
            for i=0,3 do
                roll-=town[29+i]
                if roll<0 then r.stat=i; break end
            end
        elseif e.level>=15 and e.profession%2==1 then
            local stat=2+e.roll[1]%2
            if r.stat<2 and e.roll[0]%3==1 then r.stat=stat end
            if stat==3 and e.roll[2]%4==3 then r.stat=2 end
        end
        return
    end

    local taken: {[number]: boolean}={}
    local count=0
    for skill=0,27 do if e.career.skills[skill]>0 then count+=1 end end
    local function draw(slot:number, promote:boolean)
        local total=0
        local pool: {number}={}
        for skill=0,27 do
            if not taken[skill] and not e.banned[skill] and (if e.career.skills[skill]==0 then count<e.limit else promote) then
                total+=town[skill+1]
                table.insert(pool,skill)
            end
        end
        if total==0 then return end
        local roll=e.roll[slot+3]%total
        for _,skill in pool do
            roll-=town[skill+1]
            if roll<0 then
                r.options[slot]=skill
                break
            end
        end
    end
    for slot=0,2 do
        local skill=r.options[slot]
        if explorers[e.hero] and count<e.limit and (skill<0 or e.career.skills[skill]==0)
            and slot<2 then draw(slot,false) end
        if slot==2 and api.profile.es_third_class~=nil and r.options[2]<0 then draw(2,true) end
        taken[r.options[slot]]=true
    end
end

return {review=review, template=template, describe=describe, study=study, level=level,
        adventurer=explorers, names=names}
