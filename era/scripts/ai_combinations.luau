--!strict
--@library
-- WoG's native recipe book includes the components and the IDs of installed
-- extra sets. The turn and the hero's needs determine which one to wear.
local api=require("./api")
local a=require("./ids").artifact
local special: {[number]:number}={
    [a.angelicAlliance]=80,[a.armageddonsBlade]=79,[a.powerOfTheDragonFather]=78,
    [a.barbarianLordsAxeOfFerocity]=77,[a.armorOfTheDamned]=76,[a.bowOfTheSharpshooter]=75,
}
local function priority(e:api.AIItem):number
    if e.id==a.statueOfLegion and e.phase=="night" and e.day%7==0 then return 99 end
    if e.id==a.elixirOfLife then return 98 end
    if e.id==a.wizardsWell and e.phase=="night" and e.mana<e.maximum*0.85 then return 97 end
    if e.id==a.cloakOfTheUndeadKing and e.town==4 and e.phase~="battle" then return 96 end
    return special[e.id] or 0
end
local function valuable(piece:number):boolean
    return piece>=0 and piece~=6 and piece~=7 and piece~=10
end
return table.freeze({valuable=valuable,priority=priority})
