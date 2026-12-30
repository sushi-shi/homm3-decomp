--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local State = require("../api/state")
local T = require("../api/text")
local W = require("../api/world")
local controls = require("./enhancement_controls")
local Preferences = require("./preferences")

local ui, game, words = W.ui, W.game, T.spell_research
local resource, building = C.resource, C.building
local tower, conflux = 2, 8
local libraryId = building.extra1

-- A town knows its research from the first day on. The game is saved with
-- the scroll under research, the scrolls that stay for good and the day of
-- the last payment. A scroll is a bit from the first of floor 1, six a floor.
local ready = State.town("spell_research.ready")
local shown = State.town("spell_research.library")
local pending = State.town("spell_research.pending")
local locked = State.town("spell_research.locks")
local paid = State.town("spell_research.day")
-- The faction the reserves were made for, from 1.
local home = State.town("spell_research.faction")

-- The spells still to come on a floor, in their secret order. Four of them
-- share a number, counted from 1.
local held: {State.Saved<W.Town>}, packs: {{State.Saved<W.Town>}} = {}, {}
for level = 1, 5 do
    held[level] = State.town("spell_research.count" .. level)
    packs[level] = {}
    for i = 1, 18 do packs[level][i] = State.town("spell_research.deck" .. level .. "." .. i) end
end

