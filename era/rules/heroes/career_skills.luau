--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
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

-- Each game draws the pictures of its class window once.
local function pictures(e: E.Configuring, _: E.ConfiguringResult)
    if e.loading then return end
    local rules = W.game.rules
    rules.classPicture = G.roll(1, 10)
    rules.classFrame = G.roll(1, 6)
end

local function relics(_e: E.MapOptions, r: E.MapOptionsResult)
    for _, item in ipairs({C.item.magicWand, C.item.goldTowerArrow, C.item.monstersPower}) do
        if r.artifacts[item] < 0 then r.artifacts[item] = 0 end
    end
end

local function machines(e: E.Creature, r: E.CreatureResult)
    if e.id == C.creature.ballista then
        -- Class artillery resolves its own bonuses during the hit.
        r.combat.critical = "disabled"
        r.attack = 6
        r.minDamage = 3
        r.maxDamage = 5
    elseif e.id == C.creature.firstAidTent or e.id == C.creature.ammoCart then
        r.hitPoints = 150
        r.cost[C.resource.gold] = 1000
    end
end

-- Slot zero keeps the hero's usual undead creature.
local undead = {C.creature.walkingDead, C.creature.wight, C.creature.vampire, C.creature.lich, C.creature.blackKnight}
local rates = {80, 55, 30, 25, 15}
local function canRaise(rank: number, index: number): boolean
    return index >= 1 and index <= #undead and rank >= math.min(5, index + 2)
end

local function necromancy(e: E.HeroCommand, r: E.HeroCommandResult)
    if e.view ~= "details" or e.skill ~= skill.necromancy or not e.interactive
        or e.mastery == 0 or not A.enabled(A.UndeadChoices) then return end
    local text = T.advanced_classes.training
    if e.phase == "start" then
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
    r.choices[0].label = text.usualUndead({creature = G.name("units", e.value)})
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

local function levelBonus(e: E.SkillRules, r: E.SkillRulesResult)
    if e.ability == specialty.secondary and e.subject == skill.estates then
        -- Estates keeps its five percent growth, with the increase
        -- rounded to whole gold before the hero receives it.
        r.specialtyAmount = e.base + math.modf(e.base * e.level * 5 / 100)
    elseif e.ability == specialty.spell and e.targetLevel >= 0 then
        -- Level-scaled spells grant three percent per level at every tier.
        -- The original integer product precedes the floating-point rate.
        local product = (e.base * e.level + 2147483648) % 4294967296 - 2147483648
        r.specialtyAmount = math.ceil(product * 0.03)
    end
end

local function rules(e: E.SkillRules, r: E.SkillRulesResult)
    if e.phase == "specialty" then
        levelBonus(e, r)
        return
    end
    if e.phase ~= "rates" then return end
    local n = e.rank
    for id = 0, #r.skill - 1 do r.skill[id] = rankValue(id, n) end
    if n > 3 then r.grade = rankName[n] end
    r.specialist = specialtyRate
    r.aim = math.max(0, n - 2)
    r.unity = r.aim
    r.manaPercent = manaPercent[n]
    -- Losing the cart takes away travel supplies. The hero keeps the
    -- workshop's mana training at the same grade.
    if n == 0 then
        r.movementSource.upgrade = 3
        r.movementSource.machine = "cart"
        r.manaSource.upgrade = 3
        r.manaSource.machine = "none"
    end
    r.movementSupplies = if n <= 3 then 100 * n else 0
    r.manaSupplies = manaSupply[n] or 0
    r.minLand = if n == 5 then 1900 elseif n == 4 then 1700 else 0
    r.deploy = A.enabled(A.Deployment)
    r.clearPlacement = n > 0 and not r.deploy
    r.raiseOther = A.enabled(A.UndeadChoices)
    -- Double the Soul Prison contribution before halving the sum.
    r.extraGrail = 20
    r.raisePercent = 50
    -- An elemental orb adds 25% instead of its usual 50%.
    r.extraOrb = -25
    r.usual = C.creature.skeleton
    r.raiseItem = C.item.cloakOfTheUndeadKing
    r.alternate = if n == 1 then C.creature.zombie elseif n == 2 then C.creature.wight else C.creature.lich
    for i, unit in ipairs(undead) do
        if canRaise(n, i) then
            r.undead[i] = unit
            r.raiseRate[i] = rates[i]
        end
    end
    r.teach = if n == 5 then 5 elseif n > 0 then math.min(4, n + 1) else 0
    r.learn = if n > 0 then math.min(5, n + 1) else 0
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

local function terrain(e: E.TerrainCost, r: E.TerrainCostResult)
    if e.level >= 0 and e.mastery >= 3 and e.ability == specialty.secondary
        and e.subject == skill.pathfinding and A.oneOf(e.surface, {3, 4, 5, 7}) then
        r.cost[3] = math.max(1, 95 - e.level // 2)
    end
end

-- Nobility occupies the Navigation slot. Sailing uses the base distance,
-- before bonuses from lighthouses and equipment.
local function navigation(_e: E.Navigation, r: E.NavigationResult)
    r.seaPercent = 0
    r.specialtyPercent = 0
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
    pictures = pictures, relics = relics, machines = machines, necromancy = necromancy, rules = rules,
    meeting = meeting, maxMana = maxMana, nightMana = nightMana, dailyMana = dailyMana, firstMorning = firstMorning, morning = morning,
    terrain = terrain, navigation = navigation,
    diplomacyScan = diplomacyScan, disposition = disposition,
})
