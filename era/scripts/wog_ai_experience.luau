--!strict
--@setting 2
-- WoG 229. Hero experience in a completed AI turn also trains that
-- player's armies and town garrisons. The basic preset is exceptional.
local api = require("./api")

local function rate(e: api.ExperienceRate,r: api.ExperienceRateResult,setting: number)
    local tier=math.clamp(setting,1,6)
    local multiplier=(tier-1)*100
    local town=if tier==2 then 10 else math.max(0,(tier-2)*25)
    local base=if tier==2 then 50 else math.max(0,(tier-2)*100)
    if setting==7 then
        multiplier,town,base=e.rates.army,e.rates.garrison,e.rates.base
    end
    local value=if e.human then e.earned*(if setting==7 then e.rates.human else 100)//100
        elseif e.town then e.earned*town//100 else (e.earned+base)*multiplier//100
    r.value=math.min(2147483647,value)
end

return {onExperienceRate=rate}
