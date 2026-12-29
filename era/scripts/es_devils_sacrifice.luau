--!strict
--@option 759
-- ERA Scripts 759
local api = require("./api")
local c = require("./ids").creature
local say = require("./text_es759").say

local function charges(id: number): number
    return if id == c.archDevil then 1 elseif id == c.hellBaron then 2 else 0
end
local function modify(e: api.Creature, r: api.CreatureResult)
    r.casts += charges(e.id)
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "creature" and charges(e.id) > 0 then r.text ..= say("es.759.desc") end
end

local function sacrifice(e: api.StackAction, r: api.StackActionResult)
    if charges(e.creature) == 0 or e.casts <= 0 or e.count >= e.initial or e.impaired or
        e.enemy or not e.living or e.summoned or e.hp <= 0 or e.remaining <= 0 or e.targetHp <= 0 then return end
    local missing = e.initial * e.hp - e.health
    if missing <= 0 then return end
    if e.computer then
        if e.count * 100 // e.initial > 70 or e.remaining < e.hp or e.remaining >= missing * 11 // 10
            or e.tier >= 6 then return end
        r.rank = e.fight // e.targetHp
    end
    local total = math.min(e.initial * e.hp, e.health + e.remaining)
    local count = (total + e.hp - 1) // e.hp
    r.action, r.count, r.lost = "sacrifice", count, count * e.hp - total
    r.hover = say("es.759.hint", {victim=e.targetName})
    -- The log requests both plural names even for a single creature (134-135).
    local victim = if e.number == 1 then api.name("units", e.target) else e.targetName
    local devil = if e.count == 1 then api.name("units", e.creature) else e.name
    r.log = say("es.759.battleLog", {victim=victim, devil=devil})
end
return { onCreature = modify, onDescription = describe, onStackAction = sacrifice }
