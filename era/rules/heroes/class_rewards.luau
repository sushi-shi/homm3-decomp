--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local A = require("./class_traits")
local D = require("./class_adventure")
local M = require("./class_machines")
local Scout = require("./class_scouting")
local cell = require("./class_cells")

local maximum = 2147483647
local materials = {"wood", "mercury", "ore", "sulfur", "crystal", "gems"}

local function attract(e: E.BattleReward, r: E.FieldAward)
    local h = e.recipient
    if h.leader.career.skills[C.skill.diplomacy] == 0 then return end
    local terms = D.appeal(h.leader)
    if not A.chance(terms.probability) then return end
    local eligible: {boolean} = {}
    for i = 0, 6 do
        local group = h.troops[i]
        eligible[i] = group.unit >= 0 and h.crowd[i] > 0 and group.count >= 2
    end
    local slot = A.weighted(eligible, 7)
    if slot < 0 then return end
    local troop = h.troops[slot]
    local count = math.clamp(A.percent(troop.count, 2 + G.roll(0, terms.extra)), 1, 1000)
    if troop.level <= 4 and count <= 1 then count = G.roll(2, 4) end
    if troop.level <= 3 and count <= 2 then count = G.roll(3, 6) end
    if troop.level <= 1 and count <= 5 then count = G.roll(5, 10) end
    if count > maximum - troop.count then return end

    local material = 0
    local costs = h.materials[slot].units
    for i = 0, 5 do
        if costs[i] > 0 then material = i end
    end
    local units = costs[material] * count * terms.rate // 100
    -- The base gold price rounds down before the diplomatic discount.
    local gold = math.max(1, troop.price * count * D.diplomacyPrice() // 100 * terms.rate // 100)
    if units > maximum or gold > maximum then return end
    r.kind = "offer"
    r.recruit = slot
    r.count = count
    r.cost[C.resource.gold] = gold
    r.cost[material] = units
    r.denied = gold > e.wallet.resources[C.resource.gold] or units > e.wallet.resources[material]
    if r.denied then r.compensation = 1500 end
    local text = T.advanced_classes.adventure
    if units > 0 then
        r.offer = text.hireWithSupplies({
            count = count, troops = h.names[slot], gold = gold, amount = units, resource = materials[material + 1],
        })
    else
        r.offer = text.hireForGold({count = count, troops = h.names[slot], gold = gold})
    end
    r.insult = text.recruitsGift()
end

local function relief(h: E.Adventurer, plan: E.Engineering, rank: number): number
    local factor = 1 + rank
    if h.worn[C.item.ammoCart] then factor += 1 end
    if h.specialty == C.skill.firstAid then factor += 1 end
    local pool = A.percent((G.roll(5, 40) + 2 * h.level) * factor, M.output(h, plan).efficiency)
    return if plan.levels[7] == 3 then 2 * pool else pool
end

local function rescue(e: E.BattleRecipient, r: E.FieldAward)
    local h = e.leader
    local rank = h.career.skills[C.skill.firstAid]
    local tent = 0
    if h.worn[C.item.firstAidTent] and rank > 0 then
        tent = if h.specialty == C.skill.firstAid and h.level >= 20 then 2 else 1
    end
    local attempts = tent + (if h.career.path == A.Druid then 1 else 0)
    local healed: {[number]: number} = {}
    for i = 0, attempts - 1 do
        local pool = relief(h, e.plan, if i < tent then rank else math.max(rank, 3))
        local first = G.roll(0, 6)
        for offset = 0, 6 do
            local slot = (first + offset) % 7
            local saved = healed[slot] or 0
            local lost, hp = e.lost[slot] - saved, e.vitality[slot]
            if lost <= 0 or hp <= 0 or hp > pool or e.troops[slot].count <= 0 then continue end
            local count = math.min(lost, pool // hp)
            healed[slot] = saved + count
            r.kind = "recover"
            r.slot[i] = slot
            r.healed[i] = count
            local text = T.advanced_classes.adventure
            local args = {hero = e.name, count = count, troops = e.names[slot]}
            r.notes[i] = if i < tent then text.firstAidRescue(args) else text.druidRescue(args)
            break
        end
    end
end

local function estates(e: E.BattleRecipient, r: E.FieldAward)
    local rank = e.leader.career.skills[C.skill.estates]
    if rank == 0 then return end
    local good = G.roll(0, 9)
    if good >= 8 then return end
    if good == 7 then good = C.resource.gold end
    if e.mithril and A.chance(4) then good = C.resource.mithril end
    local bonus = e.leader.level // 10 + math.max(0, rank - 2)
    if good == C.resource.gold then
        r.credit = "estates"
        r.amount = bonus * 250 + G.roll(0, if rank == 1 then 300 elseif rank == 2 then 400 else 250)
    elseif good < C.resource.gold then
        r.amount = bonus + (if rank == 1 then 1 else G.roll(if rank == 2 then 1 else 0, 2))
    else
        r.amount = 1
    end
    r.kind = "resource"
    r.item = good
    r.show = if e.atTurn then "map" else "none"
    r.text = T.advanced_classes.adventure.estates({hero = e.name})
end

local function repair(e: E.BattleReward, out: E.BattleRewardResult)
    local h = e.recipient
    local old = if h.side == 0 then e.left else e.right
    local edits = if h.side == 0 then out.left else out.right
    if old[cell.machineHero] == 0 then return end
    for _, key in ipairs({cell.machineHero, cell.equipment}) do
        edits[key].write = true
        edits[key].value = 0
    end
    local rank = h.plan.levels[10]
    if h.id < 0 or old[cell.machineHero] ~= h.id + 1 or rank == 0 then return end
    local r = out.field
    local time, service = r.time, r.service
    for i = 0, 2 do
        local bit = bit32.lshift(1, i)
        if bit32.band(old[cell.equipment], bit) ~= 0 and h.vacant[i] and not h.leader.worn[4 + i] then
            r.kind = "restore"
            r.restore = bit32.bor(r.restore, bit)
            service += 1
            if rank == 1 and e.human then time += 300 end
        end
    end
    r.time = math.min(time, h.movement, 1000000)
    r.service = math.min(service, 1000 - h.plan.maintained)
end

local function goblinRecruits(h: E.BattleRecipient, grade: number, r: E.FieldAward): boolean
    local id = Scout.wanderer()
    if grade == 3 or A.chance(if grade == 2 then 44 else 33) then
        id = h.leader.profession // 2 * 14 + G.roll(0, 13)
        if id == 122 or id == 124 then id = 127 end
        for _ = 1, 2 do
            local group = h.troops[G.roll(0, 6)]
            if group.unit >= 0 and group.count > 0 then
                id = group.unit
                break
            end
        end
    end
    if h.id == C.hero.fiona and A.chance(67) then id = G.roll(46, 47) end
    if h.id == C.hero.gundula and A.chance(67) then id = G.roll(84, 97) end
    if id < 0 or id >= 197 then return false end

    -- Early substitutions keep the growth of the creature first found.
    local found = W.game:creature(id)
    local tier = if found then found.tier - 1 else -1
    r.amount = math.clamp((if found then found.growth else 0) + G.roll(0, 2), 1, maximum)
    if h.day < 22 and id >= C.creature.azureDragon and id <= C.creature.rustDragon then id = C.creature.halfling end
    if tier == 6 and h.day < 16 then id = C.creature.sharpshooter end
    if tier == 5 and h.day < 8 then id = C.creature.halfling end
    r.kind = "creature"
    r.item = id
    return true
end

local function goblinSpell(h: E.BattleRecipient, grade: number, r: E.FieldAward): boolean
    local low = if grade == 3 then 3 else 1
    local high = math.min(if grade == 3 then 5 else 4, 2 + h.wisdom)
    local eligible: {boolean} = {}
    for i = 0, 69 do
        eligible[i] = h.spells[i] >= low and h.spells[i] <= high
    end
    local id = A.weighted(eligible, 70)
    if id < 0 or not h.leader.worn[C.item.spellBook] then return false end
    r.kind = "spell"
    r.item = id
    return true
end

local function goblinFind(e: E.BattleReward, out: E.BattleRewardResult)
    local h = e.recipient
    local grade = h.plan.levels[4]
    if grade == 0 or not h.leader.human then return end
    local r = out.field
    if e.request == "creatures" then
        if not goblinRecruits(h, grade, r) then return end
    elseif e.request == "spells" then
        if not goblinSpell(h, grade, r) then return end
    elseif e.request == "artifact" then
        r.kind = "artifact"
        local n = G.roll(0, 5)
        if (grade == 2 and n == 3) or (grade >= 2 and n == 4) then
            r.quality = 8
        elseif grade >= 2 and n == 5 then
            r.quality = 16
        end
    else
        if not A.chance(M.gradeValue(grade, 15, 20, 35)) then return end
        local pick = G.roll(0, if grade == 1 then 15 else 16)
        local late, level = h.day > 170, h.leader.level
        if pick <= 3 then
            r.kind = "resource"
            r.item = C.resource.gold
            r.credit = "loot"
            r.amount = G.roll(1, level + 1) * 300 + 200 + G.roll(0, 5000)
                + (if late then 2000 else 0) + M.gradeValue(grade, 0, 2000, 5000)
        elseif pick <= 7 then
            r.kind = "resource"
            r.item = G.roll(0, 5)
            local n = G.roll(1, 13) + (if late then 2 else 0) + M.gradeValue(grade, 0, 2, 5)
            r.amount = if r.item == C.resource.wood or r.item == C.resource.ore then n * 3 // 2 else n
        elseif pick <= 10 then
            out.next = "creatures"
            return
        elseif pick <= 13 then
            r.kind = "experience"
            local xp = level * 150 + G.roll(0, 1000) + (if late then G.roll(0, 2000) else 0)
                + M.gradeValue(grade, 0, 10000, 20000)
            for _, threshold in ipairs({15, 20, 40, 50}) do
                if level > threshold then xp *= 2 end
            end
            r.amount = A.amount(xp)
        elseif pick == 14 then
            out.next = "artifact"
            r.quality = if G.roll(0, 2) == 2 then 4 else 2
            return
        elseif pick == 15 then
            if h.leader.worn[C.item.spellBook] then out.next = "spells" end
            return
        else
            r.kind = "primary"
            r.item = G.roll(0, 3)
            r.amount = 1
        end
    end
    r.show = "find"
    r.hint = T.advanced_classes.adventure.goblinSupport()
    r.text = T.advanced_classes.adventure.goblinDiscovery()
end

local function reward(e: E.BattleReward, out: E.BattleRewardResult)
    local h, r = e.recipient, out.field
    local active = h.id >= 0 and h.owner >= 0
    if e.stage == "recovery" then
        if e.step == 0 then
            if active and h.atTurn then attract(e, r) end
            if e.human then out.next = "attacker" end
        elseif e.step == 1 then
            if h.retained then estates(h, r) end
            out.next = "attacker"
        elseif e.step <= 3 then
            if active then rescue(h, r) end
            out.next = if e.step == 2 then "defender" else "attacker"
        else
            local rank = h.plan.levels[8]
            if active and h.retained and h.seated and rank > 0 and h.leader.worn[C.item.firstAidTent] and h.healed > 0 then
                r.kind = "resource"
                r.item = C.resource.gold
                r.credit = "treatment"
                r.show = "coins"
                r.amount = A.amount(h.healed * M.gradeValue(rank, 1, 3, 5))
                r.text = T.advanced_classes.adventure.treatmentEarnings()
            end
            if e.step == 4 then out.next = "defender" end
        end
    elseif e.stage == "spoils" then
        D.spoils(e, out)
    elseif e.stage == "trophies" and h.retained then
        r.kind = "mana"
        r.mana = h.mana + M.refill(h.leader, h.plan, h.mana, h.maximum)
    elseif e.stage == "supplies" then
        if e.step < 2 then
            D.supplies(e, r)
            out.next = "attacker"
        elseif e.step < 4 then
            repair(e, out)
            if e.step == 2 then
                out.next = "defender"
            elseif e.human and e.interactive then
                out.next = "attacker"
            end
        elseif e.human and e.interactive and h.retained then
            goblinFind(e, out)
        end
    end
end

return table.freeze({reward = reward})
