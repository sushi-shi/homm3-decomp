--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local words = T.trail_finds
local gold, ore, wood = C.resource.gold, C.resource.ore, C.resource.wood
local unit, picture = C.creature, C.picture

-- What a hero can find. Only a person meets the troops of a patrol or a camp.
export type Discovery = number
local discovery = table.freeze({
    nothing = 0, magicSpring = 1, buriedPurse = 2, smallCart = 3, largeCart = 4, recruits = 5, goodNews = 6,
    clover = 7, fieldManual = 8, shortcut = 9, lookout = 10, patrol = 11, camp = 12,
})

-- Preserve the usual 1200, 800 and 600 sided dice. A custom rate can
-- require a separate roll to keep all twelve finds equally likely.
local function draw(chance: number): Discovery
    if chance == 0 then return discovery.nothing end
    if chance >= 4 and 120000 % chance == 0 then
        return G.roll(discovery.magicSpring, 120000 // chance)
    end
    if G.roll(1, 10000) > chance then return discovery.nothing end
    return G.roll(discovery.magicSpring, discovery.camp)
end

local function excluded(id: C.Creature): boolean
    return (unit.notUsed1 <= id and id <= unit.notUsed4 and id % 2 == 0)
        or (unit.catapult <= id and id <= unit.arrowTower)
        or (unit.emissaryOfWar <= id and id <= unit.emissaryOfLore)
        or (unit.paladinA <= id and id <= unit.astralSpiritD)
end

-- Any creature up to the week's tier that is weaker than a Blood Dragon.
local function stray(): W.Creature?
    local game = W.game
    local week = (game.day - 1) // 7 + 1
    local tier = if week < 2 then 3 elseif week < 3 then 6 else 7
    local dragon = game:creature(unit.bloodDragon)
    local ceiling = if dragon and dragon.fightValue > 0 then dragon.fightValue else 12000
    local candidates: {W.Creature} = {}
    for id = unit.pikeman, unit.dracolich do
        if excluded(id) then continue end
        local one = game:creature(id)
        if one and one.bandHigh > 0 and one.tier >= 1 and one.tier <= tier
            and one.fightValue > 0 and one.fightValue < ceiling then
            table.insert(candidates, one)
        end
    end
    return if #candidates == 0 then nil else candidates[1 + G.roll(0, #candidates - 1)]
end

-- Recruits, a patrol or a camp. The computer's scouts only bring recruits.
local function meet(hero: W.Hero, human: boolean, scouts: number, n: Discovery)
    local found = stray()
    if not found then return end
    local count = if n == discovery.recruits then found.growth elseif n == discovery.patrol then found.bandLow else found.bandHigh
    if count <= 0 then return end
    local troops = if count == 1 then found.name else found.plural
    local pictures = {picture.secondarySkill, scouts, picture.monster, found.id}
    if n == discovery.recruits then
        if human then
            W.ui:message(words.recruits({count = count, hero = hero.name, troops = troops}), pictures)
        end
        hero:offerTroops(found.id, count)
        if human then W.ui:refresh() end
        return
    end
    local text = if n == discovery.patrol then words.patrol else words.camp
    if W.ui:ask(text({count = count, troops = troops}), pictures) then
        local owner = hero.owner
        hero:fight(found.id, count)
        if hero.owner == owner then W.ui:refresh() end
    end
end

-- Runs as the hero leaves a square, so the find lies on the ground behind.
local function find(e: E.Stepping, _: E.SteppingResult)
    local hero, here = e.hero, e.here
    if not hero or not here then return end
    local owner = hero.owner
    local rank: C.Mastery = hero:skill(C.skill.scouting)
    if not owner or here.terrain == C.terrain.water or not here.open or rank <= C.mastery.none then return end
    local human = owner.human
    local n = draw(G.measure("chance", 0, {rank = math.min(rank, 3)}))
    if n == discovery.nothing or n > discovery.camp or (not human and n > discovery.lookout) then return end

    local scouts = 3 * C.skill.scouting + 2 + rank
    if n == discovery.recruits or n > discovery.lookout then
        meet(hero, human, scouts, n)
        return
    end
    local function tell(text: string, kind: number?, number: number?)
        if not human then return end
        local pictures = {picture.secondarySkill, scouts}
        if kind and number then
            table.insert(pictures, kind)
            table.insert(pictures, number)
        end
        W.ui:message(text, pictures)
    end

    local name = {hero = hero.name}
    if n == discovery.magicSpring then
        tell(words.magicSpring(name), picture.mana, 20)
        hero.mana = math.min(32767, hero.mana + 20)
    elseif n == discovery.buriedPurse then
        local amount = G.roll(1, 25) * 100
        tell(words.buriedPurse(name), gold, amount)
        owner:give(gold, amount)
    elseif n <= discovery.largeCart then
        local kind = G.roll(C.resource.wood, C.resource.gems)
        local amount = G.roll(1, 3) + (if n == discovery.largeCart then 3 else 0)
        if kind == ore or kind == wood then amount *= 2 end
        tell(words.abandonedCart(name), kind, amount)
        owner:give(kind, amount)
    elseif n == discovery.goodNews then
        tell(words.goodNews(name), picture.goodMorale, 1)
        hero.moraleBonus = math.min(127, hero.moraleBonus + 1)
    elseif n == discovery.clover then
        tell(words.clover(name), picture.goodLuck, 1)
        hero.luckBonus = math.min(127, hero.luckBonus + 1)
    elseif n == discovery.fieldManual then
        local amount = (hero.level + G.roll(0, 20)) * 50
        tell(words.fieldManual(name), picture.experience, amount)
        hero:addExperience(amount)
    elseif n == discovery.shortcut then
        tell(words.shortcut(name))
        hero.movement += 400
    else
        tell(words.lookout(name))
        owner:reveal(here, 16 + 3 * rank)
    end
    if human then W.ui:refresh() end
end

return table.freeze({find = find})
