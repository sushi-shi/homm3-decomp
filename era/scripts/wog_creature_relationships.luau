--!strict
-- WoG 47. Resolve hatreds in order, then let compatible stacks train.
local api = require("./api")
local names = require("./visits").unit

local enemies = {
    {{12,13,150},{54,55,153}}, {{41,152},{83,155}}, {{36,37},{52,53}},
    {{88,89,140},{18,19,20,21}}, {{118,119},{42,43}}, {{26,27,151},{68,69,154}},
    {{135},{102,103}}, {{10,11},{66,67}}
}
local friends = {
    {{34,35,136},{8,9,169}}, {{2,3,137,170,171},{18,19,137,170,171}},
    {{4,5,130,131,158},{92,93,130,131,158}}, {{52,53,164},{114,129,164}}
}

local function battle(e: api.CompanyRelations, r: api.CompanyRelationsResult, pair: {{number}},
                      roll: number, report: {string})
    local hit, stacks = {0,0}, {0,0}
    local side: {[number]: number} = {}
    for i = 0,6 do
        if r.counts[i] <= 0 then continue end
        for k = 1,2 do
            if table.find(pair[k],r.units[i]) then
                hit[k] += e.troops[i].hp*r.counts[i]
                stacks[k] += 1
                side[i] = k
            end
        end
    end
    if hit[1] == 0 or hit[2] == 0 then return end
    local modifier = 1-math.min(0,e.morale)
    if roll > (14-2*e.diplomacy)*modifier then
        if roll <= 14*modifier then table.insert(report,"Diplomacy prevented a brawl.") end
        return
    end
    local percent = 10-e.luck
    local remaining = {hit[2]*percent//100, hit[1]*percent//100}
    local carry = {0,0}
    for i = 0,6 do
        local k = side[i]
        if not k then continue end
        local hp = e.troops[i].hp
        local damage = if stacks[k] == 1 then remaining[k]
            else math.floor(hp*r.counts[i]*percent*hit[3-k]/(100*hit[k]))
        damage -= carry[k]
        local killed = math.clamp(math.ceil(damage/hp),0,r.counts[i])
        if killed > 0 then
            table.insert(report,"Lost " .. tostring(killed) .. " " .. (names[r.units[i]] or "creatures"))
            r.counts[i] -= killed
            if r.counts[i] == 0 then r.units[i] = -1 end
        end
        carry[k] = if damage < 0 then -damage else (-damage)%hp
        remaining[k] -= hp*killed
        stacks[k] -= 1
    end
end

local function train(e: api.CompanyRelations, r: api.CompanyRelationsResult, pair: {{number}},
                     index: number, report: {string})
    local hit, base = {0,0},{0,0}
    for i = 0,6 do
        for k = 1,2 do
            local hp = e.troops[i].hp*r.counts[i]
            if table.find(pair[k],r.units[i]) then hit[k] += hp end
            if pair[k][1] == r.units[i] then base[k] += hp end
        end
    end
    if hit[1] == 0 or hit[2] == 0 then return end
    for k = 1,2 do
        if base[k] < 1 then continue end
        local chance = math.clamp(hit[3-k]*5//base[k],1,25)
        if e.rolls[index+k] > chance then continue end
        for i = 0,6 do
            if r.units[i] == pair[k][1] then
                r.units[i] = pair[k][2]
                table.insert(report,"Training upgraded " .. (names[pair[k][1]] or "troops") .. " to " ..
                    (names[pair[k][2]] or "veterans"))
            end
        end
    end
end

local function relations(e: api.CompanyRelations, r: api.CompanyRelationsResult)
    local report: {string} = {}
    for i = 0,6 do r.units[i],r.counts[i] = e.troops[i].unit,e.troops[i].count end
    for n,pair in enemies do battle(e,r,pair,e.rolls[n-1],report) end
    for n,pair in friends do train(e,r,pair,5+2*n,report) end
    r.report = string.sub(table.concat(report,"\n"),1,518)
end

return {onCompanyRelations=relations}
