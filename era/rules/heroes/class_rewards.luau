--!strict
-- What a hero of the advanced classes finds, saves and learns when a fight is
-- over: recruits and estates, the wounded, the officer's earnings, gifts of
-- worn collections, new machines and the goblins' loot.
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local A = require("./class_traits")
local D = require("./class_adventure")
local M = require("./class_machines")
local Careers = require("./careers")
local Commanders = require("./commanders")
local Facts = require("./class_facts")
local Field = require("./class_field")
local Scout = require("./class_scouting")
local Records = require("./class_records")
local text, gold, picture = T.advanced_classes.adventure, C.resource.gold, C.picture
local game = W.game

-- What the goblins bring, by the highest draw for it.
export type Loot = number
local loot = table.freeze({
    first = 0, gold = 3, supplies = 7, recruits = 10, experience = 13, artifact = 14, spell = 15, lesson = 16,
})

local maximum = 2147483647
local materials = {"wood", "mercury", "ore", "sulfur", "crystal", "gems"}

-- Add to one of the sums that a hero keeps.
local function count(name: string, hero: W.Hero, amount: number)
    local field = Careers.one(name)
    field:set(hero, math.min(maximum, field:get(hero) + amount))
end

-- A person sees it with a picture, also of a hero of the computer's turn.
local function tell(hero: W.Hero, words: string, pictures: {number})
    if hero.owner and hero.owner.present then hero.owner:message(words, pictures) end
end

local function pay(owner: W.Player, resource: C.Resource, amount: number)
    owner:give(resource, math.min(amount, maximum - owner:resource(resource)))
end

