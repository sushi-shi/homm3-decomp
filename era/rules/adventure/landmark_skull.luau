--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local Menu = require("./landmark_menu")
local Site = require("./landmark_sites")

local text = T.living_skull
local goods = C.resource
local directionsCost, viewCost = 2, 1000
local fees = {goods.mercury, goods.sulfur, goods.crystal, goods.gems}
local phase = table.freeze({
    count = 1, vision = 2, kind = 3, catalog = 4, pay = 5, search = 6,
    answer = 7, directions = 8, reveal = 9, view = 10, offer = 11, deliver = 12,
})

type Kind = "artifact" | "scroll" | "box"
local kinds: {Kind} = {"artifact", "scroll", "box"}

local function name(kind: string, id: number): string
    if kind == "box" then return text.box() end
    if kind == "scroll" then return text.scroll({spell = G.name("spell", id)}) end
    return G.name("artifact", id)
end

local function locate(r: E.VisitResult, step: number, kind: Kind, id: number, pick: number?)
    r.action = "find"
    r.phase = step
    r.search = kind
    r.target = id
    r.pick = pick or 0
end

local function showMap(r: E.VisitResult)
    r.expose = G.measure("power", 0, {low = 1, high = 32767})
    r.look = 2000
    r.waitForView = true
    Menu.again(r, phase.offer)
end

local function catalog(e: E.Visit, kind: Kind): {Menu.Row}
    local rows: {Menu.Row} = {}
    if kind == "artifact" then
        for id = 0, C.item.gateKey do
            if id == C.item.spellScroll or id == C.item.artifactLock or id == C.item.highlightedSlot
                or e.prices[id] < 0 then continue end
            table.insert(rows, Menu.row(id + 1, 0, name(kind, id)))
        end
    elseif kind == "scroll" then
        for spell = 0, #e.allowed - 1 do
            table.insert(rows, Menu.row(spell + 1, 1, name(kind, spell)))
        end
    end
    table.sort(rows, function(a: Menu.Row, b: Menu.Row): boolean
        return a.text < b.text
    end)
    return rows
end

