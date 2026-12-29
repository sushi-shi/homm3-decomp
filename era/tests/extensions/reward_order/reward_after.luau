--!strict
local api = require("./api")

local function prepare(e: api.BattlePrepare, r: api.BattlePrepareResult)
    if e.stage == "encounter" then
        if e.encounter.counter == 9 and e.encounter.roll == 3 then
            r.setEncounter, r.counter = true, 9
            r.roll, r.seed = 3, e.encounter.seed + 1
        end
    end
end

local function apply(e: api.BattleReward, r: api.BattleRewardResult)
    if e.stage == "adventure" then
        if e.left[29] == 4 and e.encounter.counter == 9 then
            r.field.kind, r.field.item, r.field.amount = "resource", 6, e.left[29]
        end
        return
    end
    if e.stage == "supplies" then
        if e.step == 0 then
            r.next = "defender"
        elseif e.recipient.id == 0 and e.wallet.resources[2] == 2 and e.left[30] == 0 then
            r.field.kind, r.field.item, r.field.amount = "resource", 2, 3
        end
        return
    end
    if e.stage ~= "final" then return end
    if e.wallet.resources[6] == 0 and not e.machines[0].lost and e.troops[0].count == 5
        and e.memory[0] == 0 then
        r.payment.change[6] = 7
    end
end

local function place(e: api.BattleDeploy, r: api.BattleDeployResult)
    if e.stage == "reinforce" then
        if e.blocked[92] and e.left[29] == 0 then
            r.left[29].write, r.left[29].value = true, 4
        end
        return
    end
    if e.stage == "field" and e.stacks[0].generation > 0 and e.stacks[0].attack == 8 then
        r.stacks[0].attack = 2
    end
    if e.stage == "opening" and e.leaders[0].skills[20] == 2 then
        r.skillChanges[0] = 1
    end
    if e.stage == "formation" and e.slots[2].hex == 137 and e.slots[4].hex == 35 then
        r.positions[12] = 117
    end
end

local function result(e: api.BattleResult, r: api.BattleResultResult)
    if e.stage == "experience" then
        r.setExperience = true
        r.experience = e.experience + 1
    elseif e.stage == "screen" and e.offered and e.attempt > 1 then
        r.replay = "hide"
    end
end

local function action(e: api.BattleAction, r: api.BattleActionResult)
    if e.stage == "environment" and e.scene.members[22].generation > 0 and e.scene.members[22].hex == 19 then
        local add = r.scene.stacks[0]
        add.unit, add.count, add.hex, add.ally = 0, 6, 20, true
    end
    if e.stage == "before" and e.actor.attack == 14 then
        r.defense = 1
    elseif e.stage == "order" and e.actor.defense == 21 then
        r.command = "defend"
    end
end

return { onBattlePrepare = api.at(431, prepare), onBattleReward = api.at(375, apply), onBattleDeploy = api.at(304, place),
    onBattleResult = api.at(497, result), onBattleAction = api.at(758, action) }
