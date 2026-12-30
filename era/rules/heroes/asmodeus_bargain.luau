--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local N = require("../api/numbers")
local State = require("../api/state")
local T = require("../api/text")
local W = require("../api/world")

local hourglass = C.item.hourglassOfTheEvilHour
local text = T.hourglass

local function relic(_: E.Configuring, _r: E.ConfiguringResult)
    local artifact = W.game:artifact(hourglass)
    if not artifact then return end
    artifact.price = G.measure("cost", artifact.price, { high = 1000000 })
    artifact.quality = C.quality.minor
end

local function describe(_: E.Configuring, _r: E.ConfiguringResult)
    local artifact = W.game:artifact(hourglass)
    if not artifact then return end
    artifact.name = text.name()
    artifact.description = text.effect({ artifact = text.name() })
end

local skill, spell = C.skill, C.spell
local skills = {
    skill.wisdom, skill.sorcery, skill.schoolOfFireMagic, skill.leadership, skill.magicResistance,
    skill.luck, skill.intelligence, skill.archery, skill.siegeBallistics, skill.offense,
}
local spells = {
    spell.fireWall, spell.berserk, spell.fireblast, spell.fireShield, spell.spontaneousCombustion, spell.sacrifice, spell.firestorm,
}
local power, knowledge = C.primary.power, C.primary.knowledge
local basis, highest = 13, 95

-- What his victories have added to each of the demon's primary skills.
local growth = State.game("hourglass.growth")
-- A hero who has let him lead the army in this fight.
local pact = State.hero("hourglass.pact")

local function bargain(e: E.Engaging, r: E.EngagingResult)
    local hero, player = e.attacker, e.attackingPlayer
    if not hero or not player or not player.present or e.remote or (r.decided and e.empty)
        or hero.army ~= e.army or hero:equipped(hourglass) == 0 then return end
    local likeness = W.game:hero(C.hero.xeron)
    if not likeness or not player:ask(text.bargain(), {C.picture.artifact, hourglass}) then return end
    local lord = hero:appoint(text.demon(), likeness, C.profession.heretic, 31, false)
    if not lord then return end
    pact:mark(hero, true)
    for stat = 0, 3 do lord:setPrimary(stat, basis + growth:get()) end
    for _, id in ipairs(skills) do lord:setSkill(id, C.mastery.expert) end
    for _, id in ipairs(spells) do lord:teach(id) end
    lord.mana = 20 * lord:primary(knowledge)
end

-- The last of several attempts at a battle alone decides about the price.
local function offering(e: E.HeroFought, _: E.HeroFoughtResult)
    local hero = e.hero.standsFor
    local player = if hero then hero.owner else nil
    if not hero or not player or not pact:on(hero) then return end
    pact:mark(hero, false)
    if e.won and basis + growth:get() < highest then growth:set(growth:get() + 1) end
    local forfeit = not e.won and not e.escaped
    if forfeit then
        for _, troop in ipairs(hero.army.troops) do troop.count = 0 end
    end
    if #hero.army.troops == 0 then
        local imps = G.measure("reward", 0, { low = 1, high = 7 })
        hero.army:add(C.creature.imp, imps)
        local gift = { count = imps, hero = hero.name }
        player:message(if imps == 1 then text.oneImp(gift) else text.manyImps(gift),
            {C.picture.monster, N.crowd(C.creature.imp, imps)})
    end
    local own = hero:base(power)
    if own > 1 and own <= 249 then
        hero:improve(power, -1)
        player:message(text.payment({ hero = hero.name, power = own - 1 }), {C.picture.primarySkillPower, 0})
        return
    end
    for _, piece in ipairs(hero.worn) do
        if piece.artifact == hourglass then
            piece:remove()
            break
        end
    end
    player:message(text.forfeiture(), {C.picture.monster, C.creature.devil})
    hero:fight(C.creature.devil, 3)
end

return table.freeze({ relic = relic, describe = describe, bargain = bargain, offering = offering })
