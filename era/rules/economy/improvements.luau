--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local N = require("../api/numbers")
local W = require("../api/world")
local Laws = require("../world/laws")
local State = require("../api/state")
local Dwellings = require("../adventure/dwelling_visits")
local words = require("../api/text").mithril
local R, O = C.resource, C.object
local shrines = {O.shrine1, O.shrine2, O.shrine3}

-- What Mithril has bought. Mills and universities stay improved, a mine
-- for a number of days.
local improved = State.object("mithril.improved")
local boost = State.object("mithril.days")
-- The next lesson of a Witch Hut or a shrine, by its place in the list. It
-- stays the same until somebody buys it.
local offered = State.object("mithril.offer") :: State.Saved<W.Object, C.Row>

-- ---------------------------------------------------------- finding bars

-- Mithril takes the place of the goods in some piles and fires. After a
-- find up to 35 of the kind are passed over.
local function seed(kind: C.Object)
    local skip = 0
    for _, site in ipairs(W.game:objects(kind)) do
        if skip > 0 then
            skip -= 1
            continue
        end
        local amount, resource = site.amount, site.resource
        if amount <= 0 or resource == R.mithril then continue end
        local bars = amount
        if kind == O.resource then
            local units = if resource == R.gold then amount // 100 else amount
            if site.custom or units < 2 or units > 9 then continue end
            local plain = resource == R.gold or resource == R.ore or resource == R.wood
            bars = if plain then G.measure("reward", units, {low = 1, high = 524287}) else units
        end
        skip = G.roll(0, 35)
        site:fill(R.mithril, bars)
    end
end

local function prepare(_: E.MapPrepared, _: E.MapPreparedResult)
    seed(O.resource)
    seed(O.campfire)
end

-- Every week a mill or a garden in twelve holds Mithril.
local function restock()
    local game = W.game
    for _, garden in ipairs(game:objects(O.mysticalGarden)) do
        if G.roll(1, 12) == 12 then garden:fill(R.mithril, G.measure("growth", 0, {low = 1, high = 1000000})) end
    end
    for _, wheel in ipairs(game:objects(O.waterWheel)) do
        if improved:on(wheel) then wheel:fill(R.gold, 2 * wheel.amount) end
    end
    for _, mill in ipairs(game:objects(O.windmill)) do
        local rate = if improved:on(mill) then 2 else 1
        local bars = G.roll(1, 12) == 12
        if bars or rate == 2 then mill:fill(if bars then R.mithril else mill.resource, rate * mill.amount) end
    end
end

local function week(_: E.WeekStarted, _: E.WeekStartedResult)
    restock()
end

local function firstDay(e: E.TurnStarted, _: E.TurnStartedResult)
    if e.first and W.game.day == 1 then restock() end
end

local function mineYield(e: E.ObjectNumber, r: E.ObjectNumberResult)
    if boost:get(e.object) > 0 and not Laws.holds("changeMines") then
        r.value = math.min(2147483647, 2 * r.value)
    end
end

-- ----------------------------------------------------- mines by the day

local protection = {1, 3, 1, 3, 3, 3, 5}

local function minePrice(mine: W.Object): number?
    if mine.resource < 0 then return nil end
    if Laws.holds("changeMines") then
        return if Laws.shield:on(mine) then nil else protection[mine.resource + 1]
    end
    return if boost:get(mine) > 0 then nil elseif mine.resource == R.gold then 7 else 4
end

local function improveMine(mine: W.Object): boolean
    if Laws.holds("changeMines") then Laws.shield:mark(mine, true) else boost:set(mine, 7) end
    return true
end

local function dawn(_: E.DayStarted, _: E.DayStartedResult)
    local game = W.game
    if game.day == 1 then return end
    local mines = game:objects(O.mine)
    if not Laws.holds("changeMines") then
        for _, mine in ipairs(mines) do
            local days = boost:get(mine)
            if days > 0 then boost:set(mine, days - 1) end
        end
    end
    -- On Mondays each computer player improves one mine, gold first.
    if game.weekday ~= C.weekday.monday then return end
    local done: {[C.Color]: boolean} = {}
    for _, gold in ipairs({true, false}) do
        for _, mine in ipairs(mines) do
            local owner = mine.owner
            if not owner or owner.human or not owner.alive or done[owner.color] then continue end
            if (mine.resource == R.gold) ~= gold then continue end
            local price = minePrice(mine)
            if price and owner:take(R.mithril, price) then done[owner.color] = improveMine(mine) end
        end
    end
