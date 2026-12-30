--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local N = require("../api/numbers")
local W = require("../api/world")
local State = require("../api/state")
local c, spell = C.creature, C.spell

type Ward = {spell: C.Spell, rank: C.Mastery}
local wards: {[number]: Ward} = {
    [c.firebird] = {spell = spell.fireShield, rank = C.mastery.basic},
    [c.phoenix] = {spell = spell.fireShield, rank = C.mastery.basic},
    [c.lesserTitan] = {spell = spell.protectionFromAir, rank = C.mastery.advanced},
    [c.greaterTitan] = {spell = spell.protectionFromAir, rank = C.mastery.advanced},
    [c.lordOfThunder] = {spell = spell.protectionFromAir, rank = C.mastery.advanced},
    [c.thunderbird] = {spell = spell.protectionFromAir, rank = C.mastery.advanced},
    [c.devil] = {spell = spell.protectionFromFire, rank = C.mastery.advanced},
    [c.archDevil] = {spell = spell.protectionFromFire, rank = C.mastery.advanced},
    [c.hellBaron] = {spell = spell.protectionFromFire, rank = C.mastery.advanced},
    [c.angel] = {spell = spell.protectionFromWater, rank = C.mastery.advanced},
    [c.archangel] = {spell = spell.protectionFromWater, rank = C.mastery.advanced},
    [c.supremeArchangel] = {spell = spell.protectionFromWater, rank = C.mastery.advanced},
    [c.youngBehemoth] = {spell = spell.protectionFromEarth, rank = C.mastery.advanced},
    [c.ancientBehemoth] = {spell = spell.protectionFromEarth, rank = C.mastery.advanced},
    [c.ghostBehemoth] = {spell = spell.protectionFromEarth, rank = C.mastery.advanced},
    [c.battleDwarf] = {spell = spell.slayer, rank = C.mastery.expert},
    [c.champion] = {spell = spell.shield, rank = C.mastery.basic},
    [c.silverPegasus] = {spell = spell.airShield, rank = C.mastery.basic},
    [c.unicorn] = {spell = spell.backlash, rank = C.mastery.basic},
    [c.warUnicorn] = {spell = spell.backlash, rank = C.mastery.basic},
}

local function extraCounter(id: number): boolean
    return id == c.youngBehemoth or id == c.ancientBehemoth or id == c.rustDragon or id == c.rogue or id == c.gorynych
end

local function longReach(id: number): boolean
    return id == c.devil or id == c.archDevil or id == c.hellBaron
end

-- A short ward lasts until the next round. Dispelling it creates an
-- opening until then. A hero's stronger or longer spell takes priority.
local function ward(battle: W.Battle)
    local rounds = 2
    for side = C.side.attacker, C.side.defender do
        for _, stack in ipairs(battle:stacks(side)) do
            local charm = wards[stack.creature]
            if charm and stack.alive and stack:effect(charm.spell) < rounds then
                stack:affect(charm.spell, rounds, charm.rank)
            end
        end
    end
end

local function guard(e: E.BattleSetup, _: E.BattleSetupResult)
    ward(e.battle)
end

local function renew(e: E.RoundStarted, _: E.RoundStartedResult)
    ward(e.battle)
end

local function answers(e: E.StackNumber, r: E.StackNumberResult)
    if e.number ~= "replies" then return end
    local unit = e.stack.creature
    if unit == c.ghostBehemoth then r.value += 2 elseif extraCounter(unit) then r.value += 1 end
end

-- The whole field is in reach during its own turn. The order of turns
-- still follows its ordinary speed.
local stride = State.stack("enhanced_monsters.stride")
local reach = 30

local function wake(e: E.StackTurn, _: E.StackTurnResult)
    local stack = e.stack
    if not longReach(stack.creature) or stride:on(stack) then return end
    local speed = stack.speed
    if speed < reach then
        stack.speed = speed + reach
        stride:set(stack, reach)
    end
end

local function rest(e: E.Ordered, _: E.OrderedResult)
    local stack = e.stack
    if not stack or e.order == "spell" or not stride:on(stack) then return end
    -- A new shape has already brought its own speed.
    if longReach(stack.creature) then stack.speed = math.max(0, stack.speed - stride:get(stack)) end
    stride:set(stack, 0)
end

-- Large bands of Ghosts dwindle every morning.
local function fade(army: W.Army?)
    if not army then return end
    for _, troop in ipairs(army.troops) do
        local count = troop.count
        if troop.creature == c.ghost and count > 100 then
            local left = G.measure("growth", count, {low = 1, high = count, creature = c.ghost, quantity = count})
            if left < count then troop.count = left end
        end
    end
end

local function decay(e: E.TurnStarted, _: E.TurnStartedResult)
    local player = e.player
    if not player then return end
    for _, hero in ipairs(W.game.heroes) do
        if hero.owner == player then fade(hero.army) end
    end
    for _, town in ipairs(player.towns) do
        if not town.garrison then fade(town.army) end
    end
