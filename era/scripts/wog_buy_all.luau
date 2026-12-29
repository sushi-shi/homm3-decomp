--!strict
--@script 53
--@option everywhere 180
-- WoG 180. Buys all troops of a town that the player can pay, the highest level first.
local api = require("./api")
local say = require("./text_wog_53").say

local function buy(e: api.BulkOrder, r: api.BulkOrderResult)
    local left: {[number]: number}, spent: {[number]: number} = {}, {}
    for i = 0, 6 do left[i], spent[i] = e.funds[i], 0 end
    local present: {[number]: number} = {}
    for i = 0, 6 do
        local t = e.troops[i]
        if t.unit >= 0 and t.count > 0 then present[t.unit] = (present[t.unit] or 0) + t.count end
    end
    local free = 7
    for _ in present do free -= 1 end
    local available, space, bought = false, false, ""
    for tier = 6, 0, -1 do
        local line = e.lines[tier]
        if line.unit < 0 or line.stock == 0 then continue end
        available = true
        if free == 0 and present[line.unit] == nil then continue end
        space = true
        local count = math.min(line.stock, 2147483647-(present[line.unit] or 0))
        for i = 0, 6 do
            if line.cost[i] > 0 then count = math.min(count,left[i]//line.cost[i]) end
        end
        if count <= 0 then continue end
        if present[line.unit] == nil then free -= 1 end
        present[line.unit] = (present[line.unit] or 0)+count
        r.purchase[tier] = count
        bought ..= `\n\{{count}} \{{if count == 1 then line.one else line.many}}`
        for i = 0, 6 do
            left[i] -= count*line.cost[i]
            spent[i] += count*line.cost[i]
        end
    end
    if bought == "" then
        r.notice = say(if not available then 125008 elseif not space then 125009 else 125010, {Z3 = e.town})
        return
    end
    local text = say(125011, {Z3 = e.town})
    if spent[6] > 0 then text = say(125012, {Z2 = text, V630 = spent[6]}) end
    for i = 0, 5 do
        if spent[i] > 0 then
            text = say(125013+i, {Z2 = text, ["V" .. (624+i)] = spent[i]})
            r.picture = i
        end
    end
    r.ask = text .. "?\n" .. bought
end

local function hint(e: api.TownNote, r: api.TownNoteResult)
    if e.kind == "castle" then r.message = say(125007) end
end

return { onBulkOrder = buy, onTownNote = hint }
