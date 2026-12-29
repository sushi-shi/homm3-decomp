--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local A = require("./class_traits")
local Adventure = require("./class_adventure")
local words = T.advanced_classes.adventure

-- Each pass visits its heroes in game order. Later passes can see earlier
-- recruits, and the calendar is announced after the last award.
local growth, firebird, estates, statue, pendant, stores, glyph = 1, 2, 3, 4, 5, 6, 7
local monday = {growth, firebird, estates, statue, pendant}
local daily = {estates}

local function begins(e: E.Turn): boolean
    return e.phase == "begin" and e.day > 1 and e.subject == "summary" and not e.afterActors
end

local function morning(e: E.Turn, r: E.TurnResult)
    if not begins(e) then return end
    r.walk = "actors"
    local passes = if e.weekday == 1 then monday else daily
    r.actors.count = #passes
    for i, token in ipairs(passes) do r.actors.passes[i - 1].token = token end
end

local function income(e: E.Turn, r: E.TurnResult)
    if not begins(e) or not e.first then return end
    r.walk = "actors"
    r.actors.scope = "all"
    r.actors.count = 1
    r.actors.passes[0].token = stores
end

local function followers(e: E.Turn, r: E.TurnResult)
    if not begins(e) or e.weekday ~= 1 then return end
    r.walk = "actors"
    r.actors.count = 1
    r.actors.passes[0].token = glyph
end

local limits = {
    {25, 15, 10, 8, 6, 4, 1},
    {30, 20, 14, 11, 8, 6, 1},
    {40, 25, 18, 14, 10, 8, 2},
    {50, 30, 21, 17, 12, 10, 2},
    {60, 35, 25, 20, 15, 12, 3},
    {70, 40, 30, 25, 20, 15, 4},
}

local function reinforce(e: E.TurnActor, r: E.TurnActorResult, slot: number, amount: number)
    local gain = math.min(amount, 2147483647 - e.army[slot].count)
    if gain <= 0 then return end
    r.action = "supply"
    r.troops[slot] = gain
end

local function gather(e: E.TurnActor, r: E.TurnActorResult)
    local h = e.leader
    if h.career.path ~= A.Explorer or h.career.level ~= 5 then return end
    local rank = Adventure.growthRank(h)
    for i = 0, 6 do
        local group = e.army[i]
        if group.unit < 0 or group.level < 0 or group.level >= 7 then continue end
        local recruits = G.measure("growth", group.count, {rank = rank})
        reinforce(e, r, i, math.min(recruits, limits[rank + 1][group.level + 1]))
    end
    r.trackGrowth = r.action == "supply"
end

local function companion(e: E.TurnActor, r: E.TurnActorResult)
    local empty = -1
    for i = 0, 6 do
        local group = e.army[i]
        if group.unit == C.creature.firebird then
            reinforce(e, r, i, 1)
            return
        end
        if group.count == 0 and empty < 0 then empty = i end
    end
    if empty >= 0 then
        r.action = "supply"
        r.slot = empty
        r.join.unit = C.creature.firebird
        r.join.count = 1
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

local function collect(inventory: E.Inventory, r: E.TurnActorResult)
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

local function grant(e: E.TurnActor, r: E.TurnActorResult)
    local h = e.leader
    if e.token == growth then
        gather(e, r)
    elseif e.token == firebird then
        if h.hero == 130 and h.level >= 5 then companion(e, r) end
    elseif e.token == estates then
        if A.oneOf(h.hero, {15, 18, 47, 52, 79, 94, 143}) then
            r.action = "supply"
            r.goods[G.roll(R.wood, R.gems)] = if h.hero == 94 then h.level // 10 + 1 else 1
        end
    elseif e.token == statue and h.worn[I.statueOfLegion] then
        for i = 0, 6 do
            if e.army[i].living then reinforce(e, r, i, A.percent(e.army[i].count, 3)) end
        end
    elseif e.token == pendant and h.worn[I.pendantOfTotalRecall] then
        r.action = "supply"
        r.experience = math.clamp(2147483647 - e.hero.experience, 0, 1000)
        r.prompt.kind = "notice"
        r.prompt.count = 1
        r.prompt.pictures[0].kind = 17
        r.prompt.pictures[0].number = r.experience
        r.prompt.text = words.recall({hero = e.hero.name})
    elseif e.token == stores then
        collect(e.hero.inventory, r)
    elseif e.token == glyph and h.worn[I.glyphOfGallantry] then
        local pool: {boolean} = {}
        for i = 0, 6 do
            local troop = e.army[i]
            pool[i] = troop.count > 0 and troop.level >= 0 and troop.level < 6
        end
        local slot = A.weighted(pool, 7)
        if slot < 0 then return end
        local troop = e.army[slot]
        local tier = troop.level + 1
        reinforce(e, r, slot, followerBase[tier] + G.roll(0, followerExtra[tier]))
        if r.troops[slot] == 0 then return end
        r.prompt.kind = "notice"
        r.prompt.text = words.followers({hero = e.hero.name, count = r.troops[slot], troops = G.name("units", troop.unit)})
    end
end

return table.freeze({morning = morning, income = income, followers = followers, grant = grant})
