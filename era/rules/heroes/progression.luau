--!strict
local G = require("../api/game")
local Id = require("../api/ids")

-- Reaching a milestone and choosing the new path are separate decisions.
export type Career = "junior" | "eligible" | "seer" | "warden"
export type Path = "seer" | "warden"
local function threshold(q: G.Gain, career: Career): G.Step<Career, G.Advance>?
    if career ~= "junior" or q.before >= 30 or q.after < 30 then return nil end
    return {save = "eligible"}
end

local function promote(q: G.Use<Path>, career: Career): G.Step<Career, G.World>?
    if career ~= "eligible" then return nil end
    return {save = q.choice}
end

local function train(a: G.Action): G.Step<Career, G.After>?
    if a.kills == 0 then return nil end
    return {effects = {{op = "advance", id = "credit", amount = a.kills}}}
end

local function vision(f: G.Field, career: Career): G.Step<Career, G.Opening>?
    if career ~= "seer" or f.round ~= 1 then return nil end
    return {effects = {{op = "act", id = "bolt"}}}
end

local function protection(_: G.Value, career: Career): G.Term?
    if career ~= "warden" then return nil end
    return {op = "scale", n = 5000}
end

-- The four-credit encounter limit is a property of the track.
local officer: G.Rule<Career, Path> = {
    initial = "junior", acted = train, gain = threshold, use = promote,
    round = vision, value = protection,
}

local function armor(q: G.Gain): G.Step<nil, G.Advance>?
    local count = q.after // 5 - q.before // 5
    if count <= 0 then return nil end
    local stats: {Id.Track} = {"attack", "defense", "power", "knowledge"}
    local effects: {G.Advance} = {}
    for i, id in ipairs(stats) do effects[i] = {op = "advance", id = id, amount = count} end
    return {effects = effects}
end
local suit: G.Rule = {initial = nil, gain = armor}
return table.freeze({officer = officer, suit = suit})
