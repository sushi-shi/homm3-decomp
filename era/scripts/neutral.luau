--!strict
--@library
-- Neutral units, stack sizes, guarded towns, banks, mines and events.
-- The Difficulty Mod shares the tables and passes its own preset.
local api = require("./api")
local conf = require("./difficulty_options")
local changes = require("./changes")
local ids = require("./ids")
local object, creature = ids.object, ids.creature
local increase = {10,13,15,20,25,30}
local factor = {3,3,3,4,4,5}
local bonus = {
    {20,18,15,12,8,6,5,3}, {30,25,20,15,10,8,6,4}, {40,35,30,25,20,15,10,8},
    {70,55,50,45,40,30,20,12}, {120,80,70,60,50,40,30,20}, {180,120,105,90,75,60,45,30},
}
local captain = {
    {2,2,50},{3,6,50},{3,8,75},{4,12,100},{7,30,200},{10,60,400},
}
local powers = {
    {13,2,0,8,9,4},{5,0,11,10,8,4},{5,2,11,9,8,4},
    {14,5,7,0,10,4},{2,1,9,3,12,4},{13,0,1,8,9,13},
    {2,0,1,9,13,4},{7,1,6,11,10,4},{14,5,13,6,11,3},
}
local specific: {[number]: {number}} = {
    [56]={28,3}, [57]={28,3}, [36]={36,2}, [37]={36,2}, [52]={36,2},
    [53]={36,2}, [91]={36,2}, [173]={36,2}, [112]={28,3}, [127]={28,3},
    [114]={29,1}, [129]={29,2}, [130]={29,1}, [131]={29,2}, [60]={28,3},
    [61]={28,3}, [159]={28,3}, [68]={28,3}, [69]={28,3},
}

-- Script 21 awards one rank per interval. Higher tiers need more time,
-- and the attacking hero's level and map difficulty limit the final rank.
local days = {14,7,5,4,3}
local function guardRank(e: api.GuardForce, interval: number): number
    local step = if interval > 0 then interval else days[e.difficulty+1]
    local divisor = 1 + math.max(0,e.tier)//2
    local earned = math.max(0,e.day-1)//step//divisor
    return math.min(earned,math.clamp(e.heroLevel+e.difficulty,1,10))
end

local function selectStacks(r: api.MapScanResult)
    r.count,r.kinds[0],r.compare = 1,object.monster,creature.bloodDragon
end

-- The two editions of script 21 share the tier and Blood Dragon threshold.
-- A negative signed disposition stays out even if its five-bit code is high.
local function wild(e: api.SiteMonster,r: api.MapSiteResult,size: number,low: number,high: number)
    if size==0 or e.locked or e.mood==0 or e.mood>15 or e.count>=3800 or e.tier<0 then return end
    local threshold=if e.comparison<0 then 10000 else e.comparison
    local index=if e.tier>=6 and e.fight>=threshold then 8 else math.min(7,e.tier+1)
    local n=e.count+bonus[size][index]
    if low<high then n+=api.draw(low,high) end
    -- A low Difficulty roll (-4) must leave one creature to fight.
    r.action,r.count="strength",math.clamp(n,1,4095)
end

-- New game difficulty 5074-5136. Ordinary creatures with a single
-- buff spell use army::cast_spell directly, without a Commander record.
local creatureSpells: {[number]: number} = {
    [91]=43, [123]=32, [125]=33, [127]=30, [129]=31,
}
local enhanced=api.profile.wog_commanders~=nil and api.profile.wog_enhanced_commanders~=nil
    and api.profile.advanced_classes==nil
local buffs: {[number]: boolean} = {
    [36]=true,[41]=true,[43]=true,[44]=true,[46]=true,[48]=true,
    [49]=true,[51]=true,[53]=true,[55]=true,[56]=true,[58]=true,
}
local function removeBuffCasts(e: api.GuardForce,r: api.GuardForceResult)
    if r.casts==0 or e.side~=1 or (e.owned and not e.leader)
        or (e.stage~="placed" and e.stage~="joined") or not bit32.btest(conf.guards(e.options),2048) then return end
    local spell=creatureSpells[e.unit] or r.spell
    -- The last bank slot supplies one record for all guard Commanders.
    -- Script 27 replaces the spell on each stack's turn. Protect an
    -- Astral Spirit's summon without rolling the element early.
    if enhanced and spell>=0 and e.unit>=174 and e.unit<=191 then
        local town=(e.unit-174)%9
        if town==8 then return end
        if town==2 then spell=48 end
    end
    if (spell>=27 and spell<=34) or buffs[spell] then r.casts=0 end
