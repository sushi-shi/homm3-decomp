--!strict
--@setting 75
--@range 0 2147483647
--@option -
-- Weekly muster. The setting is the price in gold for one recruit.
local api = require("./api")
local changes = require("./changes")
local gold = require("./ids").resource.gold
local lastWeek = 0 -- cell in this module's private memory for each hero

local function muster(e: api.Turn, r: api.TurnResult, price: number)
    if e.phase ~= "ready" or e.weekday ~= 1 or e.week < 2 then return end
    if not changes.heroes(e, r) or e.memory[lastWeek] == e.week then return end

    for slot = 0, 6 do
        local stack = e.army[slot]
        if stack.living and stack.count < 2147483647 then
            if changes.pay(e.wallet, r.payment, gold, price) then
                changes.grow(stack, r.army[slot], 1)
                changes.remember(r.memory[lastWeek], e.week)
            end
            return
        end
    end
end

-- Resolve after the built-in weekly growth so recruits arrive at full price.
return { onTurn = api.at(2550, muster) }
