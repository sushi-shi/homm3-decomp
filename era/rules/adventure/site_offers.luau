--!strict
local E = require("../api/events")
local G = require("../api/game")

local function picture(p: E.Picture, kind: number, id: number)
    p.kind = kind
    p.id = id
end

local function offer(r: E.AdventureUseResult, mode: "give" | "confirm" | "choose"): E.AdventureChange
    r.mode = mode
    r.pick = 1
    r.options[0].id = 1
    return r.options[0].change
end

-- Either choice consumes the same cache. Leaving the dialog consumes neither.
local function prizes(r: E.AdventureUseResult, preferred: number)
    offer(r, "choose").mark = "cache"
    r.options[1].id = 2
    r.options[1].change.mark = "cache"
    r.pick = preferred
end

local function troops(unit: number, count: number): string
    return tostring(count) .. " " .. G.name(if count == 1 then "unit" else "units", unit)
end

local function gcd(a: number, b: number): number
    while b ~= 0 do
        a, b = b, a % b
    end
    return a
end

-- Use the smallest die that represents the odds exactly. The size of
-- each die matters for reproducing the map's seeded draw sequence.
local function percentile(first: number, second: number?): number
    local step = gcd(10000, gcd(first, second or 0))
    return step * G.roll(1, 10000 // step)
end

return table.freeze({
    picture = picture, offer = offer, prizes = prizes, troops = troops, percentile = percentile,
    artifact = 8, spell = 9, experience = 17, skill = 20, unit = 21, attack = 31, mana = 35,
})
