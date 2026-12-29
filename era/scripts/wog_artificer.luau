--!strict
--@script 52
--@option 26
-- WoG 26. The Artificer improves, exchanges and combines artifacts and buys them.
-- The second job of a day costs twice as much.
local api = require("./api")
local actions = require("./visit_actions")
local box = require("./box")
type Values = {[string]: string | number}
local text = require("./text_wog_52").say
-- Most texts begin with the name.
local function say(key: string | number, values: Values?): string
    local all: Values = values or {}
    all.Z126000 = text("126000")
    return text(key, all)
end
local GOLD, MITHRIL, ARTIFACT = 6, 7, 8
local PENDANT = 108

local upgrade: {[number]: number} = {}
local function cost(gold: number, ids: {number})
    for _,id in ids do upgrade[id] = gold end
end
cost(1000,{7,13,19,25,76,118})
cost(1500,{8,14,20,26,54,57,60,63,66,73,119})
cost(2000,{9,15,21,27,31,37,41,77,120})
cost(2500,{10,16,22,28,117,121})
cost(3000,{38,42,55,58,61,64,67,74,116})
cost(4000,{32,39,43,94,95})
cost(5000,{45,71})
cost(6000,{33})
cost(7500,{11,17,23,29,70})
cost(8000,{34,69,97})
cost(10000,{35,83})
local target: {[number]: number} = {[45]=PENDANT,[69]=99,[70]=98,[71]=123,[83]=126,
    [94]=96,[95]=96,[97]=99,[116]=115,[117]=116}
local fee: {[number]: number} = {[11]=1,[17]=1,[23]=1,[29]=1,[45]=1,[31]=2,[70]=3,
    [32]=4,[83]=5,[33]=6,[34]=8,[35]=10}

type Swap = {ids: {number}, gold: number, mithril: number, enhancedGold: number?, enhancedMithril: number?}
local swaps: {Swap} = {
    {ids={46,47,48}, gold=1000, mithril=0},
    {ids={49,50,51}, gold=1000, mithril=0},
    {ids={52,53}, gold=1000, mithril=0},
    {ids={79,80,81,82}, gold=2500, mithril=1, enhancedMithril=3},
    {ids={84,85}, gold=1500, mithril=0},
    {ids={87,86,88,89}, gold=10000, mithril=10},
    {ids={94,95}, gold=2500, mithril=0},
    {ids={103,104}, gold=1000, mithril=1, enhancedGold=7500},
    {ids={109,110,111,113}, gold=2500, mithril=0},
    {ids={112,114}, gold=1500, mithril=0},
}
type Recipe = {ids: {number}, to: number, gold: number, mithril: number, enhancedGold: number?}
local recipes: {Recipe} = {
    {ids={37,45}, to=153, gold=5000, mithril=5, enhancedGold=7500},
    {ids={46,47,48,49,50,51}, to=PENDANT, gold=2500, mithril=0},
    {ids={79,80,81,82}, to=93, gold=10000, mithril=10},
}
-- The places on the body in the order of the lists, each with its text.
local places = {0,1,2,3,4,5,6,7,8,9,10,11,12,18}

local function total(e: api.Visit, id: number): number
    local count = 0
    for i = 0,18 do if e.worn[i] == id then count += 1 end end
    for i = 0,63 do if e.items[i].id == id then count += 1 end end
    return count
end
local function wearing(e: api.Visit, id: number): number
    for i = 0,18 do if e.worn[i] == id then return i end end
    return -1
end
local function packed(e: api.Visit, id: number): number
    for i = 0,63 do if e.items[i].id == id then return i end end
    return -1
end
-- Take one copy away, from the body or from the backpack first.
local function take(e: api.Visit, r: api.VisitResult, id: number, bodyFirst: boolean)
    local worn, pack = wearing(e,id), packed(e,id)
    if worn >= 0 and (bodyFirst or pack < 0) then
        r.consume[worn] = true
    elseif pack >= 0 then
        r.discard[pack] = true
    end
end

local function upgradeable(e: api.Visit, id: number): boolean
    return upgrade[id] ~= nil and not e.banned[target[id] or id+1]
end
local function price(e: api.Visit, id: number): number
    local gold = upgrade[id]
    if e.enhanced and (id == 76 or id == 77) then gold = gold*3//2 end
    if api.profile.wog_artifact_boost~=nil and (id == 57 or id == 58) then gold += 1000 end
    return gold
