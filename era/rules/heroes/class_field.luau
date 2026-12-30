--!strict
-- What the rules of the advanced classes know about a battle: the hero and the
-- officer of each side, and the numbers that they keep until it is over.
local C = require("../api/catalog")
local State = require("../api/state")
local W = require("../api/world")
local Careers = require("./careers")
local Commanders = require("./commanders")
local Facts = require("./class_facts")
local Records = require("./class_records")
local ui = W.ui

type PerSide = State.Saved<number>
type PerStack = State.Saved<W.Stack>

-- Numbers of a side, and the list of those that one file declares. A battle
-- that is fought again begins with them all at zero, so each file that keeps
-- such numbers calls `begin` with its list.
local function ledger(): ({PerSide}, (name: string) -> PerSide)
    local list: {PerSide} = {}
    return list, function(name: string): PerSide
        local field = State.side("classes." .. name)
        table.insert(list, field)
        return field
    end
end
local fields, side = ledger()

local spells = 70
-- For each spell: whether the hero has cast it with mastery in this battle,
-- and whether it was so in this round.
local inBattle: {PerSide}, inRound: {PerSide} = {}, {}
local combatSpells: {number} = {}
for id = 10, spells - 1 do
    table.insert(combatSpells, id)
    inBattle[id] = side("cast." .. tostring(id))
    inRound[id] = side("round." .. tostring(id))
end
-- The spells that a specialist cannot cast until the next round.
local closed: {PerSide} = {}
for id = 10, spells - 1 do closed[id] = side("closed." .. tostring(id)) end

export type Head = {
    read side: number, read hero: W.Hero, read leader: Records.Adventurer, read power: number,
}
export type Team = Head & {read officer: Records.Officer}

-- The hero of a side, nothing without one. The computer asks for thousands of
-- spells and blows in one turn what the heroes make of them, so a rule that
-- answers there takes only the hero and asks for the officer when it needs one.
local function head(battle: W.Battle, number: number): Head?
    local hero = battle:hero(number)
    if not hero then return nil end
    return {side = number, hero = hero, leader = Facts.leader(hero), power = hero:primary(2)}
end

-- The officer that stands in the battle or has fallen in it.
local function chief(battle: W.Battle, own: Head): Records.Officer
    local officer = if Commanders.stack(battle, own.side) then Facts.officer(own.hero) else nil
    return officer or Facts.nobody
end

-- Both of them.
local function team(battle: W.Battle, number: number): Team?
    local own = head(battle, number)
    if not own then return nil end
    return {side = own.side, hero = own.hero, leader = own.leader, power = own.power, officer = chief(battle, own)}
end

-- The officer whose training helps a First Aid Tent, also from outside the
-- battle.
local function nurse(battle: W.Battle, number: number): Records.Officer?
    local hero = battle:hero(number)
    local officer = if hero then Facts.officer(hero) else nil
    if officer and not Commanders.stack(battle, number) then
        officer = table.clone(officer)
        officer.reserve = true
    end
    return officer
end

local function rank(own: Head?, skill: number): number
    return if own then own.leader.career.skills[skill] else 0
end

local function played(battle: W.Battle): boolean
    return battle:human(0) or battle:human(1)
end

-- What a rule says and shows at a stack. An unseen battle has neither.
type Cue = {read text: string?, read sound: string?, read effect: number?}
local function cue(battle: W.Battle, stack: W.Stack?, what: Cue)
    if battle.quick then return end
    if what.text then ui:log(what.text) end
    if what.sound then ui:sound(what.sound) end
    if stack and what.effect then stack:show(what.effect) end
end

local function machine(id: number): boolean
    return id >= C.creature.catapult and id <= C.creature.ammoCart
end

-- War machines and the towers of a siege.
local function engine(id: number): boolean
    return machine(id) or id == C.creature.arrowTowers
end

-- What the First Aid Tent taught a kind of creature: attack, defense, health,
-- damage and speed.
local function treated(unit: number, stat: number): State.Saved<W.Hero>
    return Careers.one("treated." .. tostring(unit) .. "." .. tostring(stat))
end

