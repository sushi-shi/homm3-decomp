--!strict
--@setting 0
--@option always
-- Number of heroes up to which the free daily tavern draft goes on.
local api = require("./api")
local settings = require("./ai_settings")
local heroes = require("./ai_heroes")

local function morning(e: api.Turn, r: api.TurnResult)
    if e.phase ~= "begin" or e.subject ~= "summary" or not settings.active(e) then return end
    if e.mapOpen and e.day > 1 and not e.players[e.player].tyrant and settings.values.hires > 0 then
        r.walk = "tavern"
    end
end

local function hire(e: api.TavernOrder, r: api.TavernOrderResult)
    if e.stage == "gate" then
        -- UN:U scans the map by rows. The first open, owned tavern wins.
        r.visit = e.owner == e.player and e.visitor < 0 and e.tavern
        return
    elseif e.stage == "spares" then
        if settings.dresses(e.generated) then
            for i=0,1 do r.strip[i] = e.offers[i].id >= 0 end
        end
        return
    end
    if e.town < 0 then return end
    local left, right = e.offers[0], e.offers[1]
    if left.id < 0 and right.id < 0 then return end
    local slot = 0
    if left.id < 0 or (right.id >= 0 and heroes.score(right) > heroes.score(left)) then slot = 1 end
    local value = heroes.score(e.offers[slot])
    local limit = math.min(settings.values.hires,e.limit)
    local count = e.count
    if limit <= 0 then
        r.stop = true
        return
    end
    if count < limit or (count > 0 and value > e.ranked[count-1].value) then
        -- A garrison hero occupies no mobile slot. Retiring one cannot
        -- make room for a new visitor when every field slot is full.
        if e.mobile >= e.capacity and (count < limit or not e.ranked[count-1].mobile) then
            r.stop = true
            return
        end
        r.hire, r.slot, r.value = true, slot, value
        while r.insert < count and value <= e.ranked[r.insert].value do
            r.insert += 1
        end
        count += 1
    end
    if count > limit then
        -- HeroHiring.erm 67 distributes a departing hero's belongings
        -- even in lite mode. Only the remaining offers use line 75's switch.
        r.release, r.drop = true, e.count-1
        r.distribute = api.profile.ai_artifacts ~= nil
    end
end

return {onScenario=settings.load, onTurn=api.at(1597, morning), onTavernOrder=api.at(1597, hire)}
