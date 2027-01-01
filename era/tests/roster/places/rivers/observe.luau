--!strict
local W = require("../api/world")
local C = require("../api/catalog")
local E = require("../api/events")
local Site = require("../api/site")
local State = require("../api/state")
local paid = State.object("ferry_posts.paid")

local function firstPost(): W.Object?
    local o = W.game:object(15, 4, C.layer.surface)
    if o and Site.matches(o, C.landmark.riverPost) then return o end
    return nil
end

local function ready(e: E.Ready, _: E.ReadyResult)
    if not e.loading then
        local rolls = {}
        for _n = 1, 4 do table.insert(rolls, W.game:roll(1, 30000)) end
        W.game:note("sequence " .. table.concat(rolls, " "))
    end
    local site = firstPost()
    if not site then return end
    assert(site.name == "River Post" and string.lower(site.sprite) == "avxbnk10.def")
    local corner = W.game:square(22, 7, C.layer.surface)
    assert(corner)
    if not e.loading then assert(Site.place(corner, C.landmark.riverPost)) end
    assert(not Site.place(corner, C.landmark.riverPost))
    local neighbor = W.game:object(21, 7, C.layer.surface)
    assert(neighbor and Site.matches(neighbor, C.landmark.riverPost))
    if e.loading then
        assert(paid:on(site) and paid:on(neighbor))
        W.game:note("grants survived reload")
    end
    W.game:note("posts " .. site.variant .. " loading=" .. tostring(e.loading))
end

local function turn(e: E.TurnStarted, _: E.TurnStartedResult)
    local p = e.player
    local post = firstPost()
    if not p or not p.human or not post then return end
    local visitor = p.heroes[1]
    local neighbor = W.game:object(21, 7, C.layer.surface)
    assert(visitor and neighbor)
    local before = p:resource(C.resource.gold)
    assert(visitor:meet(post))
    assert(visitor:meet(post))
    assert(p:resource(C.resource.gold) == before + 300)
    assert(visitor:meet(neighbor))
    assert(p:resource(C.resource.gold) == before + 600)
    W.game:note("two independent grants")
end

return table.freeze({ready = ready, turn = turn})
