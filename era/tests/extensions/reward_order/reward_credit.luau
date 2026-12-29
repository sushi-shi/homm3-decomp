--!strict
local api = require("./api")

local function prepare(e: api.BattlePrepare, r: api.BattlePrepareResult)
    if e.stage == "encounter" then
        r.setEncounter, r.counter = true, e.encounter.counter + 2
        r.roll, r.seed = 3, 12
    end
end

local function apply(e: api.BattleReward, r: api.BattleRewardResult)
    if e.stage == "adventure" then
        if e.left[29] == 12 then
            r.field.kind, r.field.item, r.field.amount = "resource", 6, e.left[29]
        end
        return
    end
    if e.stage == "supplies" then
        if e.step == 0 then
            r.left[30].write, r.left[30].value = true, e.recipient.id + 1
            r.next = "defender"
        elseif e.recipient.side == 1 and e.left[30] == e.attacker + 1 and e.wallet.player == 0 then
            r.field.kind, r.field.item, r.field.amount = "resource", 2, 2
        end
        return
    end
    if e.stage ~= "final" then return end
    if e.memory[0] == 0 and e.wallet.resources[6] == 0 and e.troops[0].count == 3 then
        r.payment.change[6] = 2 * e.machines[0].cost
        r.troops[0].count = 2
        r.memory[0].write, r.memory[0].value = true, 3
    elseif e.memory[0] == 3 and e.wallet.resources[6] == 18 then
        r.payment.change[6] = 13
    end
end

local function place(e: api.BattleDeploy, r: api.BattleDeployResult)
    if e.stage == "reinforce" then
        if e.encounter.seed == 13 and not e.blocked[92] then
            local stack = r.arrivals.stacks[0]
            stack.unit, stack.count, stack.hex = 0, e.encounter.counter, 92
            r.left[29].write, r.left[29].value = true, 12
        end
        return
    end
    if e.stage == "field" and e.stacks[0].attack == 6 and not e.blocked[18]
        and e.vacant[1] and e.vacant[2] then
        r.stacks[0].attack = 2
        r.left[31].write, r.left[31].value = true, -7
        r.right[31].write, r.right[31].value = true, 11
    end
    if e.stage == "opening" and e.leaders[0].skills[20] == 1 then
        r.skillChanges[20] = 1
    end
    if e.stage == "formation" and e.slots[2].hex == 35 and e.slots[4].hex == 137 then
        r.positions[2], r.positions[4] = 137, 35
    end
end

local function result(e: api.BattleResult, r: api.BattleResultResult)
    if e.stage == "experience" then
        r.setExperience = true
        r.experience = (if e.simulated then e.experience + 3 else e.experience * 2) + e.left[0]
    end
end

local function action(e: api.BattleAction, r: api.BattleActionResult)
    if e.stage == "environment" and e.scene.members[0].hex == 87 then
        local add = r.scene.stacks[0]
        add.unit, add.count, add.hex = 0, 3, 19
    end
    if e.stage == "before" and e.actor.attack == 10 and e.target.count == 15 then
        r.attack = e.left[31] + e.right[31]
        r.memory[1].write, r.memory[1].value = true, 3
        r.left[0].write, r.left[0].value = true, 7
    elseif e.stage == "concluding" and e.order == "defend" and e.requested == "melee" then
        r.attack = e.memory[1]
    elseif e.stage == "after" and e.actor.life == "alive" then
        r.attack = 100
    end
end

return { onBattlePrepare = api.at(432, prepare), onBattleReward = api.at(385, apply), onBattleDeploy = api.at(305, place),
    onBattleResult = api.at(498, result), onBattleAction = api.at(759, action) }
