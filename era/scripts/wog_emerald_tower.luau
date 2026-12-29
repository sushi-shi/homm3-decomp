--!strict
--@script 34
--@option 44
-- WoG 44. For gems, a sacrifice and other resources the Wizard improves a kind of
-- creature for everybody, for the rest of the game. Computer heroes get one for free.
local api = require("./api")
local actions = require("./visit_actions")
local wog = require("./wog")
local box = require("./box")
local m = require("./ids").creature
local say = require("./text_wog_34").say

-- Improvements by number: attack, defense, damage, health, speed, growth, 24 shots, spells, a new ability.
-- What each one costs: resource and amount. Mithril is number 7.
local prices = {[2]={3,15},[3]={2,30},[4]={5,25},[5]={4,25},[6]={1,20},[7]={0,75},[8]={6,1000}}
-- Mithril for each ability.
local abilityPrice = {15,15,10,10,5,25,30,20,10,10,10}
local living, shots, spells, ability = 4, 8, 9, 10
local bought, trifle = 1, 2
local monster = 21

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 65 then r.name, r.monthly = say("wog.44.objName"), true end
end

local function thisMonth(used: number, day: number): boolean
    return used > 0 and (used-1)//28 == (day-1)//28
end

local function hint(e: api.LandmarkView): string?
    if e.site == 65 then return wog.siteHint(44, e.seen, thisMonth(e.state[0], e.day)) end
    return nil
end

local function title(e: api.SpeciesTitle, r: api.SpeciesTitleResult)
    r.prefix = say(144053 + e.id)
    if e.gained[0] == 0 then return end
    r.details = (if e.described then "\n\n" else "") .. "{" .. say("wog.44.objName") .. "}" .. say("wog.colon")
    for i = 0, 10 do
        local id = e.gained[i]
        if id == 0 then break end
        r.details ..= say("wog.44.ability." .. tostring(id) .. (if id == 6 and e.shooter then "a" else "")) .. say("wog.period")
    end
end

-- Every kind once, in the order of the numbers.
local function kinds(e: api.Visit): {number}
    local slots: {number}, seen: {[number]: boolean} = {}, {}
    for i = 0, 6 do
        local s = e.species[i]
        if s.unit < 0 or s.count <= 0 or seen[s.unit] then continue end
        if s.unit >= m.emissaryOfWar and s.unit <= m.emissaryOfLore then continue end
        seen[s.unit] = true
        table.insert(slots, i)
    end
    table.sort(slots, function(a, b) return e.species[a].unit < e.species[b].unit end)
    return slots
end

local function canLearn(s: api.Species, id: number): boolean
    if s.hits[id-1] then return false end
    local unit = s.unit
    if id == 1 then return unit ~= m.devil and unit ~= m.archDevil and unit ~= m.hellBaron end
    if id == 2 then return not s.hits[6] end
    if id == 3 or id == 4 then return not s.acquired[2] and not s.acquired[3] end
    if id == 5 then return not s.acquired[4] end
    if id == 7 then
        return not s.hits[1] and unit ~= m.vampireLord and unit ~= m.ghost and unit ~= m.bloodDragon
    end
    return id ~= 11 or s.shooter
end

-- Undead and living are left out. A computer player never takes them, and a human player
-- sees the list of abilities only when it holds another one, too.
local function abilities(s: api.Species): {number}
    local list: {number} = {}
    for id = 1, 11 do
        if id ~= 3 and id ~= 4 and canLearn(s, id) then table.insert(list, id) end
    end
    return list
end

