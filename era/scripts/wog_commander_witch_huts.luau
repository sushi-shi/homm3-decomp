--!strict
-- WoG 66. Witch Huts offer commanders a stat or one of the paired abilities.
local api = require("./api")
local c = require("./commander")
local code = {100,16,8192,105,103,101,512,104,102,256,
              100,103,4096,105,128,16384,105,1024,104,64,8,101,4,32,102,2,1,2048}

local function name(key: number, enhanced: boolean): string
    if key >= 100 and key <= 105 then return c.skills[key-99] end
    return c.ability(bit32.countrz(key),enhanced)
end

local function hint(e: api.CommanderHint,r: api.CommanderHintResult)
    r.text = "Commander lesson: " .. name(code[e.skill+1],false)
end

local function visit(e: api.CommanderVisit,r: api.CommanderVisitResult)
    if e.kind ~= "hut" or e.npc.status ~= "alive" or e.skill < 0 then return end
    local id = code[e.skill+1]
    if id >= 100 and id <= 105 then
        local stat = id-100
        if e.npc.skills[stat]>=5 or c.has(e.npc.lessons,e.skill) then return end
        if e.npc.skills[stat]==0 and c.count(e.npc,1)>=e.limit then return end
        r.npc.skills[stat] += 1
        r.npc.lessons = bit32.bor(e.npc.lessons,bit32.lshift(1,e.skill))
    else
        if bit32.btest(id,e.npc.abilities) then return end
        r.npc.abilities = bit32.bor(id,e.npc.abilities)
    end
    r.action = if e.human then "pay" else "accept"
    r.prompt = "Should your Commander learn " .. name(id,e.enhanced) .. "?"
end
return {onCommanderHint=hint,onCommanderVisit=visit}
