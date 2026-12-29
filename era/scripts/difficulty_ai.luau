--!strict
--@setting 138
-- Rival heroes, payday, progressive difficulty and optional Hell mode.
local api=require("./api")
local battle=require("./difficulty_battle")
local conf=require("./difficulty_options")
local has=bit32.btest

-- The priority order follows the daily equipment passes. Each item must
-- still fit its native slot, including combination reservations.
local order={
    7,8,38,9,10,11,128,35,12,
    13,14,15,16,17,39,34,18,
    19,20,21,22,23,44,24,124,36,
    25,26,27,28,31,29,40,30,
    42,99,72,32,98,43,97,33,108,67,110,113,
    63,64,65,52,53,84,85,111,112,114,115,116,117,46,47,48,49,50,51,
    60,61,62,73,74,75,79,80,81,82,86,87,88,89,91,92,93,126,127,
}
local aid={
    {2,2,1,1,0,0,0},{3,3,2,2,1,0,0},{5,4,3,3,2,1,0},
    {7,6,5,4,3,1,1},{7,6,5,4,3,1,1},
}
local opening={{45,35,26},{60,40,30},{80,50,35},{90,60,40},{120,100,50},{180,150,75}}

local function turn(e:api.RivalTurn,r:api.RivalTurnResult)
    local c=e.options
    local s,day,n=conf.ai(c),c.day,conf.level(c)
    if day>1 then r.primaryCap=100 end
    r.equipment=has(s,128)
    if r.equipment then
        for i,item in order do r.priority[item]=i end
    end
    r.replaceDoor=has(s,64)
    r.hell=has(s,256) and day>=20
    local scale=conf.scale()
    if day==1 and scale>0 and has(s,16) then
        local doubled=has(conf.guards(c),8)
        r.opening=({30,40,60,70,90,135})[scale]+(if doubled then 75 else 0)
        for i,count in opening[scale] do r.recruits[i-1]=count+(if doubled then 50 else 0) end
    end
    if n==0 or not conf.paid(c) then return end
    r.gold=({2000,3000,4000,5000,7000})[n]
    r.common=({1,2,3,5,6})[n]
    r.experience=({500,1000,2500,5000,10000})[n]
    r.mana=n*5
    r.movement=({200,300,400,500,700})[n]
    r.spells=has(s,32)
    if n==5 or day%2==0 then
        for i,count in aid[n] do r.troops[i-1]=count end
    end
end

local function level(e:api.RivalLevel,r:api.RivalLevelResult)
    local n=conf.level(e.options)
    if n==0 or not conf.paid(e.options) then return end
    local bonus=(if e.flip then {1,1,2,2,3} else {0,1,1,2,2})[n]
    for i=0,bonus-1 do r.bonus[e.rolls[i]]+=1 end
end

local function recovery(e:api.RivalRecovery,r:api.RivalRecoveryResult)
    if not has(conf.ai(e.options),8) then return end
    for i=0,6 do
        local before,after=e.before[i],e.after[i]
        local lost=before.count-after.count
        if after.unit==before.unit and after.unit~=1 and after.count>0 and lost>0 then
            r.restore[i]=lost//2+1
        end
    end
end

return {onGuardTraining=battle.train,onRivalTurn=turn,onRivalLevel=level,onRivalRecovery=recovery,
    onScreenInput=conf.screen,onDifficultyMenu=conf.menu}
