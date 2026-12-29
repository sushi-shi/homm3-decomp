--!strict
--@library
-- Partial sets are evaluated on distinct equipped pieces. A combined artifact
-- replaces its components, so the two arrangements can give different powers.
local api = require("./api")
local inventory = require("./inventory")
local tags = require("./text").tags
local sets: {[string]:{number}} = {
    dragon={41,42,43,44,39,40}, orbs={79,80,81,82}, tomes={86,87,88,89},
    honor={49,50,51,108}, fortune={45,46,47,48},
    light={103,13,22,25,9,98}, dark={104,14,20,26,8,56},
    basilisk={10,15,19,27}, veil={57,58,59}, pegasus={97,69,99},
    titan={12,18,24,30}, devil={11,17,23,29,101}, angels={31,32,33,34,35,36},
    eagle={63,64,65}, battle={7,16,100,28,21}, glass={52,53},
    mage={163,168,165}, warrior={161,162,169}, traveler={164,166,167},
    diplomacy={66,67,68}, magi={76,77,78},
}
local bonuses: {[string]: {[number]: {number}}}={
    dragon={[3]={0,0,3,3},[4]={4,1,1,1},[5]={1,4,1,1},[6]={2,2,2,2}},
    tomes={[2]={0,0,3,3},[3]={0,0,5,0}},
    light={[3]={0,0,3,3},[5]={2,2,2,2},[6]={4,4,4,4}},
    dark={[3]={0,0,3,3},[4]={2,0,0,0},[5]={2,2,2,2},[6]={4,4,4,4}},
    basilisk={[2]={0,0,0,2},[3]={2,2,2,2},[4]={3,3,3,3}},
    devil={[3]={1,1,1,1},[4]={2,2,0,0}},
    angels={[6]={2,2,2,2}},
    battle={[3]={2,2,0,0},[4]={1,1,1,1},[5]={2,2,2,2}},
    glass={[2]={1,1,1,1}},
    mage={[3]={3,3,3,3}}, warrior={[3]={3,3,3,3}}, traveler={[3]={3,3,3,3}},
}
-- 20131-20229. Both the Endless Bag and Purse belong to the minor pool.
local rarity: {[number]:number}={}
-- 95-98 as well: the Gold Tower Arrow is a minor artifact, the Magic Wand, the
-- Monster's Power and the Gate Key are major ones.
for group,items in {{112,114},{49,78,97,103,68,116,117,109,111,113,110,66,57,71,142},
                     {22,38,98,70,59,115,123,141,143,160},{108}} do
    for _,id in items do rarity[id]=group end
end
-- A piece also grants its own bonus, independently of any set.
local change: {[number]:{number}}={
    [58]={0,2,0,0},
    [135]={3,3,2,2},[138]={0,0,5,0},[161]={1,1,1,1},[162]={6,-3,-3,-3},
    [163]={0,2,0,0},[164]={1,0,1,0},[165]={-1,-1,6,0},[166]={1,1,1,1},
    [167]={-1,-1,-1,-1},[169]={1,1,0,0},[170]={0,0,3,3},
    -- 17919-17957 what a commander's items give to a hero.
    [146]={4,0,0,0},[147]={0,4,0,0},[148]={4,0,0,0},[149]={1,1,1,1},
    [151]={0,0,3,0},[152]={3,0,0,0},[154]={0,3,0,0},[155]={0,0,3,0},
}
-- 60-69 heroes can wear them: head 1, shoulders 2, neck 3, right hand 4,
-- left hand 5, torso 6, ring 7, feet 8.
local slots: {[number]:number}={[146]=4,[147]=6,[148]=4,[149]=1,[150]=3,[151]=8,[152]=2,[153]=7,[154]=5,[155]=7}
-- 15440, 15553 and 16542. The books also limit computer heroes to one worn copy.
local books={[86]=true,[87]=true,[88]=true,[89]=true}
local twins={[45]=true,[46]=true,[47]=true,[48]=true,[49]=true,[50]=true,[51]=true,
    [63]=true,[64]=true,[65]=true,[164]=true,[165]=true}

local function artifact(e: api.Artifact, r: api.ArtifactResult)
    -- 20126: every artifact costs 1000 more.
    r.cost+=1000
    r.rarity=rarity[e.id] or r.rarity
    r.slot=slots[e.id] or 0
    if books[e.id] then r.stowDuplicate="always"
    elseif twins[e.id] then r.stowDuplicate="human" end
end

local function count(worn:{read boolean},items:{number}):number
    local n=0
    for _,id in items do if worn[id] then n+=1 end end
    return n
end

