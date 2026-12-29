--!strict
--@setting 2
-- 0 no refill, 1 end of turn and after neutral battles, 2 neutral battles.
local api = require("./api")
local conf = require("./ai_settings")
local function promotion(e:api.AIPromotion,r:api.AIPromotionResult)
    if conf.portal>=0 and e.level>=conf.portal then r.portal=true end
    if conf.fly>=0 and e.level>=conf.fly then r.fly=true end
end
local function treasury(e:api.AITreasury,r:api.AITreasuryResult)
    if e.phase~="begin" then return end
    for i=0,6 do
        local bonus=if i==6 then conf.gold elseif i==0 or i==2 then conf.income*2 else conf.income
        r.funds[i]=math.min(2147483647,r.funds[i]+bonus)
    end
end
return {onAIPromotion=promotion,onAITreasury=treasury}