local function attract(hero: W.Hero, h: Records.Adventurer, owner: W.Player)
    if h.career.skills[C.skill.diplomacy] == 0 then return end
    local terms = D.appeal(h)
    if not A.chance(terms.probability) then return end
    local eligible: {W.Troop} = {}
    for _, troop in ipairs(hero.army.troops) do
        local kind = game:creature(troop.creature)
        if kind and kind.bandHigh > 0 and troop.count >= 2 then table.insert(eligible, troop) end
    end
    if #eligible == 0 then return end
    local troop = eligible[G.roll(1, #eligible)]
    local kind = assert(game:creature(troop.creature))
    local number, level = math.clamp(A.percent(troop.count, 2 + G.roll(0, terms.extra)), 1, 1000), kind.tier - 1
    if level <= 4 and number <= 1 then number = G.roll(2, 4) end
    if level <= 3 and number <= 2 then number = G.roll(3, 6) end
    if level <= 1 and number <= 5 then number = G.roll(5, 10) end
    if number > maximum - troop.count then return end

    local material: C.Resource = 0
    for id = 0, 5 do
        if kind:cost(id) > 0 then material = id end
    end
    local units = kind:cost(material) * number * terms.rate // 100
    -- The base gold price rounds down before the diplomatic discount.
    local price = math.max(1, kind:cost(gold) * number * D.diplomacyPrice() // 100 * terms.rate // 100)
    if units > maximum or price > maximum then return end
    local offer = if units > 0 then text.hireWithSupplies({
            count = number, troops = kind.plural, gold = price, amount = units, resource = materials[material + 1],
        }) else text.hireForGold({count = number, troops = kind.plural, gold = price})
    if owner.human and not owner:ask(offer, {picture.monster, kind.id}) then return end
    if price > owner:resource(gold) or units > owner:resource(material) then
        if not owner.present then return end
        owner:message(text.recruitsGift(), {gold, 1500})
        pay(owner, gold, 1500)
        return
    end
    owner:take(gold, price)
    if units > 0 then owner:take(material, units) end
    troop.count += number
    W.ui:refresh()
end

local function estates(hero: W.Hero, h: Records.Adventurer, owner: W.Player)
    local rank = h.career.skills[C.skill.estates]
    if rank == 0 then return end
    local good = G.roll(0, 9)
    if good >= 8 then return end
    if good == 7 then good = gold end
    if G.enabled("mithril") and A.chance(4) then good = C.resource.mithril end
    local bonus, amount = h.level // 10 + math.max(0, rank - 2), 1
    if good == gold then
        amount = bonus * 250 + G.roll(0, if rank == 1 then 300 elseif rank == 2 then 400 else 250)
        count("estateGold", hero, amount)
    elseif good < gold then
        amount = bonus + (if rank == 1 then 1 else G.roll(if rank == 2 then 1 else 0, 2))
    end
    pay(owner, good, amount)
    if game.current == owner then tell(hero, text.estates({hero = hero.name}), {good, amount}) end
end

local function relief(h: Records.Adventurer, plan: Records.Engineering, rank: C.Mastery): number
    local factor = 1 + rank
    if h.worn[C.item.ammoCart] then factor += 1 end
    if h.specialty == C.skill.firstAid then factor += 1 end
    local pool = A.percent((G.roll(5, 40) + 2 * h.level) * factor, M.output(h, plan).efficiency)
    return if plan.levels[7] == 3 then 2 * pool else pool
end

-- The tent and a Druid look after the wounded, each of them after one stack.
local function rescue(e: E.HeroFought, h: Records.Adventurer, plan: Records.Engineering)
    local hero, rank, tent = e.hero, h.career.skills[C.skill.firstAid], 0
    if h.worn[C.item.firstAidTent] and rank > 0 then
        tent = if h.specialty == C.skill.firstAid and h.level >= 20 then 2 else 1
    end
    for i = 1, tent + (if h.career.path == A.path.druid then 1 else 0) do
        local pool = relief(h, plan, if i <= tent then rank else math.max(rank, 3))
        local first = G.roll(0, 6)
        local places: {[number]: W.Troop} = {}
        for _, troop in ipairs(hero.army.troops) do places[troop.slot - 1] = troop end
        for offset = 0, 6 do
            local slot = (first + offset) % 7
            local troop, before = places[slot], e.army[slot]
            local kind = if troop then game:creature(troop.creature) else nil
            if not troop or not kind or before.unit ~= troop.creature then continue end
            local lost = before.count - troop.count
            if lost <= 0 or kind.health <= 0 or kind.health > pool then continue end
            local saved = math.min(lost, pool // kind.health)
            troop.count += saved
            local args = {hero = hero.name, count = saved, troops = kind.plural}
            tell(hero, if i <= tent then text.firstAidRescue(args) else text.druidRescue(args), {picture.monster, kind.id})
            break
        end
    end
end

local function treatment(hero: W.Hero, h: Records.Adventurer, plan: Records.Engineering, owner: W.Player)
    local rank, healed = plan.levels[8], M.healed:get(hero)
    if not owner.present or rank == 0 or not h.worn[C.item.firstAidTent] or healed == 0 then return end
    local amount = A.amount(healed * M.gradeValue(rank, 1, 3, 5))
    pay(owner, gold, amount)
    count("treatmentGold", hero, amount)
    tell(hero, text.treatmentEarnings(), {picture.smallGold, amount})
end

-- The gold of a Brute and the lessons of a Paladin. The field of the battle
-- is gone when the hero comes back, so the officer leaves them with the hero.
local earnedGold, earnedExperience = Careers.one("fieldGold"), Careers.one("fieldExperience")
local function collect(e: E.BattleEnded, _: E.BattleEndedResult)
    for side = 0, 1 do
        local hero, chief = e.battle:hero(side), Commanders.stack(e.battle, side)
        local alive = chief ~= nil and chief.alive
        if hero and not hero.guest then
            earnedGold:set(hero, if alive then Field.kept.gold:get(side) else 0)
            earnedExperience:set(hero, if alive then Field.kept.experience:get(side) else 0)
        end
    end
end

local function earnings(hero: W.Hero)
    local coins, lessons = earnedGold:get(hero), earnedExperience:get(hero)
    earnedGold:set(hero, 0)
    earnedExperience:set(hero, 0)
    local owner = hero.owner or game.current
    if coins > 0 and owner then
        tell(hero, T.advanced_classes.battle.bruteGold({gold = coins}), {})
        pay(owner, gold, coins)
        count("bruteGold", hero, coins)
    end
    if lessons > 0 then
        tell(hero, T.advanced_classes.battle.paladinExperience({experience = lessons}), {})
        hero:addExperience(lessons, false)
    end
end

local relics = Careers.one("relics")
local function findRegalia(hero: W.Hero, h: Records.Adventurer)
    if h.level < 20 or not h.human then return end
    local fortune = A.count(A.sets.Fortune, h.worn) >= 4
    for i = 0, 2 do
        local path = bit32.lshift(1, i)
        local own = h.career.path == path and h.career.level >= 4
        if not own and not fortune then continue end
        local chance = 2
        if own and h.career.level == 5 then chance += 1 end
        if h.worn[C.item.cardsOfProphecy] then chance += 1 end
        -- Only the first missing piece of each eligible set gets a roll.
        for _, id in ipairs(A.regalia[i]) do
            local bit = bit32.lshift(1, id - C.item.blankHelmet)
            if bit32.btest(relics:get(hero), bit) then continue end
            if not A.chance(chance) then break end
            if hero:stow(id) then
                relics:set(hero, bit32.bor(relics:get(hero), bit))
                tell(hero, text.regalia({path = A.pathName[path]}), {picture.artifact, id})
            end
            return
        end
    end
end

-- Both surviving bearers of a Horn of Plenty get a draw. The attacking hero
-- opens the tomes with the level that the fight has brought.
local function spoils(e: E.HeroFought)
    local hero, owner = e.hero, assert(e.hero.owner)
    if e.human then
        local h = Facts.leader(hero)
        if e.won and h.worn[C.item.ringOfTheMagi] and Careers.ringWins:get(hero) < h.level then count("ringWins", hero, 1) end
        if h.worn[C.item.cornucopia] then
            local n, good = h.level // 10 + 1, G.roll(0, gold)
            local amount = if good < gold then n + G.roll(0, 3) else n * 500 + 1000 + G.roll(0, 1500)
            pay(owner, good, amount)
            if h.human then tell(hero, text.cornucopia({hero = hero.name}), {good, amount}) end
        end
    end
    if e.side ~= 0 then return end
    if e.human then
        local h = Facts.leader(hero)
        if A.count(A.sets.Tomes, h.worn) == 4 then
            local amount = 1000 + 5 * (math.min(hero.experience, 15000000) // 500)
            tell(hero, text.elementalTomes(), {picture.experience, amount})
            hero:addExperience(amount, false)
        end
        if A.count(A.sets.Battle, h.worn) == 5 and A.chance(30) then
            local stat = G.roll(0, 3)
            if hero:primaryRoom(stat) > 0 then
                tell(hero, text.battleSet(), {picture.primarySkillAttack + stat, 1})
                hero:improve(stat, 1)
            end
        end
        if game.current == owner then findRegalia(hero, Facts.leader(hero)) end
    end
    local h = Facts.leader(hero)
    count("battlesWon", hero, 1)
    if e.opponent then count("heroesDefeated", hero, 1) end
    if e.won and e.bank then count("chambersTaken", hero, 1) end
    for i = 0, 2 do
        local victories, complete = Careers.setVictories[i], true
        for _, item in ipairs(A.regalia[i]) do
            if not h.worn[item] then complete = false end
        end
        if complete and victories:get(hero) < h.level then victories:set(hero, victories:get(hero) + 1) end
    end
end

local function supplies(e: E.HeroFought, h: Records.Adventurer)
    local hero, owner = e.hero, assert(e.hero.owner)
    if e.won and e.bank and h.worn[C.item.statesmansMedal] then
        local amount = (1000 + 200 * h.level) * (if D.vestments(h) then 2 else 1)
        pay(owner, gold, amount)
        if e.human then tell(hero, text.medal({gold = amount}), {}) end
    end
    if owner.selected == hero and h.worn[C.item.bootsOfPolarity] and A.chance(25) then
        hero.movement += 250
        if e.human then tell(hero, text.boots({movement = 250}), {}) end
    end
end

-- The maintenance crew repairs what the enemy has destroyed.
local tools = {C.item.ballista, C.item.ammoCart, C.item.firstAidTent}
local function repair(e: E.HeroFought, rank: Records.Grade)
    local hero, brought = e.hero, Careers.brought:get(e.hero)
    Careers.brought:set(hero, 0)
    if brought == 0 or rank == 0 then return end
    local time, service = 0, 0
    for i, tool in ipairs(tools) do
        if bit32.btest(brought, bit32.lshift(1, i - 1)) and not hero:wears(tool) and hero:canWear(tool) and hero:equip(tool, false) then
            service += 1
            if rank == 1 and e.human then time += 300 end
        end
    end
    if time > 0 then hero.movement -= math.min(time, hero.movement) end
    if service > 0 then Careers.service:set(hero, math.min(1000, Careers.service:get(hero) + service)) end
end

local function goblinRecruits(hero: W.Hero, grade: Records.Grade): (C.Creature, number)
    local id = Scout.wanderer()
    if grade == 3 or A.chance(if grade == 2 then 44 else 33) then
        id = hero.profession // 2 * 14 + G.roll(0, 13)
        if id == 122 or id == 124 then id = 127 end
        local places: {[number]: W.Troop} = {}
        for _, troop in ipairs(hero.army.troops) do places[troop.slot - 1] = troop end
        for _ = 1, 2 do
            local troop = places[G.roll(0, 6)]
            if troop then
                id = troop.creature
                break
            end
        end
    end
    if hero.id == C.hero.fion and A.chance(67) then id = G.roll(46, 47) end
    if hero.id == C.hero.gundula and A.chance(67) then id = G.roll(84, 97) end
    if id < 0 or id >= 197 then return -1, 0 end

    -- Early substitutions keep the growth of the creature first found.
    local found = game:creature(id)
    local tier = if found then found.tier - 1 else -1
    local number = math.clamp((if found then found.growth else 0) + G.roll(0, 2), 1, maximum)
    if game.day < 22 and id >= C.creature.azureDragon and id <= C.creature.rustDragon then id = C.creature.halfling end
    if tier == 6 and game.day < 16 then id = C.creature.sharpshooter end
    if tier == 5 and game.day < 8 then id = C.creature.halfling end
    return id, number
end

local function goblinSpell(hero: W.Hero, grade: Records.Grade): C.Spell
    if not hero.book then return -1 end
    local low, high = if grade == 3 then 3 else 1, math.min(if grade == 3 then 5 else 4, 2 + hero:skill(C.skill.wisdom))
    local eligible: {boolean} = {}
    for id = 0, 69 do
        local spell = game:spell(id)
        eligible[id] = spell ~= nil and not spell.banned and not hero:knows(id) and spell.level >= low and spell.level <= high
    end
    return A.weighted(eligible, 70)
end

-- The mod has a window for them, with the text in its fourth item.
local function announce(owner: W.Player)
    if not owner.present then return end
    local window = W.ui:layout("goblindl.txt", 122, false)
    if not window then return end
    local line, okay = window:part(4), window:part(30722)
    if line then line.text = text.goblinSupport() end
    local item: W.Item?
    repeat item = window:wait() until not item or item == okay
    window:close()
end

-- The goblins that follow an army bring what they found on the field.
local function goblinFind(hero: W.Hero, grade: Records.Grade, owner: W.Player)
    if grade == 0 or not owner.human or not A.chance(M.gradeValue(grade, 15, 20, 35)) then return end
    local function show(pictures: {number})
        announce(owner)
        tell(hero, text.goblinDiscovery(), pictures)
    end
    local pick: Loot, late, level = G.roll(0, if grade == 1 then 15 else 16), game.day > 170, hero.level
    if pick <= 3 then
        local amount = G.roll(1, level + 1) * 300 + 200 + G.roll(0, 5000)
            + (if late then 2000 else 0) + M.gradeValue(grade, 0, 2000, 5000)
        show({gold, amount})
        pay(owner, gold, amount)
        count("goblinGold", hero, amount)
    elseif pick <= 7 then
        local good, n = G.roll(0, 5), G.roll(1, 13) + (if late then 2 else 0) + M.gradeValue(grade, 0, 2, 5)
        if good == C.resource.wood or good == C.resource.ore then n = n * 3 // 2 end
        show({good, n})
        pay(owner, good, n)
    elseif pick <= 10 then
        local id, number = goblinRecruits(hero, grade)
        if id < 0 then return end
        announce(owner)
        hero:offerTroops(id, number)
    elseif pick <= 13 then
        local amount = level * 150 + G.roll(0, 1000) + (if late then G.roll(0, 2000) else 0) + M.gradeValue(grade, 0, 10000, 20000)
        for _, threshold in ipairs({15, 20, 40, 50}) do
            if level > threshold then amount *= 2 end
        end
        amount = A.amount(amount)
        show({picture.experience, amount})
        hero:addExperience(amount, false)
    elseif pick == 14 then
        if hero.packRoom == 0 then return end
        local quality, n = if G.roll(0, 2) == 2 then 2 else 1, G.roll(0, 5)
        if (grade == 2 and n == 3) or (grade >= 2 and n == 4) then quality = 3
        elseif grade >= 2 and n == 5 then quality = 4 end
        local item = game:drawArtifact(quality)
        if not item or not hero:stow(item) then return end
        show({picture.artifact, item})
    elseif pick == 15 then
        local id = goblinSpell(hero, grade)
        if id < 0 then return end
        show({picture.spell, id})
        hero:teach(id)
    else
        local stat = G.roll(0, 3)
        if hero:primaryRoom(stat) <= 0 then return end
        show({picture.primarySkillAttack + stat, 1})
        hero:improve(stat, 1)
    end
end

local function reward(e: E.HeroFought, _: E.HeroFoughtResult)
    local hero, owner = e.hero, e.hero.owner
    if hero.guest then return end
    local h, plan = Facts.leader(hero), Facts.plan(hero)
    -- A hero who lost the fight and escaped has left the service.
    if not owner or owner ~= e.player then
        earnings(hero)
        repair(e, plan.levels[10])
        return
    end
    if e.side == 0 and game.current == owner then attract(hero, h, owner) end
    if e.human then
        if e.side == 0 then estates(hero, h, owner) end
        rescue(e, h, plan)
        treatment(hero, h, plan, owner)
    end
    earnings(hero)
    spoils(e)
    h, plan = Facts.leader(hero), Facts.plan(hero)
    if e.side == 0 then
        local mana = M.refill(h, plan, hero.mana, hero.maxMana)
        if mana > 0 then hero.mana = math.min(32767, hero.mana + mana) end
        supplies(e, h)
    end
    repair(e, plan.levels[10])
    if e.side == 0 and e.human then goblinFind(hero, plan.levels[4], owner) end
    W.ui:refresh()
end

return table.freeze({reward = reward, collect = collect})
