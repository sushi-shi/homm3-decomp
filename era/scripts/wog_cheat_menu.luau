--!strict
--@setting 1
--@script 1
--@option 77
-- "1 wog - cheat menu.erm". The setting says whether the menu is already on when
-- a map begins; Alt and three clicks on the small map turn it on and off.
-- The script runs from its start for each step and gets the answers so far. The
-- first question without an answer goes to the player, the changes since the last
-- answered one are made before that.
local api = require("./api")
local windows = require("./box")
local engine = require("./wog_engine")
local primaryCap = require("./wog").maxPrimary
local extendedLevel = require("./trainer_constants").levels[2]
local say = require("./text_wog_1").say

local e: api.CheatMenu = nil :: any
local r: api.CheatMenuResult = nil :: any
local passed, made, waiting = 0, 0, false

-- The next answer, or true if it is this question's turn to be asked.
local function reply(): (number?, boolean)
    if waiting then return nil, false end
    if passed == e.asked then
        waiting = true
        return nil, true
    end
    passed += 1
    return e.replies[passed - 1], false
end

-- One change. "assign" replaces what is there, otherwise the value is added.
local function change(operation: typeof(r.changes[0].operation), id: number, value: number, assign: boolean?, unit: number?)
    if waiting or passed < e.asked then return end
    local c = r.changes[made]
    c.operation, c.id, c.value, c.assign, c.unit = operation, id, value, assign == true, unit or -1
    made += 1
    r.count = made
end
local function use() if not waiting and passed == e.asked then r.uses += 1 end end

local function message(text: string)
    local _, ask = reply()
    if ask then r.action, r.box.kind, r.box.text = "box", "message", text end
end
local function question(text: string): boolean
    local answer, ask = reply()
    if ask then r.action, r.box.kind, r.box.text = "box", "question", text end
    return answer == 1
end
-- The number of the chosen row, from 1. Row 12 is the way out of a menu.
local function radio(title: string, rows: {string}, start: number): number?
    local answer, ask = reply()
    if ask then
        r.action = "box"
        windows.radio(r.box, title, rows, start - 1)
    end
    return answer
end
local function blank(line: string): boolean return string.find(line, "[^\1-\32]") == nil end
-- Cancel and blank input stop the current command.
local function input(text: string, title: string): string?
    local answer, ask = reply()
    if ask then
        r.action, r.box.kind, r.box.text, r.box.title, r.box.cancel = "box", "line", text, title, true
    end
    if not answer or answer < 0 then return nil end
    local line = e.lines[passed - 1]
    return if blank(line) then nil else line
end
-- First try the exact name, then a substring of the name.
type Kind = typeof(r.kind)
local function find(kind: Kind, words: string, part: boolean): number?
    local answer, ask = reply()
    if ask then r.action, r.kind, r.words, r.part = "find", kind, words, part end
    return answer
end
local function search(kind: Kind, words: string): number?
    local id = find(kind, words, false)
    if id == -1 then id = find(kind, words, true) end
    return id
end
-- The name of a skill, the plural of a creature.
local function nameOf(kind: Kind, id: number): string?
    local answer, ask = reply()
    if ask then r.action, r.kind, r.id = "name", kind, id end
    return if answer then e.lines[passed - 1] else nil
end

-- VR:M2, words end at blanks, commas and points.
local function word(text: string, n: number): string
    local at = 1
    for _ = 1, n do
        at = string.find(text, "[\1-\32,%.]", at) or #text + 1
        at = string.find(text, "[^\1-\32,%.]", at) or #text + 1
    end
    return string.match(text, "^[^\1-\32,%.]*", at) or ""
end
-- VR:V, the number a text begins with, in 32 bits.
local function number(text: string): number
    local sign, digits = string.match(text, "^%s*([+-]?)(%d*)")
    local n = 0
    for digit in string.gmatch(digits or "", "%d") do n = (n * 10 + (tonumber(digit) or 0)) % 0x100000000 end
    if sign == "-" then n = -n % 0x100000000 end
    return if n >= 0x80000000 then n - 0x100000000 else n
end
-- VR:U, one text within the other, or the other way round.
local function plain(text: string): string return string.match(string.lower(text), "^[\1-\32]*(.-)[\1-\32]*$") or "" end
local function within(text: string, part: string): boolean
    part = plain(part)
    return part ~= "" and string.find(plain(text), part, 1, true) ~= nil
