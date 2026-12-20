--!strict
--@library
-- April 1 is opt-in. The seed belongs to this scenario so reloading cannot
-- swap a town's recruits again or separate a creature from its upgrade.
local api=require("./api")
local shuffle=require("./framework").shuffle
local unit=require("./ids").creature

local function offer(e:api.Festival,r:api.FestivalResult)
    if e.month==4 and e.day==1 then
        r.offer="April Fools' Day! Shuffle each tier of town creatures, make dragons undead and let a few combat actions go awry? The new lineups stay with this map."
    end
end

local function mix(e:api.FestivalMix,r:api.FestivalMixResult)
    local seed=e.seed
    for tier=0,6 do
        -- Separate permutations of the nine basic and nine upgraded slots.
        for offset=0,7,7 do
            local towns={0,1,2,3,4,5,6,7,8}
            seed=shuffle(towns,seed)
            for i=0,8 do r.sources[(tier+offset)*9+i]=towns[i+1] end
        end
    end
    r.undeadDragons,r.disarm=true,unit.grandElf
    r.slow,r.speed=unit.skeleton,2
    r.reverseDiscount=true
end

local decoys={unit.hornedDemon,unit.hellBaron,unit.phoenix,unit.archer,unit.troll,unit.azureDragon,unit.ballista}
local function action(e:api.FestivalAction,r:api.FestivalActionResult)
    r.index,r.unit=-1,-1
    if e.kind=="arrow" then
        if e.roll%4==0 and e.targets>0 then
            r.index=e.pick%e.targets
            r.notice="Toasty!"
        end
    elseif e.kind=="spell" then
        r.prank=e.roll%15==0
        r.notice="Nani?!"
    elseif e.kind=="sacrifice" then
        r.prank=e.roll%10==0
    elseif e.kind=="portrait" and e.roll%10==0 then
        r.unit=decoys[e.pick%#decoys+1]
    end
end
return {offer=offer,mix=mix,action=action}
