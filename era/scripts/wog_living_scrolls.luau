--!strict
--@script 45
--@option 33
-- WoG 33. Scrolls live in the hands of a hero who attacks wandering monsters.
local api = require("./api")
local spells = require("./ids").spell
local monster = require("./ids").object.monster
local coord = require("./wog").seed
local draw = require("./framework").draw
local say = require("./text_wog_45").say

-- Run after changes to spell flags and names. Creature abilities never
-- become scrolls and have no inventory description.
local function scroll(e: api.SpellDefinition, definition: api.SpellDefinitionResult)
    local id = e.id
    if id > spells.airElemental then return end
    local name = if definition.text ~= "stock" and e.sheetName ~= "" then e.sheetName else e.name
    local r = definition.scroll
    r.description = say("wog.33.desc_1", {spellName = name})
    if id < spells.quicksand or id >= spells.clone or id == spells.resurrection
        or id == spells.sacrifice or id == spells.animateDead or bit32.btest(e.flags,131072) then return end
    -- Fire Wall also has the damage flag. It needs a free wall footprint.
    if id == spells.fireWall or id == spells.forceField then r.target = "wall"
    elseif definition.damage or e.karma == -1 then r.target = "enemy"
    elseif bit32.btest(e.flags,2048+16384) then r.target = "ally"
    elseif id == spells.dispel then r.target = "dispel"
    elseif id == spells.teleport then r.target = "teleport"
    elseif id == spells.quicksand or id == spells.landMine then r.target = "scatter"
    elseif id == spells.removeObstacle then r.target = "obstacle"
    elseif id == spells.earthquake then r.target = "siege"
    else return end
    r.description = say("wog.33.desc_0", {spellName = name})
    r.failure = say("wog.33.fail", {spellName = name})
end

-- ERM applies the arithmetic in WOG_33_CastSpellProcedure from left to right.
-- Against neutrals there are no siege walls. Only Earthquake retries, using
-- the same seed on the sorted, distinct spells in the other slots.
local function selectSlot(action: api.BattleAction, seed: number): number
    local e = action.hand
    local actor = action.actor.side*21 + action.actor.slot
    local selection = seed + ((actor*17 + e.hero)*3 + action.battle.round)*2
    local _, index = draw(selection, 0, e.scrolls-1)
    if e.spells[index] ~= spells.earthquake or e.scrolls == 1 then return index end

    local seen: {[number]: boolean} = {}
    local slots: {number} = {}
    for i = 0, e.scrolls-1 do
        local id = e.spells[i]
        if i ~= index and not seen[id] then
            table.insert(slots, i)
            seen[id] = true
        end
    end
    table.sort(slots, function(a, b) return e.spells[a] < e.spells[b] end)
    while #slots > 0 and e.spells[index] == spells.earthquake do
        local _, pick = draw(selection, 1, #slots)
        index = slots[pick]
        table.remove(slots, pick)
    end
    return index
end

-- BG1 may be on the next stack already. The original order determines
-- whether to roll, even when another rule changed the actual attack.
local eligible: {[string]: boolean} = {
    move = true, defend = true, melee = true, shoot = true,
    wait = true, catapult = true, cast = true, cure = true,
}

local function cast(action: api.BattleAction, r: api.BattleActionResult)
    local e = action.hand
    if e.scrolls == 0 then return end
    if action.stage == "equipment" then
        if e.enemy < 0 and e.object == monster then r.scroll = "enable" end
        return
    end
    if not e.ready or action.battle.placement then return end
    local turn = action.battle.round
    local seed = coord(e.seed, e.x, e.y, e.z)
    if action.stage == "aim" then
        if e.targets == 0 then return end
        -- Draw in the actual set of legal hexes. Truncating the random
        -- word to 16 bits first would select a different hex.
        local offset = ((e.hero*3 + turn)*12 + e.chance + turn + 1)*2
        local _, pick = draw(seed+offset, 0, e.targets-1)
        r.scroll, r.target = "aim", pick
        return
    end
    if action.stage == "round" then
        local _, roll = draw(seed+turn, 1, 100)
        if roll <= 20*e.scrolls then r.scroll, r.chance = "charge", 20*e.scrolls end
        return
    end
    if action.stage ~= "after" or not eligible[action.requested] or action.actor.slot < 0
        or action.actor.side < 0 or e.chance == 0 or e.stacks == 0 then return end
    if api.draw(1, 100) > e.chance then
        r.scroll, r.chance = "charge", e.chance+100//e.stacks
        return
    end
    r.scroll, r.index = "cast", selectSlot(action, seed)
end

return { onSpellDefinition = api.at(-450, scroll), onBattleAction = api.at(450, cast) }
