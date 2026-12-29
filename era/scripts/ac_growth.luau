--!strict
--@library
-- The six advanced classes are sets of warrior (1), mage (2) and adventurer (4).
local api = require("./api")
local items = require("./ac_artifact_texts")
local data = require("./ac_data")
local skills = require("./ac_skills")
local tags = require("./text").tags
local say = require("./text_ac_advanced_classes_skills").say
local has = bit32.btest

local names = {[0]=""}
for id, name in {"Warrior","Mage","Battlemage","Adventurer","Hunter","Druid"} do
    names[id] = say("AC_Misc."..name)
end
local professions = {"Knight","Cleric","Ranger","Druid","Alchemist","Wizard","Demoniac","Heretic","Death Knight",
    "Necromancer","Warlock","Overlord","Barbarian","Battle Mage","Beastmaster","Witch","Planeswalker","Elementalist"}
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

local function template(e: api.HeroTemplate,r: api.HeroTemplateResult)
    -- heroesStartingParameters.era 0x1000103E sets both flags for all 156 heroes,
    -- including those with no entries in heroesStartingParameters.json.
    r.expansion,r.special=true,false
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
    -- A hero who loses the book still knows the spell of the game's own table.
    if rule.spell then r.spell=rule.spell end
end

local function describe(e: api.Description,r: api.DescriptionResult,flags: number)
    if e.kind=="artifact" or e.kind=="artifactName" then
        items.describe(e,r,flags)
    elseif (e.kind=="skill" or e.kind=="mastery") and e.id<28 then
        r.text=if e.rank==0 then skills.name(e.id) else skills.about(e.id,e.rank)
    elseif e.kind=="building" and e.id==4 and e.subject==21 then
        -- 661 the Necromancy Amplifier gives half as much.
        local first,last,percent=r.text:find("(%d?%d)%%")
        if first and last and percent=="10" then r.text=r.text:sub(1,first-1).."5"..r.text:sub(last) end
    end
end

