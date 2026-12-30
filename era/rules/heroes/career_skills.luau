--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local State = require("../api/state")
local W = require("../api/world")
local A = require("./career_basics")
local Careers = require("./careers")
local specialty = require("./hero_armies").specialty
local skill, item = C.skill, C.item

local rankName = {[0] = "", "Basic", "Advanced", "Expert", "Master", "Grandmaster"}

type Curve = {name: string, value: {number}, effect: string}
local function curve(name: string, value: {number}, effect: string): Curve
    return {name = name, value = value, effect = effect}
end

-- Values run from Basic to Grandmaster. School specialties apply in combat.
local curves: {Curve} = {
    [skill.pathfinding] = curve("Pathfinding", {25, 60, 75, 75, 75}, "Reduces terrain penalties and raises first-round speed."),
    [skill.archery] = curve("Archery", {10, 25, 50, 65, 75}, "Increases ranged damage."),
    [skill.logistics] = curve("Logistics", {15, 20, 25, 30, 35}, "Increases movement over land."),
    [skill.scouting] = curve("Scouting", {1, 2, 3, 4, 5}, "Extends sight and improves the chance to discover hidden rewards."),
    [skill.diplomacy] = curve("Diplomacy", {20, 24, 28, 32, 35}, "May attract recruits after a battle."),
    [skill.navigation] = curve("Nobility", {20, 30, 40, 80, 100}, "Improves travel at sea, recruitment in towns and chest rewards."),
    [skill.leadership] = curve("Leadership", {1, 2, 3, 4, 5}, "Improves morale. High ranks unite more factions."),
    [skill.wisdom] = curve("Wisdom", {3, 4, 5, 5, 5}, "Allows study of higher-level spells."),
    [skill.mysticism] = curve("Mysticism", {5, 10, 15, 20, 25}, "Restores flat mana plus a share of maximum mana."),
    [skill.luck] = curve("Luck", {1, 2, 3, 4, 5}, "Improves luck and the damage of lucky blows."),
    [skill.ballistics] = curve("Ballistics", {50, 75, 100, 150, 200}, "Improves siege engines and accuracy."),
    [skill.eagleEye] = curve("Eagle Eye", {50, 65, 75, 85, 100}, "Learns opposing spells and powers magic artillery."),
    [skill.necromancy] = curve("Necromancy", {10, 20, 30, 40, 50}, "Raises fallen troops. The final percentage including equipment is halved."),
    [skill.estates] = curve("Estates", {250, 500, 750, 1000, 2000}, "Provides daily gold and a chance for resources after battle."),
    [skill.fireMagic] = curve("Fire Magic", {}, "Improves Fire spells. High mastery adds battlefield effects."),
    [skill.airMagic] = curve("Air Magic", {}, "Improves Air spells. High mastery adds battlefield effects."),
    [skill.waterMagic] = curve("Water Magic", {}, "Improves Water spells. High mastery adds battlefield effects."),
    [skill.earthMagic] = curve("Earth Magic", {}, "Improves Earth spells. High mastery adds battlefield effects."),
    [skill.scholar] = curve("Scholar", {3, 4, 5, 7, 10}, "Teaches spells and shares mana between heroes."),
    [skill.tactics] = curve("Warfare", {1, 1, 2, 3, 4}, "Improves troop positioning and battle statistics."),
    [skill.artillery] = curve("Artillery", {50, 100, 150, 250, 500}, "Improves the ballista."),
    [skill.learning] = curve("Learning", {20, 30, 40, 60, 75}, "Increases experience and can grant extra lessons at training sites."),
    [skill.offence] = curve("Offense", {10, 20, 30, 35, 40}, "Increases melee damage."),
    [skill.armorer] = curve("Armorer", {5, 10, 15, 20, 25}, "Reduces physical damage."),
    [skill.intelligence] = curve("Intelligence", {25, 50, 75, 100, 125}, "Increases maximum mana."),
    [skill.sorcery] = curve("Sorcery", {10, 20, 30, 40, 50}, "Improves spell damage."),
    [skill.resistance] = curve("Resistance", {10, 15, 20, 25, 30}, "Improves resistance to hostile magic."),
    [skill.firstAid] = curve("First Aid", {30, 50, 75, 150, 250}, "Improves tent healing and rescues survivors after battle."),
}

local function rankValue(id: number, rank: number): number
    if rank <= 0 then return 0 end
    return curves[id].value[math.min(5, rank)] or 0