local kept = table.freeze({
    -- From the training before the battle: percent, shots of an own Ballista,
    -- the volley before the first round and the ray after it.
    efficiency = side("efficiency"), shots = side("shots"), volleyMin = side("volleyMin"), volleyMax = side("volleyMax"),
    boltBase = side("boltBase"), boltTimes = side("boltTimes"), omen = side("omen"),
    foreseen = side("foreseen"), foresight = side("foresight"), scouted = side("scouted"), scoutBonus = side("scoutBonus"),
    rayed = side("rayed"), opening = side("opening"),
    -- Blows and the officer.
    gold = side("gold"), experience = side("experience"), softened = side("softened"), rescued = side("rescued"),
    follows = side("follows"), summons = side("summons"), machines = side("machines"), called = side("called"),
    risen = side("risen"), closedWound = side("closedWound"), repeated = side("repeated"), fresh = side("fresh"),
    answers = side("answers"),
    prey = side("prey"), herd = side("herd"), souls = side("souls"), shooting = side("shooting"),
    volley = side("volley"), budget = side("budget"),
    -- Morale that a spell gives or takes for this round.
    cheer = side("cheer"), gloom = side("gloom"),
    -- The resistance that a spell of the side has met last, plus one.
    ward = side("ward"),
    -- The present spell: paid by the hero for the officer, made stronger, one
    -- that a Battlemage casts before the first order, and what it has hit.
    paid = side("paid"), boosted = side("boosted"), opened = side("opened"), hitSpell = side("hitSpell"),
    hitStack = side("hitStack"), arrow = side("arrow"), mines = side("mines"),
    -- What the present spell does at expert rank, and the health of its target
    -- before it.
    strength = side("strength"), lifeBefore = side("lifeBefore"),
})

-- What the damage of the hero's spells depends on in this battle.
local function power(number: number, hero: W.Hero): Records.SpellPower
    return Facts.power(hero, {spell = kept.foreseen:get(number), power = kept.foresight:get(number)})
end

-- Numbers of a stack.
local function stack(name: string): PerStack
    return State.stack("classes." .. name)
end
local mark = table.freeze({
    -- What the stack has drawn for the blows of the present order: its luck in
    -- percent, -1 for bad luck, and how many blows it adds.
    fortune = stack("fortune"), strikes = stack("strikes"),
    -- The health that the present blow gives back, the damage that it dealt
    -- to a neighbor and what a Fire Shield makes of that.
    drained = stack("drained"), dealt = stack("dealt"), reflected = stack("reflected"),
    blinds = stack("blinds"), burn = stack("burn"), crippled = stack("crippled"),
    -- The first Shield of a master holds off a blow and a spell once.
    wardedBlow = stack("wardedBlow"), wardedSpell = stack("wardedSpell"), stoneHit = stack("stoneHit"),
    -- Spells of a master that wait for their moment.
    fireShield = stack("fireShield"), leech = stack("leech"), bless = stack("bless"), precision = stack("precision"),
    mirth = stack("mirth"), weakness = stack("weakness"), ray = stack("ray"),
})

-- A battle begins, perhaps once more.
local function begin(more: {PerSide})
    for number = 0, 1 do
        for _, list in ipairs({fields, more}) do
            for _, one in ipairs(list) do
                if one:on(number) then one:set(number, 0) end
            end
        end
        kept.efficiency:set(number, 100)
    end
end

-- The number of the stack whose order is carried out, and what it is.
export type Order = "none" | "move" | "defend" | "attack" | "shoot" | "cast" | "hero" | "other"
local kinds: {Order} = {"none", "move", "defend", "attack", "shoot", "cast", "hero", "other"}
local order = State.battle("classes.order")
local function current(battle: W.Battle): Order
    return kinds[order:get(battle)] or "none"
end
-- Who acts and at whom, and the target of the blow that falls now.
local actor, goal, struck = State.battle("classes.actor"), State.battle("classes.goal"), State.battle("classes.struck")
local commander = State.battle("classes.commander")
local function give(battle: W.Battle, kind: Order, by: W.Stack?, at: W.Stack?)
    order:set(battle, table.find(kinds, kind) or 0)
    actor:set(battle, if by then by.id else 0)
    goal:set(battle, if at then at.id else 0)
    commander:set(battle, battle.control)
end

-- What the last Fireball of the player will burn at the next round.
local fire = State.battle("classes.fire")

return table.freeze({
    ledger = ledger, fire = fire, begin = begin, head = head, chief = chief, team = team, nurse = nurse, rank = rank, played = played, cue = cue,
    machine = machine, engine = engine, power = power, treated = treated, current = current, give = give, actor = actor, goal = goal, struck = struck,
    commander = commander, mark = mark,
    combatSpells = combatSpells, inBattle = inBattle, inRound = inRound, closed = closed,
    kept = kept,
})
