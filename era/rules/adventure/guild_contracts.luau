--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local State = require("../api/state")
local words = T.freelancers
local unit, gold = C.creature, C.resource.gold

-- The creature of each company on offer plus one, zero for one that is gone.
local offers: {State.Global<C.Saved>} = {
    State.game("freelancers.offer.1"), State.game("freelancers.offer.2"), State.game("freelancers.offer.3"),
    State.game("freelancers.offer.4"), State.game("freelancers.offer.5"), State.game("freelancers.offer.6"),
}

-- What a hired company knows: the color that pays it plus one, and whom it
-- hunts. A hero's number plus one with the color he served at the time, or
-- below zero a kingdom. Zero is a company that lost its contract.
local employer = State.band("freelancers.employer") :: State.Saved<W.Object, C.Saved>
local quarry = State.band("freelancers.quarry") :: State.Saved<W.Object, C.Saved>
local lord = State.band("freelancers.lord") :: State.Saved<W.Object, C.Saved>

local function available(id: number): boolean
    if id >= unit.catapult and id <= unit.arrowTower then return false end
    if id >= unit.emissaryOfWar and id <= unit.emissaryOfLore then return false end
    if id >= unit.paladinA and id <= unit.astralSpiritD then return false end
    return id ~= unit.notUsed1 and id ~= unit.notUsed2 and id ~= unit.notUsed3 and id ~= unit.notUsed4
end

