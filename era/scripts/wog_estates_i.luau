--!strict
--@script 30
--@option 203
-- WoG 203. Estates I can be combined with Estates II.
local api = require("./api")
local say = require("./text_wog_30").say
local texts = {"148013", "148014", "148015"}

local function income(e: api.Estates, r: api.EstatesResult)
    r.extra += e.rank * 5 * e.level
end
local function setup(_: api.FactionSetup, r: api.FactionSetupResult)
    r.options.estates = true
end

-- A hero draws one resource for each rank once in a game and keeps it. The three
-- amounts are drawn every week, whatever the rank.
local function week(e: api.EstateWeek, r: api.EstateWeekResult)
    if e.rank < 1 then return end
    for i = 0, e.rank-1 do
        r.goods[i] = if e.goods[i] < 0 then api.draw(0, 5) else e.goods[i]
    end
    for i = 0, 2 do
        local amount = api.draw(1, 2)
        if i < e.rank then
            local bulky = r.goods[i] == 0 or r.goods[i] == 2
            r.amount[i] = if bulky then 2*amount else amount
        end
    end
    r.notice = say(texts[e.rank], {Z700=e.hero})
end

return {onFactionSetup=setup, onEstates=income, onEstateWeek=week}
