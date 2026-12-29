--!strict
--@option 741
-- ERA Scripts 741. Resolve interceptors in stack order.
local api = require("./api")
local zealot = require("./ids").creature.warZealot
local say = require("./text_es741").say

local function modify(e: api.Creature, r: api.CreatureResult)
    if e.id == zealot then r.fight = r.fight * 105 // 100 end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "creature" and e.id == zealot then r.text ..= say("es.741.desc") end
end

-- A wide stack contributes one slot. A dead stack and an arrow tower
-- contribute none. Array_Shuffle keeps the last entry after the shuffle.
local function reflect(receivers: { read [number]: number }, r: api.BattleActionResult)
    local candidates: {number} = {}
    for slot = 0, 19 do
        if receivers[slot] > 0 then table.insert(candidates, slot) end
    end
    local count = #candidates
    if count == 0 then return end
    if count > 1 then
        for i = 1, count do
            local j = 1 + api.draw(i - 1, count - 1)
            candidates[i], candidates[j] = candidates[j], candidates[i]
        end
    end
    r.reflect, r.destination = true, candidates[count]
end

local function redirect(e: api.BattleAction, r: api.BattleActionResult)
    if e.stage ~= "before" or (e.order ~= "spell" and e.order ~= "cast")
        or e.target.life ~= "alive" or e.target.side == e.battle.controller or e.target.unit == zealot then return end
    for slot = 0, 19 do
        local guard = e.guards[slot]
        if guard.unit == zealot and guard.mirror and guard.count > 0 and api.draw(1, 100) <= guard.count then
            r.redirect, r.through = true, slot
            if api.draw(1, 100) <= guard.chance then reflect(e.receivers, r) end
            return
        end
    end
end

return { onCreature = modify, onDescription = describe, onBattleAction = api.at(750, redirect) }
