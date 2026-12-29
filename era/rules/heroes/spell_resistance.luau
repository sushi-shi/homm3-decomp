--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local N = require("../api/numbers")

local function counterspell(e: E.CounterSpell, r: E.CounterSpellResult)
    if r.cancel then return end
    -- Heroes cast helpful spells by kind. A creature helps its own side.
    if e.heroSpell then
        if e.karma ~= 1 then return end
    elseif e.target ~= e.caster then
        return
    end
    local rank = e.leader.skills[C.skill.eagleEye]
    if rank <= 0 then return end
    local bird = e.leader.worn[C.item.birdOfPerception]
    local watchman = e.leader.worn[C.item.stoicWatchman]
    local emblem = e.leader.worn[C.item.emblemOfCognizance]
    local relics = 0
    if bird then relics += 500 end
    if watchman then relics += 1000 end
    if emblem then relics += 1500 end
    if bird and watchman and emblem then relics += 2000 end
    local chance = G.measure("chance", relics, {rank = rank})
    if chance == 0 or not N.succeeds(chance) then return end
    r.cancel = true
    r.resume = e.heroSpell
    local text = T.counterspell
    r.log = text.countered({hero = e.hero, victim = e.victim}) .. "  "
        .. (if e.heroSpell then text.manaSpent({cost = e.cost}) else text.castSpent())
end

return table.freeze({counterspell = counterspell})
