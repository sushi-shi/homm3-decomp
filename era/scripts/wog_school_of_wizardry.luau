--!strict
--@script 50
--@option 28
-- WoG 28 (script 50). A lesson in Spell Power, Knowledge or the secondary skill
-- of the day, the spell of the day, or the spells of the hero's scrolls. One
-- lesson a day for every hero, but any number of scrolls.
local api = require("./api")
local actions = require("./visit_actions")
local wog = require("./wog")
local school = require("./academies")
local say = require("./text_wog_50").say
local GOLD, BOOK, WISDOM, MAGIC_ARROW = 6, 250, 7, 15
-- Magic schools and Wisdom have double weight.
local magic = {7,8,11,14,15,16,17,18,24,25,7,14,15,16,17}
-- The artifact next to the one from 79 to 82 in the first question.
local others = {87,89,86,88}
local prices = {
    700,300,500,400,100,400,2000,1000,2000,2000,
    300,300,300,200,600,600,800,1000,2000,1700,
    700,600,1000,1500,500,400,1700,500,300,800,
    100,100,100,100,1000,600,500,600,2000,1200,
    1500,600,500,500,700,600,400,600,1700,200,
    500,200,200,800,800,800,500,1800,1300,1700,
    300,800,1000,800,100,1500,1200,1200,1200,1200,
}
-- What the spells up to an id are good for (line 427).
local uses = {
    {9,128054},{13,128055},{14,128056},{18,128057},{26,128058},{34,128059},{35,128060},{36,128061},{40,128062},
    {47,128063},{48,128064},{50,128065},{52,128066},{54,128067},{56,128068},{57,128057},{62,128070},{63,128071},
    {64,128072},{65,128073},{69,128074},
}
local tutoring = {
    say=say, poor=128075, no=128002, tutor=128027, expert=128028, fresh=128031, basic=128030, advanced=128029,
    done=128033, title=128026, improve=128025, skill=128077, quiet=true, loss=true,
}
local lessons = {
    [2]={free=128034, low=128035, good=128036, high=128037, done=128038},
    [3]={free=128039, low=128040, good=128041, high=128042, done=128043},
}

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 62 then r.name = say(128076) end
end

-- Line 366. The level of the spell changes every day.
local function tier(day: number): number return day*11//7%4 + 1 end

local function lesson(e: api.Lessons, r: api.LessonsResult)
    if e.site ~= 62 then return end
    local skill = magic[1+api.draw(0,14)]
    local spell = wog.spell(function(id: number): boolean return e.level[id] == tier(e.day) end)
    r.today = skill + 32*(if spell < 0 then MAGIC_ARROW else spell)
end

local function use(spell: number): string
    for _, row in uses do if spell <= row[1] then return say(row[2]) end end
    error("no use for spell " .. tostring(spell))
end

-- Phases 7 to 11. The book costs 250 gold more and is kept when the hero then
-- cannot pay the spell.
local function learn(e: api.Visit, r: api.VisitResult, spell: number)
    local names = {Z2=api.name("spell", spell), Z3=use(spell), V1=prices[spell+1]*5}
    if e.phase == 7 then
        if e.choice == 0 then r.prompt = say(128002); return end
        r.memo[0] = spell
        school.ask(r, 8, say(128018,names), {9,spell})
        return
    elseif e.memo[0] ~= spell or (e.phase > 8 and (e.learned[spell] or e.mastery[WISDOM] ~= e.memo[1])) then
        r.reply = "refuse"
        return
    elseif e.phase == 8 then
        local level = tier(e.day)
        if e.choice == 0 then r.prompt = say(128002); return end
        if level == 4 and e.mastery[WISDOM] < 2 then school.show(r, say(128023), {20,25}); return end
        if level == 3 and e.mastery[WISDOM] < 1 then school.show(r, say(128023), {20,24}); return end
        if e.learned[spell] then r.prompt = say(128024,names); return end
        r.memo[1] = e.mastery[WISDOM]
        if not e.spellbook then
            school.ask(r, 9, say(128019,{Y30=BOOK}), {8,0}, {GOLD,BOOK})
            return
        end
    elseif e.phase == 9 then
        if e.choice == 0 then r.prompt = say(128020); return end
        if e.spellbook then r.reply = "refuse"; return end
        if school.pay(e, r, BOOK, say(128075)) then r.artifact, r.action, r.phase = 0, "again", 10 end
        return
    elseif not e.spellbook then
        r.reply = "refuse"
        return
    elseif e.phase == 11 then
        if e.choice == 0 then r.prompt = say(128002); return end
        if not school.pay(e, r, names.V1, say(128075)) then return end
        r.spell = spell
        school.show(r, say(128022,names), {9,spell})
        return
    end
    school.ask(r, 11, say(128021,names), {9,spell}, {GOLD,names.V1})
end

-- One offer per spell. The first packed scroll comes before equipped
-- copies, which remain available for casting if a packed copy is used.
local function scrolls(e: api.Visit): {[number]: api.ScrollSource}
    local sources: {[number]: api.ScrollSource} = {}
    local function add(id: number, slot: number, worn: boolean)
        if id >= 0 and id < 70 and not e.learned[id] and not sources[id] then
            sources[id] = {slot=slot, worn=worn}
        end
    end
    for i = 0, 63 do add(e.items[i].scroll, i, false) end
    for i = 0, 18 do add(e.wornSpells[i], i, true) end
    return sources
end

