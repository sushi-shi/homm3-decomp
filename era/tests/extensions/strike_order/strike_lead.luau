--!strict
local api = require("./api")
local pikeman = require("./ids").creature.pikeman

local function lead(e: api.BattleStrike, r: api.BattleStrikeResult)
    if e.stage ~= "response" and e.stage ~= "after" then return end
    local hit = e.impact
    if hit.source.stack.unit ~= pikeman then return end
    assert(hit.source.stack.generation > 0 and hit.target.stack.generation > 0)
    if e.stage == "response" then
        assert(hit.ordinal == 0 and not e.respond)
        r.left[0].write, r.left[0].value = true, 7
        r.right[0].write, r.right[0].value = true, 11
        r.response = "grant"
    elseif hit.role == "preemptive" then
        assert(e.left[0] == 7 and e.right[0] == 11)
        assert(hit.source.stack.side == 1 and hit.target.stack.side == 0)
        assert(hit.ordinal == 1 and hit.hex == 87 and hit.direct and not hit.ranged)
        r.source.defense = 1
    elseif hit.role == "ordinary" and not e.targetMarked then
        assert(hit.source.stack.side == 0 and hit.target.stack.side == 1)
        assert(hit.direct and hit.ordinal == 1)
        if hit.target.stack.unit == pikeman then assert(hit.hex == 88) end
        r.target.defense, r.target.clearAnswers, r.target.mark = 2, true, true
    end
end

local function adjust(e: api.BattleDamage | api.BattleEstimate, r: {damage: number})
    if e.hit.step == "adjust" and e.hit.impact.ranged then
        r.damage += e.hit.base // 4 + e.left[21] + e.right[21]
    end
end

local function live(e: api.BattleDamage, r: api.BattleDamageResult)
    adjust(e, r)
    if e.hit.step == "adjust" and e.hit.impact.ranged then
        r.left[21].write, r.left[21].value = true, 3
        r.right[21].write, r.right[21].value = true, 7
    end
end

return { onBattleStrike = api.at(800, lead), onBattleDamage = api.at(800, live),
    onBattleEstimate = api.at(800, adjust) }
