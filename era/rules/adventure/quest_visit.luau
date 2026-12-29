--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")

local sites = table.freeze({
    venus = 2, chamber = 15, shrine = 22, hydromel = 30, berserker = 48,
    well = 49, workshop = 52, cave = 57, tower = 65, tavern = 98,
})
local icon = table.freeze({
    artifact = 8, spell = 9, luck = 11, morale = 14, unit = 21,
    attack = 31, defense = 32, mana = 35,
})
local wornSlots = table.freeze({0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 18})

local function claim(e: E.Visit, r: E.VisitResult, site: number): boolean
    if e.site ~= site then return false end
    r.reply = "claim"
    r.seen = true
    return true
end

local function hint(e: E.AdventureQuery, r: E.AdventureQueryResult, text: string, value: number?)
    if e.purpose == "value" then
        r.value = value or 0
    elseif e.purpose == "hint" or e.purpose == "popup" then
        r.hint = e.hint .. "\n\n" .. text
    else
        return
    end
    r.handled = true
end

local function ask(r: E.VisitResult, phase: number, prompt: string)
    r.action = "ask"
    r.phase = phase
    r.prompt = prompt
end

local function again(r: E.VisitResult, phase: number, notice: string?)
    r.action = "again"
    r.phase = phase
    r.prompt = notice or ""
end

local function menu(r: E.VisitResult, phase: number, title: string)
    r.action = "menu"
    r.phase = phase
    r.prompt = title
end

-- Keep the identity and source slot across a prompt even when the list
-- is rebuilt with fewer entries. An empty key has id zero.
local function row(r: E.VisitResult, index: number, name: string, id: number, slot: number?)
    r.choices[index] = name
    r.keys[index].id = id + 1
    r.keys[index].slot = slot or -1
end

local function fight(r: E.VisitResult, phase: number, unit: number, count: number, severity: number?)
    r.action = "battle"
    r.phase = phase
    r.enemy = unit
    r.quantity = count
    r.severity = severity or 0
end

local function picture(p: E.Picture, kind: number, id: number)
    p.kind = kind
    p.id = id
end

local function worn(e: E.Visit, id: number): boolean
    for i = 0, #e.worn - 1 do
        if e.worn[i] == id then return true end
    end
    return false
end

local function tradable(id: number): boolean
    return id >= 7 and id < 171 and id ~= C.item.artifactLock and id ~= C.item.highlightedSlot
end

local function canBuy(e: E.Visit, id: number): boolean
    return tradable(id) and not e.banned[id] and e.prices[id] >= 0
end

local function hasRoom(e: E.Visit): boolean
    for i = 0, #e.items - 1 do
        if e.items[i].id < 0 then return true end
    end
    return false
end

local function credit(e: E.Visit, currency: number, amount: number): number
    return math.min(amount, 2147483647 - math.max(0, e.wallet.resources[currency]))
end

local function troopName(unit: number, count: number): string
    return if count == 1 then G.name("unit", unit) else G.name("units", unit)
end

return table.freeze({
    sites = sites, icon = icon, wornSlots = wornSlots,
    claim = claim, hint = hint, ask = ask, again = again, menu = menu, row = row,
    fight = fight, picture = picture, worn = worn, tradable = tradable,
    canBuy = canBuy, hasRoom = hasRoom, credit = credit, troopName = troopName,
})
