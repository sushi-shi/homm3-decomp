--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local World = require("../api/world")
local A = require("./class_traits")
local B = require("./class_blueprints")
local Careers = require("./careers")
local Facts = require("./class_facts")
local Records = require("./class_records")

-- The smith and the enchanter improve the war machines of a visiting hero.
-- Each has twelve upgrades, three for one machine and three that need all of
-- them.
export type Artisan = number
local artisan = table.freeze({smith = 0, enchanter = 1})

-- The frame around an upgrade tells whether the hero can have it, and a sign
-- on it why not.
export type Shade = number
local shade = table.freeze({available = 0, complete = 1, blocked = 2, onlyOneUltimate = 3})
export type Sign = number
local sign = table.freeze({complete = 0, locked = 1, tooExpensive = 2})

local machines = {C.item.ballista, C.item.ammoCart, C.item.firstAidTent}
local resources = {"wood", "mercury", "ore", "sulfur", "crystal", "gems", "gold"}

local function shopName(shop: Artisan): string
    local text = T.advanced_classes.workshop
    return if shop == artisan.enchanter then text.enchanter() else text.smith()
end

-- What the workshop says about an upgrade. "shade" is the color of its frame
-- and "sign" the mark on it, nothing if the hero can have it.
type Quote = {available: boolean, shade: Shade, sign: Sign?, notice: string}

local function quote(hero: World.Hero, leader: Records.Adventurer, id: Records.Upgrade): Quote
    local text, player = T.advanced_classes.workshop, hero.owner
    local function refuse(shade: Shade, sign: Sign, notice: string): Quote
        return {available = false, shade = shade, sign = sign, notice = notice}
    end
    local rank, machine = Careers.machine[id]:get(hero), id % 12 // 3
    if rank >= 3 then return refuse(1, 0, text.maximumLevel()) end
    if machine == 3 then
        for _, item in ipairs(machines) do
            if not leader.worn[item] then return refuse(2, 1, text.requireAll()) end
        end
    elseif not leader.worn[machines[machine + 1]] then
        return refuse(2, 1, text.missingMachine())
    end
    if rank == 2 then
        local first = id // 12 * 12
        for other = first, first + 11 do
            if Careers.machine[other]:get(hero) == 3 then return refuse(3, 1, text.ultimateLimit()) end
        end
    end
    local grade = B.design(id).grades[rank + 1]
    if not B.trained(leader, grade) then return refuse(2, 1, text.missingSkills()) end
    for i, cost in ipairs(grade.price) do
        if not player or player:resource(i - 1) < cost then return refuse(2, 2, text.shortOfResources()) end
    end
    return {available = true, shade = 0, sign = nil, notice = text.purchaseUpgrade()}
end

