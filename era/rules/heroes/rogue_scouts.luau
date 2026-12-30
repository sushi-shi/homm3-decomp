--!strict
-- Rogues follow a hero who knows Scouting, a few more each morning, until the
-- player has had enough of them.
local C = require("../api/catalog")
local E = require("../api/events")
local State = require("../api/state")
local T = require("../api/text")
local W = require("../api/world")
local Gifts = require("./gift_ranks")
local scouting, item = C.skill.scouting, C.item
local text = T.scouts

local paused = State.hero("scouts.paused")

local function morning(e: E.TurnStarted, _: E.TurnStartedResult)
    local player = e.player
    if not player or W.game.day == 1 then return end
    for _, hero in ipairs(player.allHeroes) do
        if hero:skill(scouting) == C.mastery.none or paused:on(hero) then continue end
        hero.army:add(C.creature.rogue, 2 * Gifts.rank(hero, scouting) - 1
            + hero:equipped(item.speculum) + hero:equipped(item.spyglass))
    end
end

local function toggle(hero: W.Hero)
    local name = {hero = hero.name}
    local question = if paused:on(hero) then text.resume(name) else text.stop(name)
    if W.ui:ask(question, {C.picture.monster, C.creature.rogue}) then paused:mark(hero, not paused:on(hero)) end
end

-- Behind the experience icon.
local function offer(e: E.HeroServices, r: E.HeroServicesResult)
    local hero = e.hero
    if hero and hero:skill(scouting) > C.mastery.none then
        r.title = if paused:on(hero) then text.disabled() else text.enabled()
    end
end

local function choose(e: E.ServiceChosen, _: E.ServiceChosenResult)
    if e.hero then toggle(e.hero) end
end

-- And with a click on the skill.
local function click(e: E.Clicked, r: E.ClickedResult)
    local hero = e.hero
    if e.slot ~= scouting or not hero or not hero.trains or hero:skill(scouting) == C.mastery.none
        or W.ui.held >= item.first then return end
    r.handled = true
    toggle(hero)
end

return table.freeze({morning = morning, offer = offer, choose = choose, click = click})