end

local machineSkills = {skill.ballistics, skill.artillery, skill.firstAid}
local function warfareSkill(id: number): boolean
    return A.oneOf(id, machineSkills)
end

-- When Warfare joins the three machine skills, Artillery carries their
-- career weight and saved promotion regardless of the visible icon.
local function careerSkill(id: number, joined: boolean): number
    return if joined and warfareSkill(id) then skill.artillery else id
end

local function lessonName(id: number): string
    if G.enabled("warfare") then
        if warfareSkill(id) then return "Warfare" end
        if id == skill.tactics then return "Tactics" end
    end
    return curves[id].name
end

local function machines(_: E.Configuring, _r: E.ConfiguringResult)
    local ballista = W.game:machine(C.creature.ballista)
    if ballista then
        ballista.attack = 6
        ballista.minDamage = 3
        ballista.maxDamage = 5
    end
    for _, id in ipairs({C.creature.firstAidTent, C.creature.ammoCart}) do
        local machine = W.game:machine(id)
        if machine then
            machine.health = 150
            machine:setCost(C.resource.gold, 1000)
        end
    end
end

-- Class artillery resolves its own bonuses during the hit.
local function artillery(e: E.Creature, r: E.CreatureResult)
    if e.id == C.creature.ballista then r.combat.critical = "disabled" end
end

-- Slot zero keeps the hero's usual undead creature.
local undead = {C.creature.walkingDead, C.creature.wight, C.creature.vampire, C.creature.lich, C.creature.blackKnight}
local rates = {80, 55, 30, 25, 15}
local function canRaise(rank: number, index: number): boolean
    return index >= 1 and index <= #undead and rank >= math.min(5, index + 2)
end

-- The choice of a hero, 0 without one. A rank that is lost takes it along.
local function chosenUndead(hero: W.Hero): number
    local index = Careers.undead:get(hero)
    return if A.enabled(A.UndeadChoices) and canRaise(hero:rank(skill.necromancy), index) then index else 0
end

local function usualUndead(hero: W.Hero): number
    if not hero:wears(item.cloakOfTheUndeadKing) then return C.creature.skeleton end
    local rank = hero:rank(skill.necromancy)
    return if rank == 1 then C.creature.zombie elseif rank == 2 then C.creature.wight else C.creature.lich
end

local function raised(e: E.HeroNumber, r: E.HeroNumberResult)
    local index = chosenUndead(assert(e.hero))
    if index > 0 then r.value = undead[index] end
end

-- The sum of skill and equipment is halved, and stronger undead are fewer.
local function raising(e: E.HeroNumber, r: E.HeroNumberResult)
    local hero = assert(e.hero)
    local index = chosenUndead(hero)
    if index > 0 and undead[index] ~= usualUndead(hero) then r.value = r.value * rates[index] // 100 end
    r.value //= 2
end

local function necromancy(e: E.HeroCommand, r: E.HeroCommandResult)
    if e.view ~= "details" or e.skill ~= skill.necromancy or not e.interactive
        or e.mastery == 0 or not A.enabled(A.UndeadChoices) then return end
    local hero = assert(W.game:hero(e.hero))
    local text = T.advanced_classes.training
    if e.phase == "start" then
        if chosenUndead(hero) == 0 then Careers.undead:set(hero, 0) end
        r.action = "choose"
        r.prompt = text.chooseUndead()
    elseif e.phase == "input" and e.amount >= 1 and e.amount <= 6 then
        r.action = "preference"
        if canRaise(e.mastery, e.amount - 1) then r.amount = e.amount - 1 end
    else
        return
    end
    r.count = 7
    r.cancel = 6
    r.choices[0].label = text.usualUndead({creature = G.name("units", usualUndead(hero))})
    for index, unit in ipairs(undead) do
        local name = G.name("units", unit)
        r.choices[index].label = if canRaise(e.mastery, index)
            then text.raiseUndead({creature = name, rate = rates[index]})
            else text.lockedUndead({creature = name, rate = rates[index], rank = rankName[math.min(5, index + 2)]})
    end
    r.choices[6].label = "Cancel"
end

-- Percent a specialty adds to its skill per hero level.
local specialtyRate = 3
local manaPercent = {[0] = 0, 5, 6, 7, 8, 10}
local manaSupply = {[0] = 0, 2, 5, 20}

