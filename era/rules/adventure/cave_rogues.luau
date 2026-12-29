--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local V = require("../api/visit")
local journal = require("./cave_journal")

local words = T.adventure_cave
local saved = journal.record
local step = journal.step
local gold, gems = C.resource.gold, C.resource.gems
local rogue = C.creature.rogue
local recruits = 15
local recruit, seize, attack, steal, challenge = 0, 1, 2, 3, 4
local prices = {1350, 7500, 4000, 3000}
-- In increasing order of the rogues' interest. Each group of ten
-- increases the price of theft by the base fee.
local booty = {
    52, 53, 46, 47, 48, 49, 50, 51, 64, 63, 65, 112, 114, 111, 80,
    82, 81, 79, 92, 93, 117, 116, 115, 125, 126, 91, 86, 88, 89, 87,
}
local pockets = {8, 14, 20, 26, 37, 45, 105, 107, 56, 52}
local prizes = {{9, 17, 22, 27, 31, 38, 41, 97, 69, 91}, {56, 57, 63, 65, 100, 107, 59, 66, 67, 92}}

local function priority(id: number): number
    return table.find(booty, id) or 0
end

local function target(e: E.RogueTarget, r: E.RogueTargetResult)
    if e.subject == "journal" then
        r.site = V.sites.cave
        return
    end
    if e.site ~= V.sites.cave then return end
    if e.subject == "mine" then
        -- Pick the last rival gold mine in map order, including tile zero.
        if e.resource == gold then r.mine = e.position + 1 end
        return
    end
    -- Ambush the weakest army below the cutoff. Round each stack separately.
    local strength = 0
    for i = 0, #e.army - 1 do
        local t = e.army[i]
        strength += t.health * t.count // 10
    end
    if strength < 32767 then
        r.ambush = 32767 - strength
        r.strength = strength
    end
    for _, slot in ipairs(V.wornSlots) do
        local value = priority(e.items[slot])
        if value > r.priority then
            r.slot = slot
            r.priority = value
        end
    end
end

local function rating(e: E.Visit, disposition: number): number
    local hp = 0
    local friends = false
    for i = 0, #e.troops - 1 do
        local t = e.troops[i]
        if t.unit < 0 or t.count == 0 then continue end
        if t.unit == rogue then friends = true end
        hp += e.health[t.unit] * t.count
    end
    return disposition + (if friends then 1 else 0) + (if hp > 2000 then 1 else 0)
end

local function fee(e: E.Visit, service: number, disposition: number): number
    local sum = prices[service + 1]
    if service == steal then sum *= 1 + math.max(0, priority(e.loot) - 1) // 10 end
    return G.measure("cost", sum, {rank = rating(e, disposition)})
end

local function recruitSlot(e: E.Visit): number
    local empty = -1
    for i = 0, #e.troops - 1 do
        local t = e.troops[i]
        if t.unit == rogue and t.count <= 2147483647 - recruits then return i end
        if t.count == 0 and empty < 0 then empty = i end
    end
    return empty
end

local function available(e: E.Visit, service: number): boolean
    if service == recruit then return recruitSlot(e) >= 0
    elseif service == seize then return e.mine >= 0
    elseif service == attack then return e.victim >= 0
    elseif service == steal then return e.thief >= 0 and e.loot >= 7 and V.hasRoom(e) end
    return false
end

local function hideout(e: E.Visit, r: E.VisitResult, at: number, disposition: number)
    local hired = saved.lastHire.get(e.personal) == e.day
    if e.phase == step.passage then
        local asleep = G.roll(0, 5) == 5
        local count = if asleep then 100 else 200
        saved.guards.set(r.memo, count)
        V.menu(r, step.bargain, if asleep then words.sleepingRogues() else words.rogueContract())
        V.row(r, 0, words.fightRogues({count = count, troops = V.troopName(rogue, count)}), challenge)
        if hired then return end
        local names = {
            words.recruitRogues({count = recruits}), words.seizeMine(), words.orderAmbush({hero = e.victimName}),
            words.orderTheft({artifact = e.lootName, hero = e.thiefName}),
        }
        local n = 1
        for service = recruit, steal do
            if available(e, service) then
                local cost = fee(e, service, disposition)
                V.row(r, n, words.contractPrice({gold = cost, job = names[service + 1]}), service)
                n += 1
            end
        end
    elseif e.phase == step.bargain then
        local order = e.selection.id - 1
        if order == challenge then
            V.fight(r, step.rogueVictory, rogue, saved.guards.get(e.memo), 2)
            r.settleChoice = "cancel"
            return
        elseif hired or not available(e, order) then
            r.reply = "refuse"
            return
        end
        local amount = fee(e, order, disposition)
        if e.wallet.resources[gold] < amount then
            r.reply = "refuse"
            r.prompt = words.advancePayment()
            return
        end
        r.payment.change[gold] = -amount
        saved.lastHire.set(r.personal, e.day)
        if order == recruit then
            -- Reserve a stack with the payment so a full army cannot lose the recruits.
            r.job = "none"
            local slot = recruitSlot(e)
            r.stacks[slot].kind = if e.troops[slot].count > 0 then "adjust" else "recruit"
            r.stacks[slot].unit = rogue
            r.stacks[slot].count = recruits
        elseif order == seize then
            r.job = "takeMine"
            r.radius = 3
            r.refresh = "afterMessage"
        elseif order == attack then r.job = "attack"
        elseif order == steal then r.job = "steal" end
        r.prompt = words.contractSigned()
    elseif e.phase == step.rogueVictory and e.victory then
        saved.passage[at].set(r.state, 0)
        r.payment.change[gold] = V.credit(e, gold, 2000 + 100 * G.roll(0, 20))
        r.payment.change[gems] = V.credit(e, gems, G.roll(3, 8))
        V.picture(r.pictures[0], gold, r.payment.change[gold])
        V.picture(r.pictures[1], gems, r.payment.change[gems])
        V.again(r, step.search, words.robRogues())
    end
