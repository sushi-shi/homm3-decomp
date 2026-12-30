--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local Site = require("../api/site")
local State = require("../api/state")
local W = require("../api/world")
local journal = require("./cave_journal")
local rogues = require("./cave_rogues")
local terrain = require("./cave_terrain")
local words = require("../api/text").adventure_cave
local Artifacts = require("../heroes/artifact_kinds")

local gold, creature = C.resource.gold, C.creature
-- What lies behind a passage. Up to the mirrors it is a chamber with monsters.
export type Behind = number
local behind = table.freeze({
    nothing = 0, archers = 1, den = 2, maze = 3, graves = 4, vault = 5, sanctuary = 6, hive = 7, mirrors = 8,
    hideout = 9, hermit = 10, pool = 11, orb = 12, cache = 13, altar = 14,
})
local rooms = {
    "Sharpshooter ambush", "Basilisk den", "Minotaur maze", "Haunted graves",
    "Golem vault", "Lich sanctuary", "Familiar hive", "Mirror chamber", "Rogue hideout",
    "Hermit", "Enchanted pool", "Crystal orb", "Hidden cache", "Ancient altar",
}
-- The first four chambers pay in resources. The rest give trade goods.
local monsters = {
    {unit = creature.sharpshooter, count = 70, gold = 5000, goods = C.resource.sulfur},
    {unit = creature.greaterBasilisk, count = 84, gold = 7000, goods = C.resource.mercury},
    {unit = creature.minotaurKing, count = 56, gold = 8000, goods = C.resource.gems},
    {unit = creature.ghost, count = 210, gold = 3000, goods = C.resource.crystal},
    {unit = creature.goldGolem, count = 70, gold = 9000, goods = journal.ware.rareBooks},
    {unit = creature.powerLich, count = 77, gold = 5000, goods = journal.ware.mandrakeRoots},
    {unit = creature.familiar, count = 175, gold = 4000, goods = journal.ware.toys},
    {unit = creature.crusader, count = 7, gold = 5000, goods = journal.ware.tulipBulbs},
}
-- The guards of a chamber fight, and so do the rogues in their hideout.
local function chamber(room: Behind): boolean
    return room >= behind.archers and room <= behind.mirrors
end
-- The fields of the chambers follow that of the camp.
local function fieldOf(room: Behind, harder: boolean): terrain.Arena
    local field = room + terrain.arena.camp
    return if harder then terrain.harderForm(field) else field
end
local function paysResources(room: Behind): boolean
    return room >= behind.archers and room <= behind.graves
end
local gifts = {C.item.firstAidTent, C.item.ringOfVitality, C.item.ringOfLife, C.item.vialOfLifeblood}
local favors = {"Poison attacks", "Forked Magic Arrow", "Double level-one troops' health",
    "Each round adds Attack, Defense and Speed"}
local mana = {15, 25, 10, 10}
local visions = {"Reveal enemy heroes", "Reveal enemy towns", "Hide your heroes", "Hide your towns"}
local cacheGold = {2000, 1500, 1000, 0}

-- What a hermit wants before the first lesson.
export type Wish = number
local wish = table.freeze({nothing = 0, healing = 1, emptyCave = 2, noArtifacts = 3})
-- What the orb shows a player or hides from the others.
export type Sight = number
local sight = table.freeze({enemyHeroes = 1, enemyTowns = 2, ownHeroes = 3, ownTowns = 4})

-- A cave has two to four passages with a room behind each, or nothing
-- once it is empty. `kinds` holds four bits for each passage that say more about it.
local count = State.object("adventure_cave.passages")
local kinds = State.object("adventure_cave.kinds")
local entered = State.object("adventure_cave.entered")
-- The passages, a bit for each, whose hermit has been healed.
local healed = State.object("adventure_cave.healed")
local passages: {State.Saved<W.Object, Behind>} = {}
for i = 1, 4 do passages[i] = State.object("adventure_cave.passage" .. tostring(i)) end
-- The day of a hero's last lesson.
local lastLesson = State.hero("adventure_cave.last_lesson")

