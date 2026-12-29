--!strict
--@script 13
--@option 65
-- WoG 65. The computer may use the gate even when unable to pay the whole toll.
local api = require("./api")
local ids = require("./ids")
local say = require("./text_wog_13").say

-- Lines 18 to 43
local function visit(e: api.AdventureUse, r: api.AdventureUseResult)
    local v = e.offer.visit
    if v.object ~= ids.object.monolithTwoWay then return end
    local gold = v.wallet.resources[ids.resource.gold]
    local price = v.week * (if v.human then 100 else 50)
    if v.human then
        r.pictures[0].kind = ids.resource.gold
        r.pictures[0].id = price
        if gold < price then
            r.mode = "refuse"
            r.text = say("wog.65.no_gold")
            return
        end
        r.mode = "confirm"
        r.text = say("wog.65.question")
    else
        r.mode = "give"
        price = math.min(math.max(0, gold), price)
    end
    r.pick = 1
    local option = r.options[0]
    option.id = 1
    option.change.payment.change[ids.resource.gold] = -price
    option.proceed = true
end

return { onAdventureUse = visit }
