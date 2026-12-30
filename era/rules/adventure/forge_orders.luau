--!strict
local C = require("../api/catalog")
local G = require("../api/game")
local Site = require("../api/site")
local State = require("../api/state")
local W = require("../api/world")
local words = require("../api/text").artificer

local item, gold, mithril = C.item, C.resource.gold, C.resource.mithril
local largest = 2147483647
local daily = 2
-- The last day with a job at each workshop, and the jobs of that day.
local worked = State.object("artificer.day")
local jobsDone = State.object("artificer.jobs")

-- Most upgrades advance one place in the artifact list. Exceptions
-- specify the result explicitly. Prices are for the first job of the day.
type Upgrade = {read cost: number, read bars: number?, read to: C.Item?}
local upgrades: {[C.Item]: Upgrade} = {
    [item.centaursAxe] = {cost = 1000}, [item.shieldOfTheDwarvenLords] = {cost = 1000},
    [item.helmOfTheAlabasterUnicorn] = {cost = 1000},
    [item.breastplateOfPetrifiedWood] = {cost = 1000}, [item.collarOfConjuring] = {cost = 1000},
    [item.legsOfLegion] = {cost = 1000},
    [item.blackshardOfTheDeadKnight] = {cost = 1500}, [item.shieldOfTheYawningDead] = {cost = 1500},
    [item.skullHelmet] = {cost = 1500}, [item.ribCage] = {cost = 1500},
    [item.amuletOfTheUndertaker] = {cost = 1500}, [item.garnitureOfInterference] = {cost = 1500},
    [item.bowOfElvenCherrywood] = {cost = 1500}, [item.birdOfPerception] = {cost = 1500},
    [item.statesmansMedal] = {cost = 1500}, [item.charmOfMana] = {cost = 1500},
    [item.hipsOfLegion] = {cost = 1500},
    [item.greaterGnollsFlail] = {cost = 2000}, [item.bucklerOfTheGnollKing] = {cost = 2000},
    [item.helmOfTheChaos] = {cost = 2000}, [item.scalesOfTheGreaterBasilisk] = {cost = 2000},
    [item.armorOfWonder] = {cost = 2000, bars = 2}, [item.quietEyeOfTheDragon] = {cost = 2000},
    [item.dragonboneGreaves] = {cost = 2000},
    [item.ringOfConjuring] = {cost = 2000}, [item.torsoOfLegion] = {cost = 2000},
    [item.ogresClubOfHavoc] = {cost = 2500}, [item.targOfTheRampagingOgre] = {cost = 2500},
    [item.crownOfTheSupremeMagi] = {cost = 2500}, [item.tunicOfTheCyclopsKing] = {cost = 2500},
    [item.endlessPurseOfGold] = {cost = 2500, to = item.endlessBagOfGold}, [item.armsOfLegion] = {cost = 2500},
    [item.redDragonFlameTongue] = {cost = 3000}, [item.dragonWingTabard] = {cost = 3000},
    [item.vampiresCowl] = {cost = 3000}, [item.surcoatOfCounterpoise] = {cost = 3000},
    [item.bowstringOfTheUnicornsMane] = {cost = 3000}, [item.stoicWatchman] = {cost = 3000},
    [item.diplomatsRing] = {cost = 3000}, [item.talismanOfMana] = {cost = 3000},
    [item.endlessBagOfGold] = {cost = 3000, to = item.endlessSackOfGold},
    [item.sandalsOfTheSaint] = {cost = 4000, bars = 4}, [item.dragonScaleShield] = {cost = 4000},
    [item.necklaceOfDragonteeth] = {cost = 4000},
    [item.ringOfVitality] = {cost = 4000, to = item.vialOfLifeblood},
    [item.ringOfLife] = {cost = 4000, to = item.vialOfLifeblood},
    [item.stillEyeOfTheDragon] = {cost = 5000, bars = 1, to = item.pendantOfCourage},
    [item.necklaceOfOceanGuidance] = {cost = 5000, to = item.seaCaptainsHat},
    [item.celestialNecklaceOfBliss] = {cost = 6000, bars = 6},
    [item.swordOfHellfire] = {cost = 7500, bars = 1}, [item.shieldOfTheDamned] = {cost = 7500, bars = 1},
    [item.hellstormHelmet] = {cost = 7500, bars = 1}, [item.breastplateOfBrimstone] = {cost = 7500, bars = 1},
    [item.equestriansGloves] = {cost = 7500, bars = 3, to = item.bootsOfSpeed},
    [item.lionsShieldOfCourage] = {cost = 8000, bars = 8},
    [item.ringOfTheWayfarer] = {cost = 8000, to = item.capeOfVelocity},
    [item.necklaceOfSwiftness] = {cost = 8000, to = item.capeOfVelocity},
    [item.swordOfJudgement] = {cost = 10000, bars = 10},
    [item.recantersCloak] = {cost = 10000, bars = 5, to = item.orbOfInhibition},
}