end
local function swapOf(id: number): Swap?
    for _,swap in swaps do if table.find(swap.ids,id) then return swap end end
    return nil
end
-- Only offer exchanges into artifacts allowed on this map.
local function others(e: api.Visit, id: number): {number}
    local swap, list = swapOf(id), {} :: {number}
    if not swap then return list end
    local ids = if id == 89 then {87,88,86} else swap.ids
    for _,to in ids do
        if to ~= id and not e.banned[to] then table.insert(list,to) end
    end
    return list
end
local function swapPrice(e: api.Visit, id: number): (number, number)
    local swap = swapOf(id) :: Swap
    return if e.enhanced then swap.enhancedGold or swap.gold else swap.gold,
        if e.enhanced then swap.enhancedMithril or swap.mithril else swap.mithril
end

type Offer = {from: string, to: number, gold: number, mithril: number, take: {number}}

-- The worn artifacts for service 1 or 2.
local function eligible(e: api.Visit, service: number): {number}
    local slots: {number} = {}
    for _,slot in places do
        local id = e.worn[slot]
        if id >= 7 and (if service == 1 then upgradeable(e,id) else #others(e,id) > 0) then
            table.insert(slots,slot)
        end
    end
    return slots
end
local function groups(e: api.Visit): {number}
    local list: {number} = {}
    for index,recipe in recipes do
        local all = not e.banned[recipe.to]
        for _,id in recipe.ids do all = all and total(e,id) > 0 end
        if all then table.insert(list,index) end
    end
    return list
end
local function groupName(recipe: Recipe): string
    local names: {string} = {}
    for i = 1,math.min(4,#recipe.ids) do names[i] = api.name("artifact", recipe.ids[i]) end
    if #names == 2 then return say(126053, {Z1=names[1], Z2=names[2]}) end
    return table.concat(names, say("wog.comma")) .. (if #recipe.ids > 4 then "..." else "")
end

-- Phases: 0 the main menu, 1 its answer, 2 a list, 3 its answer, 4 the artifact to
-- get, 10 the offer, 5 its answer, 6 a second job, 11 its answer, 7 to 9 the sale.
-- memo: the service, the page or the selected recipe or item ID, the artifact to get or the
-- payment, and whether this is a second job at once.
local NOTHING = 126013
local turnPage, leaveList = 253, 254

-- A window with a round button for each row. The last one, which leaves, is marked.
local function rows(r: api.VisitResult, phase: number, title: string, labels: {string})
    r.action, r.phase = "box", phase
    box.radio(r.box, title, labels, #labels-1)
end

local function menu(e: api.Visit, r: api.VisitResult, used: number)
    if used >= 2 then r.prompt = say(126012); return end
    local labels: {string} = {}
    for i = 0,3 do table.insert(labels, say(126034+i)) end
    if e.mithril then table.insert(labels, say(126047)) end
    table.insert(labels, say(126038))
    rows(r, 1, say(126001+used), labels)
end

-- Back to the list after a refusal, or to the menu if it had one entry.
local function back(r: api.VisitResult, count: number)
    r.action, r.phase = "again", if count > 1 then 2 else 0
    r.memo[1] = 0
end

local function list(e: api.Visit, r: api.VisitResult)
    local service = e.memo[0]
    local labels: {string} = {}
    local entries = if service == 4 then groups(e) else eligible(e,service)
    if service == 4 then
        for _,index in entries do table.insert(labels,groupName(recipes[index])) end
    else
        for _,slot in entries do
            table.insert(labels, api.name("artifact", e.worn[slot]) .. say(126013+table.find(places,slot) :: number))
        end
    end
    if #labels == 0 then
        r.action, r.phase, r.prompt = "again", 0, say(126004)
        return
    end
    local values: Values = {V4119=#labels}
    local single = #labels == 1
    local title = say(if service == 1 then (if single then 126005 else 126006)
        elseif service == 2 then (if single then 126044 else 126045) else 126042, values)
    -- Twelve and more stand on two pages, the first with ten.
    local paged = #labels > 11
    local shown: {string} = {}
    for i = if paged and e.memo[1] == 1 then 11 else 1, if paged and e.memo[1] == 0 then 10 else #labels do
        local entry = entries[i]
        if service == 4 then actions.key(r, #shown, entry)
        else actions.key(r, #shown, e.worn[entry], entry) end
        table.insert(shown, labels[i])
    end
    if paged then
        actions.key(r, #shown, turnPage)
        table.insert(shown, say(126028+e.memo[1]))
    end
    actions.key(r, #shown, leaveList)
    table.insert(shown, say(NOTHING))
    rows(r, 3, title, shown)
end

-- The artifacts, price and texts of the job in memo.
local function offer(e: api.Visit, used: number): (Offer?, number)
    local service, id = e.memo[0], e.memo[1]
    local found: Offer
    local count: number
    if service == 4 then
        local options = groups(e)
        if not table.find(options, id) then return nil, 0 end
        local recipe = recipes[id]
        count = #options
        found = {from=groupName(recipe), to=recipe.to, mithril=recipe.mithril, take=recipe.ids,
            gold=if e.enhanced then recipe.enhancedGold or recipe.gold else recipe.gold}
    else
        local slots = eligible(e,service)
        local slot = e.selection.slot
        if not table.find(slots, slot) or e.worn[slot] ~= id then return nil, 0 end
        count = #slots
        found = {from=api.name("artifact", id), to=e.memo[2], gold=0, mithril=0, take={id}}
        if service == 1 then
            found.to, found.gold, found.mithril = target[id] or id+1, price(e,id), fee[id] or 0
        else
            if not table.find(others(e,id), found.to) then return nil, 0 end
            found.gold, found.mithril = swapPrice(e,id)
        end
    end
    found.gold *= used+1
    found.mithril *= used+1
    return found, count
end

local function propose(e: api.Visit, r: api.VisitResult, used: number)
    local job = offer(e,used)
    if not job then r.action, r.phase = "again", 0; return end
    local values: Values = {V4135=job.gold, Y2=job.mithril, Z161=job.from, Z162=api.name("artifact", job.to)}
    local free = job.mithril == 0
    actions.ask(r, 5, say(if e.memo[0] == 1 then (if free then 126007 else 126031)
        else (if free then 126040 else 126041), values))
    local pictures: {{number}} = {{GOLD, -100000-job.gold}, {ARTIFACT, job.to}}
    if e.memo[0] ~= 4 then
        table.insert(pictures, 1, {ARTIFACT, job.take[1]})
    elseif not free then
        table.insert(pictures, 2, {MITHRIL, -100000-job.mithril})
    end
    for i,picture in pictures do r.pictures[i-1].kind, r.pictures[i-1].id = picture[1], picture[2] end
end

local function complete(e: api.Visit, r: api.VisitResult, used: number, product: number, gold: number, mithril: number)
    r.artifact = product
    r.payment.change[GOLD], r.payment.change[MITHRIL] = -gold, -mithril
    r.movement = math.max(0,e.movement-100)
    r.state[0], r.state[1] = e.day, used+1
end

local function finish(e: api.Visit, r: api.VisitResult, used: number)
    local job, count = offer(e,used)
    if not job then r.action, r.phase = "again", 0; return end
    if e.choice ~= 1 then back(r,count); return end
    -- Lines 540, 1252 and 1560 read a second balance only for jobs priced in bars.
    local gold = e.wallet.resources[GOLD] < job.gold
    local mithril = job.mithril > 0 and e.wallet.resources[MITHRIL] < job.mithril
    if gold or mithril then
        local values: Values = {V4135=job.gold, Y2=job.mithril}
        back(r,count)
        actions.show(r, say(if not mithril then 126008 elseif not gold then 126032 else 126033, values),
            if gold then {36,job.gold} else {MITHRIL,job.mithril}, if gold and mithril then {MITHRIL,job.mithril} else nil)
        return
    end
    if e.memo[0] == 4 then
        for _,id in job.take do take(e,r,id,true) end
    else
        r.consume[e.selection.slot] = true
    end
    complete(e,r,used,job.to,job.gold,job.mithril)
    actions.show(r, say(126046), {ARTIFACT, job.to})
    -- After a second job at once the menu tells that the day is over.
    if used == 0 then r.action, r.phase = "again", 6
    elseif e.memo[3] == 1 then r.action, r.phase = "again", 0 end
end

local function sale(e: api.Visit, r: api.VisitResult)
    if e.phase == 1 then
        local count = 0
        for slot = 0,63 do
            local id = e.items[slot].id
            if id <= 1 then continue end
            actions.picture(r, count, ARTIFACT, id, id, slot)
            count += 1
            if count == 8 then break end
        end
        if count == 0 then r.action, r.phase, r.prompt = "again", 0, say(126049); return end
        r.action, r.phase = "box", 7
        box.pick(r.box, say(126048))
        return
    end
    local slot, id = e.selection.slot, actions.selected(e)
    if slot < 0 or id <= 1 or e.items[slot].id ~= id or e.choice < 0 or e.phase == 9 and e.choice ~= 1 then
        actions.again(r, 0)
        return
    end
    local gold, mithril = e.worth[id]//4, e.worth[id]//4000+1
    local values: Values = {Z1=api.name("artifact", id), Y5=mithril, Y6=gold}
    if e.phase == 7 then
        r.action, r.phase, r.prompt = "pick", 8, say(126050,values)
        for i,picture in {{MITHRIL,mithril},{GOLD,gold},{ARTIFACT,id}} do
            r.pictures[i-1].kind, r.pictures[i-1].id = picture[1], picture[2]
        end
    elseif e.phase == 8 then
        r.memo[2] = e.choice
        actions.ask(r, 9, say(126051+e.choice,values), {ARTIFACT,id}, if e.choice == 0 then {MITHRIL,mithril} else {GOLD,gold})
    else
        r.discard[slot] = true
        if e.memo[2] == 0 then r.payment.change[MITHRIL] = mithril else r.payment.change[GOLD] = gold end
        r.action, r.phase = "again", 0
    end
end

-- The AI accepts an upgrade only above the full price, then receives the
-- difficulty discount. Exchanges and combinations use the discounted tariff
-- once, even on the second job (1242, 1451 and 1551). AI pays no Mithril.
local slotsByClass: {{number}} = {{0}, {1}, {2}, {3}, {4}, {5}, {6,7}, {8}, {9,10,11,12,18}}

-- A negative slot means nothing to stow. A nil slot means the proposed
-- upgrade would displace an artifact that cannot go into the backpack.
local function displaced(e: api.Visit, id: number, to: number): (number?, number)
    local class = e.places[to]
    if class == e.places[id] then return -1, 0 end
    local candidates = slotsByClass[class]
    if not candidates then return nil, 0 end
    local best, cost = -1, 0
    for _,slot in candidates do
        local item = e.worn[slot]
        if item < 0 then return -1, 0 end
        if item >= 7 and (best < 0 or e.worth[item] < cost) then
            best, cost = slot, e.worth[item]
        end
    end
    if best < 0 or packed(e,-1) < 0 then return nil, 0 end
    -- The four primary-stat upgrades retain the script's valuation bonus.
    return best, if id >= 32 and id <= 35 then cost-1500 else cost
end

local function computerUpgrade(e: api.Visit, r: api.VisitResult, used: number)
    local best, from, to, seat = 0, -1, -1, -1
    for _,slot in eligible(e,1) do
        local id = e.worn[slot]
        local product = target[id] or id+1
        local gold = price(e,id)*(used+1)
        if e.wallet.resources[GOLD] <= gold or product == PENDANT and e.town == 4 then continue end
        gold //= math.max(1,e.difficulty)
        local place, loss = displaced(e,id,product)
        if place and gold > best and e.worth[product] > e.worth[id]+loss then
            best, from, to, seat = gold, slot, product, place
        end
    end
    if from < 0 then return end
    r.doff, r.consume[from] = seat, true
    complete(e,r,used,to,best,0)
end

-- Two equal rings on the hands: one goes to the backpack and the other kind comes out.
local function computerRings(e: api.Visit, r: api.VisitResult)
    local id = e.worn[6]
    if id ~= e.worn[7] or id ~= 94 and id ~= 95 then return end
    local other = packed(e, if id == 94 then 95 else 94)
    if other < 0 and packed(e,-1) < 0 then return end
    r.doff = 6
    if other >= 0 then
        r.discard[other] = true
        r.artifact = e.items[other].id
    end
end

local function computerExchange(e: api.Visit, r: api.VisitResult, used: number)
    local best, from, to, charge = 0, 0, 0, 0
    for _,slot in eligible(e,2) do
        local id = e.worn[slot]
        -- Keep the Spirit of Oppression and, for Necropolis, the Hourglass.
        if id == 84 or id == 85 and e.town == 4 or id > 108 and id < 115 then continue end
        local gold = swapPrice(e,id)//math.max(1,e.difficulty)
        if e.wallet.resources[GOLD] < gold or total(e,id) < 2 or e.worth[id] <= best then continue end
        for _,product in others(e,id) do
            if total(e,product) == 0 then
                best, from, to, charge = e.worth[id], id, product, gold
                break
            end
        end
    end
    if from == 0 then return end
    local worn = 0
    for i = 0,18 do if e.worn[i] == from then worn += 1 end end
    take(e,r,from,worn > 1)
    complete(e,r,used,to,charge,0)
end

local function computerGroup(e: api.Visit, r: api.VisitResult, used: number)
    local recipe = recipes[2]
    if e.banned[recipe.to] or e.worn[2] > 0 then return end
    for _,id in recipe.ids do if total(e,id) == 0 then return end end
    local gold = recipe.gold//math.max(1,e.difficulty)
    if e.wallet.resources[GOLD] < gold then return end
    for _,id in recipe.ids do take(e,r,id,false) end
    complete(e,r,used,recipe.to,gold,0)
end

local function computer(e: api.Visit, r: api.VisitResult, used: number)
    r.closed = true
    if used >= 2 then return end
    if e.phase == 0 then computerUpgrade(e,r,used)
    elseif e.phase == 1 or e.phase == 3 then computerRings(e,r)
    elseif e.phase == 2 or e.phase == 4 then computerExchange(e,r,used)
    else computerGroup(e,r,used); return end
    r.action, r.phase = "again", e.phase+1
end

local function visit(e: api.Visit, r: api.VisitResult)
    r.seen = true
    local used = if e.day == e.state[0] then e.state[1] else 0
    if not e.human then computer(e,r,used); return end
    local phase = e.phase
    if phase == 0 then
        menu(e,r,used)
    elseif phase == 1 then
        if e.choice < 0 then r.reply = "cancel"; return end
        if e.choice < 3 then
            r.memo[0], r.memo[1] = ({1,2,4})[e.choice+1], 0
            r.action, r.phase = "again", 2
        elseif e.choice == 3 then
            r.action, r.phase, r.prompt = "again", 0, say(126043)
        elseif e.choice == 4 and e.mithril then
            sale(e,r)
        end
    elseif phase == 2 then
        list(e,r)
    elseif phase == 3 then
        local service, id = e.memo[0], actions.selected(e)
        if e.choice < 0 or id == leaveList then
            actions.again(r, 0)
        elseif id == turnPage then
            r.memo[1] = 1-e.memo[1]
            actions.again(r, 2)
        else
            r.memo[1] = id
            actions.again(r, 10)
            if service ~= 2 then return end
            local slot = e.selection.slot
            if slot < 0 or e.worn[slot] ~= id then actions.again(r, 0); return end
            local options = others(e, id)
            if #options == 0 then actions.again(r, 0); return end
            r.memo[2] = options[1]
            if #options == 1 then return end
            local labels: {string} = {}
            for _,to in options do
                actions.key(r, #labels, to, slot)
                table.insert(labels, api.name("artifact", to))
            end
            actions.key(r, #labels, leaveList)
            table.insert(labels, say(NOTHING))
            rows(r, 4, say(126039), labels)
        end
    elseif phase == 4 then
        local to = actions.selected(e)
        if e.choice < 0 or to == leaveList then back(r,#eligible(e,2)); return end
        r.memo[2] = to
        actions.again(r, 10)
    elseif phase == 10 then
        propose(e,r,used)
    elseif phase == 5 then
        finish(e,r,used)
    elseif phase == 6 then
        actions.ask(r, 11, say(126030))
    elseif phase == 11 then
        if e.choice == 1 then
            r.action, r.phase = "again", 0
            r.memo[3] = 1
        end
    else
        sale(e,r)
    end
end

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 52 then r.name, r.hint, r.weekly = say(126000), say(126009), true end
end
local function hint(e: api.LandmarkView): string?
    if e.site == 52 then return say(126009 + (if e.day == e.state[0] then e.state[1] else 0)) end
    return nil
end
return {onLandmark=register, onAdventureQuery=actions.hint(hint), onVisit=actions.site(52, visit)}