end

local fire = table.freeze({spell.landMine, spell.fireWall, spell.spontaneousCombustion, spell.fireblast, spell.firestorm, spell.fireShield})
local destructive = table.freeze({spell.iceRay, spell.frostRing, spell.lightningBolt, spell.chainLightning,
    spell.titansLightningBolt, spell.decay, spell.meteorShower})

-- A vulnerability multiplies the damage that immunity and resistance left.
local function exposure(e: E.Damaging, r: E.DamagingResult)
    local target = e.target
    if e.spell < spell.first then return end
    local ghost = target.creature == c.ghost
    if not ghost and target.creature ~= c.mummy then return end
    if table.find(fire, e.spell) or (ghost and table.find(destructive, e.spell)) then
        r.amount = N.bounded(r.amount * G.measure("power", 100, {high = 1000}) // 100)
    end
end

-- Positive factors give spell power per attacker. Negative factors divide
-- the stack size. Spells without a factor use the duration for their rank.
-- "hold" keeps the victim from striking back if the reaction took hold.
type Reaction = {spell: C.Spell, chance: C.Amount, factor: C.Amount?, living: boolean?, hold: boolean?}
local blows: {[number]: Reaction} = {
    [c.zombie] = {spell = spell.disease, chance = 20, living = true},
    [c.redDragon] = {spell = spell.spontaneousCombustion, chance = 20, factor = 1, hold = true},
    [c.azureDragon] = {spell = spell.iceRay, chance = 20, factor = 4, hold = true},
    [c.crystalDragon] = {spell = spell.magicBolt, chance = 20, factor = 6, hold = true},
    [c.lesserTitan] = {spell = spell.lightningBolt, chance = 20, factor = 1, hold = true},
    [c.blackDragon] = {spell = spell.acidBreathDefense, chance = 20, hold = true},
    [c.wyvern] = {spell = spell.poison, chance = 20, living = true, hold = true},
    [c.boneDragon] = {spell = spell.sorrow, chance = 20, hold = true},
}
local shots: {[number]: Reaction} = {
    [c.beholder] = {spell = spell.weakness, chance = 10},
    [c.evilEye] = {spell = spell.weakness, chance = 20},
    [c.primitiveLizardman] = {spell = spell.disease, chance = 10, living = true},
    [c.advancedLizardman] = {spell = spell.disease, chance = 20, living = true},
    [c.arcticSharpshooter] = {spell = spell.dispelHelpful, chance = 100},
    [c.lavaSharpshooter] = {spell = spell.spontaneousCombustion, chance = 100, factor = -2},
}

local function able(stack: W.Stack): boolean
    return stack.alive and not stack.disabled
end

local function suitable(stack: W.Stack): boolean
    return stack.alive and not stack:is(C.trait.siegeWeapon) and not stack:is(C.trait.clone)
end

local function lasting(rank: C.Mastery, high: number): number
    return G.measure("duration", 1, {rank = rank, low = 1, high = high})
end

-- The spell takes hold without a cast, unless the stack resists it.
local function touch(source: W.Stack, target: W.Stack, id: C.Spell, rounds: number, rank: C.Mastery): boolean
    return not target:resist(id, source.control) and target:affect(id, rounds, rank)
end

-- A cast that is resisted or misses does no secondary damage and never
-- holds. It counts as a hit when the target lost health or, for acid, defense.
local function react(source: W.Stack, target: W.Stack, reaction: Reaction?): boolean
    if not reaction or not able(source) or not suitable(target) then return false end
    if reaction.living and (not target:is(C.trait.alive) or target:is(C.trait.undead)) then return false end
    if reaction.chance < 100 and G.roll(1, 100) > reaction.chance then return false end
    local unit, id, count = source.creature, reaction.spell, source.count
    local factor = reaction.factor or 0
    local hold = reaction.hold == true
    local acid = id == spell.acidBreathDefense
    if acid and target.defense <= 0 then
        -- Nothing is left to dissolve. The acid only burns.
        if target:resist(id, source.control) then return false end
        local life = target.life
        target:damage(N.bounded(count * 15), G.name("spell", id))
        return target.life < life
    elseif factor ~= 0 or acid or id == spell.dispelHelpful then
        local power = if factor > 0 then count * factor
            elseif factor < 0 then math.max(1, count // -factor)
            else lasting(C.mastery.basic, 255)
        local life, defense = target.life, target.defense
        if not source:cast(id, target.hex, C.mastery.basic, N.bounded(power)) or not target.alive then return false end
        if hold then
            if acid then
                if target.defense >= defense then return false end
            elseif target.life >= life then
                return false
            end
        end
        if acid then target:damage(N.bounded(count * 15), G.name("spell", id)) end
    else
        if not touch(source, target, id, lasting(C.mastery.basic, 255), C.mastery.basic) then return false end
        if unit == c.wyvern then
            target:show(C.effect.deathRipple)
            target:damage(N.bounded(count * 10), G.name("spell", id))
        end
    end
    return hold
end

local function aim(e: E.Attacking, _: E.AttackingResult)
    local boar = e.source
    if e.ranged or boar.creature ~= c.boar or not able(boar) or not suitable(boar) then return end
    if G.roll(1, 100) <= 30 then touch(boar, boar, spell.frenzy, 1, C.mastery.basic) end
end

local function hit(e: E.Attacked, r: E.AttackedResult)
    local source, target = e.source, e.target
    if not e.landed or source.control == target.control then return end
    local reaction = if e.ranged then shots[source.creature] else blows[source.creature]
    if react(source, target, reaction) then r.silence = true end
    -- The victim may have fallen in the meantime.
    if target.creature == c.mummy and able(target) and suitable(source)
        and touch(target, source, spell.curse, lasting(C.mastery.basic, 255), C.mastery.basic) then
        W.ui:log(T.enhanced_monsters.curse())
    end
    if target.disabled then r.silence = true end
end

local elements = table.freeze({
    {base = c.airElemental, upgrade = c.stormElemental, boon = spell.tailWind, shield = spell.airShield},
    {base = c.fireElemental, upgrade = c.energyElemental, boon = spell.bloodLust, shield = spell.fireShield},
    {base = c.waterElemental, upgrade = c.iceElemental, boon = spell.bless, shield = spell.backlash},
    {base = c.earthElemental, upgrade = c.magmaElemental, boon = spell.toughSkin, shield = spell.shield},
})

local function activate(e: E.StackReady, _: E.StackReadyResult)
    local stack = e.stack
    if not able(stack) or not suitable(stack) then return end
    local unit, wound = stack.creature, stack.wound
    if (unit == c.hydra or unit == c.chaosHydra) and wound > 0 and N.succeeds(G.measure("chance", 0)) then
        local health = G.measure("health", 10, {creature = unit, quantity = stack.count, high = math.min(1000, wound)})
        stack:heal(health)
        W.ui:log(T.enhanced_monsters.healed({health = health}))
    elseif unit == c.troll and stack.count < stack.initial then
        stack.count += 1
        stack.wound = math.min(G.roll(1, 30), stack.health - 1)
    else
        for _, element in ipairs(elements) do
            if unit ~= element.base and unit ~= element.upgrade then continue end
            local roll: C.Amount = G.roll(1, 100)
            if roll > 30 then return end
            local id = if roll <= 15 then element.boon else element.shield
            local rank: C.Mastery = if unit == element.base then C.mastery.basic else C.mastery.advanced
            touch(stack, stack, id, lasting(rank, if id == spell.airShield then 3 else 255), rank)
            return
        end
    end
end

local function special(id: number): string
    local hint = T.enhanced_monsters
    if id == c.wight then return hint.chill() end
    if id == c.wraith or id == c.manticore then return hint.paralyze() end
    if id == c.greenDragon then return hint.poison() end
    if id == c.goldDragon then return hint.petrify() end
    if id == c.ghostDragon then return hint.ethereal() end
    if id == c.hydra or id == c.chaosHydra then return hint.regenerate() end
    if id == c.ghost then return hint.decay() end
    if id == c.boar then return hint.frenzy() end
    if id == c.mummy then return hint.mummy() end
    if id == c.troll then return hint.troll() end
    if extraCounter(id) then return hint.extraRetaliation() end
    if id == c.ghostBehemoth then return hint.twoRetaliations() end
    if longReach(id) then return hint.reach() end
    return ""
end

local function describe(_: E.Configuring, _r: E.ConfiguringResult)
    local hint = T.enhanced_monsters
    for id = c.first, c.dracolich do
        local creature = W.game:creature(id)
        if not creature then continue end
        local text = ""
        local blow, shot, ward = blows[id], shots[id], wards[id]
        if blow then text ..= " " .. hint.melee({chance = blow.chance, spell = G.name("spell", blow.spell)}) end
        if shot then text ..= " " .. hint.ranged({chance = shot.chance, spell = G.name("spell", shot.spell)}) end
        if ward then text ..= " " .. G.name("spell", ward.spell) .. "." end
        for _, element in ipairs(elements) do
            if id == element.base or id == element.upgrade then
                text ..= " " .. hint.elemental({boon = G.name("spell", element.boon), shield = G.name("spell", element.shield)})
            end
        end
        local extra = special(id)
        if extra ~= "" then text ..= " " .. extra end
        if text ~= "" then creature.ability ..= text end
    end
end

return table.freeze({decay = decay, exposure = exposure,
    guard = guard, renew = renew, answers = answers, wake = wake, rest = rest,
    aim = aim, hit = hit, activate = activate, describe = describe})
