--!strict
--@library
local api=require("./api")
local spells=require("./ac_magic_data").spells

local text:{[number]:string}={
    [0]="There is no special effect this week.",
    [1]="Earth spells deal 25% more damage.",
    [2]="Air spells deal 25% more damage.",
    [3]="Water spells deal 25% more damage.",
    [4]="Fire spells deal 25% more damage.",
    [5]="The chance of a critical spell increases by 15 percentage points.",
    [6]="Critical spell damage increases by 25 percentage points.",
    [7]="Spells deal 25% less damage.",
    [8]="Damage spells refund three spell points.",
    [9]="Magic Arrow deals double damage.",
    [10]="Spells deal 10% more damage.",
    [11]="Implosion deals 30% more damage.",
    [13]="Magic Arrow deals triple damage.",
    [15]="Magic Arrow deals five times its normal damage.",
    [17]="Lightning Bolt deals 20% to 100% more damage.",
    [19]="Ice Bolt deals 20% to 100% more damage.",
    [21]="Fireball deals 20% to 100% more damage.",
    [29]="The first Slow in battle reduces enemy speed by one more point.",
    [30]="The first Haste in battle adds one speed to all your troops.",
    [31]="Your troops begin each battle with Expert Bless.",
    [32]="Your troops begin each battle with Expert Bloodlust.",
    [33]="Your troops begin each battle with Expert Stone Skin.",
    [34]="Each hero can cast one additional spell per battle.",
    [35]="Spell Power from worn artifacts counts twice in combat.",
    [36]="Add your remaining spell points to spell damage.",
    [37]="Casting a Fire spell has a 25% chance to grant another cast.",
    [38]="Casting a Water spell has a 25% chance to grant another cast.",
    [39]="Casting an Earth spell has a 25% chance to grant another cast.",
    [40]="Casting an Air spell has a 25% chance to grant another cast.",
    [41]="Each hero can cast two additional spells per battle.",
    [42]="Spells deal 20% more damage.",
    [44]="Heroes gain ten spell points on entering combat.",
    [45]="Spells deal 1% more damage per hero level.",
    [46]="Heroes gain 20 Magic Strength in combat.",
}
local variants:{[number]:number}={[12]=1,[14]=2,[16]=3,[18]=4,[20]=0,[22]=0}

local function message(n:number):string
    return "{Week of Magic}\n\n"..(text[variants[n] or n] or text[0])
end

local function forecast(e:api.MagicWeek,r:api.MagicWeekResult)
    local n=e.roll
    if e.alternate and (n==41 or n>=11 and n<=21 and n%2==1) then n+=1 end
    -- ACM disables the Summoning, Counterspell and School weeks, as well
    -- as free spell lists when its revised magic specialists are active.
    if n==27 then n=44 elseif n==28 or n==43 or n>=23 and n<=26 then n=0 end
    r.week,r.text=n,message(n)
end

-- MSR_Determine_Spell_Type processes Earth last for multi-school spells.
local function element(id:number):number
    local school=spells[id][2]
    for _,mask in {8,4,2,1} do if bit32.btest(mask,school) then return mask end end
    return 0
end

local function prepare(e:api.Grimoire,r:api.GrimoireResult)
    local w=variants[e.week] or e.week
    if w==44 then r.manaBonus=10 end
    if w==35 then r.gearBonus=e.gearPower end
    if w==36 then r.weekMana=true end
    if w>=31 and w<=33 then r.startSpell=({41,43,46})[w-30] end
    local factor=if w==7 then 75 elseif w==10 then 110 elseif w==42 then 120
        elseif w==45 then math.clamp(e.leader.level+100,100,1000) else 100
    for id=10,69 do
        local n=factor
        if w>=1 and w<=4 and element(id)==({8,1,4,2})[w] then n=125 end
        if id==15 then n=({[9]=200,[13]=300,[15]=500})[w] or n end
        if w==11 and id==18 then n=130 end
        if w==17 and id==17 or w==19 and id==16 or w==21 and id==21 then
            n=120
            r.variance[id]=80
        end
        r.schoolFactor[id]=n
    end
end

local function cast(e:api.SpellContinuation,r:api.SpellContinuationResult):boolean
    local w=e.week
    if e.weekBonus==0 then
        if w==29 and e.spell==54 then r.speed,r.weekBonus=-1,1 end
        if w==30 and e.spell==53 then r.speed,r.weekBonus=1,1 end
    end
    if w==8 and (e.spell>=15 and e.spell<=26 or e.spell==11 or e.spell==13 or e.spell==57) then
        r.refund=3
    end
    if e.tome then return false end
    if w==34 and e.weekBonus<1 or w==41 and e.weekBonus<2 or w>=37 and w<=40 and e.weekRoll<25
        and element(e.spell)==({2,4,8,1})[w-36] then
        r.weekBonus+=1
        r.notice="The Week of Magic grants another spell."
        return true
    end
    return false
end

return {forecast=forecast, message=message, prepare=prepare, cast=cast}
