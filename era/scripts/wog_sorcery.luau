--!strict
--@script 55
--@option 23
-- WoG 23 (script 55). Sorcery tells what is inside of objects near the hero, visits
-- some from afar and makes piles and chests bigger. The original's helper returns
-- the squared distance.
local api = require("./api")
local ids = require("./ids")
local say = require("./text_wog_55").say
local ob = ids.object
local NONE, GOLD, ART, SPELL, EXPERIENCE, SKILL, PRIMARY = -1, 6, 8, 9, 17, 20, 31
local SMALL_GOLD, SORCERY_EXPERT = 36, 80

local reveal = {
    [ob.shrineOfMagicIncantation]=true, [ob.shrineOfMagicGesture]=true, [ob.shrineOfMagicThought]=true,
    [ob.witchHut]=true, [ob.treeOfKnowledge]=true, [ob.creatureBank]=true, [ob.crypt]=true,
    [ob.dragonUtopia]=true, [ob.derelictShip]=true, [ob.shipwreck]=true, [ob.university]=true,
}
local remote = {
    [ob.learningStone]=true, [ob.starAxis]=true, [ob.gardenOfRevelation]=true,
    [ob.windmill]=true, [ob.waterWheel]=true, [ob.mysticalGarden]=true,
}
-- WOG_OBJ_WAREHOUSE. Line 104 leaves it out, so computers do not take one from afar.
local WAREHOUSE = 142

-- FU5020
local function some(kind: number, count: number): string
    return `\{{count}} ` .. say(123049 + 2*kind + math.clamp(count-1, 0, 1))
end

-- FU5036
local function class(id: number, rarity: number): string
    if id >= 146 and id <= 155 then return say(123101) end
    local kinds = {[2]=123097, [4]=123098, [8]=123099, [16]=123100}
    if kinds[rarity] then return say(kinds[rarity]) end
    return say(if id == 0 then 123094 elseif id == 2 then 123095
        elseif id >= 3 and id <= 6 then 123096 else 123093)
end

