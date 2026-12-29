--!strict
--@setting 136
--@option always
-- "new game difficulty.erm", lines 3500-3911 and 4116-4910: what computer
-- players get for their level, in ordered passes over heroes and towns.
local api=require("./api")
local battle=require("./difficulty_battle")
local changes=require("./changes")
local conf=require("./difficulty_options")
local windows=require("./difficulty_windows")
local say=require("./text_dm_new_game_difficulty").say
local has=bit32.btest
local settings=require("./ai_settings")
local spell=require("./ids").spell
local outfits=require("./difficulty_outfits")

local opening={{45,35,26},{60,40,30},{80,50,35},{90,60,40},{120,100,50},{180,150,75}}
local levels={"Easy","Normal","Hard","Extreme","Insane"}

-- Each pass sees the preceding pass's grants, including any levels
-- gained meanwhile. Visiting heroes before towns follows the ERM loops.
local grantPass, startArmy, startTown, door, dress, cap = 1, 2, 3, 4, 5, 6

local function schedule(e:api.Turn, r:api.TurnResult)
    local c, plan = e.options, r.actors
    local s, n = conf.ai(c), conf.level(c)
    r.walk = "actors"
    plan.scope = "computers"
    plan.doors = if has(s,64) and not e.players[e.player].human then "closed" else "open"
    if e.receipts.assisted == c.day then return end
    plan.claim = true
    local function pass(token: number)
        plan.passes[plan.count].token = token
        plan.passes[plan.count].towns = token == startTown
        plan.count += 1
    end
    if conf.paid(c) then
        if c.day == conf.rise(c) then
            n = math.min(5,n+1)
            plan.publish, plan.ai = true, bit32.replace(s,n,0,3)
        end
        if n>0 then pass(grantPass) end
    end
    if c.day == 1 and conf.size(c)>0 and has(s,16) then
        pass(startArmy)
        pass(startTown)
    end
    if has(s,64) then pass(door) end
    if has(s,128) and not settings.dresses(e.generated) then pass(dress) end
    if c.day > 1 then pass(cap) end
end

-- The first local human sees each notice once. A seat gets its income
-- after NextPlayer's movement reset, including when a map is resumed.
local function turn(e:api.Turn,r:api.TurnResult)
    if e.phase~="begin" or e.player<0 then return end
    if e.subject=="summary" and not e.afterActors then
        schedule(e,r)
        return
    end
    local seat=e.players[e.player]
    local c=e.options
    local n=conf.level(c)
    if seat.human then
        if not e.interactive or e.subject~="summary" or not conf.paid(c) or e.receipts.notice==c.day then return end
        if c.day>1 and c.day==conf.payday(c) then
            r.chat=say("Diff_Mod.Payday_Message")
            r.dailyNotice=true
        end
        if n>0 and c.day==conf.rise(c) then
            r.prompt.kind="notice"
            r.prompt.text=say("Diff_Mod.game_difficulty_increase",{["Z-1"]=say("Diff_Mod.AI_Level_"..levels[n])})
            r.dailyNotice=true
        end
        return
    end
    if not seat.alive then return end
    local eligible=n>0 and conf.paid(c)
    if e.subject=="summary" then
        -- Older saves recorded the receipt in the map's option table.
        if e.memory[0]==c.day or e.receipts.paid==c.day then return end
        if eligible then r.walk="heroesThenSummary" else changes.remember(r.memory[0],c.day) end
        return
    end
    if not eligible then return end
    local grant=conf.gains[n]
    if e.subject=="hero" then
        if e.hero.movement<=2147483647-grant.movement then r.hero.movement=grant.movement end
    elseif e.subject=="afterHeroes" then
        for i=0,6 do
            local amount=if i==6 then grant.gold else grant.common
            if e.wallet.resources[i]<=2147483647-amount then r.payment.change[i]=amount end
        end
        changes.remember(r.memory[0],c.day)
    end
end