end
local function like(a: string, b: string): boolean return within(a, b) or within(b, a) end
-- "=5" sets a value, "5" adds to it.
local function exact(text: string): (string, boolean)
    if string.sub(text, 1, 1) == "=" then return string.sub(text, 2, 51), true end
    return text, false
end

-- Typed changes consume whole operands. Keep spaces in creature and spell
-- names and distinguish the number zero from text that is not a number.
local function split(line: string): (string, string)
    local first, rest = string.match(line, "^%s*(%S+)%s*(.-)%s*$")
    return string.lower(first or ""), rest or ""
end
local function integer(text: string): number?
    local digits = string.match(text, "^%s*([+-]?%d+)%s*$")
    return if digits then math.clamp(tonumber(digits) or 0, -2147483648, 2147483647) else nil
end

local colors = {177008, 177009, 177010, 177011, 177012, 177013, 177014, 177015}
local function color(owner: number): string return if colors[owner + 1] then say(colors[owner + 1]) else "" end

-- Line 156.
local function giveUnits(id: number)
    if id < 0 or id > 196 then
        message(say(if id < 0 then 177033 else 177034))
        return
    end
    local name = nameOf("creature", id)
    if not name then return end
    local text = input(say(177035, {["Z-5"]=name, Z2=e.name}), say(177036))
    if not text then return end
    local count = integer(text)
    if count and count > 0 then
        change("unit", id, count)
        use()
    end
end

local function units()
    local text = input(say(177029, {Z2=e.name}), say(177030))
    if not text then return end
    local first, name = split(text)
    local n = integer(first)
    if n and name ~= "" then
        if n <= 0 then
            message(say(177200))
            return
        end
        local id = search("creature", name)
        if id == -1 then message(say(177031))
        elseif id then
            change("unit", id, n)
            use()
        end
    elseif n then
        if n >= 0 then giveUnits(n) end
    else
        local id = search("creature", text)
        if id == -1 then message(say(177032)) elseif id then giveUnits(id) end
    end
end

local function training(slot: number)
    local target = if slot < 0 then e.name .. "'s troops" else e.unitName
    local text = input("Change experience for " .. target .. ".\n\n"
        .. "Enter points or ranks. Use a negative number to subtract, or = to set an exact amount.\n"
        .. "Examples include 5000, -1 rank and =3 ranks.\n\n"
        .. "You can change up to 161700 points or 10 ranks. Use =11 ranks for the full reserve.", say(177039))
    if not text then return end
    local line, assign = exact(text)
    local first, unit = split(line)
    local n = integer(first)
    local ranks = plain(unit) == say(177040) or plain(unit) == say(177041)
    if not n or (unit ~= "" and not ranks) or (n == 0 and not assign) then return end
    local limit = if not ranks then 161700 elseif assign then 11 else 10
    if math.abs(n) > limit then
        message(say(if ranks then 177043 else 177042, {Y3=limit}))
        return
    end
    local mode = if ranks then (if assign then 12 else 4) elseif assign then 2 else 3
    change("training", slot, n, false, mode)
    use()
end

local function deletion(text: string): (string, boolean)
    local verb, target = split(text)
    if verb == say(177046) or verb == say(177109) then return target, true end
    return text, false
end

local function lookup(kind: Kind, text: string, last: number, outside: number, missing: number): number?
    local id = integer(text)
    if id then
        if id >= 0 and id <= last then return id end
        message(say(outside))
        return nil
    end
    if blank(text) then
        message(say(missing))
        return nil
    end
    local found = search(kind, text)
    if found == -1 then
        message(say(missing))
        return nil
    end
    return found
end

local function artifact(id: number, remove: boolean)
    change(if remove then "loss" else "artifact", id, 1)
    use()
end

-- Resolving a spell ends the command. Neither a rejected spell nor a
-- canceled question can fall through to a second artifact search.
local function scrolls(remove: boolean)
    local text = input(say(if remove then 177050 else 177049, {Z2=e.name}), say(177051))
    if not text then return end
    local id = integer(text)
    if id and id >= 1001 and id <= 1070 then
        artifact(id, remove)
        return
    end
    local spell = lookup("spell", text, 69, 177052, 177053)
    if spell then artifact(spell + 1001, remove) end
end

