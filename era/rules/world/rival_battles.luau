--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local State = require("../api/state")
local Aid = require("./aid_plan")
local game = W.game

local unit = C.creature
local maxStock = 2147483647

local function valuePits(_: E.Configuring, _r: E.ConfiguringResult)
    local fiend = game:creature(unit.pitFiend)
    if fiend then fiend.worth = math.min(1000000, fiend.worth * 6 // 5) end
end

local demonLine = {[unit.singleHornedDemon] = true, [unit.dualHornedDemon] = true}

-- What a Pit Lord may turn into Demons: neither the best troops, nor those
-- of the hero's specialty.
local function victim(creature: W.Creature, special: C.Creature): boolean
    local limit = if creature.faction == C.faction.inferno then 2 else 5
    local upgrade = game:creature(special)
    local better = if upgrade then upgrade.upgrade else nil
    return creature.living and creature.tier >= 1 and creature.tier <= limit and creature.id ~= special
        and creature ~= better and not demonLine[creature.id] and creature.id ~= unit.pitFoe
end

-- Pick one stack. If the army is full, the sacrifice must vacate its place.
-- Otherwise spend only enough health for whole demons.
local function sacrifice(hero: W.Hero, army: W.Army)
    local product = game:creature(unit.singleHornedDemon)
    if not product then return end
    local kind = hero.specialty
    local special = if kind == C.specialty.creature or kind == C.specialty.creatureUniversal then hero.specialtySubject
        else unit.none
    local troops, room, budget = army.troops, #army.troops < 7, 0
    local demons: W.Troop? = nil
    for _, troop in ipairs(troops) do
        local creature = game:creature(troop.creature)
        if creature and creature.id == unit.pitFoe then
            budget += troop.count * G.measure("power", 0, {of = "rival_recovery", level = creature.tier})
        elseif demonLine[troop.creature] then
            room = true
            demons = demons or troop
        end
    end
    if budget < product.health then return end
    local best: W.Troop? = nil
    local cost, payment, gain = 0, 0, 0
    for _, troop in ipairs(troops) do
        local creature = game:creature(troop.creature)
        if not creature or not victim(creature, special) then continue end
        local count = math.min(troop.count, budget // creature.health)
        local made = math.min(maxStock, count * creature.health // product.health)
        if made == 0 or (not room and count < troop.count) then continue end
        local pay = if room then math.ceil(made * product.health / creature.health) else troop.count
        local spent = pay * creature.health
        if made > gain or (made == gain and spent < cost) then
            best, cost, payment, gain = troop, spent, pay, made
        end
    end
    if not best then return end
    local place = best.slot
    best.count -= payment
    if demons then demons.count += gain
    elseif not army:add(unit.singleHornedDemon, gain) then army:set(place, unit.singleHornedDemon, gain) end
end

-- The winner gets losses back once, before a sacrifice. Field recovery can
-- fill an empty place again. The aid needs survivors, and only the better
-- of the two counts.
local function recover(e: E.HeroFought, hero: W.Hero, army: W.Army)
    local field = G.enabled("rival_recovery")
    local plan = Aid.current()
    local rank: Aid.Rank = if e.side == C.side.attacker and plan and plan.recovery then plan.level else 0
    if e.side == C.side.attacker and not e.opponent and G.enabled("rival_handicaps") then hero.mana = e.mana end
    local now: {[number]: W.Troop} = {}
    for _, troop in ipairs(army.troops) do now[troop.slot] = troop end
    for slot = 1, 7 do
        local old, troop = game:creature(e.army[slot - 1].unit), now[slot]
        if not old or troop and troop.creature ~= old.id then continue end
        local left = if troop then troop.count else 0
        local lost, back = e.army[slot - 1].count - left, 0
        if lost <= 0 then continue end
        if field then back = G.measure("health", lost, {of = "rival_recovery", level = old.tier, high = lost}) end
        if rank > 0 and left > 0 then
            back = math.max(back, G.measure("health", lost, {of = "rival_difficulty", rank = rank, level = old.tier, high = lost}))
        end
        if back > 0 then army:set(slot, old.id, left + back) end
    end
end

local function aftermath(e: E.HeroFought, _: E.HeroFoughtResult)
    local hero = e.hero
    local army, owner = hero.army, hero.owner
    if not e.won or not army or not owner or owner.human or e.human then return end
    recover(e, hero, army)
    if G.enabled("rival_recovery") then sacrifice(hero, army) end
end

-- A hero of the computer who goes back and forth between the same two
-- monoliths stops for the day at the fourth passage.
local crossing = {
    day = State.hero("rival_recovery.crossing_day"), from = State.hero("rival_recovery.crossing_from"),
    to = State.hero("rival_recovery.crossing_to"), count = State.hero("rival_recovery.crossing_count"),
}
local function passage(e: E.Visited, _: E.VisitedResult)
    local hero, gate = e.hero, e.object
    if e.human or not hero or not gate or gate.site ~= C.object.lithTwoway then return end
    local here = hero.square
    if not here or here == gate.square then return end
    local from, to = math.min(gate.id, here.id), math.max(gate.id, here.id)
    local again = crossing.day:get(hero) == game.day and crossing.from:get(hero) == from and crossing.to:get(hero) == to
    local count = if again then crossing.count:get(hero) + 1 else 1
    crossing.day:set(hero, game.day)
    crossing.from:set(hero, from)
    crossing.to:set(hero, to)
    crossing.count:set(hero, count)
    if count >= 4 then hero.movement = 0 end
end

return table.freeze({valuePits = valuePits, aftermath = aftermath, passage = passage})
