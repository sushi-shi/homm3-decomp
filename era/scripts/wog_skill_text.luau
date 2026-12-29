--!strict
--@setting 0
-- WoG 75. Zero uses the ordinary descriptions for changed skills.
-- One selects the compact descriptions, including the unmodified skills.
local api = require("./api")
local data = require("./wog_text")
local profile: {[string]:number?} = api.profile
local labels = data.entries
local estateRate=math.clamp(profile["wog_estates_ii"] or 100,0,100000)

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

modify(11,0,profile.wog_eagle_eye_i,1,167,profile.wog_eagle_eye_ii,4,170,7)
modify(3,10,profile.wog_scouting_i,11,124,profile.wog_scouting_ii,14,127,17)
modify(26,20,profile.wog_resistance_i,21,251,profile.wog_resistance_ii,24,-248,27)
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
modify(25,76,profile.wog_sorcery,90,242,profile.wog_sorcery_ii,77,-239,93)
modify(23,80,profile.wog_armorer,81,-230)

local function skill(e: api.Description, r: api.DescriptionResult, short: boolean)
    local spec=skills[e.id]
    if not spec or e.rank<0 or e.rank>3 then return end
    if e.rank==0 then
        if not short and spec.name>=0 then r.text=labels[spec.name] end
        return
    end
    local offset=e.rank-1
    if short then
        r.text=labels[spec.short+offset]
        for _,id in spec.more do r.text ..= labels[id+offset] end
    elseif spec.full>=0 then
        r.text=labels[spec.full+offset]
    else
        return
    end
    if e.id==3 and profile.wog_espionage~=nil then
        r.text ..= labels[if short then 130 else 108]
    elseif e.id==13 and profile.wog_estates_ii~=nil then
        r.text=string.gsub(r.text,"%%Y2[567]",tostring(estateRate//2^(3-e.rank)))
    end
end

local group = (if profile.wog_artifact_boost~=nil then 1 else 0)
            + (if profile.wog_enhanced_artifacts~=nil then 2 else 0)
local limits={1000,500,250,100}

local function description(e: api.Description,r: api.DescriptionResult,setting: number)
    if e.kind=="skill" and profile.advanced_classes==nil then
        skill(e,r,setting==1)
    elseif group>0 and e.kind=="artifactName" then
        local row=data.names[group][e.id]
        if row then r.text=labels[row] end
    elseif group>0 and e.kind=="artifact" then
        local row=data.artifacts[group][e.id]
        if row then r.text=labels[row] end
        if group~=2 then
            local extra=data.bonus[e.id]
            if extra then r.text ..= extra end
            if e.difficulty>0 and (e.id==65 or e.id==67) then
                local limit=limits[e.difficulty]*(if e.id==65 then 100 else 1)
                r.text ..= string.gsub(data.bonus[e.id*10],"@%a+@",tostring(limit))
            end
        end
        if group~=1 and e.id>=66 and e.id<=68 then r.text ..= data.diplomacy end
    end
end

return {onDescription=description}
