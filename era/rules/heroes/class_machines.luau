--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local A = require("./class_traits")
local B = require("./class_blueprints")
local cell = require("./class_cells")
local Commanders = require("./commanders")
local Officers = require("./career_officers")
local World = require("../api/world")
local Careers = require("./careers")
local Facts = require("./class_facts")
local game = World.game

local function machine(id: number): boolean
    return id >= C.creature.catapult and id <= C.creature.ammoCart
end

local function gradeValue(grade: number, first: number, second: number, last: number): number
    if grade == 3 then return last end
    if grade == 2 then return second end
    if grade == 1 then return first end
    return 0
end

local function bonusShots(rate: number): number
    if rate >= 395 then return 3 end
    if rate >= 295 then return 2 end
    if rate >= 195 then return 1 end
    return 0
end

local shotsByRank = {1, 1, 2, 2, 3, 4}

local function output(h: E.Adventurer, plan: E.Engineering): {shots: number, efficiency: number}
    local skills, levels = h.career.skills, plan.levels
    local rate = 100 + 5 * skills[10] + plan.maintained + plan.resisted + A.efficiencyBonus(h)
    for id = 0, #levels - 1 do
        if levels[id] > 0 then
            rate += B.design(id).grades[levels[id]].efficiency
        end
    end
    if levels[9] == 3 then rate += 5 * (skills[10] + skills[20] + skills[27]) end
    for _, id in ipairs({45, 42, 61, 65}) do
        if h.worn[id] then rate += 10 end
    end
    local shots = shotsByRank[skills[20] + 1] + levels[1]
    if h.worn[142] then
        rate += 15
        shots += 1
    end
    if A.oneOf(h.hero, {C.hero.christian, C.hero.gurnisson, C.hero.pyre}) then shots += 1 + math.min(5, h.level // 20) end
    rate -= 5 * shots
    if h.hero == C.hero.arlach then
        -- The cost of the bonus shots can lower the final shot count.
        rate += 14 + h.level
        rate -= 5 * bonusShots(rate)
        shots += bonusShots(rate)
    end
    return {shots = shots, efficiency = math.clamp(rate, 1, 2000)}
end

local function refill(h: E.Adventurer, plan: E.Engineering, mana: number, maximum: number): number
    if not h.worn[5] and not h.worn[19] then return 0 end
    local grade = plan.levels[16]
    local gain = gradeValue(grade, 5, 10, 30) + output(h, plan).efficiency // 20 - 5
    if h.worn[5] then gain += 2 end
    if h.worn[19] then gain += 5 end
    if plan.levels[3] == 3 then gain += 20 end
    if grade == 3 then maximum = math.max(maximum, 999) end
    return math.max(0, math.min(gain, maximum - mana))
end

local function healing(h: E.Adventurer, plan: E.Engineering, officer: E.Officer?): number
    local rank = h.career.skills[27]
    local hp = if rank > 0 then A.rankValue(27, rank) + h.level * (if h.level < 25 then 8 else 12) else 20
    if h.specialty == 27 then hp = A.percent(hp, 110 + h.level) end
    if officer and A.passive(officer, 1) then hp += A.percent(officer.level * 5, officer.traits[6]) end
    hp = A.percent(hp, 100 + gradeValue(plan.levels[6], 25, 50, 50))
    return A.percent(hp, output(h, plan).efficiency)
end

-- What the First Aid Tent can still do in a battle, and who helps it.
type Tent = {officer: E.Officer?, capacity: number}
type Gear = {read leader: E.Adventurer, read plan: E.Engineering, read mana: number, read maximum: number, read healed: number}
local function machineCard(gear: Gear, index: number, tent: Tent?): string
    local report = T.advanced_classes.workshop
    local stats = output(gear.leader, gear.plan)
    local text: string
    if index == 0 then
        text = report.ballistaReport({efficiency = stats.efficiency, shots = stats.shots})
    elseif index == 1 then
        text = report.cartReport({
            efficiency = stats.efficiency,
            mana = refill(gear.leader, gear.plan, gear.mana, gear.maximum),
        })
    elseif index == 2 and tent then
        local high = healing(gear.leader, gear.plan, tent.officer)
        text = report.tentInBattle({
            efficiency = stats.efficiency, low = high // 2, high = high, remaining = tent.capacity,
        })
    elseif index == 2 then
        text = report.tentReport({efficiency = stats.efficiency, healed = gear.healed})
    else
        text = report.catapultReport({efficiency = stats.efficiency})
    end
    for _, shop in ipairs({0, 12}) do
        for slot = 0, 2 do
            local id = shop + index * 3 + slot
            local level = gear.plan.levels[id]
            local line = B.design(id).name .. " " .. tostring(level)
            text ..= "\n" .. (if level > 0 then "{" .. line .. "}" else line)
        end
    end
    return text
end

-- The box of a machine on the hero screen tells what the improvements do.
local function inspect(e: E.Clicked, r: E.ClickedResult)
    local hero, index = e.hero, e.slot - 13
    if not hero or not hero.owner or not hero.owner.present or index < 0 or index > 3 then return end
    local piece = hero:holds(e.slot + 1)
    local artifact = if piece then W.game:artifact(piece.artifact) else nil
    if not artifact or artifact.id ~= (if index == 3 then 3 else index + 4) then return end
    r.handled = true
    W.ui:popup(artifact.description .. "\n\n" .. machineCard({
        leader = Facts.leader(hero), plan = Facts.plan(hero), mana = hero.mana, maximum = hero.maxMana,
        healed = Careers.one("tentHealed"):get(hero),
    }, index, nil), {C.picture.artifact, artifact.id})
end

local machinePages = {3, 0, 2, 1}

-- The creature window tells of an officer or of a machine of the class rules.
local function describeStack(e: E.Describing, r: E.DescribingResult)
    local battle = W.game.battle
    local stack = if battle then battle:at(e.slot) else nil
    local hero = if stack then stack.owner else nil
    if not stack or not hero then return end
    local officer = Facts.officer(hero)
    if Commanders.leads(stack) then
        if officer then r.text = Officers.describe(officer, stack.side) end
    elseif machine(stack.creature) then
        r.text = machineCard({
            leader = Facts.leader(hero), plan = Facts.plan(hero), mana = hero.mana, maximum = hero.maxMana, healed = 0,
        }, machinePages[stack.creature - C.creature.catapult + 1], {
            officer = officer, capacity = Careers.one("tentCapacity"):get(hero),
        })
    end
end

local function remember(edit: E.MemoryEdit, value: number)
    edit.write = true
    edit.value = value
end

local machines = {C.creature.ballista, C.creature.ammoCart, C.creature.firstAidTent}
local tools = {C.item.ballista, C.item.ammoCart, C.item.firstAidTent}

-- The improvements of the machines of a side. The leader of a band has none.
local function workshop(battle: World.Battle, side: number): {number}?
    local hero = battle:hero(side)
    return if hero and hero.owner then Facts.plan(hero).levels else nil
end

-- The maintenance crew looks after what the hero had when the battle began.
local function muster(e: E.BattleStarted, _: E.BattleStartedResult)
    for side = 0, 1 do
        local hero, levels = e.battle:hero(side), workshop(e.battle, side)
        if not hero or hero.guest or not levels then continue end
        local mask = 0
        if levels[10] > 0 then
            for i, tool in ipairs(tools) do
                if hero:wears(tool) then mask = bit32.bor(mask, bit32.lshift(1, i - 1)) end
            end
        end
        Careers.brought:set(hero, mask)
    end
end

local function deploy(e: E.BattleSetup, _: E.BattleSetupResult)
    local battle = e.battle
    if not battle:human(0) and not battle:human(1) then return end
    local grades = {0, 0}
    for side = 0, 1 do
        local levels = workshop(battle, side)
        if not levels then continue end
        grades[side + 1] = levels[11]
        if levels[0] == 0 then continue end
        for _, stack in ipairs(battle:stacks(side)) do
            if stack.creature == C.creature.ballista then stack:mark(C.trait.noMorale, false) end
        end
    end

    -- A machine needs its hex, the one before it if it is wide, and `extra`.
    local function join(side: number, index: number, hex: number, extra: number)
        local hero, kind = battle:hero(side), game:machine(machines[index + 1])
        if not hero or not kind or not hero:wears(tools[index + 1]) or battle:at(hex) or battle:at(extra) then return end
        if kind:is(C.trait.wide) and battle:at(hex + (if side == 0 then 1 else -1)) then return end
        battle:summon(side, kind.id, 1, hex)
    end

    local grade = grades[1]
    if grade > 0 then
        join(0, 0, 51, 52)
        join(0, 1, 18, 18)
        join(0, 2, 153, 153)
    end
    if grade == 3 and battle.surrounded then
        join(0, 0, 119, 120)
        join(0, 1, 168, 168)
        join(0, 2, 32, 33)
    end
    if grades[2] > 0 then
        join(1, 0, 67, 66)
        join(1, 1, 32, 32)
        join(1, 2, 169, 169)
    end
    if grade >= 2 and battle.surrounded then
        for _, stack in ipairs(battle:stacks(0)) do
            if not machine(stack.creature) then continue end
            stack.health += 400
            stack.attack += 10
            stack.defense += 10
        end
    end
end

local treatmentStats = {"attack", "defense", "health", "damage", "speed"}
local treatmentRolls = {0, 0, 1, 1, 2, 3, 4}
local overhealGains = {
    {6, 5, 4, 3, 2, 1, 1},
    {10, 7, 6, 5, 3, 2, 2},
    {20, 10, 10, 8, 5, 4, 3},
}
local overhealOdds = {80, 75, 70, 65, 63, 58, 35}

local function treat(e: E.BattleAction, r: E.OrderRecovery)
    local a, target = e.army, e.target
    if e.battle.quick or e.previous.unit ~= C.creature.firstAidTent or not a.present
        or a.leader.career.skills[27] == 0 or a.capacity <= 0 or target.count > target.initial
        or target.initial <= 0 or target.health <= 0 or (target.count == target.initial and target.wound == 0)
    then return end

    local text = T.advanced_classes.workshop
    local half = healing(a.leader, a.plan, if a.commanded then a.officer else nil) // 2
    local hp = half + G.roll(0, half)
    local left = math.max(0, a.capacity - hp)

    -- Heal the wounded creature first. A partially restored casualty carries
    -- its missing hit points into the next hit.
    local excess = hp - target.wound
    local raised = math.clamp(math.ceil(excess / target.health), 0, target.initial - target.count)
    r.count = target.count + raised
    r.initial = target.initial
    r.wound = A.amount(raised * target.health - excess)
    r.healed = hp
    r.improve = -1
    r.note = if raised == 1 then text.restoredOne({hp = hp}) else text.restored({hp = hp, troops = raised})

    if left > 0 and a.plan.levels[8] == 3 and A.chance(50) then
        r.improve = treatmentRolls[1 + G.roll(0, 6)]
        r.learned = text.treatmentBonus({stat = treatmentStats[r.improve + 1]})
    end
    local over = a.plan.levels[19]
    if over > 0 and left > 0 and target.count < target.initial and not a.marked
        and (target.unit < 174 or target.unit > 191) and a.tier >= 0 and a.tier < 7
    then
        local extra = math.min(2147483647 - target.initial, overhealGains[over][a.tier + 1])
        if extra > 0 and A.chance(overhealOdds[a.tier + 1] + gradeValue(over, 0, 10, 25)) then
            r.count += extra
            r.initial += extra
            left = math.max(0, left - extra * target.health - 100)
            r.extra = if extra == 1 then text.overhealOne() else text.overheal({troops = extra})
        end
    end
    r.capacity = left
    if left == 0 then r.empty = text.suppliesSpent({hero = a.name}) end
end

local ailments = {42, 45, 50, 52, 54, 59, 60, 61, 62, 70, 71, 72, 73, 74, 75}

local function machineOrder(e: E.BattleAction, out: E.BattleActionResult)
    if e.stage == "round" and not e.battle.placement then
        if e.left[cell.firedVolley] ~= 0 then remember(out.left[cell.firedVolley], 0) end
        if e.right[cell.firedVolley] ~= 0 then remember(out.right[cell.firedVolley], 0) end
        return
    elseif e.stage == "selected" then
        treat(e, out.recovery)
        return
    end
    local actor, r = e.actor, out.change
    if actor.side < 0 then return end
    local old = if actor.side == 0 then e.left else e.right
    local edits = if actor.side == 0 then out.left else out.right
    if e.stage == "activate" and not e.battle.quick and actor.unit == C.creature.firstAidTent
        and (if actor.side == 0 then e.attacker else e.defender) >= 0
    then
        for i = 0, 20 do
            local ally = e.allies[i]
            r.wound[i] = ally.generation > 0 and not ally.temporary and ally.count > 0
                and ally.wound == 0 and ally.count ~= ally.initial
        end
    elseif e.stage == "modifiers" and e.battle.controller >= 0 and e.army.present then
        local v = e.army.plan.levels
        local tent = actor.unit == C.creature.firstAidTent and e.order == "cure"
        if tent and e.target.count > 0 then
            r.follow = e.army.leader.career.skills[27] > 0
            if v[18] > 0 then
                for _, id in ipairs(ailments) do r.dispel[id] = true end
            end
            if v[18] >= 2 then
                r.attack = if v[18] == 2 then 3 else 5
                r.defense = r.attack
            end
            if v[18] == 3 then
                r.speed = 1
                r.health = 2
            end
        end
        if e.human and e.order == "shoot" and actor.unit == C.creature.ballista
            and actor.count == 1 and A.chance(gradeValue(v[0], 10, 20, 20))
        then r.morale = true end
        if e.battle.placement then return end

        local flags = 0
        if not e.spent[0] and e.battle.round <= 0 and v[0] == 3 and (actor.unit == C.creature.ballista or tent) then
            flags += 1
        end
        if not e.spent[1] and v[6] == 3 and tent then flags += 2 end
        if flags > 0 or old[cell.orderActor] ~= 0 then
            remember(edits[cell.orderActor], if flags > 0 then actor.generation else 0)
            remember(edits[cell.extraOrders], flags)
        end
    elseif e.stage == "acted" and old[cell.orderActor] ~= 0 then
        remember(edits[cell.orderActor], 0)
        remember(edits[cell.extraOrders], 0)
        if e.battle.placement or actor.count == 0 or actor.generation ~= old[cell.orderActor] then return end
        for i = 0, 1 do
            r.again[i] = not e.spent[i] and bit32.band(old[cell.extraOrders], bit32.lshift(1, i)) ~= 0
        end
        if r.again[1] then r.note = T.advanced_classes.workshop.secondAction() end
    end
end

return table.freeze({
    cell = cell, machine = machine, gradeValue = gradeValue, output = output, healing = healing, refill = refill,
    inspect = inspect, describeStack = describeStack, deploy = deploy, muster = muster, machineOrder = machineOrder,
})