local function levelBonus(e: E.HeroNumber, r: E.HeroNumberResult)
    local hero = assert(e.hero)
    if hero.specialty == specialty.secondary and hero.specialtySubject == skill.estates then
        -- Estates keeps its five percent growth, with the increase
        -- rounded to whole gold before the hero receives it.
        r.value = e.base + math.modf(e.base * hero.level * 5 / 100)
    elseif hero.specialty == specialty.spell then
        -- Level-scaled spells grant three percent per level at every tier.
        -- The original integer product precedes the floating-point rate.
        local product = (e.base * hero.level + 2147483648) % 4294967296 - 2147483648
        r.value = math.ceil(product * 0.03)
    end
end

-- The ranks give their numbers once the map is complete. Its heroes begin the
-- first day with the movement of the original game.
local function installRates()
    local rules = W.game.rules
    for id = 0, 27 do
        for rank = 1, 5 do rules:skillPower(id, rank, 100 * rankValue(id, rank)) end
    end
    rules.skillSpecialty = specialtyRate
    rules.grailNecromancy = 40 -- Halved with the rest.
    rules.orbPower = 25
    rules.tacticsPhase = A.enabled(A.Deployment)
end
-- Each game draws the pictures of its class window once.
local picture, frame = State.game("advanced_classes.picture"), State.game("advanced_classes.frame")
local function skillRates(_: E.MapPrepared, _r: E.MapPreparedResult)
    installRates()
    picture:set(G.roll(1, 10))
    frame:set(G.roll(1, 6))
end
local function loadedRates(_: E.Ready, _r: E.ReadyResult) installRates() end

-- High Pathfinding makes up for slow troops, and a cart that the hero has
-- improved carries supplies.
local cart = 3
local function march(e: E.HeroNumber, r: E.HeroNumberResult)
    local hero = assert(e.hero)
    local rank = hero:rank(skill.pathfinding)
    r.value = math.max(r.value, if rank == 5 then 1900 elseif rank == 4 then 1700 else 0)
    if hero:machines(C.creature.ammoCart) > 0 then r.value += 100 * math.clamp(Careers.machine[cart]:get(hero), 0, 3) end
end

-- Master and Grandmaster shoot farther and unite more factions.
local function mastered(hero: W.Hero, id: number): number
    return math.max(0, hero:rank(id) - 2)
end
local function longRange(e: E.HeroNumber, r: E.HeroNumberResult)
    r.value += mastered(assert(e.hero), skill.ballistics)
end
local function factions(e: E.HeroNumber, r: E.HeroNumberResult)
    local less = mastered(assert(e.hero), skill.leadership)
    if less > 0 and r.value > 0 then r.value = math.max(1, r.value - less) end
end

local function teaching(e: E.HeroNumber, r: E.HeroNumberResult)
    local rank = assert(e.hero):rank(skill.scholar)
    r.value = if rank == 5 then 5 elseif rank > 0 then math.min(4, rank + 1) else 0
end

local function specialist(hero: W.Hero, id: number): boolean
    return hero.specialty == specialty.secondary and hero.specialtySubject == id
end

-- The two Scholars share the better rank. Both specialties contribute,
-- even when only one hero needs mana. A full pair still spends this day.
local function meeting(e: E.HeroesMeet, _: E.HeroesMeetResult)
    local hero, other = assert(e.hero), assert(e.other)
    if hero.owner ~= other.owner or not assert(W.game.current).human then return end
    local first, second = hero, other
    if other.id < hero.id then first, second = other, hero end
    local last = Careers.shared[second.id]
    if last:get(first) == W.game.day then return end
    local function strength(who: W.Hero): number
        return rankValue(skill.scholar, who:rank(skill.scholar))
    end
    local amount = math.max(strength(hero), strength(other))
    if amount == 0 then return end
    for _, who in ipairs({hero, other}) do
        if specialist(who, skill.scholar) then amount += 1 + who.level // 5 end
    end
    last:set(first, W.game.day)
    for _, who in ipairs({hero, other}) do
        who.mana += math.clamp(amount, 0, math.max(0, math.min(32767, who.maxMana) - who.mana))
    end
end

-- Ordinary regeneration happens before the guild refill. A mystic counts
-- on nothing else, not even a Wizard's Well.
local function ordinaryMana(hero: W.Hero): number
    local mana = if hero:skill(skill.mysticism) == 0 or specialist(hero, skill.mysticism) then 1 else 0
    if hero:wears(item.charmOfMana) then mana += 1 end
    if hero:wears(item.talismanOfMana) then mana += 2 end
    if hero:wears(item.mysticOrbOfMana) then mana += 3 end
    return mana
