--!strict
local G = require("../api/game")
local Id = require("../api/ids")

-- A living filter limits this view to eligible troops already in the party.
local function grow(q: G.Day): G.Step<nil, G.World>?
    local hero = q.hero
    if not hero or q.day < 8 or (q.day - 1) % 7 ~= 0 then return nil end
    local rate = 2 * (hero.skills.leadership or 0)
    local grants: {G.World} = {}
    for _, id in ipairs(Id.creatures) do
        local count = (hero.troops[id] or 0) * rate // 100
        if count > 0 then grants[#grants + 1] = {op = "recruit", id = id, count = count} end
    end
    if #grants == 0 then return nil end
    return {effects = grants}
end

local function recruit(q: G.Day, enabled: boolean): G.Step<boolean, G.World>?
    local h = q.hero
    if not h or not enabled or q.day == 1 then return nil end
    local rank = h.skills.scouting or 0
    if rank == 0 then return nil end
    local count = 2 * rank - 1 + (h.worn.speculum or 0) + (h.worn.spyglass or 0)
    return {effects = {{op = "recruit", id = "rogue", count = count}}}
end

local function toggle(_: G.Use<nil>, enabled: boolean): G.Step<boolean, G.World>
    return {save = not enabled}
end

local function study(q: G.Day): G.Step<nil, G.Close>?
    local hero = q.hero
    if not hero or q.players < 2 or (q.levelLimit > 0 and hero.level >= q.levelLimit) then return nil end
    local blocks = hero.movement // 100
    local schools = if hero.town then hero.town.schools else 0
    local rank = hero.skills.learning or 0
    local xp = math.min(2147483647 - hero.experience, blocks * (10 * rank + schools * (5 + rank)))
    if xp <= 0 then return nil end
    return {effects = {
        {op = "pool", id = "movement", delta = -blocks * 100},
        {op = "advance", id = "experience", amount = xp},
    }}
end

local function practice(q: G.Day): G.Step<nil, G.World>?
    local hero = q.hero
    if not hero or q.day <= 1 or q.players < 2 or (q.levelLimit > 0 and hero.level >= q.levelLimit) then return nil end
    local xp = math.min(2147483647 - hero.experience, 100 * (hero.skills.learning or 0))
    if xp <= 0 then return nil end
    return {effects = {{op = "advance", id = "experience", amount = xp}}}
end

local function dividend(q: G.Day): G.Step<nil, G.World>?
    if not q.hero or q.day < 8 or (q.day - 1) % 7 ~= 0 then return nil end
    local count = 0
    for _, id in ipairs(Id.creatures) do count += q.hero.troops[id] or 0 end
    local gold = math.min(count * 15, 10000)
    if gold == 0 then return nil end
    return {effects = {{op = "resource", id = "gold", delta = gold}}}
end

-- Here a rank-three steward contributes fifteen percent of regular town income.
local function administer(q: G.Day): G.Step<nil, G.World>?
    if not q.hero then return nil end
    local rank = (q.hero.skills.estates or 0) + (if q.hero.specialty == "estates" then 1 else 0)
    local gold = (q.income.gold or 0) * rank // 20
    if gold == 0 then return nil end
    return {effects = {{op = "resource", id = "gold", delta = gold}}}
end

-- Opt-in reserve sale. The same published tariff applies to human and computer treasuries.
local function sell(q: G.Day): G.Step<nil,G.Close>?
    local wood = math.max(0, (q.funds.wood or 0) - 30)
    local gems = math.max(0, (q.funds.gems or 0) - 10)
    if wood+gems == 0 then return nil end
    local changes: {G.Close} = {{op="resource",id="gold",delta=wood*75 + gems*150}}
    if wood > 0 then
        local spent: G.Resource = {op="resource",id="wood",delta=-wood}
        changes[#changes+1] = spent
    end
    if gems > 0 then
        local spent: G.Resource = {op="resource",id="gems",delta=-gems}
        changes[#changes+1] = spent
    end
    return {effects=changes}
end
local sale: G.Rule = {initial=nil,dusk=sell}
local leadership: G.Rule = {initial = nil, dawn = grow}
local scouts: G.Rule<boolean> = {initial = true, use = toggle, dawn = recruit}
local learning: G.Rule = {initial = nil, dusk = study}
local daily: G.Rule = {initial = nil, dawn = practice}
local emblem: G.Rule = {initial = nil, dawn = dividend}
local steward: G.Rule = {initial = nil, dawn = administer}
return table.freeze({leadership = leadership, scouts = scouts, learning = learning, daily = daily, emblem = emblem, steward = steward, sale = sale})
