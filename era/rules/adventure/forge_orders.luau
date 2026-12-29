--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local V = require("./quest_visit")

local words = T.artificer
local workshop = V.sites.workshop
local gold, mithril = C.resource.gold, C.resource.mithril
local arrive, serviceMenu, pick, sale = 0, 1, 2, 3
local improve, exchange, combine, craft, sell, nextPage = 0, 1, 2, 3, 4, 250

-- Most upgrades advance one place in the artifact list. Exceptions
-- specify the result explicitly. Prices are for the first job of the day.
type Upgrade = {cost: number, bars: number?, to: number?}
local upgrades: {[number]: Upgrade} = {
    [7] = {cost = 1000}, [13] = {cost = 1000}, [19] = {cost = 1000},
    [25] = {cost = 1000}, [76] = {cost = 1000}, [118] = {cost = 1000},
    [8] = {cost = 1500}, [14] = {cost = 1500}, [20] = {cost = 1500}, [26] = {cost = 1500},
    [54] = {cost = 1500}, [57] = {cost = 1500}, [60] = {cost = 1500}, [63] = {cost = 1500},
    [66] = {cost = 1500}, [73] = {cost = 1500}, [119] = {cost = 1500},
    [9] = {cost = 2000}, [15] = {cost = 2000}, [21] = {cost = 2000}, [27] = {cost = 2000},
    [31] = {cost = 2000, bars = 2}, [37] = {cost = 2000}, [41] = {cost = 2000},
    [77] = {cost = 2000}, [120] = {cost = 2000},
    [10] = {cost = 2500}, [16] = {cost = 2500}, [22] = {cost = 2500}, [28] = {cost = 2500},
    [117] = {cost = 2500, to = 116}, [121] = {cost = 2500},
    [38] = {cost = 3000}, [42] = {cost = 3000}, [55] = {cost = 3000}, [58] = {cost = 3000},
    [61] = {cost = 3000}, [64] = {cost = 3000}, [67] = {cost = 3000}, [74] = {cost = 3000},
    [116] = {cost = 3000, to = 115},
    [32] = {cost = 4000, bars = 4}, [39] = {cost = 4000}, [43] = {cost = 4000},
    [94] = {cost = 4000, to = 96}, [95] = {cost = 4000, to = 96},
    [45] = {cost = 5000, bars = 1, to = 108}, [71] = {cost = 5000, to = 123},
    [33] = {cost = 6000, bars = 6},
    [11] = {cost = 7500, bars = 1}, [17] = {cost = 7500, bars = 1},
    [23] = {cost = 7500, bars = 1}, [29] = {cost = 7500, bars = 1},
    [70] = {cost = 7500, bars = 3, to = 98}, [34] = {cost = 8000, bars = 8},
    [69] = {cost = 8000, to = 99}, [97] = {cost = 8000, to = 99},
    [35] = {cost = 10000, bars = 10}, [83] = {cost = 10000, bars = 5, to = 126},
}

local swaps = {
    {ids = {46, 47, 48}, cost = 1000, bars = 0},
    {ids = {49, 50, 51}, cost = 1000, bars = 0},
    {ids = {52, 53}, cost = 1000, bars = 0},
    {ids = {79, 80, 81, 82}, cost = 2500, bars = 1},
    {ids = {84, 85}, cost = 1500, bars = 0},
    {ids = {86, 87, 88, 89}, cost = 10000, bars = 10},
    {ids = {94, 95}, cost = 2500, bars = 0},
    {ids = {103, 104}, cost = 1000, bars = 1},
    {ids = {109, 110, 111, 113}, cost = 2500, bars = 0},
    {ids = {112, 114}, cost = 1500, bars = 0},
}
local recipes = {
    {pieces = {37, 45}, to = 153, cost = 5000, bars = 5},
    {pieces = {46, 47, 48, 49, 50, 51}, to = 108, cost = 2500, bars = 0},
    {pieces = {79, 80, 81, 82}, to = 93, cost = 10000, bars = 10},
}
local classes = {1, 2, 3, 4, 5, 6, 7, 7, 8, 9, 9, 9, 9, 0, 0, 0, 0, 0, 9}
type Job = {from: number, slot: number, to: number, cost: number, bars: number, pieces: {number}?}

local function name(e: E.Landmark, r: E.LandmarkResult)
    if e.id ~= workshop then return end
    r.name = words.name()
    r.hint = words.hint()
    r.artifactOrders = true
