--!strict
-- ERA Scripts 881. Keep fractional Scholar credits in hundredths across saves.
local api = require("./api")
local text = require("./english").es881
local credits = { 100, 125, 150, 200 }

local function level(e: api.LevelUp, r: api.LevelUpResult)
    if e.human then r.credit = credits[e.scholar + 1] end
end

local function spend(e: api.SpendPrimary, r: api.SpendPrimaryResult)
    r.amount = math.clamp(e.credit // 100, 0, 99)
    if r.amount == 0 then
        r.prompt = text.noPoint
    else
        local remaining = string.gsub(text.avail, "@points@", tostring(r.amount))
        r.prompt = text.ask1 .. " " .. remaining
        r.title = text.ask2
    end
end

return { onLevelUp = level, onSpendPrimary = spend }
