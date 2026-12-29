--!strict
--@script 12
--@option 66
-- WoG 66. Witch Huts offer commanders a stat or one of the paired abilities.
local api = require("./api")
local c = require("./commander")
local hut = require("./ids").object.witchHut
local say = require("./text_wog_12").say
local code = {100,16,8192,105,103,101,512,104,102,256,
              100,103,4096,105,128,16384,105,1024,104,64,8,101,4,32,102,2,1,2048}

local function name(skill: number, enhanced: boolean): string
    local id = code[skill+1]
    if id >= 100 and id <= 105 then return say("wog.66.stat" .. tostring(id-100)) end
    local variant = if enhanced and (skill==12 or skill==14) then "a" else ""
    return say("wog.66.spec" .. tostring(skill) .. variant)
end

-- The frame of Dlg_NPC2.def. A stat has one picture for each level.
local function icon(skill: number, level: number): number
    local id = code[skill+1]
    return if id >= 100 and id <= 105 then (id-100)*6+level else math.round(math.log(id,2))*2+72
end

local function hint(e: api.AdventureQuery,r: api.AdventureQueryResult)
    local lesson, npc = e.offer.lesson, e.companion
    if e.offer.visit.object ~= hut or not e.offer.used or lesson.kind ~= "secondary" then return end
    local skill = lesson.topic
    if skill < 0 or skill > 27 then return end
    if e.purpose == "popup" then
        local id = code[skill+1]
        local level = if id >= 100 and id <= 105 then math.min(5,npc.skills[id-100]+1) else 0
        r.hint = e.hint .. "\n" .. say("wog.learn",{skill=lesson.name}) .. "\n\n" .. api.picture("Secskill.def",0,skill*3+3)
            .. (if lesson.mastery > 0 then "\n\n" .. say("wog.alreadyLearned") else "\n") .. "\n\n\n\n"
            .. api.picture("dlg_npc2.def",0,icon(skill,level))
            .. "\n\n\n(" .. say("wog.66.commander") .. name(skill,npc.enhanced) .. ")\n"
    elseif e.purpose == "hint" then
        local note = "(" .. say("wog.66.commander") .. name(skill,npc.enhanced) .. ")"
        if #e.hint + #note >= 247 then return end
        r.hint = e.hint .. " / " .. note
    else
        return
    end
    r.handled = true
end

local function visit(e: api.AdventureUse, r: api.AdventureUseResult)
    local npc, hero, lesson = e.companion, e.offer.visit, e.offer.lesson
    if npc.status ~= "alive" or hero.object ~= hut or lesson.kind ~= "secondary" then return end
    local skill = lesson.topic
    local id = code[skill+1]
    local option = r.options[0]
    local level = 0
    if id >= 100 and id <= 105 then
        local stat = id-100
        if npc.skills[stat]>=5 or c.has(npc.lessons,skill) then return end
        local known = 0
        for i = 0,5 do if npc.skills[i] > 0 then known += 1 end end
        if npc.skills[stat]==0 and known>=npc.limit then return end
        option.change.training, option.change.trait = "rank", stat
        level = npc.skills[stat] + 1
    else
        if bit32.btest(id,npc.abilities) then return end
        option.change.training, option.change.trait = "ability", math.round(math.log(id,2))
    end
    r.mode = if hero.human then "confirm" else "give"
    r.pick, option.id = 1, 1
    if hero.human then
        r.text = say("wog.66.msg",{bonus=name(skill,npc.enhanced)}) .. "\n\n\n\n"
            .. api.picture("dlg_npc2.def",0,icon(skill,level)) .. "\n\n"
    end
end
return {onAdventureQuery=api.at(350,hint),onAdventureUse=visit}
