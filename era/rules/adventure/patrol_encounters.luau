--!strict
-- Whom a hero can meet at night. The terms were drawn when the encounter was
-- hidden, see patrol_routes, and stay as they are until somebody accepts or
-- declines.
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local State = require("../api/state")
local W = require("../api/world")
local Cards = require("./patrol_cards")
local Goods = require("./mission_goods")
local Hidden = require("./patrol_sites")
local Training = require("../battle/troop_training")
local Troops = require("./patrol_troops")
local words = require("../api/text").night_patrols

local unit, picture = C.creature, C.picture
local gold, mithril = C.resource.gold, C.resource.mithril
local largest = 2147483647

-- What a visitor offers, and what happens when the hero accepts. False from
-- `accept` leaves the encounter where it is.
type Deal = {read offer: Cards.Offer, read accept: () -> boolean, read again: boolean?}
type Site = Hidden.Site

local function room(owner: W.Player, resource: C.Resource): number
    return largest - math.max(0, owner:resource(resource))
end

local function face(id: Cards.Guest): Cards.Picture
    return {kind = Cards.motif.face, id = id}
end

local function many(id: C.Creature): string
    return G.name("units", id)
end

local function stash(hero: W.Hero, owner: W.Player, s: Site): Deal?
    local guard = W.game:creature(s.unit)
    if not guard or room(owner, s.resource) < s.quantity then return nil end
    if not owner.human and Troops.power(hero) // 2 < s.subtype * guard.fightValue then return nil end
    return {
        offer = {
            pick = true, look = true, visitor = {kind = picture.monster, id = s.unit},
            story = words.cache(), question = words.cachePrompt(),
            cards = {{kind = s.resource, id = Cards.detail.none, caption = tostring(s.quantity)},
                {kind = picture.monster, id = s.unit, caption = tostring(s.subtype)}},
        },
        accept = function()
            if owner.human and not hero:fight(s.unit, s.subtype) then return true end
            local found = math.min(s.quantity, room(owner, s.resource))
            owner:give(s.resource, found)
            if owner.human then W.ui:message(words.recovered(), {s.resource, found}) end
            return true
        end,
    }
end

local function useful(hero: W.Hero, id: C.Item): boolean
    return not hero:wears(id) and hero:packed(id) == 0 and hero:canWear(id)
end

local function merchant(hero: W.Hero, owner: W.Player, s: Site): Deal?
    if owner:resource(s.resource) < s.quantity then return nil end
    return {
        offer = {
            pick = useful(hero, s.subtype), look = true, visitor = face(Cards.guest.merchant + s.resource),
            story = words.merchant(), question = words.merchantPrompt(),
            cards = {{kind = picture.artifact, id = s.subtype, caption = "+1"},
                {kind = s.resource, id = Cards.detail.none, caption = "-" .. tostring(s.quantity)}},
        },
        accept = function()
            if not hero:equip(s.subtype, true) then
                if owner.human then W.ui:message(words.full()) end
                return false
            end
            owner:take(s.resource, s.quantity)
            return true
        end,
    }
end

-- The training of a stack and what it takes to reach the tenth rank.
local function drill(troop: W.Troop): (number, number)
    local creature = W.game:creature(troop.creature)
    if not creature or not G.enabled("stack_experience") then return 0, 0 end
    return Training.experience:get(troop),
        Training.pointsFor(Training.schedule(creature.id, creature.tier - 1), Training.grade.ace)
end

