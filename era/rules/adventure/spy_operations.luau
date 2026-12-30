--!strict
-- What a spy does in a town, how likely he is caught there, and what he tells.
local C = require("../api/catalog")
local G = require("../api/game")
local N = require("../api/numbers")
local State = require("../api/state")
local T = require("../api/text")
local W = require("../api/world")
local Buildings = require("../economy/building_kinds")
local Origins = require("../heroes/hero_origins")
local game, ui, words = W.game, W.ui, T.espionage
local B = C.building
-- How far behind a dwelling of a town its upgrade comes.
local upgraded = C.townDwelling.upgraded1

export type Job = "report" | "resource" | "scroll" | "garrison" | "dwelling" | "sabotage"

-- What a job is about: a resource, a spell or a dwelling. The others need none.
export type Aim = number
local aim = table.freeze({none = 0})

-- The spy of a hero: whether there is one, the town where he serves, counted
-- from 1, whether he guards it, and the day on which he left.
local trained, place = State.hero("espionage.trained"), State.hero("espionage.town") :: State.Saved<W.Hero, C.Saved>
local guards, departed = State.hero("espionage.guards") :: State.Saved<W.Hero, C.Flag>, State.hero("espionage.departed")
-- His successes, and how often he has dared something on one day.
local successes = State.hero("espionage.successes")
local attempts, last = State.hero("espionage.attempts"), State.hero("espionage.lastDay")

local function forget(hero: W.Hero)
    for _, field: State.Saved<W.Hero, C.Saved> in ipairs(
        {trained, place, guards, departed, successes, attempts, last}
    ) do field:set(hero, 0) end
end

-- Days on the way to a town, one to a town of his own side.
local function travel(guarding: boolean): number
    return if guarding then 1 else G.measure("duration", 0, {low = 1})
end

local function waited(hero: W.Hero): number
    return math.max(0, game.day - departed:get(hero))
end

-- The hero whose spy guards a town.
local function guardian(town: W.Town): W.Hero?
    local owner = town.owner
    if not owner then return nil end
    for _, hero in ipairs(owner.heroes) do
        if guards:on(hero) and place:get(hero) == town.id + 1 then return hero end
    end
    return nil
end

local goods = {
    words.wood, words.mercury, words.ore, words.sulfur,
    words.crystal, words.gems, words.gold, words.mithril,
}
local function resource(id: C.Resource): string
    return goods[id + 1]()
end

local function exposure(hero: W.Hero, town: W.Town, tries: number): number
    local score = 5 * town.fort + 16 * math.max(0, tries - 1) - 2 * successes:get(hero)
    local guard = guardian(town)
    if guard and waited(guard) >= travel(true) then score += 30 end
    if Origins.home(hero) == town.faction then score -= 10 end
    for _ = 1, 5 do score += G.roll(1, 21) end
    return math.clamp(score, 1, 100)
end

-- ------------------------------------------------------------ what he does

-- Every job gives the text for the player, its pictures and whether it was a
-- success.

