--!strict
--@script 24
--@option 54
-- 24 wog - enhanced war machines 1, option 54. A blacksmith improves the machine a hero has, up to the
-- hero's level. Machines can stay away from battles, and Ballistics brings a catapult that throws fire.
local api = require("./api")
local treatment = require("./battle_aid")
local c = require("./ids").creature
local pay = require("./changes").pay
local say = require("./text_wog_24").say
local limit = 3
-- Option 55 finds the catapult of this one in its place and gives it its own values.
local field = api.profile.wog_war_machines_2 ~= nil
local names = {ballista="154025",cart="154026",tent="154027"}
local uses = {ballista="154029",cart="154030",tent="154031"}
local catapults = {"154022","154023","154024"}

local function rules(_: api.MachineRules, r: api.MachineRulesResult)
    r.levels = true
end

-- Lines 35–45. TrainerX can give this type directly. Option 55 writes last.
local function creature(e: api.Creature, r: api.CreatureResult)
    if e.id == c.notUsed2 and not field then
        r.fight,r.cost[6],r.attack,r.defense = 650,1000,10,10
        r.hitPoints,r.shots = 500,2
    end
end

-- Percent of a ballista's damage or of a tent's hit points.
local function efficiency(skill: number, level: number): number
    return (skill+level)*20+80
end

local function health(machine: string, level: number, heroLevel: number, skill: number): number
    if machine == "ballista" then return level*50+200
    elseif machine == "tent" then return level*25+125
    elseif machine == "cart" then return level*10+90 end
    return heroLevel*50+(if skill>0 then skill^2*50+550 else 500)-50
end

local function shots(skill: number): number
    return if skill>0 then 2^skill else 0
end

-- What a machine of this level does.
local function strengths(machine: string, level: number, heroLevel: number, skill: number): string
    local hp = health(machine,level,heroLevel,skill)
    if machine == "ballista" then
        return say("154054",{Z6=if skill>0 then say("154053",{Y11=skill}) else "",Y7=efficiency(skill,level),Y8=hp})
    elseif machine == "tent" then
        return say("154050",{Z6=if skill>0 then say("154049") else "",Y7=efficiency(skill,level),Y8=hp})
    elseif machine == "cart" then
        return say("154052",{X4=level,Z4=if level>1 then say("154051") else "",Y8=hp})
    end
    return if skill>0 then say("154048",{Z3=say("154047",{Y10=shots(skill)}),Y8=hp}) else ""
end

