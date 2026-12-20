--!strict
--@setting 100
-- WoG 191. One resource choice per hero. Eight means the weekly rotation.
local api = require("./api")
local function income(e: api.Estates, r: api.EstatesResult, percent: number)
    if e.level < 1 or e.rank == 0 then return end
    local maxGold = if e.specialist then 5000 else 2000
    local scaled = (e.experience * math.clamp(percent, 0, 100000)) % 4294967296
    local bonus = if scaled >= 2147483648 then maxGold else scaled // 100000 // 2 ^ (3-e.rank)
    r.extra += math.min(maxGold, bonus) + (if e.choice == 14 then 350 else 0)
end

local function payout(e: api.EstatePayout, r: api.EstatePayoutResult)
    if e.rank == 0 then return end
    local choice = e.choice
    if choice == 0 and e.level < 10 then choice = 1 + e.roll % 6 end
    if choice < 8 and e.specialist then choice += 8 end
    if choice < 8 and e.level >= 10 then choice = if e.rank == 3 and e.mithril then 15 else 8 end
    r.choice = choice
    r.selectable = e.rank == 3 and choice >= 8
    local resource = if choice == 8 then e.weekday elseif choice < 8 then choice else choice-8
    if choice == 15 and e.roll > math.max(1, e.luck) then resource = e.weekday end
    if resource == 1 then r.bonuses[0], r.bonuses[2] = 1, 1
    elseif resource == 2 then r.bonuses[1] = 1
    elseif resource >= 3 and resource < 6 then r.bonuses[resource] = 1
    elseif resource == 7 and e.mithril then r.bonuses[7] = 1
    elseif choice ~= 14 then r.bonuses[6] = 350 end
end

local function setup(_: api.FactionSetup, r: api.FactionSetupResult)
    r.options.estatesII = true
end
return {onFactionSetup=setup, onEstates=income, onEstatePayout=payout}
