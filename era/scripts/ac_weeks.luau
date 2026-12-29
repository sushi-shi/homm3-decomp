--!strict
--@library
-- A shared week of magic, drawn by the first player each Monday.
local api=require("./api")
local say=require("./text_ac_advanced_classes_skills").say

-- Show_Magic_Week (29618): the text and its picture. The weeks 12 to 22 with
-- an even number are the second halves of rare weeks.
type Week={string|number}
local weeks: {[number]: Week}={
    [1]={"Earth",20,56},[2]={"Air",20,50},[3]={"Water",20,53},[4]={"Fire",20,47},[5]={"CritChance",9,19},[6]={"CritDmg",9,57},
    [7]={"LessDmg",16,1},[8]={"LessPoints",34,0},[9]={"MagicArrow2X",9,15},[10]={"SP10",33,0},[11]={"Implosion",9,18},
    [13]={"MagicArrow3X",9,15},[15]={"MagicArrow5X",9,15},[17]={"LightningBolt",9,17},[19]={"IceLigthing",9,16},[21]={"Fireball",9,21},
    [29]={"Slow",9,54},[30]={"Haste",9,53},[31]={"Bless",9,41},[32]={"Bloodlust",9,43},[33]={"StoneSkin",9,46},[34]={"CastI",33,0},
    -- Equipment grants the additional Power for the encounter in ac_relics.
    [35]={"Artifact",33,0},[36]={"PointsDmg",34,0},[37]={"FireCast",20,47},[38]={"WaterCast",20,53},[39]={"EarthCast",20,56},
    -- Dead in the original (never true, 29587): forecast replaces these at
    -- once. A hero was meant to know all spells of a school in battle (23 to
    -- 26) or to gain damage for each school (43). The double summoning (27)
    -- never had an effect, and the counterspells (28) are switched off.
    [23]={"FireSpells",8,86},[24]={"AirSpells",8,87},[25]={"EarthSpells",8,89},[26]={"WaterSpells",8,88},
    [27]={"Summon",9,66},[28]={"SpellBlock",9,34},[43]={"School",33,0},
    [40]={"AirCast",20,50},[41]={"CastII",33,0},[42]={"SP20Bonus",33,0},[44]={"Mana",34,0},[45]={"LvLDmg",33,0},[46]={"MS",33,0},
}
weeks[12],weeks[14],weeks[16],weeks[18]=weeks[1],weeks[2],weeks[3],weeks[4]

local function message(n: number): (string,number,number)
    local row=weeks[n]
    if not row then return say("AC_Spells.No_Week",{}),13,0 end
    return say("AC_Spells."..row[1].."_Week",{}),row[2]::number,row[3]::number
end

-- 29870 the spells both heroes know during a battle.
local books: {[number]: {number}}={
    [23]={11,13,21,22,26,29,31,40,42,43,52,55,56,59,62,64,66},
    [24]={2,4,5,6,17,19,25,28,30,36,44,47,51,53,58,60,69},
    [25]={3,9,10,12,14,18,23,24,27,33,34,38,39,46,50,54,67},
    [26]={0,1,7,8,16,20,32,35,37,41,45,48,49,61,63,65,68},
}
local function gifts(e: api.BattleCast,r: api.BattleCastResult)
    if not e.order.humanBattle then return end
    if e.order.week==44 then r.gift.mana=10 end
    local list=books[e.order.week]
    if not list then return end
    for _,id in list do r.gift.spells[id]=true end
end

return {message=message, gifts=gifts}
