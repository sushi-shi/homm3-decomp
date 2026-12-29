--!strict
--@script 71
--@option 107
-- WoG 107 (script 71). Fishing in a magic well. What a well holds is drawn when
-- the map begins, every month it can be fished out again.
-- state: the month * 16 + the marks of what was found, the number of catches, the
-- spell of the water spirit, the army slot, the chest, its artifact and spell, the monster.
local api = require("./api")
local actions = require("./visit_actions")
local wog = require("./wog")
local draw = require("./framework").draw
local school = require("./academies")
local box = require("./box")
local say = require("./text_wog_71").say
local WELL, HERO, GOLD = 49, 34, 6
local ART, SPELL, UNIT, COINS = 8, 9, 21, 36
-- What a creature was before its upgrade, where that is not the number before.
local lower: {[number]: number} = {
    [123]=115, [125]=113, [127]=112, [129]=114, [136]=35, [137]=19, [170]=137, [171]=137, [168]=111, [169]=9,
    [173]=29, [150]=13, [151]=27, [152]=41, [153]=55, [154]=69, [155]=83, [156]=97, [157]=111, [158]=131,
}

local function monster(): number
    local id = api.draw(0,144)
    if id == 122 or id == 124 or id == 126 or id == 128 then return id+1 end
    return if id >= 132 and id <= 135 then id+4 else id
end

-- Lines 230 to 303: a picture for most of what is drawn. The dragon tales have three.
local files: {[number]: {string}} = {
    [0]={"sandwich"}, {"boot"}, {"sword"}, {"lambchop"}, {"mud"}, {"mossy"}, {"trout"}, {"hole"}, {"mermaid"},
    {"fishing"}, {"worms"}, {"echoes"}, {"tales1","tales2","tales3"}, {"hotday"}, {"anchor"}, {"dunking"},
    {"bobbing"}, {"eel"},
}
local function show(r: api.VisitResult, words: string, names: {string}, hints: {number}, question: string?)
    local paths, texts = {} :: {string}, {} :: {string}
    for i, name in names do
        paths[i] = name .. ".jpg"
        texts[i] = say(hints[i])
    end
    r.action = "box"
    box.images(r.box, words, paths, texts, question)
end

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == WELL then r.name = say(107085) end
end

local function marks(day: number, state: number): number
    return if state//16 == (day-1)//28 then state%16 else 0
end

local function complete(day: number, state: number, randomMap: boolean): boolean
    -- Only generated maps can have a tunnel.
    local mask = if randomMap then 15 else 7
    return bit32.band(marks(day, state), mask) == mask
end

local function hint(e: api.LandmarkView): string?
    if e.site == WELL then return say(if complete(e.day,e.state[0],e.randomMap) then 107086 else 107085) end
    return nil
end

-- Line 94.
local function fill(e: api.SiteStart, r: api.SiteStartResult)
    if e.site ~= WELL then return end
    local function spell(): number
        local id = wog.spell(function(s) return e.level[s] > 0 end)
        return if id < 0 then 15 else id
    end
    r.state[2] = spell()
    r.state[3] = api.draw(0,6)
    local code = (1+api.draw(0,5))*8+api.draw(0,7)
    local good = api.draw(0,6)
    -- Mithril in place of gold, also without the option.
    code = (code*8 + if good == 6 then 7 else good)*8+api.draw(0,5)
    local rest = 1+api.draw(0,2)
    r.state[4] = (code*8+rest)*4+1+api.draw(0,2)
    local any = false
    for id = 7, 158 do any = any or id ~= 144 and id ~= 145 and e.prices[id] >= 0 end
    while any do
        local id = 7+api.draw(0,149)
        if id >= 144 then id += 2 end
        if e.prices[id] >= 0 then r.state[5] = id; break end
    end
    r.state[6] = spell()
    r.state[7] = monster()
end

local function go(r: api.VisitResult, phase: number) r.action, r.phase = "again", phase end

-- Line 188. The kinds are 0 nothing much, 1 a monster, 2 the chest and 3 the tunnel.
local function cast(e: api.Visit, r: api.VisitResult)
    local found = marks(e.day, e.state[0])
    local kinds = if e.randomMap then 4 else 3
    local _, kind = draw((wog.seed(e.seed,e.x,e.y,e.z)+e.state[1])%4294967296, 0, kinds-1)
    if bit32.btest(found, 2^kind) then
        for i = kinds-1, 0, -1 do if not bit32.btest(found, 2^i) then kind = i end end
    end
    r.state[0] = (e.day-1)//28*16 + bit32.bor(found, 2^kind)
    r.state[1] = e.state[1]+1
    r.movement = math.max(0, e.movement-5000)
    go(r, 10*(kind+1))
end

local function anotherStack(e: api.Visit, slot: number): boolean
    for i = 0, 6 do
        if i ~= slot and e.troops[i].unit >= 0 and e.troops[i].count > 0 then return true end
    end
    return false
