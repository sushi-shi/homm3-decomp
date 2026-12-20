--!strict
--@library
-- The first three ranks plug into the game's existing factor methods. The two
-- higher ones live in the campaign's Career record. Percentages are whole.
local api = require("./api")
local ranks: {[number]: {number}} = {
    [0]={25,60,75,75,75}, [1]={10,25,50,65,75}, [2]={15,20,25,30,35},
    [3]={1,2,3,4,5}, [4]={20,24,28,32,35}, [5]={20,30,40,80,100},
    [6]={1,2,3,4,5}, [7]={3,4,5,5,5}, [8]={5,10,15,20,25},
    [9]={1,2,3,4,5}, [10]={50,75,100,150,200}, [11]={50,65,75,85,100},
    -- The final factor, including buildings and worn relics, is halved.
    [12]={10,20,30,40,50}, [13]={250,500,750,1000,2000},
    [18]={3,4,5,7,10}, [19]={1,1,2,3,4}, [20]={50,100,150,250,500},
    [21]={20,30,40,60,75}, [22]={10,20,30,35,40}, [23]={5,10,15,20,25},
    [24]={25,50,75,100,125}, [25]={10,20,30,40,50}, [26]={10,15,20,25,30},
    [27]={30,50,75,150,250},
}

local function rates(e: api.CareerRates,r: api.CareerRatesResult,flags: number)
    local n=e.rank
    for skill,row in ranks do r.skill[skill]=row[n] or 0 end
    r.specialist=3
    r.aim,r.unity=math.max(0,n-2),math.max(0,n-2)
    r.manaPercent=({5,6,7,8,10})[n] or 0
    r.minLand=if n==5 then 1900 elseif n==4 then 1700 else 0
    r.recruit=bit32.btest(flags,256)
    r.deploy=bit32.btest(flags,64)
    r.raiseOther=bit32.btest(flags,4)
    for i,unit in {58,60,62,64,66} do
        if n>=math.min(5,i+2) then
            r.undead[i]=unit
            r.raiseRate[i]=({80,55,30,25,15})[i]
        end
    end
    r.teach=if n==5 then 5 elseif n>0 then math.min(4,n+1) else 0
    r.learn=if n>0 then math.min(5,n+1) else 0
    r.luckDamage=({10,15,20,25,30})[n] or 0
    r.moraleDamage=if n==5 then 25 elseif n==4 then 10 else 0
end

local function costs(e: api.TerrainCost,r: api.TerrainCostResult)
    -- Only swamp has more than 50 points of base terrain penalty.
    if e.surface==4 then r.cost[2]=115 end
end

local function pile(e: api.EstatePile,r: api.EstatePileResult)
    if e.rank<2 then return end
    local id=e.resource
    local interval=if id==6 then 6 elseif id==0 or id==2 then 7 else 10
    local extra=math.max(1,e.level//interval)*(if id==6 then 100 else 1)
    r.amount=math.min(2147483647,r.amount+extra)
end

return {value=ranks,rates=rates,costs=costs,pile=pile}