local swaps = {
    {ids = {item.cloverOfFortune, item.cardsOfProphecy, item.ladybirdOfLuck}, cost = 1000, bars = 0},
    {ids = {item.badgeOfCourage, item.crestOfValor, item.glyphOfGallantry}, cost = 1000, bars = 0},
    {ids = {item.speculum, item.spyglass}, cost = 1000, bars = 0},
    {ids = {
        item.orbOfTheFirmament, item.orbOfSilt, item.orbOfTempestuousFire, item.orbOfDrivingRain
    }, cost = 2500, bars = 1},
    {ids = {item.spiritOfOppression, item.hourglassOfTheEvilHour}, cost = 1500, bars = 0},
    {ids = {
        item.tomeOfFireMagic, item.tomeOfAirMagic, item.tomeOfWaterMagic, item.tomeOfEarthMagic
    }, cost = 10000, bars = 10},
    {ids = {item.ringOfVitality, item.ringOfLife}, cost = 2500, bars = 0},
    {ids = {item.pendantOfLife, item.pendantOfDeath}, cost = 1000, bars = 1},
    {ids = {
        item.everflowingCrystalCloak, item.ringOfInfiniteGems, item.everpouringVialOfMercury,
        item.eversmokingRingOfSulfur
    }, cost = 2500, bars = 0},
    {ids = {item.inexhaustableCartOfOre, item.inexhaustableCartOfLumber}, cost = 1500, bars = 0},
}
local recipes = {
    {pieces = {item.quietEyeOfTheDragon, item.stillEyeOfTheDragon}, to = item.dragonEyeRing, cost = 5000, bars = 5},
    {pieces = {
        item.cloverOfFortune, item.cardsOfProphecy, item.ladybirdOfLuck, item.badgeOfCourage, item.crestOfValor,
        item.glyphOfGallantry
    }, to = item.pendantOfCourage, cost = 2500, bars = 0},
    {pieces = {
        item.orbOfTheFirmament, item.orbOfSilt, item.orbOfTempestuousFire, item.orbOfDrivingRain
    }, to = item.orbOfVulnerability, cost = 10000, bars = 10},
}

type Service = "improve" | "exchange" | "combine" | "craft"
-- An order uses up worn or packed pieces and brings one artifact.
type Job = {
    read uses: {W.Piece}, read from: C.Item, read to: C.Item, read cost: number, read bars: number, read combines: boolean,
}

local function tradable(id: number): boolean
    return id >= item.centaursAxe and id ~= item.artifactLock and id ~= item.highlightedSlot
end

local function worth(id: number): number
    local one = W.game:artifact(id)
    return if one then one.price else 0
end

local function allowed(id: number): boolean
    local one = W.game:artifact(id)
    return one ~= nil and not one.banned and not one.disabled
end

-- What the hero wears on the head, the body, the hands, the fingers and
-- so on, without war machines and the book.
local function gear(hero: W.Hero): {W.Piece}
    local list: {W.Piece} = {}
    for _, piece in ipairs(hero.worn) do
        if piece.place <= C.place.misc4 or piece.place == C.place.misc5 then table.insert(list, piece) end
    end
    return list
end

local function find(hero: W.Hero, id: number): W.Piece?
    for _, pieces in ipairs({gear(hero), hero.pack}) do
        for _, piece in ipairs(pieces) do
            if piece.artifact == id then return piece end
        end
    end
    return nil
end

local function improvements(hero: W.Hero): {Job}
    local list: {Job} = {}
    for _, piece in ipairs(gear(hero)) do
        local from = piece.artifact
        local upgrade = upgrades[from]
        if not upgrade then continue end
        local to = upgrade.to or from + 1
        if not allowed(to) then continue end
        local cost = upgrade.cost
        if G.enabled("enhanced_artifacts") and (from == item.collarOfConjuring or from == item.ringOfConjuring) then
            cost += cost // 2
        end
        if G.enabled("artifact_boost")
            and (from == item.garnitureOfInterference or from == item.surcoatOfCounterpoise) then cost += 1000 end
        table.insert(list, {uses = {piece}, from = from, to = to, cost = cost, bars = upgrade.bars or 0, combines = false})
    end
    return list
end