local function eligible(key: string,human: boolean): boolean
    return human or not (key=="mage" or key=="warrior" or key=="traveler")
end

-- Week 35 grants the net equipment bonus again. Each copy contributes
-- its own stats, but each set threshold counts once, just as on equip.
local function combatPower(e: api.Equipment,worn: {boolean}): number
    if e.week~=35 then return 0 end
    local power=e.nativePower
    for slot=0,18 do
        local own=change[e.inventory.body[slot]]
        if own then power+=own[3] end
    end
    for key,thresholds in bonuses do
        if not eligible(key,e.human) then continue end
        local pieces=count(worn,sets[key])
        for need,bonus in thresholds do
            if pieces>=need then power+=bonus[3] end
        end
    end
    return math.clamp(power,0,249)
end

-- The other slots are identical on either side of the change. A threshold
-- is crossed only when the first copy goes on or the last comes off.
local function equipment(e:api.Equipment,r:api.EquipmentResult)
    local worn=inventory.worn(e.inventory,e.slot)
    if e.phase=="combat" then
        r.extraPower=combatPower(e,worn)
        return
    end
    if e.phase=="restore" then
        if worn[168] then r.morale,r.luck=1,1 end
        if count(worn,sets.angels)>=5 then r.morale+=1 end
        return
    end
    local id=e.changed.item
    local sign=if e.phase=="equip" then 1 else -1
    local own=change[id]
    if own then
        for i,v in own do r.stats[i-1]=sign*v end
    end
    if worn[id] then return end
    if id==168 then r.morale,r.luck=sign,sign end
    for key,items in sets do
        if not table.find(items,id) then continue end
        if not eligible(key,e.human) then return end
        local n=count(worn,items)+1
        local bonus=bonuses[key]
        if bonus and bonus[n] then
            for i,v in bonus[n] do r.stats[i-1]+=sign*v end
        end
        if key=="angels" and n==5 then r.morale=sign end
        return
    end
end

-- 38478. The Titan's Thunder, the Angelic Alliance and the Bow of the
-- Sharpshooter have the names of their parts in the description already.
local listed={"dark","light","dragon","devil","battle","honor","orbs","fortune","basilisk","tomes","traveler","mage",
    "warrior","pegasus","veil","diplomacy","eagle","glass"}
local function list(e: api.ArtifactRecipe, r: api.DetailNote)
    local id = e.item
    local pieces: {number} = {}
    local heading = ""
    for _,key in listed do
        if table.find(sets[key],id) then
            pieces = table.clone(sets[key])
            break
        end
    end
    if #pieces == 0 then
        if e.product < 0 or e.count == 0 or table.find(sets.titan,id)
            or table.find(sets.angels,id) or (id>=60 and id<=62) then return end
        if not e.named then heading = "\n\n{~red}" .. api.name("artifact",e.product) .. "{~}" end
        for i=0,e.count-1 do table.insert(pieces,e.parts[i]) end
    end
    table.sort(pieces)
    local bag = e.inventory
    local worn = inventory.worn(bag)
    local packed: {boolean} = {}
    for slot=0,63 do packed[bag.pack[slot]]=true end
    local lines = {heading, ""}
    for _,item in pieces do
        local color = if worn[item] then "LightGreen" elseif packed[item] then "Orange" else "Grey"
        table.insert(lines,"{~" .. color .. "}" .. api.name("artifact",item) .. "{~}")
    end
    r.text = tags(table.concat(lines,"\n"))
end

local function efficiency(h: api.Adventurer):number
    local n=count(h.worn,sets.honor)
    return if n>=4 then 40 elseif n==3 then 10 else 0
end

-- 19485. How much luck this hero takes from every enemy stack.
local function omen(h: api.Adventurer): number
    local n=if count(h.worn,sets.fortune)>=3 then 1 else 0
    for _,id in {47,14,63} do
        if h.worn[id] then n+=1 end
    end
    return math.min(n,3)
end

-- Dead in the original (never called, 14735 and 14741 leave first): parts of two
-- sets should have taken morale and luck from the enemy as well, one point each.
local function dread(h: api.Adventurer): (number,number)
    local honor,fortune=count(h.worn,sets.honor),count(h.worn,sets.fortune)
    local morale=(if honor>=3 then 1 else 0)+(if fortune>=2 then 1 else 0)
    local bad=(if honor>=2 then 1 else 0)+(if fortune>=3 then 1 else 0)
    return morale,bad
end

local function battle(e:api.BattleTraining,r:api.BattleTrainingResult)
    r.omen=omen(e.leader)
end

return {artifact=artifact,equipment=equipment,list=list,efficiency=efficiency,battle=battle,dread=dread,
    count=count,sets=sets}
