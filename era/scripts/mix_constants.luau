--!strict
--@library
local api = require("./api")
-- The shipped 2.306 defaults and stack-count presets. Additional rules can
-- use the typed slot API in mix_api and adjust the result of onMixSeed.
export type Spread = "none" | "first" | "near" | "far" | "even" | "random"
export type Select = "base" | "faction" | "ally" | "random" | number | {copy:number}
export type Level = number | {absolute:number}
export type Slot = {kind:Select, power:number?, chance:number?, spread:Spread?, first:Level?, last:Level?, copies:{number}?}
export type Alternative = {chance:number?, slots:{[number]:{Slot}}}
export type Rule = {weights:{number}?, alternatives:{Alternative}?}

local positions = {
    {3}, {1,5}, {3,1,5}, {2,4,0,6}, {3,4,0,1,6}, {3,4,1,5,0,6}, {3,2,4,1,5,0,6},
}
local presets = {
    {30,25,20,15,5,3,2},
    {10,15,20,20,15,10,10},
    {2,3,5,15,20,25,30},
}
local faction: {[number]:number} = {
    [116]=2,[117]=2,[132]=2,[133]=8,[134]=1,[135]=7,[136]=2,[137]=1,[138]=0,
    [139]=0,[140]=6,[141]=4,[142]=6,[143]=0,[144]=6,[159]=4,
    [164]=8,[165]=8,[166]=8,[167]=8,[168]=7,[169]=0,[170]=2,[171]=3,
    [172]=4,[173]=2,[192]=1,[193]=8,[194]=6,[195]=3,[196]=4,
}
for i=150,158 do faction[i]=i-150 end
local allies = {[0]={1}, [1]={0}, [2]={8}, [3]={4,5}, [4]={3,5}, [5]={3,4},
    [6]={7}, [7]={6}, [8]={2}}
local rules: {[number]:Rule} = {}
local spread: {[Spread]:number} = {none=0,first=1,near=2,far=3,even=4,random=5}
-- Window 47 of the Difficulty Mod can take the place of these.
local defaults: api.MixRules = table.freeze({chosen=false, enabled=true, preset=4, minimum=2, maximum=4, spread=4,
    mapScale=100, scale=100, aggression=0, relentless=false, byFaction=true, allied=true, low=-1, high=1,
    exact=false, regular=false, move=true})
return table.freeze({defaults=defaults, positions=positions, presets=presets, faction=faction, allies=allies,
    rules=rules, spread=spread})
