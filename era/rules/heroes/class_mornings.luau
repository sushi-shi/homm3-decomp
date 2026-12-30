--!strict
-- What heroes of the advanced classes gather on the first morning of a week,
-- and what their artifacts yield every day.
local E = require("../api/events")
local State = require("../api/state")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local A = require("./class_traits")
local words = T.advanced_classes.adventure
local game, ui = W.game, W.ui
local maxStock = 2147483647

local limits = {
    {25, 15, 10, 8, 6, 4, 1},
    {30, 20, 14, 11, 8, 6, 1},
    {40, 25, 18, 14, 10, 8, 2},
    {50, 30, 21, 17, 12, 10, 2},
    {60, 35, 25, 20, 15, 12, 3},
    {70, 40, 30, 25, 20, 15, 4},
}

-- The battles that an Adventurer has won in the complete set.
local victories = State.hero("careers.setVictories.2") :: State.Saved<W.Hero, C.Amount>
-- What the troops of each tier have gained by themselves, for the note about
-- the hero's class.
local gains: {State.Saved<W.Hero, C.Amount>} = {}
for tier = 1, 7 do gains[tier] = State.hero("class_mornings.gathered" .. tier) end

local function reinforce(troop: W.Troop, amount: number): number
    local more = math.clamp(amount, 0, maxStock - troop.count)
    if more > 0 then troop.count += more end
    return more
end

local function growthRank(hero: W.Hero): number
    for _, id in ipairs(A.sets.Traveler.items) do
        if not hero:wears(id) then return 0 end
    end
    return math.clamp(victories:get(hero) // 20, 0, 5)
end

local function gather(hero: W.Hero)
    local career = A.following(hero)
    if career.path ~= A.path.explorer or career.level ~= C.mastery.grandmaster then return end
    local rank = growthRank(hero)
    for _, troop in ipairs(hero.army.troops) do
        local creature = game:creature(troop.creature)
        local tier = if creature then creature.tier else 0
        if tier < 1 or tier > 7 then continue end
        local recruits = G.measure("growth", troop.count, {rank = rank})
        local more = reinforce(troop, math.min(recruits, limits[rank + 1][tier]))
        gains[tier]:set(hero, math.min(maxStock, gains[tier]:get(hero) + more))
    end
end

local function companion(hero: W.Hero)
    if hero.id == C.hero.ignissa and hero.level >= 5 then hero.army:add(C.creature.firebird, 1) end
end

local I, R = C.item, C.resource
local production = {
    [I.everflowingCrystalCloak] = {kind = R.crystal, yield = 1},
    [I.ringOfInfiniteGems] = {kind = R.gems, yield = 1},
    [I.everpouringVialOfMercury] = {kind = R.mercury, yield = 1},
    [I.inexhaustibleCartOfOre] = {kind = R.ore, yield = 2},
    [I.eversmokingRingOfSulfur] = {kind = R.sulfur, yield = 1},
    [I.inexhaustibleCartOfLumber] = {kind = R.wood, yield = 2},
    [I.endlessSackOfGold] = {kind = R.gold, yield = 1000},
    [I.endlessBagOfGold] = {kind = R.gold, yield = 750},
    [I.endlessPurseOfGold] = {kind = R.gold, yield = 500},
}

local function collect(hero: W.Hero, owner: W.Player)
    for _, piece in ipairs(hero.worn) do
        local source = production[piece.artifact]
        if source and (source.kind == R.wood or source.kind == R.ore) then owner:give(source.kind, 1) end
    end
    if G.enabled("backpack") then return end
    for _, piece in ipairs(hero.pack) do
        local source = production[piece.artifact]
        if source then
            owner:give(source.kind, source.yield)
        elseif piece.artifact == I.cornucopia then
            for _, kind in ipairs({R.crystal, R.gems, R.mercury, R.sulfur}) do owner:give(kind, 5) end
        end
    end
end

local estateHolders = {
    C.hero.caitlin, C.hero.jenova, C.hero.aine, C.hero.octavia, C.hero.nagash, C.hero.sephinroth, C.hero.grindan,
}
local function estates(hero: W.Hero, owner: W.Player)
    if not A.oneOf(hero.id, estateHolders) then return end
    owner:give(G.roll(R.wood, R.gems), if hero.id == C.hero.sephinroth then hero.level // 10 + 1 else 1)
end

local function statue(hero: W.Hero)
    if not hero:wears(I.statueOfLegion) then return end
    for _, troop in ipairs(hero.army.troops) do
        local creature = game:creature(troop.creature)
        if creature and creature.living then reinforce(troop, A.percent(troop.count, 3)) end
    end
end

local function pendant(hero: W.Hero, owner: W.Player)
    if not hero:wears(I.pendantOfTotalRecall) then return end
    local amount = math.clamp(maxStock - hero.experience, 0, 1000)
    if amount > 0 then hero:addExperience(amount, false) end
    if owner.present then ui:message(words.recall({hero = hero.name}), {C.picture.experience, amount}) end
end

local followerBase = {10, 7, 5, 3, 2, 1}
local followerExtra = {13, 10, 8, 6, 4, 2}

local function glyph(hero: W.Hero, owner: W.Player)
    if not hero:wears(I.glyphOfGallantry) then return end
    local pool: {W.Troop}, tiers: {number} = {}, {}
    for _, troop in ipairs(hero.army.troops) do
        local creature = game:creature(troop.creature)
        if not creature or creature.tier < 1 or creature.tier > 6 then continue end
        table.insert(pool, troop)
        table.insert(tiers, creature.tier)
    end
    if #pool == 0 then return end
    local pick = G.roll(1, #pool)
    local troop, tier = pool[pick], tiers[pick]
    local more = reinforce(troop, followerBase[tier] + G.roll(0, followerExtra[tier]))
    if more == 0 or not owner.present then return end
    ui:message(words.followers({hero = hero.name, count = more, troops = G.name("units", troop.creature)}))
end

type Gift = (W.Hero, W.Player) -> ()
local function each(player: W.Player, gift: Gift)
    for _, hero in ipairs(player.allHeroes) do
        if hero.owner == player then gift(hero, player) end
    end
end

-- Every gift goes round all heroes before the next one starts. The later ones
-- see the recruits and levels of the earlier.
local function morning(e: E.TurnStarted, _: E.TurnStartedResult)
    local player = e.player
    if not player or game.day == 1 then return end
    if game.weekday == C.weekday.monday then
        each(player, gather)
        each(player, companion)
    end
    each(player, estates)
    if game.weekday == C.weekday.monday then
        each(player, statue)
        each(player, pendant)
    end
    ui:refresh()
end

-- The artifacts of all players work before the first turn of the day.
local function income(e: E.TurnStarted, _: E.TurnStartedResult)
    if not e.first or game.day == 1 then return end
    for _, hero in ipairs(game.heroes) do
        local owner = hero.owner
        if owner and owner.alive then collect(hero, owner) end
    end
end

local function followers(e: E.TurnStarted, _: E.TurnStartedResult)
    local player = e.player
    if player and game.day > 1 and game.weekday == C.weekday.monday then each(player, glyph) end
end

local function gathered(hero: W.Hero, tier: number): number
    return gains[tier]:get(hero)
end

return table.freeze({morning = morning, income = income, followers = followers, gathered = gathered})
