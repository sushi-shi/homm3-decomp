--!strict
--@script 66
--@option 12
-- WoG 12 (script 66). The first visitor of a week sees an artifact of the map for
-- nothing. Later searches cost 100 gold each, three a day.
local api = require("./api")
local actions = require("./visit_actions")
local school = require("./academies")
local say = require("./text_wog_66").say
local SKULL, GOLD, MITHRIL = 50, 6, 7
local ART, BOX, SCROLL = 5, 6, 93
local plural: {[number]: boolean} = {
    [32]=true,[41]=true,[47]=true,[56]=true,[59]=true,[62]=true,[70]=true,[72]=true,[90]=true,[98]=true,[125]=true,
}
local goods = {1,1,3,3,4,5,4,5}
local names: {[number]: number} = {[1]=112040, [3]=112041, [4]=112042, [5]=112043}

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == SKULL then r.name = say(112001) end
end

local function go(r: api.VisitResult, phase: number) r.action, r.phase = "again", phase end

local function trim(s: string): string return (string.gsub(string.gsub(s, "^%s+", ""), "%s+$", "")) end

-- The shipped English and Russian spell and item tables use single-byte
-- names. Luau's string.lower handles ASCII only. CP1251 also separates Yo.
local function folded(s: string): string
    return (string.gsub(string.lower(trim(s)), "[\168\192-\223]", function(letter: string): string
        local code = string.byte(letter)
        return string.char(if code == 168 then 184 else code+32)
    end))
end

local function within(part: string, whole: string): boolean
    local a, b = folded(part), folded(whole)
    return a ~= "" and string.find(b, a, 1, true) ~= nil
end

-- memo: the kind of the thing and its number, the resource for the answer, and
-- whether the Grail came from a name.
local function title(r: api.VisitResult, gold: boolean?): string
    local kind, id = r.memo[0], r.memo[1]
    if kind == BOX then return say(112014) end
    if kind == SCROLL then return say(112071,{Z23=api.name("spell", id)}) end
    if id == 2 and r.memo[3] == 1 then return say(112004) end
    if id == 158 and r.memo[2] > 0 then return say(112080) end
    if gold and id == 36 then return say(112035) end
    if gold and id == 61 then return say(112036) end
    return api.name("artifact", id)
end

local function picture(r: api.VisitResult): {number}
    return if r.memo[0] == SCROLL then {9,r.memo[1]} else {8,r.memo[1]}
end

local function offer(r: api.VisitResult, kind: number, id: number, named: boolean)
    r.memo[0], r.memo[1], r.memo[2], r.memo[3] = kind, id, 0, if named then 1 else 0
    local name = {Z23=title(r)}
    if kind == BOX then
        school.ask(r, 8, say(112018,name))
    else
        school.ask(r, 8, say(if kind == ART then 112016 else 112017, name), picture(r))
    end
end