-- At least one chamber has guards who fight.
local function generate(cave: W.Object)
    local number = G.roll(2, 4)
    count:set(cave, number)
    kinds:set(cave, G.roll(1, 1000000))
    local first = G.roll(behind.archers, behind.mirrors)
    passages[1]:set(cave, first)
    local choices = {behind.hideout, behind.hermit, behind.pool, behind.orb, behind.cache, behind.altar}
    for room = behind.archers, behind.mirrors do
        if room ~= first then table.insert(choices, room) end
    end
    for i = 2, number do
        passages[i]:set(cave, table.remove(choices, G.roll(1, #choices)) or first)
    end
end

local function begin(_: E.MapPrepared, _: E.MapPreparedResult)
    for _, place in ipairs(W.game:objects(C.object.pyramid)) do
        if place.variant == C.landmark.cave then generate(place) end
    end
end

local function describe(_: W.Hero, cave: W.Object): string
    if not entered:on(cave) then return words.guarded() end
    local open = 0
    for _, passage in ipairs(passages) do
        if passage:get(cave) > 0 then open += 1 end
    end
    return if open > 0 then words.openPassages({count = open}) else words.cleared()
end

local function healingGift(hero: W.Hero): W.Piece?
    local worn = hero.worn
    for _, item in ipairs(gifts) do
        for _, piece in ipairs(worn) do
            if piece.artifact == item then return piece end
        end
    end
    return nil
end

-- War machines and the spell book, at the places 14 to 18, may stay.
local function unburdened(hero: W.Hero): boolean
    for _, piece in ipairs(hero.worn) do
        if not Artifacts.kitPlace(piece.place) then return false end
    end
    return #hero.pack == 0
end

local function guarded(cave: W.Object): boolean
    for _, passage in ipairs(passages) do
        local room = passage:get(cave)
        if chamber(room) or room == behind.hideout then return true end
    end
    return false
end

-- A hermit teaches one of four disciplines, a lesson a day. Some want
-- something first. After the third lesson the hermit leaves.
local function lesson(hero: W.Hero, cave: W.Object, at: number, subject: journal.Discipline, need: Wish)
    local ui = W.ui
    local studied = journal.studied[subject]
    local known = studied:get(hero)
    if known >= 3 or lastLesson:get(hero) == W.game.day then
        ui:message(if known >= 3 then words.mastered() else words.studyTomorrow())
        return
    end
    local ill = need == wish.healing and not bit32.btest(healed:get(cave), bit32.lshift(1, at))
        and hero:skill(C.skill.firstAid) < C.mastery.expert
    local gift: W.Piece? = nil
    if ill then
        gift = healingGift(hero)
        if not gift then
            ui:message(words.healHermit())
            return
        end
    elseif need == wish.emptyCave and guarded(cave) then
        ui:message(words.clearCave())
        return
    elseif need == wish.noArtifacts and not unburdened(hero) then
        ui:message(words.leaveArtifacts())
        return
    end
    local benefit = journal.mastery[subject]
    local text = words.study({lesson = known + 1, subject = journal.lessons[subject]})
    if gift then text ..= "\n" .. words.offerGift({artifact = G.name("artifact", gift.artifact)}) end
    if not ui:ask(text .. "\n\n" .. words.atMastery({benefit = benefit})) then return end
    if gift then gift:remove() end
    if need == wish.healing then healed:set(cave, bit32.bor(healed:get(cave), bit32.lshift(1, at))) end
    studied:set(hero, known + 1)
    lastLesson:set(hero, W.game.day)
    if known == 2 then
        passages[at + 1]:set(cave, behind.nothing)
        ui:message(benefit)
    else
        ui:message(words.lessonComplete())
    end
end

local function encounter(hero: W.Hero, cave: W.Object, owner: W.Player, at: number, room: Behind, harder: boolean)
    local ui, chamber = W.ui, monsters[room]
    local unit = if W.game:creature(chamber.unit) then chamber.unit else creature.wraith
    if not ui:ask(words.challenge({count = chamber.count, room = rooms[room], troops = G.name("units", unit)})) then
        return
    end
    if not terrain.fight(hero, unit, chamber.count, fieldOf(room, harder)) then return end
    passages[at + 1]:set(cave, behind.nothing)
    local coins = journal.pay(owner, gold, chamber.gold)
    ui:refresh()
    if paysResources(room) then
        ui:message(words.treasure(), {gold, coins, chamber.goods, journal.pay(owner, chamber.goods, 5)})
    else
        journal.load(hero, chamber.goods)
        ui:message(words.loot({goods = journal.goods[chamber.goods]}), {gold, coins})
    end
end

-- The orb shows what others have, or draws the shroud over the hero's own side.
local function gaze(owner: W.Player, vision: Sight)
    local reach = ({3, 4, 9, 16})[vision]
    local hides = vision == sight.ownHeroes or vision == sight.ownTowns
    local function behold(lord: W.Player?, neutral: boolean, square: W.Square?)
        local own = lord ~= nil and lord.color == owner.color
        if not square or own ~= hides or (not lord and not neutral) then return end
        if own then owner:shroud(square, reach) else owner:reveal(square, reach) end
    end
    if vision == sight.enemyHeroes or vision == sight.ownHeroes then
        for _, hero in ipairs(W.game.heroes) do
            behold(hero.owner, false, hero.square)
        end
    else
        for _, town in ipairs(W.game.towns) do behold(town.owner, true, town.square) end
    end
end

local function wonder(hero: W.Hero, cave: W.Object, owner: W.Player, at: number, room: Behind, kind: number)
    local ui = W.ui
    local index, flag = kind + 1, bit32.lshift(1, kind)
    if room == behind.pool then
        local spell = journal.spells[index]
        local magic = W.game:spell(spell)
        if bit32.btest(journal.active(hero, journal.pools), flag) then ui:message(words.alreadyBlessed())
        elseif not magic or magic.banned then ui:message(words.dormant())
        else
            journal.receive(hero, journal.pools, kind)
            ui:message(words.blessing({spell = G.name("spell", spell)}))
        end
    elseif room == behind.orb then
        gaze(owner, index)
        ui:refresh()
        ui:message(visions[index])
    elseif room == behind.cache then
        local amount = journal.pay(owner, gold, cacheGold[index])
        local item = journal.ware.wine + kind
        journal.load(hero, item)
        passages[at + 1]:set(cave, behind.nothing)
        ui:message(words.hiddenCache({goods = journal.goods[item]}),
            if cacheGold[index] > 0 then {gold, amount} else {})
        ui:refresh()
    elseif room == behind.altar then
        local cost = mana[index]
        if bit32.btest(journal.active(hero, journal.altars), flag) then ui:message(words.alreadyActive())
        elseif hero.mana < cost then ui:message(words.needMana({mana = cost}))
        elseif ui:ask(words.worship({mana = cost, power = favors[index]})) then
            hero.mana -= cost
            journal.receive(hero, journal.altars, kind)
            ui:message(words.offering())
        end
    end
end

local function visit(hero: W.Hero, cave: W.Object, owner: W.Player): boolean
    if not owner.human then return false end
    if not rogues.collect(hero) then return true end
    if count:get(cave) == 0 then generate(cave) end
    local ui = W.ui
    if not entered:on(cave) then
        if not ui:ask(words.enter())
            or not terrain.fight(hero, creature.infernalTroglodyte, 70, terrain.arena.fork) then
            return true
        end
        entered:mark(cave, true)
    end
    local rows: {string} = {}
    local ways: {number} = {}
    for i, passage in ipairs(passages) do
        local room = passage:get(cave)
        if room > 0 then
            table.insert(rows, words.passage({number = i, room = rooms[room]}))
            table.insert(ways, i - 1)
        end
    end
    if #rows == 0 then return Site.refuse(words.deserted()) end
    local row = ui:pick(words.explore(), rows)
    if not row then return true end
    local at = ways[row]
    local room, kind = passages[at + 1]:get(cave), bit32.extract(kinds:get(cave), at * 4, 2)
    if chamber(room) then encounter(hero, cave, owner, at, room, kind % 2 == 1)
    elseif room == behind.hideout then
        if rogues.hideout(hero, cave, owner, at, kind) then passages[at + 1]:set(cave, behind.nothing) end
    elseif room == behind.hermit then lesson(hero, cave, at, kind + 1, bit32.extract(kinds:get(cave), at * 4 + 2, 2))
    else wonder(hero, cave, owner, at, room, kind) end
    return true
end

local site = Site.define("adventure_cave", {{
    subtype = C.landmark.cave, name = words.name, hint = words.guarded, status = describe, visit = visit,
}})
return table.freeze({look = site.look, weigh = site.weigh, visit = site.visit, begin = begin})
