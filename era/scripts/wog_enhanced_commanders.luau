--!strict
--@setting 4
-- WoG 51. Option 253 permits a six-skill cap.
local api = require("./api")
local c = require("./commander")
local extra = {41,49,-1,43,-1,46,58,51,-1}

local function rules(_: api.CommanderRules, r: api.CommanderRulesResult, limit: number)
    r.enhanced = true
    if limit==6 then r.limit=6 end
end

local function visit(e: api.CommanderVisit,r: api.CommanderVisitResult)
    if e.kind ~= "stone" or e.npc.status ~= "alive" or e.stone < 7 or e.stone > 10 then return end
    r.action = "accept"
    r.notice = "The stone has nothing more to teach your Commander."
    if e.stone == 7 then
        local unlearned: {number} = {}
        for id=0,14 do if not c.has(e.npc.abilities,id) then table.insert(unlearned,id) end end
        if #unlearned==0 then return end
        local ability = unlearned[e.roll%#unlearned+1]
        r.npc.abilities = bit32.bor(e.npc.abilities,bit32.lshift(1,ability))
        r.notice = "The Opal grants " .. c.ability(ability,true) .. "."
    else
        local options = {{0,3},{1,2},{4,5}}
        local pair = options[e.stone-7]
        local a,b = pair[1],pair[2]
        local id = if e.npc.skills[a] > e.npc.skills[b] or (e.npc.skills[a]==e.npc.skills[b] and e.roll%100<50) then b else a
        if e.npc.skills[id] >= 5 or (e.npc.skills[id]==0 and c.count(e.npc,1)>=e.limit) then return end
        r.npc.skills[id] += 1
        r.notice = "The stone improves your Commander's " .. c.skills[id+1] .. "."
    end
end

local function summoner(rank: number, power: number): number
    local weight = if rank==0 then 1 else rank^rank
    local v = math.floor((power*weight+1)/(weight+1)+0.5)
    local result = 0
    while v/2 > 0.35 do
        result += 1
        v /= 2
    end
    return result
end

local function stats(e: api.CommanderStats,r: api.CommanderStatsResult)
    local f = e.npc.faction
    if f == 2 then r.spell = 48
    elseif f == 8 then
        r.spell = 66+e.roll%4
        r.power = summoner(e.npc.skills[4],1+e.npc.skills[4])
    end
    r.additional = extra[f+1]
end

return {onCommanderRules=rules,onCommanderVisit=visit,onCommanderStats=stats}