end

-- The supplement comes after the guild refill. It keeps the workshop's
-- training even without an ammo cart.
local function extraMana(hero: W.Hero): number
    local rank, limit = hero:rank(skill.mysticism), hero.maxMana
    local training = math.clamp(Careers.machine[3]:get(hero), 0, 3)
    local mana = 1 + rankValue(skill.mysticism, rank) + A.percent(limit, manaPercent[rank]) + (manaSupply[training] or 0)
    if hero:equipped(item.charmOfMana) > 0 then mana += 3 end
    if hero:equipped(item.talismanOfMana) > 0 then mana += 4 end
    if hero:equipped(item.mysticOrbOfMana) > 0 then mana += 5 end
    if hero:equipped(item.wizardsWell) > 0 then mana += 200 + limit // 5 end
    if specialist(hero, skill.mysticism) then mana += hero.level // 2 end
    if rank > 0 then mana += 1 end
    return mana
end

local function nightMana(e: E.HeroNumber, r: E.HeroNumberResult)
    r.value = ordinaryMana(assert(e.hero))
end

local function maxMana(e: E.HeroNumber, r: E.HeroNumberResult)
    local hero = assert(e.hero)
    -- Round the Intelligence specialty to a whole percent first.
    local bonus = rankValue(skill.intelligence, hero:rank(skill.intelligence))
    if specialist(hero, skill.intelligence) then bonus += hero.level * specialtyRate * bonus // 100 end
    r.value = A.percent(hero:primary(3) * 10, 100 + bonus)
end

local function dailyMana(hero: W.Hero): number
    return A.amount(extraMana(hero) + ordinaryMana(hero), 1000000)
end

local function refill()
    for _, hero in ipairs(W.game.heroes) do
        if hero.owner then
            hero.mana = math.max(hero.mana, math.min(32767, hero.maxMana, hero.mana + extraMana(hero)))
        end
    end
end

-- A day may start with extra mana. The first day prepares the heroes, so
-- they rest after everything else. Later mornings begin with the rest.
local function firstMorning(_: E.DayStarted, _r: E.DayStartedResult)
    if W.game.day == 1 then refill() end
end

local function morning(_: E.DayStarted, _r: E.DayStartedResult)
    if W.game.day > 1 then refill() end
end

-- An expert who specializes in Pathfinding feels snow, swamp, rough ground
-- and lava less than others.
local function terrain(e: E.HeroNumber, r: E.HeroNumberResult)
    local hero = e.hero
    if not hero or e.amount < 3 or hero:skill(skill.pathfinding) < 3 or hero.specialty ~= specialty.secondary
        or hero.specialtySubject ~= skill.pathfinding then return end
    if A.oneOf(e.id, {3, 4, 5, 7}) then r.value = math.max(1, 95 - hero.level // 2) end
end

-- Nobility occupies the Navigation slot. Sailing uses the base distance,
-- before bonuses from lighthouses and equipment.
local function navigation(_: E.HeroNumber, r: E.HeroNumberResult)
    r.value = 0
end

local function diplomacyScan(e: E.MapScan, r: E.MapScanResult)
    if e.stage == "diplomacy" and not A.enabled(A.ClassicDiplomacy) then
        r.count = 1
        r.kinds[0] = 54
    end
end

local function disposition(e: E.MapSite, r: E.MapSiteResult)
    if e.stage == "diplomacy" and e.monster.mood ~= 0 and not A.enabled(A.ClassicDiplomacy) then
        r.action = "mood"
        r.mood = 10
    end
end

return table.freeze({
    rankName = rankName, curves = curves, rankValue = rankValue,
    machineSkills = machineSkills, warfareSkill = warfareSkill, careerSkill = careerSkill, lessonName = lessonName,
    machines = machines, artillery = artillery, necromancy = necromancy,
    skillRates = skillRates, loadedRates = loadedRates, levelBonus = levelBonus, march = march, longRange = longRange,
    factions = factions, teaching = teaching, raised = raised, raising = raising,
    meeting = meeting, maxMana = maxMana, nightMana = nightMana, dailyMana = dailyMana, firstMorning = firstMorning, morning = morning,
    terrain = terrain, navigation = navigation,
    diplomacyScan = diplomacyScan, disposition = disposition,
})
