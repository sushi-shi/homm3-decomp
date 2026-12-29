--!strict
local E = require("../api/events")
local Site = require("./landmark_sites")

-- Merge into an existing stack or an earlier group of this order before
-- occupying a new slot. A merchant can check a gift with no pending order.
local function recruit(e: E.Visit, r: E.VisitResult?, unit: number, count: number): boolean
    if unit < 0 or unit >= #e.costs or e.costs[unit] < 0 or count <= 0 then return false end
    local empty: number? = nil
    for i = 0, #e.troops - 1 do
        local troop = e.troops[i]
        local order = if r then r.stacks[i] else nil
        local current = if order and order.kind == "recruit" then order.unit else troop.unit
        local pending = if order then order.count else 0
        if current == unit and troop.count + pending + count <= Site.maxInt then
            if order then
                if troop.count ~= 0 then order.kind = "adjust" end
                order.count += count
            end
            return true
        end
        if not empty and troop.count == 0 and (not order or order.kind == "unchanged") then
            empty = i
        end
    end
    if not empty then return false end
    if r then
        local order = r.stacks[empty]
        order.kind = "recruit"
        order.unit = unit
        order.count = count
    end
    return true
end

return table.freeze({recruit = recruit})
