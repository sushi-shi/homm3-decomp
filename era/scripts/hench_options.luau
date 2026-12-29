--!strict
--@library
-- Enhanced Henchmen 1000 and the English 2.306 settings.
local api = require("./api")
local spellMax = 100

local function configure(s: api.MutableHenchSettings, enhanced: boolean)
    s.enhanced = enhanced
    s.minimum,s.maximum,s.base,s.random = 0,1000,6,4
    s.level,s.daily,s.ai = 10,1,100
    s.loss = if enhanced then 0 else 100
    if enhanced then
        s.battlePercent,s.perLevel = 5,0
        s.ranks,s.banners,s.free = true,true,false
        s.magic,s.extra = math.min(spellMax,10),math.min(spellMax,30)
        s.returnUnit,s.scaled,s.campaign = true,true,true
        s.guards,s.revive = true,false
    end
end
return table.freeze({configure=configure,spellMax=spellMax})
