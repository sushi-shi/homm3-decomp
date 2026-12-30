--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local Site = require("../api/site")
local State = require("../api/state")
local W = require("../api/world")
local words = require("../api/text").cover_of_darkness

local days = 2
-- The building of a Necropolis that spreads the darkness.
local necropolis, shroudGenerator = C.faction.necropolis, C.building.specialBuilding

-- The week in which a site was last drawn on. The players who have been
-- there, a bit for each, know whether it has recovered.
local spent = State.object("cover_of_darkness.week")
local known = State.object("cover_of_darkness.known")
-- A player who has been to any of them knows what they are.
local learned = State.player("cover_of_darkness.learned")

local function shroud(_: E.Configuring, _r: E.ConfiguringResult)
    W.game.rules:setBuildingText(necropolis, shroudGenerator, words.morale())
end

-- Whoever besieges a covered Necropolis fights with less courage, and has it
-- back when the battle is over.
local function besieger(battle: W.Battle): W.Hero?
    local town = battle.town
    return if town and town.faction == necropolis and town:built(shroudGenerator)
        then battle:hero(C.side.attacker) else nil
end

local function daunt(e: E.BattleSetup, _: E.BattleSetupResult)
    local hero = besieger(e.battle)
    if hero then hero.moraleBonus = math.max(-128, hero.moraleBonus - 1) end
end

local function hearten(e: E.BattleEnded, _: E.BattleEndedResult)
    local hero = besieger(e.battle)
    if hero then hero.moraleBonus = math.min(127, hero.moraleBonus + 1) end
end

-- The heroes of the computer hide behind their Darkness Dragons all day.
local function disguise(_: E.DayStarted, _r: E.DayStartedResult)
    for _, hero in ipairs(W.game.heroes) do
        local owner = hero.owner
        if owner and not owner.human and hero.army:count(C.creature.darknessDragon) > 0 then
            hero.disguise = C.mastery.expert
        end
    end
end

local function visit(e: E.Visiting, r: E.VisitingResult)
    local hero, place = e.hero, e.object
    local owner = if hero then hero.owner else nil
    if not hero or not place or not owner or place.site ~= C.object.coverOfDarkness then return end
    r.handled = true
    known:set(place, bit32.bor(known:get(place), bit32.lshift(1, owner.color)))
    learned:mark(owner, true)
    local text = words.concealed()
    if spent:get(place) == Site.week() then text = words.spent()
    elseif hero.concealed >= days then text = words.alreadyHidden()
    else
        spent:set(place, Site.week())
        hero:conceal(days)
    end
    if e.human then W.ui:message(text) end
end

local function look(e: E.Looking, r: E.LookingResult)
    local place, player = e.object, e.player
    if not place or not player or place.site ~= C.object.coverOfDarkness or e.label then return end
    r.text = if not learned:on(player) then words.name() elseif e.popup then words.description() else words.hint()
    if bit32.btest(known:get(place), bit32.lshift(1, player.color)) then
        r.text ..= " " .. (if spent:get(place) == Site.week() then words.used() else words.available())
    end
end

-- A battle ends the concealment.
local function reveal(e: E.HeroFought, _: E.HeroFoughtResult)
    if e.hero.concealed > 0 then e.hero:conceal(0) end
end

return table.freeze({
    shroud = shroud, daunt = daunt, hearten = hearten, disguise = disguise,
    visit = visit, look = look, reveal = reveal,
})
