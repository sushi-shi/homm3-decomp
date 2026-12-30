--!strict
-- What single creatures and relics make of a blow. All of it comes with the
-- wound, before the blow goes on and the target answers.
local E = require("../api/events")
local C = require("../api/catalog")
local T = require("../api/text")
local W = require("../api/world")
local State = require("../api/state")
local Afflictions = require("./afflictions")
local Contact = require("./contact")
local chance = require("./chance")
local ui, unit, item = W.ui, C.creature, C.item

-- True if the target can be stunned by this blow at all.
local function stunning(e: E.Struck): boolean
    return Contact.byOrder(e) and Contact.living(e.target) and Afflictions.conscious(e.target)
end

local function boar(e: E.Struck, _: E.StruckResult)
    local herd, target = e.source, e.target
    if herd.creature ~= unit.boar or not stunning(e) or not chance(herd.life * 100 // target.life) then return end
    Afflictions.stun(target)
    ui:log(T.stunning_boars.stunned({unit = target.name}))
end

local function club(e: E.Struck, _: E.StruckResult)
    local target = e.target
    if not stunning(e) or not Contact.gear(e.source, item.ogresClubOfHavoc) or not chance(7) then return end
    Afflictions.stun(target)
    ui:log(T.club_of_havoc.stunned({unit = target.name}))
end

-- Once in a round. What they gained in earlier rounds stays.
local braced = State.stack("dwarven_guard.round")
local function brace(e: E.Struck, _: E.StruckResult)
    local dwarves, round = e.target, e.battle.round
    if dwarves.creature ~= unit.battleDwarf or not dwarves.alive or dwarves.control == e.source.control
        or dwarves:is(C.trait.clone) or braced:get(dwarves) == round then return end
    braced:set(dwarves, round)
    dwarves.defense += 2
    ui:log(T.dwarven_guard.braced({unit = dwarves.name}))
end

-- Health from the flesh and blood of real troops. Neither machines nor mirror
-- images have a wound to close.
local function feeding(e: E.Struck): boolean
    return Contact.enemies(e) and Contact.living(e.target) and e.target.slot > C.row.none
        and not e.source:is(C.trait.clone) and not e.source:is(C.trait.siegeWeapon)
end

local function flesh(e: E.Struck, _: E.StruckResult)
    local zombies = e.source
    if zombies.creature ~= unit.zombieLord or e.target.alive or not feeding(e) then return end
    local health: C.Amount = zombies:heal(e.lost) or 0
    if health > 0 then ui:log(T.flesheaters.recovered({unit = zombies.name, health = health})) end
end

local function cowl(e: E.Struck, _: E.StruckResult)
    local stack = e.source
    if e.lost < 100 or not feeding(e) or not Contact.gear(stack, item.vampiresCowl) then return end
    local health: C.Amount = stack:heal(e.lost // 100) or 0
    if health > 0 then ui:log(T.vampire_cowl.recovered({unit = stack.name, health = health})) end
end

-- All flies of one side share a single attempt for each target and round.
local tried = {State.stack("berserker_flies.attacker"), State.stack("berserker_flies.defender")}
local function flies(e: E.Struck, _: E.StruckResult)
    local swarm, target = e.source, e.target
    if swarm.creature ~= unit.dragonFly or not Contact.byOrder(e) or not Contact.living(target)
        or not Afflictions.open(target, Afflictions.madness) then return end
    local attempt, round = tried[swarm.control + 1], e.battle.round
    if attempt:get(target) == round then return end
    attempt:set(target, round)
    if not chance(20) then return end
    Afflictions.lay(target, Afflictions.madness)
    ui:log(T.berserker_flies.berserk({unit = target.name}))
end

return table.freeze({boar = boar, club = club, dwarf = brace, zombie = flesh, cowl = cowl, flies = flies})