-- The daily allowance belongs to this player. Pay before searching so
-- a miss also uses one search. The price for directions is rolled once.
local function commission(e: E.Visit, r: E.VisitResult)
    local used = if e.personal[0] == e.day then e.personal[1] else 0
    local searches = G.measure("limit", 0, {low = 1})
    if used >= searches then return Menu.refuse(r, text.noSearches()) end
    local price = G.measure("cost", 0)
    if e.wallet.resources[goods.gold] < price then return Menu.refuse(r, text.cost({gold = price})) end
    if e.phase <= phase.kind then
        local options = {
            Menu.row(1, 0, text.artifact()),
            Menu.row(2, 0, text.spellScroll()),
            Menu.row(3, 0, text.box()),
        }
        local notice = if e.state[0] ~= e.week then text.noArtifact() .. "\n" else ""
        local title = notice .. text.search({gold = price, remaining = searches - used})
        local chosen = Menu.pick(e, r, phase.kind, title, options)
        if not chosen then return end
        r.memo[0] = options[chosen].id - 1
    end
    if e.phase ~= phase.pay then
        local kind = kinds[r.memo[0] + 1]
        local id = -1
        if kind ~= "box" then
            local rows = catalog(e, kind)
            local chosen = Menu.pick(e, r, phase.catalog, text.whatToFind(), rows)
            if not chosen then return end
            id = rows[chosen].id - 1
        end
        r.memo[1] = id
        return Menu.ask(r, phase.pay, text.confirm({gold = price, item = name(kind, id)}))
    end
    if e.choice ~= 1 then
        r.reply = "cancel"
        return
    end
    Menu.charge(r, price)
    r.personal[0] = e.day
    r.personal[1] = used + 1
    r.memo[2] = fees[1 + G.roll(0, #fees - 1)]
    Menu.again(r, phase.search)
end

local function bearing(e: E.Visit): string
    local dx, dy = e.targetX - e.x, e.targetY - e.y
    if dx == 0 and dy == 0 then return if e.targetZ ~= 0 then text.below() else text.above() end
    local lines: {string} = {}
    if dx ~= 0 then
        table.insert(lines, if dx < 0 then text.west({tiles = -dx}) else text.east({tiles = dx}))
    end
    if dy ~= 0 then
        table.insert(lines, if dy < 0 then text.north({tiles = -dy}) else text.south({tiles = dy}))
    end
    return table.concat(lines, " ")
end

local function delivery(e: E.Visit, r: E.VisitResult, item: string)
    if e.search == "box" then return end
    local fee = 0
    if e.search == "scroll" then
        fee = 6
    elseif Site.allowedItem(e, e.match) and e.rarity[e.match] >= 2 and e.rarity[e.match] <= 8 then
        fee = 3 * e.rarity[e.match]
    end
    local balance = e.wallet.resources[goods.mithril]
    if fee == 0 or (not e.mithril and balance == 0) then return end
    if e.phase == phase.offer then
        r.memo[2] = fee
        Menu.ask(r, phase.deliver, text.deliver({item = item, mithril = fee}))
    elseif e.phase == phase.deliver and e.choice == 1 then
        if fee ~= e.memo[2] or balance < fee then return Menu.refuse(r, text.deliveryCost()) end
        r.bring = fee
        r.payment.change[goods.mithril] = -fee
        r.refreshFunds = true
        r.prompt = text.delivered({item = item})
    end
end

local function search(e: E.Visit, r: E.VisitResult)
    if not Site.claim(e, r) then return end
    if not e.human or e.player < 0 or e.player >= 8 then
        r.reply = "refuse"
        return
    end

    -- First count the available artifacts, then choose one uniformly.
    -- The weekly vision remains available until the Skull finds a target.
    if e.phase == 0 and e.state[0] ~= e.week then
        return locate(r, phase.count, "artifact", -1)
    elseif e.phase == phase.count and e.hits > 0 then
        return locate(r, phase.vision, "artifact", -1, G.roll(0, e.hits - 1))
    elseif e.phase == phase.vision and e.found and e.match >= 0 and e.match < #e.prices and e.state[0] ~= e.week then
        r.state[0] = e.week
        r.prompt = text.vision({item = name(e.search, e.match)})
        return showMap(r)
    elseif e.phase <= phase.pay then
        return commission(e, r)
    elseif e.phase == phase.search then
        return locate(r, phase.answer, kinds[e.memo[0] + 1], e.memo[1])
    end

    if not e.found then
        r.prompt = text.noTreasure()
        return
    end
    local item = name(e.search, e.match)
    if e.phase == phase.answer then
        local terms = {amount = directionsCost, item = item, resource = Site.goods[e.memo[2] + 1]}
        Menu.ask(r, phase.directions, if e.targetZ ~= 0 then text.underground(terms) else text.surface(terms))
    elseif e.phase == phase.directions then
        if e.choice ~= 1 then return end
        local fee = e.memo[2]
        if e.wallet.resources[fee] < directionsCost then return Menu.refuse(r, text.directionsCost()) end
        r.requireTarget = true
        r.payment.change[fee] = -directionsCost
        r.refreshFunds = true
        r.prompt = text.location({direction = bearing(e), item = item})
        Menu.again(r, phase.reveal)
    elseif e.phase == phase.reveal then
        Menu.ask(r, phase.view, text.reveal({gold = viewCost, item = item}))
    elseif e.phase == phase.view then
        if e.choice ~= 1 then return end
        if e.wallet.resources[goods.gold] < viewCost then return Menu.refuse(r, text.mapCost({gold = viewCost})) end
        Menu.charge(r, viewCost)
        showMap(r)
    else
        delivery(e, r, item)
    end
end

return table.freeze({search = search})
