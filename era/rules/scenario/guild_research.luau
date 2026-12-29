--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local controls = require("./enhancement_controls")
local Preferences = require("./preferences")

local function guildLabels(e: E.GuildQuote, r: E.GuildLabels)
    r.enabled = Preferences.on("research")
    r.maximum = controls.guildLimit(e.faction)
    local text = T.spell_research
    local instructions = text.instructions() .. "\n\n"
    r.greeting = instructions .. text.details()
    r.help = instructions .. text.viewRemaining()
    r.head = text.remaining()
    r.leave = text.leave()
    for i = 0, #r.levels - 1 do
        r.levels[i].title = text.level({level = i + 1})
    end
end

local resource = C.resource
local ingredients = {resource.gold, resource.mercury, resource.sulfur, resource.crystal, resource.gems}

-- The display, fresh quote before payment and exchange share these terms.
-- Asking for the price never advances the deck.
local function draw(shelf: E.GuildShelf): ({number}, number)
    local cost = {0, 0, 0, 0, 0, 0, 0}
    if shelf.permanent or shelf.level < 1 then return cost, 0 end
    for _, id in ipairs(ingredients) do
        cost[id + 1] = G.measure("cost", 0, {level = shelf.level, high = 1000000, resource = id})
    end
    if not shelf.owned or not shelf.turn or shelf.deck.count == 0 or shelf.spent
        or (shelf.active >= 0 and shelf.active ~= shelf.slot) then return cost, 0 end
    for i, amount in ipairs(cost) do
        if amount > shelf.wallet[i - 1] then return cost, 0 end
    end
    local count = shelf.deck.count
    local offers = G.measure("limit", count, {level = shelf.level, low = 1, high = math.min(count, 2)})
    return cost, offers
end

local function status(shelf: E.GuildShelf, offers: number): string
    local text = T.spell_research
    if not shelf.turn or not shelf.owned then return text.ownerOnly() end
    if shelf.active >= 0 and shelf.active ~= shelf.slot then return text.finishOther() end
    if shelf.deck.count == 0 then return text.noneLeft() end
    if shelf.spent then return text.alreadyPaid() end
    if offers == 0 then return text.insufficient() end
    return text.ready()
end

local function quoteShelf(shelf: E.GuildShelf, r: E.GuildTerms)
    local text = T.spell_research
    if shelf.permanent then
        r.hint = text.permanent({spell = shelf.name})
        r.popup = text.cannotReplace({spell = shelf.name})
        return
    end
    local open = shelf.active == shelf.slot
    local cost, offers = draw(shelf)
    r.open = open
    for i, amount in ipairs(cost) do r.price[i - 1] = amount end
    r.offers = offers
    local notice = status(shelf, offers)
    r.hint = text.hint({spell = shelf.name, status = if open then text.pending() else notice})
    r.popup = if open then text.pendingHelp() else text.replaceable({spell = shelf.name})
    r.title = if open then text.unavailable() else text.available()
    r.about = if open then text.continueHelp() else text.beginHelp()
    r.notice = notice
    r.pay = if open then text.payToContinue() else text.payToBegin()
    r.finish = text.finish()
    r.cancel = text.cancel()
    r.head = if offers == 2 then text.chooseSpell() else text.onlySpell()
    r.accept = text.accept()
    r.decline = text.decline()
end

local function quote(e: E.GuildQuote, r: E.GuildQuoteResult)
    if e.view == "hall" then
        guildLabels(e, r.labels)
    elseif e.view == "shelf" then
        quoteShelf(e.shelf, r.terms)
    elseif e.view == "book" and not e.hasBook and e.hero >= 0 then
        -- Birth of a Barbarian assigns Yog to Solmyr's hero slot.
        if e.campaignId == 14 and e.hero == C.hero.solmyr then
            r.sale = "reject"
            return
        end
        local text = T.spell_research
        r.bookPrice = e.cost
        if e.gold < e.cost then
            r.sale = "poor"
            r.message = text.cannotBuyBook({cost = e.cost})
        else
            r.sale = "offer"
            r.message = text.buyBook({cost = e.cost})
        end
    end
end

local function append(deck: E.ResearchDeck, spell: number)
    deck.cards[deck.count] = spell
    deck.count += 1
end

local function seed(e: E.GuildAction, r: E.GuildActionResult)
    if e.level < 1 then return end
    r.commit = true
    local normal = 6 - e.level
    local deck = r.deck
    if e.stage == "library" then
        -- A new Library exposes its reserve. Declined cards retain their order.
        for i = 0, e.prior.count - 1 do
            local spell = e.prior.cards[i]
            if spell ~= e.current[normal] then append(deck, spell) end
        end
        return
    end

    local used: {[number]: boolean} = {}
    local visible = if e.library then normal + 1 else normal
    for i = 0, #e.current - 1 do
        local spell = e.current[i]
        if spell < 0 then continue end
        r.locked[i] = e.required[i]
        if i < visible or e.required[i] then used[spell] = true end
    end
    if e.level > controls.guildLimit(e.faction) then return end

    -- The unbuilt Tower Library contributes its reserve to the first draw,
    -- unless the scroll is compulsory.
    local tower = 2
    if e.faction == tower and not e.library then
        local spell = e.current[normal]
        if spell >= 0 and not used[spell] and e.eligible[spell] then
            append(deck, spell)
            used[spell] = true
        end
    end
    local fixed = deck.count
    for spell = 0, #e.eligible - 1 do
        if e.eligible[spell] and not used[spell] then append(deck, spell) end
    end
    for i = deck.count - 1, fixed + 1, -1 do
        local j = G.roll(fixed, i)
        local old = deck.cards[i]
        deck.cards[i] = deck.cards[j]
        deck.cards[j] = old
    end
end

local function action(e: E.GuildAction, r: E.GuildActionResult)
    if e.stage ~= "choose" then
        seed(e, r)
        return
    end
    local shelf = e.shelf
    if not shelf.owned or not shelf.turn or shelf.permanent then return end
    if e.choose == -1 then
        if e.finish and shelf.active == shelf.slot then
            r.commit = true
            r.permanent = true
            r.spell = shelf.spell
        end
        return
    end
    local _, offers = draw(shelf)
    if e.offers ~= offers or e.choose >= offers then return end
    r.commit = true
    r.permanent = e.finish
    r.spell = shelf.deck.cards[e.choose]
    -- Move the former spell behind the unoffered cards, followed by any declined alternative.
    for i = offers, shelf.deck.count - 1 do append(r.deck, shelf.deck.cards[i]) end
    append(r.deck, shelf.spell)
    if offers == 2 then append(r.deck, shelf.deck.cards[1 - e.choose]) end
end

local function command(e: E.ScreenCommand, r: E.ScreenCommandResult)
    if e.screen ~= "guild" or e.role ~= "guildSpell" or not e.down then return end
    if e.device == "right" or (e.device == "left" and e.covered) then
        r.action = "inspect"
    elseif e.device == "left" then
        r.action = "research"
    end
end

return table.freeze({quote = quote, action = action, command = command})