local function artifacts()
    local line = input(say(177044, {Z2=e.name}), say(177045))
    if not line then return end
    local text, remove = deletion(line)
    if blank(text) then
        message(say(177048))
        return
    end
    local id = integer(text)
    if id then
        if id < 0 or id > 1070 or (id > 170 and id < 1001) then message(say(177047))
        elseif id == 1 then scrolls(remove)
        else artifact(id, remove) end
        return
    end

    -- A spell name requests its scroll. Prefer complete names from both
    -- lists before trying the first partial match.
    for _, partial in {false, true} do
        local item = find("artifact", text, partial)
        if not item then return end
        if item == 1 then
            scrolls(remove)
            return
        end
        if item >= 0 then
            artifact(item, remove)
            return
        end
        local spell = find("spell", text, partial)
        if not spell then return end
        if spell >= 0 then
            artifact(spell + 1001, remove)
            return
        end
    end
    message(say(177048))
end

-- Native levels run through 75. TrainerX also exposes level 88 at the
-- last ordinary XP threshold. The host owns the experience formula.
local function experience()
    local text = input(say(177054, {Z2=e.name}), say(177055))
    if not text then return end
    local line, assign = exact(text)
    local first, unit = split(line)
    local n = integer(first)
    local levels = plain(unit) == say(177056) or plain(unit) == say(177057)
    if not n or (unit ~= "" and not levels) then
        message(say(177168))
        return
    end
    if n < 1 then
        message(say(if levels then 177059 else 177058))
        return
    end
    if levels then
        local remaining = if assign then extendedLevel else math.max(0, extendedLevel - e.level)
        if n > remaining then
            message(say(177061, {Y3=remaining}))
            return
        end
        local goal = if assign then n else e.level + n
        if goal > 75 and goal < extendedLevel then
            if assign then
                message("Choose a level from 1 through 75, or level 88.")
                return
            end
            goal = extendedLevel
        end
        change("level", 0, goal)
    else
        local limit = 2073739175
        if n > limit then
            message(say(177060, {Y3=limit}))
            return
        end
        change("experience", 0, n, assign)
    end
    use()
end

-- Line 512. The dump of the variables, for whoever looks for faults.
local function report()
    if not question(say(177063, {Z2=e.path})) then return end
    change("report", 0, 0)
    if waiting or reply() then return end
    r.action, r.box.kind, r.box.text, r.box.wide = "box", "message", say(177081, {Z2=e.path}), true
    windows.picture(r.box, 0, 21, 122)
    r.words = say(177080)
end

local bonuses: {typeof(r.changes[0].operation)} = {"luck", "morale", "movement", "mana"}

-- Line 691. 1 luck, 2 morale, 3 movement, 4 spell points.
local function bonusNumber(kind: number)
    local what = say(177097 + kind)
    local text = input(say(177102, {Z9=what, Z8=e.name}), say(177103, {Z9=what}))
    if not text then return end
    local line, assign = exact(text)
    local n = number(line)
    if n == 0 and line ~= "0" then
        message(say(177104))
        return
    end
    change(bonuses[kind], 0, n, assign)
    if n == 0 and not assign then message(say(177105)) else use() end
end

-- Lines 612 to 690, 791 to 920 and 962 to 1072 read "3 luck", "luck" or "3" alike.
-- Any piece of a word fits, the first word wins.
local function amount(text: string): (string, boolean, number, boolean, string)
    local line, assign = exact(text)
    local n, second = number(word(line, 0)), word(line, 1)
    local given = n ~= 0 or line == "0" or word(line, 0) == "0" or second == "0"
    return line, assign, n, given, second
end
local function match(line: string, second: string, name: number): boolean
    return like(say(name), line) or like(say(name), second)
end

-- Line 612.
local function bonus()
    local text = input(say(177085, {Z2=e.name}), say(177086))
    if not text then return end
    local line, assign, n, given, second = amount(text)
    if given and second == "" then
        message(say(177087))
        return
    end
    for kind, names in {{177088}, {177090}, {177092}, {177094, 177095}} do
        if match(line, second, names[1]) or names[2] and match(line, second, names[2]) then
            if not given then
                bonusNumber(kind)
                return
            end
            change(bonuses[kind], 0, n, assign)
            use()
            if n == 0 and not assign then message(say(({177089, 177091, 177093, 177096})[kind])) end
            return
        end
    end
    message(say(177097))
end

