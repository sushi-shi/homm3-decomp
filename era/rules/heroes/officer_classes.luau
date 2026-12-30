--!strict
-- The windows in which an officer gets its class.
--
--   +--------------------+     +--------------------------------+
--   |        title       |     |   title, text, former class    |
--   |  [1]   [2]   [3]   |     |  1: [11][21] 2: [12][22]  3:.. |
--   |   o     o     o    |     |       o   o       o   o        |
--   |  [4]   [5]   [6]   |     |  4: ...      5: ...       6:.. |
--   |  [7]   [8]   [9]   |     |  7: ...      8: [18][28][19]   |
--   |        [OK]        |     |                          [29]  |
--   +--------------------+     +--------------------------------+
local G = require("../api/game")
local T = require("../api/text")
local W = require("../api/world")
local A = require("./career_basics")
local Careers = require("./careers")
local Commanders = require("./commanders")
local Layout = require("./career_layouts")
local Officers = require("./career_officers")
local Roles = require("./career_officer_roles")
local Secrets = require("./officer_secrets")
local ui = W.ui

type Place = {path: number, picture: number}
local words = T.advanced_classes.officers

local function locked(path: number, unlock: number): boolean
    return (path == 9 and not bit32.btest(unlock, Secrets.fireMage)) or (path == 29 and not bit32.btest(unlock, Secrets.ancient))
end

-- What the right button tells of a class. "former" is what an Ancient of now
-- would inherit.
local function about(path: number, former: number)
    if locked(path, Secrets.unlocks()) then
        Layout.popup("com_class.txt", 275, 1, {
            if path == 9 then words.earnCredits({credits = Secrets.credits}) else words.solveRiddle(),
            "", "", words.secretClass(),
        })
        return
    end
    local values = Officers.preview(path)
    Layout.popup("com_class.txt", 275, 1, {
        Roles.abilities[path],
        Roles.numbers(values, 0) .. "Resist " .. tostring(values[9]) .. "%",
        Roles.numbers(values, 4) .. "Protection " .. tostring(values[10]) .. "%",
        Roles.names[path],
        if path == 29 then words.inherit({path = Roles.names[former]}) else "",
    })
end

local function layout(first: boolean): {Place}
    local places: {Place} = {}
    for i = 0, 8 do
        if first then
            table.insert(places, {path = i + 1, picture = i + 1})
        else
            -- The two branches of each first class are next to one another.
            table.insert(places, {path = 11 + i, picture = 11 + 2 * i})
            table.insert(places, {path = 21 + i, picture = 12 + 2 * i})
        end
    end
    return places
end

local name, box, title, info, former, base, okay = 20, 40, 60, 62, 63, 120, 30722
local function illustrated(window: W.Window, path: number, places: {Place}, first: boolean,
    offered: (number) -> boolean): number?
    local unlock = Secrets.unlocks()
    local numbers = {okay}
    for i, place in ipairs(places) do
        local hidden = locked(place.path, unlock)
        Layout.picture(window, i, "C_Opt" .. tostring(place.picture) .. ".pcx")
        Layout.hint(window, i, if hidden then words.locked() else Roles.abilities[place.path])
        Layout.text(window, name + i - 1, if hidden then words.secretClass() else Roles.names[place.path])
        if not first then Layout.visible(window, box + i - 1, offered(place.path)) end
        table.insert(numbers, i)
        table.insert(numbers, box + i - 1)
    end
    Layout.text(window, title, if first then words.firstClass() else words.promote())
    Layout.hint(window, okay, words.acceptClass())
    if not first then
        Layout.text(window, info, words.promotionEffect())
        Layout.text(window, former, Roles.names[path])
        table.insert(numbers, former)
        for i = 1, 9 do table.insert(numbers, base + i) end
    end
    Layout.open(window, numbers)
    local chosen: number? = nil
    while true do
        local number, right = Layout.click(window, numbers)
        if not number then return nil end
        local place = if number >= box and number < box + #places then places[number - box + 1] else nil
        if right then
            if places[number] then about(places[number].path, path)
            elseif number > base and number <= base + 9 then about(number - base, path)
            elseif number == former and path ~= 0 then about(path, path) end
            continue
        end
        if number == okay and (not first or chosen) then return chosen end
        if place then
            ui:sound("Button.wav")
            chosen = if offered(place.path) and chosen ~= place.path then place.path else nil
            for i, one in ipairs(places) do Layout.frame(window, box + i - 1, if one.path == chosen then 1 else 0) end
        end
        if first then Secrets.clicked(if place then place.path else 0) end
    end
