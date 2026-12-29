--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local Roster = require("./companion_roster")
local Traits = require("./commander_traits")

-- Fill an existing stack before opening a new slot. Keep the projected army
-- between recruits so two enemy stacks cannot claim the same empty slot.
local function fitRecruits(e: E.BattlePrepare, r: E.BattlePrepareResult)
    local army: {{unit: number, count: number}} = {}
    for i = 0, #e.army - 1 do
        table.insert(army, { unit = e.army[i].unit, count = e.army[i].count })
    end
    for i = 0, #e.enemy - 1 do
        local count = r.take[i]
        if count == 0 then continue end
        local unit = e.enemy[i].unit
        local selected = 0
        for j, stack in ipairs(army) do
            if stack.unit == unit and stack.count <= 2147483647 - count then
                selected = j
                break
            end
            if selected == 0 and stack.unit < 0 then selected = j end
        end
        if selected == 0 then
            r.take[i] = 0
        else
            army[selected].unit = unit
            army[selected].count += count
        end
    end
end

-- Splitting a species among several stacks must preserve its total levy.
-- Give out the whole shares, then the largest fractions in army order.
local function persuade(e: E.BattlePrepare, r: E.BattlePrepareResult, percent: number)
    local fractions: {number} = {}
    for i = 0, #e.enemy - 1 do
        local scaled = e.enemy[i].count * percent
        r.take[i] = scaled // 100
        table.insert(fractions, scaled % 100)
    end
    local seen: {[number]: boolean} = {}
    for i = 0, #e.enemy - 1 do
        local unit = e.enemy[i].unit
        if seen[unit] then continue end
        seen[unit] = true
        local sum = 0
        for j = i, #e.enemy - 1 do
            if e.enemy[j].unit == unit then sum += fractions[j + 1] end
        end
        while sum >= 100 do
            local best = i
            for j = i + 1, #e.enemy - 1 do
                if e.enemy[j].unit == unit and fractions[j + 1] > fractions[best + 1] then best = j end
            end
            r.take[best] += 1
            fractions[best + 1] = 0
            sum -= 100
        end
    end
    if e.stage == "recruit" and not e.localAttacker then fitRecruits(e, r) end
end

local function prepare(e: E.BattlePrepare, r: E.BattlePrepareResult)
    if e.stage ~= "route" and e.stage ~= "recruit" and e.stage ~= "reserve" then return end
    if (Roster.commanders() or Roster.henchmen()) ~= G.feature() then return end
    -- Strategic estimates skip both companions. Resolve AI battles on the
    -- tactical field so they deploy and can survive, fall and earn rewards.
    if e.stage == "route" then
        if not e.leftHuman and not e.rightHuman and not e.shortcut and e.armies
            and (e.attacker >= 0 or e.defender >= 0) then
            r.route = "play"
        end
    elseif e.stage == "recruit" and e.defendingPlayer < 0 and e.defender < 0 and e.bribe > 0 then
        persuade(e, r, e.bribe)
    elseif e.stage == "reserve" and e.localAttacker and e.rival >= 0 and e.lure > 0 then
        persuade(e, r, e.lure)
    end
end

local function deploy(e: E.BattleDeploy, r: E.BattleDeployResult)
    if e.stage ~= "commander" or Roster.commanders() ~= G.feature() then return end
    if e.commanderHex == 0 then
        local home = if e.side == 0 then 88 else 98
        local best = math.huge
        -- Odd rows sit half a hex to the left. Columns 0 and 16 are walls.
        for hex = 1, 185 do
            local column = hex % 17
            if column == 0 or column == 16 or e.blocked[hex] then continue end
            local row = hex // 17
            local dy = row - home // 17
            local dx = 2 * (column - home % 17) + (home // 17) % 2 - row % 2
            local distance = dx * dx + 3 * dy * dy
            if distance < best then
                best = distance
                r.commanderHex = hex
            end
        end
        if r.commanderHex == 0 then return end
    end
    if e.support ~= "none" or (e.surrounded and e.limit > 0) then return end
    if e.faction == Traits.class.hierophant then
        r.support = "tent"
        r.number = e.level + 1
    elseif e.faction == Traits.class.ogre then
        r.support = "ballista"
        r.number = (e.level + 1) // 4 + 1
    end
    if e.limit > 0 then r.number = math.min(e.limit, r.number) end
end

-- The host first merges extra machines with a stack already on the field.
-- These restrictions apply only when the officer needs a fresh position.
local function support(e: E.MachineStack, r: E.MachineStackResult)
    if e.phase ~= "profile" or e.origin ~= "support" or Roster.commanders() ~= G.feature() then return end
    if e.bank or (e.machine == "ballista" and e.side == 1 and e.fortified) then r.count = 0 end
end

local function settle(e: E.BattleResult, r: E.BattleResultResult)
    if e.stage ~= "settle" or e.npc.status ~= "alive" or Roster.commanders() ~= G.feature() then return end
    if not e.survived then
        r.commander = if Traits.wearing(e.npc, C.item.helmOfImmortality) then "protect" else "fall"
        return
    end
    r.commander = "survive"
    for i = 0, #e.npc.equipment - 1 do
        r.credit[i] = e.npc.equipment[i] >= 0 and e.npc.battles[i] < 10000
    end
end

return table.freeze({ prepare = prepare, deploy = deploy, support = support, settle = settle })
