--!strict
--@script 76
--@option 102
-- WoG 102. Weekly gifts, troop upgrades and optional one-off trades.
local api = require("./api")
local grow = require("./changes").grow
local wog = require("./wog")
local maxPrimary = wog.maxPrimary
local ids = require("./ids")
local inventory = require("./inventory")
local say = require("./text_wog_76").say
local a,m,skill = ids.artifact,ids.creature,ids.skill
local gifts = {a.birdOfPerception,a.sphereOfPermanence,a.orbOfVulnerability,a.pendantOfLife,a.pendantOfDeath}
local creatures = {m.royalGriffin,m.mightyGorgon,m.archMage,m.sprite,m.zombie}
local limits = {2147483647,1000,500,250,100}
local shooters = {m.archer,m.woodElf,m.gremlin,m.gog,m.beholder,m.orc,m.lizardman,m.airElemental}
local weak = {m.peasant,m.goldGolem,m.ironGolem,m.stoneGolem}
local holy = {25,37,38,41,48}
local both = 98304 -- strikes twice (32768) and no retaliation (65536)

type Week = {
    e: api.Turn, r: api.TurnResult, worn: {number}, factor: number,
    index: number, phase: number, choice: number,
}

local function names(t: Week): {[string]: string | number}
    local h=t.e.hero
    return {Z326=h.name,Z327=say(if h.female then "102020" else "102019"),
        Z328=say(if h.female then "102022" else "102021")}
end

local function picture(t: Week, kind: number, id: number)
    local p=t.r.prompt
    p.pictures[p.count].kind,p.pictures[p.count].number=kind,id
    p.count+=1
end

-- Keep the effect, the dialog phase and any rolled choice in the step.
-- Nothing is rerolled between a question, its answer and the award.
local function advance(t: Week)
    t.r.step=if t.index<15 then t.index+1 else 0
end

local function announce(t: Week, text: string, choice: number?): boolean
    if not t.e.interactive or t.phase~=0 then return false end
    t.r.prompt.kind,t.r.prompt.text="notice",text
    t.r.step=t.index+32+48*(choice or 0)
    return true
end

local function message(t: Week, text: string)
    if t.e.interactive then
        t.r.prompt.kind,t.r.prompt.text="notice",text
        advance(t)
    end
end

-- The body slot is part of the price. A spare in the pack stays there.
local function trade(t: Week, item: number, ask: string, yes: string, no: string,
                     choice: number?, icon: number?): boolean
    local p=t.r.prompt
    if t.phase==0 then
        p.kind,p.text="question",ask
        t.r.step=t.index+16+48*(choice or 0)
    elseif t.phase==1 then
        p.kind="notice"
        if t.e.reply==0 then
            p.text=no
            advance(t)
            return false
        end
        p.text=yes
        t.r.step=t.index+32+48*(choice or 0)
    else
        for slot=0,18 do
            if t.e.hero.inventory.body[slot]==item then
                t.r.use.gain,t.r.use.slot="exchange",slot
                advance(t)
                return true
            end
        end
        return false
    end
    if icon then picture(t,20,icon) end
    return false
end

-- The two skill-dependent gifts have singular, plural and bonus text.
-- Multiple copies or a Surcoat can also give more than one creature.
local function fitting(count: number, bonus: boolean): number
    if count==1 then return 0 end
    return if bonus then 2 else 1
end

