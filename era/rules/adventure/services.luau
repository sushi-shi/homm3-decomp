--!strict
local G = require("../api/game")
local Id = require("../api/ids")

-- The crossing service checks both endpoints and the current traveler.
local function quote(q: G.Use<nil>): G.Step<nil,G.World>
    local extra = (q.price.gold or 0) * ((q.day - 1) // 7)
    if extra == 0 then return {} end
    return {effects = {{op = "resource", id = "gold", delta = -extra}}}
end

-- The game reserves the posted invoice and room for the finished artifact.
-- Add a second copy of the currency price for a second job that day.
export type Work = {read day: number, read jobs: number}
local function craft(q: G.Use<nil>, history: Work): G.Step<Work,G.World>?
    local used = if history.day == q.day then history.jobs else 0
    if used >= 2 then return nil end
    local output: {G.Resource} = {}
    local currencies: {Id.Resource} = {"gold","mithril"}
    for _,currency in ipairs(currencies) do
        local extra = (q.price[currency] or 0) * used
        if extra > 0 then
            local surcharge: G.Resource = {op="resource",id=currency,delta=-extra}
            output[#output+1] = surcharge
        end
    end
    return {save={day=q.day,jobs=used+1},effects=output}
end

-- A defeated or departed army leaves one camp. Both the kind and value
-- come from the original army, even when combat removed every survivor.
type Camp = {read value: number, read material: Id.Resource}
local empty: Camp = {value = 0, material = "gold"}
local supplies: {read [Id.Creature]: Id.Resource?} = {
    dendroidGuard = "wood", dendroidSoldier = "wood", woodElf = "wood", grandElf = "wood",
    stoneGolem = "ore", ironGolem = "ore", dwarf = "ore", battleDwarf = "ore",
    genie = "mercury", masterGenie = "mercury", devil = "mercury", archDevil = "mercury",
    redDragon = "sulfur", blackDragon = "sulfur", rustDragon = "sulfur",
    titan = "gems", faerieDragon = "gems", crystalDragon = "crystal",
    goldGolem = "gold", diamondGolem = "mithril", diamondDragon = "mithril",
}
local function spoils(r: G.Result): G.Step<Camp,G.Award>?
    local value = if r.outcome=="win" then r.worth else if r.outcome=="peace" then r.worth//2 else 0
    if value < 10 then return nil end
    local material: Id.Resource = "gold"
    local most = 0
    for _, id in ipairs(Id.creatures) do
        local count = r.troops[id] or 0
        if count > most then
            most = count
            material = supplies[id] or (if value >= 4000 then "ore" else "gold")
        end
    end
    return {save = {value = value, material = material}}
end
local function search(q: G.Use<nil>, camp: Camp): G.Step<Camp,G.World>?
    if camp.value == 0 or not q.hero or q.hero.movement < 100 then return nil end
    local kind = camp.material
    if kind == "mithril" and q.funds.mithril == nil then kind = "gems" end
    local bulk = kind == "wood" or kind == "ore"
    local amount = if kind == "gold" then 0 elseif bulk then 1 + camp.value // 1000
        elseif kind == "mithril" then 1 + camp.value // 8000 else 1 + camp.value // 2000
    local effects: {G.World} = {
        {op = "pool", id = "movement", delta = -100},
        {op = "resource", id = "gold", delta = camp.value // (if amount == 0 then 10 else 18)},
    }
    if amount > 0 then
        local loot: G.Resource = {op="resource",id=kind,delta=math.min(250, amount)}
        effects[#effects+1] = loot
    end
    return {save = empty, effects = effects}
end

local toll: G.Rule = {initial=nil,use=quote}
local workshop: G.Rule<Work> = {initial={day=0,jobs=0},use=craft}
local camp: G.Rule<Camp> = {initial=empty,result=spoils,use=search}
return table.freeze({toll=toll,workshop=workshop,camp=camp})
