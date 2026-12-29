--!strict
--@option 744
-- ERA Scripts 744
local api = require("./api")
local ids = require("./ids")
local say = require("./text_es744").say
local skill = ids.skill
local machines: {[number]: number} = {
    [skill.ballistics] = ids.creature.ammoCart,
    [skill.artillery] = ids.creature.ballista,
    [skill.firstAid] = ids.creature.firstAidTent,
}
local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "skill" and e.rank > 0 and machines[e.id] then
        r.text ..= say("es.744.desc", {mon=api.name("unit", machines[e.id])})
    end
end
-- One proposal per slot. The next one sees the current balance, including
-- the cost of any earlier repairs that the player accepted.
local order = {3, 0, 1, 2}
local function repair(e: api.BattleReward, r: api.BattleRewardResult)
    if e.stage ~= "final" then return end
    if e.winner < 0 then return end
    local points = e.siege + e.artillery + e.aid
    if (e.ability == 0 and machines[e.subject]) or
        ((e.ability == 1 or e.ability == 4) and e.subject >= ids.creature.catapult
            and e.subject <= ids.creature.ammoCart) then points += 1 end
    if points == 0 then return end
    local slot = order[e.step + 1]
    local machine = e.machines[slot]
    r.more = e.step < 3
    if not machine.lost then return end
    local rate = 220 - 20 * math.min(points, 10)
    local fee = machine.cost * rate // 100
    if fee < 0 or fee > e.wallet.resources[6] then return end
    r.equip, r.slot, r.time, r.payment.change[6] = true, slot, 2 * rate, -fee
    if e.interactive then
        r.offer = "question"
        r.prompt = say("es.744.dlg", {hero=e.hero})
    end
end
return { onBattleReward = api.at(380, repair), onDescription = describe }
