--!strict
--@library
-- WoG 20 and Mysticism share creature selection. The planning event may
-- draw, while descriptions, load and repeated clicks use a read-only query.
local api = require("./api")
local c = require("./ids").creature
local shuffle = require("./framework").shuffle
local say = require("./text_wog_58").say
local predicted = require("./text_wog_43").say

-- The unexpanded tables have no Blood Dragon. Keep its ERA 2.306 value.
local function bloodValue(value: number): number
    return if value < 0 then 12000 else value
end

-- Preserve the draws from the full creature table. On sparse custom tables
-- use a final bounded choice. A sole eligible species is allowed to repeat.
local function randomMonster(e: api.CalendarPlan, limit: number, excluded: number): number
    local choices: {number} = {}
    local eligible: {[number]: boolean} = {}
    local repeatable = false
    for id = 0,196 do
        if not e.ordinary[id] or e.wandering[id]<=0 or e.levels[id]<0 or e.levels[id]>6
            or e.values[id]<=0 or e.values[id]>limit then continue end
        if id==excluded then
            repeatable=true
        else
            eligible[id]=true
            table.insert(choices,id)
        end
    end
    if #choices==0 then return if repeatable then excluded else c.pikeman end
    for _ = 1,197 do
        local id=api.draw(0,196)
        if eligible[id] then return id end
    end
    return choices[api.draw(0,#choices-1)+1]
end

-- Shuffle living players, then their heroes, then each hero's distinct
-- species in creature ID order. Stacks are grouped by seven per hero.
local function playerUnit(e: api.CalendarPlan, ceiling: number): number
    local players: {number} = {}
    for id=0,7 do
        if e.alive[id] then table.insert(players,id) end
    end
    shuffle(players)
    for _,player in players do
        local heroes: {number} = {}
        for id=0,155 do
            if e.owners[id]==player then table.insert(heroes,id) end
        end
        shuffle(heroes)
        for _,hero in heroes do
            local units: {number} = {}
            for slot=0,6 do
                local id=e.troops[7*hero+slot]
                if id>=0 and e.values[id]<=ceiling and not table.find(units,id) then
                    table.insert(units,id)
                end
            end
            table.sort(units)
            shuffle(units)
            if #units>0 then return units[1] end
        end
    end
    return -1
end

local function sample(e: api.CalendarPlan, r: api.CalendarPlanResult)
    if e.phase~="sample" then return end
    r.decision,r.kind="set","monster"
    r.subtype=randomMonster(e,e.values[c.azureDragon],-1)
end

local function plan(e: api.CalendarPlan, r: api.CalendarPlanResult)
    if e.phase~="schedule" and e.phase~="refresh" then return end
    if e.grail then r.kind="inferno"
    elseif e.current=="monster" then r.kind="resource"
    elseif e.current=="resource" then r.kind="player"
    else r.kind="monster" end
    if e.phase=="refresh" and e.pending==r.kind then
        r.decision="keep"
        return
    end
    r.decision="set"
    if r.kind=="inferno" then
        r.subtype=c.imp
    elseif r.kind=="resource" then
        r.subtype=api.drawApart(0,6)
    else
        local ceiling=e.values[c.azureDragon]
        local excluded=-1
        if e.current=="player" or e.current=="monster" then
            excluded=e.subject
        elseif e.current=="resource" and (e.previous=="player" or e.previous=="monster") then
            -- A mine index is never a creature. Retain the preceding monster.
            excluded=e.preceding
        end
        if r.kind=="player" then
            local unit=playerUnit(e,ceiling)
            if unit>=0 then
                r.subtype=unit
                return
            end
            ceiling=bloodValue(e.values[c.bloodDragon])-1
        end
        r.subtype=randomMonster(e,ceiling,excluded)
    end
end

local function resource(e: api.Calendar, r: api.CalendarResult, piles: number)
    r.forecast = say("wog.20.resource.name." .. e.subtype)
    r.report = r.forecast .. say("wog.20.resource.description." .. e.subtype)
    r.production = 2
    r.placements = piles
    if e.subtype == 0 or e.subtype == 2 then r.minimum,r.maximum = 6,10
    elseif e.subtype == 6 then r.minimum,r.maximum = 5,10
    else r.minimum,r.maximum = 3,6 end
end

local function benefits(e: api.Calendar, r: api.CalendarResult, setting: number)
    local scale = math.clamp((e.width-1)//36*2,1,12)
    if e.kind == "ordinary" then return end
    if e.kind == "resource" then
        resource(e,r,if bit32.btest(setting,1) then scale*4 else 0)
        return
    end
    local bonus = say("wog.endl")
    for i = 0,6 do
        if e.stats[i] > 0 then r.extra[i] = math.max(1,e.stats[i]//(if i == 6 then 2 else 3)) end
    end
    for i = 0,6 do
        if i == 2 and r.extra[2] ~= r.extra[3] then
            local range = tostring(r.extra[2]) .. " / +" .. tostring(r.extra[3])
            bonus ..= say("wog.20.monster.2",{value=range})
        elseif i ~= 3 and r.extra[i] > 0 then
            bonus ..= say("wog.20.monster." .. i,{value=r.extra[i]})
        end
    end
    if e.kind == "inferno" then
        r.companion = c.familiar
        bonus = say("wog.20.monster.deityOfFire",{monsters=e.familiars}) .. bonus
    end
    r.forecast = say("wog.20.monster.name",{single=e.single})
    r.report = r.forecast .. say("wog.20.monster.description",{mult=e.plural,bonus=bonus})
    if e.value >= bloodValue(e.dragon) or e.subtype == c.ghost then return end
    r.refugees = bit32.btest(setting,4)
    if bit32.btest(setting,10) then
        r.placements = scale*2
        r.minimum = math.clamp(math.max(1,(e.stats[6]+r.extra[6])//2)*e.week,1,4095)
        r.maximum = r.minimum
        r.wandering = bit32.btest(setting,8)
        r.hostility,r.ceiling = 4,10
        if e.banner and not bit32.btest(setting,16) then r.bannerOdds = 10 end
    end
end

local function notice(e: api.Calendar, r: api.CalendarResult)
    r.text = if e.first then say("wog.20.monster.not") else e.report
    if e.seer ~= "" then
        r.text ..= predicted("wog.35.predictionRMB",{heroName=e.seer,nextWeekName=e.next})
    end
end

local function describe(e: api.Calendar, r: api.CalendarResult, setting: number)
    if e.phase=="notice" then
        notice(e,r)
    else
        benefits(e,r,setting)
    end
end

-- AC 29587. Roll once on the opening turn, even for the computer.
-- The local player sees the committed effect in a separate delivery.
-- Only Advanced Classes needs the table of spell descriptions.
local function magic(message: (number) -> (string, number, number))
    return function(e: api.Turn, r: api.TurnResult)
        if e.phase~="begin" or e.subject~="summary" or not e.first or e.day<=1 or e.weekday~=1 then return end
        if e.step==0 then
            local n=api.draw(0,46)
            if n==41 or n>=11 and n<=21 and n%2==1 then n=api.draw(n,n+1) end
            -- Summoning, counterspells and free schools are disabled.
            if n==27 then n=44 elseif n==28 or n==43 or n>=23 and n<=26 then n=0 end
            r.forecast.write,r.forecast.week=true,n
            if e.interactive then r.step=1 end
        elseif e.step==1 and e.interactive and e.reply==1 then
            local prompt=r.prompt
            prompt.kind,prompt.count="notice",1
            prompt.text,prompt.pictures[0].kind,prompt.pictures[0].number=message(e.magicWeek)
        end
    end
end

return {plan=plan,sample=sample,describe=describe,magic=magic}
