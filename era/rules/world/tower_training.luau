--!strict
-- The arrow towers of a castle win archers every Monday and with each fight
-- for the town. A new owner starts again.
local E = require("../api/events")
local C = require("../api/catalog")
local W = require("../api/world")
local State = require("../api/state")
local Divine = require("./divine_dwellings")

local game = W.game
local center = State.town("tower_training.center")
local sides = State.town("tower_training.sides")
-- A town that has never trained has no last owner.
local lord = State.town("tower_training.owner") :: State.Saved<W.Town, Divine.LastOwner>
-- The keep in the middle stands on this hex.
local keepHex = 254

local function train(town: W.Town)
    local owner = town.owner
    local now: Divine.LastOwner, last: Divine.LastOwner =
        if owner then owner.color + 2 else Divine.lastOwner.nobody, lord:get(town)
    if not owner or last ~= Divine.lastOwner.none and last ~= now or not town:built(C.building.castle) then
        center:set(town, 0)
        sides:set(town, 0)
    else
        center:set(town, math.min(2147483000, center:get(town) + 5))
        sides:set(town, math.min(2147483000, sides:get(town) + 3))
    end
    lord:set(town, now)
end

local function monday(_: E.DayStarted, _: E.DayStartedResult)
    if game.weekday ~= C.weekday.monday or game.day == 1 then return end
    for _, town in ipairs(game.towns) do train(town) end
end

-- Once for the fight, whoever wins it, with a leader of the garrison or not.
local function siege(e: E.HeroFought, _: E.HeroFoughtResult)
    local town = if e.side == C.side.attacker and e.object then e.object.town else nil
    if town then train(town) end
end

local function man(e: E.BattleSetup, _: E.BattleSetupResult)
    local town = e.battle.town
    if not town then return end
    for _, stack in ipairs(e.battle:stacks(C.side.defender)) do
        if stack.creature ~= C.creature.arrowTower or not stack.alive then continue end
        local bonus = (if stack.hex == keepHex then center else sides):get(town)
        if bonus > 0 then
            stack.initial += bonus
            stack.count += bonus
        end
    end
end

return table.freeze({monday = monday, siege = siege, man = man})
