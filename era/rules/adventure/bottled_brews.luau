--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local V = require("../api/visit")

local words = T.potion_fountains
local site = V.sites
local icon = V.icon
type Brew = {site: number, name: string, effect: string, icons: {{number}}}
-- Each brew is offered to both sides before moving on to the next brew.
local flasks: {Brew} = {
    {site = site.hydromel, name = "Hydromel", effect = "+2 Attack and Defense",
        icons = {{icon.attack, 2}, {icon.defense, 2}, {0, 0}}},
    {site = site.berserker, name = "Berserker", effect = "+10 Attack, Luck 3 and no spell points",
        icons = {{icon.attack, 10}, {icon.luck, 3}, {icon.mana, 0}}},
    {site = site.venus, name = "Venus", effect = "Luck and Morale 3",
        icons = {{icon.luck, 3}, {icon.morale, 3}, {0, 0}}},
}

local function name(e: E.Landmark, r: E.LandmarkResult)
    for slot, brew in ipairs(flasks) do
        if brew.site == e.id then
            r.supplySlot = slot
            r.name = if e.id == site.hydromel then words.fortune() else words.name({brew = brew.name})
            if e.id == site.hydromel then
                r.attach = "fountainOfFortune"
                r.nativeHint = true
            elseif e.id == site.berserker then
                r.penaltySlot = 2
            end
            return
        end
    end
end

local function query(e: E.AdventureQuery, r: E.AdventureQueryResult)
    for _, brew in ipairs(flasks) do
        if brew.site == e.landmark.site then
            local left = e.landmark.personal[0]
            V.hint(e, r, words.doses({brew = brew.name, remaining = left}), if left < 3 then 900 else 0)
            return
        end
    end
end

local function bottle(e: E.Visit, r: E.VisitResult)
    for _, brew in ipairs(flasks) do
        if not V.claim(e, r, brew.site) then continue end
        r.personal[0] = 3
        for i, picture in ipairs(brew.icons) do
            if picture[1] ~= 0 then V.picture(r.pictures[i - 1], picture[1], picture[2]) end
        end
        r.prompt = words.bottled({brew = brew.name, effect = brew.effect, hero = e.heroName})
        return
    end
end

local function drink(e: E.BattlePrepare, r: E.BattlePrepareResult)
    if e.stage ~= "blessings" then return end
    local brew = flasks[1 + e.step // 2]
    local side = e.step % 2
    local leader = e.leaders[side]
    r.more = e.step < 5
    if leader.id < 0 then return end
    local remaining = leader.supplies[e.step // 2]
    if remaining == 0 or (not leader.human and brew.site == site.berserker) then return end

    r.recipient = side
    r.fountain = brew.site
    if brew.site == site.hydromel then
        r.change[0] = 2
        r.change[1] = 2
    elseif brew.site == site.venus then
        r.luck = 3
        r.morale = 3
    else
        r.luck = 3
        r.change[0] = 10
        r.sealMana = true
    end
    if not leader.human then return end
    for i, picture in ipairs(brew.icons) do
        V.picture(r.pictures[i - 1], picture[1], picture[2])
    end
    local prompt = words.drink({brew = brew.name, effect = brew.effect, hero = leader.hero, remaining = remaining})
    if brew.site ~= site.venus then prompt ..= "\n" .. words.mixingRisk() end
    r.prompt = prompt
end

local function mixture(e: E.BattleResult, r: E.BattleResultResult)
    if e.stage ~= "aftermath" or e.id < 0 or e.side < 0 or e.power <= 1 then return end
    -- The first two flasks contain Hydromel and Berserker.
    if not (e.spent[0] and e.spent[1]) then return end
    -- Reduce the fraction so a half chance still uses the original 0..1 draw.
    local chance = G.measure("chance", 0)
    local divisor, rest = 10000, chance
    while rest ~= 0 do
        divisor, rest = rest, divisor % rest
    end
    if G.roll(0, 10000 // divisor - 1) < (10000 - chance) // divisor then return end
    r.powerLost = 1
    if e.human then r.notice = words.powerLost({hero = e.hero}) end
end

return table.freeze({name = name, query = query, bottle = bottle, drink = drink, mixture = mixture})
