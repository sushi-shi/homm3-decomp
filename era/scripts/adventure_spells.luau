--!strict
--@library
-- A shelf number always means a position in the snapshot. Displaying a
-- single eligible spell never turns the second shelf into the first.
local api = require("./api")
local town = require("./ids").town

local function maximum(faction: number): number
    return if faction == town.castle then 4
        elseif faction == town.fortress or faction == town.stronghold then 3
        else 5
end

local PRICE = 2000
local OPEN, EMPTY, POOR, WISDOM, NO_BOOK, KNOWN, VISITED = 0, 1, 2, 3, 4, 5, 6

local function understands(e: api.AdventureOffer, shelf: number): boolean
    return e.spells[shelf].level <= e.wisdom + 2
end

-- The first matching refusal determines the suffix of the shrine message.
local function shrine(e: api.AdventureOffer): number
    local site = e.visit
    if e.spells[0].known then return 1 end
    if not e.book then return 2 end
    if site.object == 89 and site.subtype > 0 and site.level < 15 then return 3 end
    if not understands(e, 0) then return 4 end
    return OPEN
end

local function shelves(e: api.AdventureOffer): (number, number, number)
    if e.used then return VISITED, -1, -1 end
    local first, second = -1, -1
    local empty, known = true, true
    for i = 0, 1 do
        if e.spells[i].id >= 0 then
            empty = false
            if not e.spells[i].known then
                known = false
                if understands(e, i) then
                    if first < 0 then first = i else second = i end
                end
            end
        end
    end
    if empty then return EMPTY, -1, -1 end
    if not e.book then return NO_BOOK, -1, -1 end
    if known then return KNOWN, -1, -1 end
    if first < 0 then return WISDOM, -1, -1 end
    if e.visit.wallet.resources[6] < PRICE then return POOR, -1, -1 end
    return OPEN, first, second
end

local function offer(e: api.AdventureOffer, r: api.AdventureUseResult, index: number, shelf: number)
    local option = r.options[index]
    option.id = shelf + 1
    option.change.teach = if shelf == 0 then "first" else "second"
    option.change.take, option.change.mark = true, "used"
    option.change.payment.change[6] = -PRICE
    r.pictures[index].kind, r.pictures[index].id = 9, e.spells[shelf].id
    -- The computer takes the last eligible spell it values.
    if e.spells[shelf].value > 0 then r.pick = option.id end
end

local function market(e: api.AdventureUse, r: api.AdventureUseResult)
    local status, first, second = shelves(e.offer)
    r.text = "{" .. e.title .. "}" .. e.messages[status]
    if status ~= OPEN then r.mode = "refuse"; return end
    r.mode = "choose"
    offer(e.offer, r, 0, first)
    if second >= 0 then offer(e.offer, r, 1, second) end
end

local function learn(e: api.AdventureUse, r: api.AdventureUseResult)
    local spell = e.offer.spells[0]
    if spell.id < 0 then r.mode = "refuse"; return end
    local status = shrine(e.offer)
    r.text = e.messages[0] .. "{" .. spell.name .. "}."
    if status ~= OPEN then
        r.mode, r.see = "refuse", true
        r.text ..= e.messages[status]
        return
    end
    r.mode = "give"
    r.options[0].id = 1
    r.options[0].change.teach, r.options[0].change.mark = "first", "seen"
    r.pictures[0].kind, r.pictures[0].id = 9, spell.id
end

local function value(e: api.AdventureOffer): number
    if e.visit.object ~= 144 then
        return if e.spells[0].id >= 0 and shrine(e) == OPEN then e.spells[0].value else 0
    end
    local status, first, second = shelves(e)
    if status ~= OPEN then return 0 end
    local worth = e.spells[first].value
    if second >= 0 then worth += e.spells[second].value end
    return if worth > 0 then worth - math.floor(e.goldValue * PRICE / 10000) else worth
end

return table.freeze({market=market, learn=learn, value=value, maximum=maximum})
