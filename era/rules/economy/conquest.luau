--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local W = require("../api/world")
local Handover = require("./handover")
local Tyranny = require("./tyranny")

-- The conqueror takes the town's share of the former owner's treasury.
-- Towns weigh by hall size. Mithril counts like the others.
local function capture(e: E.TownCaptured, _: E.TownCapturedResult)
    local town, former, incoming = e.town, e.former, e.incoming
    if not town or not former or not incoming or former == incoming then return end
    if e.gift or Handover.returned(town, incoming) or Tyranny.leads(former.color) or former:allied(incoming) then return end

    local total: C.Amount = 0
    for _, other in ipairs(former.towns) do
        total += other.hall
    end
    local hall = town.hall
    if total < hall then return end

    -- Apply the difficulty penalty before rounding each resource.
    local full = hall * 10000
    local share = if incoming.human
        then G.measure("reward", full, {rank = W.game.difficulty, high = full})
        else full
    local pictures: {number} = {}
    for id = C.resource.first, C.resource.last do
        local stock = math.max(0, former:resource(id))
        local room = 2147483647 - math.max(0, incoming:resource(id))
        local amount: C.Amount = math.min(room, stock * share // (total * 10000))
        if amount > 0 and former:take(id, amount) and incoming:give(id, amount) then
            table.insert(pictures, id)
            table.insert(pictures, amount)
        end
    end
    if #pictures > 0 and incoming.human and e.visible then
        W.ui:message(T.treasury_spoils.captured({town = town.name}), pictures)
    end
end

local function penalty(q: G.Value): G.Term
    return {op = "scale", n = 10000 - 2000 * math.clamp(q.rank :: C.Difficulty, C.difficulty.first, C.difficulty.last)}
end

local difficulty: G.Rule = {initial = nil, value = penalty}
return table.freeze({capture = capture, difficulty = difficulty})
