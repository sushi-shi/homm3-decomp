--!strict
--@option 765
-- ERA Scripts 765. Capture percentages come from the five INI rows.
local api = require("./api")
local say = require("./text_es765").say
local ratios = { 100, 80, 60, 40, 20 }

local share = require("./economy").share

local function loot(e: api.TownClaim, r: api.TownClaimResult)
    if e.former.player < 0 or e.incoming.player < 0 or e.former.player == e.incoming.player
        or e.allied or e.gift or e.recapture or e.tyrant then return end
    local total = 0
    for i = 0, 3 do total += e.halls[i] * (i + 1) end
    if total < e.hall then return end
    local percent = share(e.hall, 100, total)
    if e.human then percent = share(percent, ratios[e.difficulty + 1], 100) end
    local taken = false
    for i = 0, 7 do
        local amount = share(e.former.resources[i], percent, 100)
        if e.incoming.resources[i] > 2147483647 - amount then return end
        taken = taken or amount > 0
    end
    if not taken then return end
    r.transfer.enabled = true
    r.transfer.to = e.incoming.player
    for i = 0, 7 do r.transfer.amount[i] = share(e.former.resources[i], percent, 100) end
    if e.human and e.visible then r.message = say("es.765.dlg", {town = e.name}) end
end

return { onTownClaim = loot }
