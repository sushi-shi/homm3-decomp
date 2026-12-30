--!strict
local C = require("../api/catalog")
local G = require("../api/game")
local Site = require("../api/site")
local W = require("../api/world")
local Names = require("./landmark_sites")
local words = require("../api/text").junk_merchant

local item, unit, resource = C.item, C.creature, C.resource

type Reward = "materials" | "recruits" | "artifact" | "spell" | "power" | "vision" | "mana" | "experience"
-- Which resource, creature, artifact, spell or skill the reward is. The other
-- rewards need none.
export type Thing = number
local thing = table.freeze({none = 0})
type Trade = {read reward: Reward, read id: Thing, read amount: number}

local function trade(reward: Reward, id: Thing, amount: number): Trade
    return {reward = reward, id = id, amount = amount}
end

local function gold(amount: number): Trade
    return trade("materials", resource.gold, amount)
end

local recipes: {read [C.Item]: Trade?} = {
    [item.centaursAxe] = trade("recruits", unit.eliteCentaur, 50),
    [item.shieldOfTheDwarvenLords] = trade("recruits", unit.battleDwarf, 15),
    [item.bucklerOfTheGnollKing] = trade("artifact", item.targOfTheRampagingOgre, 1),
    [item.helmOfTheAlabasterUnicorn] = trade("materials", resource.gems, 5),
    [item.breastplateOfPetrifiedWood] = trade("power", C.primary.power, 1),
    [item.cloverOfFortune] = gold(1500),
    [item.cardsOfProphecy] = gold(1500),
    [item.ladybirdOfLuck] = gold(1500),
    [item.badgeOfCourage] = gold(1500),
    [item.crestOfValor] = gold(1500),
    [item.glyphOfGallantry] = gold(1500),
    [item.speculum] = trade("vision", thing.none, 30),
    [item.spyglass] = gold(1830),
    [item.amuletOfTheUndertaker] = gold(600),
    [item.vampiresCowl] = gold(2500),
    [item.deadMansBoots] = gold(2000),
    [item.surcoatOfCounterpoise] = gold(4000),
    [item.birdOfPerception] = trade("recruits", unit.royalGriffin, 15),
    [item.statesmansMedal] = trade("materials", resource.crystal, 10),
    [item.diplomatsRing] = trade("materials", resource.gems, 10),
    [item.ambassadorsSash] = trade("materials", resource.mercury, 10),
    [item.necklaceOfOceanGuidance] = trade("materials", resource.wood, 15),
    [item.angelWings] = trade("recruits", unit.supremeArchangel, 2),
    [item.charmOfMana] = trade("mana", thing.none, 0),
    [item.collarOfConjuring] = trade("spell", C.spell.muckAndMire, 1),
    [item.recantersCloak] = gold(2500),
    [item.spiritOfOppression] = gold(2000),
    [item.hourglassOfTheEvilHour] = gold(500),
    [item.sphereOfPermanence] = trade("experience", thing.none, 2000),
    [item.orbOfVulnerability] = trade("artifact", item.orbOfTheFirmament, 1),
    [item.pendantOfAgitation] = trade("spell", C.spell.lightningBolt, 1),
    [item.legsOfLegion] = trade("materials", resource.ore, 15),
}

local function rewardName(deal: Trade): string
    local id, amount = deal.id, deal.amount
    if deal.reward == "recruits" then
        return words.troops({count = amount, troops = G.name("units", id)})
    elseif deal.reward == "artifact" then
        return G.name("artifact", id)
    elseif deal.reward == "spell" then
        return words.learn({spell = G.name("spell", id)})
    elseif deal.reward == "power" then
        return words.power({points = amount})
    elseif deal.reward == "vision" then
        return words.vision({radius = amount})
    elseif deal.reward == "mana" then
        return words.mana({points = amount})
    elseif deal.reward == "experience" then
        return words.experience({amount = amount})
    end
    return words.resource({amount = amount, resource = Names.goods[id + 1]})
end

