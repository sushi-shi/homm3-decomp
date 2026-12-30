--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local N = require("../api/numbers")
local W = require("../api/world")
local Guard = require("./guard_helpers")
local visitor = require("./guard_leaders").visitor
local game, ui = W.game, W.ui

-- One difficulty measure prices both experience and the chance of extra
-- treasure. Alternative ranks and leader rates never stack.
local challenges = {
    {key = "neutral_growth", points = 6}, {key = "double_neutrals", points = 10},
    {key = "higher_tiers", points = 4}, {key = "guard_growth", points = 8},
    {key = "mixed_neutrals", points = 5}, {key = "relentless_bands", points = 3},
    {key = "hardened_guards", points = 12}, {key = "guard_enchantments", points = 7},
    {key = "guard_talents", points = 10}, {key = "guard_champions", points = 5},
}
local function challenge(): number
    local points = 10
    for _, setting in ipairs(challenges) do
        if G.enabled(setting.key) then points += setting.points end
    end
    points += if G.enabled("led_neutrals") then 10 elseif G.enabled("wandering_leaders") then 3 else 0
    points += if G.enabled("veteran_guards") then 20 elseif G.enabled("neutral_training") then 7 else 0
    return math.min(100, points)
end

local function experience(e: E.VictoryExperience, r: E.VictoryExperienceResult)
    if e.worked or not e.attacker or e.foe or e.base <= 0 then return end
    r.value = G.measure("reward", e.base, {level = challenge(), high = 2147483647 - math.max(0, e.hero.experience)})
end

local picture = C.picture

-- What guards leave behind, and the trophy of a Commander, by the roll for it.
-- Several rolls in a row can mean the same, each name is the first of them.
--
--                0        1        2        3       4          5  6  7      8
--     treasure   resource .        .        skill   experience .  .  spell  artifact
--     trophy     resource .        skill    experience .
type Treasure = number
local treasure = table.freeze({resource = 0, skill = 3, experience = 4, lastExperience = 6, spell = 7, artifact = 8})
type Trophy = number
local trophy = table.freeze({resource = 0, skill = 2, experience = 3, lastExperience = 4})

-- Any spell of a level the hero understands and does not know yet.
local function lesson(hero: W.Hero): C.Spell?
    local choices: {C.Spell} = {}
    for id = 0, C.spell.lastCombatSpell do
        local spell = game:spell(id)
        if spell and not spell.banned and spell.level >= 1 and spell.level <= math.min(4, hero:skill(C.skill.wisdom) + 2)
            and not hero:knows(id) then table.insert(choices, id) end
    end
    return if #choices > 0 then choices[G.roll(1, #choices)] else nil
end

local function reward(hero: W.Hero, owner: W.Player, commander: boolean)
    local chance = if commander then 0 else G.measure("chance", 0, {of = "guard_rewards", level = challenge()})
    if not commander and not Guard.drawChance(chance, 100) then return end
    local text = if commander then T.guard_champions.trophy({hero = hero.name}) else T.guard_rewards.reward({hero = hero.name})
    local level = hero.level
    local kind: Treasure = G.roll(treasure.resource, if commander then trophy.lastExperience
        elseif chance >= 7500 then treasure.artifact elseif chance >= 6000 then treasure.spell
        else treasure.lastExperience)
    local skill: Treasure = if commander then trophy.skill else treasure.skill
    if kind < skill then
        local base = 1 + level // (if commander then 5 else 8)
        local id = G.roll(C.resource.wood, C.resource.gold)
        local amount: C.Amount = if id == C.resource.gold
            then base * (if commander then 750 else 500) + G.roll(100, 1500)
            else base + G.roll(0, if commander then 4 else 2)
        amount = math.min(amount, 2147483647 - math.max(0, owner:resource(id)))
        if amount <= 0 then return end
        owner:give(id, amount)
        ui:message(text, {id, amount})
    elseif kind == skill then
        local stat = G.roll(C.primary.attack, C.primary.knowledge)
        if hero:primaryRoom(stat) < 1 then return end
        ui:message(text, {N.statPicture(stat), 1})
        hero:improve(stat, 1)
    elseif kind == treasure.spell and hero.book then
        local spell = lesson(hero)
        if not spell then return end
        ui:message(text, {picture.spell, spell})
        hero:teach(spell)
    elseif kind == treasure.artifact then
        local artifact = game:drawArtifact(if G.roll(1, 3) == 1 then C.quality.minor else C.quality.treasure)
        if not artifact then return end
        ui:message(text, {picture.artifact, artifact})
        hero:equip(artifact)
    else
        local scale = if level >= 50 then 16 elseif level >= 40 then 4 elseif level >= 30 then 2 else 1
        local amount = if commander then 3000 + math.min(15000000, hero.experience) * 3 // 100
            else math.min(15000000, level * 300 * scale)
        amount = math.min(amount, 2147483647 - hero.experience)
        ui:message(text, {picture.experience, amount})
        hero:addExperience(amount, false)
    end
end

-- First the trophy of a visiting Commander, then the general reward.
local function prize(e: E.HeroFought, _: E.HeroFoughtResult)
    local hero = e.hero
    local owner = hero.owner
    if not e.won or hero.guest or e.side ~= C.side.attacker or not owner or not owner.human or not e.human
        or e.opponent or e.enemy then return end
    if visitor:get() > 0 then
        visitor:set(0)
        reward(hero, owner, true)
    end
    if G.enabled("guard_rewards") and hero.owner == owner then reward(hero, owner, false) end
end

return table.freeze({experience = experience, prize = prize})
