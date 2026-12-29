--!strict
--@library
-- Difficulty Mod profile storage lives in the launcher. An in-game edit
-- overrides it only for this map, in the same save as the affected armies.
--
-- difficulty_ai: 0-2 AI level, 3 recover losses, 4 starting troops, 5 spells,
-- 6 no Dimension Door, 7 equip artifacts, 8 hell mode, 9 neutral commanders by
-- the hero's own, 10 stat bonus for computer players, 11-19 payday, 20-28 the
-- day of the next level (1023: its box is ticked, but no day was asked), 29 and
-- 30 the highest bits of these two days.
-- difficulty_guards: 0 double growth, 1 low levels, 2 beyond 4000, 3 double
-- stacks, 4 Karmic Battles, 5 random hero, 6 weekly upgrade, 7 Battle
-- Commander, 8 higher tier, 9 bank stacks, 10 AI stack experience, 11 no buffs,
-- 12 battle rewards, 13-14 growth limit, 15-17 buffs, 18-20 abilities,
-- 21-25 battle experience in tenths, 26 also for computer players.
-- difficulty_neutrals: 0-2 level of all four presets, 3 aggression, 4 random
-- sizes, 5 speed, 6 computer players too, 7-10 stat bonus. A preset with a
-- level of its own holds it plus one: 11-14 stats, 15-17 experience, 18-20 banks.
-- 21 the larger stacks were made, they wait for the next choice of their level,
-- 22 stored a cosmetic checkbox in older saves. Both starting army controls
-- use difficulty_ai bit 4. In saves 23-26 hold WoG options 235, 231, 38 and 72.
-- Bit 27 marks those four settings as known.
local api = require("./api")
local say=require("./text_dm_new_game_difficulty").say
local get,has,put=bit32.extract,bit32.btest,bit32.replace
local function chosen(own: number, profile: number?): number
    if not profile then return 0 end
    return if own>=0 then own else math.max(0,profile)
end
local function ai(c: api.Challenge): number
    return chosen(c.ai,api.profile.difficulty_ai)
end
local function guards(c: api.Challenge): number
    return chosen(c.guards,api.profile.difficulty_guards)
end
local function neutrals(c: api.Challenge): number
    return chosen(c.neutrals,api.profile.difficulty_neutrals)
end
-- The settings before the first edit.
local initial: api.Challenge=table.freeze({day=1,ai=-1,guards=-1,neutrals=-1,reward=-1,doubled=false})

-- The daily grants and window 45 share the same five levels.
local gains = {
    {experience=500, movement=200, primary="Zero_or_One", mana=5, gold=2000, common=1},
    {experience=1000, movement=300, primary="1", mana=10, gold=3000, common=2},
    {experience=2500, movement=400, primary="One_or_Two", mana=15, gold=4000, common=3},
    {experience=5000, movement=500, primary="2", mana=20, gold=5000, common=5},
    {experience=10000, movement=700, primary="Two_or_Three", mana=25, gold=7000, common=6},
}

-- Creatures for each filled slot, by the level of the creature.
local aid={
    {2,2,1,1,0,0,0},{3,3,2,2,1,0,0},{5,4,3,3,2,1,0},
    {7,6,5,4,3,1,1},{7,6,5,4,3,1,1},
}

local function level(c: api.Challenge): number
    return math.min(5,get(ai(c),0,3))
end

-- Dead in the original (never true, lines 847 and 3689): only dialog 364 turns
-- the hell mode on, and it opens with the mod Legacy of the Silence, which sets
-- this mark and is not part of ERA.
local legacyOfTheSilence=false
local function hell(c: api.Challenge): boolean
    return legacyOfTheSilence and has(ai(c),256)
end

-- A day from 1 to 999 in ten bits, the highest one apart from the others.
local function payday(c: api.Challenge): number
    return math.max(1,get(ai(c),11,9)+512*get(ai(c),29,1))