local function spells()
    local line = input(say(177106, {Z2=e.name}), say(177107))
    if not line then return end
    local text, remove = deletion(line)
    local id = lookup("spell", text, 69, 177110, 177111)
    if id then
        change("spell", id, if remove then 0 else 1)
        use()
    end
end

-- Line 921. Kind 10 is all of them.
local function resourceNumber(kind: number, owner: number)
    local what = say(if kind == 10 then 177142 else 177134 + kind)
    local how = say(if kind == 5 then 177144 elseif kind == 10 then 177145 else 177143)
    local text = input(say(177146, {Z8=how, Z9=what, ["Z-10"]=color(owner)}), say(177147, {Z9=what}))
    if not text then return end
    local line, assign = exact(text)
    local n = number(line)
    if n == 0 and line ~= "0" then
        message(say(177148))
        return
    end
    change("resource", kind, n, assign, owner)
    if n == 0 and not assign then message(say(177149)) else use() end
end

-- Line 791.
local function resources(owner: number)
    local text = input(say(177112, {["Z-10"]=color(owner)}), say(177113))
    if not text then return end
    local line, assign, n, given, second = amount(text)
    if given and second == "" then
        message(say(177114))
        return
    end
    for i = 0, 8 do
        if match(line, second, 177115 + 2 * i) then
            local kind = if i == 0 then 10 else i - 1
            if not given then
                resourceNumber(kind, owner)
                return
            end
            change("resource", kind, n, assign, owner)
            use()
            if n == 0 and not assign then message(say(177116 + 2 * i)) end
            return
        end
    end
    message(say(177133))
end

-- Both entry points resolve one target. Only "all" writes four values.
local function primary(kind: number, n: number, assign: boolean, noBonus: number)
    if n == 0 and not assign then
        message(say(noBonus))
        return
    end
    for i = 0, 3 do
        if kind == i or kind == 10 then
            local least = if i < 2 then 0 else 1
            local value = if assign then n else e.primary[i] + n
            change("primary", i, math.clamp(value, least, primaryCap), true)
        end
    end
    use()
end

local function primaryNumber(kind: number)
    local what = say(if kind == 10 then 177165 else 177161 + kind)
    local text = input(say(177166, {Z9=what, Z2=e.name}), say(177167, {Z9=what}))
    if not text then return end
    local line, assign = exact(text)
    local n = integer(line)
    if not n then
        message(say(177168))
        return
    end
    primary(kind, n, assign, 177169)
end

local function primaries()
    local text = input(say(177150, {Z2=e.name}), say(177151))
    if not text then return end
    local line, assign = exact(text)
    local first, rest = split(line)
    local n = integer(first)
    if n and rest == "" then
        message(say(177152))
        return
    end
    local target = plain(if n then rest else line)
    local kinds: {[string]:number} = {
        [say(177153)]=10, [say(177154)]=0, [say(177155)]=1, [say(177156)]=1,
        [say(177157)]=2, [say(177158)]=3, ["spell power"]=2,
    }
    local kind = kinds[target]
    if kind == nil then message(say(177160))
    elseif n then primary(kind, n, assign, 177159)
    else primaryNumber(kind) end
end

-- Line 1209.
local function skillLevel(id: number)
    local name = nameOf("skill", id)
    if not name then return end
    local rows = {say(177179, {["Z-1"]=name}), say(177180, {["Z-1"]=name}), say(177181, {["Z-1"]=name}),
        say(177182, {["Z-1"]=name}), say(177183)}
    local choice = radio(say(177178, {["Z-1"]=name, Z2=e.name}), rows, 5)
    if choice and choice >= 1 and choice <= 4 then
        change("skill", id, choice - 1)
        use()
    end
end

local function skills()
    local text = input(say(177170, {Z2=e.name}), say(177171))
    if not text then return end
    local levels: {[string]:number} = {
        [say(177172)]=0, [say(177109)]=0, [say(177173)]=1,
        [say(177174)]=2, [say(177175)]=3, exp=3,
    }
    local verb, target = split(text)
    local level = levels[verb]
    if level ~= nil then
        local nextWord = split(target)
        if levels[nextWord] ~= nil then
            message(say(177177))
            return
        end
    end
    local id = lookup("skill", if level ~= nil then target else text, 27, 177176, 177177)
    if not id then return end
    if level == nil then
        skillLevel(id)
        return
    end
    change("skill", id, level)
    use()