-- A complete name or caption wins over earlier partial matches. Some
-- spell tables abbreviate Protection in the first word (script 66, line 527).
local function spells(e: api.Visit): {number}
    local query, short = folded(e.query), folded(say(112078))
    local matches: {number} = {}
    if query == "" then return matches end
    for id = 0, 69 do
        local name = folded(api.name("spell", id))
        if name == "" then continue end
        local caption = folded(say(112070,{Z22=name}))
        if query == name or query == caption then return {id} end
        local rest = if string.sub(name,1,#short+1) == short .. " " then string.sub(name,#short+1) else ""
        local partial = string.find(name,query,1,true) or string.find(caption,query,1,true)
        if rest ~= "" then
            local full = folded(say(112079)) .. rest
            local label = folded(say(112070,{Z22=full}))
            if query == full or query == label then return {id} end
            partial = partial or string.find(full,query,1,true) or string.find(label,query,1,true)
        end
        if partial then table.insert(matches,id) end
    end
    return matches
end

-- The native menu has eleven rows and keeps the query between choices.
-- Use nine for results, leaving room to page both ways without paying.
local previousPage, nextPage = 70, 71
local function spellNamed(e: api.Visit, r: api.VisitResult): boolean
    local ids = spells(e)
    local offset = 0
    if e.phase == 16 then
        local id = actions.selected(e)
        if e.choice < 0 then r.reply = "cancel"; return true end
        if id == previousPage then offset = e.memo[0] - 9
        elseif id == nextPage then offset = e.memo[0] + 9
        elseif table.find(ids,id) then
            offer(r, SCROLL, id, false)
            return true
        else
            r.reply = "refuse"
            return true
        end
        if offset < 0 or offset >= #ids then r.reply = "refuse"; return true end
    elseif #ids == 0 then return false
    elseif #ids == 1 then offer(r, SCROLL, ids[1], false); return true end
    r.action, r.phase, r.memo[0] = "menu", 16, offset
    r.prompt = say(112069,{Z26=e.heroName})
    local rows = math.min(9, #ids-offset)
    for i = 1, rows do
        local id = ids[offset+i]
        actions.key(r, i-1, id)
        r.choices[i-1] = api.name("spell", id)
    end
    if offset > 0 then
        actions.key(r, rows, previousPage)
        r.choices[rows] = "< ..."
    end
    if offset+rows < #ids then
        local row = rows + (if offset > 0 then 1 else 0)
        actions.key(r, row, nextPage)
        r.choices[row] = "... >"
    end
    return true
end

-- IF:D supplies the question and the label above the edit control separately.
local function ask(r: api.VisitResult, phase: number, question: string, label: string)
    r.action, r.phase = "box", phase
    r.box.kind, r.box.text, r.box.title, r.box.cancel = "line", question, label, true
end

local function request(e: api.Visit, r: api.VisitResult)
    local query = e.query
    local keyword = folded(query)
    if e.choice < 0 or keyword == "" then return end
    local digits = string.match(query, "^%d+")
    local id = if digits then tonumber(digits) or -1 else -1
    if e.phase == 7 then
        if id >= 0 and id <= 69 then offer(r, SCROLL, id, false); return end
        if spellNamed(e, r) then return end
    elseif id == 171 then
        offer(r, BOX, 0, false)
        return
    elseif id == 1 or keyword == folded(say(112006)) or keyword == folded(say(112007)) or keyword == folded(say(112008)) then
        ask(r, 7, say(112068), say(112069,{Z26=e.heroName}))
        return
    elseif id >= 0 and id < 171 then
        offer(r, ART, id, false)
        return
    elseif within(query, say(112011)) or within(query, say(112012)) or within(query, say(112013)) then
        offer(r, BOX, 0, false)
        return
    else
        if query == say(112009) then query = say(112010) end
        for item = 0, 170 do
            local name = api.name("artifact", item)
            if item ~= 144 and item ~= 145 and (within(query, name) or within(name, query)) then
                offer(r, ART, item, true)
                return
            end
        end
        if not digits and spellNamed(e, r) then return end
    end
    r.prompt = say(112021,{Z1=query})
end

-- Previously the last search day doubled as the week of the last free vision.
-- Preserve that week's use on old saves. A new search with no vision available
-- records -1 so that placing a loose artifact later can still grant the vision.
local function visionWeek(e: api.Visit): number
    if e.state[3] ~= 0 then return e.state[3] end
    return if e.state[0] > 0 then (e.state[0]-1)//7+1 else -1
end

-- Two bits per player at this Skull. Migrate the last known buyer's allowance
-- before anyone else buys a search, even if the first buyer today has changed.
local function paidToday(e: api.Visit): number
    if e.state[0] ~= e.day then return 0 end
    if e.state[4] ~= 0 then return e.state[4] end
    local buyer = e.state[1]
    if buyer < 0 or buyer >= 8 then return 0 end
    return bit32.replace(0, math.clamp(e.state[2], 0, 3), 2*buyer, 2)
end

local function pay(e: api.Visit, r: api.VisitResult)
    if e.choice == 0 then r.prompt = say(112019); return end
    local today = paidToday(e)
    local count = bit32.extract(today, 2*e.player, 2)
    if count == 3 then r.prompt = say(112072); return end
    if e.wallet.resources[GOLD] < 100 then r.prompt = say(112020); return end
    r.payment.change[GOLD] = -100
    r.state[0], r.state[1], r.state[2] = e.day, e.player, count+1
    r.state[3], r.state[4] = visionWeek(e), bit32.replace(today, count+1, 2*e.player, 2)
    school.show(r, say(112022,{Z26=e.heroName}), {GOLD,-100100})
    go(r, 9)
end

local function place(e: api.Visit): string
    return say(if not e.found then 112025 elseif e.targetZ == 0 then 112023 else 112024)
end

local function be(r: api.VisitResult, one: number): string
    return say(if r.memo[0] == ART and plural[r.memo[1]] then one+3 else one)
end

local function directions(e: api.Visit, r: api.VisitResult)
    local x, y = e.targetX-e.x, e.targetY-e.y
    go(r, 14)
    -- Straight above or below there is nothing to say.
    if x == 0 and y == 0 then return end
    local text = if x > 0 then (if y < 0 then 112054 elseif y > 0 then 112055 else 112056)
        elseif x < 0 then (if y < 0 then 112057 elseif y > 0 then 112058 else 112059)
        else (if y > 0 then 112060 else 112061)
    local far, wide = math.abs(y), math.abs(x)
    r.prompt = say(text, {
        Z23=title(r,true), Z24=place(e), Z42=be(r,112026), Z43=be(r,112027), V25=far, V26=wide,
        Z27=say(if far == 1 then 112048 else 112049), Z28=say(if wide == 1 then 112050 else 112051),
    })
end

local function price(e: api.Visit): number
    -- Lines 607-641 ask even without option 36. Only a yes tests the balance.
    if e.memo[0] == SCROLL then return 6 end
    return if e.memo[0] == ART and e.memo[1] >= 7 then 3*e.rarity[e.memo[1]] else 0
end

-- Line 607.
local function bring(e: api.Visit, r: api.VisitResult)
    local due = price(e)
    if due == 0 then return end
    if due == 3 or due == 48 then school.show(r, say("wog.12.cantBring"), picture(r)); return end
    school.ask(r, 31, say(112073,{Y2=due, Z23=title(r)}), {MITHRIL,due})
end

local function visit(e: api.Visit, r: api.VisitResult)
    local phase = e.phase
    if phase == 0 then
        r.seen, r.closed = true, true
        if not e.human or e.player < 0 or e.player >= 8 then return end
        go(r, if e.week > visionWeek(e) then 1 else 5)
    elseif phase == 1 then
        r.action, r.phase, r.search, r.target, r.pick = "find", 2, "artifact", -1, 0
    elseif phase == 2 and e.hits == 0 or phase == 3 and (not e.found or e.match < 0 or e.match > 170) then
        r.prompt = api.translated("wog.12.empty", true) or "I see no artifacts on the map. Your free vision is still available."
        go(r, 5)
    elseif phase == 2 then
        r.action, r.phase, r.search, r.target, r.pick = "find", 3, "artifact", -1, api.draw(1,e.hits)-1
    elseif phase == 3 then
        r.state[3] = e.week
        r.memo[0], r.memo[1], r.memo[2], r.memo[3] = ART, e.match, 0, 0
        school.show(r, say(112077,{Z26=e.heroName}), {8,e.match})
        go(r, 4)
    elseif phase == 4 then
        r.expose, r.look = 1, 2000
        go(r, 30)
    elseif phase == 5 then
        local asked = say(112002,{Z26=e.heroName})
        if bit32.extract(paidToday(e), 2*e.player, 2) == 3 then
            r.prompt = "{" .. say(112001) .. "}\n\n" .. asked .. "\n\n" .. say(112072)
            return
        end
        ask(r, 6, asked, say(112003,{y33=171}))
    elseif phase == 6 or phase == 7 then
        request(e, r)
    elseif phase == 8 then
        pay(e, r)
    elseif phase == 9 then
        r.action, r.phase, r.pick = "find", 10, 0
        if e.memo[0] == BOX then r.search, r.target = "box", 0
        else r.search, r.target = if e.memo[0] == SCROLL then "scroll" else "artifact", e.memo[1] end
    elseif phase == 10 then
        r.memo[2] = 1
        r.prompt = say(112037,{Z23=title(r,true), Z43=be(r,112027), Z24=place(e)})
        if e.found then go(r, 11) end
    elseif phase == 11 then
        local good = goods[1+api.draw(0,7)]
        r.memo[2] = good
        school.ask(r, 12, say(112044,{Z41=say(names[good]), Z23=title(r)}), {good,2})
    elseif phase == 12 then
        local good = e.memo[2]
        if e.choice == 0 then r.prompt = say(112045,{Z23=title(r)}); return end
        if e.wallet.resources[good] < 2 then school.show(r, say(112046,{Z41=say(names[good])}), {good,2}); return end
        r.requireTarget, r.payment.change[good] = true, -2
        school.show(r, say(112047), {good,-100002})
        go(r, 13)
    elseif phase == 13 then
        directions(e, r)
    elseif phase == 14 then
        school.ask(r, 15, say(112064,{Z23=title(r), Z44=be(r,112028)}), {GOLD,1000})
    elseif phase == 15 then
        if e.choice == 0 then r.prompt = say(112065,{Z23=title(r)}); return end
        if e.wallet.resources[GOLD] < 1000 then school.show(r, say(112066,{Z26=e.heroName}), {GOLD,1000}); return end
        r.requireTarget, r.payment.change[GOLD] = true, -1000
        school.show(r, say(112067,{Z26=e.heroName, Z23=title(r)}), {GOLD,-101000})
        go(r, 4)
    elseif phase == 16 then
        spellNamed(e, r)
    elseif phase == 30 then
        bring(e, r)
    elseif phase == 31 and e.choice == 1 then
        local due = price(e)
        if e.wallet.resources[MITHRIL] < due then school.show(r, say(112074,{Z26=e.heroName}), {MITHRIL,due}); return end
        r.bring, r.payment.change[MITHRIL] = due, -due
        school.show(r, say(if e.memo[0] == ART then 112075 else 112076, {Z26=e.heroName}), picture(r))
    end
end
return {onLandmark=register,onVisit=actions.site(SKULL, visit)}
