--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local State = require("../api/state")
local T = require("../api/text")
local W = require("../api/world")
local controls = require("./enhancement_controls")
local Preferences = require("./preferences")
local Buildings = require("../economy/building_kinds")

local ui, game, words = W.ui, W.game, T.spell_research
local resource, building = C.resource, C.building
local tower, conflux = C.faction.tower, C.faction.conflux
local libraryId = building.extra1

-- A town knows its research from the first day on. The game is saved with
-- the scroll under research, the scrolls that stay for good and the day of
-- the last payment. A scroll is a bit from the first of floor 1, six a floor.
local ready = State.town("spell_research.ready")
local shown = State.town("spell_research.library")
local pending = State.town("spell_research.pending") :: State.Saved<W.Town, C.Saved>
local locked = State.town("spell_research.locks")
local paid = State.town("spell_research.day") :: State.Saved<W.Town, C.Saved>
-- The faction the reserves were made for, from 1.
local home = State.town("spell_research.faction") :: State.Saved<W.Town, C.Saved>

-- The spells still to come on a floor, in their secret order. Four of them
-- share a number, counted from 1.
local held: {State.Saved<W.Town>}, packs: {{State.Saved<W.Town>}} = {}, {}
for level = 1, 5 do
    held[level] = State.town("spell_research.count" .. level)
    packs[level] = {}
    for i = 1, 18 do packs[level][i] = State.town("spell_research.deck" .. level .. "." .. i) end
end

