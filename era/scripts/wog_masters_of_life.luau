--!strict
--@script 59
--@option 19
-- WoG 19. Peasants and the hero's own first tier train every morning.
local api = require("./api")
local ids = require("./ids")
local changes = require("./changes")
local halflingCost = 0

local function train(e: api.Turn, r: api.TurnResult)
    if e.phase ~= "begin" or e.day <= 1 then return end
    if not changes.heroes(e, r) then
        -- WoG 59:57 refreshes the incoming player's bars even with no selected hero.
        if r.walk == "heroes" then r.refresh = e.players[e.player].localHuman end
        return
    end
    local hero = e.hero
    if hero.faction < 0 or hero.faction == ids.town.necropolis or hero.upgraded < 0
        or (e.policy.neutral and hero.faction == ids.town.conflux) then return end
    for i = 0, 6 do
        local stack = e.army[i]
        if stack.count > 0 and stack.unit ~= hero.upgraded
            and (stack.unit == hero.basic or stack.unit == ids.creature.peasant) then
            local edit = r.army[i]
            edit.replace, edit.unit, edit.upgrade = true, hero.upgraded, true
        end
    end
end

-- The neutral town does not train. There a Rogue costs what a Halfling costs.
local function price(e: api.Creature, r: api.CreatureResult)
    if api.profile.wog_neutral_town == nil then return end
    if e.id == ids.creature.halfling then halflingCost = r.cost[6]
    elseif e.id == ids.creature.rogue then r.cost[6] = halflingCost end
end

return {onTurn = api.at(2800, train), onCreature = price}
