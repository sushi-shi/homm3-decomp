--!strict
local W = require("../api/world")
local C = require("../api/catalog")
local E = require("../api/events")

local function inspect(_: E.Ready, _r: E.ReadyResult)
    local guard = W.game:creature(C.creature.halberdier)
    local footman = W.game:creature(C.creature.pikeman)
    assert(guard and footman and guard.id ~= footman.id)
    assert(string.lower(guard.sprite) == string.lower(footman.sprite))
    assert(guard.speed == 5 and footman.speed == 4)
    assert(guard:cost(C.resource.gold) == 75 and footman:cost(C.resource.gold) == 60)
    W.game:note("watch changed uniform")
end

return table.freeze({inspect = inspect})
