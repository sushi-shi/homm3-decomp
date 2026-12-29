--!strict
--@library
-- Difficulty Mod profile storage lives in the launcher. An in-game edit
-- overrides it only for this map, in the same save as the affected armies.
local api = require("./api")
local get=bit32.extract
local function ai(c: api.Challenge): number
    if not api.profile.difficulty_ai then return 0 end
    return if c.ai>=0 then c.ai else math.max(0,api.profile.difficulty_ai or 0)
end

local function guards(c: api.Challenge): number
    if not api.profile.difficulty_guards then return 0 end
    return if c.guards>=0 then c.guards else math.max(0,api.profile.difficulty_guards or 0)
end

local function level(c: api.Challenge): number
    local s=ai(c)
    local step=get(s,20,9)
    return math.min(5,get(s,0,3)+(if step>0 and step<=c.day then 1 else 0))
end

local function paid(c: api.Challenge): boolean
    return c.day>=get(ai(c),11,9)
end

local function amount(c: api.Challenge): number
    return math.clamp(get(guards(c),21,5),1,20)*10
end

local function scale(): number
    return math.min(6,get(api.profile.difficulty_neutrals or 0,0,3))
end

local levels={"Off","Easy","Normal","Hard","Extreme","Insane"}
local function screen(e:api.ScreenInput,r:api.ScreenInputResult)
    if e.down and e.device=="right" and e.screen=="adventure" and e.widget==10 then
        r.action,r.consume="difficulty",true
    end
end

type Entry={name:string, bit:number, width:number?, low:number?, high:number?, offset:number?}
local pages:{[number]:{Entry}}={
    [1]={
        {name="AI level",bit=0,width=3,low=0,high=5},
        {name="First payday",bit=11,width=9,low=0,high=511},
        {name="Raise AI level on day",bit=20,width=9,low=0,high=511},
        {name="Recover losses",bit=3},{name="Starting troops",bit=4},{name="Free spells",bit=5},
        {name="Replace Dimension Door",bit=6},
    },
    [2]={
        {name="Equip artifacts",bit=7},{name="Hell mode",bit=8},
        {name="Scale neutral Commanders",bit=9},{name="AI starting stat bonus",bit=10},
    },
    [3]={
        {name="Double weekly growth",bit=0},{name="Faster low tiers",bit=1},
        {name="Grow beyond 4,000",bit=2},{name="Double starting stacks",bit=3},
        {name="Weekly upgrades",bit=6},{name="Promote starting units",bit=8},
        {name="Growth limit stage",bit=13,width=2,low=1,high=4,offset=1},
    },
    [4]={
        {name="Tougher Karmic battles",bit=4},{name="Random neutral leader",bit=5},
        {name="Neutral Commanders",bit=7},{name="Extra bank guards",bit=9},
        {name="AI stack experience",bit=10},{name="No neutral buff casts",bit=11},
        {name="Extra battle rewards",bit=12},
    },
    [5]={
        {name="Random buffs",bit=15,width=3,low=0,high=4},
        {name="Random abilities",bit=18,width=3,low=0,high=4},
        {name="Battle experience x10%",bit=21,width=5,low=1,high=20},
        {name="Apply XP rate to AI",bit=26},
    },
}
local titles={"Computer players","AI equipment and bonuses","Map armies","Battles","Abilities and experience"}
local function menu(e:api.DifficultyMenu,r:api.DifficultyMenuResult)
    local c=e.options
    r.ai,r.guards=ai(c),guards(c)
    local page=e.page
    local index=e.choice+1
    local active=if page<3 then r.ai else r.guards
    if page==0 then
        local items:{number}={}
        if api.profile.difficulty_ai then
            table.insert(items,1)
            table.insert(items,2)
        end
        if api.profile.difficulty_guards then
            table.insert(items,3)
            table.insert(items,4)
            table.insert(items,5)
        end
        if not e.locked then
            if index==#items+1 then
                r.apply,r.finish=true,true
                return
            end
            if index==#items+2 then
                r.finish=true
                return
            end
            page=items[index] or 0
            active=if page<3 then r.ai else r.guards
        end
        if page==0 then
            r.text=string.format("{Difficulty Mod}\nAI: %s    Neutral size: %d\nFirst payday: day %d    Battle experience: %d%%",
                levels[level(c)+1],scale(),math.max(1,get(r.ai,11,9)),if api.profile.difficulty_guards then amount(c) else 100)
            if e.locked then
                r.text..="\n\nYou can change these settings again tomorrow."
                r.finish=true
                return
            end
            for i,id in items do r.labels[i-1]=titles[id] end
            r.labels[#items],r.labels[#items+1]="Apply to this map","Cancel"
            r.count=#items+2
            return
        end
    end
    local rows=pages[page]
    if not rows then
        r.finish=true
        return
    end
    if e.page==page and index>0 then
        local row=rows[index]
        if not row then
            r.page=0
            return
        end
        if row.width then
            if e.value<0 then
                r.low,r.high=row.low or 0,row.high or 1
                r.prompt=row.name
            else
                active=bit32.replace(active,e.value-(row.offset or 0),row.bit,row.width)
            end
        else
            active=bit32.bxor(active,2^row.bit)
        end
        if page<3 then r.ai=active else r.guards=active end
    end
    r.text="{"..titles[page].."}\n"
    if page==1 then r.text..="AI levels run from 0 to 5. Day 0 means no delay or no increase." end
    for i,entry in rows do
        local n=get(active,entry.bit,entry.width or 1)+(entry.offset or 0)
        local text=if entry.width then tostring(n) else (if n==0 then "off" else "on")
        if page==1 and i==1 then text=levels[n+1] or "Insane" end
        r.labels[i-1]=entry.name.."  "..text
    end
    r.labels[#rows]="Back"
    r.count,r.page=#rows+1,page
end

return {ai=ai,guards=guards,level=level,paid=paid,percent=amount,scale=scale,screen=screen,menu=menu}