local function review(sheet: api.HeroSheet | api.HeroCommand, hero: number, name: string,
                      r: api.ClassInfo, flags: number, command: api.HeroCommandResult?, pick: number)
    local e = sheet.career
    local ten=sheet.limit>=10
    local limits=if ten then {20,30,45,72} else {10,20,35,58}
    local master,grand=limits[3],limits[4]
    for i=1,4 do r.thresholds[i-1]=limits[i] end
    local king=if e.commander==16 then e.kills//25 else 0
    local easy=0
    if has(flags,2) then
        for _,level in {20,22,25,27,30} do if sheet.level>=level then easy+=1 end end
    end
    local badge=if e.equipped[49]>0 then 1 else 0
    local function complete(pieces: {number}): boolean
        return e.equipped[pieces[1]]>0 and e.equipped[pieces[2]]>0 and e.equipped[pieces[3]]>0
    end
    local affinity=affinities[hero] or {0,0,0}
    local score,extra={0,0,0},{0,0,0}
    for i,mask in {1,2,4} do
        for skill=0,27 do
            local rank=sheet.ranks[skill]
            if rank>0 then
                local weights=data.weights[skill]
                score[i]+=weights[i]
                if rank>=4 and weights[4]==mask then extra[i]+=2 end
            end
        end
        score[i]+=extra[i]+affinity[i]+king+easy+badge
        if complete(classSet[i]) then score[i]+=5 end
        -- Dead in the original (never true, line 1819): a point for a reward of the Arena.
        r.points[i-1]=math.min(10000,score[i])
    end

    local chosen=e.chosen
    if not e.wait then
        -- Upstream takes the last eligible item in automatic mode.
        local automatic=0
        for _,id in {1,2,4,3,5,6} do
            local compatible=id~=chosen and bit32.band(id,chosen)==chosen
            local text=""
            for i,mask in {1,2,4} do
                if has(id,mask) then
                    if score[i]<master then compatible=false end
                    text..=(if text=="" then "" else ", ")..score[i].."/"..master
                end
            end
            if compatible then
                automatic=id
                if command and has(flags,16) and e.human then
                    local option=command.choices[command.count]
                    option.path=id
                    option.label=say("acm.class_name_"..id).." ("..text..")"
                    command.count+=1
                end
            end
        end
        if automatic~=0 then
            if not has(flags,16) or not e.human then
                chosen=automatic
            elseif command then
                for _,delay in {2,5,1000,1} do
                    local option=command.choices[command.count]
                    option.delay=delay
                    option.label=if delay==1 then say("era.buttons.cancel")
                        elseif delay==1000 then say("acm.class_selection_dlg.never_ask",{class_name=say("acm.class_name_"..chosen)})
                        else say("acm.class_selection_dlg.delay_selection_for",{levels=delay})
                    command.count+=1
                end
                command.cancel=command.count-1
                if pick==0 then
                    command.action="choose"
                    command.prompt=say("acm.class_selection_dlg.title",{hero_name=name})
                elseif pick<=command.count then
                    local option=command.choices[pick-1]
                    if option.path>0 then chosen=option.path else command.delay=option.delay end
                else
                    command.action="pass"
                end
            end
        end
    end
    r.chosen=chosen
    local active=0
    for i,mask in {1,2,4} do
        if has(chosen,mask) and score[i]>=master then active+=mask end
    end
    r.path=active
    r.level=if active~=0 then 4 else 0
    if (active==1 and score[1]>=grand) or (active==2 and score[2]>=grand)
        or (active==4 and score[3]>=grand) then r.level=5 end
    -- Announce new paths and higher standing. A demotion only updates the record.
    r.promoted=r.level>e.standing or bit32.band(active,e.path)~=active
    if explorers[hero] then r.title=say("AC_Misc.Adventurer_"..e.profession//2) end

    -- A level offers promotions by the class held before it.
    for skill=0,27 do
        local mask=data.weights[skill][4]
        local rank=sheet.ranks[skill]
        r.permitted[skill]=rank>=3 and rank<5 and
            (has(flags,32) or ((mask==0 or has(e.path,mask)) and rank<e.standing))
    end

    local main=if explorers[hero] then 3 else 1+e.profession%2
    r.heading=say("AC_Misc.Main_Class_"..({"warrior","mage","adventurer"})[main],
        {Z1=name, Z3=names[2^(main-1)], ["Z-7"]=say("AC_Misc.Class_"..professions[e.profession+1])})

    -- The foot of the class table.
    local shares={affinity[1]+king,affinity[2]+king,affinity[3]+king,extra[1],extra[2],extra[3],
        easy,if has(flags,2) then 5 else 0,badge+(if complete(classSet[1]) then 5 else 0)}
    for i,share in shares do r.shares[i-1]=share end
    r.oldIcons=has(flags,512)
    r.notice=say("AC_Misc.No_advance")
end

local function sheet(e: api.HeroSheet, r: api.HeroSheetResult, flags: number)
    if e.view=="career" and e.id>=0 then review(e,e.id,e.hero,r.career,flags,nil,0) end
end

local function command(e: api.HeroCommand, r: api.HeroCommandResult, flags: number)
    if e.view~="career" or e.control~="career" then return end
    if e.phase~="start" and (e.phase~="input" or not e.interactive or e.amount==0) then return end
    r.action="advance"
    local pick=if e.phase=="input" then e.amount else 0
    review(e,e.hero,e.name,r.career,flags,if e.interactive then r else nil,pick)
    if pick>0 and pick>r.count then r.action="pass" end
end

-- 12930. An adventurer draws from the table of the home town.
local function explore(e: api.HeroLevel, r: api.HeroLevelResult)
    local town=data.towns[e.hero//16]
    local count,open=0,0
    for skill=0,27 do
        if e.levels[skill]>0 then
            count+=1
            if e.levels[skill]<3 then open+=1 end
        end
    end
    -- Map restrictions apply to learning a skill. Improvements still go to the game.
    local function available(skill: number): boolean
        return e.levels[skill]==0 and not e.forbidden[skill] and skill~=r.options[0]
    end
    local function offer(slot: number)
        local total=0
        for skill=0,27 do
            if available(skill) then total+=town[skill+1] end
        end
        if total==0 then return end
        local roll=api.draw(0,total-1)
        for skill=0,27 do
            if available(skill) then
                roll-=town[skill+1]
                if roll<0 then r.options[slot]=skill; return end
            end
        end
    end
    -- The game draws the improvement on the left while there is a skill to improve.
    if count<e.limit then
        if open==0 then offer(0) end
        offer(1)
    end
    local roll=api.draw(0,99)
    for i=0,3 do
        roll-=town[29+i]
        if roll<0 then r.primary=i; return end
    end
end

local function level(e: api.HeroLevel, r: api.HeroLevelResult)
    r.action, r.primary = "prepare", e.primary
    r.options[0], r.options[1], r.options[2] = -2, -2, -1
    if explorers[e.hero] then
        if e.started then explore(e,r) end
    elseif e.level>=15 and e.profession%2==1 then
        -- 2068. Attack and defense of a mage become magic in one case of three.
        local coin,stat=api.draw(0,2),api.draw(2,3)
        if r.primary<2 and coin==1 then r.primary=stat end
        -- Convert a quarter of Knowledge gains, including one just rerolled.
        if api.draw(0,3)==3 and r.primary==3 then r.primary=2 end
    end
    -- 29555
    if e.hero==25 and e.level==50 and e.room[2]>=2 then
        r.gains[2]=2
        r.notice=tags("{~r}Uland reaches level 50{~}\n\n+2 spell power\ndoubles Cure Master effect!")
    end
end

return {sheet=sheet, command=command, template=template, describe=describe, level=level,
        adventurer=explorers, names=names}
