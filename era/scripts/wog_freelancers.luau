--!strict
-- WoG 21. Six different companies advertise at all guilds each week.
local api = require("./api")

local function contracts(e: api.Contracts, r: api.ContractsResult)
    local pool = {}
    for unit=0,196 do
        if e.units[unit] and not (unit>=145 and unit<=149 or unit>=160 and unit<=163
            or unit>=174 and unit<=191 or unit==122 or unit==124 or unit==126 or unit==128) then
            table.insert(pool,unit)
        end
    end
    for i=0,5 do
        if #pool==0 then break end
        local n = 1+e.roll[i]%#pool
        r.offers[i] = pool[n]
        pool[n] = pool[#pool]
        table.remove(pool)
    end
end

local function hire(e: api.Freelancers, r: api.FreelancersResult)
    r.count = math.clamp((7-e.tier)^2*e.day//2,1,4095)
    r.cost = r.count*e.price//25
    r.delay = 2
end

local function pursue(e: api.Pursuit, r: api.PursuitResult)
    if not e.active then r.action = "release"
    elseif e.allied then r.action = "dismiss"
    elseif e.remaining>0 then r.action = "stay"
    elseif e.reached then r.action = "attack"
    else r.action = "move" end
end

return {onContracts=contracts,onFreelancers=hire,onPursuit=pursue}
