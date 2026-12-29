--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local T = require("../api/text")

local function refuse(r: E.VisitResult, reason: string)
    r.reply = "refuse"
    r.prompt = reason
end

local function again(r: E.VisitResult, phase: number)
    r.action = "again"
    r.phase = phase
end

local function ask(r: E.VisitResult, phase: number, question: string)
    r.action = "ask"
    r.phase = phase
    r.prompt = question
end

local function charge(r: E.VisitResult, gold: number)
    r.payment.change[C.resource.gold] = -gold
    r.refreshFunds = gold ~= 0
end

-- Keep the quoted price, rank or slot alongside the subject. Rebuild the
-- offers on each answer so a stale choice cannot accept different terms.
export type Row = {id: number, detail: number, text: string, score: number}

local function row(id: number, detail: number, text: string, score: number?): Row
    return {id = id, detail = detail, text = text, score = score or 0}
end

local function selected(e: E.Visit, rows: {Row}): number?
    for i, offer in ipairs(rows) do
        if offer.id == e.selection.id and offer.detail == e.selection.slot then
            return i
        end
    end
    return nil
end

local previous, more, pageSize = 10001, 10002, 9

local function pick(e: E.Visit, r: E.VisitResult, phase: number, title: string, rows: {Row}): number?
    local menu = T.arcane_tower
    if #rows == 0 then
        refuse(r, menu.emptyMenu())
        return nil
    end
    if not e.human then
        local best: number? = nil
        local score = 0
        for i, offer in ipairs(rows) do
            if offer.score > score then
                best, score = i, offer.score
            end
        end
        if not best then r.reply = "refuse" end
        return best
    end

    local start = 0
    if e.phase == phase then
        local id = e.selection.id
        if id == previous or id == more then
            start = e.memo[3] + (if id == more then pageSize else -pageSize)
        else
            local index = selected(e, rows)
            if not index then refuse(r, menu.changedOffer()) end
            return index
        end
    end
    if start < 0 or start >= #rows then start = 0 end
    r.memo[3] = start
    r.action = "menu"
    r.phase = phase
    r.prompt = title
    local n = 0
    local function add(offer: Row)
        local key = r.keys[n]
        key.id = offer.id
        key.slot = offer.detail
        r.choices[n] = offer.text
        n += 1
    end
    for i = start + 1, math.min(start + pageSize, #rows) do
        add(rows[i])
    end
    if start > 0 then add(row(previous, 0, menu.previousPage())) end
    if start + pageSize < #rows then add(row(more, 0, menu.nextPage())) end
    return nil
end

return table.freeze({
    refuse = refuse,
    again = again,
    ask = ask,
    charge = charge,
    row = row,
    selected = selected,
    pick = pick,
})