local function payable(hero: W.Hero, owner: W.Player, deal: Trade): boolean
    local id, amount = deal.id, deal.amount
    if deal.reward == "recruits" then
        local army = hero.army
        return army ~= nil and army:room(id)
    elseif deal.reward == "artifact" then
        local one = W.game:artifact(id)
        return one ~= nil and not one.banned and not one.disabled
    elseif deal.reward == "spell" then
        local one = W.game:spell(id)
        return one ~= nil and one.sold and hero.book and not hero:knows(id)
    elseif deal.reward == "power" then
        return math.max(hero:primary(id), hero:base(id)) < 99
    elseif deal.reward == "mana" then
        return hero.mana < 32767
    elseif deal.reward == "experience" then
        return hero.experience <= Names.maxInt - amount
    elseif deal.reward == "materials" then
        return owner:resource(id) <= Names.maxInt - amount
    end
    return true
end

local function pay(hero: W.Hero, owner: W.Player, merchant: W.Object, deal: Trade)
    local id, amount = deal.id, deal.amount
    if deal.reward == "materials" then
        owner:give(id, amount)
    elseif deal.reward == "vision" then
        local square = merchant.square
        if square then owner:reveal(square, amount) end
    elseif deal.reward == "mana" then
        hero.mana += amount
    elseif deal.reward == "recruits" then
        local army = hero.army
        if army then army:add(id, amount) end
    elseif deal.reward == "experience" then
        hero:addExperience(amount, true)
    elseif deal.reward == "artifact" then
        hero:stow(id)
    elseif deal.reward == "spell" then
        hero:teach(id)
    elseif deal.reward == "power" then
        hero:improve(id, amount)
    end
end

type Offer = {goods: W.Piece, key: number, deal: Trade, text: string}

-- One offer for each kind of artifact or scroll in the pack. "traded"
-- holds the kinds this visit has already dealt with.
local function offers(hero: W.Hero, owner: W.Player, traded: {[number]: boolean}, buyout: Trade): {Offer}
    local list: {Offer} = {}
    local listed = table.clone(traded)
    for _, goods in ipairs(hero.pack) do
        local id = goods.artifact
        local scroll = id == item.spellScroll
        local key = if scroll then 200 + goods.spell else id
        local recipe = if scroll then buyout else recipes[id]
        if not recipe or listed[key] or (scroll and goods.spell < 0) then continue end
        listed[key] = true
        local deal = recipe
        if not payable(hero, owner, deal) then
            if not payable(hero, owner, buyout) then continue end
            deal = buyout
        end
        if deal.reward == "mana" then
            deal = trade("mana", thing.none, G.measure("power", 0, {low = 1, high = 32767 - hero.mana}))
        end
        local name = if scroll then words.scroll({spell = G.name("spell", goods.spell)}) else G.name("artifact", id)
        table.insert(list, {
            goods = goods, key = key, deal = deal, text = words.offer({item = name, reward = rewardName(deal)}),
        })
    end
    return list
end

local function visit(hero: W.Hero, merchant: W.Object, owner: W.Player): boolean
    local human = owner.human
    local traded: {[number]: boolean} = {}
    local buyout = gold(G.measure("reward", 0, {low = 1}))
    local list = offers(hero, owner, traded, buyout)
    if #list == 0 then return Site.refuse(words.noGoods()) end
    while #list > 0 do
        local index: number? = 1
        if human then
            local rows: {string} = {}
            for _, one in ipairs(list) do table.insert(rows, one.text) end
            index = W.ui:pick(words.chooseTrade(), rows)
        end
        if not index then return true end
        local chosen = list[index]
        traded[chosen.key] = true
        if chosen.goods:remove() then pay(hero, owner, merchant, chosen.deal) end
        W.ui:refresh()
        list = offers(hero, owner, traded, buyout)
    end
    return true
end

return Site.define("junk_merchant", {{
    subtype = C.landmark.merchant, name = words.name, hint = words.hint, visit = visit,
    worth = function(hero: W.Hero, _: W.Object): number
        return if #hero.pack > 0 then 250 else 0
    end,
}})