-- Upgrade a machine already worn. A computer visits both counters, starting
-- with the Yard. They draw on a single daily allowance for the entire town.
local function upgrade(e: api.StockOrder, r: api.StockOrderResult)
    if e.town < 0 or e.wallet.player ~= e.owner or e.hero < 0 then return end
    local left = math.max(0,limit-e.used)
    if not e.human then
        if e.phase ~= "visit" and e.phase ~= "morning" and e.phase ~= "click" then return end
        for slot = 0, 2 do
            local offer = e.offers[slot]
            if offer.built and offer.owned > 0 and (e.slot < 0 or e.slot == slot) then
                r.action = "improve"
                local levels = math.clamp(e.heroLevel-offer.level,0,left)
                r.quantities[slot] = levels
                left -= levels
            end
        end
        return
    end
    if e.phase ~= "click" or e.slot < 0 then return end
    local offer = e.offers[e.slot]
    if not offer.built or offer.owned == 0 then return end
    r.action = "improve"
    local divisor = if offer.machine == "ballista" then 5 elseif offer.machine == "tent" then 3 else 4
    local level = offer.level+1
    r.cost = math.min(2147483647,offer.price[6]*level//divisor)
    local reason = ""
    if e.wallet.resources[6] < r.cost then reason = say("154017") end
    if e.heroLevel < level then reason = say("154018",{Z3=e.name}) end
    if left == 0 then reason = say("wog.54.soldOut",{limit=limit}) end
    if reason == "" and pay(e.wallet,r.payment,6,r.cost) then
        r.quantities[e.slot] = 1
    elseif e.step == "repeatOffer" then
        return
    end
    r.text = say("154020",{Z1=offer.building,Z3=e.name,Y6=offer.level,Z2=offer.title,Y7=r.cost,Z4=reason})
    r.item = say("154016",{Y8=level,Z2=offer.title})
    r.details = say("154015",{Z2=offer.title,Y8=level,Z5=strengths(offer.machine,level,e.heroLevel,offer.skill)})
end

local function stats(e: api.MachineStack, r: api.MachineStackResult)
    if e.away then return end
    if e.machine == "catapult" then
        -- Line 368 also sets HP on a Catapult already in an army slot.
        if e.amount > 0 then
            r.health = health(e.machine,e.owned,e.level,e.skill)
            return
        end
        if e.skill == 0 then return end
        r.shots = shots(e.skill)
        if field then return end
        r.count,r.low,r.high = 1,5,200
    elseif e.machine == "ballista" then r.damagePercent = efficiency(e.skill,e.owned)
    elseif e.machine == "cart" then r.mana = e.owned end
    r.health = health(e.machine,e.owned,e.level,e.skill)
end

-- After the shot. The ballista slows the target down, the catapult sets it on fire.
local function done(e: api.MachineDone, r: api.MachineDoneResult)
    if e.machine == "catapult" then r.fireball = true
    elseif e.machine == "ballista" and e.skill>0 and e.speed>1 then
        r.speed = math.max(1,e.speed-e.skill)
        r.note = say(if e.count>1 then "wog.54.slow1" else "wog.54.slow0",
            {mon=api.name(if e.count>1 then "units" else "unit",e.unit)})
    end
end

-- Every tent after the first adds a tenth.
local function heal(e: api.BattleAction, r: api.BattleActionResult)
    if e.stage ~= "turn" or e.actor.unit ~= c.firstAidTent or e.actor.count == 0 then return end
    -- Lines 207-211. Only a side without a hero has machine level zero.
    local aid = e.aid
    if aid.owned == 0 then return end
    local power = math.min(aid.skill+1, 4)*efficiency(aid.skill, aid.owned)//4
    treatment.add(e, r, power+(e.actor.count-1)*power//10)
end

local function note(e: api.MachineNote, r: api.MachineNoteResult)
    if e.kind == "hint" then
        r.text = say("wog.54.hint",{mon=e.title,lv=if e.machine == "catapult" then e.skill else e.level})
        return
    end
    local does = strengths(e.machine,e.level,e.heroLevel,e.skill)
    if e.kind == "stack" then
        if e.machine == "catapult" then r.text = does .. say("wog.endl") .. say("wog.54.desc145")
        else
            if e.machine == "cart" then does ..= say("wog.54.desc148",{mana=e.mana}) end
            r.text = if e.old == "" then does else e.old .. say("wog.endl") .. does
        end
        return
    end
    local title = if e.machine == "catapult" then say(catapults[e.skill] or "154021")
        else say(names[e.machine],{Y6=e.level})
    if e.kind == "popup" then
        local use = if e.machine == "catapult" then
            say("wog.54.descCatapult0") .. (if e.skill>0 then say("wog.54.descCatapult1") .. does else "")
            else say(uses[e.machine],{Z5=does})
        r.text = title .. "\n\n" .. use
    else
        r.text = say("154039",{Z1=title,Z4=say(if e.disabled then "154034" else "154033"),Z7=e.name,
            Z8=say(if e.female then "wog.whose1" else "wog.whose0"),
            Z5=say(if e.disabled then "154036" else "154035")})
    end
end

return {onMachineRules=rules,onCreature=creature,onStockOrder=api.at(240,upgrade),onMachineStack=stats,onMachineDone=done,
        onBattleAction=api.at(240,heal),onMachineNote=note}
