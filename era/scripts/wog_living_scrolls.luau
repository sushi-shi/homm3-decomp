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

local function cast(e: api.LivingScrolls, r: api.LivingScrollsResult)
    if e.scrolls == 0 then return end
    local seed = coord(e.seed,e.x,e.y,e.z)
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
    local _,index = draw(seed+e.actor*17+e.hero*3+e.round*2,0,e.scrolls-1)
    r.index,r.cast = index,true
    local _,pick = draw(seed+2*(e.hero*3+e.round*13+e.chance+1),0,65535)
    r.targetRoll = pick
end

return {onScroll=scroll, onLivingScrolls=cast}