-- What one improvement adds is fixed when a kind is improved for the first time:
-- damage, health, speed, growth and the price of a spell.
local function measure(s: api.Species): {number}
    if s.times > 0 then return {s.steps[0], s.steps[1], s.steps[2], s.steps[3], s.steps[4]} end
    local price = 0
    if s.charges > 0 and s.charges <= 12 then
        local top = math.clamp(s.level-2, 1, 4)*5
        price = math.clamp(top+1-s.charges, math.max(2, top-5), top)
    end
    return {math.max(1, s.damage//5), math.max(1, s.hp//5), math.max(1, s.speed//4), math.max(1, s.growth//2), price}
end

local function sacrifice(s: api.Species): number
    return s.growth + math.max(1, s.growth//2)
end

local function armySize(e: api.Visit, unit: number): (number, number)
    local matching, total = 0, 0
    for i = 0, 6 do
        local stack = e.species[i]
        if stack.unit < 0 then continue end
        total += stack.count
        if stack.unit == unit then matching += stack.count end
    end
    return matching, total
end

local function lastArmy(): string
    return api.translated("wog.44.keep_army", true) or "The ritual would leave your hero without troops. Keep at least one creature in the army."
end

local function improve(e: api.Visit, result: api.VisitResult, slot: number, option: number, id: number)
    local s, r = e.species[slot], result.improve
    local steps = measure(s)
    for i = 0, 4 do r.steps[i] = steps[i+1] end
    if option == 2 then r.attack = 5
    elseif option == 3 then r.defense = 5
    elseif option == 4 then r.damage = steps[1]
    elseif option == 5 then r.hp = steps[2]
    elseif option == 6 then r.speed = steps[3]
    elseif option == 7 then r.growth = steps[4]
    elseif option == shots then r.shots = 24-s.shots
    elseif option == spells then r.charges = 1
    else r.ability = id end
    -- Only combat improvements increase the value used by the computer.
    if option ~= 7 and option ~= shots then
        local minor = (id >= 3 and id <= 5) or (id >= 9 and id <= 11)
        local percent = if option == ability and not minor then 10 else 5
        r.value = math.min(2147483647-s.value, s.value*percent//100)
    end
    r.title = (if option == ability then id+7 else option-2)*4 + api.draw(1, 4)
    r.slot, result.closed, result.state[0] = slot, true, e.day
    if e.human then result.action = "again" end
end

-- A computer hero improves the kind with the highest total value, Emissaries included.
local function computer(e: api.Visit, r: api.VisitResult)
    r.closed = true
    if thisMonth(e.state[0], e.day) or #kinds(e) == 0 then return end
    local total: {[number]: number}, first: {number} = {}, {}
    for i = 0, 6 do
        local s = e.species[i]
        if s.unit < 0 or s.count <= 0 then continue end
        if total[s.unit] == nil then total[s.unit] = 0; table.insert(first, i) end
        total[s.unit] += s.value*s.count
    end
    local slot, most = -1, 0
    for _, i in first do
        if total[e.species[i].unit] > most then slot, most = i, total[e.species[i].unit] end
    end
    if slot < 0 then return end
    local s = e.species[slot]
    if s.weekly or s.times == 0 and e.speciesCount >= 12 then return end
    local list = abilities(s)
    if not e.mithril or #list == 0 then improve(e, r, slot, api.draw(2, 7), 0); return end
    local option = api.draw(2, 10)
    if option >= 8 or option == 7 and s.unit == m.ghost then
        wog.shuffle(list)
        improve(e, r, slot, ability, list[1])
    else
        improve(e, r, slot, option, 0)
    end
end

local function message(r: api.VisitResult, text: string)
    r.box.kind, r.box.text = "message", text
end

local function ask(r: api.VisitResult, text: string, phase: number)
    r.box.kind, r.box.text, r.action, r.phase = "question", text, "again", phase
end

local function icon(r: api.VisitResult, kind: number, id: number)
    for i = 0, 7 do
        if r.box.pictures[i].kind < 0 then box.picture(r.box, i, kind, id); return end
    end
end

local function creatures(r: api.VisitResult, s: api.Species)
    icon(r, monster, sacrifice(s)*65536 + s.unit)
end

-- The improvements 2 to 10, and the row that takes nothing.
local function improvements(e: api.Visit, s: api.Species): {string}
    local steps = measure(s)
    -- Centaurs learn to shoot with experience.
    local load = s.shots < 24 and (s.archer or s.shots > 0 and s.unit ~= m.centaur and s.unit ~= m.centaurCaptain)
    return {
        say(144019, {Y2=5}), say(144020, {Y3=5}), say(144021, {Y4=steps[1]}), say(144022, {Y5=steps[2]}),
        say(144023, {Y6=steps[3]}), if s.unit == m.ghost then "" else say(144024, {Y7=steps[4]}),
        if load then say(144025) else "",
        if e.mithril and steps[5] > 0 then say(144026, {Y15=steps[5]}) else "",
        if e.mithril and #abilities(s) > 0 then say(144027) else "", say(144018),
    }
end

local lessons = {[1]=144042,[2]=144043,[3]=144044,[5]=144045,[6]=144046,[7]=144047,[8]=144048,[9]=144049,[10]=144050,[11]=144051}
local function abilityRows(s: api.Species): {string}
    local rows: {string} = {}
    for id = 1, 11 do
        rows[id] = if not canLearn(s, id) then ""
            elseif id == living then say("wog.44.ability.4") .. say("wog.44.ability.cost", {mithril=10})
            else say(lessons[id])
    end
    rows[12] = say(144053)
    return rows
end

local arrive, enter, choose, pick, choice, lesson, extra, offering, leave, refund = 0, 1, 2, 3, 4, 5, 6, 7, 8, 9

local function chooseKind(e: api.Visit, r: api.VisitResult)
    local slots = kinds(e)
    if #slots == 0 then
        message(r, say(144011))
        r.action, r.phase = "again", refund
        return
    end
    box.pick(r.box, say(144009))
    for i, slot in slots do
        local unit = e.species[slot].unit
        actions.picture(r, i-1, monster, unit, unit, slot)
    end
    r.action, r.phase = "again", pick
end

-- memo: the slot, the improvement, the ability, what was bought.
local function visit(e: api.Visit, r: api.VisitResult)
    r.seen = true
    if not e.human then computer(e, r); return end

    local function askToLeave(text: string) ask(r, text, leave) end

    if e.phase == arrive then
        if thisMonth(e.state[0], e.day) then message(r, say(144002)); return end
        -- Decline before the admission fee if every stack would be consumed.
        local first = kinds(e)[1]
        if first then
            local s = e.species[first]
            local count, total = armySize(e, s.unit)
            if count == total and count == sacrifice(s) then message(r, lastArmy()); return end
        end
        icon(r, 5, 7)
        ask(r, say(144003), enter)
        return
    elseif e.phase == enter then
        if e.choice ~= 1 then message(r, say(144008, {Z9=""})); return end
        if e.wallet.resources[5] < 7 then message(r, say(144008, {Z9=say(144004)})); return end
        r.payment.change[5], r.refreshFunds = -7, true
        box.images(r.box, say(144005), {"emerald.pcx"}, {say(144007)})
        r.action, r.phase = "again", choose
        return
    elseif e.phase == choose then
        chooseKind(e, r); return
    elseif e.phase == leave then
        if e.choice ~= 1 then chooseKind(e, r); return end
        r.action, r.phase = "again", refund
        return
    elseif e.phase == refund then
        if e.memo[3] == bought then return end
        icon(r, 5, 6)
        r.payment.change[5] = 6
        message(r, say(if e.memo[3] == trifle then 144016 else 144015))
        return
    elseif e.phase == pick then
        if e.choice < 0 then askToLeave(say(144012)); return end
        local slot = e.selection.slot
        if not table.find(kinds(e), slot) or e.species[slot].unit ~= actions.selected(e) then
            chooseKind(e, r)
            return
        end
        local s = e.species[slot]
        if s.weekly then
            icon(r, monster, s.unit)
            askToLeave(say(144013, {Z3=s.one, Z4=s.many}))
        elseif s.times == 0 and e.speciesCount >= 12 then
            askToLeave(say(144014, {V1240=e.speciesCount}))
        else
            r.memo[0] = slot
            box.radio(r.box, say(144017, {Z3=s.one}), improvements(e, s), 9)
            r.action, r.phase = "again", choice
        end
        return
    end

    local slot = e.memo[0]
    local s = e.species[slot]
    if e.selection.slot ~= slot or actions.selected(e) ~= s.unit or s.count <= 0 or s.weekly then
        chooseKind(e, r)
        return
    end
    local one, many = s.one, s.many
    local option, id = e.memo[1], e.memo[2]
    if e.phase == choice then
        option = if e.choice >= 0 and e.choice < 9 then e.choice+2 else 0
    elseif e.phase == lesson then
        id = if e.choice >= 0 and e.choice < 11 then e.choice+1 else 0
        if id == 0 then option = 0 end
    elseif e.choice ~= 1 then
        option = 0
    end
    if option == 0 then askToLeave(say(144028)); return end
    if option == ability and e.phase == choice then
        r.memo[1] = option
        box.radio(r.box, say(144052, {Z4=many}), abilityRows(s), 11)
        r.action, r.phase = "again", lesson
        return
    end
    r.memo[1], r.memo[2] = option, id

    local resource: number, amount: number
    if option == spells then resource, amount = 7, measure(s)[5]
    elseif option == ability then resource, amount = 7, abilityPrice[id]
    else resource, amount = prices[option][1], prices[option][2] end
    -- A kind improved before costs more: 20 wood and ore and 10 of the others for each time.
    local due = {[0]=20*s.times, 10*s.times, 20*s.times, 10*s.times, 10*s.times, 10*s.times, 0, 0}
    local function surcharge(all: boolean)
        for i = 0, 5 do icon(r, i, due[i] + (if all and i == resource then amount else 0)) end
        if all and resource > 5 then icon(r, resource, amount) end
    end

    if e.phase == choice or e.phase == lesson then
        if e.wallet.resources[resource] < amount then
            icon(r, resource, amount)
            askToLeave(say(144037, {Z1=say(144027 + math.min(option, spells))}))
            return
        end
        if s.times > 0 then
            surcharge(false)
            ask(r, say("wog.44.extra", {mon=many}), extra)
            r.box.wide = true
            return
        end
    end
    if e.phase == extra then
        for i = 0, 5 do
            if e.wallet.resources[i] - (if i == resource then amount else 0) < due[i] then
                surcharge(true)
                askToLeave(say("wog.44.extra_notEnough"))
                r.box.wide = true
                return
            end
        end
    end
    local take = sacrifice(s)
    if e.phase ~= offering then
        creatures(r, s)
        ask(r, say(144039, {Y7=take, Z8=if take == 1 then one else many}), offering)
        return
    end
    local count, total = armySize(e, s.unit)
    if count == take and total == take then
        r.payment.change[5] = 7
        message(r, lastArmy())
        return
    end
    if count < take then
        creatures(r, s)
        askToLeave(say(144040, {Y7=take, Z4=many}))
        return
    end
    if s.times > 0 then
        surcharge(true)
        creatures(r, s)
        r.box.wide = true
    else
        creatures(r, s)
        icon(r, resource, amount)
    end
    message(r, say(144041, {Y7=take, Z4=many, Z8=if take == 1 then one else many, Z9=if take == 1 then say(144038) else ""}))
    for i = 0, 5 do r.payment.change[i] = -due[i] end
    r.payment.change[resource] -= amount
    r.improve.sacrifice = take
    improve(e, r, slot, option, id)
    -- 24 shots for a kind with at least 12 are hardly worth it.
    r.memo[3] = if option == shots and s.shots >= 12 then trifle else bought
    r.phase = refund
end

return {onLandmark=register, onAdventureQuery=actions.hint(hint), onVisit=actions.site(65, visit), onSpeciesTitle=title}
