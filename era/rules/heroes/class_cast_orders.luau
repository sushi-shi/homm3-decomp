--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local A = require("./class_traits")
local spell = require("./hero_spells").id

local function opening(e: E.BattleCast, r: E.BattleCastResult)
    if e.battle.quick or e.leader.career.path ~= A.Battlemage then return end
    -- Drawing from the full book range keeps the extra chance for Fireball
    -- and Ice Bolt. The last unsuccessful attempt still consumes a draw.
    for attempt = 1, 50 do
        local id = G.roll(spell.magicArrow, spell.meteorShower)
        if attempt == 50 then return end
        if id == spell.chainLightning then id = spell.fireball
        elseif id == spell.frostRing then id = spell.iceBolt end
        if not e.learned[id] then continue end
        local enemy = 21 * (1 - e.order.side)
        for _ = 1, 99 do
            local slot = G.roll(0, 6)
            local stack = e.targets[enemy + slot]
            if stack.active and not A.siegeUnit(stack.unit) then
                r.target = slot
                r.strike.spell = id
                r.strike.rank = 0
                r.strike.power = 3
                return
            end
        end
        return
    end
end

-- Each entry has a fixed position in the hero's saved enchantment record.
local carried = table.freeze({27, 28, 29, 30, 31, 32, 33, 34, 36, 41, 43, 44, 46, 48, 49, 51, 53, 55, 56, 58})

local function memory(e: E.BattleCast, m: E.CastMemory)
    if e.step == "remember" then
        if e.leader.career.path ~= A.Druid then return end
        m.maxRounds = 99
        local previous, slots = -1, 0
        for _ = 1, 3 do
            local slot = G.roll(0, 7)
            if slot == previous then slot = G.roll(0, 7) end
            previous = slot
            slots = bit32.bor(slots, bit32.lshift(1, slot))
        end
        m.slots = slots
    else
        -- Leaving tactics still has one round reset ahead of it.
        m.slots = e.savedSlots
        m.turns = if e.afterTactics then 3 else 2
        m.sound = "PRAYER.wav"
    end
    for i, id in ipairs(carried) do m.spells[i - 1] = id end
end

local function pace(e: E.BattleCast, change: E.CastChange, side: number, bonus: number)
    for slot = 0, 20 do
        local index = 21 * side + slot
        local stack = e.targets[index]
        if stack.count > 0 and stack.unit >= 0 and stack.unit < C.creature.catapult then
            change.speed[index] = math.clamp(stack.speed + bonus, if bonus < 0 then 2 else 1, 1000)
        end
    end
end

local function begin(e: E.BattleCast, change: E.CastChange, force: E.CastForce)
    local id = e.cast.spell
    if e.leader.career.skills[C.skill.earthMagic] >= 4 then
        if id == spell.meteorShower then
            change.originalSprite = "C08spE0.def"
            change.sprite = "Meteor.def"
        elseif id == spell.implosion then
            change.originalSprite = "C05spE0.def"
            change.sprite = "Implosion.def"
        end
    end
    if e.order.week == 30 and id == spell.haste and not force.hastened then
        force.hastened = true
        pace(e, change, e.order.side, 1)
    elseif e.order.week == 29 and id == spell.slow and not force.slowed then
        force.slowed = true
        pace(e, change, 1 - e.order.side, -1)
    end
end

return table.freeze({opening = opening, memory = memory, begin = begin})