local function steal(hero: W.Hero, town: W.Town, id: C.Resource): (string, {number}, boolean)
    local owner, victim = hero.owner, town.owner
    if not owner or not victim then return words.theftFailed(), {}, false end
    local stock: C.Amount = math.min(math.max(0, victim:resource(id)), 2147483647 - math.max(0, owner:resource(id)))
    local bonus = successes:get(hero) * (if id == C.resource.gold then 100 else 1)
    local amount: C.Amount = math.min(stock, (stock // 10 + bonus) // 2)
    if amount <= 0 then return words.theftFailed(), {}, false end
    victim:take(id, amount)
    owner:give(id, amount)
    return words.theft({amount = amount, resource = resource(id)}), {id, amount}, true
end

-- Whether the guild of a town has a scroll that its heroes can learn from.
local function teaches(town: W.Town, spell: C.Spell): boolean
    for level = 1, 5 do
        for shelf = 1, town:scrolls(level) do
            if town:scroll(level, shelf) == spell and not town:withheld(level, shelf) then return true end
        end
    end
    return false
end

local function copy(hero: W.Hero, _: W.Town, id: C.Spell): (string, {number}, boolean)
    if not hero:giveScroll(id) then return words.scrollFailed(), {}, false end
    return words.copied({spell = G.name("spell", id)}),
        {C.picture.artifact, C.item.spellScroll, C.picture.spell, id}, true
end

local function ambush(hero: W.Hero, town: W.Town, _: Aim): (string, {number}, boolean)
    local slot, target = G.roll(1, 7), nil :: W.Troop?
    for _, troop in ipairs(town.army.troops) do
        if troop.slot == slot then target = troop end
    end
    local creature = if target then game:creature(target.creature) else nil
    local amount = 0
    if target and creature and target.count > 1 then
        amount = G.measure("power", 0, {rank = successes:get(hero), level = math.min(10, creature.tier), high = target.count - 1})
    end
    if not target or amount <= 0 then return words.garrisonFailed(), {}, false end
    local unit = target.creature
    target.count -= amount
    return words.garrisonKilled({count = amount}), {C.picture.monster, unit}, true
end

local function raid(hero: W.Hero, town: W.Town, level: number): (string, {number}, boolean)
    local available = math.max(0, town:recruits(level), town:recruits(level + upgraded))
    local amount = G.measure("growth", 0, {rank = successes:get(hero), level = level + 1, high = available})
    if amount <= 0 then return words.dwellingFailed(), {}, false end
    for dwelling = level, level + upgraded, upgraded do
        town:setRecruits(dwelling, math.max(0, town:recruits(dwelling) - amount))
    end
    return words.dwellingKilled({count = amount, level = level + 1}), {}, true
end

-- A Town Hall, a City Hall and a Capitol each bring a small building along in
-- some towns, which nobody buys.
local function annex(id: C.Building): boolean
    return id >= B.extra3 and id <= B.extra5
end
-- The halls, the market and the hordes, whose next stage has the next number.
local function hasNextStage(id: C.Building): boolean
    return id == B.townHall or id == B.cityHall or id == B.marketplace or id == B.horde or id == B.horde2
end

local function vulnerable(town: W.Town, id: C.Building): boolean
    if not town:built(id) then return false end
    -- Protect forts, taverns, the village hall and Grail. Only remove the
    -- highest level of a guild, hall or upgraded dwelling.
    if Buildings.mageGuild(id) then return id == B.mageGuild5 or not town:built(id + 1) end
    if id == B.tavern or Buildings.fortification(id) or id == B.villageHall or id == B.dockWithBoat
        or id == B.holyGrail or annex(id) then return false end
    if hasNextStage(id) then
        return not town:built(id + 1)
    end
    if Buildings.plainDwelling(id) then return not town:built(id + upgraded) end
    return true
end

local function sabotage(_: W.Hero, town: W.Town, risk: number): (string, {number}, boolean)
    local targets: {number} = {}
    for id = 0, B.last do
        if risk <= 60 and vulnerable(town, id) then table.insert(targets, id) end
    end
    if #targets == 0 then return words.sabotageFailed(), {}, false end
    local target = targets[G.roll(1, #targets)]
    town:demolish(target)
    return words.sabotaged({town = town.name}), {N.buildingPicture(town.faction), target}, true
end

-- ----------------------------------------------------------- what he tells

local function list(names: {string}): string
    return if #names == 0 then words.none() else table.concat(names, ", ")
end

local function treasury(town: W.Town)
    local owner = town.owner
    local text = words.treasury()
    for id = 0, C.resource.mithril do
        text ..= "\n" .. words.funds({amount = if owner then owner:resource(id) else 0, resource = resource(id)})
    end
    ui:message(text)
end

local function guild(town: W.Town)
    if town:scrolls(1) == 0 then return end
    local text = words.mageGuild()
    for level = 1, 5 do
        local names: {string} = {}
        for shelf = 1, town:scrolls(level) do
            local spell = if town:withheld(level, shelf) then nil else game:spell(town:scroll(level, shelf))
            table.insert(names, if spell then spell.name else words.none())
        end
        if #names > 0 then text ..= "\n" .. words.level({level = level}) .. " - " .. table.concat(names, ", ") end
    end
    ui:message(text)
end

local function person(hero: W.Hero?, role: string)
    if not hero then return end
    local skills: {string}, items: {string} = {}, {}
    for id = 0, C.skill.last do
        local rank, skill = hero:skill(id), game:skill(id)
        if rank > 0 and skill then table.insert(skills, (game:rankName(rank) or "") .. " " .. skill.name) end
    end
    for _, piece in ipairs(hero.worn) do table.insert(items, piece.name) end
    local primary = C.primary
    local stats = words.stats({
        attack = hero:rawPrimary(primary.attack), defense = hero:rawPrimary(primary.defense),
        power = hero:rawPrimary(primary.power), knowledge = hero:rawPrimary(primary.knowledge),
    })
    ui:message(words.hero({hero = hero.name, level = hero.level, role = role, stats = stats}))
    ui:message(words.skills({skills = list(skills)}))
    ui:message(words.artifacts({artifacts = list(items)}))
end

local function report(town: W.Town, funds: boolean)
    if funds then treasury(town) else ui:message(words.treasuryFailed()) end
    for id = 0, B.last do
        if town:built(id) and id ~= B.dockWithBoat and not annex(id) then
            ui:message(words.completed({town = town.name}), {N.buildingPicture(town.faction), id})
        end
    end
    guild(town)
    person(town.garrison, words.garrisonHero())
    person(town.visitor, words.visitor())
end

-- --------------------------------------------------------------- the order

-- Whoever dares more than one thing on a day is easier to catch.
local function carryOut(hero: W.Hero, town: W.Town, job: Job, target: Aim)
    local tries = if last:get(hero) == game.day then attempts:get(hero) else 0
    if job ~= "report" then tries = math.min(1000000, tries + 1) end
    local risk = exposure(hero, town, tries)
    local spell = if job == "scroll" and teaches(town, target) then game:spell(target) else nil
    local limit = if job == "report" then 95 elseif spell then 90 - 10 * spell.level else 90
    if risk > limit then
        forget(hero)
        ui:message(words.exposed())
        return
    end
    local text, pictures, success = "", {} :: {number}, true
    if job == "resource" then text, pictures, success = steal(hero, town, target)
    elseif job == "scroll" and spell then text, pictures, success = copy(hero, town, target)
    elseif job == "scroll" then text, success = words.scrollFailed(), false
    elseif job == "garrison" then text, pictures, success = ambush(hero, town, aim.none)
    elseif job == "dwelling" then text, pictures, success = raid(hero, town, target)
    elseif job == "sabotage" then text, pictures, success = sabotage(hero, town, risk) end
    if job ~= "report" then
        attempts:set(hero, tries)
        last:set(hero, game.day)
    end
    if success then successes:set(hero, math.min(1000000, successes:get(hero) + 1)) end
    if job == "report" then report(town, not town.owner or risk <= 80) else ui:message(text, pictures) end
end

return table.freeze({
    aim = aim, trained = trained, place = place, guards = guards, departed = departed, successes = successes,
    forget = forget, travel = travel, waited = waited, guardian = guardian, resource = resource, carryOut = carryOut,
})
