--!strict
--@script 30
--@option 201
-- WoG 201. Before the first turn a single ballista shoots at the target whose losses
-- are worth most. The skill level multiplies the damage.
local api = require("./api")
local say = require("./text_wog_30").say
local carts = require("./wog_supply_cart")

local function opening(e: api.OpeningShot, r: api.OpeningShotResult)
    if e.artillery < 1 then return end
    local best = 0
    for i = 0, 20 do
        if e.targets[i] > best then
            best = e.targets[i]
            r.target = i
            r.factor = e.artillery
        end
    end
    if best > 0 then r.log = say("wog.201.ballista_log") end
end
return {onOpeningShot=opening, onDescription=carts.ballista}