end

local function query(e: E.AdventureQuery, r: E.AdventureQueryResult)
    if e.landmark.site == workshop then
        V.hint(e, r, words.time({movement = G.measure("duration", 0)}), 1200)
    end
end

local function packed(e: E.Visit, id: number): number
    for i = 0, #e.items - 1 do
        if e.items[i].id == id then return i end
    end
    return -1
end

local function complete(e: E.Visit, pieces: {number}): boolean
    for _, part in ipairs(pieces) do
        if not V.worn(e, part) and packed(e, part) < 0 then return false end
    end
    return true
end

local function jobs(e: E.Visit, service: number): {Job}
    local list: {Job} = {}
    local enhanced = G.enabled("enhanced_artifacts")
    if service == sell then
        for slot = 0, #e.items - 1 do
            local id = e.items[slot].id
            if V.tradable(id) and e.worth[id] > 0 then
                table.insert(list, {from = id, slot = slot, to = id, cost = G.measure("reward", e.worth[id]),
                    bars = e.worth[id] // 4000 + 1})
            end
        end
    elseif service == craft then
        for _, id in ipairs({C.item.bootsOfSpeed, C.item.ringOfVitality}) do
            if V.canBuy(e, id) then
                table.insert(list, {from = -1, slot = -1, to = id, cost = 3000, bars = 0})
            end
        end
    elseif service == combine then
        for _, recipe in ipairs(recipes) do
            if V.canBuy(e, recipe.to) and complete(e, recipe.pieces) then
                local cost = if enhanced and recipe.to == 153 then 7500 else recipe.cost
                table.insert(list, {from = -1, slot = -1, to = recipe.to, cost = cost,
                    bars = recipe.bars, pieces = recipe.pieces})
            end
        end
    else
        for _, slot in ipairs(V.wornSlots) do
            local from = e.worn[slot]
            if from < 7 then continue end
            if service == improve then
                local upgrade = upgrades[from]
                if not upgrade then continue end
                local to = upgrade.to or from + 1
                if not V.canBuy(e, to) then continue end
                local cost = upgrade.cost
                if enhanced and (from == 76 or from == 77) then cost += cost // 2 end
                if G.enabled("artifact_boost") and (from == 57 or from == 58) then cost += 1000 end
                table.insert(list, {from = from, slot = slot, to = to, cost = cost, bars = upgrade.bars or 0})
            elseif service == exchange then
                for _, group in ipairs(swaps) do
                    if not table.find(group.ids, from) then continue end
                    local cost = if enhanced and group.ids[1] == 103 then 7500 else group.cost
                    local bars = if enhanced and group.ids[1] == 79 then 3 else group.bars
                    for _, to in ipairs(group.ids) do
                        if to ~= from and V.canBuy(e, to) then
                            table.insert(list, {from = from, slot = slot, to = to, cost = cost, bars = bars})
                        end
                    end
                end
            end
        end
    end
    if service ~= sell and not e.mithril then
        local price = G.measure("cost", 0)
        for _, job in ipairs(list) do
            -- The second job of the day can double this invoice.
            job.cost = math.min(1073741823, job.cost + job.bars * price)
            job.bars = 0
        end
    end
    return list
end

local function description(job: Job): string
    local result = G.name("artifact", job.to)
    return if job.from >= 7 then words.exchange({artifact = G.name("artifact", job.from), result = result}) else result
end

local function order(e: E.Visit, r: E.VisitResult, job: Job)
    local text = words.order({job = description(job)})
    if job.pieces then
        text ..= "\n\n" .. words.ingredients()
        for _, part in ipairs(job.pieces) do
            text ..= "\n" .. G.name("artifact", part)
            if V.worn(e, part) then
                for _, slot in ipairs(V.wornSlots) do
                    if e.worn[slot] == part then
                        r.consume[slot] = true
                        break
                    end
                end
            else
                r.discard[packed(e, part)] = true
            end
        end
    elseif job.slot >= 0 then
        r.consume[job.slot] = true
    end

    -- Consumed ingredients can free a slot for the result. If all slots
    -- are occupied, put the least valuable removable item in the pack.
    local displace = -1
    for _, slot in ipairs(V.wornSlots) do
        if classes[slot + 1] ~= e.places[job.to] then continue end
        local id = e.worn[slot]
        if id < 0 or r.consume[slot] then
            displace = -1
            break
        end
        if V.tradable(id) and (displace < 0 or e.worth[id] < e.worth[e.worn[displace]]) then
            displace = slot
        end
    end
    if displace >= 0 then text ..= "\n" .. words.stow({artifact = G.name("artifact", e.worn[displace])}) end
    r.doff = displace
    r.artifact = job.to
    r.settleChoice = "refuse"
    r.payment.change[gold] = -job.cost
    r.payment.change[mithril] = -job.bars
    r.movement = math.max(0, e.movement - G.measure("duration", 0))
    r.refreshFunds = true
    text ..= "\n" .. words.spend({movement = e.movement - r.movement})
    if e.human then V.again(r, arrive, text) end
end

local function display(e: E.Visit, r: E.VisitResult, service: number, offset: number)
    local list = jobs(e, service)
    if #list == 0 then
        V.again(r, arrive, words.noArtifacts())
        return
    end
    if offset < 0 or offset >= #list then offset = 0 end
    r.memo[0] = service
    r.memo[1] = offset
    local count = math.min(10, #list - offset)
    for i = 0, count - 1 do
        local job = list[offset + i + 1]
        local text = if service == sell then words.backpack({artifact = G.name("artifact", job.from), slot = job.slot + 1})
            else description(job)
        V.row(r, i, text, job.to, job.slot)
    end
    if #list > 10 then
        V.row(r, count, if offset + count >= #list then words.firstPage() else words.nextPage(), nextPage)
    end
    V.menu(r, pick, if service == sell then words.chooseSale() else words.chooseJob())
end

local function commission(e: E.Visit, r: E.VisitResult)
    local best: Job? = nil
    local value = 0
    for _, service in ipairs({improve, combine, exchange}) do
        for _, job in ipairs(jobs(e, service)) do
            if job.cost > e.wallet.resources[gold] or job.bars > e.wallet.resources[mithril] then continue end
            local gain = e.worth[job.to]
            if job.pieces then
                for _, id in ipairs(job.pieces) do gain -= math.modf(e.worth[id] / 2) end
            else
                gain -= e.worth[job.from]
            end
            if service == exchange and job.slot >= 0 and e.worn[6] == e.worn[7] and job.from == e.worn[6] then
                gain += 2500
            end
            if gain > value then
                best, value = job, gain
            end
        end
    end
    if best then order(e, r, best) else r.reply = "refuse" end
end

local function visit(e: E.Visit, r: E.VisitResult)
    if not V.claim(e, r, workshop) then return end
    if not e.human then
        commission(e, r)
        return
    end
    local chosen = e.selection.id - 1
    if e.phase == arrive then
        V.menu(r, serviceMenu, words.commission())
        V.row(r, 0, words.improveWorn(), improve)
        V.row(r, 1, words.exchangeWorn(), exchange)
        V.row(r, 2, words.combine(), combine)
        V.row(r, 3, words.craft(), craft)
        V.row(r, 4, words.sell(), sell)
    elseif e.phase == serviceMenu then
        display(e, r, chosen, 0)
    elseif e.phase == pick and chosen == nextPage then
        display(e, r, e.memo[0], e.memo[1] + 10)
    elseif e.phase == pick or e.phase == sale then
        -- Rebuild available jobs before accepting the selected item.
        local service = e.memo[0]
        for _, job in ipairs(jobs(e, service)) do
            if job.slot ~= e.selection.slot or job.to ~= chosen then continue end
            if service ~= sell then
                order(e, r, job)
            elseif e.phase == pick then
                V.menu(r, sale, words.sellItem({artifact = G.name("artifact", job.from)}))
                r.choices[0] = words.goldPrice({gold = job.cost})
                if e.mithril then r.choices[1] = words.mithrilPrice({mithril = job.bars}) end
            else
                local currency = if e.choice == 1 and e.mithril then mithril else gold
                local amount = if currency == gold then job.cost else job.bars
                if amount <= 0 or amount ~= V.credit(e, currency, amount) then return end
                r.discard[job.slot] = true
                r.payment.change[currency] = amount
                r.refreshFunds = true
                r.settleChoice = "refuse"
                V.again(r, arrive, words.sold({artifact = G.name("artifact", job.from)}))
            end
            return
        end
    end
end

return table.freeze({name = name, query = query, visit = visit})
