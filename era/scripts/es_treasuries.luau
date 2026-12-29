--!strict
-- ERA Scripts 765. Capture percentages come from the five INI rows.
local api = require("./api")
local text = require("./english").es765
local ratios = { 100, 80, 60, 40, 20 }

local function loot(e: api.Treasury, r: api.TreasuryResult)
    if e.total < e.shares then return end
    local percent = e.shares * 100 // e.total
    if e.human then percent = percent * ratios[e.difficulty + 1] // 100 end
    for resource = 0, 7 do
        r.take[resource] = math.max(0, e.assets[resource]) * percent // 100
    end
    r.message = text.dlg
end

return { onTreasury = loot }
