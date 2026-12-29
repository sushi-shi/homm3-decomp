--!strict
--@library
local api = require("./api")
local object = require("./ids").object
local skills = require("./ac_skills")
local say = require("./text_ac_advanced_classes_skills").say

local ranks = {"Basic","Advanced","Expert","Master","Grandmaster"}
local blows = {[0]="01l","02m","03h"}

-- The Market of Time, lines 35109 to 35299.
local function time(e: api.TimeMarket,r: api.TimeMarketResult)
    r.accept,r.cancel=say("AC_Misc.Time_Market_Button3"),say("AC_Misc.Time_Market_Button4")
    if e.phase=="welcome" then
        r.text=say("AC_Misc.Time_Market_Welcome")
        return
    elseif e.phase=="choose" then
        r.text=say("AC_Misc.Time_Market_Input"..api.draw(1,2))
        return
    end
    local name=skills.name(e.skill)
    if e.phase=="forgotten" then
        local verdict=if e.count>15 then 4 elseif e.count>7 then 3 elseif e.count>3 then 2 else 1
        r.text=say("AC_Misc.Time_Market_Main3",{skill=name,perform=say("AC_Misc.Time_Market_perform"..verdict)})
        r.accept,r.cancel=say("AC_Misc.Time_Market_Button5"),say("AC_Misc.Time_Market_Button6")
        r.sounds[0]="Quest.wav"
        return
    end
    -- The first look is free and tells the rank. Later ones tell the rank before
    -- the blow.
    local poor=e.gold<1000
    local hits=math.max(0,e.count-(if poor then 2 else 1))
    r.text=say(if poor then "AC_Misc.Time_Market_No_Gold" else "AC_Misc.Time_Market_Main2",
        {skill=name,level=say("AC_Misc."..ranks[e.rank]),hits=hits,amount=hits*1000})
    if poor then return end
    r.go=true
    if e.count<2 then return end
    local roll=api.draw(0,2)
    r.cost=1000
    r.lower=roll==2
    r.sounds[0]=(if e.helmet then "wood vs metal" else "wood weapon vs leather")..blows[roll]..".wav"
    r.sounds[1]="LM115e.wav"
end

-- A direct monster approach has a second roll after the dismissal check.
-- Keep the draw for the month on a successful chest search, even if the
-- chest contains an artifact. A bank uses only the second month draw.
local function plunder(e: api.AdventureQuote, r: api.AdventureQuoteResult)
    local c, site, goods = e.leader.career, e.visit, e.goods
    if c.level < 4 or (c.path ~= 4 and c.path ~= 5) then return end
    local target = site.object
    if target == object.monster then
        if c.path ~= 4 or c.level < 5 then return end
    elseif target == object.treasureChest then
        if site.subtype ~= 0 then return end
    elseif target ~= object.artifact and target ~= object.campfire and target ~= object.creatureBank
        and target ~= object.mine and target ~= object.resource then return end
    if api.draw(0,100) < 50 then
        local step = goods.saved - goods.movement
        if step > 0 then r.refund = if step < 150 then step else step - step//2 end
    elseif goods.kind == "bank" then
        api.draw(0,e.month)
        r.increase = (1 + api.draw(0,e.month))*1000
    elseif target == object.treasureChest then
        api.draw(0,e.month)
        if goods.kind == "chest" then r.increase += 1 + api.draw(0,2) end
    elseif goods.kind == "fire" or goods.kind == "pile" then
        r.increase = api.draw(0,e.month)
    end
end

-- 35045: the resources of today against those at the end of the last turn.
local function report(changes: {read number}): string
    local values: {[string]: string | number}={}
    for i=0,6 do values["Y"..40+i]=changes[i] end
    return say("AC_Misc.No_Kingdom_Overview",values)
end

return {time=time,plunder=plunder,report=report}
