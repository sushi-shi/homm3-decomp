--!strict
--@library
-- WoG's rank thresholds and limits are the same whether experience
-- stays on for the map or script 21 enables it for a single battle.
local api = require("./api")
local ranks = {1000, 2000, 3200, 4600, 6200, 8000, 10000, 12200, 14700, 17500}
local reserve = {12250, 21000, 26250, 28000, 26250, 21000, 12250, 14700}
-- The most a stack can gain from one battle of its hero, in percent of rank ten.
local portion = {50, 45, 40, 35, 30, 25, 20, 20}

local function position(steps: {read [number]: number}, experience: number): number
    -- A tavern share can occupy all 32 bits of the saved word.
    if experience < 0 then return 10 end
    for i = 1, 10 do
        if experience < steps[i] then return i - 1 end
    end
    -- Eleven denotes the exact reserve limit, never an ability column.
    return if experience == steps[11] then 11 else 10
end

local function profile(e: api.StackProfile, r: api.MutableStackProfileResult)
    local id = e.creature
    local advanced = (132 <= id and id <= 135) or (150 <= id and id <= 158)
        or (160 <= id and id <= 163) or id == 196
    local tier = if e.metamorphTier > 0 then e.metamorphTier elseif advanced then 8 else e.tier
    local limit = if tier == 8 then 147000 else tier * 17500
    r.steps[0] = 0
    for i, step in ranks do r.steps[i] = step * limit // 17500 end
    r.steps[11] = limit + reserve[tier]
    r.rank = position(r.steps, e.experience)
    r.single = limit * portion[tier] // 100
    r.share = if id == 56 or id == 57 or (e.halfSeventh and e.tier >= 7) then 50 else 100
end

-- A stack editor may preserve progress within the rank (HE:C0 shift)
-- or request the exact threshold of a relative rank (TrainerX offset).
local function training(e: api.StackTraining, r: api.StackTrainingResult)
    local p, mode = e.profile, e.mode
    local steps = p.steps
    local maximum, value = steps[11], e.value
    local points = if e.experience < 0 then e.experience + 4294967296 else e.experience
    if mode == "set" then
        points = value
    elseif mode == "rank" or mode == "offset" then
        local target = math.clamp(value + (if mode == "offset" then p.rank else 0), 0, 11)
        r.changedRank = target ~= p.rank
        points = steps[target]
    elseif mode == "shift" then
        local rank = math.min(10, p.rank)
        local target = rank + value
        if target < 0 then points = 0
        elseif target > 10 then points = maximum
        else
            local last = if target == 10 then maximum else steps[target + 1] - 1
            points = math.min(last, steps[target] + points - steps[rank])
        end
    elseif mode == "hero" then
        -- The learning banner applies after the limit for an ordinary battle.
        local gain = math.min(p.single, value * e.rate * p.share // 10000)
        points += gain + (if e.banner == 5 then gain // 2 else 0)
    elseif mode == "drill" then
        points += math.min(value, p.single)
    elseif mode == "grant" then
        if value > 0 then points += value end
    else
        points += value
    end
    r.experience = math.clamp(points, 0, maximum)
end

return {position=position, profile=profile, training=training}
