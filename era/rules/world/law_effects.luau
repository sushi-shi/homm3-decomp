--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Combat = require("../api/combat")
local W = require("../api/world")
local State = require("../api/state")
local Draw = require("./world_draws")
local Laws = require("./laws")
local Policy = require("./roster_policy")
local Artifacts = require("../heroes/artifact_kinds")

local game, U, O, L = W.game, C.creature, C.object, T.map_laws
local trait, building, banner = C.trait, C.building, C.item.warlordsBanner

-- -------------------------------------------------------- choosing the laws

local titles: {[Laws.Law]: () -> string} = {
    groundFlyers = L.groundFlyers, reverseSpeed = L.reverseSpeed, sundayDiscount = L.sundayDiscount,
    makePlains = L.makePlains, strikeTwice = L.strikeTwice, dailyGrowth = L.dailyGrowth,
    boarDwelling = L.boarDwelling, heroExperience = L.heroExperience, doubleArtifacts = L.doubleArtifacts,
    darkness = L.darkness, doubleMovement = L.doubleMovement, changeMines = L.changeMines,
    monthlyVisits = L.monthlyVisits, manyCapitols = L.manyCapitols, eliteUpgrade = L.eliteUpgrade,
    levelGift = L.levelGift, rogueAmbush = L.rogueAmbush, breath = L.breath,
    noShooters = L.noShooters, everyGrail = L.everyGrail, townBanners = L.townBanners,
}
local function title(law: Laws.Law): string
    local text = titles[law]
    return if text then text() else ""
end

-- Some laws need something that this map or this game lacks.
local function possible(law: Laws.Law): boolean
    if law == "everyGrail" then
        if game.victory == C.victory.buildHolyGrailStruct then return false end
        for _, town in ipairs(game.towns) do
            if town.faction == C.faction.conflux then return false end
        end
    elseif law == "townBanners" then
        local artifact = game:artifact(banner)
        return G.enabled("stack_experience") and artifact ~= nil and not artifact.disabled
    elseif law == "eliteUpgrade" then
        return Policy.expanded()
    end
    return true
end

-- Two windows with ten and eleven laws. The person marks what shall hold, or
-- the laws that a draw chooses from.
local function ask(): {Laws.Law}
    local marked: {Laws.Law} = {}
    for page: C.Row = 1, 2 do
        local first, last = if page == 1 then 1 else 11, if page == 1 then 10 else #Laws.all
        local rows: {string} = {}
        for i = first, last do
            local law = Laws.all[i]
            table.insert(rows, if possible(law) then title(law)
                elseif law == "eliteUpgrade" then L.noElites() else L.unavailable({law = title(law)}))
        end
        local heading = if G.enabled("random_laws") then L.selectPool({page = page}) else L.selectLaws({page = page})
        for _, row in ipairs(W.ui:check(heading, rows, {}) or {}) do
            local law = Laws.all[first + row - 1]
            if possible(law) then table.insert(marked, law) end
        end
    end
    return marked
end

