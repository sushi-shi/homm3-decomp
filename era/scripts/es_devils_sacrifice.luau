--!strict
-- ERA Scripts 759
local api = require("./api")
local c = require("./ids").creature
local text = require("./english").es759
local format = require("./messages").format

local function charges(id: number): number
    return if id == c.archDevil then 1 elseif id == c.hellBaron then 2 else 0
end
local function modify(e: api.Creature, r: api.CreatureResult)
    r.casts += charges(e.id)
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "creature" and charges(e.id) > 0 then r.text ..= text.desc end
end

local function sacrifice(e: api.StackAction, r: api.StackActionResult)
    if charges(e.creature) == 0 or e.casts <= 0 or e.count >= e.initial or e.impaired or
        e.enemy or not e.living or e.summoned or e.remaining == 0 or e.targetHp <= 0 then return end
    local missing = e.initial * e.hp - e.health
    if missing <= 0 then return end
    if e.computer then
        if e.count * 100 // e.initial > 70 or e.remaining < e.hp or e.remaining >= missing * 11 // 10
            or e.tier >= 6 then return end
        r.rank = e.fight // e.targetHp
    end
    r.action, r.heal = "sacrifice", math.min(missing, e.remaining)
    r.hover = format(text.hint, {victim=e.targetName})
    r.log = format(text.battleLog, {victim=e.targetName, devil=e.name})
end
return { onCreature = modify, onDescription = describe, onStackAction = sacrifice }
