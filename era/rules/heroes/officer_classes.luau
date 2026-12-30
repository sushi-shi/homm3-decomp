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
local C = require("../api/catalog")
local G = require("../api/game")
local T = require("../api/text")
local W = require("../api/world")
local A = require("./career_basics")
local Careers = require("./careers")
local Commanders = require("./commanders")
local Layout = require("./career_layouts")
local Officers = require("./career_officers")
local Records = require("./class_records")
local Roles = require("./career_officer_roles")
local Secrets = require("./officer_secrets")
local ui, role, box = W.ui, Records.role, Layout.box
local trait, passives = Records.trait, Records.passive

-- The items of both windows: the classes, their names and marks, what stands
-- above them and the pictures of the first classes, where 121 is the Fighter.
export type Control = number
local control = table.freeze({picture = 1, name = 20, mark = 40, title = 60, info = 62, former = 63, firstClasses = 120})
-- The first text in the window about one class.
local firstText = 1

type Place = {path: Records.Role, picture: number}
local words = T.advanced_classes.officers

local function locked(path: Records.Role, unlock: number): boolean
    return (path == role.fireMage and not bit32.btest(unlock, Roles.secret.fireMage))
        or (path == role.ancient and not bit32.btest(unlock, Roles.secret.ancient))
end

-- What the right button tells of a class. "former" is what an Ancient of now
-- would inherit.
local function about(path: Records.Role, former: Records.Role)
    if locked(path, Secrets.unlocks()) then
        Layout.popup("com_class.txt", Layout.dialog.officerClass, firstText, {
            if path == role.fireMage then words.earnCredits({credits = Secrets.credits}) else words.solveRiddle(),
            "", "", words.secretClass(), "",
        })
        return
    end
    local values = Officers.preview(path)
    Layout.popup("com_class.txt", Layout.dialog.officerClass, firstText, {
        Roles.details[path],
        Roles.numbers(values, trait.attack) .. "Resist " .. tostring(values[trait.resistance]) .. "%",
        Roles.numbers(values, trait.speed) .. "Protection " .. tostring(values[trait.protection]) .. "%",
        Roles.names[path],
        if path == role.ancient then words.inherit({path = Roles.names[former]}) else "",
    })
end

-- The pictures of the two classes that a Fighter can become.
local firstBranch, secondBranch = 11, 12
local function layout(first: boolean): {Place}
    local places: {Place} = {}
    for i = 0, 8 do
        if first then
            table.insert(places, {path = i + role.fighter, picture = i + 1})
        else
            -- The two branches of each first class are next to one another.
            table.insert(places, {path = role.dragonslayer + i, picture = firstBranch + 2 * i})
            table.insert(places, {path = role.paladin + i, picture = secondBranch + 2 * i})
        end
    end
    return places
end

local okay = Layout.button.okay
local function illustrated(window: W.Window, path: Records.Role, places: {Place}, first: boolean,
    offered: (Records.Role) -> boolean): Records.Role?
    local unlock = Secrets.unlocks()
    local numbers = {okay}
    for i, place in ipairs(places) do
        local hidden = locked(place.path, unlock)
        Layout.picture(window, i, "C_Opt" .. tostring(place.picture) .. ".pcx")
        Layout.hint(window, i, if hidden then words.locked() else Roles.abilities[place.path])
        Layout.text(window, control.name + i - 1, if hidden then words.secretClass() else Roles.names[place.path])
        if not first then Layout.visible(window, control.mark + i - 1, offered(place.path)) end
        table.insert(numbers, i)
        table.insert(numbers, control.mark + i - 1)
    end
    Layout.text(window, control.title, if first then words.firstClass() else words.promote())
    Layout.hint(window, okay, words.acceptClass())
    if not first then
        Layout.text(window, control.info, words.promotionEffect())
        Layout.text(window, control.former, Roles.names[path])
        table.insert(numbers, control.former)
        for i = 1, 9 do table.insert(numbers, control.firstClasses + i) end
    end
    Layout.open(window, numbers)
    local chosen: Records.Role? = nil
    while true do
        local number, right = Layout.click(window, numbers)
        if not number then return nil end
        local place = if number >= control.mark and number < control.mark + #places
            then places[number - control.mark + 1] else nil
        if right then
            if places[number] then about(places[number].path, path)
            elseif number > control.firstClasses and number <= control.firstClasses + 9 then
                about(number - control.firstClasses, path)
            elseif number == control.former and path ~= role.none then about(path, path) end
            continue
        end
        if number == okay and (not first or chosen) then return chosen end
        if place then
            ui:sound("Button.wav")
            chosen = if offered(place.path) and chosen ~= place.path then place.path else nil
            for i, one in ipairs(places) do
                Layout.frame(window, control.mark + i - 1, if one.path == chosen then box.marked else box.empty)
            end
        end
        if first then Secrets.clicked(if place then place.path else role.none) end
    end
