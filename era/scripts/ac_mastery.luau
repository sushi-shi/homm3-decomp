--!strict
--@library
-- The number carried by a lasting spell is the magnitude its caster
-- supplied. Zero leaves the standard effect untouched.
local api=require("./api")
local spells=require("./ac_magic_data").spells

local function prepare(e:api.Grimoire,r:api.GrimoireResult)
    local h,m=e.leader,r.effects
    local ss=h.career.skills
    local power=math.clamp(h.primary[2]+r.gearBonus,1,1000)
    local v=m.values
    m.power,m.mana=power,math.clamp(e.mana,0,1000)
    if ss[14]>=4 then
        local gm=ss[14]==5
        v[11],v[13]=1,1
        v[21],v[22]=if gm then 2 else 3,if gm then 2 else 3
        v[26]=1
        v[29]=math.min(if gm then 65 else 50,power//2+(if gm then 20 else 10))
        v[31]=power//2+(if gm then 20 else 10)
        v[40],v[42],v[43]=1,5,3
        v[52]=math.min(if gm then 60 else 50,power//2+(if gm then 25 else 20))
        v[55]=power//2+(if gm then 30 else 20)
        v[56]=power//5+(if gm then 15 else 10)
        v[59],v[62],v[64]=1,1,30+power
        v[66]=power+(if gm then 10 else 0)
    end
    if ss[15]>=4 then
        local gm=ss[15]==5
        v[17],v[19],v[57],v[25]=2,2,2,1
        v[28]=power//10+(if gm then 8 else 5)
        v[30]=power//2+(if gm then 20 else 10)
        v[36],v[44],v[47]=1,math.min(100,25+power),if gm then 2 else 1
        v[51]=power//2+(if gm then 30 else 20)
        v[53],v[58]=1,math.min(100,20+power)
        v[60]=power+(if gm then 40 else 20)
        v[69]=power+(if gm then 10 else 0)
    end
    if ss[16]>=4 then
        local gm=ss[16]==5
        v[16],v[20]=if gm then 2 else 1,if gm then 2 else 1
        v[32]=power//2+(if gm then 20 else 10)
        v[35]=1
        local bonus=spells[37][7]*power+spells[37][11]+(if gm then 100 else 0)
        if h.spellSpecialty==37 then bonus*=if h.level>=50 then 4 else 2 end
        v[37]=bonus
        v[41],v[45]=math.max(1,m.mana),4
        v[48]=math.min(25,(2*power)//5+(if gm then 5 else 0))
        v[49]=math.max(1,power//2+(if gm then 10 else 0))
        v[61]=power//5+(if gm then 10 else 5)
        v[63],v[65]=130,if gm then 35 else 25
        v[68]=power+(if gm then 10 else 0)
    end
    if ss[17]>=4 then
        local gm=ss[17]==5
        v[10],v[12],v[14]=1,50,math.min(30,15+3*power//10)
        v[18],v[23],v[24]=if gm then 4 else 2,if gm then 4 else 2,1
        v[27]=(power+10)*(if gm then 15 else 10)
        v[33]=power//2+(if gm then 20 else 10)
        v[34],v[38],v[39]=15,1,power
        m.earthBonus=if gm then 15 else 5
        v[46],v[50],v[54]=if gm then 2 else 1,5,1
        v[67]=power+(if gm then 10 else 0)
    end
    if math.max(ss[14],ss[15],ss[16],ss[17])>=4 then v[15]=math.clamp(4*h.level,1,1000) end
    r.potency[15]=math.min(1000,r.potency[15]+2*e.arrowWins)
end

local function impact(e:api.SpellImpact,r:api.SpellImpactResult)
    local n,id,v=e.damage,e.spell,e.mastery
    r.visits,r.mine,r.burn=e.visits,e.mine,e.burn
    if n<=0 then return end
    if e.shock and e.roll[2]<10 then n=n*120//100 end
    if v>0 then
        if id==16 or id==20 then r.frost=v
        elseif id==18 or id==23 then r.crush=v
        elseif id==17 or id==19 or id==57 then r.shock=v
        elseif id==21 or id==22 then r.burn=math.min(2147483647,r.burn+n//v)
        elseif id==11 then
            r.frost=if e.tier<=3 then 1+e.roll[0]%2 elseif e.tier==4 then 1+e.roll[0]%3 else 2+e.roll[0]%4
            if e.mine and e.roll[1]<13 then
                n=1000+e.health*(10+e.power//2)//100
                r.mine=false
            end
        elseif id==13 then
            n*=if e.visits>=2 then 4 elseif e.visits==1 then 2 else 1
            r.visits=math.min(5,e.visits+1)
        end
    end
    r.damage=math.min(2147483647,n)
end

local function blow(e:api.EnchantedBlow,r:api.EnchantedBlowResult)
    local a,b,roll=e.attack,e.guard,e.roll
    local n=e.damage
    if n<=0 then return end
    if not e.preview and roll[0]<b[28] then
        r.damage=0
        return
    end
    n+=b[47]*e.troops
    if a[41]>0 then n+=a[41] end
    if e.response then n=n*(100+a[58])//100 end
    if e.morale then n=n*(100+a[49])//100 end
    if e.undead then n=n*(100+a[48])//100 end
    if e.defenderTier>e.attackerTier then
        n=n*math.max(0,100-a[50]*(e.defenderTier-e.attackerTier))//100
    end
    if a[45]>0 then n=n*(100-math.min(25,e.age*a[45]))//100 end
    n=n*math.max(0,100-e.curses*a[42])//100
    if not e.preview and roll[1]<25 then n=n*math.max(0,100-a[52])//100 end
    r.damage=math.clamp(n-b[27],0,2147483647)
    if e.preview then return end
    if b[46]>0 and e.hits%2==1 then r.armor=b[46] end
    if a[51]>0 and roll[2]<a[51] then r.steal=1+roll[3]%4 end
    r.avoid=not e.ranged and roll[4]<a[56]
    if e.defenderTier>=6 and roll[5]<a[55] then r.reduce=1+roll[6]%7 end
    if a[44]>0 and e.ranged then r.splash=math.min(2147483647,e.damage*a[44]//100) end
    if not e.ranged and roll[7]<b[29] then r.fire=e.defensePower end
    r.blind=roll[8]<a[60]
    r.slow=a[59]>0
    if e.kill then r.strength=a[43] end
    if a[39]>0 then
        r.leech=math.min(2147483647,math.min(e.defenderLife,e.damage)*(a[39]+(if e.kill then e.power else 0))//100)
    end
end

return {prepare=prepare,impact=impact,blow=blow}
