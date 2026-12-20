--!strict
-- ERA Scripts 995
local api = require("./api")
local c = require("./ids").creature
local format = require("./messages").format
local text = require("./english").es995
local intensity = {36, 22, 11, 8, 6, 4, 2}

local function mode(e: api.BattleMode, r: api.BattleModeResult)
    if e.creature == c.mightyGorgon then r.toggle = true end
end

local function aim(e: api.StackAction, r: api.StackActionResult)
    if e.creature ~= c.mightyGorgon or not e.alternate or e.computer or not e.enemy
        or not e.living or e.machine or e.tier < 0 or e.tier > 6 or e.targetHp <= 0
        or e.distance > e.speed + 1 or (e.target >= c.commanderFirstA and e.target <= c.commanderLastD)
        or (e.tier == 6 and e.bloodDragon > 0 and e.fight >= e.bloodDragon) then return end
    local hit = math.min(2147483647, e.targetHp * intensity[e.tier+1] * e.count // 10)
    local kills = e.number - math.ceil(math.max(0, e.remaining - hit) / e.targetHp)
    r.action, r.damage = "stare", hit
    r.hover = format(text.hint, {dmg=hit, kill=kills})
    r.log = format(text.battleLog, {dmg=hit, kill=kills})
end
return { onBattleMode = mode, onStackAction = aim }
