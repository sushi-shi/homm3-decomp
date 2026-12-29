--!strict
--@setting 0
--@number 3
--@script 3
--@option always 75=setting
-- The options of ERA Scripts change these texts, so they come later.
-- WoG 75. Zero uses the ordinary descriptions for changed skills.
-- One selects the compact descriptions, including the unmodified skills.
local api = require("./api")
local data = require("./wog_text")
local say = require("./text_wog_3").say
local profile: {[string]:number?} = api.profile
local estateRate=math.clamp(profile["wog_estates_ii"] or 100,0,100000)
local estates = {Y25=estateRate, Y26=estateRate//2, Y27=estateRate//4}

local function label(number: number): string
    return say(175000+number,estates)
end

-- Each full entry has an optional title followed by the Basic, Advanced
-- and Expert rows for one option, its companion and the combined version.
type Skill = { name: number, full: number, short: number, more: {number} }
local skills: {[number]:Skill} = {}
local compact = {109,115,118,121,131,134,140,143,146,155,161,164,173,176,
                 185,188,191,194,197,203,209,215,224,227,233,236,245,254}
for i,base in compact do
    skills[i-1]={name=-1, full=-1, short=base, more={}}
end

local function modify(skill: number, title: number, first: number?, full: number, short: number,
                      second: number?, alternate: number?, extra: number?, both: number?)
    local spec=skills[skill]
    if first==nil and second==nil then return end
    spec.name=title
    spec.full=if first~=nil and second~=nil then both or full
              elseif second~=nil then alternate or full else full
    if first~=nil then
        if short<0 then spec.short=-short else table.insert(spec.more,short) end
    end
    if second~=nil and extra then
        if extra<0 then spec.short=-extra else table.insert(spec.more,extra) end
    end
end

-- ERA Scripts' options 777 and 789 switch the second rules off before the
-- texts are made (library, lines 108 and 134).
local resistanceII = if profile.es_enhanced_resistance~=nil then nil else profile.wog_resistance_ii
local sorceryII = if profile.es_critical_sorcery~=nil then nil else profile.wog_sorcery_ii

modify(11,0,profile.wog_eagle_eye_i,1,167,profile.wog_eagle_eye_ii,4,170,7)
modify(3,10,profile.wog_scouting_i,11,124,profile.wog_scouting_ii,14,127,17)
modify(26,20,profile.wog_resistance_i,21,251,resistanceII,24,-248,27)
modify(21,30,profile.wog_learning_i,31,218,profile.wog_learning_ii,34,221,37)
modify(19,40,profile.wog_tactics,41,-206)
modify(20,44,profile.wog_artillery,45,212)
modify(13,48,profile.wog_estates_i,49,179,profile.wog_estates_ii,96,182,99)
modify(27,52,profile.wog_first_aid,53,257,profile.wog_field_hospital,102,260,105)
modify(9,56,profile.wog_luck,57,158)
modify(8,60,profile.wog_mysticism,84,149,profile.wog_mysticism_ii,61,152,87)
modify(5,64,profile.wog_navigation,65,137)
modify(0,68,profile.wog_pathfinding,69,112)
modify(18,72,profile.wog_scholar,73,200)
modify(25,76,profile.wog_sorcery,90,242,sorceryII,77,-239,93)
modify(23,80,profile.wog_armorer,81,-230)

local function skill(e: api.Description, r: api.DescriptionResult, short: boolean)
    local spec=skills[e.id]
    if not spec or e.rank<0 or e.rank>3 then return end
    if e.rank==0 then
        -- Warfare names its three skills last.
        local named=profile.wog_warfare~=nil and (e.id==10 or e.id==20 or e.id==27)
        if not short and spec.name>=0 and not named then r.text=label(spec.name) end
        return
    end
    local offset=e.rank-1
    if short then
        r.text=label(spec.short+offset)
        for _,id in spec.more do r.text ..= label(id+offset) end
    elseif spec.full>=0 then
        r.text=label(spec.full+offset)
    end
    if e.id==3 and profile.wog_espionage~=nil then
        r.text ..= label(if short then 130 else 108)
    end
end

local group = (if profile.wog_artifact_boost~=nil then 1 else 0)
            + (if profile.wog_enhanced_artifacts~=nil then 2 else 0)

local function description(e: api.Description,r: api.DescriptionResult,setting: number)
    if e.kind=="skill" and profile.advanced_classes==nil then
        skill(e,r,setting==1)
    elseif group>0 and e.kind=="artifactName" then
        local row=data.names[group][e.id]
        -- Script 3, lines 854-910. Seers have already filled in their requests.
        if row then
            r.text=label(row)
            r.afterQuests=true
        end
    elseif group>0 and e.kind=="artifact" then
        local row=data.artifacts[group][e.id]
        if row then r.text=label(row) end
        r.text ..= data.added(e.id,e.difficulty)
    end
end

return {onDescription=description}
