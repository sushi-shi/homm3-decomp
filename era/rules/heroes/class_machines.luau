--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local N = require("../api/numbers")
local State = require("../api/state")
local W = require("../api/world")
local A = require("./class_traits")
local B = require("./class_blueprints")
local Commanders = require("./commanders")
local Officers = require("./career_officers")
local Careers = require("./careers")
local Facts = require("./class_facts")
local Field = require("./class_field")
local Records = require("./class_records")
local Notes = require("../battle/machine_notes")
local Profiles = require("../battle/machine_profiles")
local game, ui = W.game, W.ui

local machine = C.creatures.machine
local upgrade = Records.upgrade

-- What the tent can still give in this battle, and what it has given. The
-- windows ask the hero. The leader of a band has no fields of its own.
local capacity, healed = Careers.one("tentCapacity"), Careers.one("tentHealed")
local function supply(hero: W.Hero, side: C.Side, amount: number)
    Field.kept.budget:set(side, amount)
    if not hero.guest then capacity:set(hero, amount) end
end

local function gradeValue(grade: Records.Grade, first: C.Amount, second: C.Amount, last: C.Amount): C.Amount
    if grade == Records.grade.ultimate then return last end
    if grade == Records.grade.second then return second end
    if grade == Records.grade.first then return first end
    return 0
end

local function bonusShots(rate: number): number
    if rate >= 395 then return 3 end
    if rate >= 295 then return 2 end
    if rate >= 195 then return 1 end
    return 0
end

local shotsByRank = {1, 1, 2, 2, 3, 4}

local function output(h: Records.Adventurer, plan: Records.Engineering): {shots: number, efficiency: number}
    local skills, levels = h.career.skills, plan.levels
    local rate = 100 + 5 * skills[C.skill.siegeBallistics] + plan.maintained + plan.resisted + A.efficiencyBonus(h)
    for id = 0, #levels - 1 do
        if levels[id] > 0 then
            rate += B.design(id).grades[levels[id]].efficiency
        end
    end
    if levels[upgrade.fortification] == Records.grade.ultimate then
        rate += 5 * (skills[C.skill.siegeBallistics] + skills[C.skill.battlefieldBallistics]
            + skills[C.skill.firstAid])
    end
    for _, id in ipairs({
        C.item.stillEyeOfTheDragon, C.item.dragonWingTabard, C.item.bowstringOfTheUnicornsMane,
        C.item.emblemOfCognizance
    }) do
        if h.worn[id] then rate += 10 end
    end
    local shots = shotsByRank[skills[C.skill.battlefieldBallistics] + 1] + levels[upgrade.additionalShot]
    if h.worn[C.item.miredInNeutrality] then
        rate += 15
        shots += 1
    end
    if A.oneOf(h.hero, {C.hero.sirChristian, C.hero.gurnisson, C.hero.pyre}) then shots += 1 + math.min(5, h.level // 20) end
    rate -= 5 * shots
    if h.hero == C.hero.arlach then
        -- The cost of the bonus shots can lower the final shot count.
        rate += 14 + h.level
        rate -= 5 * bonusShots(rate)
        shots += bonusShots(rate)
    end
    return {shots = shots, efficiency = math.clamp(rate, 1, 2000)}
end

local function refill(h: Records.Adventurer, plan: Records.Engineering, mana: number, maximum: number): number
    if not h.worn[C.item.ammoCart] and not h.worn[C.item.helmOfTheAlabasterUnicorn] then return 0 end
    local grade = plan.levels[upgrade.replenishMana]
    local gain = gradeValue(grade, 5, 10, 30) + output(h, plan).efficiency // 20 - 5
    if h.worn[C.item.ammoCart] then gain += 2 end
    if h.worn[C.item.helmOfTheAlabasterUnicorn] then gain += 5 end
    if plan.levels[upgrade.supplyCart] == Records.grade.ultimate then gain += 20 end
    if grade == Records.grade.ultimate then maximum = math.max(maximum, 999) end
    return math.max(0, math.min(gain, maximum - mana))
end

local function healing(h: Records.Adventurer, plan: Records.Engineering, officer: Records.Officer?): number
    local rank = h.career.skills[C.skill.firstAid]
    local hp = if rank > 0 then A.rankValue(C.skill.firstAid, rank) + h.level * (if h.level < 25 then 8 else 12) else 20
    if h.specialty == C.skill.firstAid then hp = A.percent(hp, 110 + h.level) end
    if officer and A.passive(officer, Records.passive.tentHealing) then
        hp += A.percent(officer.level * 5, officer.traits[Records.trait.passive])
    end
    hp = A.percent(hp, 100 + gradeValue(plan.levels[upgrade.improvedTent], 25, 50, 50))
    return A.percent(hp, output(h, plan).efficiency)
end

-- What the First Aid Tent can still do in a battle, and who helps it.
type Tent = {officer: Records.Officer?, capacity: number}
type Gear = {read leader: Records.Adventurer, read plan: Records.Engineering, read mana: number, read maximum: number, read healed: number}
local function machineCard(gear: Gear, index: B.Machine, tent: Tent?): string
    local report = T.advanced_classes.workshop
    local stats = output(gear.leader, gear.plan)
    local text: string
    if index == B.machine.ballista then
        text = report.ballistaReport({efficiency = stats.efficiency, shots = stats.shots})
    elseif index == B.machine.ammoCart then
        text = report.cartReport({
            efficiency = stats.efficiency,
            mana = refill(gear.leader, gear.plan, gear.mana, gear.maximum),
        })
    elseif index == B.machine.firstAidTent and tent then
        local high = healing(gear.leader, gear.plan, tent.officer)
        text = report.tentInBattle({
            efficiency = stats.efficiency, low = high // 2, high = high, remaining = tent.capacity,
        })
    elseif index == B.machine.firstAidTent then
        text = report.tentReport({efficiency = stats.efficiency, healed = gear.healed})
    else
        text = report.catapultReport({efficiency = stats.efficiency})
    end
    -- The first improvement of the smith and that of the enchanter.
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
-- The card of a machine on the hero screen. It comes before the notes of
-- Machine Upgrades and holds them, because a click has only one box.
-- Where the machines begin on the hero screen, whose slots count from 0.
local firstMachineSlot = 13
local kinds: {Profiles.Machine} = {"ballista", "cart", "tent", "catapult"}
local function inspect(e: E.Clicked, r: E.ClickedResult)
    local hero, index = e.hero, e.slot - firstMachineSlot
    if not hero or not hero.owner or not hero.owner.present or index < B.machine.ballista
        or index > B.machine.all then return end
    local piece = hero:holds(e.slot + 1)
    local artifact = if piece then W.game:artifact(piece.artifact) else nil
    if not artifact
        or artifact.id ~= (if index == B.machine.all then C.item.catapult else index + C.item.ballista) then return end
    r.handled = true
    local about = if G.enabled("machine_upgrades") then Notes.card(hero, kinds[index + 1]) else artifact.description
    W.ui:popup(about .. "\n\n" .. machineCard({
        leader = Facts.leader(hero), plan = Facts.plan(hero), mana = hero.mana, maximum = hero.maxMana, healed = healed:get(hero),
    }, index, nil), {C.picture.artifact, artifact.id})
end

local machinePages: {B.Machine} = {B.machine.all, B.machine.ballista, B.machine.firstAidTent, B.machine.ammoCart}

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
            leader = Facts.leader(hero), plan = Facts.plan(hero), mana = hero.mana, maximum = hero.maxMana, healed = healed:get(hero),
        }, machinePages[stack.creature - C.creature.catapult + 1], {
            officer = officer, capacity = capacity:get(hero),
        })
    end
