--!strict
local api = require("./api")
local units = require("./ids").creature

local function follow(e: api.BattleStrike, r: api.BattleStrikeResult, setting: number)
    if e.stage ~= "response" and e.stage ~= "after" then return end
    local hit = e.impact
    assert(e.left[0] == 0 and e.right[0] == 0)
    if hit.source.stack.unit == units.boar then
        if setting > 0 and e.stage == "after" then
            -- Priority 395 lies between Boar stun and Dwarf reinforcement.
            assert(hit.target.acted and hit.target.retaliations == 0)
            r.source.defense = hit.target.stack.defense
        end
        return
    end
    if e.stage == "response" then
        assert(e.respond)
        if hit.target.stack.count == 2 then r.response = "deny" end
    elseif hit.role == "ordinary" and not e.targetMarked then
        assert(hit.target.retaliations == 0 and not hit.source.acted)
        r.target.endTurn, r.target.defense, r.target.mark = true, 3, true
    end
end

local function adjust(e: api.BattleDamage | api.BattleEstimate, r: {damage: number})
    if e.hit.step == "adjust" and e.hit.impact.ranged then
        assert(e.hit.base == 20 and (r.damage == 25 or r.damage == 35))
        assert(e.left[21] == 0 and e.right[21] == 0)
        r.damage *= 2
    end
end

local function live(e: api.BattleDamage, r: api.BattleDamageResult)
    adjust(e, r)
    if e.hit.physical.source.turns[43] == 3 and e.hit.impact.ranged then
        if e.hit.step == "contact" then
            assert(e.hit.physical.target.rank[31] == 2)
            r.damage, r.physical.defense, r.stop = 21, 2, true
        elseif e.hit.step == "reaction" then
            assert(e.hit.stopped and e.hit.base == 21)
            r.damage, r.physical.blind = r.damage + 1, true
        elseif e.hit.step == "secondary" then
            r.physical.defense, r.physical.casts[0].turns = 5, 1
        end
    end
    if e.hit.step ~= "impact" or not e.hit.impact.ranged then return end
    if r.damage == 11 then r.damage = 0 end
    if r.damage == 12 then r.stop = true end
end

return { onBattleStrike = api.at(395, follow), onBattleDamage = api.at(395, live),
    onBattleEstimate = api.at(395, adjust) }
