--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local Site = require("../api/site")
local State = require("../api/state")
local W = require("../api/world")
local journal = require("./cave_journal")
local terrain = require("./cave_terrain")
local words = require("../api/text").adventure_cave

local gold, gems = C.resource.gold, C.resource.gems
local rogue, picture = C.creature.rogue, C.picture
local recruits = 15

-- What the rogues have been paid for. The deed itself is done at once, except
-- for an ambush. The victims hear of it as their next turn begins, see
-- cave_mornings: the number of the mine's square, the hero who paid, both
-- counted from 1, and the artifact.
local robbed = State.player("adventure_cave.robbed") :: State.Saved<W.Player, C.Saved>
local buyer = State.hero("adventure_cave.buyer") :: State.Saved<W.Hero, C.Saved>
local stolen = State.hero("adventure_cave.stolen") :: State.Saved<W.Hero, C.Item>

-- An artifact that a rogue left for a hero with a full pack.
local treasure = State.hero("adventure_cave.treasure") :: State.Saved<W.Hero, C.Item>
-- The passages, a bit for each, in which this player was told of an obelisk.
local leads = State.player("adventure_cave.leads")

-- The day on which a hero last signed a contract in this cave.
local function signed(hero: W.Hero): State.Saved<W.Object>
    return State.object("adventure_cave.hired" .. tostring(hero.id))
end
-- What still lies under an obelisk for a player whose hero could not carry
-- it: two artifacts, each counted from 1, the second one times 256.
local function buried(owner: W.Player): State.Saved<W.Object, C.Saved>
    return State.object("adventure_cave.buried" .. tostring(owner.color))
end

-- In increasing order of the rogues' interest. Each group of ten
-- increases the price of theft by the base fee.
local booty = {
    C.item.speculum, C.item.spyglass, C.item.cloverOfFortune, C.item.cardsOfProphecy, C.item.ladybirdOfLuck, C.item.badgeOfCourage, C.item.crestOfValor, C.item.glyphOfGallantry, C.item.stoicWatchman, C.item.birdOfPerception, C.item.emblemOfCognizance, C.item.inexhaustableCartOfOre, C.item.inexhaustableCartOfLumber, C.item.everpouringVialOfMercury, C.item.orbOfSilt,
    C.item.orbOfDrivingRain, C.item.orbOfTempestuousFire, C.item.orbOfTheFirmament, C.item.sphereOfPermanence, C.item.orbOfVulnerability, C.item.endlessPurseOfGold, C.item.endlessBagOfGold, C.item.endlessSackOfGold, C.item.shacklesOfWar, C.item.orbOfInhibition, C.item.goldenBow, C.item.tomeOfFireMagic, C.item.tomeOfWaterMagic, C.item.tomeOfEarthMagic, C.item.tomeOfAirMagic,
}
local pockets = {C.item.blackshardOfTheDeadKnight, C.item.shieldOfTheYawningDead, C.item.skullHelmet, C.item.ribCage, C.item.quietEyeOfTheDragon, C.item.stillEyeOfTheDragon, C.item.pendantOfFreeWill, C.item.pendantOfTotalRecall, C.item.deadMansBoots, C.item.speculum}
local prizes = {{C.item.greaterGnollsFlail, C.item.shieldOfTheDamned, C.item.crownOfTheSupremeMagi, C.item.scalesOfTheGreaterBasilisk, C.item.armorOfWonder, C.item.redDragonFlameTongue, C.item.dragonboneGreaves, C.item.necklaceOfSwiftness, C.item.ringOfTheWayfarer, C.item.goldenBow}, {C.item.deadMansBoots, C.item.garnitureOfInterference, C.item.birdOfPerception, C.item.emblemOfCognizance, C.item.pendantOfDispassion, C.item.pendantOfTotalRecall, C.item.bootsOfPolarity, C.item.statesmansMedal, C.item.diplomatsRing, C.item.sphereOfPermanence}}

-- War machines and the spell book have these places.
local function carried(piece: W.Piece): boolean
    return piece.place < C.place.warMachine1 or piece.place > C.place.spellbook
end

-- The heroes of the other players, by number.
local function strangers(owner: W.Player): {W.Hero}
    local list: {W.Hero} = {}
    for _, other in ipairs(W.game.heroes) do
        local lord = other.owner
        if lord and lord.color ~= owner.color then table.insert(list, other) end
    end
    return list
end

-- The last gold mine on the map that belongs to another player.
local function richest(owner: W.Player): W.Object?
    local best: W.Object? = nil
    for _, mine in ipairs(W.game:objects(C.object.mine)) do
        local lord = mine.owner
        if mine.resource == gold and lord and lord.color ~= owner.color and robbed:get(lord) == C.saved.none
            and (not best or mine.id > best.id) then best = mine end
    end
    return best
