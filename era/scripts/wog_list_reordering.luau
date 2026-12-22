--!strict
-- WoG Scripts 244. Alt swaps with the absolute first entry, Shift with the first visible one.
local api = require("./api")

local function move(e: api.Reorder, r: api.ReorderResult)
    if e.selected <= e.first then return end
    if e.alt then
        r.swapWith = 0
    elseif e.shift then
        r.swapWith = e.first
    end
end

return { onReorder = move }