local function loadDeck(town: W.Town, level: number): {C.Spell}
    local deck: {C.Spell} = {}
    for i = 0, held[level]:get(town) - 1 do
        local pack = packs[level][i // 4 + 1]:get(town)
        table.insert(deck, bit32.extract(pack, i % 4 * 7, 7))
    end
    return deck
end

local function saveDeck(town: W.Town, level: number, deck: {C.Spell})
    local before = held[level]:get(town)
    held[level]:set(town, #deck)
    for i = 0, (math.max(before, #deck) + 3) // 4 - 1 do
        local pack = 0
        for j = 0, 3 do pack = bit32.replace(pack, deck[i * 4 + j + 1] or 0, j * 7, 7) end
        packs[level][i + 1]:set(town, pack)
    end
end

local function slotOf(level: number, place: number): C.Id
    return (level - 1) * 6 + place - 1
end

local function isLocked(town: W.Town, slot: C.Id): boolean
    return bit32.btest(locked:get(town), bit32.lshift(1, slot))
end

local function openSlot(town: W.Town): C.Id
    local slot = pending:get(town) - 1
    return if slot >= 0 and not isLocked(town, slot) then slot else -1
end

local function release(town: W.Town)
    local slot = pending:get(town) - 1
    if slot >= 0 then town:withhold(slot // 6 + 1, slot % 6 + 1, false) end
    pending:set(town, 0)
end

local function seal(town: W.Town, slot: C.Id)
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
local function shuffle(town: W.Town, level: number): {C.Spell}
    local normal = 6 - level
    local library = hasLibrary(town)
    local used: {[C.Spell]: boolean} = {}
    for place = 1, normal + 1 do
        local spell = town:scroll(level, place)
        if spell < 0 then continue end
        local required = town:demands(spell)
        if required then seal(town, slotOf(level, place)) end
        if place <= normal or library or required then used[spell] = true end
    end
    local deck: {C.Spell} = {}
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
    local id: C.Spell = 0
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
    local decks: {{C.Spell}} = {}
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
    level: number, place: number, slot: C.Id, spell: W.Spell, deck: {C.Spell}, permanent: boolean, open: boolean,
    cost: {number}, offers: number, hint: string, notice: string,
}

local ingredients: {C.Resource} = {resource.mercury, resource.sulfur, resource.crystal, resource.gems, resource.gold}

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
    local deck: {C.Spell} = {}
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

-- The windows of the research, by their numbers in the files that lay them out.
export type Dialog = number
local dialog = table.freeze({guild = 506, price = 507, offer = 508, remaining = 509})

-- Each window counts its own items. Some have the same number, such as the two
-- buttons with one meaning and a key for each.
--
-- The items of the window with the price of a draw. The prices share their
-- numbers with the pictures of the resources.
export type PricePart = number
local pricePart = table.freeze({
    state = 1, name = 2, advice = 3, status = 4, unused = 5, mercury = 6, sulfur = 7, crystal = 8, gems = 9, gold = 10,
    scroll = 15, finishButton = 20, finishBox = 21, hintLine = 25, buttonBox = 30, cancelButton = 30721,
    payButton = 30722,
})
-- Those of the window with the spells to choose from.
export type OfferPart = number
local offerPart = table.freeze({
    accept = 1, keep = 2, hintLine = 3, left = 5, right = 6, buttonBox = 10, heading = 11, leftName = 12, rightName = 13,
    leftMark = 15, rightMark = 16,
})
-- Those of the window with the spells still to come. The spells have their own
-- numbers.
export type RemainingPart = number
local remainingPart = table.freeze({
    firstSpell = 0, lastSpell = 116, level1 = 200, level2 = 201, level3 = 202, level4 = 203, level5 = 204,
    heading = 210, okayBox = 30720, okayEscape = 30721, okayEnter = 30722,
})
-- Those of the guild itself. Each level has ten numbers for its scrolls, and
-- the lid on a scroll that stays for good has 200 more.
export type GuildPart = number
local guildPart = table.freeze({
    firstScroll = 0, emptyBack = 6, orb = 42, help = 43, view = 44, back = 45, hintLine = 46, sphere = 47, orbSpell = 48,
    purseBack = 49, purse = 50, lid = 200, leave = 30722,
})
-- What `click` tells of an item that nobody asked for.
export type Press = number
local press = table.freeze({elsewhere = -1})

-- The frames of scrollBox.def, the box around a spell of an offer.
export type BoxFrame = number
local boxFrame = table.freeze({plain = 0, marked = 1})
-- Those of TPMAGES.def, a scroll without its spell.
export type ScrollFrame = number
local scrollFrame = table.freeze({open = 0, closed = 1})

local function setText(window: W.Window, number: C.Control, text: string)
    local item = window:part(number)
    if item then item.text = text end
end

local function setHint(window: W.Window, number: C.Control, text: string)
    local item = window:part(number)
    if item then item.hint = text end
end

local function setVisible(window: W.Window, number: C.Control, on: boolean)
    local item = window:part(number)
    if item then item.visible = on end
end

local function setEnabled(window: W.Window, number: C.Control, on: boolean)
    local item = window:part(number)
    if item then item.enabled = on end
end

-- Waits for a click on one of these items, by its number in the layout. Nothing
-- after Escape. The second result tells of the right button.
local function click(window: W.Window, numbers: {C.Control}): (C.Control?, boolean)
    local clicked = window:wait()
    if not clicked then return nil, false end
    for _, number in ipairs(numbers) do
        if window:part(number) == clicked then return number, window.right end
    end
    return press.elsewhere, false
end

local function pictures(window: W.Window, numbers: {C.Control})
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
    local window = ui:layout("srm_gm_ask", dialog.price, false)
    if not window then return nil end
    pictures(window, {pricePart.scroll})
    setEnabled(window, pricePart.finishButton, s.open)
    if s.open then
        for _, place in ipairs({{pricePart.finishButton, 167, 446}, {pricePart.finishBox, 166, 445}}) do
            local item = window:part(place[1])
            if item then
                item.x = place[2]
                item.y = place[3]
            end
        end
    end
    setEnabled(window, pricePart.payButton, s.offers > 0)
    local picture = window:part(pricePart.scroll)
    if picture then picture.frame = s.spell.id end
    setText(window, pricePart.state, if s.open then words.unavailable() else words.available())
    setText(window, pricePart.name, s.spell.name)
    setText(window, pricePart.advice, if s.open then words.continueHelp() else words.beginHelp())
    setText(window, pricePart.status, s.notice)
    -- From pricePart.mercury on, in the order of the ingredients.
    for i, cost in ipairs(s.cost) do setText(window, 5 + i, tostring(cost)) end
    setHint(window, pricePart.scroll, s.spell.name)
    setHint(window, pricePart.payButton, if s.open then words.payToContinue() else words.payToBegin())
    setHint(window, pricePart.finishButton, words.finish())
    setHint(window, pricePart.cancelButton, words.cancel())
    local answer: ("pay" | "finish")? = nil
    while true do
        local number: PricePart?, right = click(window,
            {pricePart.scroll, pricePart.finishButton, pricePart.payButton, pricePart.cancelButton})
        if number == pricePart.scroll then
            show(s.spell, s.spell.text, right)
        elseif number == pricePart.finishButton or number == pricePart.payButton then
            answer = if number == pricePart.payButton then "pay" else "finish"
            break
        elseif number == nil or number == pricePart.cancelButton then
            break
        end
    end
    window:close()
    return answer
end

-- One of two spells, or the only one: which, and whether it stays for good.
local function choose(s: Shelf): (number?, boolean)
    local window = ui:layout("srm_gm_choice", dialog.offer, false)
    if not window then return nil, false end
    local chosen: number? = if s.offers == 1 then 1 else nil
    local offers: {W.Spell} = {}
    local wide = false
    pictures(window, {offerPart.left, offerPart.right})
    for i = 1, s.offers do
        local spell = assert(game:spell(s.deck[i]))
        table.insert(offers, spell)
        wide = wide or #spell.shortName > 15
        local picture = window:part(offerPart.left + i - 1)
        if picture then picture.frame = spell.id end
        setText(window, offerPart.leftName + i - 1, spell.shortName)
        setHint(window, offerPart.left + i - 1, spell.shortName)
    end
    if s.offers == 1 then
        for _, place in ipairs({{offerPart.left, 86}, {offerPart.leftName, 74}, {offerPart.right, 86}}) do
            local item = window:part(place[1])
            if item then item.x = place[2] end
        end
    end
    if wide then
        for number = offerPart.leftName, offerPart.leftName + 1 do
            local item = window:part(number)
            if item then item.height = 44 end
        end
    end
    setText(window, offerPart.heading, if s.offers == 2 then words.chooseSpell() else words.onlySpell())
    setHint(window, offerPart.accept, words.accept())
    setHint(window, offerPart.keep, words.decline())
    setEnabled(window, offerPart.accept, chosen ~= nil)
    setEnabled(window, offerPart.keep, chosen ~= nil)
    local finish = false
    while true do
        local number: OfferPart?, inspected = click(window,
            {offerPart.accept, offerPart.keep, offerPart.left, offerPart.right})
        if number == nil then
            chosen = nil
            break
        elseif number == offerPart.accept or number == offerPart.keep then
            finish = number == offerPart.accept
            break
        elseif number == offerPart.left or number == offerPart.right then
            local side = number - offerPart.left + 1
            local spell = offers[side]
            if spell and (inspected or chosen == side) then
                -- The second click on the same spell explains it.
                show(spell, spell.text, inspected)
            elseif spell then
                chosen = side
                for i = 0, 1 do
                    local frame = window:part(offerPart.leftMark + i)
                    if frame then frame.frame = if side == i + 1 then boxFrame.marked else boxFrame.plain end
                end
                setEnabled(window, offerPart.accept, true)
                setEnabled(window, offerPart.keep, true)
            end
        end
    end
    window:close()
    return chosen, finish
end

-- The spells still to come, floor by floor in the order of their numbers, so
-- that nobody can read the next offer from it.
local function remaining(town: W.Town, popup: boolean)
    local window = ui:layout("gavspdlg.txt", dialog.remaining, false)
    if not window then return end
    local spells: {RemainingPart} = {}
    for id: RemainingPart = remainingPart.firstSpell, remainingPart.lastSpell do setVisible(window, id, false) end
    setText(window, remainingPart.heading, words.remaining())
    local y = 42
    for level = 1, 5 do
        local deck = loadDeck(town, level)
        if #deck == 0 or town:scrolls(level) == 0 then continue end
        table.sort(deck)
        local caption = window:part(remainingPart.level1 + level - 1)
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
        for id = remainingPart.okayBox, remainingPart.okayEnter do setVisible(window, id, false) end
        window:peek()
        window:close()
        return
    end
    pictures(window, spells)
    local numbers = table.clone(spells)
    table.insert(numbers, remainingPart.okayEscape)
    table.insert(numbers, remainingPart.okayEnter)
    while true do
        local number = click(window, numbers)
        if number == nil or number == remainingPart.okayEscape or number == remainingPart.okayEnter then break end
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
    if game.campaignNumber == C.campaign.yog and hero.id == C.hero.solmyr then
        ui:message(game:phrase(C.phrase.yogRejectsMagic, {}) or "")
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

local function drawGuild(window: W.Window, town: W.Town, player: W.Player, own: boolean)
    local open, highest = openSlot(town), 5
    while highest > 1 and not town:allowed(Buildings.guildFor(highest)) do highest -= 1 end
    for level = 1, 5 do
        local full = 6 - level + (if hasLibrary(town) then 1 else 0)
        for place = 1, 7 - level do
            local number = (level - 1) * 10 + place - 1
            local item, lid = window:part(number), window:part(guildPart.lid + number)
            if not item then continue end
            if level > highest or place > full then
                item.visible = false
                continue
            end
            local s = shelf(town, player, level, place)
            if not s or s.open then
                item.picture = "TPMAGES.def"
                item.frame = scrollFrame.closed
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
                if s.open and own then setHint(window, guildPart.orb, s.hint) end
            end
        end
    end
    local light, spell = window:part(guildPart.orb), window:part(guildPart.orbSpell)
    local lit = open >= 0 and own
    setEnabled(window, guildPart.orb, lit)
    if light then light.picture = if lit then "splsph_a.def" else "emptSpel.def" end
    if spell then
        spell.picture = if lit then "spells.def" else "emptSpel.def"
        spell.frame = if lit then town:scroll(open // 6 + 1, open % 6 + 1) else 0
    end
    for id = 0, resource.mithril do setText(window, guildPart.purse + id, short(player:resource(id))) end
end

local greeted = State.profile("ResearchGreeting", 1) :: State.Global<C.Flag>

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
    if not Buildings.mageGuild(e.slot) or not player or not ready:on(town) then return end
    if town.faction == conflux and town:has(building.holyGrail) then return end
    -- A town that another faction has rebuilt has other spells.
    if home:get(town) ~= town.faction + 1 then prepare(town) end
    openLibrary(town)
    local window = ui:layout("srm_gm_rebuild", dialog.guild, true)
    if not window then return end
    r.handled = true
    local own = town.owner == player
    local numbers: {GuildPart} = {guildPart.orb}
    for level = 1, 5 do
        for place = 1, 7 - level do
            local number = (level - 1) * 10 + place - 1
            table.insert(numbers, number)
            table.insert(numbers, guildPart.lid + number)
        end
    end
    pictures(window, numbers)
    pictures(window, {guildPart.help})
    setVisible(window, guildPart.emptyBack, false)
    local tower = window:part(guildPart.view)
    local scene = guildPictures[town.faction + 1]
    if tower and scene then tower.picture = scene end
    setHint(window, guildPart.leave, words.leave())
    table.insert(numbers, guildPart.help)
    table.insert(numbers, guildPart.leave)
    drawGuild(window, town, player, own)
    window:show()
    if own and greeted:get() ~= 0 then
        ui:message(words.instructions() .. "\n\n" .. words.details())
        greeted:set(0)
    end
    sellBook(town, player)
    drawGuild(window, town, player, own)
    while true do
        local number: GuildPart?, right = click(window, numbers)
        if number == nil or number == guildPart.leave then break end
        if number < 0 then continue end
        if number == guildPart.help then
            if own and right then
                remaining(town, true)
            elseif own and ui:ask(words.instructions() .. "\n\n" .. words.viewRemaining()) then
                remaining(town, false)
            end
            continue
        end
        local open = openSlot(town)
        local scroll = number % guildPart.lid
        local slot = if number == guildPart.orb then open else scroll // 10 * 6 + scroll % 10
        if slot < 0 or (slot == open and not own) then continue end
        local s = shelf(town, player, slot // 6 + 1, slot % 6 + 1)
        if not s then continue end
        if right or number >= guildPart.lid or not own then
            show(s.spell, details(s), right)
        else
            research(town, player, s)
            drawGuild(window, town, player, own)
        end
    end
    window:close()
    town:instruct()
end

return table.freeze({
    dialog = dialog, pricePart = pricePart, offerPart = offerPart, remainingPart = remainingPart, guildPart = guildPart,
    press = press, boxFrame = boxFrame, scrollFrame = scrollFrame,
    begin = begin, built = built, visit = visit})
