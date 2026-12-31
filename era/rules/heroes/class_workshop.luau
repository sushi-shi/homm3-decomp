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
local Layout = require("./career_layouts")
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

-- An artisan has twelve upgrades: three for each machine and three for all.
local perShop, perMachine = 12, 3
local function shopOf(id: Records.Upgrade): Artisan
    return id // perShop
end
local function machineOf(id: Records.Upgrade): B.Machine
    return id % perShop // perMachine
end
local function upgradeAt(shop: Artisan, machine: B.Machine, place: C.Amount): Records.Upgrade
    return perShop * shop + perMachine * machine + place
end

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
    local rank, machine = Careers.machine[id]:get(hero), machineOf(id)
    if rank >= Records.grade.ultimate then return refuse(shade.complete, sign.complete, text.maximumLevel()) end
    if machine == B.machine.all then
        for _, item in ipairs(machines) do
            if not leader.worn[item] then return refuse(shade.blocked, sign.locked, text.requireAll()) end
        end
    elseif not leader.worn[machines[machine + 1]] then
        return refuse(shade.blocked, sign.locked, text.missingMachine())
    end
    if rank == Records.grade.second then
        local first = upgradeAt(shopOf(id), B.machine.ballista, 0)
        for other = first, first + perShop - 1 do
            if Careers.machine[other]:get(hero) == Records.grade.ultimate then
                return refuse(shade.onlyOneUltimate, sign.locked, text.ultimateLimit())
            end
        end
    end
    local grade = B.design(id).grades[rank + 1]
    if not B.trained(leader, grade) then return refuse(shade.blocked, sign.locked, text.missingSkills()) end
    for i, cost in ipairs(grade.price) do
        if not player or player:resource(i - 1) < cost then
            return refuse(shade.blocked, sign.tooExpensive, text.shortOfResources())
        end
    end
    return {available = true, shade = shade.available, sign = nil, notice = text.purchaseUpgrade()}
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
    ui:sound(if shopOf(id) == artisan.enchanter then "Enchant Item.wav" else "fixit.wav")
end

-- What the next grade asks for: the skills, one a line, and the price.
local function terms(id: Records.Upgrade, rank: Records.Grade): (string, string)
    local grade = B.design(id).grades[math.min(Records.grade.ultimate, rank + 1)]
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
    room = 0, upgrade = 1, secondUpgrade = 2, thirdUpgrade = 3, name = 4, border = 7, level = 10, sign = 13, lastSign = 15,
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
    draw(w, control.workshop, shop)
    for number = control.workshopName, control.workshopTitle do write(w, number, shopName(shop)) end
    -- From `control.ballista` on.
    for i, item in ipairs(machines) do write(w, 22 + i, G.name("artifact", item)) end
    write(w, control.allMachines, text.allMachines())
    write(w, control.otherWorkshop, shopName(1 - shop))
    write(w, control.exit, text.exit())
    if shop == artisan.enchanter then
        part(w, control.room, function(item) item.picture = "dl_wm_1.pcx" end)
        for _, number in ipairs({control.upgrade, control.secondUpgrade, control.thirdUpgrade, control.chosenUpgrade}) do
            draw(w, number, 0, "wm_ench.def")
        end
        draw(w, control.allMachinesPage, 0, "enchant.def")
        draw(w, control.otherWorkshopPage, 0, "upgrsmth.def")
        for number = control.buy, control.buyToo do draw(w, number, 0, "enchmage.def") end
    end
    for number = control.upgrade, control.lastSign do part(w, number, function(item) item.clickable = true end) end
    for number = control.firstPage, control.otherWorkshopPage do
        part(w, number, function(item) item.clickable = true end)
    end
end