-- All guilds draw without replacement from the same weekly pool.
local function roster(_: E.DayStarted, _r: E.DayStartedResult)
    if W.game.weekday ~= C.weekday.monday then return end
    local pool: {number} = {}
    for id = unit.first, unit.last do
        local creature = W.game:creature(id)
        if creature and creature.wanders and available(id) then table.insert(pool, id) end
    end
    for _, offer in ipairs(offers) do
        if #pool == 0 then
            offer:set(0)
            continue
        end
        local choice = G.roll(1, #pool)
        offer:set(pool[choice] + 1)
        pool[choice] = pool[#pool]
        table.remove(pool)
    end
end

type Company = {
    read offer: State.Global<C.Saved>, read creature: C.Creature, read count: number, read cost: number,
    read line: string,
}

local function companies(): {Company}
    local list: {Company} = {}
    for _, offer in ipairs(offers) do
        local creature = W.game:creature(offer:get() - 1)
        if not creature then continue end
        local count = G.measure("growth", 0, {rank = W.game.day, level = creature.tier, low = 1, high = 4095})
        local cost = math.clamp(creature:cost(gold) * count // 25, 1, 2147483647 - 100000)
        table.insert(list, {
            offer = offer, creature = creature.id, count = count, cost = cost,
            line = words.price({count = count, gold = cost, unit = if count == 1 then creature.name else creature.plural}),
        })
    end
    return list
end

-- ------------------------------------------------------------ the prey

local function hostile(player: W.Player, other: W.Player?): boolean
    return other ~= nil and other.alive and other ~= player and not other:allied(player)
end

-- A hero inside a town is out of reach.
local function afield(hero: W.Hero, owner: W.Player): boolean
    for _, other in ipairs(owner.heroes) do
        if other == hero then return true end
    end
    return false
end

-- The company still has the contract it was hired for.
local function bound(band: W.Object): boolean
    local payer, target = W.game:player(employer:get(band) - 1), quarry:get(band)
    if not payer or target == C.saved.none then return false end
    if target < C.saved.none then return hostile(payer, W.game:player(-1 - target)) end
    local hero = W.game:hero(target - 1)
    local owner = if hero then hero.owner else nil
    return hero ~= nil and owner ~= nil and owner.color + 1 == lord:get(band) and hostile(payer, owner)
        and afield(hero, owner)
end

-- Enemy heroes on the level of the guild whom the player sees.
local function inSight(player: W.Player, z: number): {W.Hero}
    local list: {W.Hero} = {}
    for _, other in ipairs(W.game.players) do
        if not hostile(player, other) then continue end
        for _, hero in ipairs(other.heroes) do
            local square = hero.square
            if square and hero.z == z and player:sees(square) then table.insert(list, hero) end
        end
    end
    table.sort(list, function(a: W.Hero, b: W.Hero) return a.id < b.id end)
    return list
end

type Prey = {read hero: W.Hero?, read player: W.Player?}

-- Nothing if no prey was chosen.
local function chooseHero(player: W.Player, z: number): Prey?
    local targets = inSight(player, z)
    if #targets == 0 then
        W.ui:message(words.unavailable())
        return nil
    end
    local rows: {string} = {}
    for i, hero in ipairs(targets) do
        local owner = hero.owner
        if i > 64 or not owner then break end
        rows[i] = words.prey({hero = hero.name, kingdom = owner.colorName, x = hero.x, y = hero.y})
    end
    local row = W.ui:pick(words.chooseHero(), rows)
    return if row then {hero = targets[row], player = nil} else nil
end

local function chooseKingdom(player: W.Player): Prey?
    local colors: {number} = {}
    for _, other in ipairs(W.game.players) do
        if hostile(player, other) then table.insert(colors, other.color) end
    end
    local color = W.ui:flag(words.chooseKingdom(), "", colors)
    local kingdom = if color then W.game:player(color) else nil
    return if kingdom then {hero = nil, player = kingdom} else nil
end

-- ------------------------------------------------------------ the guild

-- A company musters on the square southwest of the guild's entrance G.
--   . G
--   H .
local function yard(guild: W.Object): W.Square?
    return W.game:square(guild.x - 1, guild.y + 1, guild.z)
end

local function send(square: W.Square, player: W.Player, company: Company, prey: Prey, cry: string): boolean
    if not square.clear or not square:place(C.object.monster, company.creature) then return false end
    local band = square.object
    if not band then return false end
    band.amount = company.count
    band.mood = C.mood.fights
    band.steadfast = true
    if not band:inscribe(cry) or not band:roam() or not band:pursue(W.game.size, prey.hero, prey.player) then
        band:remove()
        return false
    end
    employer:set(band, player.color + 1)
    local hero, kingdom = prey.hero, prey.player
    if hero then
        quarry:set(band, hero.id + 1)
        lord:set(band, if hero.owner then hero.owner.color + 1 else C.saved.none)
    elseif kingdom then
        quarry:set(band, -1 - kingdom.color)
    end
    return true
end

-- Whom a company shall hunt.
export type Aim = number
local aim = table.freeze({hero = 1, kingdom = 2, leave = 3})

local function hire(player: W.Player, square: W.Square)
    local ui = W.ui
    local foe = false
    for _, other in ipairs(W.game.players) do foe = foe or hostile(player, other) end
    if not foe then
        ui:message(words.noEnemy())
        return
    end
    local list = companies()
    if #list == 0 then
        ui:message(words.soldOut())
        return
    end
    local rows: {string} = {}
    for i, company in ipairs(list) do rows[i] = company.line end
    table.insert(rows, words.leave())
    local company = list[ui:pick(words.chooseCompany(), rows) or 0]
    if not company then return end
    if player:resource(gold) < company.cost then
        ui:message(words.tooPoor())
        return
    end
    local troops = company.count * 65536 + company.creature
    if not ui:ask(words.confirm(), {gold, company.cost, C.picture.monster, troops}) then return end

    while true do
        local hunt: Aim? = ui:pick(words.target(), {words.hero(), words.kingdom(), words.leave()})
        if hunt ~= aim.hero and hunt ~= aim.kingdom then return end
        local prey = if hunt == aim.hero then chooseHero(player, square.z) else chooseKingdom(player)
        if not prey then
            if ui:ask(words.newTarget()) then continue end
            return
        end
        local cry = ui:input(words.cryPrompt(), words.cry(), 63)
        if not cry then return end
        if player:resource(gold) < company.cost or not send(square, player, company, prey, cry) then
            ui:message(words.refund())
            return
        end
        player:take(gold, company.cost)
        company.offer:set(C.saved.none)
        local hero, kingdom = prey.hero, prey.player
        local note = if hero then words.huntHero({hero = hero.name})
            elseif kingdom then words.huntKingdom({kingdom = kingdom.colorName}) else ""
        ui:message(note, {gold, -company.cost - 100000, C.picture.monster, troops})
        return
    end
end

-- What brings a hero to the guild.
export type Business = number
local business = table.freeze({sell = 1, hire = 2, leave = 3})

-- Whether the visit is over. Selling troops is the guild's own business.
local function talk(player: W.Player, guild: W.Object): boolean
    local square = yard(guild)
    if not square then return false end
    local choice: Business? = W.ui:pick(words.welcome(), {words.sell(), words.hire(), words.leave()})
    if choice == business.sell then return false end
    if choice == business.hire then
        if square.clear and W.game.roamers < 48 then hire(player, square) else W.ui:message(words.busy()) end
    end
    return true
end

-- A company goes home when it meets heroes of the side that pays it.
local function recognized(band: W.Object, player: W.Player): boolean
    if band.roamer == C.row.none or not bound(band) then return false end
    local payer = W.game:player(employer:get(band) - 1)
    return payer ~= nil and (payer == player or payer:allied(player))
end

local function visit(e: E.Visiting, r: E.VisitingResult)
    local hero, object = e.hero, e.object
    local player = if hero then hero.owner else nil
    if not object or not player then return end
    if object.site == C.object.freelancersGuild then
        r.handled = e.human and talk(player, object)
    elseif object.kind == C.object.monster and recognized(object, player) then
        if e.human then W.ui:message(words.betrayed()) end
        object:remove()
        r.handled = true
    end
end

-- ------------------------------------------------------------- the hunt

-- A company that loses its contract turns on whoever is nearest.
local function review(_: E.DayStarted, _r: E.DayStartedResult)
    for _, band in ipairs(W.game.bands) do
        if employer:get(band) == C.saved.none or quarry:get(band) == C.saved.none or bound(band) then continue end
        quarry:set(band, C.saved.none)
        band:pursue(W.game.size)
    end
end

-- Whoever hunted one hero goes after the rest of that kingdom from then on.
local function strike(e: E.BandStrikes, _: E.BandStrikesResult)
    local band, owner = e.object, e.hero.owner
    if not owner or quarry:get(band) <= C.saved.none then return end
    quarry:set(band, -1 - owner.color)
    band:pursue(W.game.size, nil, owner)
    if band.inscription ~= "" then owner:message(band.inscription) end
end

return table.freeze({roster = roster, visit = visit, review = review, strike = strike})
