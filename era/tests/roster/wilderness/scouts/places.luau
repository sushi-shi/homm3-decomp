--!strict
local W = require("../api/world")
local C = require("../api/catalog")
local E = require("../api/events")
local Site = require("../api/site")

local function count(_: E.Ready, _: E.ReadyResult)
    if not W.game.generated then return end
    local posts, vaults = 0, 0
    for _, site in ipairs(W.game:objects(C.object.pyramid)) do
        if Site.matches(site, C.landmark.roadPost) then
            assert(site.name == "Road Post" and site.square.entrance and not site.square.water)
            W.game:note("post " .. site.x .. " " .. site.y .. " terrain " .. site.square.terrain)
            posts += 1
        end
    end
    for _, bank in ipairs(W.game:objects(C.object.creatureBank)) do
        if bank.variant == C.bank.watchHouse then
            assert(bank.name == "Watch House" and bank.square.entrance and not bank.square.water)
            local guards = bank.guards
            assert(guards and guards:count(C.creature.pikeman) == 20)
            assert(bank:prize(C.resource.gold) == 700)
            W.game:note("bank " .. bank.x .. " " .. bank.y .. " terrain " .. bank.square.terrain)
            vaults += 1
        end
    end
    W.game:note("generated posts " .. posts .. " banks " .. vaults)
end

return table.freeze({count = count})