end

local function traderPrice(e: api.Visit, slot: number): number
    local t = e.troops[slot]
    if t.unit < 0 or t.count < 1 or t.banners > 0 or not anotherStack(e, slot) then return 0 end
    return math.min(2147483647-math.max(0,e.wallet.resources[GOLD]), e.costs[t.unit]*t.count*3)
end

local function noTrade(r: api.VisitResult)
    show(r, say(107032), {"gnome"}, {107084})
    r.phase = 13
end

local function catch(e: api.Visit, r: api.VisitResult)
    local roll = api.draw(0,30)
    local spell, slot = e.state[2], e.state[3]
    if roll == 18 then
        school.show(r, say(107023), {ART,6})
        if e.worn[15] == -1 then r.artifact = 6 end
    elseif roll < 20 then
        local words = say(107005+roll, {Z301=say("wog.107.message.head"), Z302=say("wog.107.message.body")})
        if roll == 19 then
            show(r, words, {"fish"}, {107082})
            r.morale = 1
        else
            -- Dragon tales use three captions. The next picture starts at 107077.
            local captions = if roll == 12 then {107074,107075,107076}
                else {107062 + roll + (if roll > 12 then 2 else 0)}
            show(r, words, files[roll], captions)
        end
        r.phase = 13
    elseif roll == 20 then
        school.show(r, say(107025), {ART,2})
        go(r, 11)
    elseif roll == 21 then
        local lost = math.min(2+api.drawApart(0,8), math.max(0, e.wallet.resources[GOLD]))
        r.payment.change[GOLD] = -lost
        school.show(r, say(107027,{Y2=lost}), {COINS,-100000-lost})
    elseif roll == 22 then
        show(r, say(107028), {"storm"}, {107083})
        r.morale, r.phase = -1, 13
    elseif roll == 23 then
        school.show(r, say(107029), {UNIT,16})
    elseif roll == 24 then
        r.spell = spell
        school.show(r, say(107030,{Z301=api.name("spell", spell)}), {SPELL,spell})
    elseif roll < 28 then
        local t = e.troops[slot]
        local price = traderPrice(e, slot)
        if price <= 0 then noTrade(r); return end
        r.memo[0], r.memo[1], r.memo[2] = t.unit, t.count, price
        local name = if t.count > 1 then api.name("units", t.unit) else api.name("unit", t.unit)
        school.ask(r, 12, say(107031,{Y7=price, Y4=t.count, Z2=name}), {UNIT,box.troops(t.count,t.unit)}, {GOLD,price})
    else
        local unit = monster()
        r.joiner, r.joining = unit, 1
        school.show(r, say(107035,{Z301=api.name("unit", unit)}), {UNIT,unit})
    end
end

local function trade(e: api.Visit, r: api.VisitResult)
    local slot = e.state[3]
    local t = e.troops[slot]
    local price = traderPrice(e, slot)
    if price <= 0 or t.unit ~= e.memo[0] or t.count ~= e.memo[1] or price ~= e.memo[2] then
        noTrade(r)
        return
    end
    local name = {Z2=if t.count > 1 then api.name("units", t.unit) else api.name("unit", t.unit)}
    if e.choice ~= 1 then
        show(r, say(107034,name), {"gnome"}, {107084})
        r.phase = 13
        return
    end
    r.stacks[slot].kind, r.payment.change[GOLD] = "dismiss", price
    school.show(r, say(107033,name), {COINS,price})
end