end

local function survivor(e: E.Visit, r: E.VisitResult, at: number)
    if e.phase == step.search then
        r.action = "find"
        r.phase = step.survivor
        r.pick = 7 * at
        r.wrapPick = true
        r.search = "obelisk"
    elseif e.phase == step.survivor and e.found then
        V.ask(r, step.fate, words.survivor())
    elseif e.phase == step.fate and e.found then
        if e.choice == 1 then
            r.job = "trail"
            r.lead = at
            r.expose = 3
            r.look = 1500
            r.returnView = true
            r.prompt = words.treasureClue()
            return
        end
        r.morale = if e.hero < 48 then -2 elseif e.hero < 96 then 2 else 0
        r.moraleLimit = 3
        r.prompt = words.abandoned()
        if e.hero >= 48 and G.roll(1, 4) == 1 then
            local item = pockets[1 + G.roll(0, #pockets - 1)]
            if not V.canBuy(e, item) then return end
            if V.hasRoom(e) then
                r.artifact = item
                r.stow = true
                V.picture(r.pictures[0], V.icon.artifact, item)
            else
                saved.treasure.set(r.personal, item)
                r.prompt = words.foundArtifact()
            end
        end
    end
end

local function trail(e: E.CaveTrail, r: E.CaveTrailResult)
    if e.obelisks == 0 or e.here == 0 then return end
    for at = 0, 3 do
        local flag = bit32.lshift(1, at)
        if bit32.band(e.leads, flag) == 0 or 1 + at * 7 % e.obelisks ~= e.here then continue end
        r.leads = bit32.band(r.leads, bit32.bnot(flag))
        if G.roll(1, 5) == 1 then
            r.prompt = words.falseClue()
        else
            local coins = 2500 + 500 * G.roll(0, 5)
            for i, list in ipairs(prizes) do
                local item = list[1 + G.roll(0, #list - 1)]
                if e.allowed[item] then r.prizes[i - 1] = item else coins += 1000 end
            end
            r.gold = math.min(coins, e.goldLimit)
            r.prompt = words.trueClue()
        end
        return
    end
end

local function notice(r: E.TurnResult, resume: number, text: string)
    r.prompt.kind = "notice"
    r.prompt.text = text
    r.step = resume
end

local function morning(e: E.Turn, r: E.TurnResult)
    local plans = e.contracts
    if e.phase ~= "begin" or not plans.active then return end
    if e.subject == "summary" then
        if e.weekday == 1 and e.step == 0 then
            r.resolve = "expire"
            r.step = 1
        else
            r.walk = "heroesThenSummary"
        end
    elseif e.subject == "hero" and plans.buyer ~= 0 then
        if e.interactive and e.step == 0 then
            notice(r, 1, words.ambush({customer = plans.customer, hero = e.hero.name}))
            return
        end
        r.resolve = "ambush"
        r.step = 2
        if not e.hero.placed then return end
        for i = 0, #e.army - 1 do
            local t = e.army[i]
            if t.unit >= 0 and t.count > 0 then
                r.hero.prize.kind = "encounter"
                r.hero.prize.id = rogue
                r.hero.prize.amount = 210
                break
            end
        end
    elseif e.subject == "hero" and plans.stolen ~= 0 then
        if e.interactive and e.step ~= 3 then
            notice(r, 3, words.theft({artifact = G.name("artifact", plans.stolen), hero = e.hero.name}))
            r.prompt.count = 1
            r.prompt.pictures[0].kind = V.icon.artifact
            r.prompt.pictures[0].number = plans.stolen
        else
            r.resolve = "theft"
        end
    elseif e.subject == "afterHeroes" and plans.mine ~= 0 then
        if e.interactive and e.step == 0 then notice(r, 1, words.mineSeized()) else r.resolve = "mine" end
    end
end

return table.freeze({target = target, hideout = hideout, survivor = survivor, trail = trail, morning = morning})
