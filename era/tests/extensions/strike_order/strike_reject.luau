--!strict
local api = require("./api")
local pikeman = require("./ids").creature.pikeman

local function reject(e: api.BattleStrike, r: api.BattleStrikeResult)
    local hit = e.impact
    if hit.source.stack.unit ~= pikeman then return end
    assert(e.left[0] == 0 and e.right[0] == 0)
    if e.stage ~= "after" or hit.ranged or hit.role ~= "ordinary" then return end
    r.left[0].write, r.left[0].value = true, 99
    assert(not e.targetMarked and hit.target.retaliations == 0)
    r.source.endTurn, r.source.defense = true, 17
    -- No room to restore the full initial health in addition to the survivors.
    r.target.restore = hit.target.maximum
end

local function damage(e: api.BattleDamage, r: api.BattleDamageResult)
    if e.hit.step == "adjust" and e.hit.impact.ranged then
        r.damage = 0
        r.cue.sound = "../bad.wav"
        r.left[21].write, r.left[21].value = true, 1
    end
end

local function estimate(e: api.BattleEstimate, r: api.BattleEstimateResult)
    if e.hit.step == "adjust" and e.hit.impact.ranged then
        r.damage += e.left[21]
    end
end

return { onBattleStrike = api.at(700, reject), onBattleDamage = api.at(700, damage),
    onBattleEstimate = api.at(700, estimate) }