-- Line 399. The chest: kind | gold | resource | amount | scroll | losses.
local function open(e: api.Visit, r: api.VisitResult)
    if e.choice < 0 then r.prompt = say(107038); return end
    local code, slot = e.state[4], e.state[3]
    local kind, unit, count = code//16384, e.troops[slot].unit, e.troops[slot].count
    local names: {[string]: string | number} = {Z303=e.heroName, Z2=if count > 0 then api.name("units", unit) else ""}
    local base = -1
    if count > 0 then
        if unit%2 == 1 and unit < 132 and unit ~= 113 and unit ~= 115 then base = unit-1 end
        base = lower[unit] or base
    end
    if kind == 1 and count < 1 or kind == 4 and code//4%4 == 3 then kind = 7 end
    if kind == 5 and count > 0 and base == -1 then kind = 6 end
    if kind == 1 then
        local more = count//5+1
        actions.retrain(r, slot, unit, math.min(2147483647, count+more))
        school.show(r, say(107039,names), {UNIT,box.troops(more,unit)})
    elseif kind == 2 then
        local gold = (code//2048%8+2)*100
        r.payment.change[GOLD] = gold
        school.show(r, say(107040,{Y7=gold}), {GOLD,gold})
    elseif kind == 3 then
        local good, amount = code//256%8, code//32%8+3
        r.payment.change[good] = amount
        school.show(r, say(107041), {good,amount})
    elseif kind == 4 then
        r.artifact = e.state[5]
        school.show(r, say(107042), {ART,e.state[5]})
    elseif kind == 5 and count < 1 then
        r.prompt = say(107043)
    elseif kind == 5 then
        names.Z1 = api.name("units", base)
        for i = 0, 6 do
            if e.troops[i].unit == unit then actions.retrain(r, i, base, e.troops[i].count) end
        end
        school.show(r, say(107044,names), {UNIT,unit}, {UNIT,base})
    elseif kind == 6 and count < 1 then
        r.prompt = say(107045)
    elseif kind == 6 then
        local limit = if anotherStack(e, slot) then count else count-1
        local lost = math.min(limit, math.max(1,count//10)*(code%4))
        if lost == 0 then r.prompt = say(107045); return end
        if count == lost then r.stacks[slot].kind = "dismiss"
        else actions.retrain(r, slot, unit, count-lost) end
        names.Y3 = lost
        school.show(r, say(107046,names), {UNIT,box.troops(lost,unit)})
    else
        local spell = e.state[6]
        local living = api.profile.wog_living_scrolls ~= nil and spell >= 10 and spell < 65
            and not (spell >= 24 and spell <= 26)
            and spell ~= 35 and not (spell >= 38 and spell <= 40)
        r.scroll = spell
        school.show(r, say(107049,{Z2=say(if living then 107048 else 107047), Z301=api.name("spell", spell)}), {SPELL,spell})
    end
end

-- Line 624.
local function deadEnd(e: api.Visit, r: api.VisitResult)
    local roll = 1+api.drawApart(0,9)
    local unit = if roll < 10 then roll+149 else 168
    r.memo[0], r.memo[1], r.memo[2], r.memo[3] = unit, api.draw(0,5), api.draw(4,8), 2000+api.drawApart(0,2000)
    school.ask(r, 51, say(107054), {UNIT,unit})
end

local function visit(e: api.Visit, r: api.VisitResult)
    if not e.human then r.reply = "refuse"; return end
    local phase = e.phase
    if (phase == 0 or phase == 1) and complete(e.day, e.state[0], e.randomMap) then return end
    if phase == 0 then
        if e.movement <= 0 then r.prompt = say("wog.107.visit.noMovepoints"); return end
        school.ask(r, 1, say("wog.107.visit.question"))
    elseif phase == 1 then
        if e.choice == 1 then cast(e, r) end
    elseif phase == 10 then
        catch(e, r)
    elseif phase == 11 then
        r.prompt = say(107026)
    elseif phase == 12 then
        trade(e, r)
    elseif phase == 20 then
        r.memo[0] = 1+api.draw(0,4)
        school.show(r, say(107050), {UNIT,box.troops(r.memo[0],e.state[7])})
        go(r, 21)
    elseif phase == 21 then
        r.action, r.phase, r.enemy, r.quantity = "battle", 22, e.state[7], e.memo[0]
    elseif phase == 30 then
        show(r, say(107037), {"chest"}, {107061}, say(107060))
        r.phase = 31
    elseif phase == 31 then
        open(e, r)
    elseif phase == 40 then
        school.ask(r, 41, say(107051))
    elseif phase == 41 then
        if e.choice == 0 then
            r.prompt = say(107053)
        elseif e.state[3] > 1 then
            deadEnd(e, r)
        else
            -- The tunnel can return to this well or choose a covered exit.
            r.includeSelf, r.underVisitors = true, true
            r.action, r.phase, r.search, r.target, r.pick = "find", 42, "well", -1, 0
        end
    elseif phase == 42 then
        if e.hits == 0 then return end
        r.includeSelf, r.underVisitors = true, true
        r.action, r.phase, r.search, r.target, r.pick = "find", 43, "well", -1, api.draw(0,e.hits-1)
    elseif phase == 43 then
        if not e.found then return end
        if e.match == HERO or (e.targetX == e.x and e.targetY == e.y and e.targetZ == e.z) then
            deadEnd(e, r)
        else
            r.action, r.prompt = "travel", say(107052)
        end
    elseif phase == 51 then
        local name = {Z301=api.name("unit", e.memo[0])}
        if e.choice == 0 then r.prompt = say(107057,name); return end
        -- The words are for a hero who loses.
        r.prompt = say(107058,name)
        r.action, r.phase, r.enemy, r.quantity = "battle", 52, e.memo[0], 1
    elseif phase == 52 then
        r.payment.change[e.memo[1]], r.payment.change[GOLD] = e.memo[2], e.memo[3]
        school.show(r, say(107055,{Z301=api.name("unit", e.memo[0])}), {e.memo[1],e.memo[2]}, {GOLD,e.memo[3]})
        go(r, 53)
    elseif phase == 53 then
        r.prompt = say(107056,{Z301=api.name("unit", e.memo[0])})
    end
end
return {onLandmark=register, onSiteStart=fill, onAdventureQuery=actions.hint(hint), onVisit=actions.site(WELL, visit)}