end

local function palette(last: string): {string}
    local rows = {}
    for i = 0, 7 do table.insert(rows, color(i)) end
    table.insert(rows, last)
    return rows
end

-- Line 1225.
local function heroOwner()
    local row = radio(say(177184, {Z2=e.name}), palette(say(177185)), e.owner + 1)
    if not row or row < 1 or row > 9 then return end
    local owner = if row == 9 then -1 else row - 1
    if owner == e.owner then return end
    change("heroOwner", 0, owner)
    use()
end

-- Line 83.
local function heroMenu()
    local owner = e.owner
    local rows = {say(177017, {Z2=e.name}), say(177018, {Z2=e.name}), say(177019, {Z2=e.name}), say(177020, {Z2=e.name}),
        say(177021, {Z2=e.name}), say(177022, {Z2=e.name}), say(177023, {Z2=e.name}), say(177024, {Z2=e.name}),
        say(177025, {Z2=e.name}), say(177026, {["Z-10"]=color(owner)}), say(177027), say(177028)}
    local choice = radio(say(177016, {Z2=e.name}), rows, if e.remembered[0] == 0 then 12 else e.remembered[0])
    if not choice then return end
    change("remember", 0, choice)
    if choice == 1 then units()
    elseif choice == 2 then training(-1)
    elseif choice == 3 then artifacts()
    elseif choice == 4 then experience()
    elseif choice == 5 then bonus()
    elseif choice == 6 then spells()
    elseif choice == 7 then primaries()
    elseif choice == 8 then skills()
    elseif choice == 9 then heroOwner()
    elseif choice == 10 then resources(owner)
    elseif choice == 11 then report() end
end

-- Line 1300, a slot of the army in the hero's window.
local function stack()
    local slot, empty = e.slot, e.unit < 0
    local there = if empty then say(177190) else say(177191, {Y4=e.count, ["Z-9"]=e.unitName})
    local text = input(say(if empty then 177193 else 177192, {X1=slot, ["Z-10"]=there}),
        say(if empty then 177195 else 177194))
    if not text then return end
    local line, assign = exact(text)
    local first, name = split(line)
    local n = integer(first)
    if n and name == "" then
        if empty then message(say(if n ~= 0 then 177196 else 177197))
        elseif n ~= 0 or assign then
            change("stack", slot, n, assign, e.unit)
            use()
        end
        return
    end
    local id = search("creature", if n then name else line)
    if not id then return end
    if id < 0 then
        message(say(177198))
        return
    end
    if empty and (not n or n <= 0) then
        message(say(if not n then 177199 elseif n == 0 then 177200 else 177201))
        return
    end
    -- A name on its own changes only the type of an occupied stack.
    change("stack", slot, n or 0, n ~= nil and assign, id)
    use()
end

-- Line 1284.
local function slotMenu()
    local choice: number? = 1
    if e.unit >= 0 then
        local values = {Z2=e.name, Y1=e.slot, ["Z-8"]=e.unitName}
        local rows = {say(177187, values), say(177188, values), "", "", "", "", "", "", "", "", "", say(177189)}
        choice = radio(say(177186, values), rows, if e.remembered[1] == 0 then 12 else e.remembered[1])
    end
    if not choice then return end
    change("remember", 1, choice)
    if choice == 1 then stack() elseif choice == 2 then training(e.slot) end
end

-- Line 1442.
local function townOwner()
    local row = radio(say(177208, {Z2=e.name}), palette(say(177209)), if e.owner < 0 then 9 else e.owner + 1)
    if not row or row < 1 or row > 9 then return end
    local owner = if row == 9 then -1 else row - 1
    if owner == e.owner then return end
    change("townOwner", 0, owner)
    use()
end

local function buildings()
    local text = input(say(177210, {Z2=e.name}), say(177211))
    if not text then return end
    local verb, target = split(text)
    local remove = verb == say(177212) or verb == say(177213)
    local asked = if remove or verb == say(177214) then target else text
    local value = if remove then 0 else 1
    if plain(asked) == say(177216) then
        change("buildAll", 0, value)
    else
        local id = lookup("building", asked, 43, 177215, 177217)
        if not id then return end
        change("build", id, value)
    end
    use()
end

