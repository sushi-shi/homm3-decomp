--!strict
--@number 9
local api = require("./api")
local ids = require("./ids")
local stock = ids.resource

local function hire(e: api.Turn, r: api.TurnResult)
    if e.phase ~= "ready" or not e.first or e.player ~= 0 then return end
    if e.subject == "summary" then
        r.walk = "heroes"
        return
    end
    assert(e.hero.id == 0 or e.hero.id == 2)
    if e.hero.id == 0 then
        assert(e.hero.level == 4 and e.hero.skills[22] == 3)
        assert(e.army[0].unit == ids.creature.pikeman)
        if e.memory[0] == 0 then
            assert(e.wallet.resources[stock.gold] == 16 and e.army[0].count == 4)
            r.payment.change[stock.gold] = -16
            r.payment.change[stock.wood] = -2
            r.payment.change[stock.mithril] = -2
            r.army[0].count = 3
            r.memory[0].write, r.memory[0].value = true, 31
        else
            -- The first hire and the review both survived a reload.
            assert(e.memory[0] == 31 and e.army[0].count == 8)
            r.payment.change[stock.ore] = 1
        end
    elseif e.memory[0] == 0 then
        -- The garrison has a higher ID, so the first hero has already paid.
        assert(e.wallet.resources[stock.gold] == 0 and e.army[0].count == 12)
        r.army[0].count = 1
        r.memory[0].write, r.memory[0].value = true, 39
    end
end

return { onTurn = api.at(1500, hire) }
