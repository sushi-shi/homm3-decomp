--!strict
-- WoG 23. The ERM range helper returns the squared distance.
local api = require("./api")
local ob = require("./ids").object

local reveal = {
    [ob.shrineOfMagicIncantation]=true, [ob.shrineOfMagicGesture]=true, [ob.shrineOfMagicThought]=true,
    [ob.witchHut]=true, [ob.treeOfKnowledge]=true, [ob.creatureBank]=true, [ob.crypt]=true,
    [ob.dragonUtopia]=true, [ob.derelictShip]=true, [ob.shipwreck]=true, [ob.university]=true,
}
local inspect = {
    [ob.resource]=true,[ob.artifact]=true,[ob.spellScroll]=true,[ob.treasureChest]=true,
    [ob.scholar]=true,[ob.campfire]=true,[ob.newWogObjects]=true,[ob.shipwreckSurvivor]=true,
    [ob.flotsam]=true,[ob.seaChest]=true,[ob.oceanBottle]=true,[ob.sign]=true,[ob.wagon]=true,
    [ob.corpse]=true,[ob.leanTo]=true,[ob.warriorsTomb]=true,
}
local visit = {
    [ob.learningStone]=true,[ob.starAxis]=true,[ob.gardenOfRevelation]=true,
    [ob.windmill]=true,[ob.waterWheel]=true,[ob.mysticalGarden]=true,
}

local function scry(e: api.Scry, r: api.ScryResult)
    if not e.visible or not e.sameLevel or e.mastery==0 then return end
    local range = e.level//5+2+e.mastery*2
    if e.distanceSquared>=range*range then return end
    if reveal[e.object] then r.action="reveal"
    elseif inspect[e.object] then r.action="inspect"
    elseif visit[e.object] and e.ready then
        r.action=if e.mastery==3 and not e.claimed then "visit" else "inspect"
    end
end

local function enrich(e: api.EnrichPickup, r: api.EnrichPickupResult)
    if e.mastery<2 then return end
    if e.resource<0 then
        r.extra = math.max(0,math.min(7500-e.original,(e.mastery-1)*500))
    else
        local common = e.resource==0 or e.resource==2 or e.resource==6
        local bonus = math.max(1,e.level//(if common then 4 else 6))
        if e.mastery==3 then bonus+=1 end
        r.extra = if e.resource==6 then bonus*100 else bonus
    end
end

return {onScry=scry,onEnrichPickup=enrich}
