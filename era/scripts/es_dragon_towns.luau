--!strict
--@option 757
-- ERA Scripts 757. Draw a name without replacement until all sixteen were used.
local api = require("./api")
local es = require("./es")
local say = require("./text_es757").say
local rare = {5,4,5,1,1,3,4,3,1}

local function rebuild(e: api.DragonTown, r: api.DragonTownResult)
    if e.towns >= 48 then
        r.message = say("es.757.dlg1") .. say("es.757.tooManyTowns")
        return
    end
    if not e.clear then
        r.message = say("es.757.dlg1") .. say("es.757.tooNarrow")
        return
    end
    for i = 0, 6 do
        r.price[i] = if i == 6 then 30000 elseif i == 0 or i == 2 then 30 elseif i == rare[e.faction+1] then 20 else 15
    end
    r.guild, r.fort = 3, 3
    r.build = es.enough(e.stock, r.price)
    r.message = say("es.757.dlg2") .. say(if r.build then "es.757.ask" else "es.757.notEnoughRes")
    if not e.accepted then return end
    local used = if e.used == 65535 then 0 else e.used
    local free: {number} = {}
    for i = 0, 15 do
        if not bit32.btest(used, 2^i) then table.insert(free, i) end
    end
    local pick = free[1 + api.draw(0, #free - 1)]
    r.name = say("es.757.name" .. pick)
    r.names = used + 2^pick
end
return { onDragonTown = rebuild }
