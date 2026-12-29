--!strict
local G = require("../api/game")
local Id = require("../api/ids")

local function armor(q: G.Gain): G.Step<nil, G.Advance>?
    local count = q.after // 5 - q.before // 5
    if count <= 0 then return nil end
    local stats: {Id.Track} = {"attack", "defense", "power", "knowledge"}
    local effects: {G.Advance} = {}
    for i, id in ipairs(stats) do effects[i] = {op = "advance", id = id, amount = count} end
    return {effects = effects}
end
local suit: G.Rule = {initial = nil, gain = armor}
return table.freeze({suit = suit})
