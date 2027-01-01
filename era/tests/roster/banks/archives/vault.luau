--!strict
local W = require("../api/world")
local C = require("../api/catalog")
local E = require("../api/events")

local function prepare(e: E.Ready, _: E.ReadyResult)
    local corner = W.game:square(22, 7, C.layer.surface)
    if not corner then return end
    if not e.loading then
        assert(corner:place(C.object.creatureBank, C.bank.reedVault))
        assert(not corner:place(C.object.creatureBank, C.bank.reedVault))
    end
    local site = W.game:object(21, 7, C.layer.surface)
    assert(site and site.subtype == C.bank.reedVault)
    assert(site.name == "Reed Vault" and site.grade == 1)
    assert(string.lower(site.sprite) == "avxbnk10.def")
    local guards = site.guards
    assert(guards and guards:count(C.creature.pikeman) == 20)
    assert(site:prize(C.resource.gold) == 700)
    assert(site:clearPrize() and site:prize(C.resource.gold) == 0)
    assert(site:restock() and site:prize(C.resource.gold) == 700)
    W.game:note("vault verified " .. site.subtype .. " loading=" .. tostring(e.loading))
end

return table.freeze({prepare = prepare})
