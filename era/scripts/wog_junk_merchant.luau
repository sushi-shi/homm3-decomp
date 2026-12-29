--!strict
-- WoG 108. Offer one backpack item of each kind, starting with scrolls.
local api = require("./api")
local util = require("./visits")
local resource = {"wood", "mercury", "ore", "sulfur", "crystal", "gems", "gold"}

type Deal = {kind: string, value: number, count: number}
local deals: {[number]: Deal} = {}
local function deal(id: number, kind: string, value: number, count: number?)
    deals[id] = {kind=kind, value=value, count=count or 1}
end
deal(7,"troops",15,50)
deal(13,"troops",17,15)
deal(15,"item",16)
deal(19,"resource",5,5)
deal(25,"Power",1)
for id = 46, 51 do deal(id,"resource",6,1500) end
deal(52,"sight",30)
deal(53,"resource",6,1830)
deal(54,"resource",6,600)
deal(55,"resource",6,2500)
deal(56,"resource",6,2000)
deal(58,"resource",6,4000)
deal(63,"troops",5,15)
deal(66,"resource",4,10)
deal(67,"resource",5,10)
deal(68,"resource",1,10)
deal(71,"resource",0,15)
deal(72,"troops",150,2)
deal(73,"mana",60)
deal(76,"spell",54)
deal(83,"resource",6,2500)
deal(84,"resource",6,2000)
deal(85,"resource",6,500)
deal(92,"experience",2000)
deal(93,"item",79)
deal(106,"spell",17)
deal(118,"resource",2,15)
for spell = 0, 69 do deal(spell-70,"resource",6,500) end

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 8 then
        r.name = "Junk Merchant"
        r.hint = "Trade unwanted artifacts and scrolls from the backpack."
    end
end

local function reward(d: Deal): string
    if d.kind == "item" then return util.item[d.value]
    elseif d.kind == "spell" then return util.spell[d.value]
    elseif d.kind == "sight" then return "a map of the area"
    elseif d.kind == "troops" then return tostring(d.count) .. " " .. util.unit[d.value]
    elseif d.kind == "resource" then return tostring(d.count) .. " " .. resource[d.value+1] end
    return tostring(d.value) .. " " .. d.kind
end

local function trade(e: api.Visit, r: api.VisitResult, d: Deal): boolean
    if d.kind == "item" then
        if e.prices[d.value] < 0 then return false end
        r.artifact = d.value
    elseif d.kind == "spell" then
        if e.spellbook and e.allowed[d.value] then r.spell = d.value
        else r.prompt = "You cannot record this spell." end
    elseif d.kind == "troops" then return util.add(e,r,d.value,d.count)
    elseif d.kind == "Power" then
        if e.power[2] >= 99 then return false end
        r.power[2] = d.value
    elseif d.kind == "resource" then r.funds[d.value] = d.count
    elseif d.kind == "experience" then r.experience = d.value
    elseif d.kind == "sight" then r.reveal = d.value
    elseif d.kind == "mana" then r.mana = math.min(32767, e.mana+d.value) end
    return true
end

local function visit(e: api.Visit, r: api.VisitResult)
    if e.site ~= 8 then return end
    -- Phases 0..188 advance the search. Phases 200..388 confirm a specific offer.
    local start = e.phase%200-70
    local nextId, slot = 119, -1
    for i = 0, 63 do
        local item = e.items[i]
        if item.id < 0 then continue end
        local id = if item.id == 1 and item.scroll >= 0 then item.scroll-70 else item.id
        if id >= start and id < nextId and deals[id] then nextId, slot = id, i end
    end
    if slot < 0 then
        if e.phase == 0 then r.prompt = "I have no use for what's in your backpack." end
        return
    end
    local d = deals[nextId]
    if e.human and e.phase < 200 then
        local label = if nextId < 0 then "Scroll of " .. util.spell[nextId+70] else util.item[nextId]
        r.prompt = "Trade " .. label .. " for " .. reward(d) .. "?"
        r.choices[0], r.choices[1] = "Trade", "Keep"
        r.action, r.phase = "menu", 270+nextId
        return
    end
    if (e.human and e.choice == 0) or (not e.human and d.kind ~= "troops") then
        if trade(e,r,d) then r.remove = slot
        else r.prompt = "You cannot carry the reward." end
    end
    r.action, r.phase = "again", nextId+71
end
return {onLandmark=register, onVisit=visit}
