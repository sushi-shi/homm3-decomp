--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Combat = require("../api/combat")
local N = require("../api/numbers")
local W = require("../api/world")

-- Heroes cast helpful spells by kind. A creature helps its own side, also
-- by raising the dead on a hex.
local function helps(e: E.Ordering, side: C.Side): boolean
    if e.order == "spell" then
        local spell = W.game:spell(e.spell)
        return spell ~= nil and spell.helpful
    end
    local target = e.target
    if target then return target.side == side end
    for _, stack in ipairs(e.battle:stacks(side)) do
        if not stack.alive and stack.hex == e.hex then return true end
    end
    return false
end

local function counterspell(e: E.Ordering, r: E.OrderingResult)
    local battle, caster = e.battle, e.stack
    if r.cancel or battle.placement or not caster or (e.order ~= "spell" and e.order ~= "creatureSpell") then return end
    local side = battle.control
    local hero, owner = battle:hero(Combat.enemy(side)), battle:hero(side)
    if not hero or not helps(e, side) then return end
    local rank = hero:skill(C.skill.eagleEye)
    if rank <= 0 then return end
    local bird = hero:wears(C.item.birdOfPerception)
    local watchman = hero:wears(C.item.stoicWatchman)
    local emblem = hero:wears(C.item.emblemOfCognizance)
    local relics = 0
    if bird then relics += 500 end
    if watchman then relics += 1000 end
    if emblem then relics += 1500 end
    if bird and watchman and emblem then relics += 2000 end
    local chance = G.measure("chance", relics, {rank = rank})
    if chance == 0 or not N.succeeds(chance) then return end
    r.cancel = true
    r.lose = true
    local text, effect = T.counterspell, C.effect
    if not battle.quick then W.ui:sound("telptin.82m") end
    local target = e.target or caster
    target:show(effect.forcefield2)
    if e.order == "spell" and owner then
        local cost = battle:spellCost(side, e.spell) or 0
        owner.mana = math.max(0, owner.mana - cost)
        battle:showAt(effect.magicChannelSpew, if side == C.side.defender then 16 else 0)
        W.ui:log(text.countered({hero = hero.name, victim = owner.name}) .. "  " .. text.manaSpent({cost = cost}))
    else
        caster.casts -= 1
        caster:show(effect.magicChannelSpew)
        W.ui:log(text.countered({hero = hero.name, victim = caster.name}) .. "  " .. text.castSpent())
    end
end

return table.freeze({counterspell = counterspell})