local function exchanges(hero: W.Hero): {Job}
    local list: {Job} = {}
    local enhanced = G.enabled("enhanced_artifacts")
    for _, piece in ipairs(gear(hero)) do
        local from = piece.artifact
        for _, group in ipairs(swaps) do
            if not table.find(group.ids, from) then continue end
            local cost = if enhanced and group.ids[1] == item.pendantOfLife then 7500 else group.cost
            local bars = if enhanced and group.ids[1] == item.orbOfTheFirmament then 3 else group.bars
            for _, to in ipairs(group.ids) do
                if to ~= from and allowed(to) then
                    table.insert(list, {uses = {piece}, from = from, to = to, cost = cost, bars = bars, combines = false})
                end
            end
        end
    end
    return list
end

local function combinations(hero: W.Hero): {Job}
    local list: {Job} = {}
    for _, recipe in ipairs(recipes) do
        local uses: {W.Piece} = {}
        for _, id in ipairs(recipe.pieces) do
            local piece = find(hero, id)
            if piece then table.insert(uses, piece) end
        end
        if #uses < #recipe.pieces or not allowed(recipe.to) then continue end
        local cost = if recipe.to == item.dragonEyeRing and G.enabled("enhanced_artifacts") then 7500 else recipe.cost
        table.insert(list, {uses = uses, from = item.none, to = recipe.to, cost = cost, bars = recipe.bars,
            combines = true})
    end
    return list
end

local function commissions(): {Job}
    local list: {Job} = {}
    local nothing: {W.Piece} = {}
    for _, id in ipairs({item.bootsOfSpeed, item.ringOfVitality}) do
        if allowed(id) then
            table.insert(list, {uses = nothing, from = item.none, to = id, cost = 3000, bars = 0, combines = false})
        end
    end
    return list
end

local function jobs(hero: W.Hero, service: Service): {Job}
    local list: {Job} = if service == "improve" then improvements(hero) elseif service == "exchange" then exchanges(hero)
        elseif service == "combine" then combinations(hero) else commissions()
    if G.enabled("mithril") then return list end
    -- Without Mithril its price is paid in gold. A second job on the same
    -- day doubles the bill.
    local price = G.measure("cost", 0)
    local billed: {Job} = {}
    for _, job in ipairs(list) do
        table.insert(billed, {uses = job.uses, from = job.from, to = job.to, combines = job.combines,
            cost = math.min(1073741823, job.cost + job.bars * price), bars = 0})
    end
    return billed
end

local function description(job: Job): string
    local result = G.name("artifact", job.to)
    return if job.from >= 0 then words.exchange({artifact = G.name("artifact", job.from), result = result}) else result
end

local function used(job: Job, piece: W.Piece): boolean
    for _, one in ipairs(job.uses) do
        if one == piece then return true end
    end
    return false
end

-- The pieces an order uses up can free a place for the result. If all of
-- its places are taken, the least valuable artifact goes into the pack.
local function displaced(hero: W.Hero, job: Job): W.Piece?
    local result = W.game:artifact(job.to)
    if not result then return nil end
    local least: W.Piece? = nil
    local taken = 0
    for _, piece in ipairs(gear(hero)) do
        if not result:goesOn(piece.place) or used(job, piece) then continue end
        taken += 1
        local id = piece.artifact
        if tradable(id) and (not least or worth(id) < worth(least.artifact)) then least = piece end
    end
    return if taken == result.places then least else nil
end

-- False if the order fell through.
local function order(hero: W.Hero, workshop: W.Object, owner: W.Player, job: Job): boolean
    local ui, today = W.ui, W.game.day
    local before = if worked:get(workshop) == today then jobsDone:get(workshop) else 0
    local cost, bars = job.cost * (before + 1), job.bars * (before + 1)
    if before >= daily or owner:resource(gold) < cost or owner:resource(mithril) < bars then
        ui:message(words.unavailable())
        return false
    end
    local spare = displaced(hero, job)
    local time = math.min(hero.movement, G.measure("duration", 0))
    if owner.human then
        local text = words.order({job = description(job)})
        if job.combines then
            text ..= "\n\n" .. words.ingredients()
            for _, piece in ipairs(job.uses) do text ..= "\n" .. G.name("artifact", piece.artifact) end
        end
        if spare then text ..= "\n" .. words.stow({artifact = G.name("artifact", spare.artifact)}) end
        text ..= "\n" .. words.spend({movement = time})
        local bill: {string} = {}
        for _, part in ipairs({{id = gold, amount = cost}, {id = mithril, amount = bars}}) do
            if part.amount > 0 then
                table.insert(bill, words.price({amount = part.amount, resource = W.game:resourceName(part.id)}))
            end
        end
        if not ui:ask(text .. "\n" .. table.concat(bill, ", ") .. "\n\n" .. words.continue()) then return false end
    end
    local room = hero.packRoom
    for _, piece in ipairs(job.uses) do
        if not piece.worn then room += 1 end
    end
    if spare and room < 1 then
        ui:message(words.packFull())
        return false
    end
    -- Removing a packed piece can move the ones behind it.
    for i = #job.uses, 1, -1 do job.uses[i]:remove() end
    if spare then
        local id = spare.artifact
        spare:remove()
        hero:stow(id)
    end
    if not hero:equip(job.to, true) then return false end
    worked:set(workshop, today)
    jobsDone:set(workshop, before + 1)
    owner:take(gold, cost)
    owner:take(mithril, bars)
    hero.movement -= time
    ui:refresh()
    return true
