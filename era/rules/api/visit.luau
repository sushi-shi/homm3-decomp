--!strict
local E = require("./events")
local G = require("./game")
local C = require("./catalog")

-- Slots on WoG maps. Use the same slot and an exclusive role to replace
-- a site, or assign a new subtype when supplying a map.
local sites = table.freeze({
    venus = 2, chamber = 15, shrine = 22, hydromel = 30, berserker = 48,
    well = 49, workshop = 52, cave = 57, sacrifice = 65, tavern = 98,
    dwelling = 3, merchant = 8, tower = 9, air = 14, water = 18, altar = 20,
    stones = 21, earth = 23, alms = 24, fire = 29, academy = 32, palace = 33,
    skull = 50, market = 51, school = 62, mirror = 66,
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

-- Bind the returned name, found, query and visit handlers to the events
-- the site needs. Each handler filters the event to this site.
export type Site = {
    read id: number,
    read name: () -> string,
    read attach: ("well" | "fortune" | "market")?,
    read configure: ((E.Landmark, E.LandmarkResult) -> ())?,
    read start: ((E.SiteStart, E.SiteStartResult) -> ())?,
    read describe: ((E.LandmarkView) -> string)?,
    read value: ((E.LandmarkView) -> number)?,
    read visit: (E.Visit, E.VisitResult) -> (),
}

local function site(def: Site)
    local function name(e: E.Landmark, r: E.LandmarkResult)
        if e.id ~= def.id then return end
        r.name = def.name()
        if def.attach then r.attach = def.attach end
        if def.configure then def.configure(e, r) end
    end

    local function found(e: E.SiteStart, r: E.SiteStartResult)
        if e.site == def.id and def.start then def.start(e, r) end
    end

    local function query(e: E.AdventureQuery, r: E.AdventureQueryResult)
        local view = e.landmark
        if view.site ~= def.id then return end
        if e.purpose == "value" then
            if def.value then hint(e, r, "", def.value(view)) end
        elseif (e.purpose == "hint" or e.purpose == "popup") and def.describe then
            hint(e, r, def.describe(view))
        end
    end

    local function visit(e: E.Visit, r: E.VisitResult)
        if claim(e, r, def.id) then def.visit(e, r) end
    end

    return table.freeze({name = name, found = found, query = query, visit = visit})
end

return table.freeze({
    site = site, sites = sites, icon = icon, wornSlots = wornSlots,
    claim = claim, hint = hint, ask = ask, again = again, menu = menu, row = row,
    fight = fight, picture = picture, worn = worn, tradable = tradable,
    canBuy = canBuy, hasRoom = hasRoom, credit = credit, troopName = troopName,
})