end

local spells = {37,27,44,29,53,43,46,53,58}
local function commander(e: api.GuardForce,r: api.GuardForceResult,preset: number)
    local week=math.max(1,math.floor((e.day-1)/7))
    local b=captain[preset]
    r.commander=true
    r.casts=1
    r.attack,r.defense=6+b[1]*week,6+b[1]*week
    r.health,r.high=50+b[3]*week,9+b[2]*week
    r.low,r.speed=math.floor(r.high/2),6+math.floor(week/3)
    r.spell,r.power,r.resistance=spells[e.unit-182],math.min(6,2+math.floor(week/3)),3+2*week
    for i=1,math.min(6,1+math.floor(week/3)) do
        r.abilities=bit32.bor(r.abilities,2^powers[e.unit-182][i])
    end
end

local function copyArmy(e: api.GuardView, r: api.GuardChange)
    r.action = "replace"
    for i = 0, 6 do
        r.guards[i].unit, r.guards[i].count = e.army[i].unit, e.army[i].count
    end
end

-- OB53/7 runs on a computer visit even with daily growth disabled. Emptying
-- the spare slots still consumes the two rolls for each of those slots.
local function mine(e: api.GuardView, r: api.GuardChange, ai: boolean)
    copyArmy(e,r)
    for i = 0, 6 do
        local ghosts, percent = api.draw(1,3), api.draw(101,103)
        local stack = r.guards[i]
        if ai and i > 0 then
            stack.unit, stack.count = -1, 0
        else
            stack.unit = if ai or not e.ghosts then creature.troglodyte else creature.ghost
            local n = math.max(50,stack.count)
            stack.count = math.min(2147483647,math.max(n+1,n*percent//100)+ghosts)
        end
    end
end

local function enter(e: api.AdventureEnter, r: api.AdventureEnterResult)
    if not e.visit.human and e.guard.kind == "mine" then mine(e.guard,r.guard,true) end
end

local function town(e: api.GuardView, r: api.GuardChange, week: number, preset: number)
    copyArmy(e,r)
    local added = false
    for i = 0, 6 do
        local stack = r.guards[i]
        local tier = if stack.count > 0 then e.army[i].level else math.min(i,week)
        local upgrade = -1
        if stack.count > 0 then
            stack.count = math.min(2147483647,stack.count+math.clamp(stack.count*increase[preset]//100,1,500000))
            if tier >= 0 and tier < 7 and stack.unit == e.base[tier] then upgrade = e.upgraded[tier] end
        elseif not added and tier >= 0 and e.base[tier] >= 0 and e.growth[tier] > 0 then
            stack.unit = e.base[tier]
            stack.count = math.clamp(e.growth[tier]*factor[preset]//2,1,500000)
            upgrade, added = e.upgraded[tier], true
        end
        if stack.count > 0 and api.draw(1,10) == 1 and upgrade >= 0 then stack.unit = upgrade end
    end
end

local function event(e: api.GuardView, r: api.GuardChange)
    copyArmy(e,r)
    for i = 0, 6 do
        local stack = r.guards[i]
        if stack.unit >= 0 then stack.count = math.min(2147483647,stack.count+math.max(1,stack.count//10)) end
    end
end

-- The first of the original two leaders with a town supplies the officer.
local function officer(e: api.GuardView): number
    for i = 0, 1 do
        local stack = e.army[i]
        local townId = stack.faction
        if stack.count > 0 and townId >= 0 and townId < 9 and e.officers[townId] >= 0 then
            return e.officers[townId]
        end
    end
    return -1
end

-- A fresh bank starts at week one. The first pass splits the lead guard
-- after increasing it. Later passes can only increase existing stacks.
local function increaseBank(count: number, percent: number): number
    return math.min(500000,count+math.max(1,count*percent//100))
end

local function bank(e: api.GuardView, r: api.GuardChange, week: number, preset: number)
    copyArmy(e,r)
    local firstWeek = if e.fresh then 1 else week
    local percent = increase[preset]
    for i = 0, 6 do
        local stack = r.guards[i]
        if stack.count == 0 then
            local first = if r.guards[0].count > 0 then r.guards[0] else r.guards[1]
            if first.count > 0 then
                if i == 6 then
                    local leader = officer(e)
                    if leader >= 0 then stack.unit, stack.count = leader, 1 end
                else
                    stack.unit, stack.count = first.unit, math.min(500000,first.count//2+1)
                end
            end
        elseif stack.unit < creature.commanderFirstA or stack.unit > creature.commanderLastD then
            stack.count = increaseBank(stack.count,percent)
        end
    end
    for i = 0, 6 do
        local stack = r.guards[i]
        if stack.count > 0 and (stack.unit < creature.commanderFirstA or stack.unit > creature.commanderLastD) then
            for _ = firstWeek + 1, week do
                stack.count = increaseBank(stack.count,percent)
                if stack.count == 500000 then break end
            end
        end
        local funds = e.rewards[i]
        if funds > 0 then
            for w = firstWeek, week do
                local add = math.max(if w > 0 and w%3 == 0 then 1 else 0,funds//10)
                funds = math.min(2147483647,funds+add)
                if funds == 2147483647 then break end
            end
        end
        r.rewards[i] = funds
    end
    r.rewardUnit, r.troops = e.rewardUnit, e.troops
    local thirds = if e.fresh then week//3 elseif week > 0 and week%3 == 0 then 1 else 0
    if thirds > 0 then
        -- CB:M writes back zero even when there is no creature prize.
        r.rewardUnit = math.max(e.rewardUnit,0)
        if e.rewardUnit >= 0 and e.troops > 0 then r.troops = math.min(127,e.troops+thirds) end
    end
end

local function refill(e: api.GuardView, r: api.GuardChange, kind: number)
    r.timer = if e.timer > 0 then e.timer-1 else 27
    if r.timer > 0 then
        r.action = "timer"
        return
    end
    r.action = "refill"
    if kind == object.dragonUtopia then
        local units = {134,135,133,132,151,155}
        local counts = {3,2,2,1,3,3}
        if api.profile.wog_dragonmaster then units[5],units[6],counts[5],counts[6] = 154,196,4,1 end
        for i = 1, if e.dragons then 6 else 4 do
            r.guards[i-1].unit,r.guards[i-1].count = units[i],counts[i]
        end
        r.loot,r.quality,r.artifacts = 70000,4,7
    elseif kind == object.crypt then
        for i, unit in {57,59,60,62,63,64} do
            r.guards[i-1].unit = unit
            r.guards[i-1].count = ({20,20,20,10,6,3})[i]
        end
        r.loot,r.quality,r.artifacts,r.reverse = 6000,2,2,true
    end
end

local function guardDay(e: api.Turn, r: api.TurnResult, level: number)
    if e.phase ~= "day" or e.day <= 1 then return end
    local monday = e.weekday == 1
    if e.subject == "summary" then
        for _,kind in {object.creatureBank,object.derelictShip,object.dragonUtopia,object.crypt,
                       object.shipwreck,object.mine} do
            changes.objects(r,kind)
        end
        if monday then
            changes.objects(r,object.town)
            changes.objects(r,object.event)
            changes.objects(r,object.pandorasBox)
        end
        if api.profile.wog_death_chamber then changes.objects(r,object.newWogObjects,15) end
        return
    end
    if e.subject ~= "object" then return end
    local view, change = e.guard, r.guard
    local preset = math.min(level,5)+1
    if view.kind == "mine" then
        mine(view,change,false)
    elseif view.kind == "town" and monday then
        town(view,change,e.week,preset)
    elseif view.kind == "event" and monday then
        event(view,change)
    elseif view.kind == "bank" then
        if view.empty then refill(view,change,e.site.kind)
        elseif view.fresh or monday then bank(view,change,e.week,preset) end
    elseif view.kind == "chamber" and api.profile.wog_death_chamber then
        if view.empty and view.timer > 0 then
            change.action = if view.timer == 1 then "refill" else "timer"
            change.timer = view.timer-1
        elseif not view.empty and monday then
            change.action, change.timer = "timer", math.min(1000000,view.timer+1)
        end
    end
end

-- Even a guaranteed encounter takes a draw. Borrowing a hero never
-- changes which players may recruit the hero in a tavern.
local function leader(r: api.NeutralLeaderResult, guaranteed: boolean)
    r.lead = api.draw(0,3) == 0 or guaranteed
end

return table.freeze({leader=leader, bonus=bonus, selectStacks=selectStacks, wild=wild, commander=commander, removeBuffCasts=removeBuffCasts,
    specific=specific, guardDay=guardDay, enter=enter, guardRank=guardRank})
