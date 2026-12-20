--!strict
-- ERA Scripts 736. Fight value is measured across the opposing army.
-- Its change includes breath, splash and returned attacks.
local api = require("./api")
local ranks = {1000, 2000, 3200, 4600, 6200, 8000, 10000, 12200, 14700, 17500}
local reserve = {12250, 21000, 26250, 28000, 26250, 21000, 12250, 14700}

local function battle(e: api.BattleExperience, r: api.BattleExperienceResult)
    local id = e.creature
    local advanced = (132 <= id and id <= 135) or (150 <= id and id <= 158)
        or (160 <= id and id <= 163) or id == 196
    local tier = if advanced then 8 else e.tier
    local limit = if advanced then 147000 else tier * 17500
    r.maximum = limit + reserve[tier]
    local value = e.defeated * 20
    if e.banner == 5 then value = value * 3 // 2 end
    if not e.human then value *= (1 + e.difficulty) end
    if id == 56 or id == 57 or (e.halfSeventh and e.tier >= 7) then value //= 2 end
    local divisor = if e.elite then 8 else e.tier
    local gain = if e.troops > 0 then value // divisor // e.troops else 0
    r.experience = math.min(r.maximum, e.experience + gain)
    r.rank, r.nextRank = 0, r.maximum
    for i, step in ranks do
        local threshold = step * limit // 17500
        if r.experience < threshold then
            r.nextRank = threshold
            break
        end
        r.rank = i
    end
    if r.experience == r.maximum then r.rank = 11 end
end
return { onBattleExperience = battle }
