--!strict
-- ERA Scripts 760
local api = require("./api")
local merits = require("./merits")
local format = require("./messages").format

local function rank(progress: number, interval: number): number
    if interval < 20000 then return math.min(9, progress // interval) end
    local level = 0
    while progress >= interval and level < 9 do
        level += 1
        interval *= 2
    end
    return level
end

local function achievement(e: api.Achievement, r: api.AchievementResult)
    local rule = merits[e.kind]
    local interval = rule.interval
    local before = rank(e.progress, interval)
    local cap = if interval == 20000 then interval * 256 else interval * 9
    r.progress = math.clamp(e.progress + e.gain, 0, cap)
    r.rank = rank(r.progress, interval)
    r.increase = r.rank > before
    local active = if before > 0 and not e.human then math.min(9, before + e.difficulty) else before
    r.effect = active * rule.effect
    if e.kind == "collector" then
        r.extra = r.effect // 100 + (if e.roll < r.effect % 100 then 1 else 0)
    elseif e.kind == "ruffian" or e.kind == "inquisitor" or e.kind == "punisher" then
        if not e.human then r.effect = 0 end
    elseif e.kind == "witcher" or e.kind == "invader" or e.kind == "defender"
        or e.kind == "slayer" or e.kind == "scholar" then
        r.trigger = e.roll < r.effect
    end
    if e.detail or r.increase or e.gain < 0 then
        local fields = {HeroName=e.hero, Rang=r.rank, Effect=r.rank * rule.effect}
        r.title = rule.name .. " [" .. tostring(r.rank) .. "]"
        if e.detail then
            local progress = if r.rank == 9 then "Highest rank" else
                tostring(r.progress) .. "/" .. tostring(if interval == 20000 then interval * 2^r.rank else interval * (r.rank+1))
            r.message = "{" .. r.title .. "}\n\n" .. rule.goal .. "\n" .. progress .. "\n\n" .. format(rule.bonus, fields)
        elseif r.increase then
            r.message = format(rule.award, fields)
        else
            r.message = e.hero .. " lost a rank of " .. rule.name .. "."
        end
    end
end
return {onAchievement=achievement}