end

-- ------------------------------------------------------- improving places

type Offer = {
    price: number,
    question: string,
    pictures: {number},
    -- False if nothing came of it. The bars are given back then.
    build: () -> boolean,
}

local function offer(balance: number, price: number, project: string, build: () -> boolean, picture: {number}?): Offer?
    if price > balance then return nil end
    local pictures = picture or {}
    if price > 0 and #pictures <= 2 then
        table.insert(pictures, R.mithril)
        table.insert(pictures, price)
    end
    return {
        price = price, pictures = pictures, build = build,
        question = if price == 1 then words.buyForOne({balance = balance, project = project})
            else words.buyForMany({balance = balance, price = price, project = project}),
    }
end

local function stays(site: W.Object): () -> boolean
    return function()
        improved:mark(site, true)
        return true
    end
end

local function near(site: W.Object, player: W.Player): boolean
    for _, hero in ipairs(player.heroes) do
        if hero.z == site.z and math.abs(hero.x - site.x) <= 1 and math.abs(hero.y - site.y) <= 1 then return true end
    end
    return false
end

-- Keep an offer stable across repeat visits and declined purchases.
local function pick(site: W.Object, choices: {number}): number
    local index = offered:get(site)
    if index < 1 or index > #choices then
        index = G.roll(1, #choices)
        offered:set(site, index)
    end
    return choices[index]
end

local function trainingPrice(level: number, evolved: boolean): number
    return G.measure("cost", 0, {rank = if evolved then 1 else 0, level = level, low = 1, high = 7})
end

-- Every creature of a dwelling has to have a better kind of its own tier.
local function training(home: W.Object, balance: number): Offer?
    local game = W.game
    local units: {W.Creature} = {}
    local slots = if home.site == O.creatureGenerator4 then 3 else 0
    local dragon = game:creature(C.creature.bloodDragon)
    for slot = 0, slots do
        local unit = game:creature(home:unit(slot))
        local better = if unit then unit.nativeUpgrade else nil
        if not unit or not better or better == unit then return nil end
        units[slot + 1] = better
    end
    local first, target = game:creature(home:unit(0)), units[1]
    if not first or target.tier ~= first.tier or (dragon and target.fightValue >= dragon.fightValue) then return nil end
    for slot = 1, 3 do
        if home:unit(slot) == target.id then return nil end
    end
    local function train(): boolean
        for slot, unit in ipairs(units) do home:populate(slot - 1, unit.id, home:recruits(slot - 1)) end
        return true
    end
    if slots == 3 then
        if first.id ~= C.creature.airElemental then return nil end
        return offer(balance, 4, words.upgradeConflux(), train)
    end
    local evolved = false
    for id = 0, C.creature.last do
        local unit = game:creature(id)
        if unit and unit ~= first and unit.nativeUpgrade == first then evolved = true end
    end
    return offer(balance, trainingPrice(target.tier, evolved),
        words.upgradeDwelling({current = G.name("units", first.id), target = G.name("units", target.id)}), train)
end

local function newLesson(hut: W.Object, balance: number): Offer?
    local choices: {C.Skill} = {}
    for id = 0, C.skill.last do
        local skill = W.game:skill(id)
        if skill and id ~= hut.lesson and not skill.banned then table.insert(choices, id) end
    end
    local current = hut.lesson
    if #choices == 0 or current < 0 then return nil end
    local nextSkill = pick(hut, choices)
    return offer(balance, 2, words.changeSkill({skill = G.name("skill", current)}), function()
        hut.lesson = nextSkill
        offered:set(hut, 0)
        return true
    end, {C.picture.secondarySkill, 3 * (current + 1)})
end

local function newSpell(shrine: W.Object, balance: number): Offer?
    local current = shrine.spell
    local taught = W.game:spell(current)
    if not taught or taught.level > 3 then return nil end
    local level = taught.level
    local choices: {C.Spell} = {}
    for id = 0, C.spell.lastCombatSpell do
        local spell = W.game:spell(id)
        if spell and spell.level == level and id ~= C.spell.titansLightningBolt and id ~= current and not spell.banned and not spell.barred then
            table.insert(choices, id)
        end
    end
    if #choices == 0 then return nil end
    local nextSpell = pick(shrine, choices)
    return offer(balance, level, words.changeSpell({level = level}), function()
        shrine.spell = nextSpell
        offered:set(shrine, 0)
        return true
    end, {C.picture.spell, current})
end

local function exits(monolith: W.Object, player: W.Player): boolean
    local game, ui = W.game, W.ui
    local kind = if monolith.site == O.lithTwoway then O.lithTwoway else O.lithOnewayExit
    local found = false
    for _, exit in ipairs(game:objects(kind)) do
        local place = exit.square
        if exit.variant ~= monolith.variant or exit == monolith or not place then continue end
        player:reveal(place, 2)
        ui:look(place, 1500)
        found = true
    end
    local here = monolith.square
    if found and here then ui:look(here, 10) end
    return found
end

local function quote(site: W.Object, player: W.Player, balance: number): Offer?
    local kind, owner = site.site, site.owner
    if kind == O.mine then
        local price = if owner and owner:allied(player) then minePrice(site) else nil
        if not price then return nil end
        return offer(balance, price, if Laws.holds("changeMines") then words.protectMine() else words.boostMine(),
            function() return improveMine(site) end)
    elseif kind == O.creatureGenerator1 or kind == O.creatureGenerator4 then
        return if owner and owner:allied(player) then training(site, balance) else nil
    elseif kind == O.shipyard then
        if owner ~= player or not site.canLight then return nil end
        return offer(balance, 3, words.buildLighthouse(), function() return site:light() end)
    elseif not near(site, player) then
        return nil
    elseif kind == O.windmill or kind == O.waterWheel then
        return if improved:on(site) then nil else offer(balance, 5, words.boostYield(), stays(site))
    elseif kind == O.university then
        return if improved:on(site) then nil else offer(balance, 4, words.improveUniversity(), stays(site))
    elseif kind == O.lithOnewayEntrance or kind == O.lithTwoway then
        local reveal = offer(balance, 1, words.revealExits(), function() return exits(site, player) end)
        if reveal then reveal.pictures = {} end
        return reveal
    elseif kind == O.witchHut then
        return if site:known(player) then newLesson(site, balance) else nil
    elseif table.find(shrines, kind) then
        return if site:known(player) then newSpell(site, balance) else nil
    end
    return nil
end

local grounds = {
    {kind = O.holyGround, name = words.holyGround()}, {kind = O.cloverField2, name = words.clover()},
    {kind = O.evilFog, name = words.evilFog()}, {kind = O.fieryFields, name = words.fire()},
    {kind = O.lucidPools, name = words.pools()}, {kind = O.magicClouds, name = words.clouds()},
    {kind = O.rocklands, name = words.rocks()}, {kind = O.magicPlains, name = words.plains()},
    {kind = O.cursedGround, name = words.cursed()},
}

-- Seven kinds of ground cost one bar, the last two three.
local function terrain(town: W.Town, player: W.Player, balance: number)
    local ui = W.ui
    if Laws.holds("makePlains") then
        ui:message(words.terrainLocked())
        return
    end
    local count = if balance >= 3 then #grounds else 7
    if not ui:ask(words.chooseTerrain({town = town.name}), if balance < 3 then {R.mithril, 1} else {}) then return end
    local rows: {string} = {}
    for i = 1, count do
        local args = {terrain = grounds[i].name}
        table.insert(rows, if i <= 7 then words.cheapTerrain(args) else words.costlyTerrain(args))
    end
    table.insert(rows, words.keepTerrain())
    local choice = ui:pick(words.terrainTitle(), rows)
    if not choice or choice > count then return end
    local price = if choice <= 7 then 1 else 3
    if player:take(R.mithril, price) and not town:layGround(grounds[choice].kind) then player:give(R.mithril, price) end
end

-- A right click must hit the entrance itself, without a hero on it. Ctrl
-- and a left click work on the whole place.
local function click(e: E.Clicked, r: E.ClickedResult)
    local site, player, square = e.object, e.player, e.square
    if not site or not player or not square or not (e.right or e.ctrl) then return end
    if e.right and (site.square ~= square or site.kind ~= site.site
        or (e.ctrl and site.site == O.lithTwoway)) then return end
    local balance = player:resource(R.mithril)
    if balance < 1 then return end
    if site.site == O.town then
        local town = site.town
        if town and town.owner == player then
            r.handled = true
            terrain(town, player, balance)
        end
        return
    end
    local deal = quote(site, player, balance)
    if not deal then return end
    r.handled = true
    -- The right button shows the recruits first, as long as it is down.
    if e.right and G.enabled("dwelling_hint") then
        local text, pictures = Dwellings.recruits(site, player)
        if text then W.ui:popup(text, pictures) end
    end
    if not W.ui:ask(deal.question, deal.pictures) or not player:take(R.mithril, deal.price) then return end
    if not deal.build() then
        player:give(R.mithril, deal.price)
        r.handled = false
    end
end

-- ----------------------------------------------------------- university

-- An improved university teaches a second rank after the ordinary visit.
local function study(e: E.Visited, _: E.VisitedResult)
    local hero, school = e.hero, e.object
    if not hero or not school or school.site ~= O.university or not improved:on(school) then return end
    local owner = hero.owner
    if not owner then return end
    local lessons: {C.Skill} = {}
    for slot = 0, 3 do
        local id = school:course(slot)
        if id >= 0 and hero:skill(id) == C.mastery.basic and not table.find(lessons, id) and #lessons < 2 then
            table.insert(lessons, id)
        end
    end
    if #lessons == 0 then return end
    local price, ui = 3000, W.ui
    if not e.human then
        if owner:take(R.gold, price) then hero:setSkill(lessons[1], C.mastery.advanced) end
        return
    end
    if owner:resource(R.gold) < price then
        ui:message(words.lessonCost({gold = price}), {R.gold, price})
        return
    end
    if not ui:ask(words.buyLesson({gold = price}), {R.gold, price}) then return end
    local choice = 1
    if #lessons == 2 then
        local picked = ui:choose(words.chooseSkill(), {C.picture.secondarySkill, N.skillPicture(lessons[1], C.mastery.advanced),
            C.picture.secondarySkill, N.skillPicture(lessons[2], C.mastery.advanced)}, false)
        if not picked then return end
        choice = picked
    end
    local id = lessons[choice]
    if owner:take(R.gold, price) and hero:setSkill(id, C.mastery.advanced) then
        ui:refresh()
        ui:message(words.learned({skill = G.name("skill", id)}), {C.picture.secondarySkill, N.skillPicture(id, C.mastery.advanced)})
    end
end

-- -------------------------------------------------------------- reading

local function hint(e: E.Looking, r: E.LookingResult)
    local site = e.object
    if not site then return end
    local kind = site.site
    if kind == O.mine then
        if e.popup then return end
        if Laws.shield:on(site) then
            r.text = words.protectedMine() .. " " .. r.text
        elseif boost:get(site) > 0 then
            r.text = words.doubleYield() .. " " .. r.text
        end
    elseif improved:on(site) then
        if kind == O.university then
            r.text = words.advanced() .. " " .. r.text
        elseif kind == O.windmill or kind == O.waterWheel then
            r.text = words.doubleYield() .. " " .. r.text
        end
    end
end

-- A right click on the button of the Kingdom Overview.
-- The report of the Advanced Classes answers the same click and goes first.
local function balance(_: E.Clicked, r: E.ClickedResult)
    local player = W.game.current
    if not player or G.enabled("advanced_classes") then return end
    local ui, bars = W.ui, player:resource(R.mithril)
    r.handled = true
    if not ui:ask(if bars == 1 then words.oneBar() else words.manyBars({balance = bars}), {R.mithril, bars}) then return end
    local first, further = "", ""
    for level = 1, 7 do
        first ..= " " .. tostring(trainingPrice(level, false))
        further ..= " " .. tostring(trainingPrice(level, true))
    end
    ui:message(words.prices({first = first, further = further}), {R.mithril, 0})
end

return table.freeze({
    prepare = prepare, week = week, firstDay = firstDay, mineYield = mineYield, dawn = dawn,
    click = click, study = study, hint = hint, balance = balance,
})
