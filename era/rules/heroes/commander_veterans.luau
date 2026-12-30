--!strict
-- A second training of Commanders. One who strikes down permanent troops
-- earns credits, up to four in a battle. At thirty the player makes a Seer or
-- a Warden of the Commander.
local C = require("../api/catalog")
local E = require("../api/events")
local Hex = require("../api/hex")
local State = require("../api/state")
local W = require("../api/world")
local Commanders = require("./commanders")
local game, ui = W.game, W.ui

-- What the player makes of a Commander, in the order of the titles.
export type Calling = number
local calling = table.freeze({none = 0, seer = 1, warden = 2})

local credits, path = State.career("veterans.credits"), State.career("veterans.path") :: State.Saved<W.Hero, Calling>
local earned = State.side("veterans.earned")
local titles = {"Become a Seer", "Become a Warden"}
local needed, most = 30, 4
-- Less than any stack is worth.
local worthless = -1

local function reset(hero: W.Hero)
    credits:set(hero, 0)
    path:set(hero, calling.none)
end

local function strike(e: E.TroopsLost, _: E.TroopsLostResult)
    local battle, stack, source = assert(e.battle), assert(e.stack), e.source
    if not source or not Commanders.leads(source) or source.side == stack.side or stack.slot == C.row.none then
        return
    end
    local acting = battle.active
    if not acting or acting.id ~= source.id then return end
    local gain = math.min(e.count, most - earned:get(source.side))
    if gain <= 0 then return end
    local hero = assert(source.owner)
    earned:set(source.side, earned:get(source.side) + gain)
    credits:set(hero, credits:get(hero) + gain)
end

-- The strongest enemy, and among equals the nearest one.
local function vision(e: E.RoundStarted, _: E.RoundStartedResult)
    local battle = assert(e.battle)
    if battle.round ~= 1 or not battle.magic then return end
    for side = C.side.attacker, C.side.defender do
        local chief = Commanders.stack(battle, side)
        if not chief or not chief.alive or chief.disabled or chief.control ~= side
            or path:get(assert(chief.owner)) ~= calling.seer then continue end
        local target: W.Stack?, best = nil, worthless
        for _, enemy in ipairs(battle:stacks(1 - side)) do
            local kind = game:creature(enemy.creature)
            if not enemy.alive or not kind or enemy.control == side or not enemy:accepts(C.spell.magicBolt, side) then continue end
            local value = math.max(1, kind.fightValue) * enemy.count
            if value > best or (value == best and target
                and Hex.distance(chief.hex, enemy.hex) < Hex.distance(chief.hex, target.hex)) then
                target, best = enemy, value
            end
        end
        if target then chief:cast(C.spell.magicBolt, target.hex, C.mastery.basic, 1) end
    end
end

local function protection(e: E.Damaging, r: E.DamagingResult)
    local target = assert(e.target)
    if e.magic or not Commanders.leads(target) or path:get(assert(target.owner)) ~= calling.warden then return end
    r.amount = r.amount // 2
end

local function eligible(hero: W.Hero): boolean
    return path:get(hero) == calling.none and credits:get(hero) >= needed and Commanders.alive(hero) ~= nil
end

local function offer(e: E.HeroServices, r: E.HeroServicesResult)
    if eligible(assert(e.hero)) then r.title = "Promote the Commander" end
end

local function promote(e: E.ServiceChosen, _: E.ServiceChosenResult)
    local hero = assert(e.hero)
    if not eligible(hero) then return end
    local choice: Calling? = ui:pick("Commander credits  " .. tostring(credits:get(hero)), titles)
    if choice then path:set(hero, choice) end
end

return table.freeze({
    reset = reset, strike = strike, vision = vision, protection = protection, offer = offer, promote = promote,
})