-- Two different ones. The last candidate needs no roll.
local function draw(pool: {Laws.Law}): {Laws.Law}
    local chosen: {Laws.Law} = {}
    for _ = 1, math.min(2, #pool) do
        local pick = if #pool > 1 then 1 + G.roll(0, #pool - 1) else 1
        table.insert(chosen, pool[pick])
        pool[pick] = pool[#pool]
        table.remove(pool)
    end
    return chosen
end

local function journal(): string
    local text = L.journal() .. "\n"
    for _, law in ipairs(Laws.all) do
        if Laws.holds(law) then text ..= "\n" .. title(law) end
    end
    return text
end

-- --------------------------------------------------------------- creatures

-- The machines, the commanders and the numbers that no creature uses keep
-- their nature.
local function soldiers(): {W.Creature}
    local list: {W.Creature} = {}
    for id = 0, U.last do
        local creature = game:creature(id)
        if creature and not Combat.commander(id) and not Combat.placeholder(id) then table.insert(list, creature) end
    end
    return list
end

-- Health is saved with the game. Speed and traits start from the game's own
-- table again whenever a game is loaded.
local function changeCreatures()
    local rules, list = game.rules, soldiers()
    if Laws.holds("reverseSpeed") then
        local fastest = 0
        for _, creature in ipairs(list) do fastest = math.max(fastest, creature.speed) end
        for _, creature in ipairs(list) do rules:speed(creature.id, math.clamp(fastest - creature.speed + 3, 3, 99)) end
    end
    for _, creature in ipairs(list) do
        if Laws.holds("strikeTwice") then rules:trait(creature.id, trait.twoAttacks, true) end
        if Laws.holds("breath") then rules:trait(creature.id, trait.hasExtendedAttack, true) end
        if Laws.holds("groundFlyers") and creature:is(trait.flyingArmy) then
            rules:trait(creature.id, trait.flyingArmy, false)
            rules:trait(creature.id, trait.freeAttack, true)
        end
        if Laws.disarmed:on(creature) then rules:trait(creature.id, trait.shootingArmy, false) end
    end
end

-- Without their bows they live half as long again.
local function disarm()
    for _, creature in ipairs(soldiers()) do
        if not creature.ranged then continue end
        Laws.disarmed:mark(creature, true)
        creature.health = G.measure("health", creature.health, {low = 1})
    end
end

-- ------------------------------------------------------------ the first day

local pair = State.object("map_laws.pair") :: State.Saved<W.Object, C.Saved>
local standard = State.object("map_laws.standard") :: State.Saved<W.Object, C.Saved>

-- A banner lies before the gate, or beside it if the way is blocked:
--
--     . T .
--     3 1 2
--
-- Those before towns without an owner are guarded.
local function raiseBanner(town: W.Town)
    local difficulty = game.difficulty
    local unit = if difficulty > C.difficulty.hard then U.supremeArchangel + town.faction
        else town:unit((C.townDwelling.tier6 + difficulty // 2 + (1 - difficulty % 2) * 7))
    if not unit or not game:creature(unit) then return end
    for _, offset in ipairs({0, 1, -1}) do
        local square = game:square(town.x + offset, town.y + 1, town.z)
        if not square or square.water or not square:place(O.artifact, banner) then continue end
        local object = square.object
        if object then
            standard:set(object, unit + 1)
            if not town.owner then object:post(unit, 1) end
        end
        return
    end
end

local function furnishDwellings()
    local kind = if Policy.neutralTown() then U.airElemental else U.boar
    for _, site in ipairs(game:objects(O.creatureGenerator1)) do
        local home = game:creature(site:unit(0) or U.none)
        if not home or home.tier < 2 or home.id == U.boar or home.id == U.nomad or home.id == U.airElemental
            or home.id == U.stormElemental or not game:creature(kind) then continue end
        local stock = G.measure("growth", 0, {level = home.tier - 1, high = 32767, creature = kind, quantity = 1})
        local empty: number? = nil
        local there = stock <= 0
        for slot = 3, 1, -1 do
            local unit = site:unit(slot)
            if unit == kind then there = true elseif unit == U.none then empty = slot end
        end
        if empty and not there then site:populate(empty, kind, stock) end
    end
end

-- What `game.rules` and the prices of the day do not remember.
local function settle()
    game.rules.manyCapitols = Laws.holds("manyCapitols")
    changeCreatures()
end

local function begin(_: E.MapPrepared, _: E.MapPreparedResult)
    local pool: {Laws.Law} = {}
    if G.enabled("choose_laws") then pool = ask()
    else
        for _, law in ipairs(Laws.all) do
            if possible(law) then table.insert(pool, law) end
        end
    end
    Laws.enact(if G.enabled("random_laws") then draw(pool) else pool)
    if not Laws.any() then return end
    if Laws.holds("noShooters") then disarm() end
    settle()
    for _, town in ipairs(game.towns) do
        if Laws.holds("everyGrail") then town:build(building.holyGrail) end
        if Laws.holds("townBanners") then raiseBanner(town) end
    end
    if Laws.holds("boarDwelling") then furnishDwellings() end
    if Laws.holds("doubleArtifacts") then
        for _, object in ipairs(game:objects(O.artifact)) do
            if not Artifacts.special(object.subtype) then pair:set(object, object.subtype) end
        end
    end
    if Laws.holds("changeMines") then
        -- From now on a captured mine shows what it gives.
        for _, mine in ipairs(game:objects(O.mine)) do mine.resource = mine.resource end
    end
    if Laws.holds("doubleMovement") then
        for _, hero in ipairs(game.heroes) do hero.movement *= 2 end
    end
    W.ui:message(journal())
end

-- A sale on Sundays, and for the computer every day from the second on.
local function sale(player: W.Player): boolean
    return Laws.holds("sundayDiscount") and game.day > 1 and (not player.human or game.weekday == C.weekday.sunday)
end

local function loaded(_: E.Ready, _: E.ReadyResult)
    if not Laws.any() then return end
    settle()
    local player = game.current
    if player and Laws.holds("sundayDiscount") then game:setSale(if sale(player) then 2 else 1) end
end

-- ----------------------------------------------------------------- the days

local function teach(hero: W.Hero)
    if hero.experience < 5000 then hero:addExperience(5000 - hero.experience) end
end

local function morning(e: E.TurnStarted, _: E.TurnStartedResult)
    local player = e.player
    if not player then return end
    if game.day == 1 and Laws.holds("heroExperience") then
        for _, hero in ipairs(player.allHeroes) do teach(hero) end
        for _, hero in ipairs(player.tavern) do teach(hero) end
    end
    if Laws.holds("sundayDiscount") then game:setSale(if sale(player) then 2 else 1) end
    if game.day == 1 or not Laws.holds("makePlains") then return end
    for _, hero in ipairs(player.allHeroes) do
        local square = if hero.z == C.layer.surface then game:square(hero.x + 2, hero.y + 1, C.layer.surface) else nil
        if square and not square.water then square:lay(O.magicPlains, 0) end
    end
end

local function growArmies()
    for _, hero in ipairs(game.heroes) do
        local army = hero.army
        for _, troop in ipairs(if army then army.troops else {}) do
            local creature = game:creature(troop.creature)
            if not creature then continue end
            local count = troop.count
            local better = if Laws.holds("eliteUpgrade") then Draw.elite(creature.id) else nil
            if better then troop:become(better) end
            if Laws.holds("dailyGrowth") then
                troop.count = math.max(count, G.measure("growth", count, {
                    rank = Laws.growth.army, level = creature.tier - 1, low = count, creature = creature.id,
                    quantity = count,
                }))
            end
        end
    end
end

-- One more guard for every banner that this law has raised.
local function growBanners()
    if game.week % 2 == 0 or game.week == 3 and game.difficulty % 2 == 1 then return end
    for _, object in ipairs(game:objects(O.artifact)) do
        local unit = standard:get(object) - 1
        if unit >= 0 and object.subtype == banner then object:post(unit, math.max(1, object.posted) + 1) end
    end
end

local function day(_: E.DayStarted, _: E.DayStartedResult)
    if game.day == 1 or not Laws.any() then return end
    if Laws.holds("eliteUpgrade") or Laws.holds("dailyGrowth") then growArmies() end
    if game.weekday ~= C.weekday.monday then return end
    if game.week == 1 and Laws.holds("monthlyVisits") then
        for _, hero in ipairs(game.heroes) do hero:forgetVisits() end
    end
    if Laws.holds("townBanners") then growBanners() end
    if Laws.holds("changeMines") then
        for _, mine in ipairs(game:objects(O.mine)) do
            if Laws.shield:on(mine) then Laws.shield:mark(mine, false)
            else mine.resource = G.roll(C.resource.wood, C.resource.gold) end
        end
    end
end

local function travel(e: E.HeroNumber, r: E.HeroNumberResult)
    if (e.what == "movement" or e.what == "sailing") and r.value > 0 :: C.Amount and Laws.holds("doubleMovement") then
        r.value *= 2
    end
end

-- The other teams lose sight of the whole land with every step.
local function conceal(e: E.Stepping, _: E.SteppingResult)
    local owner = if e.hero then e.hero.owner else nil
    if not owner or not owner.present or not Laws.holds("darkness") then return end
    for z = 0, game.layers - 1 do
        local middle = game:square(game.size // 2, game.size // 2, z)
        if middle then owner:shroud(middle, game.size) end
    end
end

-- ---------------------------------------------------- artifacts of the map

-- A hero who picks up an artifact that the map's author placed finds a
-- second one, but never a third.
local before = State.hero("map_laws.copies") :: State.Saved<W.Hero, C.Saved>
local function owned(hero: W.Hero, id: C.Item): number
    return (hero:equipped(id) or 0) + (hero:packed(id) or 0)
end

local function approach(e: E.Visiting, _: E.VisitingResult)
    local hero, object = e.hero, e.object
    if hero and object and object.kind == O.artifact then before:set(hero, owned(hero, object.subtype) + 1) end
end

local function pickUp(e: E.Visited, _: E.VisitedResult)
    local hero, object = e.hero, e.object
    if not hero or not object then return end
    local id: C.Saved, had = pair:get(object), before:get(hero) - 1
    before:set(hero, 0)
    if id == 0 or had < 0 or object.kind == O.artifact or owned(hero, id) <= had then return end
    pair:set(object, 0)
    standard:set(object, 0)
    if owned(hero, id) >= 2 then return end
    local artifact, square = game:artifact(id), object.square
    if hero:stow(id) then
        if e.human and artifact then W.ui:message(L.pair({item = artifact.name}), {C.picture.artifact, id}) end
    elseif square then
        -- The first one took the last place in the pack.
        square:place(O.artifact, id)
    end
end

-- ------------------------------------------------------- ambushes and gifts

-- The day of the last ambush on heroes of a player.
local lastRaid = State.player("map_laws.raid")
local raidSites = {
    O.campfire, O.creatureGenerator1, O.flotsam, O.gardenOfRevelation,
    O.leanTo, O.magicSchool, O.mercCamp, O.mine,
    O.mysticalGarden, O.obelisk, O.observatory, O.pillarOfFire,
    O.powerSchool, O.resource, O.seaChest, O.shrine1,
    O.stables, O.trainingGrounds, O.treasureChest, O.treeOfKnowledge,
    O.university, O.wagon, O.warSchool, O.waterWheel,
    O.windmill, O.witchHut,
}
local function ambush(e: E.Visiting, r: E.VisitingResult)
    local hero, place = e.hero, e.object
    local owner = if hero then hero.owner else nil
    if not hero or not place or not owner or not Laws.holds("rogueAmbush") then return end
    local day = game.day
    if lastRaid:get(owner) == day or not table.find(raidSites, place.site)
        or not Draw.succeeds(G.feature(), if e.human then Draw.owner.person else Draw.owner.computer) then return end
    lastRaid:set(owner, day)
    local water = place.square.water
    local enemy = if water then U.waterElemental else U.rogue
    local count = G.measure("power", 0, {rank = (day - 1) // 7 + 1, level = hero.level, low = 1, high = 1000000})
    if e.human then
        W.ui:message(if water then L.waterRaid({hero = hero.name}) else L.landRaid({hero = hero.name}),
            {C.picture.monster, enemy})
    end
    if not hero:fight(enemy, count) then
        r.handled = true
    elseif not water then
        local gold = math.min(G.measure("reward", 0, {creature = enemy, quantity = count}),
            2147483647 - math.max(0, owner:resource(C.resource.gold)))
        owner:give(C.resource.gold, gold)
        if e.human then W.ui:message(L.raidChest(), {C.resource.gold, gold}) end
    end
end

-- A person's hero gets the gifts of several levels together at the end.
local giftFrom = State.hero("laws.giftFrom") :: State.Saved<W.Hero, C.Saved>
local function award(hero: W.Hero, from: number, to: number)
    local owner = hero.owner
    local human = owner ~= nil and owner.human
    local found: {C.Item} = {}
    for level = from, to do
        local id = game:drawArtifact(G.measure("limit", 0,
            {rank = if human then Draw.owner.person else Draw.owner.computer, level = level,
                low = C.quality.treasure, high = C.quality.relic}))
        if id and hero:equip(id) then table.insert(found, id) end
    end
    if not owner or not owner.present then return end
    for first = 1, #found, 8 do
        local pictures: {number} = {}
        for i = first, math.min(#found, first + 7) do
            table.insert(pictures, C.picture.artifact)
            table.insert(pictures, found[i])
        end
        W.ui:message(if #pictures > 2 then L.severalGifts({hero = hero.name}) else L.singleGift({hero = hero.name}), pictures)
    end
end

local function levelGained(e: E.LevelGained, _: E.LevelGainedResult)
    if e.setup or not Laws.holds("levelGift") then return end
    if e.hero.owner and e.hero.owner.human then
        if giftFrom:get(e.hero) == 0 then giftFrom:set(e.hero, e.level) end
    else
        award(e.hero, e.level, e.level)
    end
end

local function levelSettled(e: E.LevelSettled, _: E.LevelSettledResult)
    local from: C.Saved = giftFrom:get(e.hero)
    if from == 0 or e.more > 0 then return end
    giftFrom:set(e.hero, 0)
    award(e.hero, from, e.level)
end

-- The Quest Log lists the laws first.
local function review(e: E.Clicked, r: E.ClickedResult)
    if Laws.any() and not W.ui:ask(journal() .. "\n\n" .. L.openLog()) then r.handled = true end
end

return table.freeze({
    begin = begin, loaded = loaded, day = day, morning = morning, travel = travel, conceal = conceal,
    approach = approach, pickUp = pickUp, ambush = ambush, levelGained = levelGained, levelSettled = levelSettled, review = review,
})