local function company(t: Week)
    local e,h,j=t.e,t.e.hero,t.r.join
    local defense=h.raw[1]
    if defense<0 or defense>maxPrimary then defense=0 end
    local wisdom=h.skills[skill.wisdom]
    local quantities={6,1+defense//10,1+wisdom,24,12}
    local text=""
    local display=e.interactive and t.phase==0
    for i,id in gifts do
        if t.worn[id]==0 or (e.interactive and bit32.btest(h.inventory.switches,2^(i+6))) then continue end
        local unit,count=creatures[i],quantities[i]*t.worn[id]*t.factor
        local total=count
        for slot=0,6 do if e.army[slot].unit==unit then total+=e.army[slot].count end end
        if total>2147483647 then continue end
        if display then
            local variant=1
            if unit==m.archMage then variant=fitting(count,wisdom>0)
            elseif unit==m.mightyGorgon then variant=fitting(count,defense>=10) end
            text ..= say(`wog.102.giveCreature.{unit}.{variant}`,
                {heroName=h.name,whose=say(if h.female then "wog.whose1" else "wog.whose0")}) .. say("wog.endl")
            picture(t,21,count*65536+unit)
        else
            j.units[j.count],j.amounts[j.count]=unit,count
            j.count+=1
        end
    end
    if text~="" then
        -- WoG 76:293 always uses the wide creature dialog.
        t.r.prompt.wide=true
        if t.factor==2 then picture(t,8,a.surcoatOfCounterpoise) end
        announce(t,text)
    elseif j.count>0 then
        j.individual=true
        advance(t)
    end
end

local function surcoat(t: Week)
    if t.factor==1 or not t.e.interactive then return end
    for _,id in {a.targOfTheRampagingOgre,a.pendantOfTotalRecall,a.emblemOfCognizance,a.stoicWatchman,
        a.bootsOfPolarity,a.pendantOfFreeWill,a.diplomatsRing} do
        if t.worn[id]>0 then
            message(t,say("102023",names(t)))
            return
        end
    end
end

local function boots(t: Week)
    if t.worn[a.deadMansBoots]==0 then return end
    local room=false
    for slot=0,63 do
        local id=t.e.hero.inventory.pack[slot]
        if id==a.deadMansBoots then return end
        if id<0 then room=true end
    end
    if not room then return end
    if announce(t,say("102033",names(t))) then
        picture(t,8,a.deadMansBoots)
        return
    end
    t.r.hero.prize.kind,t.r.hero.prize.id="stow",a.deadMansBoots
    advance(t)
end

local function recall(t: Week)
    if t.worn[a.pendantOfTotalRecall]==0 then return end
    local xp=math.min(1000*t.factor,2147483647-t.e.hero.experience)
    if xp<=0 then return end
    if announce(t,say("102034",names(t))) then
        picture(t,17,xp)
        return
    end
    t.r.hero.experience,t.r.hero.capNotice=xp,t.e.interactive
    advance(t)
end

local function emblem(t: Week)
    -- ERA Scripts 727 replaces the count, so those in the backpack pay as well.
    local e=t.e
    local emblems=t.worn[a.emblemOfCognizance]
    if api.profile.es_backpack~=nil and api.profile.advanced_classes==nil then
        for slot=0,63 do if e.hero.inventory.pack[slot]==a.emblemOfCognizance then emblems+=1 end end
    end
    if emblems==0 then return end
    local total=0
    for i=0,6 do total+=e.army[i].count end
    local each,limit=15*t.factor,limits[e.difficulty+1]
    local gold=math.min(2147483647-math.max(0,e.wallet.resources[6]),math.min(total*each,limit*100)*emblems)
    if gold<=0 then return end
    local values=names(t)
    values.V27=each*emblems
    if announce(t,say("102035",values)) then
        picture(t,6,gold)
        return
    end
    t.r.payment.change[6]=gold
    advance(t)
end

local function watchman(t: Week)
    if t.worn[a.stoicWatchman]==0 then return end
    if not t.e.hero.placed then
        message(t,say("102036",names(t)))
        return
    end
    if announce(t,say("102036",names(t))) then return end
    t.r.hero.prize.kind,t.r.hero.prize.amount="reveal",if t.factor==2 then 42 else 30
    advance(t)
end

local function promote(t: Week, from: {number}, to: {number}?, key: string)
    local matched=false
    for i=0,6 do
        local unit=t.e.army[i].unit
        local at=table.find(from,unit)
        if not at then continue end
        if not matched and announce(t,say(key,names(t))) then return end
        matched=true
        t.r.army[i].replace=true
        t.r.army[i].unit=if to then to[at] elseif unit==m.airElemental then m.stormElemental else unit+1
    end
    if matched then advance(t) end
end

local function sight(t: Week)
    if t.worn[a.pendantOfSecondSight]>0 then promote(t,shooters,nil,"102037") end
end

local function teach(t: Week)
    if t.worn[a.pendantOfHoliness]==0 then return end
    local h=t.e.hero
    if t.worn[a.spellBook]==0 then
        message(t,say("102038",names(t)))
        if t.e.interactive then picture(t,8,a.pendantOfHoliness) end
        return
    end
    local values: {[string]: string | number}={["Z-1"]=h.name,["Z-2"]=say(if h.female then "102022" else "102021")}
    local id=t.choice
    if t.phase==0 then
        local options: {number}={}
        for _,spell in holy do if not h.spells[spell] then table.insert(options,spell) end end
        if #options==0 then
            message(t,say("102071",values))
            if t.e.interactive then picture(t,8,a.pendantOfHoliness) end
            return
        end
        id=options[1+api.draw(0,#options-1)]
    end
    local wisdom=h.skills[skill.wisdom]
    if id==25 and wisdom==0 then message(t,say("102072",values))
    elseif id==38 and wisdom<2 then message(t,say("102073",values))
    elseif id==48 and wisdom<2 then message(t,say("102074",values))
    elseif not announce(t,say("102039",names(t)),id) then
        t.r.hero.prize.kind,t.r.hero.prize.id="spell",id
        advance(t)
        return
    end
    if t.e.interactive then picture(t,9,id) end
end

local function polarity(t: Week)
    if not t.e.interactive or t.worn[a.bootsOfPolarity]==0 then return end
    local points=math.min(1700*t.factor,2147483647-t.e.hero.movement)
    if points<=0 then return end
    local n=names(t)
    if trade(t,a.bootsOfPolarity,say("102040",n),say("102042",n),say("102041",n)) then
        t.r.hero.movement=points
    end
end

local function garniture(t: Week)
    if not t.e.interactive or t.worn[a.garnitureOfInterference]==0 then return end
    local h=t.e.hero
    local lesson=t.choice
    if t.phase==0 then
        local choices: {number}={}
        for id=14,17 do
            if h.skills[id]<3 and (not h.full or h.skills[id]>0) then table.insert(choices,id) end
        end
        if #choices==0 then return end
        lesson=choices[api.draw(1,#choices)]
    end
    local n=names(t)
    n.Z329=api.name("skill",lesson)
    local icon=lesson*3+3+h.skills[lesson]
    if trade(t,a.garnitureOfInterference,say("102043",n),say("102046",n),say("102044",n),lesson,icon) then
        t.r.hero.prize.kind,t.r.hero.prize.id="lesson",lesson
    end
end

local function dispassion(t: Week)
    if t.worn[a.pendantOfDispassion]==0 then return end
    local amount=math.min(t.factor,t.e.hero.room[3])
    if amount<=0 then return end
    if announce(t,say("102047",names(t))) then
        picture(t,34,amount)
        return
    end
    local p=t.r.hero.prize
    p.kind,p.id,p.amount="primary",3,amount
    advance(t)
end

local function freeWill(t: Week)
    if t.worn[a.pendantOfFreeWill]==0 then return end
    local better=if t.factor==2 then {m.rogue,m.diamondGolem,m.diamondGolem,m.goldGolem}
        else {m.rogue,m.diamondGolem,m.goldGolem,m.ironGolem}
    promote(t,weak,better,"102048")
end

local function ring(t: Week)
    if not t.e.interactive or t.worn[a.diplomatsRing]==0 then return end
    local accepted=false
    for i=0,6 do
        local stack=t.e.army[i]
        if stack.level~=0 or stack.count<=0 or stack.count>=2147483647 then continue end
        if not accepted then
            local n=names(t)
            if not trade(t,a.diplomatsRing,say("102049",n),say("102050",n),say("102051",n)) then return end
            accepted=true
        end
        grow(stack,t.r.army[i],math.min(stack.count,limits[t.e.difficulty+1])*t.factor)
    end
end

local function djinn(t: Week)
    local e=t.e
    if not e.interactive or t.worn[a.orbOfInhibition]==0 then return end
    local choice=t.choice
    if t.phase==0 then
        local slots: {number}={}
        for i=0,6 do
            if e.army[i].count>0 and wog.valid(e.army[i].unit) and bit32.band(e.hero.attributes[i],both)~=both then
                table.insert(slots,i)
            end
        end
        if #slots==0 then return end
        local slot=slots[1+api.draw(0,#slots-1)]
        local flags=bit32.band(e.hero.attributes[slot],both)
        local twice=flags==65536 or (flags==0 and api.draw(0,1)==0)
        choice=e.army[slot].unit*2+(if twice then 1 else 0)
    end
    local unit,twice=choice//2,choice%2==1
    local n=names(t)
    n.Z330,n.Z331=api.name("units",unit),say(if twice then "102052" else "102053")
    if trade(t,a.orbOfInhibition,say("102054",n),say("102055",n),say("102056",n),choice) then
        t.r.hero.prize.kind=if twice then "twice" else "freeAttack"
        t.r.hero.prize.id=unit
    end
end

local function targ(t: Week)
    if t.worn[a.targOfTheRampagingOgre]==0 then return end
    if not t.e.hero.placed then
        message(t,say("102057",names(t)))
        return
    end
    if announce(t,say("102057",names(t))) then return end
    local p=t.r.hero.prize
    p.kind,p.id,p.amount="encounter",m.ogre,30*t.factor
end

local steps={company,surcoat,boots,recall,emblem,watchman,sight,teach,polarity,garniture,dispassion,
    freeWill,ring,djinn,targ}

local function weekly(e: api.Turn, r: api.TurnResult)
    if e.phase~="begin" or e.weekday~=1 or e.day<=1 or e.player<0 then return end
    if e.subject=="summary" then
        r.walk="inventories"
        return
    end
    if e.subject~="hero" or not e.hero.inspected then return end
    local worn: {number}=table.create(171,0)
    worn[0]=0
    for slot=0,18 do
        local id=e.hero.inventory.body[slot]
        if id>=0 then worn[id]+=1 end
    end
    local t: Week={e=e,r=r,worn=worn,factor=if worn[a.surcoatOfCounterpoise]>0 then 2 else 1,
        index=math.max(1,e.step%16),phase=(e.step//16)%3,choice=e.step//48}
    for i=t.index,#steps do
        t.index=i
        steps[i](t)
        if r.prompt.kind~="none" or r.step~=0 then return end
        t.phase,t.choice=0,0
    end
end

local function scenario(_: api.Scenario, r: api.ScenarioResult)
    r.speciesTraining=true
end

local function toggle(e: api.HeroCommand, r: api.HeroCommandResult)
    local item = inventory.selected(e)
    for i,id in gifts do
        if id==item and inventory.toggle(e,r,2^(i+6)) then
            r.prompt = say("wog.102.switch",{art_name=e.description,
                stat=say(if r.disable then "wog.102.on" else "wog.102.off"),
                rstat=say(if r.disable then "wog.102.off" else "wog.102.on")})
        end
    end
end

-- OnTownMouseClick (716). The garrison has first refusal. A town can
-- sell an unbuilt upgrade even when its base dwelling is already present.
local function medalSlot(body: {read number}): number
    for i=0,18 do if body[i]==a.statesmansMedal then return i end end
    return -1
end

local function medal(e: api.TownCommand, r: api.TownCommandResult)
    if e.origin~="activate" or e.step~="start" or e.building<10 or e.building>13 then return end
    local site=e.works
    local slot=medalSlot(site.garrison)
    local visitor=slot<0
    if visitor then slot=medalSlot(site.visitor) end
    if slot<0 then return end
    local faction=e.city.faction
    local special=if faction==1 or faction==4 then 17 elseif faction==5 then 22 else 21
    local plan=r.construction
    for _,id in {30,37,special,15} do
        if site.available[id] then
            plan.buildings[plan.count]=id
            plan.count+=1
        end
    end
    if plan.count==0 then return end
    r.action="construct"
    plan.payer,plan.slot=if visitor then "visitor" else "garrison",slot
    local p=plan.prompt
    p.kind,p.text,p.count="question",say("102058"),1
    p.pictures[0].kind,p.pictures[0].number=8,a.statesmansMedal
end

return {onScenario=scenario,onTurn=api.at(3100,weekly),onHeroCommand=api.at(480,toggle),onTownCommand=api.at(310,medal)}