-- Line 1413.
local function townMenu()
    local rows = {say(177203, {Z2=e.name}), say(177204, {Z2=e.name}), "", "", "", "", "", "", "",
        if e.owner >= 0 then say(177205, {["Z-10"]=color(e.owner)}) else "", say(177206), say(177207)}
    local choice = radio(say(177202, {Z2=e.name}), rows, if e.remembered[2] == 0 then 12 else e.remembered[2])
    if not choice then return end
    change("remember", 2, choice)
    if choice == 1 then buildings()
    elseif choice == 2 then townOwner()
    elseif choice == 10 then resources(e.owner)
    elseif choice == 11 then report() end
end

-- Lines 57 to 64, after three clicks.
local function switch(active: boolean)
    local status = if e.uses == 0 and e.cheatMode == 0 and not active then say(177004)
        else say(177005, {V9004=e.uses, ["Z-2"]=say(if e.uses == 1 then 177003 else 177002)})
    local agreed = question(say(if active then 177007 else 177006, {["Z-1"]=status}))
    if waiting then return end
    change(if agreed then "switch" else "forget", 0, if active then 0 else 1)
end

local function menu(event: api.CheatMenu, result: api.CheatMenuResult, setting: number)
    if engine.on(engine.option.noCheats) then return end
    e, r, passed, made, waiting = event, result, 0, 0, false
    local entry = e.entry
    if entry == "toggle" then switch(if e.cheatMode == 0 then setting ~= 0 else e.cheatMode > 0)
    elseif entry == "reveal" or entry == "hide" then
        if question(say(if entry == "reveal" then 177000 else 177001)) then
            change(entry, 0, 0)
            use()
        end
    elseif entry == "hero" then heroMenu()
    elseif entry == "town" then townMenu()
    elseif entry == "slot" then slotMenu()
    elseif entry == "gear" then artifacts()
    elseif entry == "skills" then skills()
    elseif entry == "luck" then bonusNumber(1)
    elseif entry == "morale" then bonusNumber(2)
    elseif entry == "mana" then bonusNumber(4)
    elseif entry == "experience" then experience()
    elseif entry == "primary" then primaryNumber(e.index)
    elseif entry == "spells" then spells() end
end

-- Lines 26, 1260 and 1385. The map, radar and both sets of hero controls
-- have distinct roles. The two sets of five heroes use the same local slots.
local function click(event: api.ScreenCommand, result: api.ScreenCommandResult, setting: number)
    local role = event.role
    if not event.down or event.device == "keyboard" or (event.scanner and role == "map") then return end
    -- Line 19: WoG's option 903 turns the menu off for the whole game.
    if event.network or engine.on(engine.option.noCheats) then return end
    local active = if event.cheatMode == 0 then setting ~= 0 else event.cheatMode > 0
    local map = event.screen == "adventure"
    if map then result.clicks = 0 end
    if event.device ~= "left" or not event.alt or (event.shift and event.ctrl) then return end
    if map and role == "radar" and not event.shift and not event.ctrl then
        if event.clicks < 2 then
            result.action, result.clicks = "consume", event.clicks + 1
            return
        end
        result.entry = "toggle"
    elseif not active then return
    elseif map and role == "radar" then result.entry = if event.shift then "reveal" else "hide"
    elseif event.shift or event.ctrl then return
    elseif map then
        if role == "map" then result.entry, result.selection = "hero", -1
        elseif role == "heroPortrait" or role == "heroLocator" then result.entry, result.selection = "hero", event.slot
        elseif role == "townLocator" then result.entry, result.selection = "town", event.slot
        else return end
    elseif event.screen == "hero" and event.hero >= 0 then
        if role == "spellbook" then result.entry = "spells"
        elseif role == "artifact" or role == "backpack" then result.entry = "gear"
        elseif role == "army" then result.entry, result.selection = "slot", event.slot
        elseif role == "luck" then result.entry = "luck"
        elseif role == "morale" then result.entry = "morale"
        elseif role == "mana" then result.entry = "mana"
        elseif role == "experience" or role == "experienceIcon" then result.entry = "experience"
        elseif role == "primary" then result.entry, result.selection = "primary", event.slot
        elseif event.skillsArea then result.entry = "skills"
        else
            result.action = "consume"
            return
        end
        if role ~= "army" and role ~= "primary" then result.selection = -1 end
    else return end
    result.action = "edit"
end

return {onScreenCommand=api.at(500, click), onCheatMenu=menu}