end

-- Without the pictures of the mod a list serves.
local function listed(places: {Place}, first: boolean, offered: (number) -> boolean): number?
    while true do
        local unlock = Secrets.unlocks()
        local rows: {string}, paths: {number} = {}, {}
        for _, place in ipairs(places) do
            if not first and not offered(place.path) then continue end
            table.insert(paths, place.path)
            table.insert(rows, if locked(place.path, unlock) then words.secretClass() else Roles.names[place.path])
        end
        local row = ui:pick(if first then words.firstClass() else words.promote(), rows)
        if not row then return nil end
        local path = paths[row]
        if first then Secrets.clicked(path) end
        if not offered(path) then
            ui:message(words.locked())
        elseif ui:ask(Roles.names[path] .. "\n\n" .. Roles.abilities[path] .. "\n\n" .. words.classQuestion()) then
            return path
        end
    end
end

-- An Arcanist learns the passive of a second faction.
local function secondPassive(faction: number): number?
    local rows: {string}, factions: {number} = {}, {}
    for i = 0, 8 do
        if i ~= faction then
            table.insert(rows, Roles.passives[i])
            table.insert(factions, i)
        end
    end
    local row = ui:radio(words.secondPassive(), rows, 1)
    return if row then factions[row] else nil
end

-- What becomes of an officer in a new class. Only an Ancient remembers the
-- old one, and a promotion starts a fresh record.
local function become(hero: W.Hero, path: number, passive: number, kills: number)
    local old = Careers.officer:get(hero)
    if path ~= old then
        Careers.former:set(hero, if path == 29 then old else 0)
        Careers.second:set(hero, passive)
        Careers.officer:set(hero, path)
    end
    Careers.credits:set(hero, kills)
end

-- Offer the first class or a promotion. False if the player waits with it.
local function invite(hero: W.Hero, c: Commanders.Commander): boolean
    local path = Careers.officer:get(hero)
    local first = path == 0
    local function offered(to: number): boolean
        local unlock = Secrets.unlocks()
        if first then return to <= 9 and not locked(to, unlock) end
        return Roles.promotionFrom(path, to, unlock)
    end
    local places = layout(first)
    local window = if first then ui:layout("com_opt.txt", 274, false) else ui:layout("com_opt2.txt", 276, false)
    local chosen: number?
    if window then
        chosen = illustrated(window, path, places, first, offered)
        window:close()
    else
        chosen = listed(places, first, offered)
    end
    if not chosen then return false end
    local passive = 0
    if chosen == 25 then
        local second = secondPassive(c.faction)
        if not second then return false end
        passive = bit32.lshift(1, second)
    end
    become(hero, chosen, passive, if first then Careers.credits:get(hero) else 0)
    return true
end

-- The computer's officers learn with the levels of their heroes.
local firstClasses = {1, 2, 3, 6, 7, 8, 9}
local function lesson(hero: W.Hero, level: number)
    local c = Commanders.of(hero)
    if not c or level < 6 or level > 50 then return end
    local old, kills = Careers.officer:get(hero), math.max(0, Careers.credits:get(hero))
    if old >= 1 and old < 10 and level >= 20 and kills >= 30 and A.chance(50) then
        local choices: {boolean} = {}
        for id = 11, 29 do choices[id] = Roles.promotionFrom(old, id, 2) end
        local path = A.weighted(choices, 30)
        become(hero, path, if path == 25 then bit32.lshift(1, (c.faction + 1) % 9) else 0, 0)
        return
    end
    local gain = if old ~= 0 then G.roll(1, 6) else 0
    local cap = Officers.creditCap(hero, c)
    local kept = math.min(kills, cap)
    become(hero, if old == 0 then firstClasses[1 + G.roll(0, 6)] else old, 0, kept + math.min(gain, cap - kept))
end

return table.freeze({invite = invite, become = become, lesson = lesson, about = about})