local function buy(hero: World.Hero, id: Records.Upgrade)
    local player, field, ui = hero.owner, Careers.machine[id], World.ui
    local answer = quote(hero, Facts.leader(hero), id)
    if not player or not answer.available then
        ui:message(answer.notice)
        return
    end
    local rank = field:get(hero)
    for i, cost in ipairs(B.design(id).grades[rank + 1].price) do
        if cost > 0 then player:take(i - 1, cost) end
    end
    field:set(hero, rank + 1)
    ui:sound(if id // 12 == artisan.enchanter then "Enchant Item.wav" else "fixit.wav")
end

-- What the next grade asks for: the skills, one a line, and the price.
local function terms(id: Records.Upgrade, rank: Records.Grade): (string, string)
    local grade = B.design(id).grades[math.min(3, rank + 1)]
    local skills, cost: {string} = "", {}
    for _, need in ipairs(grade.needs) do
        skills ..= A.rankName[need[2]] .. " " .. A.lessonName(need[1]) .. "\n"
    end
    for i, price in ipairs(grade.price) do
        if price ~= 0 then table.insert(cost, tostring(price) .. " " .. resources[i]) end
    end
    return skills, table.concat(cost, ", ")
end

-- The window of the mod, by the numbers of its items:
--
--     0           the room behind everything
--     1 to 15     three upgrades: picture, name, frame, level and sign
--     23 to 28    the words for 100 to 104 and for the way out
--     37 to 49    the chosen upgrade, hidden without one
--     50 to 52    the workshop
--     60 to 62    whether the hero has the machine
--     100 to 104  the pages of the machines and the other workshop
--     30720 to 30723  leave twice, buy twice
export type Control = number
local control = table.freeze({
    room = 0, upgrade = 1, name = 4, border = 7, level = 10, sign = 13, lastSign = 15,
    ballista = 23, ammoCart = 24, firstAidTent = 25, allMachines = 26, otherWorkshop = 27, exit = 28,
    firstDetail = 37, needs = 40, chosenUpgrade = 41, chosenName = 42, chosenBorder = 43, cost = 44, lesson = 45,
    chosenLevel = 48, notice = 49,
    workshop = 50, workshopName = 51, workshopTitle = 52, owned = 60,
    firstPage = 100, allMachinesPage = 103, otherWorkshopPage = 104,
    leave = 30720, leaveToo = 30721, buy = 30722, buyToo = 30723,
})

local function part(w: World.Window, number: C.Control, change: (World.Item) -> ())
    local item = w:part(number)
    if item then change(item) end
end

local function write(w: World.Window, number: C.Control, text: string)
    part(w, number, function(item) item.text = text end)
end

local function reveal(w: World.Window, number: C.Control, on: boolean)
    part(w, number, function(item) item.visible = on end)
end

local function draw(w: World.Window, number: C.Control, frame: C.Frame, file: string?)
    part(w, number, function(item)
        if file then item.picture = file end
        item.frame = frame
    end)
end

local function explain(w: World.Window, number: C.Control, text: string)
    part(w, number, function(item) item.help = text end)
end

local function hit(w: World.Window, item: World.Item, first: C.Control, last: C.Control): C.Control?
    for number = first, last do
        if item == w:part(number) then return number end
    end
    return nil
end

local function furnish(w: World.Window, shop: Artisan)
    local text = T.advanced_classes.workshop
    draw(w, 50, shop)
    for number = 51, 52 do write(w, number, shopName(shop)) end
    for i, item in ipairs(machines) do write(w, 22 + i, G.name("artifact", item)) end
    write(w, 26, text.allMachines())
    write(w, 27, shopName(1 - shop))
    write(w, 28, text.exit())
    if shop == artisan.enchanter then
        part(w, 0, function(item) item.picture = "dl_wm_1.pcx" end)
        for _, number in ipairs({1, 2, 3, 41}) do draw(w, number, 0, "wm_ench.def") end
        draw(w, 103, 0, "enchant.def")
        draw(w, 104, 0, "upgrsmth.def")
        for number = 30722, 30723 do draw(w, number, 0, "enchmage.def") end
    end
    for number = 1, 15 do part(w, number, function(item) item.clickable = true end) end
    for number = 100, 104 do part(w, number, function(item) item.clickable = true end) end
end

local function paint(w: World.Window, hero: World.Hero, shop: Artisan, page: B.Machine, chosen: Records.Upgrade?)
    local text, leader = T.advanced_classes.workshop, Facts.leader(hero)
    for i = 0, 2 do
        local id = shop * 12 + page * 3 + i
        local design, answer = B.design(id), quote(hero, leader, id)
        draw(w, 1 + i, page * 3 + i)
        write(w, 4 + i, design.name)
        draw(w, 7 + i, answer.shade)
        write(w, 10 + i, text.level({level = Careers.machine[id]:get(hero)}))
        reveal(w, 13 + i, answer.sign ~= nil)
        if answer.sign then draw(w, 13 + i, answer.sign) end
        write(w, 60 + i, if leader.worn[machines[i + 1]] then "1" else "0")
        for number = 1 + i, 13 + i, 3 do explain(w, number, design.effect) end
    end
    for number = 37, 49 do reveal(w, number, chosen ~= nil) end
    if not chosen then return end
    local design, rank = B.design(chosen), Careers.machine[chosen]:get(hero)
    local answer, skills, cost = quote(hero, leader, chosen), terms(chosen, rank)
    write(w, 49, answer.notice)
    draw(w, 43, answer.shade)
    draw(w, 41, chosen % 12)
    write(w, 42, design.name)
    write(w, 48, text.level({level = math.min(3, rank + 1)}))
    for _, number in ipairs({41, 42, 48}) do explain(w, number, design.effect) end
    local needs = design.grades[math.min(3, rank + 1)].needs
    local lessons = if World.game.rules.classMedia then "acskil44.def" else "secskill.def"
    for i = 1, 3 do
        local need = needs[i]
        if need then
            draw(w, 44 + i, need[1] * 3 + 2 + need[2], lessons)
            explain(w, 44 + i, A.curves[need[1]].effect)
        else
            reveal(w, 44 + i, false)
        end
    end
    write(w, 40, skills)
    write(w, 44, cost)
end

-- True if the player goes on to the other workshop.
local function counter(w: World.Window, hero: World.Hero, shop: Artisan): boolean
    local page: B.Machine, chosen: Records.Upgrade? = 0, nil
    furnish(w, shop)
    while true do
        paint(w, hero, shop, page, chosen)
        local item = w:wait()
        if not item or hit(w, item, 30720, 30721) then return false end
        local tab, place = hit(w, item, 100, 104), hit(w, item, 1, 15)
        if tab == 104 then
            return true
        elseif tab then
            page = tab - 100
        elseif place then
            chosen = shop * 12 + page * 3 + (place - 1) % 3
        elseif hit(w, item, 30722, 30723) then
            if chosen then buy(hero, chosen) else World.ui:message(T.advanced_classes.workshop.chooseUpgrade()) end
        end
    end
end

-- The same with the dialogs of the game, without the files of the mod.
local function plain(hero: World.Hero, shop: Artisan): boolean
    local text, ui = T.advanced_classes.workshop, World.ui
    local pages: {string} = {}
    for _, item in ipairs(machines) do table.insert(pages, G.name("artifact", item)) end
    table.insert(pages, text.allMachines())
    table.insert(pages, shopName(1 - shop))
    table.insert(pages, text.exit())
    while true do
        local page = ui:radio(shopName(shop), pages, #pages)
        if not page or page == #pages then return false end
        if page == #pages - 1 then return true end
        while true do
            local first, rows: {string} = shop * 12 + (page - 1) * 3, {}
            for id = first, first + 2 do
                table.insert(rows, B.design(id).name .. "  " .. text.level({level = Careers.machine[id]:get(hero)}))
            end
            table.insert(rows, text.back())
            local row = ui:radio(text.select(), rows, #rows)
            if not row or row == #rows then break end
            local id = first + row - 1
            local design, rank = B.design(id), Careers.machine[id]:get(hero)
            local skills, cost = terms(id, rank)
            if ui:ask(design.name .. "  " .. text.level({level = math.min(3, rank + 1)}) .. "\n" .. design.effect
                .. "\n\n" .. skills .. "\n" .. cost .. "\n\n" .. quote(hero, Facts.leader(hero), id).notice) then
                buy(hero, id)
            end
        end
    end
end

local function visit(hero: World.Hero, first: Artisan)
    local ui, shop = World.ui, first
    while true do
        local w = ui:layout("wm_upg_d.txt", 50, false)
        local onwards = if w then counter(w, hero, shop) else plain(hero, shop)
        if w then w:close() end
        if not onwards then break end
        shop = 1 - shop
    end
    ui:refresh()
end

local function customer(e: E.Clicked): World.Hero?
    local town, player = e.town, e.player
    if not town or not player or not player.present or town.owner ~= player then return nil end
    local hero = town.visitor
    return if hero and hero.owner == player then hero else nil
end

-- The rows of the town menu.
local function service(e: E.Clicked, r: E.ClickedResult)
    local hero = customer(e)
    if not hero then return end
    r.handled = true
    visit(hero, if e.button == "ac.enchanter" then artisan.enchanter else artisan.smith)
end

-- The right button on the smithy or the mage guild.
local function workshop(e: E.Clicked, r: E.ClickedResult)
    local hero, town = customer(e), e.town
    local guild = e.slot >= C.building.mageGuild1 and e.slot <= C.building.mageGuild5
    if not hero or not town or not (guild or e.slot == C.building.blacksmith) then return end
    -- A town without a hall is a ruin.
    local ruins = G.enabled("demolition")
    if ruins and town.hall == 0 then return end
    visit(hero, if guild then artisan.enchanter else artisan.smith)
    -- The question whether to tear the building down may come next. That for
    -- a guild waits until no dwelling and no Grail stands in the town.
    local asked = ruins
    if guild then
        asked = asked and not town:built(C.building.holyGrail)
        for id = C.building.dwelling0, C.building.dwelling6 do asked = asked and not town:built(id) end
    end
    r.handled = not asked
end

local function townServices(e: E.ScreenOpened, _: E.ScreenOpenedResult)
    if not e.town or not e.town.visitor then return end
    local text = T.advanced_classes.workshop
    local function row(name: string, sprite: string, caption: string, help: string)
        local button = World.ui:button(name, sprite, 0, 0)
        if not button then return end
        button.caption = caption
        button.hint = help
        button.help = help
    end
    row("ac.smith", "upgrsmth.def", text.smith(), text.smithHelp())
    row("ac.enchanter", "enchant.def", text.enchanter(), text.enchanterHelp())
    row("ac.time", "avxmktt0.def", text.timeMarket(), text.timeMarketHelp())
end

return table.freeze({
    townServices = townServices, service = service, workshop = workshop,
})
