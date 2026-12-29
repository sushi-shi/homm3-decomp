--!strict
-- WoG 206. Select distinct original slots before rolling for each one.
local api = require("./api")

local function deploy(e: api.LuckyRanks,r: api.LuckyRanksResult)
    local pool: {number} = {}
    for i=0,6 do
        if e.live[i] then table.insert(pool,i) end
    end
    for i=0,math.min(#pool,e.luck)-1 do
        local id=1+e.pick[i]%#pool
        if e.roll[i]<=e.luck*10 then r.fortune[pool[id]]=true end
        table.remove(pool,id)
    end
end

return {onLuckyRanks=deploy}
