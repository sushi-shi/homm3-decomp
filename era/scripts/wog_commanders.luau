--!strict
--@setting 1
--@option 3=0 ~196 6[0]=1 6[7]=1 253[6]=1 253[7]=1
--@without 3=1
-- Commanders can start with the hero or join at an owned town for 1,000 gold.
-- Set 0 for hired commanders. Set 6 for six skill slots and automatic recruitment, 7 for
-- six skill slots and hired commanders.
local api = require("./api")
local data = require("./commander_data")
local town = require("./ids").town
local cells = require("./battle_cells")
local c = require("./commander")
local classes = api.profile.advanced_classes ~= nil

local function rules(_: api.CommanderRules, r: api.CommanderRulesResult, mode: number)
    r.enabled = true
    r.starts = mode ~= 0 and mode ~= 7
    if mode >= 6 then r.limit = 6 end
end

-- NPC2Castle. The class prompt can answer this same quote once. Its
-- choice affects the new Commander only. A revival retains all prior gear.
local function recruit(e: api.TownCommand, r: api.TownCommandResult)
    if e.origin ~= "commander" or (e.step ~= "start" and e.step ~= "input") then return end
    local n, offer = e.npc, r.offer
    if n.status == "alive" then return end
    local p, first = offer.prompt, offer.prompt.pictures[0]
    local hire = n.status == "absent"
    local cost = if hire then 1000 else (n.level^2+n.level%2)*50
    r.action, p.kind = "offer", "notice"
    local required = math.min(n.level//10,3)
    if not hire and n.mage < required then
        p.text = n.guild[required-1]
        p.count, first.kind, first.number = 1, 21, 174+n.faction
        return
    end
    if e.wallet.resources[6] < cost then
        p.text = if hire then "You do not have enough gold to hire a Commander."
            else "Sorry, but you do not have enough gold to revive your Commander."
        p.count, first.kind, first.number = 1, 6, cost
        return
    end
    p.kind = "question"
    r.payment.change[6] = -cost
    offer.abilities = n.bonus
    if not hire then
        offer.operation = "revive"
        p.text = "Do you want to revive your Commander?"
        p.count, first.kind, first.number = 1, 21, 174+n.faction
        if cost > 0 then p.count, p.pictures[1].kind, p.pictures[1].number = 2, 6, cost end
        return
    end

    offer.operation = "hire"
    p.text = "You have no Commander.\n\nDo you want to hire one?"
    p.count, first.kind, first.number = 1, 6, cost
    -- CO2 (77 WoG:646-654) follows the selection in 186 and precedes
    -- the town override at 27:214. CO:X1 writes XP without promotion.
    local class = if n.choice >= 0 and n.choice < 9 then n.choice else e.leader.profession//2
    if bit32.btest(n.mapRules,128) then
        offer.experience = if class == 0 then 7500 else 5000
    end
    offer.faction = if n.enhanced and not n.select then e.city.faction else class
    if n.enhanced then
        offer.abilities = bit32.bor(offer.abilities,c.initialAbilities(class))
    end
end

-- The power is the whole award. Even smashing a stone never grants chest gold.
local chest = require("./ids").object.treasureChest
local gains = {1,2,2,1}
local skills = {4,0,1,5}
local function stone(e: api.AdventureUse, r: api.AdventureUseResult)
    local site, n = e.offer.visit, e.companion
    local id = site.subtype - 7
    if site.object ~= chest or id < 0 or id > 3 or n.status == "disabled" then return end
    local option = r.options[0]
    if n.status == "alive" then
        if n.enhanced then return end
        r.mode = "give"
        option.change.training, option.change.trait = "boost", id
        option.change.points = math.min(gains[id+1], 100000-n.stones[id])
    elseif site.human then
        r.mode = "confirm"
    else
        return
    end
    r.text, r.caption, r.hint = e.messages[0], e.messages[1], e.messages[2]
    -- Six frames per skill, starting at rank zero. A notification
    -- always shows rank one, without a selection border.
    r.badge = skills[id+1]*6+1
    r.pick, option.id, option.change.mark = 1, 1, "stone"
end

local function settle(e: api.BattleResult, r: api.BattleResultResult)
    local n = e.npc
    if e.stage ~= "settle" or n.status ~= "alive" then return end
    if e.survived then
        r.commander = "survive"
        for slot = 0,5 do
            r.credit[slot] = n.equipment[slot] >= 0 and n.battles[slot] < 10000
        end
    else
        r.commander = if c.gear(n,149) then "protect" else "fall"
    end
end

local function ready(level: number, experience: number): boolean
    return level<74 and experience>=data.levels[level+2]
end

local function progress(e: api.CommanderProgress, r: api.CommanderProgressResult)
    local n = e.npc
    if n.status ~= "alive" then return end
    if e.phase=="award" then
        -- ResetNPC precedes the Advanced Classes change to Paladins. A
        -- negative adjustment truncates toward zero like a positive award.
        local xp = if n.faction==0 and (e.initial or not classes) then math.modf(e.earned*1.5) else e.earned
        r.action,r.refresh = "credit",true
        r.experience = math.clamp(n.experience+xp,0,2147483647)
        r.remaining = ready(n.level,r.experience)
        if n.spoils and n.faction==5 then
            -- Brutes sell once. Advanced Classes pays for individual hits.
            r.consume = true
            if not classes and xp > 0 then r.gold = xp // 2 end
        end
        return
    end
    if not ready(n.level,n.experience) then return end
    local options: {number} = {}
    local many = c.count(n,1)
    local total = 0
    local weights = data.weights[e.archetype+1]
    for i = 0,5 do
        local rank = n.skills[i]
        if (rank == 0 and many<e.limit) or (rank>=1 and rank<4 and many>rank)
            or (rank==4 and many>=4 and c.count(n,2)>=4) then
            table.insert(options,i)
            total += weights[i+1]
        end
    end
    local special = -1
    for i,duo in c.pairs do
        if n.skills[duo[1]]>=4 and n.skills[duo[2]]>=4 and not c.has(n.abilities,i-1) then
            if special < 0 then special = i-1 end
            if #options<6 then table.insert(options,i+5) end
        end
    end
    if e.human and e.phase=="train" then
        r.action = "offer"
        r.automatic = ready(n.level+3,n.experience)
        r.offers = #options
        for i,k in options do r.options[i-1] = k end
        return
    end
    local chosen = -1
    if e.human then
        if table.find(options,e.choice) then chosen = e.choice end
    elseif special >= 0 then chosen = special+6
    elseif total > 0 then
        local roll = api.draw(1,total)
        for _,id in options do
            if roll <= weights[id+1] then chosen = id; break end
            roll -= weights[id+1]
        end
    end
    r.action,r.learn = "promote",chosen
    r.resistance = chosen==4 and n.resistanceRank<5
    r.remaining = ready(n.level+1,n.experience)
end

local spells = {37,27,44,29,39,43,46,53,58}

local function stats(e: api.CommanderStats, r: api.CommanderStatsResult)
    local n,f = e.npc,e.npc.faction
    local s,flags = n.skills,n.abilities
    local ring = c.gear(n,155)
    local values = c.grown(n,c.base(n,e.enhanced),e.enhanced,r.gear)
    r.attack,r.defense = math.min(1000,values[1]),math.min(1000,values[2])
    r.hp,r.high = math.min(1000000,values[3]),math.min(1000000,values[4])
    r.low = if c.has(flags,2) then r.high else r.high//2
    r.displayPower,r.power = values[5],values[5]
    -- WoG 27, WOG_51_NPC_GetSecondarySkillLevel_AtEnd: only while casting.
    if e.enhanced and f==8 then r.power = c.summoner(s[4],r.power) end
    if f==4 then r.power = math.max(1,r.power//4) end
    if r.spell < 0 then r.spell = spells[f+1] end
    r.speed,r.resistance = math.min(99,values[6]),math.min(100,values[7])
    r.casts = if ring then math.max(2,s[4]+1) else s[4]+1
    r.share = if f==7 and not classes then 50 else 0
    r.bribe = if f==3 and not classes then math.min(20,n.level//2+5) else 0
    r.lure = if f==8 and not classes then math.min(20,n.level//2+5) else 0
    r.halveDefense,r.fear,r.freeAttack = c.has(flags,0),c.has(flags,1),c.has(flags,3)
    r.ranged,r.unlimited,r.adjacent = c.has(flags,4),c.has(flags,5),c.has(flags,6)
    -- AI values the learned shooting power before applying the bow.
    if n.status=="alive" then
        local offense = r.speed * (if r.ranged then 2 else 1) * r.high * (r.attack + e.heroAttack)
        r.worth = math.min(2147483647,(offense + r.hp * (r.defense + e.heroDefense)) // 4)
    end
    r.shield,r.block,r.twice = c.has(flags,7),if c.has(flags,8) then 30 else 0,c.has(flags,9)
    r.paralyze,r.regeneration,r.deathStare = if c.has(flags,10) then 50 else 0,c.has(flags,11),c.has(flags,12)
    r.charge,r.flight,r.breath = c.has(flags,13),c.has(flags,14),c.gear(n,153)
    -- The bow (152) shoots after five battles, and it takes the penalties
    -- off a Commander who can shoot already.
    local found = false
    for i = 0,5 do
        if n.equipment[i]==152 then
            local t,own,line = n.battles[i],c.has(flags,4),r.gear[i]
            local shooting = own or t>=5
            local walls = own or t>=25
            local distance = if own then t>=25 else t>=50
            if not found then
                r.ranged,r.overWalls,r.longShot = shooting,walls,distance
                found = true
            end
            if own then
                if distance then line.row = 245 else line.row,line.first = 244,25-t end
            elseif distance then line.row = 249
            elseif walls then line.row,line.first = 248,50-t
            elseif shooting then line.row,line.first,line.second = 247,25-t,50-t
            else line.row,line.first,line.second,line.third = 246,5-t,25-t,50-t end
        end
    end
    local abilities: {string} = {}
    for i=0,14 do if c.has(flags,i) then table.insert(abilities,c.ability(i,e.enhanced)) end end
    r.next = if n.level>73 then 0 else data.levels[n.level+2]
    r.title = c.classes[f+1]
    r.description = string.format("{%s   Level %d}\nExperience %d\nAttack %d   Defense %d   Health %d\nDamage %d-%d   Speed %d\nPower %d   Resistance %d%%\n%s",
        r.title,n.level+1,n.experience,r.attack,r.defense,r.hp,r.low,r.high,r.speed,values[5],r.resistance,table.concat(abilities,", "))
end

-- "wog native dialogs.era" puts the button on the hero screen. An artifact dropped
-- on it goes to the Commander.
local function buttons(e: api.ScreenControls, r: api.ScreenControlsResult)
    if e.screen ~= "hero" then return end
    local one = r.items[r.count]
    one.name,one.sprite = "Commander","bttnNPC.def"
    one.hint = api.translated("wnd.dlg_commander.bttn_open_hint",true) or "Open Commander screen"
    one.x,one.y,one.width,one.height = 316,17,90,40
    r.count += 1
end

local function press(e: api.ScreenCommand, r: api.ScreenCommandResult)
    if e.screen == "hero" and e.button == "Commander" and e.device ~= "keyboard" and e.down == (e.device == "right") then
        r.action, r.panel = "panel", "commander"
    end
end

-- Each species grants its own whole number of recruits. Allocate the
-- remaining units to the largest fractions, breaking ties in army order.
local function shares(e: api.BattlePrepare, r: api.BattlePrepareResult, percent: number)
    local fraction: {number} = {}
    local total: {number} = {}
    for i = 0, 6 do
        local stack = e.enemy[i]
        local scaled = stack.count * percent
        r.take[i] = scaled // 100
        fraction[i] = scaled % 100
        total[stack.unit] = (total[stack.unit] or 0) + fraction[i]
    end
    for i = 0, 6 do
        local unit = e.enemy[i].unit
        while total[unit] >= 100 do
            local best = i
            for j = i + 1, 6 do
                if e.enemy[j].unit == unit and fraction[j] > fraction[best] then best = j end
            end
            r.take[best] += 1
            fraction[best] = 0
            total[unit] -= 100
        end
    end
end

-- A computer can't exchange troops in a dialog. Keep only the groups
-- that fit, merging into the earliest compatible stack before splitting.
local function fit(e: api.BattlePrepare, r: api.BattlePrepareResult)
    local units: {number}, counts: {number} = {}, {}
    for i = 0, 6 do
        units[i], counts[i] = e.army[i].unit, e.army[i].count
    end
    for i = 0, 6 do
        local n, unit = r.take[i], e.enemy[i].unit
        if n == 0 then continue end
        local slot = -1
        for j = 0, 6 do
            if units[j] == unit and counts[j] + n <= 2147483647 then
                slot = j
                break
            end
            if units[j] == -1 and slot == -1 then slot = j end
        end
        if slot == -1 then r.take[i] = 0
        else
            units[slot] = unit
            counts[slot] += n
        end
    end
end

local function prepare(e: api.BattlePrepare, r: api.BattlePrepareResult)
    if e.stage == "recruit" then
        if e.bribe == 0 or e.defendingPlayer >= 0 or e.defender >= 0 then return end
        shares(e, r, e.bribe)
        if not e.localAttacker then fit(e, r) end
    elseif e.stage == "reserve" and e.localAttacker and e.rival >= 0 and e.lure > 0 then
        shares(e, r, e.lure)
    end
end

local function deploy(e: api.BattleDeploy, r: api.BattleDeployResult)
    if e.stage ~= "commander" then return end
    if e.commanderHex == 0 then
        local hex = cells.nearest(e, {}, if e.side == 0 then 88 else 98, 0)
        if hex == 0 then return end
        r.commanderHex = hex
    end
    if e.support ~= "none" or (e.surrounded and e.limit > 0) then return end
    if e.faction == town.rampart then
        r.support, r.number = "tent", e.level + 1
    elseif e.faction == town.stronghold then
        r.support, r.number = "ballista", (e.level + 1) // 4 + 1
    end
    if r.number > 0 and e.limit > 0 then r.number = e.limit end
end

return {onCommanderRules=rules,onTownCommand=api.at(350,recruit),onAdventureUse=api.at(350,stone),onCommanderProgress=api.at(400,progress),onCommanderStats=api.at(400,stats), onBattleDeploy=api.at(290, deploy),
        onBattlePrepare=api.at(490, prepare),onBattleResult=api.at(480, settle),onScreenControls=buttons,onScreenCommand=press}