-- Phases 13 to 16. The visitor can buy a book separately before paying
-- for the spell. Recheck the target after either question.
local function copy(e: api.Visit, r: api.VisitResult)
    local spell = e.memo[0]
    local sources = scrolls(e)
    if e.phase > 13 then
        local source = sources[spell]
        if not source or source.slot ~= e.memo[2] or source.worn ~= (e.memo[3] == 1) then
            r.reply = "refuse"
            return
        end
        if e.phase == 15 and e.choice ~= 1 then r.prompt = say(128020); return end
        if e.phase == 16 or e.choice == 1 then
            if not e.spellbook then
                if e.phase == 14 then
                    school.ask(r, 15, say(128048,{Y30=BOOK}), {8,0}, {36,BOOK})
                elseif e.phase == 15 and school.pay(e, r, BOOK, say(128075)) then
                    r.artifact, r.action, r.phase = 0, "again", 16
                end
                return
            end
            r.action, r.phase, r.memo[0] = "again", 13, spell+1
            if school.pay(e, r, prices[spell+1], say(128075)) then
                r.tear, r.spell = source, spell
                school.show(r, say(128049,{Z2=api.name("spell", spell), Z3=use(spell)}), {9,spell})
            end
            return
        end
        spell += 1
    end
    for id = spell, 69 do
        local source = sources[id]
        if source then
            school.ask(r, 14, say(128047,{Z2=api.name("spell", id), Z3=use(id), V1=prices[id+1]}), {9,id}, {GOLD,prices[id+1]})
            r.memo[0], r.memo[1] = id, 1
            r.memo[2], r.memo[3] = source.slot, if source.worn then 1 else 0
            return
        end
    end
    if e.memo[1] == 0 then
        school.show(r, say(128045), {8,1})
    elseif e.spellbook then
        school.show(r, say(128046), {8,1})
    end
end

-- FU3621 explicitly accepts scrolls for the computer. Commit each copy and
-- read the remaining gold and scrolls back before considering the next one.
local function copyForComputer(e: api.Visit, r: api.VisitResult, start: number)
    if e.mastery[WISDOM] ~= 3 then return end
    local book = if e.spellbook then 0 else BOOK
    local sources = scrolls(e)
    for id = start, 69 do
        local source = sources[id]
        if source and school.pay(e, r, book+prices[id+1], "") then
            if not e.spellbook then r.artifact = 0 end
            r.tear, r.spell = source, id
            if id < 69 then r.action, r.phase, r.memo[0] = "again", 17, id+1 end
            return
        end
    end
end

local function visit(e: api.Visit, r: api.VisitResult)
    if e.phase == 0 then
        if e.personal[0] == e.day then
            if e.human then r.prompt = say(128000) end
            return
        end
    end
    local skill, spell = e.daily%32, e.daily//32
    if not e.human then
        if e.phase == 17 then copyForComputer(e, r, e.memo[0]); return end
        if e.phase ~= 0 then return end
        local pick = api.draw(0,4)
        if pick < 2 then
            if school.canTrain(e.base[2+pick]) and school.pay(e, r, 0, "") then r.power[2+pick] = 1 end
        elseif pick == 2 then
            if not e.learned[spell] and school.pay(e, r, prices[spell+1], "") then r.spell = spell end
        elseif pick == 3 then
            school.study(e, r, skill)
        else
            copyForComputer(e, r, 0)
        end
    elseif e.phase == 0 then
        school.ask(r, 1, say(128001))
    elseif e.phase == 1 then
        if e.choice == 0 then r.prompt = say(128002); return end
        local pair = api.draw(0,3)
        r.action, r.phase = "pick", 2
        school.show(r, say(128007), {8,79+pair}, {8,others[pair+1]})
        r.choices[0], r.choices[1], r.choices[3], r.choices[4] = say(128003), say(128005), say(128004), say(128006)
    elseif e.phase == 2 and e.choice == 0 then
        r.action, r.phase = "pick", 3
        school.show(r, say(128012), {20,59}, {20,26})
        r.choices[0], r.choices[1], r.choices[3], r.choices[4] = say(128010), say(128008), say(128011), say(128009)
    elseif e.phase == 2 and e.choice == 1 then
        r.action, r.phase = "pick", 6
        school.show(r, say(128015), {8,0}, {8,1})
        r.choices[0], r.choices[1] = say(128013), say(128014)
    elseif e.phase == 3 and e.choice == 0 then
        r.action, r.phase = "pick", 5
        school.show(r, say(128016), {33,1}, {34,1})
    elseif e.phase == 3 and e.choice == 1 then
        school.tutor(e, r, skill, tutoring)
    elseif e.phase == 4 or e.phase == 5 and e.choice >= 0 then
        local stat = if e.phase == 4 then e.memo[0] else 2+e.choice
        school.train(e, r, stat, lessons[stat], tutoring)
    elseif e.phase == 6 and e.choice == 0 then
        school.ask(r, 7, say(128017,{Z1=say(128049+tier(e.day))}))
    elseif e.phase == 6 and e.choice == 1 then
        if e.mastery[WISDOM] ~= 3 then school.show(r, say(128044), {20,26}); return end
        r.memo[0], r.memo[1] = 0, 0
        r.action, r.phase = "again", 13
    elseif e.phase >= 7 and e.phase <= 11 then
        learn(e, r, spell)
    elseif e.phase >= 13 and e.phase <= 16 then
        copy(e, r)
    elseif e.phase >= 20 then
        school.tutor(e, r, skill, tutoring)
    end
end
return {onLandmark=register, onLessons=lesson, onVisit=actions.site(62, visit),
    onAdventureQuery=school.estimate(62, 2)}