local function instructor(hero: W.Hero, owner: W.Player, s: Site): Deal?
    local troop = Troops.select(hero, s.subtype, s.variant, s.quantity ~= C.flag.no,
        function(one) return (drill(one)) end)
    local creature = if troop then W.game:creature(troop.creature) else nil
    if not troop or not creature then return nil end
    local learned, tenth = drill(troop)
    if tenth <= 0 or learned >= tenth then return nil end
    local missing = 100 - learned * 100 // tenth
    local purse, strength = owner:resource(gold), Troops.strength(troop)
    -- Cap the quote by the actual purse before multiplying by strength.
    if purse < 100 or strength > ((purse + 1) * 500 - 1) // missing then return nil end
    local price = math.max(100, strength * missing // 500)
    return {
        again = true,
        offer = {
            pick = price <= purse // 2 and troop.count >= 4 * (8 - creature.tier) ^ 2, look = true,
            visitor = face(Cards.guest.instructor + s.subtype),
            story = words.instructor(), question = words.instructorPrompt(),
            cards = {{kind = picture.monster, id = troop.creature, caption = tostring(troop.count)},
                {kind = picture.experience, id = Cards.detail.none, caption = "+" .. tostring(tenth - learned)},
                {kind = gold, id = Cards.detail.none, caption = "-" .. tostring(price)}},
        },
        accept = function()
            owner:take(gold, price)
            hero.movement = 0
            Training.experience:set(troop, tenth)
            return true
        end,
    }
end

local function mentor(hero: W.Hero, owner: W.Player, s: Site): Deal?
    local available = owner:resource(s.resource)
    local movement = G.measure("duration", 0, {level = s.variant})
    if available < s.quantity or movement > hero.movement or hero:primaryRoom(s.subtype) < s.variant then return nil end
    return {
        offer = {
            pick = s.quantity <= available // 2, look = true, visitor = face(Cards.guest.mentor + s.subtype),
            story = words.mentor({movement = movement}), question = words.mentorPrompt(),
            cards = {{kind = picture.primarySkillAttack + s.subtype, id = Cards.detail.none,
                    caption = "+" .. tostring(s.variant)},
                {kind = s.resource, id = Cards.detail.none, caption = "-" .. tostring(s.quantity)}},
        },
        accept = function()
            owner:take(s.resource, s.quantity)
            hero.movement = math.max(0, hero.movement - movement)
            hero:improve(s.subtype, s.variant)
            return true
        end,
    }
end

local function spirit(hero: W.Hero, owner: W.Player, s: Site): Deal?
    local mana = s.quantity * 20
    if hero.mana < mana or (not owner.human and hero.mana // 2 < mana) then return nil end
    return {
        offer = {
            pick = true, look = true, visitor = face(Cards.guest.spirit),
            story = words.spirit(), question = words.spiritPrompt(),
            cards = {{kind = picture.mana, id = Cards.detail.none, caption = "-" .. tostring(mana)},
                {kind = Cards.motif.goods, id = Cards.detail.none, caption = "?"}},
        },
        accept = function()
            hero.mana = math.max(0, hero.mana - mana)
            local pictures: {number} = {}
            for id: C.Resource = C.resource.first, if G.enabled("mithril") then mithril else gold do
                local amount = math.min(room(owner, id), G.roll(1, s.quantity + 1) * (if id == gold then 100 else 1))
                owner:give(id, amount)
                table.insert(pictures, id)
                table.insert(pictures, amount)
            end
            if owner.human then W.ui:message(words.revealed(), pictures) end
            return true
        end,
    }
end

local undead = {
    {unit.zombie, unit.zombieLord, unit.mummy},
    {unit.wight, unit.wraith, unit.ghost},
    {unit.vampire, unit.nosferatu, unit.nosferatu},
    {unit.lich, unit.powerLich, unit.powerLich},
    {unit.blackKnight, unit.blackLord, unit.nightmare},
    {unit.boneDragon, unit.ghostDragon, unit.ghostDragon},
    {unit.bloodDragon, unit.bloodDragon, unit.dracolich},
}
-- What a necromancer looks for in a stack: the lowest level, the most troops,
-- the least strength or the least training.
export type Taste = number
local taste = table.freeze({lowly = 0, numerous = 1, weak = 2, untrained = 3})
local orders: {Troops.Order} = {Troops.order.level, Troops.order.number, Troops.order.strength, Troops.order.training}

local function corpse(tier: number, variant: number, health: number): W.Creature?
    local game, id = W.game, undead[tier][variant + 1]
    local strongest = game:creature(unit.dracolich)
    if id == unit.dracolich and strongest and health < strongest.health then id = unit.bloodDragon end
    for _, choice in ipairs({id, undead[tier][1], unit.ghostDragon}) do
        local creature = game:creature(choice)
        if creature and creature.fightValue > 0 then return creature end
    end
    return nil
end

local function necromancer(hero: W.Hero, owner: W.Player, s: Site): Deal?
    local troop = Troops.select(hero, Troops.group.living, orders[s.subtype + 1], s.subtype ~= taste.numerous,
        function(one) return (drill(one)) end)
    local creature = if troop then W.game:creature(troop.creature) else nil
    if not troop or not creature then return nil end
    local tier = math.clamp(creature.tier - 1 + s.quantity, 1, 7)
    local risen = corpse(tier, s.variant, creature.health * troop.count)
    if not risen then return nil end
    local amount = math.min(32767, troop.count, Troops.strength(troop) // risen.fightValue + 1)
    return {
        again = true,
        offer = {
            pick = tier >= 3, look = true, visitor = face(Cards.guest.necromancer),
            story = words.necromancer(), question = words.necromancerPrompt(),
            cards = {{kind = picture.monster, id = creature.id, caption = "-" .. tostring(troop.count)},
                {kind = picture.monster, id = risen.id, caption = "+" .. tostring(amount)}},
        },
        accept = function()
            local slot = troop.slot
            hero.army:set(slot, 0, 0)
            hero.army:set(slot, risen.id, amount)
            if owner.human then
                W.ui:refresh()
                W.ui:message(words.transformed())
            end
            return true
        end,
    }
end

-- The resource of which the player has the least for a day.
local function scarce(owner: W.Player): C.Resource
    local resource: C.Resource, lowest = C.resource.wood, math.huge
    for id: C.Resource = C.resource.first, gold do
        local wealth = math.modf(owner:resource(id) / Goods.dailyProduction(id))
        if wealth < lowest then resource, lowest = id, wealth end
    end
    return resource
end

local function collector(hero: W.Hero, owner: W.Player, s: Site): Deal?
    -- Each kind of artifact has one chance, even with several of them.
    local candidates: {W.Piece} = {}
    local seen: {[number]: boolean} = {}
    for _, piece in ipairs(hero.pack) do
        local id = piece.artifact
        local artifact = if id >= C.item.centaursAxe and id <= C.item.pendantOfCourage and not seen[id]
            then W.game:artifact(id) else nil
        if artifact and artifact.price > 0 then
            seen[id] = true
            table.insert(candidates, piece)
        end
    end
    if #candidates == 0 then return nil end
    local piece = candidates[G.roll(1, #candidates)]
    local artifact = W.game:artifact(piece.artifact)
    if not artifact then return nil end
    local resource = scarce(owner)
    local cash = artifact.price * s.quantity // 100 * (3 + math.max(C.quality.treasure, artifact.quality)) // 4
    local common = resource == C.resource.wood or resource == C.resource.ore
    local amount = math.min(room(owner, resource),
        if resource == gold then cash // 500 * 500 else cash // (if common then 400 else 800))
    if amount <= 0 then return nil end
    return {
        offer = {
            pick = s.quantity >= 100, look = false, visitor = face(Cards.guest.collector),
            story = words.collector(), question = words.collectorPrompt(),
            cards = {{kind = picture.artifact, id = artifact.id, caption = "-1"},
                {kind = resource, id = Cards.detail.none, caption = "+" .. tostring(amount)}},
        },
        accept = function()
            piece:remove()
            owner:give(resource, amount)
            if owner.human then W.ui:message(words.paid()) end
            return true
        end,
    }
end

-- Troops who are surrounded. Their creature, counted from 1, and their number
-- while the battle for them lasts, then how many of them are left.
local ally = State.game("night_patrols.ally") :: State.Global<C.Saved>
local aided = State.game("night_patrols.aided")
local saved = State.game("night_patrols.saved")

-- True if the hero won.
local function relieve(hero: W.Hero, friend: C.Creature, count: number, enemy: C.Creature, enemies: number): boolean
    ally:set(friend + 1)
    aided:set(count)
    saved:set(0)
    local won = hero:fight(enemy, enemies)
    ally:set(C.saved.none)
    return won
end

-- What the hero takes from friends who all survived.
export type Gratitude = number
local gratitude = table.freeze({troops = 1, gold = 2})

local function conflict(hero: W.Hero, owner: W.Player, s: Site): Deal?
    local friend, enemy = W.game:creature(s.unit), W.game:creature(s.other)
    if not friend or not enemy or friend.fightValue <= 0 or enemy.fightValue <= 0 then return nil end
    local level = math.max(1, friend.tier)
    local count = math.clamp(3 * W.game.day // (level * level) + 1, 1, 32767)
    local force = count * friend.fightValue
    local enemies = math.min(32767, force * s.quantity // 3 // enemy.fightValue + 1)
    local reward = math.max(0, friend:cost(gold) // 2)

    -- The computer intervenes at twice the enemy strength and saves the
    -- entire party at five times. Survivors pay gold if they cannot join.
    local own, danger = Troops.power(hero), enemies * enemy.fightValue
    if not owner.human and own // 2 < danger then return nil end
    return {
        offer = {
            pick = true, look = true, visitor = {kind = picture.primarySkillAttack, id = Cards.detail.none},
            story = words.rescue({allies = many(s.unit), enemies = many(s.other)}), question = words.rescuePrompt(),
            cards = {{kind = picture.monster, id = s.unit, caption = tostring(count)},
                {kind = picture.primarySkillAttack, id = Cards.detail.none, caption = ""} :: Cards.Card,
                {kind = picture.monster, id = s.other, caption = tostring(enemies)}},
        },
        accept = function()
            if not owner.human then
                local all = own // 5 >= danger
                if all and Troops.house(hero, s.unit, count, force) then return true end
                owner:give(gold, math.min(room(owner, gold), (if all then count else count // 2) * reward))
                return true
            end
            if not relieve(hero, s.unit, count, s.other, enemies) then return true end
            local left = math.min(count, saved:get())
            if left < 1 then return true end
            local thanks = math.min(room(owner, gold), left * reward)
            if left == count and W.ui:choose(words.fullRescue(),
                {picture.monster, count * 65536 + s.unit, gold, thanks}, false) == gratitude.troops then
                if not hero.army:add(s.unit, count) then hero:offerTroops(s.unit, count) end
            else
                if left < count then W.ui:message(words.partialRescue(), {gold, thanks}) end
                owner:give(gold, thanks)
            end
            W.ui:refresh()
            return true
        end,
    }
end

-- The troops of the rescue battle: the enemies in two or three groups if they
-- divide evenly, and those in need in the middle of an open field.
local function surround(e: E.HeroFights, _: E.HeroFightsResult)
    local first = e.foe.troops[1]
    if ally:get() == C.saved.none or not first then return end
    local enemy, total = first.creature, 0
    for _, troop in ipairs(e.foe.troops) do total += troop.count end
    local groups = if total % 3 == 0 then 3 elseif total % 2 == 0 then 2 else 1
    for slot = 1, 7 do
        e.foe:set(slot,
            if slot <= groups then enemy else 0, -- bare number: an empty place, whatever the creature is
            if slot <= groups then total // groups else 0)
    end
end

local function clear(_: E.FieldLaid, r: E.FieldLaidResult)
    if ally:get() == C.saved.none then return end
    r.own = true
    r.tactics = false
end

-- The number of their stack, counted from 1.
local friends = State.battle("night_patrols.friends") :: State.Saved<W.Battle, C.Saved>
local function join(e: E.BattleSetup, _: E.BattleSetupResult)
    if ally:get() == C.saved.none then return end
    local stack = e.battle:summon(C.side.attacker, ally:get() - 1, aided:get(), 94)
    friends:set(e.battle, if stack then stack.id + 1 else C.saved.none)
end

-- Those raised for this battle only do not count.
local function count(e: E.BattleEnded, _: E.BattleEndedResult)
    if ally:get() == C.saved.none then return end
    local number = friends:get(e.battle)
    local stack = if number > C.saved.none then e.battle:stack(number - 1) else nil
    saved:set(if stack and stack.alive and stack.creature == ally:get() - 1
        then math.max(0, stack.count - stack.borrowed) else 0)
end

local hired = State.hero("night_patrols.company")
local function captives(hero: W.Hero, owner: W.Player, s: Site): Deal?
    local price = if owner.human then s.quantity else s.quantity // 2
    if owner:resource(gold) < price then return nil end
    return {
        offer = {
            pick = true, look = true, visitor = face(Cards.guest.captive),
            story = words.captives(), question = words.captivesPrompt(),
            cards = {{kind = picture.monster, id = unit.rogue, caption = tostring(s.subtype)},
                {kind = gold, id = Cards.detail.none, caption = "-" .. tostring(s.quantity)}},
        },
        accept = function()
            owner:take(gold, price)
            hired:set(hero, math.min(1000000, hired:get(hero) + s.subtype))
            if owner.human then W.ui:message(words.freed()) end
            return true
        end,
    }
end

-- In the order of the pictures and of the numbers in the saved game.
local encounters: {(W.Hero, W.Player, Site) -> Deal?} = {
    stash, merchant, instructor, mentor, spirit, necromancer, collector, conflict, captives,
}

-- Let the hero meet whom a square hides. True if there was somebody with an
-- offer, whatever became of it.
local function meet(hero: W.Hero, square: W.Square): boolean
    local site, owner = Hidden.at(square), hero.owner
    if not site or not owner then return false end
    local deal = encounters[site.kind](hero, owner, site)
    if not deal then return false end
    local ready = if owner.human then owner.present else deal.offer.pick
    if not ready then
        Hidden.forget(square)
        return true
    end
    while owner.human do
        local answer = Cards.ask(hero, site.kind - 1, deal.offer)
        if answer == "accept" then break end
        if answer == "decline" then
            Hidden.forget(square)
            return true
        end
        -- The army may have changed on the hero screen, and with it the terms.
        if deal.again then
            local next = encounters[site.kind](hero, owner, site)
            if not next then return true end
            deal = next
        end
    end
    -- The place is empty before a battle begins.
    Hidden.forget(square)
    if not deal.accept() then Hidden.hide(square, site) elseif owner.human then W.ui:refresh() end
    return true
end

return table.freeze({taste = taste, meet = meet, surround = surround, clear = clear, join = join, count = count})