end

-- What the Artificer pays with.
export type Payment = number
local payment = table.freeze({gold = 1, mithril = 2})

local function sell(hero: W.Hero, owner: W.Player)
    local ui = W.ui
    local goods: {W.Piece} = {}
    local rows: {string} = {}
    for _, piece in ipairs(hero.pack) do
        local id = piece.artifact
        if not tradable(id) or worth(id) <= 0 then continue end
        table.insert(goods, piece)
        table.insert(rows, words.backpack({artifact = G.name("artifact", id), slot = piece.place}))
    end
    if #goods == 0 then
        ui:message(words.noArtifacts())
        return
    end
    local row = ui:pick(words.chooseSale(), rows)
    if not row then return end
    local id = goods[row].artifact
    local prices = {words.goldPrice({gold = G.measure("reward", worth(id))})}
    if G.enabled("mithril") then table.insert(prices, words.mithrilPrice({mithril = worth(id) // 4000 + 1})) end
    local way: Payment? = ui:pick(words.sellItem({artifact = G.name("artifact", id)}), prices)
    if not way then return end
    local currency = if way == payment.mithril then mithril else gold
    local amount = if way == payment.mithril then worth(id) // 4000 + 1 else G.measure("reward", worth(id))
    if amount <= 0 or owner:resource(currency) > largest - amount or not goods[row]:remove() then return end
    owner:give(currency, amount)
    ui:refresh()
    ui:message(words.sold({artifact = G.name("artifact", id)}))
end

local function serve(hero: W.Hero, workshop: W.Object, owner: W.Player)
    local ui = W.ui
    local services: {Service} = {"improve", "exchange", "combine", "craft"}
    while true do
        local row = ui:pick(words.commission(),
            {words.improveWorn(), words.exchangeWorn(), words.combine(), words.craft(), words.sell()})
        if not row then return end
        if row > #services then
            sell(hero, owner)
            continue
        end
        local list = jobs(hero, services[row])
        if #list == 0 then
            ui:message(words.noArtifacts())
            continue
        end
        local rows: {string} = {}
        for _, job in ipairs(list) do table.insert(rows, description(job)) end
        local chosen = ui:pick(words.chooseJob(), rows)
        if not chosen then return end
        if not order(hero, workshop, owner, list[chosen]) then return end
    end
end

-- The computer orders what raises the worth of its gear most.
local function choose(hero: W.Hero, owner: W.Player): Job?
    local best: Job? = nil
    local value = 0
    local rings: {W.Piece} = {}
    for _, piece in ipairs(gear(hero)) do
        if piece.place == C.place.rightRing or piece.place == C.place.leftRing then table.insert(rings, piece) end
    end
    local twins = #rings == 2 and rings[1].artifact == rings[2].artifact
    local services: {Service} = {"improve", "combine", "exchange"}
    for _, service in ipairs(services) do
        for _, job in ipairs(jobs(hero, service)) do
            if job.cost > owner:resource(gold) or job.bars > owner:resource(mithril) then continue end
            local gain = worth(job.to)
            for _, piece in ipairs(job.uses) do
                gain -= if job.combines then worth(piece.artifact) // 2 else worth(piece.artifact)
            end
            if service == "exchange" and twins and job.from == rings[1].artifact then gain += 2500 end
            if gain > value then best, value = job, gain end
        end
    end
    return best
end

local function visit(hero: W.Hero, workshop: W.Object, owner: W.Player): boolean
    if owner.human then
        serve(hero, workshop, owner)
        return true
    end
    local job = choose(hero, owner)
    return job ~= nil and order(hero, workshop, owner, job)
end

return Site.define("artificer", {{
    subtype = C.landmark.workshop, name = words.name, visit = visit,
    hint = function(): string return words.time({movement = G.measure("duration", 0)}) end,
    worth = function(_: W.Hero, _: W.Object): number return 1200 end,
}})
