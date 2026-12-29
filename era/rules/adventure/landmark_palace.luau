--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local Menu = require("./landmark_menu")
local Site = require("./landmark_sites")

local text = T.palace_of_dreams
local gold = C.resource.gold
local machine, ready, spin = 1, 2, 3

local function enter(e: E.Visit, r: E.VisitResult, stake: number, hasArtifacts: boolean)
    local movement = G.measure("duration", 0)
    if e.movement < movement or e.wallet.resources[gold] < stake then
        return Menu.refuse(r, text.entranceFee({movement = movement, stake = stake}))
    end
    local machines = {Menu.row(1, 0, text.resources(), 1)}
    if hasArtifacts then
        table.insert(machines, Menu.row(2, 0, text.artifacts(), if Site.roomInPack(e) then 2 else 1))
    end
    local title = text.enter({movement = movement, stake = stake})
    local index = Menu.pick(e, r, machine, title, machines)
    if not index then return end
    r.movement = e.movement - movement
    if movement ~= 0 then r.refresh = "locators" end
    r.memo[0] = machines[index].id
    if not e.human then r.personal[0] = e.day end
    Menu.again(r, ready)
end

local function draw(e: E.Visit, artifacts: boolean, pool: {number}): {number}
    local reels: {number} = {}
    local odds = if artifacts then math.clamp(8 - #pool // 100, 4, 8) else 15
    for i = 1, 3 do
        if artifacts then
            local choice = pool[1 + G.roll(0, #pool - 1)]
            if e.rarity[choice] == 16 and G.roll(0, 1) == 1 then
                choice = pool[1 + G.roll(0, #pool - 1)]
            end
            reels[i] = choice
        else
            reels[i] = G.roll(0, if e.mithril then C.resource.mithril else gold)
        end
    end
    -- Nudge each reel in order. A copied symbol can carry to the next reel.
    for i = 1, 3 do
        if G.roll(0, odds) == 0 then reels[i] = reels[if i == 1 then 3 else i - 1] end
    end
    return reels
end

local function award(e: E.Visit, r: E.VisitResult, artifacts: boolean, prize: number): string
    if artifacts and Site.roomInPack(e) then
        r.artifact = prize
        r.stow = true
        return text.wonArtifact({artifact = G.name("artifact", prize)})
    end
    local resource = if artifacts then gold else prize
    local reward = if artifacts then math.max(1000, e.prices[prize])
        elseif prize == gold then G.measure("reward", G.roll(0, 100), {rank = e.day})
        else e.day // 7 + 4 + G.roll(0, 4)
    local balance = e.wallet.resources[resource] + r.payment.change[resource]
    local amount = math.min(Site.maxInt, reward, Site.maxInt - balance)
    r.payment.change[resource] += amount
    return text.wonResources({amount = amount, resource = Site.goods[resource + 1]})
end

local function play(e: E.Visit, r: E.VisitResult)
    if not Site.claim(e, r) then return end
    local stake = G.measure("cost", 0, {low = 1})
    local spins = G.measure("limit", 0, {low = 1, high = 255})
    local pool: {number} = {}
    for id = C.item.centaurAxe, C.item.gateKey do
        if Site.allowedItem(e, id) and e.rarity[id] > 1 then table.insert(pool, id) end
    end
    if e.phase == 0 or e.phase == machine then return enter(e, r, stake, #pool > 0) end
    local artifacts = e.memo[0] == 2
    if artifacts and #pool == 0 then return Menu.refuse(r, text.closed()) end
    if e.memo[1] >= spins or e.wallet.resources[gold] < stake then return end
    if e.human then
        if e.phase ~= spin then
            local question = text.spin({number = e.memo[1] + 1, spins = spins, stake = stake})
            if artifacts and not Site.roomInPack(e) then question ..= "\n" .. text.packFull() end
            return Menu.ask(r, spin, question)
        end
        if e.choice ~= 1 then return end
    end

    local reels = draw(e, artifacts, pool)
    r.hideArtifactNames = artifacts
    Menu.charge(r, stake)
    r.memo[1] += 1
    local win = reels[1] == reels[2] and reels[1] == reels[3]
    r.prompt = if win then award(e, r, artifacts, reels[1]) else text.noMatch()
    for i, symbol in ipairs(reels) do
        local picture = r.pictures[i - 1]
        picture.kind = if artifacts then 8 else symbol
        picture.id = if artifacts then symbol else 0
    end
    if r.memo[1] < spins and e.wallet.resources[gold] + r.payment.change[gold] >= stake
        and (e.human or G.roll(0, 1) == 1) then
        Menu.again(r, ready)
    end
end

return table.freeze({play = play})
