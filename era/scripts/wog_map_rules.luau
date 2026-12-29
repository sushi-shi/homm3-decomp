--!strict
--@setting 4194304
--@script 77
--@option 111&1 112&2 113&4 114&8 115&16 116&32 117&64 118&128 119&256 120&512 121&1024 122&2048 123&4096
--@option 124&8192 125&16384 126&32768 127&65536 128&131072 129&262144 130&524288 239&1048576 101=2
--@option 101&2097152=0 101&4194304=4 101&18874368=1 101&20971520=3 230&8388608
--@without 101=5
-- WoG 101. Bits 0..20 are the individual rules in the menu's order.
-- 21 opens the picker. 22 draws up to two from the checked rules.
-- 23 shows the result when starting the map. A save retains the final choice.
-- With 24 the picker opens without marks, and the two come from all rules.
local api = require("./api")
local say = require("./text_wog_77").say
local shuffle = require("./wog").shuffle

local function active(mask: number, bit: number): boolean
    return bit32.btest(mask,2^bit)
end

-- What the message at the start and the one before the quest log say (lines 261-292).
local function story(mask: number, log: boolean): string
    local parts: {string} = {}
    for bit = 0,20 do
        if active(mask,bit) then table.insert(parts,say("wog.101.description." .. tostring(bit))) end
    end
    if #parts==0 then return "" end
    local endl = say("wog.endl")
    return say("wog.101.description.head") .. table.concat(parts,endl .. say("wog.101.description.also"))
        .. (if log then endl .. endl .. say("wog.101.description.papyrus") else "")
end

local function rules(e: api.MapCharter,r: api.MapCharterResult,setting: number)
    local eligible=0
    r.heading[0],r.heading[1]=say("wog.101.dlg.title0"),say("wog.101.dlg.title1")
    for n=0,20 do
        local title=say("wog.101.dlg." .. tostring(n))
        if n==19 and e.conflux or n==20 and not e.banner then
            title ..= " " .. say("wog.101.dlg.disabled")
        else
            eligible+=2^n
            r.eligible[n]=true
        end
        r.title[n]=title
    end
    r.announce=active(setting,23)
    if e.selected>=0 then
        r.mask=e.selected
        r.story=story(r.mask,e.log)
        return
    end
    r.mask=bit32.band(eligible,setting)
    if active(setting,22) then
        local pool: {number}={}
        -- Lines 119 to 128. Mode 3 ignores the marks. Mode 4 draws
        -- nothing when no eligible rule is checked.
        local choices=if active(setting,24) then eligible else r.mask
        for bit=0,20 do
            if active(choices,bit) then table.insert(pool,bit) end
        end
        shuffle(pool)
        r.mask=0
        for k=1,math.min(2,#pool) do r.mask+=2^pool[k] end
    elseif active(setting,21) then
        -- A rule that is not allowed here can have a mark, which is ignored afterwards.
        r.prompt=true
        r.mask=if active(setting,24) then 0 else bit32.band(setting,2097151)
    end
end

local function creature(e: api.RuleCreature,r: api.RuleCreatureResult)
    local id=e.id
    if id<0 or (id>=145 and id<=149) or (id>=174 and id<=191)
       or (id>=122 and id<=128 and id%2==0) then return end
    if active(e.mask,1) then r.speed=math.clamp(e.maximum-e.speed+3,3,1000) end
    r.doubleStrike=active(e.mask,4)
    r.breath=active(e.mask,17)
    r.ground=e.flying and active(e.mask,0)
    if e.shooting and active(e.mask,18) then
        r.melee=true
        r.health=math.min(2147483647,e.health*3//2)
    end
end

local elite: {[number]:number} = {[13]=150,[27]=151,[41]=152,[55]=153,[69]=154,
    [83]=155,[97]=156,[111]=157,[131]=158}

local function company(e: api.RuleCompany,r: api.RuleCompanyResult)
    if active(e.mask,5) then r.quantity=math.max(e.count,math.min(100000,e.count*104//100)) end
    if active(e.mask,14) then r.unit=elite[e.creature] or e.creature end
    if active(e.mask,6) and e.level>0 and e.creature~=140 and e.creature~=142 and
            e.creature~=112 and e.creature~=127 then
        r.companion=if e.neutral then 112 else 140
        r.stock=12
    end
end

local sites: {[number]:boolean}={}
for _,id in {12,17,29,32,39,47,51,53,55,57,58,60,61,79,82,88,94,100,101,
             102,104,105,107,109,112,113} do sites[id]=true end
local function ambush(e: api.AdventureEnter, r: api.AdventureEnterResult)
    local site = e.visit
    if not active(e.mapRules,16) or site.origin == "adjacent" or e.lastRaid == site.day then return end
    if not sites[site.object] or api.draw(0,if site.human then 15 else 63) ~= 0 then return end
    local week = (site.day - 1) // 7 + 1
    r.enemy = if e.water then 115 else 143
    r.rememberRaid = true
    r.count = math.clamp((site.level + week)*10, 1, 1000000)
    r.text=say(if e.water then "wog.127.water" else "wog.127.land",{heroName=e.name})
    if not e.water then
        r.payment.change[6] = r.count*10 + 300
        r.found=say("wog.127.treasure")
    end
end

-- A computer player has to climb twice as high for the same artifact (line 579).
local function reward(e: api.HeroLevel,r: api.HeroLevelResult)
    if e.setup or not active(e.mapRules,15) then return end
    if e.phase ~= (if e.human then "batch" else "enter") then return end
    local count = e.level-e.previous
    if count <= 0 or count > 75 then return end
    r.action = "gifts"
    for i=0,count-1 do
        r.qualities[i] = math.clamp(1+(e.previous+i+1)//(if e.human then 6 else 12),1,4)
    end
    if e.interactive then
        r.single=say("wog.126.title",{hero=e.name,artifact=say("wog.126.art0")})
        r.multiple=say("wog.126.title",{hero=e.name,artifact=say("wog.126.art1")})
    end
end

local function pair(e: api.RulePair,r: api.RulePairResult)
    r.text=say("wog.119.find",{artName=e.item})
end

local function banner(e: api.RuleBanner,r: api.RuleBannerResult)
    if e.difficulty>2 then r.unit=150+e.town
    else r.unit=e.defenders[5+e.difficulty//2+(1-e.difficulty%2)*7] end
    r.grow=e.week%2==1 and not (e.week==3 and e.difficulty%2==1)
end

return {onMapCharter=rules,onRuleCreature=creature,onRuleCompany=company,
        onAdventureEnter=api.at(770,ambush),onHeroLevel=api.at(600,reward),onRulePair=pair,onRuleBanner=banner}
