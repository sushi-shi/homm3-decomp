--!strict
-- WoG 102. Weekly gifts, troop upgrades and optional one-off trades.
local api = require("./api")
local ids = require("./ids")
local a,m = ids.artifact,ids.creature
local gifts = {a.birdOfPerception,a.sphereOfPermanence,a.orbOfVulnerability,a.pendantOfLife,a.pendantOfDeath}
local creatures = {m.royalGriffin,m.mightyGorgon,m.archMage,m.sprite,m.zombie}
local limits = {2147483647,1000,500,250,100}
local shooters = {m.archer,m.woodElf,m.gremlin,m.gog,m.beholder,m.orc,m.lizardman,m.airElemental}
local holy = {25,37,38,41,48}

local function toggle(e: api.GearToggle, r: api.GearToggleResult)
    for i,id in gifts do if id==e.item then r.mask=2^(i+6) end end
end

local function teach(e: api.WeeklyGear, r: api.WeeklyGearResult, wisdom: number)
    local options: {number} = {}
    for _,id in holy do if not e.spells[id] then table.insert(options,id) end end
    if #options==0 then return end
    local id = options[1+e.roll[0]%#options]
    if e.human and ((id==25 and wisdom==0) or ((id==38 or id==48) and wisdom<2)) then return end
    r.spell=id
end

local function weekly(e: api.WeeklyGear,r: api.WeeklyGearResult)
    local w = e.worn
    local factor = if w[a.surcoatOfCounterpoise]>0 then 2 else 1
    local limit = limits[e.difficulty+1]
    if e.phase==0 then
        local wisdom = e.skills[ids.skill.wisdom]
        local quantities = {6,1+math.max(0,e.defense)//10,1+wisdom,24,12}
        local total,free = 0,0
        local present: {[number]: boolean} = {}
        for j=0,6 do
            local stack = e.troops[j]
            if stack.count==0 then free+=1 else present[stack.unit]=true end
        end
        for i,id in gifts do
            if w[id]>0 and (not e.human or not bit32.btest(e.disabled,2^(i+6))) then
                if not present[creatures[i]] then
                    if free==0 then continue end
                    free-=1
                end
                r.gifts[i-1].unit,r.gifts[i-1].count = creatures[i],quantities[i]*factor*w[id]
                total += r.gifts[i-1].count
            end
        end
        for j=0,6 do
            local troop = e.troops[j]
            local unit = troop.unit
            total += troop.count
            if w[a.pendantOfSecondSight]>0 and table.find(shooters,unit) then
                r.units[j] = if unit==m.airElemental then m.stormElemental else unit+1
            end
            if w[a.pendantOfFreeWill]>0 then
                if unit==m.peasant then r.units[j]=m.rogue
                elseif unit==m.goldGolem then r.units[j]=m.diamondGolem
                elseif unit==m.ironGolem then r.units[j]=if factor==2 then m.diamondGolem else m.goldGolem
                elseif unit==m.stoneGolem then r.units[j]=if factor==2 then m.goldGolem else m.ironGolem end
            end
        end
        if w[a.deadMansBoots]>0 and not e.spareBoots then r.artifact=a.deadMansBoots end
        if w[a.pendantOfTotalRecall]>0 then r.experience=1000*factor end
        r.gold = math.min(2147483647, math.min(2147483647,total*15*factor,limit*100)*w[a.emblemOfCognizance])
        if w[a.stoicWatchman]>0 then r.reveal=if factor==2 then 42 else 30 end
        if w[a.pendantOfHoliness]>0 and w[a.spellBook]>0 then teach(e,r,wisdom) end
        if w[a.pendantOfDispassion]>0 then r.knowledge=factor end
        if w[a.targOfTheRampagingOgre]>0 then r.enemy,r.count=m.ogre,30*factor end
    elseif not e.human then return
    elseif e.phase==1 and w[a.bootsOfPolarity]>0 then
        r.spend,r.movement = a.bootsOfPolarity,1700*factor
        r.prompt = "Trade the Boots of Polarity for " .. tostring(r.movement) .. " movement points?"
    elseif e.phase==2 and w[a.garnitureOfInterference]>0 then
        local choices: {number} = {}
        for id=14,17 do
            if e.skills[id]<3 and (not e.full or e.skills[id]>0) then table.insert(choices,id) end
        end
        if #choices>0 then
            r.spend, r.lesson = a.garnitureOfInterference,choices[1+e.roll[1]%#choices]
            r.prompt = "Trade the Garniture of Interference for a rank of magic?"
        end
    elseif e.phase==3 and w[a.diplomatsRing]>0 then
        for j=0,6 do
            local stack=e.troops[j]
            if stack.count>0 and stack.level==0 then
                r.extra[j] = math.min(2147483647-stack.count,math.min(stack.count,limit)*factor)
                r.spend,r.prompt = a.diplomatsRing,"Trade the Diplomat's Ring for more first-level troops?"
            end
        end
    elseif e.phase==4 and w[a.orbOfInhibition]>0 then
        local slots: {number} = {}
        for j=0,6 do
            if e.troops[j].count>0 and bit32.band(e.flags[j],98304)~=98304 then table.insert(slots,j) end
        end
        if #slots==0 then return end
        local j=slots[1+e.roll[2]%#slots]
        local twice = not bit32.btest(e.flags[j],32768) and (bit32.btest(e.flags[j],65536) or e.roll[3]%2==0)
        r.modify,r.spend = e.troops[j].unit,a.orbOfInhibition
        r.power = if twice then "twice" else "freeAttack"
        r.prompt = if twice then "Trade the Orb to let this creature type strike twice?"
            else "Trade the Orb to prevent retaliation against this creature type?"
    end
end

local function medal(e: api.Medal, r: api.MedalResult)
    local special = if e.faction==1 or e.faction==4 then 17 elseif e.faction==5 then 22 else 21
    for i,id in {30,37,special,15} do if not e.built[id] then r.build[i-1]=id end end
end

return {onWeeklyGear=weekly,onGearToggle=toggle,onMedal=medal}
