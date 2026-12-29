--!strict
-- WoG 69. Assign colours before committing the new alliances as one change.
local api = require("./api")

local function alliances(e: api.Alliances, r: api.AlliancesResult)
    local active, remaining, used = 0, 0, 0
    local teams: {[number]: boolean} = {}
    for i = 0,7 do
        if e.active[i] then
            active += 1
            local t = e.teams[i]
            if t < 0 then remaining += 1
            elseif t >= e.count then return
            elseif not teams[t] then used += 1; teams[t] = true end
        end
    end
    if active < 2 then return end
    if e.count == 0 then
        r.action, r.total = "ask", active
        r.prompt = "Play with the map's original alliances or choose new teams?"
        return
    end
    if e.count > active or e.count < 2 or e.count > used + remaining then return end
    if e.player >= 0 then
        if not e.active[e.player] or e.teams[e.player] >= 0 then return end
        r.action, r.prompt = "assign", "Choose a team for"
        for t = 0,e.count-1 do
            r.possible[t] = remaining > e.count - used or not teams[t]
        end
    elseif remaining == 0 then
        r.action, r.total = "accept", e.count
        r.prompt = "Play with these alliances?"
        local unused = e.count
        for i = 0,7 do
            if e.active[i] then r.teams[i] = e.teams[i]
            else r.teams[i] = unused; unused += 1 end
        end
    end
end

return {onAlliances = alliances}
