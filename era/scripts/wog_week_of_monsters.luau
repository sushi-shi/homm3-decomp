--!strict
--@setting 7
-- WoG 20 plus resource piles (1), stationary guards (2), camps (4),
-- wandering guards (8) and the option to disable Warlord's Banners (16).
local api = require("./api")
local util = require("./visits")
local c = require("./ids").creature

local function forecast(e: api.Forecast, r: api.ForecastResult)
    if e.grail then r.kind,r.subtype = "inferno", c.imp; return end
    if e.current == "monster" then
        r.kind,r.subtype = "resource", e.roll%7
        return
    end
    local player = e.current == "resource"
    r.kind = if player then "player" else "monster"
    if player and e.playerUnit >= 0 then r.subtype = e.playerUnit; return end
    local pool: {number} = {}
    local possible = if player then e.fallback else e.eligible
    for id = 0,196 do
        if possible[id] and (id ~= e.subtype or e.current ~= "player" and e.current ~= "monster") then
            table.insert(pool,id)
        end
    end
    if #pool == 0 then r.kind,r.subtype = "ordinary",-1; return end
    r.subtype = pool[e.roll%#pool+1]
end

local resources = {"Wood","Mercury","Ore","Sulfur","Crystal","Gems","Gold"}
local function benefits(e: api.WeekEffect, r: api.WeekEffectResult, setting: number)
    local scale = math.clamp((e.width-1)//36*2,1,12)
    if e.kind == "resource" then
        local name = resources[e.subtype+1]
        r.forecast = "Week of " .. name
        r.report = r.forecast .. ". All " .. name .. " mines produce twice as much."
        r.mines = true
        if bit32.btest(setting,1) then
            r.placements = scale*4
            if e.subtype == 0 or e.subtype == 2 then r.minimum,r.maximum = 6,10
            elseif e.subtype == 6 then r.minimum,r.maximum = 5,10
            else r.minimum,r.maximum = 3,6 end
        end
        return
    end
    if e.kind == "ordinary" then return end
    for i = 0,6 do
        if e.stats[i] > 0 then r.extra[i] = math.max(1,e.stats[i]//(if i == 6 then 2 else 3)) end
    end
    local name = if e.kind == "inferno" then "Imps and Familiars" else util.unit[e.subtype]
    r.forecast = "Week of the " .. name
    r.report = string.format("%s. Attack +%d, Defense +%d, Damage +%d to +%d, Health +%d, Speed +%d, Growth +%d.",
        r.forecast,r.extra[0],r.extra[1],r.extra[2],r.extra[3],r.extra[4],r.extra[5],r.extra[6])
    if e.danger or e.subtype == c.ghost then return end
    r.refugees = bit32.btest(setting,4)
    if bit32.btest(setting,10) then
        r.placements = scale*2
        r.minimum = math.clamp(math.max(1,(e.stats[6]+r.extra[6])//2)*e.week,1,4095)
        r.maximum = r.minimum
        r.wandering = bit32.btest(setting,8)
        r.banner = e.banner and not bit32.btest(setting,16)
    end
end
return {onForecast=forecast,onWeekEffect=benefits}
