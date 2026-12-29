--!strict
-- The arrow towers of a castle win archers every Monday and with each fight
-- for the town. A new owner starts again.
local E = require("../api/events")
local C = require("../api/catalog")
local W = require("../api/world")
local State = require("../api/state")

local game = W.game
local center = State.town("tower_training.center")
local sides = State.town("tower_training.sides")
-- The color plus two, 0 for a town that has never trained.
local lord = State.town("tower_training.owner")
-- The keep in the middle stands on this hex.
local keepHex = 254

local function train(town: W.Town)
    local owner = town.owner
    local now, last = if owner then owner.color + 2 else 1, lord:get(town)
    if not owner or last ~= 0 and last ~= now or not town:built(C.building.castle) then
        center:set(town, 0)
        sides:set(town, 0)
    else
        center:set(town, math.min(2147483000, center:get(town) + 5))
        sides:set(town, math.min(2147483000, sides:get(town) + 3))
    end
    lord:set(town, now)
end

local function monday(_: E.DayStarted, _: E.DayStartedResult)
    if game.weekday ~= 1 or game.day == 1 then return end
    for _, town in ipairs(game.towns) do train(town) end
end

-- The attacker stands in the gate, also when two computers fight.
local function siege(e: E.HeroFought, _: E.HeroFoughtResult)
    if e.side ~= 0 then return end
    local gate = game:object(e.hero.x, e.hero.y, e.hero.z)
    local town = if gate then gate.town else nil
    if town then train(town) end
end

local function man(e: E.BattleSetup, _: E.BattleSetupResult)
    local town = e.battle.town
    if not town then return end
    for _, stack in ipairs(e.battle:stacks(1)) do
        if stack.creature ~= C.creature.arrowTowers or not stack.alive then continue end
        local bonus = (if stack.hex == keepHex then center else sides):get(town)
        if bonus > 0 then
            stack.initial += bonus
            stack.count += bonus
        end
    end
end

return table.freeze({monday = monday, siege = siege, man = man})
