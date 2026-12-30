--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local W = require("../api/world")

local R = C.resource

export type Tariff = {read id: C.Resource, read reserve: number, read price: number}

-- Sell what lies above the reserves, each kind as far as the treasury has room
-- for its gold.
local function sell(owner: W.Player, tariffs: {Tariff})
    for _, one in ipairs(tariffs) do
        local room = (2147483647 - owner:resource(R.gold)) // one.price
        local sale = math.min(owner:resource(one.id) - one.reserve, room)
        if sale > 0 and owner:take(one.id, sale) then owner:give(R.gold, sale * one.price) end
    end
end

local tariffs: {Tariff} = {
    {id = R.wood, reserve = 30, price = 75}, {id = R.gems, reserve = 10, price = 150},
}

local function evening(e: E.TurnEnded, _: E.TurnEndedResult)
    local owner = e.player
    if owner and owner.human then sell(owner, tariffs) end
end

return table.freeze({sell = sell, evening = evening})