end

local machines = {C.creature.ballista, C.creature.ammoCart, C.creature.firstAidTent}
local tools = {C.item.ballista, C.item.ammoCart, C.item.firstAidTent}

-- The improvements of the machines of a side. The leader of a band has none.
local function workshop(battle: W.Battle, side: C.Side): Records.Levels?
    local hero = battle:hero(side)
    return if hero and hero.owner then Facts.plan(hero).levels else nil
end

-- The maintenance crew looks after what the hero had when the battle began.
local function muster(e: E.BattleStarted, _: E.BattleStartedResult)
    for side = 0, 1 do
        local hero, levels = e.battle:hero(side), workshop(e.battle, side)
        if not hero or hero.guest or not levels then continue end
        local mask = 0
        if levels[upgrade.maintainability] > 0 then
            for i, tool in ipairs(tools) do
                if hero:wears(tool) then mask = N.with(mask, i - 1) end
            end
        end
        Careers.brought:set(hero, mask)
    end
end

local function deploy(e: E.BattleSetup, _: E.BattleSetupResult)
    local battle = e.battle
    if not battle:human(C.side.attacker) and not battle:human(C.side.defender) then return end
    local grades: {Records.Grade} = {0, 0}
    for side = 0, 1 do
        local levels = workshop(battle, side)
        if not levels then continue end
        grades[side + 1] = levels[upgrade.versatility]
        if levels[upgrade.artificialGlory] == 0 then continue end
        for _, stack in ipairs(battle:stacks(side)) do
            if stack.creature == C.creature.ballista then stack:mark(C.trait.noMorale, false) end
        end
    end

    -- A machine needs its hex, the one before it if it is wide, and `extra`.
    local function join(side: C.Side, index: B.Machine, hex: C.Hex, extra: C.Hex)
        local hero, kind = battle:hero(side), game:machine(machines[index + 1])
        if not hero or not kind or not hero:wears(tools[index + 1]) or battle:at(hex) or battle:at(extra) then return end
        if kind:is(C.trait.doubleWide) and battle:at(hex + (if side == C.side.attacker then 1 else -1)) then return end
        battle:summon(side, kind.id, 1, hex)
    end

    local grade = grades[1]
    if grade > 0 then
        join(C.side.attacker, B.machine.ballista, 51, 52)
        join(C.side.attacker, B.machine.ammoCart, 18, 18)
        join(C.side.attacker, B.machine.firstAidTent, 153, 153)
    end
    if grade == Records.grade.ultimate and battle.surrounded then
        join(C.side.attacker, B.machine.ballista, 119, 120)
        join(C.side.attacker, B.machine.ammoCart, 168, 168)
        join(C.side.attacker, B.machine.firstAidTent, 32, 33)
    end
    if grades[2] > 0 then
        join(C.side.defender, B.machine.ballista, 67, 66)
        join(C.side.defender, B.machine.ammoCart, 32, 32)
        join(C.side.defender, B.machine.firstAidTent, 169, 169)
    end
    if grade >= Records.grade.second and battle.surrounded then
        for _, stack in ipairs(battle:stacks(C.side.attacker)) do
            if not machine(stack.creature) then continue end
            stack.health += 400
            stack.attack += 10
            stack.defense += 10
        end
    end