local function paint(w: World.Window, hero: World.Hero, shop: Artisan, page: B.Machine, chosen: Records.Upgrade?)
    local text, leader = T.advanced_classes.workshop, Facts.leader(hero)
    for i = 0, 2 do
        local id = upgradeAt(shop, page, i)
        local design, answer = B.design(id), quote(hero, leader, id)
        draw(w, control.upgrade + i, page * 3 + i)
        write(w, control.name + i, design.name)
        draw(w, control.border + i, answer.shade)
        write(w, control.level + i, text.level({level = Careers.machine[id]:get(hero)}))
        reveal(w, control.sign + i, answer.sign ~= nil)
        if answer.sign then draw(w, control.sign + i, answer.sign) end
        write(w, control.owned + i, if leader.worn[machines[i + 1]] then "1" else "0")
        for number = control.upgrade + i, control.sign + i, 3 do explain(w, number, design.effect) end
    end
    for number = control.firstDetail, control.notice do reveal(w, number, chosen ~= nil) end
    if not chosen then return end
    local design, rank = B.design(chosen), Careers.machine[chosen]:get(hero)
    local answer, skills, cost = quote(hero, leader, chosen), terms(chosen, rank)
    write(w, control.notice, answer.notice)
    draw(w, control.chosenBorder, answer.shade)
    draw(w, control.chosenUpgrade, chosen % 12)
    write(w, control.chosenName, design.name)
    write(w, control.chosenLevel, text.level({level = math.min(Records.grade.ultimate, rank + 1)}))
    for _, number in ipairs({control.chosenUpgrade, control.chosenName, control.chosenLevel}) do
        explain(w, number, design.effect)
    end
    local needs = design.grades[math.min(Records.grade.ultimate, rank + 1)].needs
    local lessons = if World.game.rules.classMedia then "acskil44.def" else "secskill.def"
    -- From `control.lesson` on.
    for i = 1, 3 do
        local need = needs[i]
        if need then
            draw(w, 44 + i, need[1] * 3 + 2 + need[2], lessons)
            explain(w, 44 + i, A.curves[need[1]].effect)
        else
            reveal(w, 44 + i, false)
        end
    end
    write(w, control.needs, skills)
    write(w, control.cost, cost)
end

-- True if the player goes on to the other workshop.
local function counter(w: World.Window, hero: World.Hero, shop: Artisan): boolean
    local page: B.Machine, chosen: Records.Upgrade? = B.machine.ballista, nil
    furnish(w, shop)
    while true do
        paint(w, hero, shop, page, chosen)
        local item = w:wait()
        if not item or hit(w, item, control.leave, control.leaveToo) then return false end
        local tab, place = hit(w, item, control.firstPage, control.otherWorkshopPage),
            hit(w, item, control.upgrade, control.lastSign)
        if tab == control.otherWorkshopPage then
            return true
        elseif tab then
            page = tab - control.firstPage
        elseif place then
            chosen = upgradeAt(shop, page, (place - 1) % perMachine)
        elseif hit(w, item, control.buy, control.buyToo) then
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
            local first, rows: {string} = upgradeAt(shop, page - 1, 0), {}
            for id = first, first + 2 do
                table.insert(rows, B.design(id).name .. "  " .. text.level({level = Careers.machine[id]:get(hero)}))
            end
            table.insert(rows, text.back())
            local row = ui:radio(text.select(), rows, #rows)
            if not row or row == #rows then break end
            local id = first + row - 1
            local design, rank = B.design(id), Careers.machine[id]:get(hero)
            local skills, cost = terms(id, rank)
            if ui:ask(design.name .. "  " .. text.level({level = math.min(Records.grade.ultimate, rank + 1)})
                .. "\n" .. design.effect
                .. "\n\n" .. skills .. "\n" .. cost .. "\n\n" .. quote(hero, Facts.leader(hero), id).notice) then
                buy(hero, id)
            end
        end
    end
end

local function visit(hero: World.Hero, first: Artisan)
    local ui, shop = World.ui, first
    while true do
        local w = ui:layout("wm_upg_d.txt", Layout.dialog.workshop, false)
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
    local guild = C.buildings.mageGuild(e.slot)
    if not hero or not town or not (guild or e.slot == C.building.blacksmith) then return end
    -- A town without a hall is a ruin.
    local ruins = G.enabled("demolition")
    if ruins and town.hall == 0 then return end
    visit(hero, if guild then artisan.enchanter else artisan.smith)
    -- The question whether to tear the building down may come next. That for
    -- a guild waits until no dwelling and no Grail stands in the town.
    local asked = ruins
    if guild then
        asked = asked and not town:built(C.building.grail)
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
