--!strict
local E = require("../api/events")
local Turn = require("../api/turn")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local A = require("./class_traits")
local Adventure = require("./class_adventure")
local words = T.advanced_classes.adventure

local limits = {
    {25, 15, 10, 8, 6, 4, 1},
    {30, 20, 14, 11, 8, 6, 1},
    {40, 25, 18, 14, 10, 8, 2},
    {50, 30, 21, 17, 12, 10, 2},
    {60, 35, 25, 20, 15, 12, 3},
    {70, 40, 30, 25, 20, 15, 4},
}

local function gather(e: E.TurnActor, r: E.TurnActorResult)
    local h = e.leader
    if h.career.path ~= A.Explorer or h.career.level ~= 5 then return end
    local rank = Adventure.growthRank(h)
    for i = 0, 6 do
        local group = e.army[i]
        if group.unit < 0 or group.level < 0 or group.level >= 7 then continue end
        local recruits = G.measure("growth", group.count, {rank = rank})
        Turn.reinforce(e, r, i, math.min(recruits, limits[rank + 1][group.level + 1]))
    end
    r.trackGrowth = r.action == "supply"
end

local function companion(e: E.TurnActor, r: E.TurnActorResult)
    if e.leader.hero == C.hero.ignissa and e.leader.level >= 5 then
        Turn.join(e, r, C.creature.firebird, 1)
    end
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

local function collect(e: E.TurnActor, r: E.TurnActorResult)
    local inventory = e.hero.inventory
    for slot = 0, #inventory.body - 1 do
        local item = production[inventory.body[slot]]
        if item and (item.kind == R.wood or item.kind == R.ore) then
            r.action = "supply"
            r.goods[item.kind] += 1
        end
    end
    if G.enabled("backpack") then return end
    for slot = 0, #inventory.pack - 1 do
        local id = inventory.pack[slot]
        local item = production[id]
        if item then
            r.action = "supply"
            r.goods[item.kind] += item.yield
        elseif id == I.cornucopia then
            r.action = "supply"
            for _, kind in ipairs({R.crystal, R.gems, R.mercury, R.sulfur}) do r.goods[kind] += 5 end
        end
    end
end

local followerBase = {10, 7, 5, 3, 2, 1}
local followerExtra = {13, 10, 8, 6, 4, 2}

local function estates(e: E.TurnActor, r: E.TurnActorResult)
    local h = e.leader
    if not A.oneOf(h.hero, {C.hero.caitlin, C.hero.jenova, C.hero.aine, C.hero.octavia, C.hero.nagash, C.hero.sephinroth, C.hero.grindan}) then return end
    r.action = "supply"
    r.goods[G.roll(R.wood, R.gems)] = if h.hero == C.hero.sephinroth then h.level // 10 + 1 else 1
end

local function statue(e: E.TurnActor, r: E.TurnActorResult)
    if not e.leader.worn[I.statueOfLegion] then return end
    for i = 0, 6 do
        if e.army[i].living then Turn.reinforce(e, r, i, A.percent(e.army[i].count, 3)) end
    end
end

local function pendant(e: E.TurnActor, r: E.TurnActorResult)
    if not e.leader.worn[I.pendantOfTotalRecall] then return end
    r.action = "supply"
    r.experience = math.clamp(2147483647 - e.hero.experience, 0, 1000)
    r.prompt.kind = "notice"
    r.prompt.count = 1
    r.prompt.pictures[0].kind = 17
    r.prompt.pictures[0].number = r.experience
    r.prompt.text = words.recall({hero = e.hero.name})
end

local function glyph(e: E.TurnActor, r: E.TurnActorResult)
    if not e.leader.worn[I.glyphOfGallantry] then return end
    local pool: {boolean} = {}
    for i = 0, 6 do
        local troop = e.army[i]
        pool[i] = troop.count > 0 and troop.level >= 0 and troop.level < 6
    end
    local slot = A.weighted(pool, 7)
    if slot < 0 then return end
    local troop = e.army[slot]
    local tier = troop.level + 1
    Turn.reinforce(e, r, slot, followerBase[tier] + G.roll(0, followerExtra[tier]))
    if r.troops[slot] == 0 then return end
    r.prompt.kind = "notice"
    r.prompt.text = words.followers({hero = e.hero.name, count = r.troops[slot], troops = G.name("units", troop.unit)})
end

-- Later passes see the recruits and level gains from earlier ones.
local schedule = Turn.schedule()
local morning = schedule.plan({fromDay = 2, passes = {
    {run = gather, weekday = 1},
    {run = companion, weekday = 1},
    {run = estates},
    {run = statue, weekday = 1},
    {run = pendant, weekday = 1},
}})
local income = schedule.plan({time = "firstPlayer", fromDay = 2, passes = {{run = collect}}})
local followers = schedule.plan({fromDay = 2, passes = {{run = glyph, weekday = 1}}})

return table.freeze({morning = morning, income = income, followers = followers, grant = schedule.apply})
