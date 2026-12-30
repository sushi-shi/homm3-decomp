--!strict
local E = require("../api/events")
local State = require("../api/state")
local C = require("../api/catalog")
local W = require("../api/world")
local words = require("../api/text").sunken_vault

local gold, gems = C.resource.gold, C.resource.gems
local toll, small, large, guards = 750, 3, 7, 12
-- One date per buoy, shared by all players.
local refill = State.object("sunken_vault.refill")

-- The computer trades surplus gold and never risks its army here.
local function canTrade(funds: number): boolean
    return funds >= toll + 3000
end

local function look(e: E.Looking, r: E.LookingResult)
    local buoy = e.object
    if not buoy or buoy.kind ~= C.object.buoy then return end
    local ready = refill:get(buoy)
    local note = if ready > W.game.day then words.empty({day = ready}) else words.full()
    r.text = r.text .. (if e.popup then "\n\n" else " ") .. note
end

-- What the guardians offer.
export type Deal = number
local deal = table.freeze({trade = 1, fight = 2})

-- Runs after the buoy's own visit. The handler waits for the answer and
-- for the battle, then pays out.
local function visit(e: E.Visited, _: E.VisitedResult)
    local hero, buoy = e.hero, e.object
    if not hero or not buoy or buoy.kind ~= C.object.buoy then return end
    local owner = hero.owner
    if not owner then return end
    local game, ui = W.game, W.ui

    local ready = refill:get(buoy)
    if ready > game.day then
        ui:message(words.empty({day = ready}))
        return
    end

    local reward = small
    if e.human then
        local choice: Deal? = ui:pick(words.offer(), {words.trade({gold = toll, gems = small}),
            words.fight({count = guards, gems = large})})
        if choice == deal.fight then
            if not hero:fight(C.creature.waterElemental, guards) then return end
            reward = large
        elseif choice ~= deal.trade then
            return
        elseif not owner:take(gold, toll) then
            ui:message(words.poor({gold = toll}))
            return
        end
    elseif not canTrade(owner:resource(gold)) or not owner:take(gold, toll) then
        return
    end

    owner:give(gems, reward)
    refill:set(buoy, game.day + 7)
    ui:message(words.reward({gems = reward}), {gems, reward})
end

return table.freeze({deal = deal, look = look, visit = visit})
