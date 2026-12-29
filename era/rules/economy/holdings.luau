--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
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
local function quality(): number
    local minor = G.measure("chance", 0)
    local step = commonDivisor(minor, 10000)
    return if G.roll(1, 10000 // step) * step > 10000 - minor then 2 else 1
end

-- A slot stays empty when the map allows no artifact of the quality drawn.
local function refill(ware: (number) -> number, stock: (number, number) -> boolean)
    for slot = 0, 6 do
        if ware(slot) >= 0 then continue end
        local class = quality()
        local id = W.game:drawArtifact(class)
        local item = if id then W.game:artifact(id) else nil
        if item and item.quality == class and item.price > 0 then stock(slot, item.id) end
    end
end

-- The merchants of all towns share one set of wares.
local function market(_: E.DayStarted, _: E.DayStartedResult)
    local game = W.game
    if game.weekday ~= 1 then return end
    refill(function(slot) return game:ware(slot) end,
        function(slot, item) return game:setWare(slot, item) end)
    for _, shop in ipairs(game:objects(C.object.blackMarket)) do
        refill(function(slot) return shop:ware(slot) end,
            function(slot, item) return shop:setWare(slot, item) end)
    end
end

-- Days of ore under each mine, -1 once it has run dry. A mine that appears
-- later has no entry and never runs out.
local ore = State.object("finite_mines.days")

local function dig(_: E.DayStarted, _: E.DayStartedResult)
    local game = W.game
    local mines = game:objects(C.object.mine)
    if game.day == 1 then
        local depth = math.max(1, game.size // 36) + (if game.layers > 1 then 1 else 0)
        local least = G.measure("duration", 0, {rank = depth, low = 1, high = 1073741823})
        for _, mine in ipairs(mines) do
            if mine.resource >= 0 then ore:set(mine, G.roll(least, 2 * least)) end
        end
        return
    end
    for _, mine in ipairs(mines) do
        if not mine.owner then continue end
        local days = ore:get(mine)
        if days > 1 then
            ore:set(mine, days - 1)
        elseif days == 1 then
            ore:set(mine, -1)
            mine:close()
        end
    end
end

-- Anybody may see what is left of a claimed mine, at today's rate.
local function oreLeft(e: E.Looking, r: E.LookingResult)
    local mine = e.object
    if not e.popup or not mine or mine.site ~= C.object.mine or not mine.owner or mine.resource < 0 then return end
    local lines = string.split(e.text, "\n")
    r.text = mine.name .. "\n    " .. (lines[2] or "")
    r.picture, r.number = mine.resource, math.clamp(ore:get(mine) * mine.yield, 0, 2147483647)
end

local function flags(_e: E.Scenario, r: E.ScenarioResult)
    r.captureSites = true
    r.siteVision = 3
end

local function harvest(e: E.AdventureUse, r: E.AdventureUseResult)
    local stock = e.harvest
    if not stock.active then return end
    local visitor = e.offer.visit.wallet.player
    local claim = G.enabled("harvest_sites") and stock.owner ~= visitor
        and (stock.owner < 0 or stock.defeated or not stock.allied)
    if not claim and not stock.cached then return end
    local option = r.options[0]
    option.id, r.pick = 1, 1
    option.change.harvest.owner = if claim then "claim" else "keep"
    option.change.harvest.collect = stock.cached
    option.proceed = not stock.cached
    r.mode = "give"
end

local weekly = {55, 109, 112, 142} -- Garden, wheel, mill and warehouse.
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

local function delivery(_: E.WeekStarted, _: E.WeekStartedResult)
    sites(function(site: W.Object, owner: W.Player)
        if owner.alive then site:collect(owner) else site:claim(nil) end
    end)
end

local function unite(e: E.Tyrant, r: E.TyrantResult)
    if e.towns <= 0 or e.limit <= 0 then return end
    r.take, r.taverns, r.mines, r.unguarded = true, true, true, true
    r.heroes = G.measure("limit", 0, {rank = e.difficulty, low = 1, high = e.limit})
    local function endowment(base: number): number
        return G.measure("reward", base, {rank = e.difficulty + e.towns, high = 1000000})
    end
    local supplies, scarce = endowment(5), endowment(3)
    r.resources.wood, r.resources.ore = supplies, supplies
    r.resources.mercury, r.resources.sulfur = scarce, scarce
    r.resources.crystal, r.resources.gems = scarce, scarce
    r.resources.gold = endowment(10000)
    r.message = T.tyrant.united({color = e.name})
end

local function gifts(_e: E.Scenario, r: E.ScenarioResult)
    r.transfers = true
end

local function marketHint(e: E.TownNote, r: E.TownNoteResult)
    local text = T.market_gifts
    if e.kind == "income" then
        r.message = text.hint()
        return
    end
    if e.kind ~= "marketplace" or e.owner ~= e.wallet.player then return end
    local orders = r.orders
    local available = false
    for player = 0, #e.active - 1 do
        if e.active[player] and player ~= e.owner then
            orders.recipient[player] = true
            available = true
        end
    end
    if not available then return end
    orders.prompt = text.recipient()
    orders.full = text.full()

    -- Single resources are counted in units. The last row is one lot
    -- containing the entire spendable balance, including optional Mithril.
    local last = if e.mithril then C.resource.mithril else C.resource.gold
    for id = 0, last do
        local balance = e.wallet.resources[id]
        if balance <= 0 then continue end
        local row = orders.rows[orders.count]
        row.label = text.send({resource = e.resources[id]})
        row.title = e.resources[id]
        row.question = text.quantity({available = balance})
        row.maximum = balance
        row.amounts[id] = 1
        orders.count += 1
    end
    if orders.count == 0 then return end
    local all = orders.rows[orders.count]
    all.label = text.all()
    all.maximum = 1
    for id = 0, last do all.amounts[id] = math.max(0, e.wallet.resources[id]) end
    orders.count += 1
end

local transferable = {[98]=true, [53]=true, [42]=true, [33]=true, [219]=true, [17]=true, [20]=true}

local function transfer(e: E.Transfer, r: E.TransferResult)
    if e.owner ~= e.player then return end
    if not transferable[e.object] and not (e.capture and table.find(weekly, e.object)) then return end
    local words = T.transfer_owner
    r.allow, r.neutral = true, true
    r.neutralName, r.prompt = words.release(), words.chooseOwner()
    for i = 0, #e.active - 1 do
        r.recipient[i] = i ~= e.player and e.active[i]
    end
    if e.object ~= 98 then return end
    r.full = words.noRoom()
    local heroes: {string} = {}
    if e.resident ~= "" then table.insert(heroes, words.garrison({hero = e.resident})) end
    if e.visitor ~= "" then table.insert(heroes, words.visitor({hero = e.visitor})) end
    if #heroes > 0 then r.dismiss = words.confirmRelease({heroes = table.concat(heroes, "\n")}) end
end

return table.freeze({
    market = market, dig = dig, oreLeft = oreLeft, flags = flags,
    harvest = harvest, delivery = delivery, release = release, unite = unite, gifts = gifts,
    marketHint = marketHint, transfer = transfer, commonDivisor = commonDivisor,
})
