--!strict
-- The six choices are local to this pack. Neither class codes nor affinity masks cross the boundary.
local G = require("../api/game")
local Id = require("../api/ids")
local weights = require("./weights")
export type Path = "warrior" | "mage" | "adventurer" | "battlemage" | "hunter" | "druid"
export type Career = Path | "unchosen"
local paths: {[Career]: {number}} = {
    unchosen = {}, warrior = {1}, mage = {2}, adventurer = {3},
    battlemage = {1, 2}, hunter = {1, 3}, druid = {2, 3},
}

local function scores(h: G.Hero): {number}
    local badge = if (h.worn.badgeOfCourage or 0) > 0 then 1 else 0
    local totals = {badge, badge, badge}
    for _, skill in ipairs(Id.skills) do
        local rank = h.skills[skill]
        if not rank or rank <= 0 then continue end
        local row = weights[skill]
        for axis = 1, 3 do
            totals[axis] += row[axis]
            if rank >= 3 and row[4] == 2 ^ (axis - 1) then totals[axis] += 2 end
        end
    end
    return totals
end

local master, grand = 35, 58
local function choose(q: G.Use<Path>, chosen: Career): G.Step<Career, G.World>?
    if not q.hero or q.choice == chosen then return nil end
    local candidate = paths[q.choice]
    for _, axis in ipairs(paths[chosen]) do
        if not table.find(candidate, axis) then return nil end
    end
    local score = scores(q.hero)
    for _, axis in ipairs(candidate) do
        if score[axis] < master then return nil end
    end
    return {save = q.choice}
end

local function mastery(q: G.Value, chosen: Career): G.Term?
    if not q.hero then return nil end
    local score = scores(q.hero)
    local active, best = 0, 0
    for _, axis in ipairs(paths[chosen]) do
        if score[axis] >= master then
            best = math.max(best, score[axis])
            active += 1
        end
    end
    if active == 0 then return nil end
    return {op = "floor", n = if active == 1 and best >= grand then 5 else 4}
end
local career: G.Rule<Career, Path> = {initial = "unchosen", value = mastery, use = choose}
return career
