--!strict
--@setting 1
-- Commanders can start with the hero or join at an owned town for 1,000 gold.
-- Set 0 for hired commanders. Set 6 for six skill slots and automatic recruitment.
local api = require("./api")
local data = require("./commander_data")
local c = require("./commander")

local function rules(_: api.CommanderRules, r: api.CommanderRulesResult, mode: number)
    r.starts = mode ~= 0
    if mode == 6 then r.limit = 6 end
end

local function visit(e: api.CommanderVisit, r: api.CommanderVisitResult)
    local n = e.npc
    if e.kind == "create" then
        c.begin(r.npc,e.faction,e.enhanced)
        r.action = "accept"
    elseif e.kind == "town" and e.town >= 0 then
        if n.status == "absent" then
            local faction = if e.enhanced then e.town else e.faction
            if e.select and e.human and e.choice < 0 then
                r.action,r.prompt = "choose","Choose your commander's class or use the standard class."
                return
            end
            if e.choice >= 0 and e.choice < 9 then faction = e.choice end
            c.begin(r.npc,faction,e.enhanced)
            r.action,r.amount,r.payment = "pay",1000,6
            r.prompt = "Hire a " .. c.classes[faction+1] .. " for 1,000 gold?"
        elseif n.status == "dead" then
            local requirement = math.min(n.level//10,3)
            if e.mage < requirement then
                r.notice = "Raising this Commander requires Mage Guild level " .. tostring(requirement) .. "."
                return
            end
            r.action,r.amount,r.payment = "pay",(n.level^2+n.level%2)*50,6
            r.prompt = "Revive the Commander for " .. tostring(r.amount) .. " gold?"
            r.npc.status = "alive"
        end
    elseif e.kind == "afterBattle" and n.status == "alive" then
        r.action = "accept"
        if not e.alive and not c.gear(n,149) then
            r.npc.status = "dead"
            for i = 0,5 do r.npc.battles[i] = 0 end
        elseif e.alive then
            for i = 0,5 do
                if n.equipment[i]>=0 then r.npc.battles[i] = math.min(10000,n.battles[i]+1) end
            end
        end
    end
end

local function level(e: api.CommanderLevel, r: api.CommanderLevelResult)
    local n = e.npc
    if n.status ~= "alive" then return end
    local xp = if n.faction==0 then e.earned*3//2 else e.earned
    r.npc.experience = math.min(2147483647,n.experience+xp)
    if n.level>=74 or r.npc.experience < data.levels[n.level+2] then return end
    local options: {number} = {}
    local many = c.count(n,1)
    local total = 0
    local weights = data.weights[e.archetype+1]
    for i = 0,5 do
        local rank = n.skills[i]
        if (rank == 0 and many<e.limit) or (rank>=1 and rank<4 and many>rank)
            or (rank==4 and c.count(n,2)>=4) then
            table.insert(options,i)
            total += weights[i+1]
        end
    end
    local special = -1
    for i,duo in c.pairs do
        if n.skills[duo[1]]>=4 and n.skills[duo[2]]>=4 and not c.has(n.abilities,i-1) then
            special = i-1
            table.insert(options,special+6)
            break
        end
    end
    if e.human and e.choice < 0 and #options>0 then
        r.prompt = string.format("Your %s reached level %d. Choose an improvement.",c.classes[n.faction+1],n.level+2)
        for i,k in options do
            r.options[i-1] = if k < 6 then c.skills[k+1] .. " " .. tostring(n.skills[k]+1)
                else c.ability(k-6,false)
        end
        return
    end
    local chosen = -1
    if e.human and e.choice >= 0 then chosen = options[e.choice+1] or -1
    elseif special >= 0 then chosen = special+6
    elseif total > 0 then
        local roll = e.roll%total
        for _,id in options do
            roll -= weights[id+1]
            if roll < 0 then chosen = id; break end
        end
    end
    if chosen >= 6 then r.npc.abilities = bit32.bor(n.abilities,bit32.lshift(1,chosen-6))
    elseif chosen >= 0 then r.npc.skills[chosen] += 1 end
    r.npc.level += 1
    r.remaining = r.npc.level<74 and r.npc.experience>=data.levels[r.npc.level+2]
end

local bonuses = {{2,5,9,15,25},{4,10,18,30,50},{10,25,45,70,100},{10,25,45,70,100},
                 {1,3,6,14,29},{1,2,3,4,6},{5,15,35,60,90}}
local spells = {37,27,44,29,39,43,46,53,58}

local function stats(e: api.CommanderStats, r: api.CommanderStatsResult)
    local n,f = e.npc,e.npc.faction
    local s,flags = n.skills,n.abilities
    local values = {5,5,40+n.level*20,12+n.level*4,1,4,5}
    local ring = c.gear(n,155)
    for i = 1,7 do
        local skill = s[if i==7 then 4 else i-1]
        local extra = bonuses[i][skill] or 0
        if ring and skill<=2 then extra += bonuses[i][2] end
        if i==3 or i==4 then values[i] += values[i]*extra//100
        else values[i] += extra end
    end
    if e.enhanced then
        for i,base in {5+n.level//2,5+n.level//2,30+15*n.level,10+5*n.level} do
            local bonus = s[i-1]*25
            if ring and s[i-1]<2 then bonus += 75 end
            values[i] = base + base*bonus//100
        end
        values[5] = if f==4 or f==8 then 1+s[4] else 3+3*s[4]
        values[6] += 1
        values[7] = s[4]*10
    end
    for i = 0,5 do
        local id,t = n.equipment[i],n.battles[i]
        if id==146 then values[1] += 5+t//6
        elseif id==147 then values[3] += values[3]*(12+t)//100
        elseif id==148 then values[4] += values[4]*(12+t)//100
        elseif id==150 then values[5] += 1+t//10
        elseif id==151 then values[6] += 1+t//10
        elseif id==154 then values[2] += 5+t//6 end
    end
    if f==7 then
        values[1] += e.heroAttack//2
        values[2] += e.heroDefense//2
    end
    r.attack,r.defense = math.min(1000,values[1]),math.min(1000,values[2])
    r.hp,r.high = math.min(1000000,values[3]),math.min(1000000,values[4])
    r.low = if c.has(flags,2) then r.high else r.high//2
    if r.power <= 0 then r.power = values[5] end
    if r.spell < 0 then r.spell = spells[f+1] end
    r.speed,r.resistance,r.casts = math.min(99,values[6]),math.min(100,values[7]),s[4]+1
    r.halveDefense,r.fear,r.freeAttack = c.has(flags,0),c.has(flags,1),c.has(flags,3)
    r.ranged,r.unlimited,r.adjacent = c.has(flags,4),c.has(flags,5),c.has(flags,6)
    r.shield,r.block,r.twice = c.has(flags,7),if c.has(flags,8) then 30 else 0,c.has(flags,9)
    r.paralyze,r.regeneration,r.deathStare = if c.has(flags,10) then 50 else 0,c.has(flags,11),c.has(flags,12)
    r.charge,r.flight,r.breath = c.has(flags,13),c.has(flags,14),c.gear(n,153)
    r.undead = f==4
    local abilities: {string} = {}
    for i=0,14 do if c.has(flags,i) then table.insert(abilities,c.ability(i,e.enhanced)) end end
    r.title = c.classes[f+1]
    r.description = string.format("{%s   Level %d}\nExperience %d\nAttack %d   Defense %d   Health %d\nDamage %d-%d   Speed %d\nPower %d   Resistance %d%%\n%s",
        r.title,n.level+1,n.experience,r.attack,r.defense,r.hp,r.low,r.high,r.speed,r.power,r.resistance,table.concat(abilities,", "))
end

return {onCommanderRules=rules,onCommanderVisit=visit,onCommanderLevel=level,onCommanderStats=stats}