end

local treatmentStats = {"attack", "defense", "health", "damage", "speed"}
local treatmentRolls: {Field.Treatment} = {
    Field.treatment.attack, Field.treatment.attack, Field.treatment.defense, Field.treatment.defense,
    Field.treatment.health, Field.treatment.damage, Field.treatment.speed
}
local overhealGains: {[Records.Grade]: {number}} = {
    {6, 5, 4, 3, 2, 1, 1},
    {10, 7, 6, 5, 3, 2, 2},
    {20, 10, 10, 8, 5, 4, 3},
}
local overhealOdds = {80, 75, 70, 65, 63, 58, 35}

-- A trained hand at the tent also raises the dead, after the usual healing.
local function treat(battle: W.Battle, target: W.Stack)
    local hero = battle:hero(target.side)
    if not hero then return end
    local h, plan, tier = Facts.leader(hero), Facts.plan(hero), target.tier
    local budget = Field.kept.budget:get(target.side)
    if battle.quick or h.career.skills[C.skill.firstAid] == 0 or budget <= 0 or target.count > target.initial
        or (target.count == target.initial and target.wound == 0) then return end
    local text, health, short = T.advanced_classes.workshop, target.health, target.count < target.initial
    local half = healing(h, plan, Field.nurse(battle, target.side)) // 2
    local hp = half + G.roll(0, half)
    local left = math.max(0, budget - hp)

    -- Heal the wounded creature first. A partially restored casualty carries
    -- its missing hit points into the next hit.
    local excess = hp - target.wound
    local raised = math.clamp(math.ceil(excess / health), 0, target.initial - target.count)
    local wound = A.amount(raised * health - excess)
    target.wound = 0
    if raised > 0 then target.count += raised end
    if wound > 0 then target.wound = math.min(wound, health - 1) end
    if not hero.guest then healed:set(hero, math.min(2147483647, healed:get(hero) + hp)) end
    local learned: string? = nil
    if left > 0 and plan.levels[upgrade.treatment] == Records.grade.ultimate and A.chance(50) then
        local stat = treatmentRolls[1 + G.roll(0, 6)]
        local field = Field.treated(target.creature, stat)
        field:set(hero, math.min(1000, field:get(hero) + 1))
        learned = text.treatmentBonus({stat = treatmentStats[stat + 1]})
    end
    if learned then ui:log(learned) end
    ui:log(if raised == 1 then text.restoredOne({hp = hp}) else text.restored({hp = hp, troops = raised}))
    local over = plan.levels[upgrade.overheal]
    if over > 0 and left > 0 and short and not Commanders.figure(target.creature) and tier >= 1 and tier <= 7 then
        local extra = overhealGains[over][tier]
        if A.chance(overhealOdds[tier] + gradeValue(over, 0, 10, 25)) then
            target.initial += extra
            target.count += extra
            left = math.max(0, left - extra * health - 100)
            ui:log(if extra == 1 then text.overhealOne() else text.overheal({troops = extra}))
        end
    end
    supply(hero, target.side, left)
    if left == 0 then ui:log(text.suppliesSpent({hero = hero.name})) end
end