end

-- Without the pictures of the mod a list serves.
local function listed(places: {Place}, first: boolean, offered: (Records.Role) -> boolean): Records.Role?
    while true do
        local unlock = Secrets.unlocks()
        local rows: {string}, paths: {Records.Role} = {}, {}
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
        elseif ui:ask(Roles.names[path] .. "\n\n" .. Roles.details[path] .. "\n\n" .. words.classQuestion()) then
            return path
        end
    end
end

-- An Arcanist learns the passive of a second faction.
local function secondPassive(faction: C.Faction): C.Faction?
    local rows: {string}, factions: {C.Faction} = {}, {}
    for i = passives.experience, passives.weakenEnemies do
        if i ~= faction then
            table.insert(rows, Roles.passives[i])
            table.insert(factions, i)
        end
    end
    -- bare number: waits for C.answer.first
    local row = ui:radio(words.secondPassive(), rows, 1)
    return if row then factions[row] else nil
end

local noPassive = 0 -- no second one, else a bit for its faction

-- What becomes of an officer in a new class. Only an Ancient remembers the
-- old one, and a promotion starts a fresh record.
local function become(hero: W.Hero, path: Records.Role, passive: number, kills: number)
    local old = Careers.officer:get(hero)
    if path ~= old then
        Careers.former:set(hero, if path == role.ancient then old else role.none)
        Careers.second:set(hero, passive)
        Careers.officer:set(hero, path)
    end
    Careers.credits:set(hero, kills)
end

-- Offer the first class or a promotion. False if the player waits with it.
local function invite(hero: W.Hero, c: Commanders.Commander): boolean
    local path = Careers.officer:get(hero)
    local first = path == role.none
    local function offered(to: Records.Role): boolean
        local unlock = Secrets.unlocks()
        if first then return to <= role.fireMage and not locked(to, unlock) end
        return Roles.promotionFrom(path, to, unlock)
    end
    local places = layout(first)
    local window = if first then ui:layout("com_opt.txt", Layout.dialog.firstClass, false)
        else ui:layout("com_opt2.txt", Layout.dialog.officerPromotion, false)
    local chosen: Records.Role?
    if window then
        chosen = illustrated(window, path, places, first, offered)
        window:close()
    else
        chosen = listed(places, first, offered)
    end
    if not chosen then return false end
    local passive = noPassive
    if chosen == role.arcanist then
        local second = secondPassive(c.faction)
        if not second then return false end
        passive = bit32.lshift(1, second)
    end
    become(hero, chosen, passive, if first then Careers.credits:get(hero) else 0)
    return true
end

-- The computer's officers learn with the levels of their heroes.
local firstClasses: {Records.Role} = {
    role.fighter, role.ranger, role.defender, role.leader, role.scout, role.undead, role.fireMage
}
local function lesson(hero: W.Hero, level: number)
    local c = Commanders.of(hero)
    if not c or level < 6 or level > 50 then return end
    local old, kills = Careers.officer:get(hero), math.max(0, Careers.credits:get(hero))
    if old >= role.fighter and old < role.notUsed1 and level >= 20 and kills >= 30 and A.chance(50) then
        local choices: {[Records.Role]: boolean} = {}
        for id = role.dragonslayer, role.ancient do choices[id] = Roles.promotionFrom(old, id, Roles.secret.ancient) end
        local path = A.weighted(choices, 30)
        become(hero, path,
            if path == role.arcanist then bit32.lshift(1, (c.faction + 1) % C.faction.count) else noPassive, C.saved.none)
        return
    end
    local gain = if old ~= role.none then G.roll(1, 6) else 0
    local cap = Officers.creditCap(hero, c)
    local kept = math.min(kills, cap)
    become(hero, if old == role.none then firstClasses[1 + G.roll(0, 6)] else old, noPassive,
        kept + math.min(gain, cap - kept))
end

return table.freeze({invite = invite, lesson = lesson})
