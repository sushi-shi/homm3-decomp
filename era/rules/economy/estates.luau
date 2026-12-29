--!strict
local G = require("../api/game")
local Id = require("../api/ids")

-- Each rank adds a permanent line of produce to the same estate. A weekly
-- harvest varies the size of the delivery, never its owner or its goods.
local materials: {Id.Resource} = {"wood", "mercury", "ore", "sulfur", "crystal", "gems"}
local function goods(id: Id.Resource, amount: number): G.Resource
    return {op = "resource", id = id, delta = amount}
end

type Parcel = G.Step<number, G.World>
local function harvest(h: G.Party, start: number, rank: number, measure: number): Parcel
    local effects: {G.World} = {goods("gold", h.level * rank * 5)}
    for i = 1, rank do
        local id = materials[(start + i - 2) % #materials + 1]
        local bulk = if id == "wood" or id == "ore" then 2 else 1
        effects[#effects+1] = goods(id, bulk * measure)
    end
    return {save = start, effects = effects}
end

local function steward(q: G.Day, start: number): G.Plan<number, G.World>?
    local h = q.hero
    if not h or q.day <= 1 then return nil end
    local rank = math.min(3, h.skills.estates or 0)
    if rank == 0 then return nil end
    if (q.day - 1) % 7 ~= 0 then
        local daily: Parcel = {effects = {goods("gold", h.level * rank * 5)}}
        return daily
    end
    local draw: {G.Weighted<Parcel>} = {}
    local first = if start == 0 then 1 else start
    local last = if start == 0 then #materials else start
    for i = first, last do
        for n = 1, 2 do
            draw[#draw + 1] = {weight = 1, value = harvest(h, i, rank, n)}
        end
    end
    return {draw = draw}
end

type Choice = "rotate" | "timber" | "mercury" | "sulfur" | "crystal" | "gems" | "gold"
type Holding = "new" | Choice | {read first: Choice}
local rotation: {Choice} = {"timber", "mercury", "sulfur", "crystal", "gems", "gold", "rotate"}
local function settle(q: G.Use<Choice>, prior: Holding): G.Step<Holding, G.World>?
    local h = q.hero
    if not h or (h.skills.estates or 0) < 3 or (h.level < 10 and h.specialty ~= "estates") then return nil end
    if q.choice == prior or (q.choice == "rotate" and (prior == "new" or h.level < 10)) then return nil end
    return {save = q.choice}
end

local function ship(estate: Holding, cargo: Choice | "mithril", gold: number): G.Step<Holding, G.World>
    local effects: {G.World} = {}
    if cargo == "timber" then
        effects[1] = goods("wood", 1)
        effects[2] = goods("ore", 1)
    elseif cargo == "gold" or cargo == "rotate" then
        gold += 350
    else
        effects[1] = goods(cargo, 1)
    end
    if gold > 0 then effects[#effects+1] = goods("gold", gold) end
    return {save = estate, effects = effects}
end

local function produce(q: G.Day, prior: Holding): G.Plan<Holding, G.World>?
    local h = q.hero
    if not h or q.day <= 1 then return nil end
    local rank = math.min(3, h.skills.estates or 0)
    if rank == 0 then return nil end
    local specialist = h.specialty == "estates"
    local gold = math.min(if specialist then 5000 else 2000, h.experience // (1000 * 2 ^ (3 - rank)))
    if h.town and h.town.garrison then
        if gold == 0 then return nil end
        local wages: G.Step<Holding, G.World> = {effects = {goods("gold", gold)}}
        return wages
    end
    -- A junior holds a single estate until level ten. A specialist can
    -- retain it permanently. Experts can select their own delivery.
    if type(prior) == "table" and (specialist or h.level < 10) then
        return ship(prior, prior.first, gold)
    end
    if prior == "new" and h.level < 10 then
        local draw: {G.Weighted<G.Step<Holding, G.World>>} = {}
        for i = 1, 6 do
            local kind = rotation[i]
            draw[i] = {weight = 1, value = ship({first = kind}, kind, gold)}
        end
        return {draw = draw}
    end
    if type(prior) == "string" and prior ~= "new" and prior ~= "rotate" then
        return ship(prior, prior, gold)
    end
    local estate: Choice = "rotate"
    local today = rotation[(q.day - 1) % 7 + 1]
    if today == "rotate" and q.funds.mithril ~= nil then return ship(estate, "mithril", gold) end
    if rank == 3 and q.funds.mithril ~= nil then
        return {draw = {
            {weight = 1, value = ship(estate, "mithril", gold)},
            {weight = 9, value = ship(estate, today, gold)},
        }}
    end
    return ship(estate, today, gold)
end

local land: G.Rule<number> = {initial = 0, dawn = steward}
local income: G.Rule<Holding, Choice> = {initial = "new", dawn = produce, use = settle}
return table.freeze({land = land, income = income})
