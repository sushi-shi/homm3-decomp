--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local A = require("./career_basics")

-- Slayer with Fire mastery can weaken a seventh-tier target after a strike.
local function crush(e: E.BattleStrike, r: E.BattleStrikeResult)
    local side = e.impact.source.stack.side
    if not e.slayer or side < 0 then return end
    local h = e.teams[side]
    local target = e.impact.target
    local rank = h.career.skills[C.skill.fireMagic]
    if rank < 4 or target.tier < 6 or target.stack.count <= 0 then return end
    if not A.chance(h.power // 2 + (if rank == 5 then 30 else 20)) then return end
    local kind = G.roll(0, 6)
    local out = r.target
    if A.oneOf(kind, {0, 3, 4, 6}) then out.attack = -math.clamp(target.stack.attack - 1, 0, 5) end
    if A.oneOf(kind, {1, 3, 5, 6}) then out.defense = -math.clamp(target.stack.defense - 1, 0, 5) end
    if kind == 2 or kind >= 4 then out.speed = -math.clamp(target.stack.speed - 1, 0, 3) end
    if out.attack == 0 and out.defense == 0 and out.speed == 0 then return end
    out.cue.message = T.advanced_classes.battle.crushingBlow({target = target.name})
    out.cue.sound = "DWRFDFND.wav"
    out.cue.effect = C.effect.disruptiveRayBurst
    out.cue.delay = 100
end

return table.freeze({crush = crush})