end

-- The hero with the weakest army. Each stack is rounded for itself.
local function weakest(owner: W.Player): W.Hero?
    local best: W.Hero? = nil
    local least = 32767
    for _, other in ipairs(strangers(owner)) do
        local strength = 0
        for _, troop in ipairs(other.army.troops) do
            local creature = W.game:creature(troop.creature)
            if creature then strength += creature.health * troop.count // 10 end
        end
        if strength < least and buyer:get(other) == C.saved.none then best, least = other, strength end
    end
    return best
end

-- The hero who wears what the rogues like best.
local function loot(owner: W.Player): (W.Hero?, W.Piece?, number)
    local victim: W.Hero? = nil
    local prey: W.Piece? = nil
    local best = 0
    for _, other in ipairs(strangers(owner)) do
        if stolen:get(other) ~= C.saved.none then continue end
        for _, piece in ipairs(other.worn) do
            local interest = table.find(booty, piece.artifact) or 0
            if carried(piece) and interest > best then victim, prey, best = other, piece, interest end
        end
    end
    return victim, prey, best
end

type Contract = {name: string, fee: number, sign: () -> boolean}

local function contracts(hero: W.Hero, owner: W.Player, disposition: number): {Contract}
    local health = 0
    for _, troop in ipairs(hero.army.troops) do
        local creature = W.game:creature(troop.creature)
        if creature then health += creature.health * troop.count end
    end
    local favor = disposition + (if hero.army:count(rogue) > 0 then 1 else 0) + (if health > 2000 then 1 else 0)
    local list: {Contract} = {}
    local function offer(name: string, price: number, sign: () -> boolean)
        table.insert(list, {name = name, fee = G.measure("cost", price, {rank = favor}), sign = sign})
    end
    if hero.army:room(rogue) then
        offer(words.recruitRogues({count = recruits}), 1350, function()
            return hero.army:add(rogue, recruits)
        end)
    end
    local mine = richest(owner)
    if mine then
        local site: W.Object = mine
        offer(words.seizeMine(), 7500, function()
            local lord, guards = site.owner, site.guards
            if not lord then return false end
            if guards then
                for slot = 1, 7 do guards:set(slot, 0, 0) end
            end
            site:claim(owner)
            robbed:set(lord, site.id + 1)
            owner:reveal(site.square, 3)
            return true
        end)
    end
    local target = weakest(owner)
    if target then
        local victim: W.Hero = target
        offer(words.orderAmbush({hero = victim.name}), 4000, function()
            buyer:set(victim, hero.id + 1)
            return true
        end)
    end
    local wearer, prey, interest = loot(owner)
    if wearer and prey and hero.packRoom > 0 then
        local victim: W.Hero = wearer
        local piece: W.Piece = prey
        local item = piece.artifact
        offer(words.orderTheft({artifact = G.name("artifact", item), hero = victim.name}),
            3000 * (1 + (interest - 1) // 10), function()
                if not hero:stow(item) then return false end
                piece:remove()
                stolen:set(victim, item)
                return true
            end)
    end
    return list
end

local function obelisks(): {W.Object}
    local list = table.clone(W.game:objects(C.object.obelisk))
    table.sort(list, function(a: W.Object, b: W.Object): boolean return a.id < b.id end)
    return list
end

-- The last rogue begs for his life and tells of a treasure at an obelisk.
local function survivor(hero: W.Hero, owner: W.Player, at: number)
    local ui, list = W.ui, obelisks()
    if #list == 0 then return end
    if ui:ask(words.survivor()) then
        leads:set(owner, bit32.bor(leads:get(owner), bit32.lshift(1, at)))
        local stone = list[1 + 7 * at % #list]
        owner:reveal(stone.square, 3)
        ui:look(stone.square, 1500)
        local home = hero.square
        if home then ui:look(home, 0) end
        ui:message(words.treasureClue())
        return
    end
    local mood = if hero.id < C.hero.fion then -2 elseif hero.id < C.hero.yog then 2 else 0
    if mood ~= 0 then hero.moraleBonus = math.clamp(hero.moraleBonus + mood, -3, 3) end
    if hero.id >= C.hero.fion and G.roll(1, 4) == 1 then
        local item = pockets[1 + G.roll(0, #pockets - 1)]
        if journal.permitted(item) then
            if hero.packRoom > 0 then
                ui:message(words.abandoned(), {picture.artifact, item})
                hero:stow(item)
            else
                treasure:set(hero, item)
                ui:message(words.foundArtifact())
            end
            return
        end
    end
    ui:message(words.abandoned())
end

-- What a rogue left for this hero. False while the pack is full.
local function collect(hero: W.Hero): boolean
    local item = treasure:get(hero)
    if item == C.item.spellbook then return true end
    if hero.packRoom < 1 then return Site.refuse(words.fullBackpack()) end
    treasure:set(hero, C.saved.none)
    if journal.permitted(item) then
        W.ui:message(words.collectTreasure(), {picture.artifact, item})
        hero:stow(item)
    else
        W.ui:message(words.collectTreasure())
    end
    return true
end

-- What a hero answers the rogues. From the second on it is one of their contracts.
export type Dealing = number
local dealing = table.freeze({fight = 1, contract = 2})

-- True when the rogues are gone from the passage.
local function hideout(hero: W.Hero, cave: W.Object, owner: W.Player, at: number, disposition: number): boolean
    local ui = W.ui
    local asleep = G.roll(0, 5) == 5
    local count = if asleep then 100 else 200
    local rows = {words.fightRogues({count = count, troops = G.name("units", rogue)})}
    local hired = signed(hero)
    local offers: {Contract} = if hired:get(cave) == W.game.day then {} else contracts(hero, owner, disposition)
    for _, contract in ipairs(offers) do
        table.insert(rows, words.contractPrice({gold = contract.fee, job = contract.name}))
    end
    local row: Dealing? = ui:pick(if asleep then words.sleepingRogues() else words.rogueContract(), rows)
    if not row then return false end
    if row > dealing.fight then
        local contract = offers[row - 1]
        if owner:resource(gold) < contract.fee then
            ui:message(words.advancePayment())
        elseif contract.sign() then
            owner:take(gold, contract.fee)
            hired:set(cave, W.game.day)
            ui:message(words.contractSigned())
            ui:refresh()
        end
        return false
    end
    if not terrain.fight(hero, rogue, count, terrain.camp) then return false end
    local coins = journal.pay(owner, gold, 2000 + 100 * G.roll(0, 20))
    local stones = journal.pay(owner, gems, G.roll(3, 8))
    ui:message(words.robRogues(), {gold, coins, gems, stones})
    survivor(hero, owner, at)
    return true
end

-- Dig out what lies under an obelisk. What does not fit stays there.
local function dig(hero: W.Hero, stone: W.Object, owner: W.Player, pending: number, tell: boolean)
    local left, full = C.saved.none, false
    for i = 0, 1 do
        local item = bit32.extract(pending, 8 * i, 8) - 1
        if item < C.item.first then continue end
        if hero.packRoom > 0 and hero:stow(item) then
            if tell then W.ui:message(G.name("artifact", item), {picture.artifact, item}) end
        else
            left += bit32.lshift(item + 1, 8 * i)
            full = true
        end
    end
    buried(owner):set(stone, left)
    if full then W.ui:message(words.stillBuried()) end
end

-- A rogue who begged for his life told of a treasure at an obelisk. The
-- passage in the cave says at which one.
local function trail(e: E.Visiting, _: E.VisitingResult)
    local hero, stone = e.hero, e.object
    local owner = if hero then hero.owner else nil
    if not e.human or not hero or not stone or not owner or stone.site ~= C.object.obelisk then return end
    local pending = buried(owner):get(stone)
    if pending ~= C.saved.none then
        dig(hero, stone, owner, pending, true)
        return
    end
    local known = leads:get(owner)
    if known == 0 then return end
    local list = obelisks()
    for at = 0, 3 do
        local flag = bit32.lshift(1, at)
        if not bit32.btest(known, flag) or list[1 + 7 * at % #list].id ~= stone.id then continue end
        leads:set(owner, bit32.band(known, bit32.bnot(flag)))
        if G.roll(1, 5) == 1 then
            W.ui:message(words.falseClue())
            return
        end
        local coins, found = 2500 + 500 * G.roll(0, 5), 0
        local pictures: {number} = {}
        for i, choices in ipairs(prizes) do
            local item = choices[1 + G.roll(0, #choices - 1)]
            if journal.permitted(item) then
                found += bit32.lshift(item + 1, 8 * (i - 1))
                table.insert(pictures, picture.artifact)
                table.insert(pictures, item)
            else
                coins += 1000
            end
        end
        table.insert(pictures, 1, gold)
        table.insert(pictures, 2, journal.pay(owner, gold, coins))
        W.ui:message(words.trueClue(), pictures)
        dig(hero, stone, owner, found, false)
        W.ui:refresh()
        return
    end
end

return table.freeze({hideout = hideout, collect = collect, trail = trail})
