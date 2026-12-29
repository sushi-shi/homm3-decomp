--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local Rows = require("./talent_rows")
local Formation = require("./talent_deployment")
local N = require("./battle_numbers")
local unit, spell = C.creature, C.spell

local function block(e: E.StackTrigger, r: E.StackTriggerResult)
    local percent = if e.stack.unit == unit.dracolich then 20 else 0
    local part, chance = 0, 0
    for i = 0, #e.stack.rows - 1 do
        local row = e.stack.rows[i]
        if row.kind == string.byte("B") then
            percent = Rows.whole(Rows.modify(0, row) + 0.5)
        elseif row.kind == string.byte("L") then
            -- Above 100 the detail gives the odds, below it the part
            -- of a successful blow that can be held off.
            if row.detail >= 100 then
                chance, part = row.detail - 100, row.level
            else
                chance, part = row.level, row.detail + 1
            end
        end
    end
    if percent ~= 0 and G.roll(1, 100) <= percent then
        r.block = "full"
        r.effect = C.effect.block
        r.damage = 0
        return
    end
    if e.stack.rank < 0 then return end
    local held = chance > 0 and G.roll(1, 100) <= chance
    if e.stack.banner == 7 and G.roll(1, 100) <= 25 then
        part = if held then math.max(part, 50) else 50
        held = true
        chance = math.max(chance, 25)
    end
    if not held or part < 1 then return end
    r.block = "partial"
    r.effect = C.effect.partialBlock
    r.chance = chance
    r.part = part
    r.damage = Rows.whole(e.damage * (100 - math.min(100, part)) / 100)
end

-- Natural regeneration and the Elixir share one allowance. Rank healing
-- adds a second amount, even for creatures without innate regeneration.
local function regenerate(e: E.StackTrigger, r: E.StackTriggerResult)
    local amount = 0
    if e.nativeRegen or e.stack.unit == unit.hellHydra or e.commanderRegen
        or (e.worn[C.item.elixirOfLife] and e.living) then
        local total = 0
        for town = 0, #e.topHealth - 1 do total += e.topHealth[town] end
        amount = math.max(total * 40 // (100 * #e.topHealth), e.hp // 5)
    end
    if not e.commanderRegen then
        for i = 0, #e.stack.rows - 1 do
            local row = e.stack.rows[i]
            if row.kind ~= string.byte("r") then continue end
            if G.roll(1, 100) <= row.detail then amount += row.level end
            break
        end
    end
    r.heal = N.bounded(amount)
end

local function thunderSlot(e: E.StackTrigger): number
    if e.step ~= "after" or not e.classes or not e.trained or e.summoned or e.clone
        or e.stack.unit >= unit.catapult or not e.worn[C.item.titansThunder] then return -1 end
    for i = 0, #e.stack.rows - 1 do
        if e.stack.rows[i].kind == 0 then return i end
    end
    return -1
end

-- Expert, advanced and basic casts use separate passes through the
-- table. Each cast spends its own resistance roll before the next row.
-- Hits have a single pass and skip the die for guaranteed spells.
local function cast(e: E.StackTrigger, r: E.StackTriggerResult)
    local hit = e.step == "hit"
    if e.stack.rank < 0 or (not hit and not e.human) then return end
    local order = if hit then "c" elseif e.step == "after" then "aKk" else "pJj"
    local rows = e.stack.rows
    local free = thunderSlot(e)
    local length = #order * #rows
    for cursor = e.cursor, length - 1 do
        local pass = cursor // #rows
        local index = cursor % #rows
        local row = rows[index]
        local kind = string.byte(order, pass + 1)
        local id, percent = row.detail, row.level
        if kind == string.byte("k") and index == free then
            id, percent = spell.titanBolt, 25
        elseif row.kind ~= kind then
            continue
        end
        if percent == 0 or id > spell.acidBreath then continue end
        if (not hit or percent < 100) and G.roll(1, 100) > percent then continue end
        r.spell = id
        r.rank = 3 - pass
        r.power = 3
        if cursor + 1 < length then r.resume = cursor + 1 end
        return
    end
end

local function canTurn(id: number): boolean
    if id < 0 or id == unit.werewolf then return false end
    if id >= unit.azureDragon and id <= unit.rustDragon then return false end
    if id >= unit.supremeArchangel and id <= unit.sacredPhoenix then return false end
    if id >= unit.emissaryOfWar and id <= unit.emissaryOfLore then return false end
    return id < unit.paladinA or id > unit.astralSpiritD
end

local function impact(e: E.StackTrigger, r: E.StackTriggerResult)
    if e.stack.unit ~= unit.werewolf then return end
    local night = e.day % 28
    local moon = e.active and night >= 14 and night <= 16
    if moon and e.cursor == 0 then
        r.spell = spell.berserk
        r.power = 3
        r.turns = 2
        r.resume = 1
        return
    end
    if not canTurn(e.opponent) or not e.opponentLiving then return end
    local chance = if moon then 40 else 20
    if G.roll(1, 100) > chance or e.opponents < 1 or e.baseHp <= 0 then return end
    r.unit = unit.werewolf
    r.count = N.bounded(math.max(1, e.opponentHp * e.opponents // e.baseHp))
    r.effect = C.effect.sacrificeSlay
end

local function trigger(e: E.StackTrigger, r: E.StackTriggerResult)
    if e.step == "block" then
        block(e, r)
    elseif e.step == "regenerate" then
        regenerate(e, r)
    elseif e.step == "deploy" or e.step == "turn" then
        Formation.renew(e, r)
    elseif e.step == "enchant" then
        Formation.enchant(e, r)
    elseif e.step == "guard" then
        Formation.guards(e, r)
    elseif e.step == "impact" then
        impact(e, r)
    else
        cast(e, r)
    end
end

return table.freeze({trigger = trigger})
