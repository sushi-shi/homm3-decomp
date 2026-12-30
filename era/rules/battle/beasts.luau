--!strict
-- The bites, stings and breaths of the Enhanced Monsters that are no spells,
-- and the bodies that blows go through. A breath works on the second stack too.
local E = require("../api/events")
local C = require("../api/catalog")
local T = require("../api/text")
local W = require("../api/world")
local Afflictions = require("./afflictions")
local Contact = require("./contact")
local chance = require("./chance")
local unit, text = C.creature, T.enhanced_monsters

type Bite = {
    read affliction: Afflictions.Affliction, read percent: C.Amount, read living: boolean,
    read tell: (names: {read unit: string}) -> string,
}
local bites: {[C.Creature]: Bite} = {
    [unit.wight] = {affliction = Afflictions.paralysis, percent = 10, living = true, tell = text.paralyzed},
    [unit.wraith] = {affliction = Afflictions.paralysis, percent = 20, living = true, tell = text.paralyzed},
    [unit.manticore] = {affliction = Afflictions.paralysis, percent = 20, living = true, tell = text.paralyzed},
    [unit.greenDragon] = {affliction = Afflictions.poison, percent = 20, living = true, tell = text.poisoned},
    [unit.goldDragon] = {affliction = Afflictions.petrification, percent = 20, living = false, tell = text.petrified},
}

local function strike(e: E.Struck, _: E.StruckResult)
    local bite, target = bites[e.source.creature], e.target
    if not bite or not Contact.enemies(e) or (bite.living and not Contact.living(target))
        or not Afflictions.open(target, bite.affliction) or not chance(bite.percent) then return end
    Afflictions.lay(target, bite.affliction)
    W.ui:log(bite.tell({unit = target.name}))
end

-- Half of a blow or a shot passes through a Ghost Dragon.
local function ethereal(e: E.Damaging, r: E.DamagingResult)
    if e.target.creature == unit.ghostDragon then r.amount //= 2 end
end

return table.freeze({strike = strike, ethereal = ethereal})
