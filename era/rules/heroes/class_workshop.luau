--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local A = require("./class_traits")
local B = require("./class_blueprints")
local P = require("./class_panels")

local function workshopLesson(e: E.HeroLevel, r: E.EquipmentLesson)
    local levels = e.plan.levels
    if e.human then
        local text = T.advanced_classes.workshop
        local count = A.count(A.sets.Honor, e.leader.worn)
        if count < 2 then return end
        if A.chance(if count == 4 then 50 else 20) then
            local id = G.roll(0, 23)
            local old = levels[id]
            if old == 0 or (old == 1 and A.chance(50)) then
                local design = B.design(id)
                B.improve(r.upgrade, id, old)
                r.note = text.honorUpgrade({upgrade = design.name, level = old + 1, effect = design.effect})
            end
        end
        if count >= 3 and A.chance(25) then
            r.primary = G.roll(1, 4)
            r.praise = text.honorSkill()
        end
    elseif e.level > 5 and e.level <= 50 then
        for _ = 1, e.level do
            local id = G.roll(0, 23)
            if levels[id] == 0 and B.trained(e.leader, B.design(id).grades[1]) then
                B.improve(r.upgrade, id, 0)
                break
            end
        end
    end
end

local function townServices(e: E.ScreenControls, r: E.ScreenControlsResult)
    if e.screen ~= "townMenu" or e.city.visiting < 0 or e.room < 3 or r.count > 13 then return end
    local text = T.advanced_classes.workshop
    local function button(key: string, file: string, name: string, help: string, width: number, height: number)
        local control = r.items[r.count]
        r.count += 1
        control.name = key
        control.sprite = file
        control.caption = name
        control.hint = help
        control.help = help
        control.width = width
        control.height = height
    end
    button("ac.smith", "upgrsmth.def", text.smith(), text.smithHelp(), 46, 40)
    button("ac.enchanter", "enchant.def", text.enchanter(), text.enchanterHelp(), 46, 40)
    button("ac.time", "avxmktt0.def", text.timeMarket(), text.timeMarketHelp(), 64, 64)
end

type Quote = {shade: number, sign: number, available: boolean, notice: string}

-- A quote is recalculated from the visiting hero and wallet on every click.
local function offer(e: E.TownCommand, id: number): Quote
    local text = T.advanced_classes.workshop
    local rank, machine = e.plan.levels[id], id % 12 // 3
    if rank == 3 then
        return {shade = 1, sign = 0, available = false, notice = text.maximumLevel()}
    end
    local worn = e.leader.worn
    if machine == 3 then
        if not (worn[4] and worn[5] and worn[6]) then
            return {shade = 2, sign = 1, available = false, notice = text.requireAll()}
        end
    elseif not worn[4 + machine] then
        return {shade = 2, sign = 1, available = false, notice = text.missingMachine()}
    end
    if rank == 2 then
        local start = id // 12 * 12
        for i = start, start + 11 do
            if e.plan.levels[i] == 3 then
                return {shade = 3, sign = 1, available = false, notice = text.ultimateLimit()}
            end
        end
    end
    local grade = B.design(id).grades[rank + 1]
    if not B.trained(e.leader, grade) then
        return {shade = 2, sign = 1, available = false, notice = text.missingSkills()}
    end
    for i, cost in ipairs(grade.price) do
        if cost > e.wallet.resources[i - 1] then
            return {shade = 2, sign = 2, available = false, notice = text.shortOfResources()}
        end
    end
    return {shade = 0, sign = -1, available = true, notice = text.purchaseUpgrade()}
end

-- Window values survive purchases and tab changes. Keep the displayed
-- rank so a changed price requires another click after repainting.
local shop, page, chosen, swap, seen = 0, 1, 2, 4, 5

local function open(r: E.TownCommandResult, owner: number)
    local values = r.view.values
    r.action = "panel"
    r.view.next = "workshop"
    values[shop] = owner
    values[page] = 0
    values[chosen] = -1
    values[swap] = 0
    values[seen] = -1
end

local function anyBuilt(e: E.TownCommand, first: number, last: number): boolean
    for id = first, last do
        if e.built[id] then return true end
    end
    return false
end

local function start(e: E.TownCommand, r: E.TownCommandResult)
    if e.origin == "building" then
        if e.building == 14 then
            r.action = "timeMarket"
            return
        end
        if e.demolition and not anyBuilt(e, 10, 13) then return end
        if e.building == 16 then
            open(r, 0)
        elseif e.building >= 0 and e.building <= 4 then
            open(r, 1)
        end
    elseif e.key == "ac.smith" then
        open(r, 0)
    elseif e.key == "ac.enchanter" then
        open(r, 1)
    elseif e.key == "ac.time" then
        r.action = "timeMarket"
    end
end

local function paintShop(v: E.WindowResult, owner: number)
    local text = T.advanced_classes.workshop
    local magic = owner == 1
    P.change(v, 0, "picture", 0, if magic then "dl_wm_1.pcx" else "dl_wm_0.pcx")
    P.frame(v, 50, owner)
    local smith, enchanter = text.smith(), text.enchanter()
    for i = 51, 52 do P.write(v, i, if magic then enchanter else smith) end
    for i, title in ipairs({"Ballista", "Ammo Cart", "First Aid Tent"}) do P.write(v, 22 + i, title) end
    P.write(v, 26, text.allMachines())
    P.write(v, 27, if magic then smith else enchanter)
    P.write(v, 28, "Exit")
    if magic then
        for _, i in ipairs({1, 2, 3, 41}) do P.icon(v, i, "wm_ench.def", 0) end
        P.icon(v, 103, "enchant.def", 0)
        P.icon(v, 104, "upgrsmth.def", 0)
        for i = 30722, 30723 do P.icon(v, i, "enchmage.def", 0) end
    end
