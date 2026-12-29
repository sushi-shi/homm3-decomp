--!strict
--@script 244
--@option everywhere 244
-- WoG Scripts 244. Alt swaps with the first entry of the whole list, Shift
-- moves the entry to the front and the others down by one.
local api = require("./api")

local function move(e: api.Reorder, r: api.ReorderResult)
    if e.selected <= e.first then return end
    if e.alt then
        r.action = "swap"
    elseif e.shift then
        r.action = "first"
    end
end

return { onReorder = move }