local function loadDeck(town: W.Town, level: number): {number}
    local deck: {number} = {}
    for i = 0, held[level]:get(town) - 1 do
        local pack = packs[level][i // 4 + 1]:get(town)
        table.insert(deck, bit32.extract(pack, i % 4 * 7, 7))
    end
    return deck
end

local function saveDeck(town: W.Town, level: number, deck: {number})
    local before = held[level]:get(town)
    held[level]:set(town, #deck)
    for i = 0, (math.max(before, #deck) + 3) // 4 - 1 do
        local pack = 0
        for j = 0, 3 do pack = bit32.replace(pack, deck[i * 4 + j + 1] or 0, j * 7, 7) end
        packs[level][i + 1]:set(town, pack)
    end
end

local function slotOf(level: number, place: number): number
    return (level - 1) * 6 + place - 1
end

local function isLocked(town: W.Town, slot: number): boolean
    return bit32.btest(locked:get(town), bit32.lshift(1, slot))
end

local function openSlot(town: W.Town): number
    local slot = pending:get(town) - 1
    return if slot >= 0 and not isLocked(town, slot) then slot else -1
end

local function release(town: W.Town)
    local slot = pending:get(town) - 1
    if slot >= 0 then town:withhold(slot // 6 + 1, slot % 6 + 1, false) end
    pending:set(town, 0)
end

local function seal(town: W.Town, slot: number)
    if pending:get(town) - 1 == slot then release(town) end
    locked:set(town, bit32.bor(locked:get(town), bit32.lshift(1, slot)))
end

-- A floor without other spells keeps the ones it has.
local function sealFloor(town: W.Town, level: number)
    for place = 1, town:scrolls(level) do
        local slot = slotOf(level, place)
        if pending:get(town) - 1 ~= slot then seal(town, slot) end
    end
end

local function hasLibrary(town: W.Town): boolean
    return town.faction == tower and town:has(libraryId)
end

-- The spells a floor can still get, in a random order. A Tower without its
-- Library offers the scroll of the Library first.
local function shuffle(town: W.Town, level: number): {number}
    local normal = 6 - level
    local library = hasLibrary(town)
    local used: {[number]: boolean} = {}
    for place = 1, normal + 1 do
        local spell = town:scroll(level, place)
        if spell < 0 then continue end
        local required = town:demands(spell)
        if required then seal(town, slotOf(level, place)) end
        if place <= normal or library or required then used[spell] = true end
    end
    local deck: {number} = {}
    if level > controls.guildLimit(town.faction) then return deck end
    if town.faction == tower and not library then
        local spell = town:scroll(level, normal + 1)
        local row = game:spell(spell)
        if row and not used[spell] and town:suits(spell) then
            table.insert(deck, spell)
            used[spell] = true
        end
    end
    local fixed = #deck
    local id = 0
    local spell = game:spell(id)
    while spell do
        if spell.level == level and not used[id] and town:suits(id) then table.insert(deck, id) end
        id += 1
        spell = game:spell(id)
    end
    for i = #deck - 1, fixed + 1, -1 do
        local j = G.roll(fixed, i)
        deck[i + 1], deck[j + 1] = deck[j + 1], deck[i + 1]
    end
    return deck
end

local function prepare(town: W.Town)
    release(town)
    locked:set(town, 0)
    paid:set(town, 0)
    local decks: {{number}} = {}
    for level = 1, 5 do decks[level] = shuffle(town, level) end
    for level, deck in ipairs(decks) do
        saveDeck(town, level, deck)
        if #deck == 0 then sealFloor(town, level) end
    end
    ready:mark(town, true)
    home:set(town, town.faction + 1)
    shown:mark(town, hasLibrary(town))
end

local function begin(_: E.MapPrepared, _r: E.MapPreparedResult)
    if not Preferences.on("research") then return end
    for _, town in ipairs(game.towns) do prepare(town) end
end

-- A new Library shows the first spell of each reserve.
local function openLibrary(town: W.Town)
    if shown:on(town) or not hasLibrary(town) then return end
    shown:mark(town, true)
    for level = 1, 5 do
        local deck = loadDeck(town, level)
        local at = table.find(deck, town:scroll(level, 7 - level))
        if at then
            table.remove(deck, at)
            saveDeck(town, level, deck)
            if #deck == 0 then sealFloor(town, level) end
        end
    end
end

-- A town of a generated map that fell and was built up again has new spells,
-- see classic_adjustments.rebuilt.
local function built(e: E.Constructed, _: E.ConstructedResult)
    if not ready:on(e.town) then return end
    local owner = e.town.owner
    if e.building == building.villageHall and game.generated and owner and owner.present then
        prepare(e.town)
    elseif e.building == libraryId then
        openLibrary(e.town)
    end
end

type Shelf = {
    level: number, place: number, slot: number, spell: W.Spell, deck: {number}, permanent: boolean, open: boolean,
    cost: {number}, offers: number, hint: string, notice: string,
}

local ingredients = {resource.mercury, resource.sulfur, resource.crystal, resource.gems, resource.gold}

-- What a scroll offers its player now. The price is for the next draw.
local function shelf(town: W.Town, player: W.Player, level: number, place: number): Shelf?
    local spell = game:spell(town:scroll(level, place))
    if not spell or place > town:scrolls(level) then return nil end
    local slot, active, deck = slotOf(level, place), openSlot(town), loadDeck(town, level)
    local open = active == slot
    local own = town.owner == player and player.present
    local full = 6 - level + (if hasLibrary(town) then 1 else 0)
    -- A paid scroll can still be finished when a Library took the last spell.
    local permanent = isLocked(town, slot) or (not open and (#deck == 0 or town:scrolls(level) < full))
    local cost: {number} = {}
    for _, id in ipairs(ingredients) do
        table.insert(cost, if permanent then 0 else G.measure("cost", 0, {level = level, high = 1000000, resource = id}))
    end
    local offers = 0
    local notice = words.ready()
    if not own then
        notice = words.ownerOnly()
    elseif active >= 0 and not open then
        notice = words.finishOther()
    elseif #deck == 0 then
        notice = words.noneLeft()
    elseif paid:get(town) == game.day then
        notice = words.alreadyPaid()
    elseif not permanent then
        offers = G.measure("limit", #deck, {level = level, low = 1, high = math.min(#deck, 2)})
        for i, id in ipairs(ingredients) do
            if cost[i] > player:resource(id) then
                offers = 0
                notice = words.insufficient()
            end
        end
    end
    local hint = if permanent then words.permanent({spell = spell.name})
        else words.hint({spell = spell.name, status = if open then words.pending() else notice})
    return {
        level = level, place = place, slot = slot, spell = spell, deck = deck, permanent = permanent, open = open,
        cost = cost, offers = offers, hint = hint, notice = notice,
    }
end

-- The chosen spell takes the place on the shelf. The former one goes behind
-- the spells that were not offered, followed by the one that was declined.
local function exchange(town: W.Town, player: W.Player, s: Shelf, choice: number, finish: boolean)
    for i, id in ipairs(ingredients) do player:take(id, s.cost[i]) end
    local deck: {number} = {}
    for i = s.offers + 1, #s.deck do table.insert(deck, s.deck[i]) end
    table.insert(deck, s.spell.id)
    if s.offers == 2 then table.insert(deck, s.deck[3 - choice]) end
    town:setScroll(s.level, s.place, s.deck[choice])
    saveDeck(town, s.level, deck)
    local hidden = 7 - s.level
    if town.faction == tower and not hasLibrary(town) and not isLocked(town, slotOf(s.level, hidden)) then
        town:setScroll(s.level, hidden, deck[1])
    end
    paid:set(town, game.day)
    release(town)
    pending:set(town, s.slot + 1)
    town:withhold(s.level, s.place, true)
    if finish then seal(town, s.slot) end
end

local function show(spell: W.Spell, text: string, right: boolean)
    local picture = {C.picture.spell, spell.id}
    if right then ui:popup(text, picture) else ui:message(text, picture) end
end

local function setText(window: W.Window, number: number, text: string)
    local item = window:part(number)
    if item then item.text = text end
end

local function setHint(window: W.Window, number: number, text: string)
    local item = window:part(number)
    if item then item.hint = text end
end

local function setVisible(window: W.Window, number: number, on: boolean)
    local item = window:part(number)
    if item then item.visible = on end
end

local function setEnabled(window: W.Window, number: number, on: boolean)
    local item = window:part(number)
    if item then item.enabled = on end
end

-- Waits for a click on one of these items, by its number in the layout: -1 for
-- any other, nothing after Escape. The second result tells of the right button.
local function click(window: W.Window, numbers: {number}): (number?, boolean)
    local clicked = window:wait()
    if not clicked then return nil, false end
    for _, number in ipairs(numbers) do
        if window:part(number) == clicked then return number, window.right end
    end
    return -1, false
end

local function pictures(window: W.Window, numbers: {number})
    for _, number in ipairs(numbers) do
        local item = window:part(number)
        if item then
            item.clickable = true
            item.inspectable = true
        end
    end
end

-- The price of a draw: to pay for it, or to finish the open scroll for free.
local function ask(s: Shelf): ("pay" | "finish")?
    local window = ui:layout("srm_gm_ask", 507, false)
    if not window then return nil end
    local scroll, finish, box, pay, leave = 15, 20, 21, 30722, 30721
    pictures(window, {scroll})
    setEnabled(window, finish, s.open)
    if s.open then
        for _, place in ipairs({{finish, 167, 446}, {box, 166, 445}}) do
            local item = window:part(place[1])
            if item then
                item.x = place[2]
                item.y = place[3]
            end
        end
    end
    setEnabled(window, pay, s.offers > 0)
    local picture = window:part(scroll)
    if picture then picture.frame = s.spell.id end
    setText(window, 1, if s.open then words.unavailable() else words.available())
    setText(window, 2, s.spell.name)
    setText(window, 3, if s.open then words.continueHelp() else words.beginHelp())
    setText(window, 4, s.notice)
    for i, cost in ipairs(s.cost) do setText(window, 5 + i, tostring(cost)) end
    setHint(window, scroll, s.spell.name)
    setHint(window, pay, if s.open then words.payToContinue() else words.payToBegin())
    setHint(window, finish, words.finish())
    setHint(window, leave, words.cancel())
    local answer: ("pay" | "finish")? = nil
    while true do
        local number, right = click(window, {scroll, finish, pay, leave})
        if number == scroll then
            show(s.spell, s.spell.text, right)
        elseif number == finish or number == pay then
            answer = if number == pay then "pay" else "finish"
            break
        elseif number == nil or number == leave then
            break
        end
    end
    window:close()
    return answer
end

-- One of two spells, or the only one: which, and whether it stays for good.
local function choose(s: Shelf): (number?, boolean)
    local window = ui:layout("srm_gm_choice", 508, false)
    if not window then return nil, false end
    local accept, keep, left, right, head, name, mark = 1, 2, 5, 6, 11, 12, 15
    local chosen: number? = if s.offers == 1 then 1 else nil
    local offers: {W.Spell} = {}
    local wide = false
    pictures(window, {left, right})
    for i = 1, s.offers do
        local spell = assert(game:spell(s.deck[i]))
        table.insert(offers, spell)
        wide = wide or #spell.shortName > 15
        local picture = window:part(left + i - 1)
        if picture then picture.frame = spell.id end
        setText(window, name + i - 1, spell.shortName)
        setHint(window, left + i - 1, spell.shortName)
    end
    if s.offers == 1 then
        for _, place in ipairs({{left, 86}, {name, 74}, {right, 86}}) do
            local item = window:part(place[1])
            if item then item.x = place[2] end
        end
    end
    if wide then
        for number = name, name + 1 do
            local item = window:part(number)
            if item then item.height = 44 end
        end
    end
    setText(window, head, if s.offers == 2 then words.chooseSpell() else words.onlySpell())
    setHint(window, accept, words.accept())
    setHint(window, keep, words.decline())
    setEnabled(window, accept, chosen ~= nil)
    setEnabled(window, keep, chosen ~= nil)
    local finish = false
    while true do
        local number, inspected = click(window, {accept, keep, left, right})
        if number == nil then
            chosen = nil
            break
        elseif number == accept or number == keep then
            finish = number == accept
            break
        elseif number == left or number == right then
            local side = number - left + 1
            local spell = offers[side]
            if spell and (inspected or chosen == side) then
                -- The second click on the same spell explains it.
                show(spell, spell.text, inspected)
            elseif spell then
                chosen = side
                for i = 0, 1 do
                    local frame = window:part(mark + i)
                    if frame then frame.frame = if side == i + 1 then 1 else 0 end
                end
                setEnabled(window, accept, true)
                setEnabled(window, keep, true)
            end
        end
    end
    window:close()
    return chosen, finish
end

-- The spells still to come, floor by floor in the order of their numbers, so
-- that nobody can read the next offer from it.
local function remaining(town: W.Town, popup: boolean)
    local window = ui:layout("gavspdlg.txt", 509, false)
    if not window then return end
    local line, head, box, okay, enter = 200, 210, 30720, 30721, 30722
    local spells: {number} = {}
    for id = 0, 116 do setVisible(window, id, false) end
    setText(window, head, words.remaining())
    local y = 42
    for level = 1, 5 do
        local deck = loadDeck(town, level)
        if #deck == 0 or town:scrolls(level) == 0 then continue end
        table.sort(deck)
        local caption = window:part(line + level - 1)
        if caption then
            caption.y = y
            caption.text = words.level({level = level})
        end
        y += 18
        local x = 16
        for _, id in ipairs(deck) do
            if x > 552 then
                y += 40
                x = 16
            end
            local item = window:part(id)
            if item then
                item.x = x
                item.y = y
                item.frame = id + 1
                item.visible = true
                table.insert(spells, id)
            end
            x += 52
        end
        y += 40
    end
    if popup then
        for id = box, enter do setVisible(window, id, false) end
        window:peek()
        window:close()
        return
    end
    pictures(window, spells)
    local numbers = table.clone(spells)
    table.insert(numbers, okay)
    table.insert(numbers, enter)
    while true do
        local number = click(window, numbers)
        if number == nil or number == okay or number == enter then break end
        local spell = game:spell(number)
        if spell then show(spell, spell.text, true) end
    end
    window:close()
end

-- The guild sells a spell book, and stays open whatever the player answers.
local function sellBook(town: W.Town, player: W.Player)
    local hero = town.visitor or town.garrison
    if not hero or hero.owner ~= player or town.owner ~= player or hero.book then return end
    -- Birth of a Barbarian assigns Yog to Solmyr's place.
    if game.campaignNumber == 14 and hero.id == C.hero.solmyr then
        ui:message(game:phrase(737, {}) or "")
        return
    end
    local cost, picture = 500, {C.picture.artifact, C.item.spellbook}
    if player:resource(resource.gold) < cost then
        ui:message(words.cannotBuyBook({cost = cost}), picture)
    elseif ui:ask(words.buyBook({cost = cost}), picture) then
        hero.book = true
        player:take(resource.gold, cost)
    end
end

-- 9999, 12 345 and 1.23M, as the plugin writes the resources.
local function thousandth(n: number): string
    return string.sub(tostring(1000 + n), 2)
end

local function short(amount: number): string
    if amount < 10000 then return tostring(amount) end
    if amount < 1000000 then return amount // 1000 .. " " .. thousandth(amount % 1000) end
    local base = if amount >= 1000000000 then 1000000000 else 1000000
    local units = tostring(amount // base)
    local rest = string.sub(thousandth(amount % base // (base // 1000)), 1, 4 - #units)
    local empty = rest == string.sub("000", 1, #rest)
    return units .. (if empty then "" else "." .. rest) .. (if base == 1000000 then "M" else "G")
end

local guildPictures = {
    "TPMageCs.pcx", "TPMageRm.pcx", "TPMageTw.pcx", "TPMageIn.pcx", "TPMageNc.pcx", "TPMageDn.pcx", "TPMageSt.pcx",
    "TPMageFr.pcx", "TPMageEl.pcx",
}
local orb, help, view, empty, orbSpell, purse, cover, leave = 42, 43, 44, 6, 48, 50, 200, 30722

local function drawGuild(window: W.Window, town: W.Town, player: W.Player, own: boolean)
    local open, highest = openSlot(town), 5
    while highest > 1 and not town:allowed(building.mageGuild1 + highest - 1) do highest -= 1 end
    for level = 1, 5 do
        local full = 6 - level + (if hasLibrary(town) then 1 else 0)
        for place = 1, 7 - level do
            local number = (level - 1) * 10 + place - 1
            local item, lid = window:part(number), window:part(cover + number)
            if not item then continue end
            if level > highest or place > full then
                item.visible = false
                continue
            end
            local s = shelf(town, player, level, place)
            if not s or s.open then
                item.picture = "TPMAGES.def"
                item.frame = 1
                if s then item.height = 63 end
            else
                item.picture = "SpellScr.def"
                item.frame = s.spell.id
                if s.permanent and lid then
                    lid.x = item.x
                    lid.y = item.y - 5
                end
            end
            if s then
                item.hint = if s.open and not own then "Under research" else s.hint
                if s.permanent and lid then lid.hint = s.hint end
                if s.open and own then setHint(window, orb, s.hint) end
            end
        end
    end
    local light, spell = window:part(orb), window:part(orbSpell)
    local lit = open >= 0 and own
    setEnabled(window, orb, lit)
    if light then light.picture = if lit then "splsph_a.def" else "emptSpel.def" end
    if spell then
        spell.picture = if lit then "spells.def" else "emptSpel.def"
        spell.frame = if lit then town:scroll(open // 6 + 1, open % 6 + 1) else 0
    end
    for id = 0, 7 do setText(window, purse + id, short(player:resource(id))) end
end

local greeted = State.profile("ResearchGreeting", 1)

local function details(s: Shelf): string
    if s.open then return words.pendingHelp() .. s.spell.text end
    local text, name = s.spell.text, "{" .. s.spell.name .. "}"
    local lead = if s.permanent then words.cannotReplace({spell = s.spell.name})
        else words.replaceable({spell = s.spell.name})
    -- The description repeats the name in braces.
    if string.sub(text, 1, 1) == "{" then return lead .. string.sub(text, #name) end
    return lead .. "\n\n" .. text
end

local function research(town: W.Town, player: W.Player, s: Shelf)
    local answer = ask(s)
    if not answer then return end
    if answer == "finish" then
        seal(town, s.slot)
    elseif s.offers > 0 then
        -- Paying buys the draw. Who closes the offer keeps the first spell
        -- under research, so nobody can look at the alternatives for free.
        local chosen, finish = choose(s)
        exchange(town, player, s, chosen or 1, chosen ~= nil and finish)
    else
        return
    end
    ui:sound("BUILDTWN.wav")
end

local function visit(e: E.Clicked, r: E.ClickedResult)
    local town, player = assert(e.town), game.current
    if e.slot > building.mageGuild1 + 4 or not player or not ready:on(town) then return end
    if town.faction == conflux and town:has(building.holyGrail) then return end
    -- A town that another faction has rebuilt has other spells.
    if home:get(town) ~= town.faction + 1 then prepare(town) end
    openLibrary(town)
    local window = ui:layout("srm_gm_rebuild", 506, true)
    if not window then return end
    r.handled = true
    local own = town.owner == player
    local numbers: {number} = {orb}
    for level = 1, 5 do
        for place = 1, 7 - level do
            local number = (level - 1) * 10 + place - 1
            table.insert(numbers, number)
            table.insert(numbers, cover + number)
        end
    end
    pictures(window, numbers)
    pictures(window, {help})
    setVisible(window, empty, false)
    local tower = window:part(view)
    local scene = guildPictures[town.faction + 1]
    if tower and scene then tower.picture = scene end
    setHint(window, leave, words.leave())
    table.insert(numbers, help)
    table.insert(numbers, leave)
    drawGuild(window, town, player, own)
    window:show()
    if own and greeted:get() ~= 0 then
        ui:message(words.instructions() .. "\n\n" .. words.details())
        greeted:set(0)
    end
    sellBook(town, player)
    drawGuild(window, town, player, own)
    while true do
        local number, right = click(window, numbers)
        if number == nil or number == leave then break end
        if number < 0 then continue end
        if number == help then
            if own and right then
                remaining(town, true)
            elseif own and ui:ask(words.instructions() .. "\n\n" .. words.viewRemaining()) then
                remaining(town, false)
            end
            continue
        end
        local open = openSlot(town)
        local scroll = number % cover
        local slot = if number == orb then open else scroll // 10 * 6 + scroll % 10
        if slot < 0 or (slot == open and not own) then continue end
        local s = shelf(town, player, slot // 6 + 1, slot % 6 + 1)
        if not s then continue end
        if right or number >= cover or not own then
            show(s.spell, details(s), right)
        else
            research(town, player, s)
            drawGuild(window, town, player, own)
        end
    end
    window:close()
    town:instruct()
end

return table.freeze({begin = begin, built = built, visit = visit})