end

local resources = {"wood", "mercury", "ore", "sulfur", "crystal", "gems", "gold"}

local function paintChoices(e: E.TownCommand, v: E.WindowResult)
    local owner, tab, id = v.values[shop], v.values[page], v.values[chosen]
    for i = 0, 2 do
        local choice = 12 * owner + tab * 3 + i
        local q = offer(e, choice)
        P.frame(v, 1 + i, tab * 3 + i)
        P.write(v, 4 + i, B.design(choice).name)
        P.frame(v, 7 + i, q.shade)
        P.write(v, 10 + i, "Level " .. tostring(e.plan.levels[choice]))
        P.visible(v, 13 + i, q.sign >= 0)
        if q.sign >= 0 then P.frame(v, 13 + i, q.sign) end
        P.write(v, 60 + i, if e.leader.worn[4 + i] then "1" else "0")
    end
    for item = 37, 49 do P.visible(v, item, id >= 0) end
    if id < 0 then return end
    local rank = e.plan.levels[id]
    v.values[seen] = rank
    local q = offer(e, id)
    local design = B.design(id)
    local grade = design.grades[math.min(3, rank + 1)]
    P.write(v, 49, q.notice)
    P.frame(v, 43, q.shade)
    P.frame(v, 41, id % 12)
    P.write(v, 42, design.name)
    P.write(v, 48, "Level " .. tostring(math.min(3, rank + 1)))
    local skills = ""
    for i, need in ipairs(grade.needs) do
        P.icon(v, 44 + i, e.skillSheet, need[1] * 3 + 2 + need[2])
        skills ..= A.rankName[need[2]] .. " " .. A.lessonName(need[1]) .. "\n"
    end
    for i = #grade.needs, 2 do P.visible(v, 45 + i, false) end
    local cost = {}
    for i, price in ipairs(grade.price) do
        if price ~= 0 then table.insert(cost, tostring(price) .. " " .. resources[i]) end
    end
    P.write(v, 40, skills)
    P.write(v, 44, table.concat(cost, ", "))
end

local function purchase(e: E.TownCommand, r: E.TownCommandResult, id: number, rank: number)
    local q = offer(e, id)
    if not q.available then
        P.box(r.view, q.notice, "message")
        return
    end
    B.improve(r.upgrade, id, rank)
    for i, cost in ipairs(B.design(id).grades[rank + 1].price) do
        r.payment.change[i - 1] = -cost
    end
end

local function workshop(e: E.TownCommand, r: E.TownCommandResult)
    -- Test copies. Narrowing the event itself would change its type for the helpers.
    local origin, visiting = e.origin, e.city.visiting
    if (origin ~= "menu" and origin ~= "building") or visiting < 0 or visiting ~= e.leader.hero then return end
    if e.step == "start" then
        start(e, r)
        return
    end
    local v = r.view
    local owner, tab, id = v.values[shop], v.values[page], v.values[chosen]
    if owner < 0 or owner > 1 or tab < 0 or tab > 3 or id < -1 or id >= 24 then return end
    if e.step == "closed" then
        if v.values[swap] ~= 0 then
            open(r, 1 - owner)
        elseif e.origin == "building" and e.demolition then
            r.resumeDemolition = e.building == 16 or (e.building >= 0 and e.building <= 4
                and not e.built[26] and not anyBuilt(e, 30, 36))
        end
        return
    end
    local item, action = e.input.item, e.input.action
    if e.step == "purchased" then
        v.sound = if owner == 1 then "Enchant Item.wav" else "fixit.wav"
    elseif action == "open" then
        paintShop(v, owner)
    elseif action == "press" or action == "right" then
        if item >= 1 and item <= 15 then
            local selection = owner * 12 + 3 * tab + (item - 1) % 3
            if action == "right" then
                P.box(v, B.design(selection).effect, "popup")
                return
            end
            v.values[chosen] = selection
        else
            if id >= 0 and A.oneOf(item, {41, 42, 48}) then
                P.box(v, B.design(id).effect, "popup")
            elseif id >= 0 and item >= 45 and item <= 47 then
                local grade = B.design(id).grades[math.min(3, e.plan.levels[id] + 1)]
                local need = grade.needs[item - 44]
                if need then P.box(v, A.curves[need[1]].effect, "popup") end
            end
            return
        end
    elseif action == "release" then
        if item >= 100 and item <= 103 then
            v.values[page] = item - 100
        elseif item == 30722 or item == 30723 then
            if id < 0 then
                P.box(v, T.advanced_classes.workshop.chooseUpgrade(), "message")
                return
            end
            if v.values[seen] == e.plan.levels[id] then
                purchase(e, r, id, e.plan.levels[id])
                return
            end
        elseif A.oneOf(item, {104, 30720, 30721}) then
            v.values[swap] = if item == 104 then 1 else 0
            v.close = "accept"
            return
        else
            return
        end
    else
        return
    end
    paintChoices(e, v)
end

return table.freeze({townServices = townServices, workshop = workshop, workshopLesson = workshopLesson})
