--!strict
local api = require("./api")

local function prepare(e: api.BattlePrepare, r: api.BattlePrepareResult)
    if e.stage == "encounter" then
        r.setEncounter, r.counter, r.seed = true, 90, 123
    end
end

local function apply(e: api.BattleReward, r: api.BattleRewardResult)
    if e.stage == "adventure" then
        if e.left[29] ~= 0 then
            r.field.kind, r.field.item, r.field.amount = "resource", 6, 90
        end
        return
    end
    if e.stage == "supplies" then
        -- A malformed field award must not commit a valid battle edit.
        r.left[31].write, r.left[31].value = true, -1
        r.field.kind, r.field.item, r.field.amount = "resource", 8, 1
        return
    end
    if e.stage ~= "final" then return end
    if e.machines[0].lost then
        -- A single bad debit invalidates the troop and memory edits as well.
        r.payment.change[0], r.payment.change[6] = -1, 100
        r.troops[0].count = 200
        r.memory[0].write, r.memory[0].value = true, -999
        r.left[31].write, r.left[31].value = true, -1
    elseif e.left[31] == 0 and e.memory[0] == 0 and e.wallet.resources[6] == 7 then
        r.payment.change[6] = 11
    end
end

local function place(e: api.BattleDeploy, r: api.BattleDeployResult)
    if e.stage == "reinforce" then
        r.left[29].write, r.left[29].value = true, 90
        for i = 0, 1 do
            local stack = r.arrivals.stacks[i]
            stack.unit, stack.count, stack.hex = 0, 90, 92
        end
        return
    end
    if e.stage == "field" and e.stacks[0].attack == 6 then
        r.stacks[0].attack = 99
        r.left[31].write, r.left[31].value = true, 1
        -- Two free slots cannot claim the same cell.
        r.stacks[1].unit, r.stacks[1].hex = 148, 18
        r.stacks[2].unit, r.stacks[2].hex = 148, 18
        return
    end
    if e.stage == "opening" then
        r.skillChanges[20] = 2
        r.skillChanges[28] = 1 -- absent second hero
        return
    end
    if e.stage ~= "formation" then return end
    r.positions[2] = 89
    local test = e.slots[4].count
    if test == 1 then r.positions[4] = 90 -- second cell of a Cavalier
    elseif test == 2 then r.positions[4] = 33 -- invisible column
    elseif test == 3 then r.positions[4] = 73 -- wall
    elseif test == 4 then r.positions[4] = 18 -- cart
    elseif test == 5 then r.positions[5] = 44 -- no occupant
    else r.rescueHex = 94 end -- wrong stage
end

local function result(e: api.BattleResult, r: api.BattleResultResult)
    if e.stage == "experience" then
        r.setExperience = true
        r.experience = e.ceiling + 1
    end
end

local function action(e: api.BattleAction, r: api.BattleActionResult)
    if e.stage == "environment" and e.scene.members[0].hex == 87 then
        local rejected, add = r.scene.effects[0], r.scene.stacks[0]
        rejected.op, rejected.target, rejected.spell, rejected.power = "influence", 19, 70, 1
        add.unit, add.count, add.hex = 0, 3, 18
        r.left[31].write, r.left[31].value = true, 1
    end
    if e.stage == "before" then
        r.command, r.attack = "skip", 100
        r.memory[1].write, r.memory[1].value = true, 1
        r.right[31].write, r.right[31].value = true, 1
    elseif e.stage == "concluding" and (e.memory[1] == 1 or e.left[31] ~= 0 or e.right[31] ~= 0) then
        r.attack = 100
    end
end

return { onBattlePrepare = api.at(433, prepare), onBattleReward = api.at(386, apply), onBattleDeploy = api.at(306, place),
    onBattleResult = api.at(499, result), onBattleAction = api.at(760, action) }
