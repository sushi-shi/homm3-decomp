--!strict
--@library
-- What a hero finds in the morning and after a battle: the growth of a
-- Grandmaster Adventurer's army, the daily goods of artifacts and specialists,
-- and the prizes of sets.
local api=require("./api")
local relics=require("./ac_relics")
local say=require("./text_ac_advanced_classes_skills").say
local tags=require("./text").tags
local count,sets=relics.count,relics.sets

local growth={
    {25,15,10,8,6,4,1},{30,20,14,11,8,6,1},{40,25,18,14,10,8,2},
    {50,30,21,17,12,10,2},{60,35,25,20,15,12,3},{70,40,30,25,20,15,4},
}

local function estatesHero(id: number): boolean
    return id==15 or id==18 or id==47 or id==52 or id==79 or id==94 or id==143
end

local function day(e:api.CareerDay,r:api.CareerDayResult)
    local h=e.leader
    r.unit,r.picture=-1,-1
    if e.phase=="growth" then
        -- 8564, every Monday.
        if h.career.path~=4 or h.career.level~=5 then return end
        local bonus=if count(h.worn,sets.traveler)==3 then h.victories[2]//20 else 0
        for i=0,6 do
            local group=e.troops[i]
            if group.unit<0 or group.count==0 then continue end
            -- Above five percent the limits of the bare class return.
            local limits=growth[bonus+1] or growth[1]
            local n=group.count*(3+bonus)//100
            if group.level<7 then
                n=math.min(n,limits[group.level+1])
                r.gathered[group.level]+=n
            end
            r.extra[i]=n
        end
    elseif e.phase=="firebird" then
        -- 10154, Ignissa.
        if h.hero==130 and h.human and h.level>=5 then r.unit,r.recruits=130,1 end
    elseif e.phase=="estates" then
        -- 10178, every day. Only Sephinroth's grows with the level.
        if estatesHero(h.hero) then
            r.goods[api.draw(0,5)]=if h.hero==94 then h.level//10+1 else 1
        end
    elseif e.phase=="statue" then
        -- 16135
        if not h.worn[133] then return end
        for i=0,6 do
            local group=e.troops[i]
            if group.unit>=0 and group.living then r.extra[i]=group.count*103//100-group.count end
        end
    elseif e.phase=="pendant" then
        -- 16720
        if not h.worn[107] then return end
        r.experience=1000
        if h.human then r.text,r.picture,r.item=say("AC_Misc.Pendant_of_Recall"),17,1000 end
    elseif e.phase=="stores" then
        -- 19420, once a day for all heroes of all players. A worn cart brings one
        -- more, so two in all, and every piece works in the backpack.
        local kinds={4,5,1,2,3,0,6,6,6}
        local amounts={1,1,1,2,1,2,1000,750,500}
        for i,resource in kinds do
            local s=e.supplies[i-1]
            r.goods[resource]+=(s.total-s.worn)*amounts[i]
            if i==4 or i==6 then r.goods[resource]+=s.worn end
        end
        -- Worn Cornucopias already pay through the game's regular income.
        local horn=e.supplies[9]
        local packed=math.max(0,horn.total-horn.worn)
        for _,resource in {4,5,1,3} do r.goods[resource]+=5*packed end
    else
        -- 19670, the Glyph of Gallantry.
        if not h.worn[51] or not h.human then return end
        for _=0,30 do
            local slot=api.draw(0,6)
            local group=e.troops[slot]
            if group.unit<0 or group.count==0 or group.level>=6 then continue end
            local base,more={10,7,5,3,2,1},{13,10,8,6,4,2}
            r.extra[slot]=base[group.level+1]+api.draw(0,more[group.level+1])
            r.text=tags(say("AC_Warmachine.Glyph_of_Gal_Creatures",{crname=e.names[slot],heroname=e.name}))
            return
        end
    end
end

-- 16426. The pieces of a class wait for a pure Master of this class, or for
-- anybody with the full Adventurer's Fidelity.
local classes={{161,162,169},{163,168,165},{164,166,167}}
local function claim(e:api.BattlePrize,r:api.BattlePrizeResult)
    local h=e.leader
    if h.level<20 or not h.human then return end
    local lucky=count(h.worn,sets.fortune)==4
    for i,items in classes do
        local path=2^(i-1)
        if not lucky and (h.career.path~=path or h.career.level<4) then continue end
        local roll=api.draw(0,99)
        if h.career.level==5 and bit32.btest(h.career.path,path) then roll+=1 end
        -- Dead in the original (never true, 16443, 16477, 16512): Battle_Commander_On should add
        -- another point, but no script sets it.
        local commander=false
        if commander then roll+=1 end
        if h.worn[47] then roll+=1 end
        if roll<98 then continue end
        for _,id in items do
            if bit32.btest(e.claimed,2^(id-161)) then continue end
            r.relic=id
            r.text,r.picture,r.item=say("AC_Misc.Class Sets"),8,id
            return
        end
    end
end

-- Dead in the original (never true, 9674): after a battle in which Thunar has
-- summoned Earth Elementals some of them should join the army. The trigger that
-- notes the spell (9664) leaves at its first line.
local thunarSummoned=false

local function prize(e:api.BattlePrize,r:api.BattlePrizeResult)
    local h=e.leader
    r.resource,r.stat,r.relic,r.picture,r.unit=-1,-1,-1,-1,-1
    if e.phase=="summoner" then
        if thunarSummoned then r.unit,r.recruits=113,h.primary[2]//7+api.draw(0,3)+1 end
    elseif e.phase=="cornucopia" then
        -- 14299 and 14331. The hero does not have to win.
        if not h.worn[140] then return end
        local n=h.level//10+1
        r.resource=api.draw(0,6)
        r.amount=if r.resource<6 then api.draw(0,3)+n else n*500+1000+api.draw(0,1500)
        r.text=say("AC_Misc.Cornucopia Set",{["Z-10"]=e.name})
        r.picture,r.item=r.resource,r.amount
    elseif e.phase=="tomes" then
        -- 14368-14371 give 1000 plus one percent of experience in steps of five.
        if count(h.worn,sets.tomes)<4 then return end
        local n=math.min(e.experience,15000000)
        r.experience=(n*120//100-n)//100*5+1000
        r.text=say("AC_Misc.Elemental Set",{["Z-10"]=e.name})
        r.picture,r.item=17,r.experience
    elseif e.phase=="trophy" then
        -- 14377
        if count(h.worn,sets.battle)<5 or api.draw(0,100)>=30 then return end
        r.stat=api.draw(0,3)
        r.text=say("AC_Misc.Battle Mages Set",{["Z-10"]=e.name})
        r.picture,r.item=31+r.stat,1
    elseif e.phase=="relic" then
        claim(e,r)
    elseif e.phase=="medal" then
        -- 19374. The reward goes to the hero who cleared the bank.
        if not h.worn[66] then return end
        r.resource,r.amount=6,1000+200*h.level
        if h.worn[67] and h.worn[68] then r.amount*=2 end
        r.text=say("AC_Misc.Statesman's Medal Bonus",{gold=r.amount})
    else
        -- 19565
        if api.draw(0,99)>25 or not h.worn[59] then return end
        r.movement=250
        r.text=say("AC_Misc.Polarity_Boots_Bonus")
    end
end

return {day=day,prize=prize}
