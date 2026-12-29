--!strict
local E = require("../api/events")
local T = require("../api/text")
local C = require("../api/catalog")
local N = require("./battle_numbers")

local function hint(e: E.TownNote, r: E.TownNoteResult)
    if e.kind == "castle" then r.message = T.buy_all.hint() end
end

-- All seven lines reserve against one purse. The host already combined
-- compatible residents on a copy, keeping trained groups in their own slots.
local function recruit(e: E.BulkOrder, r: E.BulkOrderResult)
    local text = T.buy_all
    local free = 0
    local present: {[number]: number} = {}
    local spent = {0, 0, 0, 0, 0, 0, 0}
    for i = 0, #e.troops - 1 do
        local troop = e.troops[i]
        if troop.unit < 0 or troop.count <= 0 then
            free += 1
        elseif not present[troop.unit] then
            present[troop.unit] = troop.count
        end
    end
    local stock, room = false, false
    local list = ""
    for tier = #e.lines - 1, 0, -1 do
        local line = e.lines[tier]
        if line.unit < 0 or line.stock <= 0 then continue end
        stock = true
        local residents = present[line.unit]
        local space = if residents then N.maximum - residents elseif free > 0 then N.maximum else 0
        if space > 0 then room = true end
        local count = math.min(space, line.stock)
        for id = 0, C.resource.gold do
            if line.cost[id] > 0 then
                local funds = math.max(0, e.funds[id]) - spent[id + 1]
                count = math.min(count, funds // line.cost[id])
            end
        end
        if count <= 0 then
            list ..= "\n" .. (if space > 0 then text.unaffordable({troops = line.many}) else text.unavailable({troops = line.many}))
            continue
        end
        if not residents then free -= 1 end
        present[line.unit] = (residents or 0) + count
        r.purchase[tier] = count
        list ..= "\n" .. text.recruit({count = count, troops = if count == 1 then line.one else line.many})
        for id = 0, C.resource.gold do spent[id + 1] += count * line.cost[id] end
    end

    local town = "{" .. e.town .. "}\n\n"
    local buying = false
    for i = 0, #r.purchase - 1 do
        if r.purchase[i] > 0 then
            buying = true
            break
        end
    end
    if not buying then
        r.notice = town .. (if not stock then text.noTroops() elseif not room then text.noRoom() else text.noFunds())
        return
    end
    local names = {text.wood(), text.mercury(), text.ore(), text.sulfur(), text.crystal(), text.gems(), text.gold()}
    local price = ""
    for id = C.resource.gold, 0, -1 do
        if spent[id + 1] == 0 then continue end
        if price ~= "" then price ..= ", " end
        price ..= tostring(spent[id + 1]) .. " " .. names[id + 1]
        if id ~= C.resource.gold then r.picture = id end
    end
    local question = if price == "" then text.confirmFree() else text.confirm({price = price})
    r.ask = town .. question .. "\n" .. list
end

return table.freeze({hint = hint, recruit = recruit})
