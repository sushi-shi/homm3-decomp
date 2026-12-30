--!strict
-- What features give to and take from one damage after everything else about
-- it is settled. Percentages of different features are shares of the same
-- damage and add up: half more for Critical Sorcery and a tenth less for
-- Resistance are four tenths more. What halves the damage comes after them.
-- An estimate counts a chance by its average.
local E = require("../api/events")
local C = require("../api/catalog")
local G = require("../api/game")
local N = require("../api/numbers")
local W = require("../api/world")
local Contact = require("./contact")
local Orders = require("./orders")
local chance = require("./chance")
local unit = C.creature

local function add(r: E.DamagingResult, percent: number)
    if percent ~= 0 then r.amount = N.bounded(r.amount + r.amount * percent // 100) end
end

-- Percent that the new Sharpshooters shrug off.
local armor: {[number]: number} = {[unit.arcticSharpshooter] = 15, [unit.lavaSharpshooter] = 20}
local function blow(e: E.Damaging, r: E.DamagingResult)
    local source, percent = e.source, 0
    if source and G.enabled("momentum") then percent += 2 * Orders.ridden(source) end
    if G.enabled("marksman_armor") then percent -= armor[e.target.creature] or 0 end
    add(r, percent)
end

-- The spells that hurt. What creatures cause besides a spell does not count.
local function hurts(e: E.Damaging): boolean
    local spell = if e.spell >= C.spell.first then W.game:spell(e.spell) else nil
    return spell ~= nil and spell.damaging
end

local function cast(e: E.Damaging, r: E.DamagingResult)
    if r.amount <= 0 or not hurts(e) then return end
    local percent = 0
    if not e.source and G.enabled("critical_sorcery") then
        local odds = math.min(100, 10 * Contact.rank(e.hero, C.skill.sorcery))
        if e.estimate then percent += odds // 2 elseif chance(odds) then percent += 50 end
    end
    if G.enabled("magic_resistance") then percent -= 5 * Contact.rank(e.target.hero, C.skill.magicResistance) end
    add(r, percent)
end

local function ward(e: E.Damaging, r: E.DamagingResult)
    if hurts(e) and Contact.gear(e.target, C.item.surcoatOfCounterpoise) then r.amount //= 2 end
end

-- Three blows in ten go right through a ghost.
local spirits, miss = {unit.ghost, unit.wight, unit.wraith}, 30
local function spectral(e: E.Damaging, r: E.DamagingResult)
    if r.amount <= 0 or not table.find(spirits, e.target.creature) then return end
    if e.estimate then
        r.amount = (r.amount * (100 - miss) + 50) // 100
    elseif chance(miss) then
        r.amount = 0
    end
end

return table.freeze({blow = blow, cast = cast, ward = ward, spectral = spectral})
