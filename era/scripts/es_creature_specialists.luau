--!strict
--@option 740
-- ERA Scripts 740. The script rounds attack up and defense down.
-- Its loop ends with hero 143, so the campaign heroes keep their texts, and those with fixed
-- bonuses (Kilgor, Lord Haart, Xeron) keep these too.
local api = require("./api")
local m = require("./ids").creature
local say = require("./text_es740").say

local last = 143

local function champion(e: api.Champion, r: api.ChampionResult)
    local kind = if r.kind < 0 then e.ability else r.kind
    if kind == 4 and e.hero <= last then
        -- Install the text at the same time as the new specialty. On a
        -- fresh map the fixed bonus lasts until first-day movement is set.
        r.afterMap = true
        r.kind, r.target = 1, if r.kind < 0 then e.subject else r.target
        if r.target ~= m.ballista then r.detail = say("es.740.spec") end
    end
end

local function specialty(e: api.CreatureSpecialty, r: api.CreatureSpecialtyResult)
    r.replace = true
    -- A Ballista specialist gets the skills too, only the speed is kept back.
    r.speed = if e.machine then 0 else 1
    r.attack = math.max(0, (e.level + 1) // 2)
    r.defense = math.max(0, e.level // 2)
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "specialty" and e.id <= last and e.ability == 1 and e.subject ~= m.ballista then
        r.text = say("es.740.spec")
    end
end

return { onChampion = champion, onCreatureSpecialty = specialty, onDescription = describe }