local ailments = {
    C.spell.curse, C.spell.weakness, C.spell.sorrow, C.spell.misfortune, C.spell.muckAndMire, C.spell.berserk, C.spell.hypnotize,
    C.spell.forgetfulness, C.spell.blind, C.spell.stoneGaze, C.spell.poison, C.spell.bind, C.spell.disease,
    C.spell.paralyze, C.spell.age,
}

-- A lucky crew loads twice. It is drawn before the shot.
local eager = State.stack("classes.eager") :: Field.Mark
-- The round in which the machine has had its second turn, for a quick crew
-- in the first round and for the assistants of the tent.
local rushed, assisted = State.stack("classes.rushed"), State.stack("classes.assisted")

local function medicine(e: E.Aiming, _: E.AimingResult)
    local battle, machine, target = e.battle, e.stack, e.target
    if not machine or battle.placement then return end
    eager:set(machine, 0)
    local levels = workshop(battle, battle.control)
    if not levels then return end
    if machine.creature == C.creature.ballista and e.order == "shoot" then
        if Field.played(battle) and machine.count == 1
            and A.chance(gradeValue(levels[upgrade.artificialGlory], 10, 20, 20)) then
            eager:set(machine, 1)
        end
        return
    end
    local grade = levels[upgrade.herbalism]
    if machine.creature ~= C.creature.firstAidTent or e.order ~= "heal" or not target or not target.alive or grade == 0 then return end
    for _, id in ipairs(ailments) do
        if target:effect(id) > 0 then target:dispel(id) end
    end
    if grade >= Records.grade.second then
        local strength = if grade == Records.grade.second then 3 else 5
        target.attack += strength
        target.defense += strength
    end
    if grade == Records.grade.ultimate then
        target.speed += 1
        target.health += 2
    end
end

local moraleText = C.phrase.goodMoraleFormat
local function served(e: E.Ordered, _: E.OrderedResult)
    local battle, machine, target = e.battle, e.stack, e.target
    if not machine or battle.placement or not machine.alive then return end
    local tent = machine.creature == C.creature.firstAidTent and e.order == "heal"
    local hero, levels = battle:hero(battle.control), workshop(battle, battle.control)
    if not hero or not levels then return end
    if tent and target and target.alive and Facts.leader(hero).career.skills[C.skill.firstAid] > 0 then treat(battle, target) end
    if eager:on(machine) then
        eager:set(machine, 0)
        if machine.morale >= 1 and not machine:is(C.trait.morale) then
            machine:mark(C.trait.done, false)
            machine:mark(C.trait.morale, true)
            ui:sound("GoodMrle.wav")
            machine:show(C.effect.mirth)
            ui:log(game:phrase(moraleText, {machine.name}) or "")
        end
    end
    local first = battle.round == 1 and levels[upgrade.artificialGlory] == Records.grade.ultimate
        and rushed:get(machine) ~= battle.round
        and (tent or machine.creature == C.creature.ballista)
    local second = tent and levels[upgrade.improvedTent] == Records.grade.ultimate
        and assisted:get(machine) ~= battle.round
    if not first and not second then return end
    if first then rushed:set(machine, battle.round) end
    if second then assisted:set(machine, battle.round) end
    machine:mark(C.trait.done, false)
    if second then ui:log(T.advanced_classes.workshop.secondAction()) end
end

-- The tent finds work at every stack that has lost somebody.
local function bandage(e: E.StackReady, _: E.StackReadyResult)
    local battle, tent = e.battle, e.stack
    if battle.quick or tent.creature ~= C.creature.firstAidTent or not battle:hero(tent.side) then return end
    for _, ally in ipairs(battle:stacks(tent.side)) do
        if ally.alive and ally.wound == 0 and ally.count ~= ally.initial and ally.health > 1
            and not ally:is(C.trait.clone) and not ally:is(C.trait.summoned) then ally.wound = 1 end
    end
end

-- Nobody has healed anybody yet.
local function empty(e: E.BattleSetup, _: E.BattleSetupResult)
    for side = 0, 1 do
        local hero = e.battle:hero(side)
        if hero and not hero.guest then healed:set(hero, 0) end
    end
end

local function towers(e: E.HeroNumber, r: E.HeroNumberResult)
    local battle = W.game.battle
    if not battle or not e.hero then return end
    for side = 0, 1 do
        if battle:hero(side) == e.hero then
            local scaled = A.percent(r.value, Field.kept.efficiency:get(side))
            if scaled > 0 then r.value = scaled end
        end
    end
end

return table.freeze({
    machine = machine, gradeValue = gradeValue, output = output, healing = healing, refill = refill,
    inspect = inspect, describeStack = describeStack, deploy = deploy, muster = muster, supply = supply, healed = healed,
    medicine = medicine, served = served, bandage = bandage, empty = empty, towers = towers,
})
