--!strict
--@library
local api = require("./api")

-- Floor each share at the point where it enters the ledger. Resource
-- amounts are signed 32-bit quantities and the multipliers are small
-- percentages or rank totals. Their products fit exactly in a number.
local function share(amount: number, numerator: number, divisor: number): number
    return math.max(0, amount) * numerator // divisor
end

-- Bound the product before multiplication. A larger payroll cannot fit
-- and a multiplication by a full army count could lose precision.
local function wages(count: number, value: number, factor: number, remaining: number): number?
    local perUnit = value * factor
    if perUnit == 0 then return 0 end
    if count > ((remaining + 1) * 50 - 1) // perUnit then return nil end
    return count * perUnit // 50
end

-- A flat increase after the percentage step can fill the remaining
-- headroom. Attribute only the difference the hero can still earn.
local function income(r: api.TownIncomeResult, amount: number)
    local total = r.total + amount
    r.contribution = math.max(0, r.contribution - math.max(0, total - 2147483647))
    r.total = math.min(2147483647, total)
end

return table.freeze({ share = share, wages = wages, income = income })
