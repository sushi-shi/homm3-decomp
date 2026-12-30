--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local State = require("../api/state")

local function commonDivisor(a: number, b: number): number
    while b ~= 0 do
        a, b = b, a % b
    end
    return a
end

-- Four in five wares are treasures and the rest minor artifacts.
local function quality(): C.Quality
    local minor = G.measure("chance", 0)
    local step = commonDivisor(minor, 10000)
    return if G.roll(1, 10000 // step) * step > 10000 - minor then C.quality.minor else C.quality.treasure
end

-- A slot stays empty when the map allows no artifact of the quality drawn.
local function refill(ware: (number) -> C.Item, stock: (number, C.Item) -> boolean)
    for slot = 0, 6 do
        if ware(slot) >= C.item.first then continue end
        local class = quality()
        local id = W.game:drawArtifact(class)
        local item = if id then W.game:artifact(id) else nil
        if item and item.quality == class and item.price > 0 then stock(slot, item.id) end
    end
end

-- The merchants of all towns share one set of wares.
local function market(_: E.DayStarted, _: E.DayStartedResult)
    local game = W.game
    if game.weekday ~= C.weekday.monday then return end
    refill(function(slot) return game:ware(slot) end,
        function(slot, item) return game:setWare(slot, item) end)
    for _, shop in ipairs(game:objects(C.object.blackMarket)) do
        refill(function(slot) return shop:ware(slot) end,
            function(slot, item) return shop:setWare(slot, item) end)
    end
end

-- How long a mine lasts: the days of ore under it, or one of these. A mine that
-- appears later has no entry and never runs out.
export type Seam = number
local seam = table.freeze({dry = -1, endless = 0, lastDay = 1})
local ore = State.object("finite_mines.days") :: State.Saved<W.Object, Seam>

local function dig(_: E.DayStarted, _: E.DayStartedResult)
    local game = W.game
    local mines = game:objects(C.object.mine)
    if game.day == 1 then
        local depth = math.max(1, game.size // 36) + (if game.layers > 1 then 1 else 0)
        local least = G.measure("duration", 0, {rank = depth, low = 1, high = 1073741823})
        for _, mine in ipairs(mines) do
            if mine.resource >= C.resource.first then ore:set(mine, G.roll(least, 2 * least)) end
        end
        return
    end
    for _, mine in ipairs(mines) do
        if not mine.owner then continue end
        local days = ore:get(mine)
        if days > seam.lastDay then
            ore:set(mine, days - 1)
        elseif days == seam.lastDay then
            ore:set(mine, seam.dry)
            mine:close()
        end
    end
end

-- Anybody may see what is left of a claimed mine, at today's rate.
local function oreLeft(e: E.Looking, r: E.LookingResult)
    local mine = e.object
    if not e.popup or not mine or mine.site ~= C.object.mine or not mine.owner
        or mine.resource < C.resource.first then return end
    local lines = string.split(e.text, "\n")
    r.text = mine.name .. "\n    " .. (lines[2] or "")
    r.pictures[0].kind = mine.resource
    r.pictures[0].number = math.clamp(ore:get(mine) * mine.yield, 0, 2147483647)
end

-- A hero claims the site for the player. Bars of Mithril take the place of what
-- a garden or a mill would give.
local function harvest(e: E.Visiting, r: E.VisitingResult)
    local hero, place = e.hero, e.object
    local owner = if hero then hero.owner else nil
    if not place or not owner then return end
    local site, lord = place.site, place.owner
    local garden, mill = site == C.object.mysticalGarden, site == C.object.windmill
    if not garden and not mill and site ~= C.object.waterWheel and site ~= C.object.warehouse then return end
    if G.enabled("harvest_sites") and not (lord and lord.color == owner.color)
        and (not lord or not lord.alive or not owner:allied(lord)) then
        place:claim(owner)
        if e.human then W.ui:refresh() end
    end
    if (garden or mill) and place.resource == C.resource.mithril then
        local bars = place.amount
        r.handled = true
        if bars > 0 then place:collect(owner) end
        if e.human then
            W.ui:message(W.game:cell("advevent.txt",
                if garden then C.eventText.mysticalGarden else C.eventText.windmillResource, C.textColumn.first) or "",
                {C.resource.mithril, bars})
        end
    end
end

local weekly: {C.Object} = {C.object.mysticalGarden, C.object.waterWheel, C.object.windmill, C.object.warehouse}
local function sites(visit: (W.Object, W.Player) -> ())
    for _, kind in ipairs(weekly) do
        for _, site in ipairs(W.game:objects(kind)) do
            local owner = site.owner
            if owner then visit(site, owner) end
        end
    end
end

-- A lost player's flag comes down, whoever still flies it.
local function release(_: E.PlayerLost, _: E.PlayerLostResult)
    sites(function(site: W.Object, owner: W.Player)
        if not owner.alive then site:claim(nil) end
    end)
end

-- The people under a flag look out for its owner.
local sight = 3
local function watch(_: E.DayStarted, _: E.DayStartedResult)
    sites(function(site: W.Object, owner: W.Player)
        if owner.alive then owner:reveal(site.square, sight) end
    end)
end

local function delivery(_: E.WeekStarted, _: E.WeekStartedResult)
    sites(function(site: W.Object, owner: W.Player)
        if owner.alive then site:collect(owner) else site:claim(nil) end
    end)
end

return table.freeze({
    seam = seam, market = market, dig = dig, oreLeft = oreLeft,
    harvest = harvest, delivery = delivery, watch = watch, release = release, commonDivisor = commonDivisor,
})