local function visit(e:api.TurnActor, r:api.TurnActorResult)
    local c, h = e.options, e.hero
    if e.token == grantPass then
        local n = conf.level(c)
        if n == 0 then return end
        local bonus = conf.gains[n]
        -- GiveExperience can run lessons and change the hero's mana.
        -- Apply the independent magic grant to the resulting snapshot.
        if e.cursor == 1 then
            r.action = "magic"
            r.mana = math.min(999-h.mana,bonus.mana)
            if has(conf.ai(c),32) then
                r.book = true
                r.count = 4
                r.spells[0],r.spells[1] = spell.slow,spell.cure
                r.spells[2],r.spells[3] = spell.curse,spell.haste
            end
            return
        end
        r.action, r.cursor = "supply", 1
        if n == 5 or c.day%2 == 0 then
            for i=0,6 do
                local t = e.army[i]
                if t.count > 0 and t.level >= 0 and t.level < 7 then
                    local count = conf.aid[n][t.level+1]
                    if t.count <= 2147483647-count then r.troops[i] = count end
                end
            end
        end
        local limit = if e.levelLimit <= 0 then 74 else math.min(74,e.levelLimit)
        if h.level < limit and h.experience <= 2147483647-bonus.experience then
            r.experience = bonus.experience
        end
    elseif e.token == startArmy then
        local extra = ({30,40,60,70,90,135})[conf.size(c)] + (if c.doubled then 75 else 0)
        r.action = "supply"
        for i=0,6 do
            local t = e.army[i]
            if t.level >= 0 and t.level < 2 and t.count > 0 and t.count < 100 then r.troops[i] = extra end
        end
    elseif e.token == startTown then
        r.action = "grow"
        for i,count in opening[conf.size(c)] do
            if e.town.dwelling[i-1] then
                r.troops[i-1] = math.min(32767-e.town.population[i-1],count+(if c.doubled then 50 else 0))
            end
        end
    elseif e.token == door then
        if h.spells[spell.dimensionDoor] then
            r.action = "exchange"
            r.forget, r.spells[0], r.count = spell.dimensionDoor, spell.fly, 1
        end
    elseif e.token == dress then
        outfits.visit(e,r)
    elseif e.token == cap then
        for i=0,3 do
            local points = h.raw[i]
            if points > 100 and points <= 120 then
                r.action = "reduce"
                r.primary[i] = points-100
            end
        end
    end
end

-- Lines 3514-3539. Keep the draw for even difficulty levels and
-- apply a stat's entire gain only if the stored primary can hold it.
local function level(e:api.HeroLevel,r:api.HeroLevelResult)
    if e.phase~="lessons" or not e.rival.active then return end
    local c=e.rival.options
    local n=conf.level(c)
    if n==0 or not conf.paid(c) then return end
    local flip=api.draw(0,1)
    for _=1,n//2+(if n%2==1 then flip else 0) do
        r.gains[api.draw(0,3)]+=1
    end
    for i=0,3 do
        if r.gains[i]>e.room[i] then r.gains[i]=0 end
        if r.gains[i]>0 then r.action="grant" end
    end
end


local function recovery(e:api.ArmyRecovery,r:api.ArmyRecoveryResult)
    if e.phase~="reinforce" or not e.attacker or not has(conf.ai(e.options),8) then return end
    for i=0,6 do
        local before,after=e.original[i],e.survivors[i]
        local lost=before.count-after.count
        -- Round up half the casualties of each surviving stack.
        if after.unit>=0 and after.unit==before.unit and after.count>0 and lost>0 then
            r.restore[i]=(lost+1)//2
        end
    end
end

return {onScenario=settings.load,onOfficerStats=battle.officer,onTurn=api.at(1200,turn),onTurnActor=api.at(1200,visit),onHeroLevel=api.at(490,level),
    onArmyRecovery=api.at(100,recovery),
    onWindow=windows.window("difficulty_ai"),
    onScreenCommand=windows.screen("difficulty_ai"),
    onDifficultyMenu=windows.menu("difficulty_ai"),
    onDifficultyStore=windows.store("difficulty_ai")}