end
local function withPayday(word: number, day: number): number
    return put(put(word,day%512,11,9),day//512,29,1)
end

local function paid(c: api.Challenge): boolean
    return c.day>=payday(c)
end

-- The AI level never rises before payday. Zero: it does not rise.
local noDay=1023
local function riseWord(c: api.Challenge): number return get(ai(c),20,9)+512*get(ai(c),30,1) end
local function rising(c: api.Challenge): boolean return riseWord(c)>0 end
local function rise(c: api.Challenge): number
    local day=riseWord(c)
    return if day>0 and day~=noDay then math.max(day,payday(c)) else 0
end
local function withRise(word: number, day: number): number
    return put(put(word,day%512,20,9),day//512,30,1)
end

local function amount(c: api.Challenge): number
    return math.clamp(get(guards(c),21,5),1,20)*10
end

-- The four presets for neutral creatures.
local function preset(c: api.Challenge, bit: number, width: number, top: number): number
    local s=neutrals(c)
    local own=if width>0 then get(s,bit,width) else 0
    return math.min(top,if own>0 then own-1 else get(s,0,3))
end
local function size(c: api.Challenge): number
    return if has(neutrals(c),2^21) then 0 else preset(c,0,0,6)
end
local function stats(c: api.Challenge): number return preset(c,11,4,7) end
local function ranks(c: api.Challenge): number return preset(c,15,3,6) end
local function banks(c: api.Challenge): number return preset(c,18,3,5) end
local function boost(c: api.Challenge): number return math.min(10,get(neutrals(c),7,4)) end
local function abilities(c: api.Challenge): number return math.min(4,get(guards(c),18,3)) end

-- Lines 2210 to 2229: the choice switches WoG options on, and nothing switches
-- them off again on this map. The player may have chosen them as well.
local wakes={
    [23]=function(c: api.Challenge): boolean return banks(c)>=2 end,
    [24]=function(c: api.Challenge): boolean return ranks(c)>0 or abilities(c)>0 end,
    [25]=function(c: api.Challenge): boolean return has(guards(c),16) end,
    [26]=function(c: api.Challenge): boolean return has(guards(c),32) end,
}
local known,all=2^27,31*2^23
-- They also count while the part "difficulty_neutrals" is off.
local function switches(c: api.Challenge): number return bit32.band(math.max(0,c.neutrals),all) end
local function woken(c: api.Challenge): number
    local s=bit32.bor(neutrals(c),switches(c))
    for bit,wake in wakes do
        if wake(c) then s=bit32.bor(s,2^bit) end
    end
    return bit32.bor(s,known)
end
local function on(c: api.Challenge, bit: number): boolean
    local s=switches(c)
    return if has(s,known) then has(s,2^bit) else wakes[bit](c)
end
local wog=api.profile.wog_neutral_units or 0
local function training(c: api.Challenge): boolean return has(wog,2) or on(c,24) end
local function growing(c: api.Challenge): boolean return has(wog,8) or on(c,23) end
local function karmic(c: api.Challenge): boolean return on(c,25) end
local function led(c: api.Challenge): boolean return on(c,26) end

-- 1: guards, 2: a bank whose last slot may hold a commander, 3: Death Chamber,
-- 0: any other battle.
local function place(object: number, subtype: number): number
    if object==63 then
        -- Script 48 starts Adventure Cave combat inside the visit. The
        -- cave is already a guard encounter when its armies take the field.
        return if subtype==15 then 3 elseif subtype==0 or subtype==57 then 1 else 0
    end
    if object==53 then return if subtype==7 then 2 else 0 end
    -- OB24/0, OB85/0 and OB86/0 match only the original water objects.
    if subtype~=0 and (object==24 or object==85 or object==86) then return 0 end
    if table.find({16,24,25,84,85},object) then return 2 end
    return if table.find({5,6,17,20,26,33,49,54,86,98},object) then 1 else 0
end

-- The chance of an extra reward after a battle, worked out when the options are
-- chosen. An option that switches itself off afterwards still counts.
local function reward(c: api.Challenge): number
    local a,g,n=ai(c),guards(c),neutrals(c)
    local total=0
    for bit,points in {5,5,3,10,3,4,4,3,10} do
        if has(g,2^(bit-1)) then total+=points end
    end
    total+=({3,7,15,20})[math.min(4,get(g,15,3))] or 0
    total+=({3,10,15,25})[abilities(c)] or 0
    total+=({3,6,15,25,30,35})[size(c)] or 0
    total+=({3,7,10,12,18,35,45})[stats(c)] or 0
    total+=({3,3,5,7,13,23})[banks(c)+1]
    if has(a,512) then total+=3 end
    if has(n,16) then total+=2 end
    total+=3*boost(c)
    return total+math.clamp(100-amount(c),0,90)//10
end

local levels={"Off","Easy","Normal","Hard","Extreme","Insane"}
local function screen(e: api.ScreenCommand, r: api.ScreenCommandResult)
    if e.down and e.device == "right" and e.screen == "adventure" and e.role == "systemOptions" then
        r.action, r.panel = "panel", "difficulty"
    end
end

-- The current settings in one or two lines, difm_BuildCurrentSettingsSummary.
local function summary(c:api.Challenge):string
    local n=level(c)
    local text=say("Diff_Mod.Current_AI_Status",
        {level=say("Diff_Mod.Status_AI_"..levels[n+1]),day=if n>0 then payday(c) else 0})
    if rising(c) then text..="\n"..say("Diff_Mod.Current_Progressive_Status",{day=rise(c)}) end
    return text
end

-- A common level becomes the own level of each preset, so that one can change alone.
local function apart(c:api.Challenge):number
    local s=bit32.bor(neutrals(c),switches(c))
    s=bit32.replace(s,stats(c)+1,11,4)
    s=bit32.replace(s,ranks(c)+1,15,3)
    return bit32.replace(s,banks(c)+1,18,3)
end

-- Right click on the button for the system options, and the note on the map after
-- the windows or without them.
local function menu(e:api.DifficultyMenu,r:api.DifficultyMenuResult)
    r.text=if e.note then say("Diff_Mod.Start_Settings_Message",{settings=summary(e.options)})
        elseif e.locked then say("Diff_Mod.Try_Tomorrow")
        else say("Diff_Mod.Redo_Options",{settings=summary(e.options)})
end

-- The launcher supersedes older INI settings. Map progression, including
-- consumed changes to the starting armies, belongs to the save.
local function store(e:api.DifficultyStore,r:api.DifficultyStoreResult)
    local now={api.profile.difficulty_ai or -1,api.profile.difficulty_guards or -1,
        api.profile.difficulty_neutrals or -1}
    local words={if e.stored then e.words[0] else -1,if e.stored then e.words[1] else -1,
        if e.stored then e.words[2] else -1}
    local own={e.options.ai,e.options.guards,e.options.neutrals}
    if words[3]>=0 then words[3]=bit32.band(words[3],bit32.bnot(all)) end
    for i=1,3 do
        if e.stored and e.launcher[i-1]~=now[i] then words[i]=-1 end
        if not e.stored and e.loading then words[i]=own[i] end
        r.launcher[i-1]=now[i]
    end
    local c:api.Challenge={day=e.options.day,ai=words[1],guards=words[2],neutrals=words[3],
        reward=-1,doubled=false}
    -- A new map wakes the WoG options by the choice, a loaded one has them in its save.
    local wakened=if e.loading then switches(e.options) else bit32.band(woken(c),all)
    c={day=c.day,ai=c.ai,guards=c.guards,neutrals=bit32.bor(apart(c),wakened),reward=-1,doubled=false}
    r.words[0]=if e.loading then put(ai(c),level(e.options),0,3) else ai(c)
    r.words[1],r.words[2]=guards(c),c.neutrals
    if e.loading then
        -- A deliberate click in the window can apply any of these again.
        -- Reading another map's preferences must not re-arm them.
        r.words[1]=bit32.band(r.words[1],bit32.bnot(8+256))
        r.words[2]=put(r.words[2],get(neutrals(e.options),21,1),21)
    end
    r.growing=growing(c)
end

return {gains=gains,aid=aid,summary=summary,initial=initial,ai=ai,hell=hell,guards=guards,neutrals=neutrals,level=level,payday=payday,paid=paid,rise=rise,
    rising=rising,noDay=noDay,
    percent=amount,size=size,stats=stats,ranks=ranks,banks=banks,boost=boost,abilities=abilities,
    training=training,growing=growing,karmic=karmic,led=led,woken=woken,place=place,reward=reward,screen=screen,menu=menu,store=store,
    apart=apart,withPayday=withPayday,withRise=withRise}