-- WOG_23_CalculateResourceBonus
local function bonus(kind: number, level: number, mastery: number): number
    if mastery < 2 then return 0 end
    local common = kind == 0 or kind == 2 or kind == GOLD
    return math.max(1, level // (if common then 4 else 6)) + (if mastery > 2 then 1 else 0)
end

type Picture = {number}
local function show(r: api.AdventureLookResult, prompt: string, first: Picture?, second: Picture?)
    r.action, r.prompt = "inspect", prompt
    for i, one in {first or {NONE,NONE}, second or {NONE,NONE}} do
        r.pictures[i-1].kind, r.pictures[i-1].id = one[1], one[2]
    end
end

local function guarded(e: api.AdventureLook): string
    return if e.guards == "" then "" else `\n\n{e.guarded}:\n{e.guards}`
end

local function inspect(e: api.AdventureLook, r: api.AdventureLookResult)
    local object, id, amount = e.object, e.item, e.amount
    local thing = class(id, e.rarity)
    if object == ob.artifact then
        show(r, e.text .. "\n\n{" .. thing .. "}" .. guarded(e), {ART,id})
    elseif object == ob.resource then
        local extra, scale = bonus(id, e.level, e.mastery), if id == GOLD then 100 else 1
        local pile = some(id, amount*scale)
        show(r, (if extra > 0 then `\{{extra*scale} + {pile}}` else `\{{pile}}`) .. guarded(e),
            {id,amount*scale})
    elseif object == ob.spellScroll then
        show(r, e.text .. ":\n" .. e.label .. guarded(e), {SPELL,id})
    elseif object == ob.treasureChest then
        if e.subtype > 0 and (api.profile.wog_chest ~= nil or api.profile.wog_chest_ii ~= nil) then
            if e.subtype == 1 then show(r, say(if e.x%4 == 0 and e.y%4 == 0 then 123102 else 123103)) end
        elseif e.award == "artifact" then
            show(r, say(123012), {ART,id})
        else
            show(r, say(123011), {GOLD,amount}, {EXPERIENCE,amount-500})
        end
    elseif object == ob.scholar then
        if api.profile.es_scholars ~= nil then return end
        if e.award == "primary" then
            show(r, say(if id < 2 then 123006 else 123005+id), {PRIMARY+id,1})
        elseif e.award == "skill" then
            show(r, say(123009), {SKILL,id*3+3+(if e.rank < 3 then e.rank else 0)})
        else
            show(r, say(123010), {SPELL,id})
        end
    elseif object == ob.campfire then
        show(r, e.name, {GOLD,amount*100}, {id,amount})
    elseif object == ob.newWogObjects and e.subtype == 0 then
        local text = if e.known then say(123044,{Z2=e.label}) else e.label
        if e.award == "none" then text = say(123045) end
        show(r, say(123046,{Z2=text}), if e.award == "none" then nil else {SPELL,id})
    elseif object == ob.shipwreckSurvivor then
        show(r, say(123048,{Z2=thing}), {ART,id})
    elseif object == ob.flotsam then
        local text = say(123069,{Z2=say(if amount == 0 then 123065 else 123065+amount)})
        if amount == 1 then
            show(r, text, {0,5})
        elseif amount == 2 then
            show(r, text, {0,5}, {GOLD,200})
        elseif amount == 3 then
            show(r, text, {0,10}, {GOLD,500})
        else
            show(r, text)
        end
    elseif object == ob.seaChest then
        local name = e.name .. "\n"
        if e.award == "artifact" then
            show(r, say(123073,{Z1=name,Z2=thing}), {SMALL_GOLD,1000}, {ART,id})
        elseif e.award == "resource" then
            show(r, say(123072,{Z1=name}), {GOLD,1500})
        else
            show(r, say(123071,{Z1=name}))
        end
    elseif object == ob.oceanBottle or object == ob.sign then
        show(r, if e.text == "" then say(123029) else e.text)
    elseif object == ob.wagon then
        if e.award == "artifact" then
            show(r, say(123019,{Z2=thing}), {ART,id})
        elseif e.award == "resource" then
            show(r, say(123018,{Z2=some(id,amount)}), {id,amount})
        else
            show(r, say(123020))
        end
    elseif object == ob.corpse then
        if e.award == "none" then show(r, say(123021)) else show(r, say(123022,{Z2=thing}), {ART,id}) end
    elseif object == ob.leanTo then
        if amount < 1 then
            show(r, say(123017,{Z2=say(123016)}))
        else
            show(r, say(123017,{Z2=some(id,amount)}), {id,amount})
        end
    elseif object == ob.warriorsTomb then
        if e.award == "none" then show(r, say(123041)) else show(r, say(123040,{Z2=thing}), {ART,id}) end
    elseif remote[object] or object == WAREHOUSE then
        -- An empty garden counts as seen from now on.
        r.seen = object == ob.mysticalGarden and amount <= 0
        if e.mastery > 2 and not e.mine or amount > 0 then
            local prize = {id, math.max(amount,0)}
            if e.mastery > 2 then
                show(r, say("wog.23.remote",{objName=e.name}), {SKILL,SORCERY_EXPERT}, prize)
                r.action = "visit"
            else
                show(r, e.name .. "\n\n" .. say("wog.notVisited"), prize)
            end
        end
    end
end

local function look(e: api.AdventureLook, r: api.AdventureLookResult)
    if e.phase ~= "inspect" or not e.visible or not e.sameLevel or e.mastery == 0 then return end
    -- WOG_23_CanReachObject
    local range = e.level//5 + 2 + e.mastery*2
    if e.distanceSquared >= range*range then return end
    if reveal[e.object] then
        r.action = "reveal"
    elseif e.human then
        inspect(e, r)
    elseif remote[e.object] and e.mastery > 2 then
        -- DoAIEvent spends one movement point even on a remote visit.
        r.action, r.movement = "visit", 1
    end
    if r.action == "visit" and e.flagged then r.radius = 3 end
end

local function enrich(e: api.AdventureQuote, r: api.AdventureQuoteResult)
    local goods = e.goods
    if e.sorcery < 2 then return end
    if goods.kind == "chest" then
        r.increase = math.min(goods.limit - goods.quantity, e.sorcery - 1)
        return
    end
    if goods.kind ~= "pile" then return end
    local extra = math.min(goods.limit - goods.quantity, bonus(goods.resource, e.visit.level, e.sorcery))
    r.increase = extra
    if not e.visit.human or not e.notices or extra <= 0 then return end
    local rank = say(if e.sorcery == 2 then 123075 else 123076)
    if goods.resource == 7 then
        local total = goods.quantity + extra
        r.notice = say(123080, {Z5=e.name, Z1=rank, Y3=extra, ["Z-1"]=say(if extra == 1 then 123077 else 123078),
            Y1=total, Y8=e.visit.wallet.resources[7]+total, z31=say("wog.checkMithril")})
    else
        r.notice = say(123079, {Z5=e.name, Z1=rank, z30=say("wog.disableMsg"),
            Z2=some(goods.resource, extra*goods.unit)})
    end
end

return {onAdventureLook=api.at(550,look), onAdventureQuote=api.at(550,enrich)}
