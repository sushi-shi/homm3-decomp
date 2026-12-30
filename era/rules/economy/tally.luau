--!strict
-- Goods in words, in the order of the game's list. A bundle has an amount for
-- the number of each resource.
local C = require("../api/catalog")
local W = require("../api/world")

export type Bundle = {[C.Resource]: number}

local function list(goods: Bundle, signed: boolean): string
    local parts: {string} = {}
    for id = 0, C.resource.mithril do
        local amount = goods[id] or 0
        if amount == 0 then continue end
        local sign = if signed and amount > 0 then "+" else ""
        table.insert(parts, sign .. tostring(amount) .. " " .. W.game:resourceName(id))
    end
    return table.concat(parts, ", ")
end

-- "5 Wood, 200 Gold"
local function amounts(goods: Bundle): string
    return list(goods, false)
end

-- "+5 Wood, -200 Gold"
local function changes(goods: Bundle): string
    return list(goods, true)
end

-- Wood, ore and the rare resources. Gold and mithril stand behind them.
local function material(id: C.Resource): boolean
    return id < C.resource.gold
end

return table.freeze({amounts = amounts, changes = changes, material = material})
