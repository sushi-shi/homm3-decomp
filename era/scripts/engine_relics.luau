--!strict
--@builtin
local api = require("./api")

-- Dragon2Summon. Each pair is a unit and its weight. Preserve the final
-- inclusive roll of 100, which also chooses the last unit in a row.
local all = {26,10,82,10,83,10,27,10,68,10,69,10,155,5,151,5,154,5,196,5,133,5,134,5,135,5,132,5}
local undead = {68,45,69,25,154,20,196,10}
local fire = {82,60,83,20,155,10,135,10}
local forest = {26,70,27,20,151,10}
local ground: {{number}} = {
    undead, all, forest, {68,25,69,20,132,20,133,15,151,10,135,10},
    {168,50,26,35,135,15}, all, fire, fire, all, all,
}
local magic: {{number}} = {
    all, {134,100}, undead, forest, undead, {134,30,135,25,133,25,132,20},
    all, fire, {135,100}, {134,100},
}
local any = {26,27,151,82,83,155,68,69,154,196,168,134,135,133,132}

local function dragon(terrain: number, special: number): number
    if api.draw(1,100)>90 then return any[api.draw(0,#any-1)+1] end
    local weights = magic[special+1] or ground[terrain+1] or all
    local roll = api.draw(0,100)
    for i=1,#weights-1,2 do
        roll -= weights[i+1]
        if roll<0 then return weights[i] end
    end
    return weights[#weights-1]
end

local function relic(e: api.BattleRelic, r: api.BattleRelicResult)
    if e.item==142 and e.moment=="towers" then
        r.shots = if e.defending then 2+e.ballistics else 0
    elseif e.item==159 then
        if e.moment=="morale" then
            r.cheerful = e.dragon
        elseif e.moment=="summon" then
            r.unit = dragon(e.terrain,e.magic)
            r.health = math.max(1,e.level*100)
        end
    end
end

-- DaylyCurse (0x755ABF) finishes the blessings, then visits each
-- hero in order for one Diamond Dragon gem and the Magic Wand.
local ids = require("./ids")
local gems = ids.resource.gems
local wand = ids.artifact.magicWand

-- MagicWonder (0x74E5B5). Each row starts with the modulus, followed
-- by pairs of artifact ID and inclusive lower bound in descending order.
local heads={35,19,25,21,19,20,16,22,13,23,10,123,7,24,5,44,3,124,1,36,0}
local necks={44,102,41,66,38,57,35,101,32,104,29,108,26,105,23,106,20,103,17,100,
    14,107,11,54,8,97,6,71,4,76,2,43,1,33,0}
local weapons={33,7,27,9,21,8,17,10,13,11,9,12,6,38,3,35,1,128,0}
local shields={31,13,25,15,18,14,14,16,10,17,6,18,3,39,1,34,0}
local rings={27,67,21,70,17,113,14,110,11,69,8,77,6,45,4,37,2,95,1,94,0}
local armor={17,25,12,27,9,26,7,28,5,29,3,30,2,40,1,31,0}
local boots={17,59,12,98,9,41,6,56,3,32,1,90,0}
local cloaks={25,68,19,58,15,99,12,109,9,42,7,83,5,55,3,78,1,72,0}
local trinkets={87,114,83,115,79,116,75,117,71,112,67,93,63,92,59,91,55,79,51,80,
    47,81,43,82,39,60,36,61,33,62,30,111,27,96,24,73,21,74,18,75,15,125,12,126,9,86,7,87,5,88,3,89,1,127,0}
type Target={slot:number, choices:{number}}
local pairsBySlot: {[number]: {Target}}={
    [9]={{slot=0,choices=heads},{slot=2,choices=necks}},
    [10]={{slot=3,choices=weapons},{slot=4,choices=shields}},
    [11]={{slot=6,choices=rings},{slot=7,choices=rings}},
    [12]={{slot=5,choices=armor},{slot=8,choices=boots}},
    [18]={{slot=1,choices=cloaks},{slot=12,choices=trinkets}},
}

local function replacement(choices: {number}): number
    local roll=api.draw(0,4095)%choices[1]
    for i=2,#choices,2 do
        if roll>=choices[i+1] then return choices[i] end
    end
    error("missing lower bound for artifact")
end

local function wandSlot(body: {read number}): number
    for _,slot in {9,10,11,12,18} do
        if body[slot]==wand then return slot end
    end
    return -1
end

local function hasDiamondDragon(e: api.Turn): boolean
    for slot=0,6 do
        if e.army[slot].unit==ids.creature.diamondDragon then return true end
    end
    return false
end

local function gifts(e: api.Turn, r: api.TurnResult)
    if e.phase~="begin" or e.player<0 then return end
    if e.subject=="summary" then
        r.walk="heroes"
        return
    end
    if e.subject~="hero" then return end
    local body=e.hero.inventory.body
    local slot=if e.relics[0] and api.profile.advanced_classes==nil then wandSlot(body) else -1
    -- A blessing floors a negative balance at zero. Even INT_MIN can
    -- be cleared with two ordinary, bounded adjustments.
    if e.step==0 or e.step==3 then
        local current=e.wallet.resources[gems]
        if current<2147483647 and hasDiamondDragon(e) then
            local credit=math.max(1,-current)
            r.payment.change[gems]=math.min(2147483647,credit)
            r.step=if credit>2147483647 then 3 elseif slot>=0 then 1 else 0
            return
        end
    end
    if slot<0 then return end
    local pair=pairsBySlot[slot]
    for i=math.max(1,e.step),2 do
        local target=pair[i]
        local current=body[target.slot]
        if current<0 or current>128 then continue end
        r.equip.slot,r.equip.item=target.slot,replacement(target.choices)
        -- A reserved result ends the pair, including when the item
        -- would stay the same. Never draw for slot two until then.
        if i==1 then r.step=2 end
        return
    end
end

return {onBattleRelic=relic,onTurn=api.at(3500,gifts)}
