--!strict
-- WoG 33. Only the attacker in a neutral battle can animate scrolls.
local api = require("./api")
local spells = require("./ids").spell
local coord = require("./wog").seed
local draw = require("./framework").draw

local function scroll(e: api.Scroll,r: api.ScrollResult)
    local id = e.spell
    if id < spells.quicksand or id >= spells.clone or id == spells.resurrection
        or id == spells.sacrifice or id == spells.animateDead or bit32.btest(e.flags,131072) then return end
    if bit32.btest(e.flags,512) or e.karma == -1 then r.target = "enemy"
    elseif bit32.btest(e.flags,2048+16384) then r.target = "ally"
    elseif id == spells.dispel then r.target = "dispel"
    elseif id == spells.teleport then r.target = "teleport"
    elseif id == spells.quicksand or id == spells.landMine then r.target = "scatter"
    elseif id == spells.removeObstacle then r.target = "obstacle"
    elseif id == spells.fireWall or id == spells.forceField then r.target = "wall"
    elseif id == spells.earthquake then r.target = "siege"
    else return end
    r.description = "Living scroll. When attacking neutral troops, each equipped living scroll adds " ..
        "a 20% chance per round to cast one of their spells for free."
end

-- ERM applies the arithmetic in WOG_33_CastSpellProcedure from left to right.
-- Against neutrals there are no siege walls. Only Earthquake retries, using
-- the same seed on the sorted, distinct spells in the other slots.
local function selectSlot(e: api.LivingScrolls, seed: number): number
    local selection = seed + ((e.actor*17 + e.hero)*3 + e.round)*2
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

local function cast(e: api.LivingScrolls, r: api.LivingScrollsResult)
    if e.scrolls == 0 then return end
    local seed = coord(e.seed,e.x,e.y,e.z)
    if e.phase == "target" then
        if e.targets == 0 then return end
        -- Draw in the actual set of legal hexes. Truncating the random
        -- word to 16 bits first would select a different hex.
        local offset = ((e.hero*3 + e.round)*12 + e.chance + e.round + 1)*2
        local _, pick = draw(seed+offset, 0, e.targets-1)
        r.target = pick
        return
    end
    if e.phase == "round" then
        local _,roll = draw(seed+e.round,1,100)
        if roll <= 20*e.scrolls then r.chance = 20*e.scrolls end
        return
    end
    if e.chance == 0 or e.stacks == 0 then return end
    if e.roll > e.chance then
        r.chance = e.chance+100//e.stacks
        return
    end
    r.index,r.cast = selectSlot(e,seed),true
end

return {onScroll=scroll, onLivingScrolls=cast}
