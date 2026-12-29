--!strict
--@option 995
-- ERA Scripts 995
local api = require("./api")
local es = require("./es")
local ids = require("./ids")
local c = ids.creature
local say = require("./text_es995").say
local intensity = {36, 22, 11, 8, 6, 4, 2}

-- Escape switches in the turn of any creature, not only of a Mighty Gorgon.
local function mode(_e: api.BattleMode, r: api.BattleModeResult)
    r.toggle = true
end

local function aim(e: api.StackAction, r: api.StackActionResult)
    if e.creature ~= c.mightyGorgon or not e.alternate or e.computer or not e.enemy
        or not e.living or e.machine or e.tier < 0 or e.tier > 6 or e.targetHp <= 0
        or e.distance > e.speed + 1 or not es.normalCreature(e.target)
        or (e.tier == 6 and e.bloodDragon > 0 and e.fight >= e.bloodDragon) then return end
    local hit = math.min(2147483647, e.targetHp * intensity[e.tier+1] * e.count // 10)
    local kills = e.number - math.ceil(math.max(0, e.remaining - hit) / e.targetHp)
    r.action, r.damage = "stare", hit
    r.cursor = ids.artifact.spiritOfOppression
    r.hover = say("es.995.hint", {dmg=hit, kill=kills})
    r.log = say("es.995.battleLog", {dmg=hit, kill=kills})
end
return { onBattleMode = mode, onStackAction = aim }
