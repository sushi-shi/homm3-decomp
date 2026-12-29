--!strict
--@setting 4194304
-- WoG 101. Bits 0..20 are the individual rules in the menu's order.
-- 21 opens the picker. 22 draws two from the checked rules (or all if empty).
-- 23 shows the result when starting the map. A save retains the final choice.
local api = require("./api")
local titles = {
    "Ground flyers and prevent retaliation", "Reverse creature speeds",
    "Sunday discounts", "Heroes leave Magic Plains", "All creatures strike twice",
    "Hero armies grow by 4% daily", "Extra troops in dwellings",
    "Start with at least 5000 experience", "Double original map artifacts",
    "Perpetual darkness", "Double hero movement", "Mines change every week",
    "Revisit training sites each month", "One Capitol per town",
    "Upgrade elite troops to level eight", "An artifact per level",
    "Rogue ambushes", "All creatures have breath attacks",
    "Shooters trade shooting for 50% health", "Grail in every town",
    "Warlord's Banners at town gates",
}

local function active(mask: number, bit: number): boolean
    return bit32.btest(mask,2^bit)
end

local function rules(e: api.MapCharter,r: api.MapCharterResult,setting: number)
    local eligible=0
    for i,title in titles do
        local n=i-1
        r.title[n]=title
        if n==19 and e.conflux or n==20 and not e.banner then continue end
        eligible+=2^n
        r.eligible[n]=true
    end
    r.announce=active(setting,23)
    if e.selected>=0 then
        r.mask=e.selected
        if e.toggle>=0 and r.eligible[e.toggle] then r.mask=bit32.bxor(r.mask,2^e.toggle) end
        return
    end
    r.mask=bit32.band(eligible,setting)
    if active(setting,22) then
        local pool: {number}={}
        local choices=if bit32.band(setting,2097151)==0 then eligible else r.mask
        for bit=0,20 do
            if active(choices,bit) then table.insert(pool,bit) end
        end
        r.mask=0
        for k=0,math.min(2,#pool)-1 do
            local pick=1+e.draw[k]%#pool
            r.mask+=2^pool[pick]
            table.remove(pool,pick)
        end
    else
        r.prompt=active(setting,21)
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
local function ambush(e: api.RuleVisit,r: api.RuleVisitResult)
    if not sites[e.object] or e.draw%(if e.human then 16 else 64)~=0 then return end
    r.enemy=if e.water then 115 else 143
    r.count=math.clamp((e.level+e.week)*10,1,1000000)
    if not e.water then r.gold=r.count*10+300 end
end

local function reward(e: api.RuleGift,r: api.RuleGiftResult)
    r.quality=math.clamp(1+e.level//(if e.human then 6 else 12),1,4)
end

local function banner(e: api.RuleBanner,r: api.RuleBannerResult)
    if e.difficulty>2 then r.unit=150+e.town
    else r.unit=e.defenders[5+e.difficulty//2+(1-e.difficulty%2)*7] end
    r.grow=e.week%2==1 and not (e.week==3 and e.difficulty%2==1)
end

return {onMapCharter=rules,onRuleCreature=creature,onRuleCompany=company,
        onRuleVisit=ambush,onRuleGift=reward,onRuleBanner=banner}
