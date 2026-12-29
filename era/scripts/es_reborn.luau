--!strict
--@library
-- ERA Scripts 788, the new hero. Bandit leaders of ERA Scripts 725 use it as well.
local api = require("./api")
local say = require("./text_es788").say
local upgrades: {[number]: number} = {
    [8]=169, [28]=173, [32]=116, [58]=141, [10]=67, [24]=172, [26]=151, [82]=154,
}
-- One list for warriors, wanderers and mages (paths -1, 0 and 1).
local abilities = {[-1]={1,22,23,27}, [0]={2,5,11,13}, [1]={8,24,25,26}}
local extras = {[-1]={6,9,10,20,23,27}, [0]={0,2,3,4,11,18,21}, [1]={7,8,24,25,26}}
local spells = {15,16,17,20,21,23,22,18,19,26,25}

-- The draws of ES_788_Rebirth (lines 58 to 104) in their order. In the next map
-- of a campaign lines 565 to 568 use the same draws again.
local function rebirth(e: api.Rebirth, r: api.RebirthResult)
    -- If repeated rolls find no allowed specialty, a wandering gold
    -- supplier is always legal, even on a map banning every skill and spell.
    r.spell, r.second, r.upgrade = -1, -1, -1
    if e.fallback then
        r.path, r.ability, r.subject = 0, 2, 6
        r.draws[0], r.draws[1], r.draws[2], r.draws[3] = 2, 1, 0, 6
        r.primary[0], r.primary[1], r.primary[2], r.primary[3] = 1, 1, 2, 2
        return
    end
    local undead = e.profession // 2 == 4
    local function roll(index: number, high: number): number
        local value = if e.again then e.draws[index] else api.draw(0, high)
        if value > high then
            r.retry = true
            return 0
        end
        r.draws[index] = value
        return value
    end
    local path = if roll(0, 2) == 2 then 0 else e.profession % 2 * 2 - 1
    r.path = path
    if not e.again then
        for i = 0, 1 do r.primary[i] = api.draw(1, 2) - path end
        for i = 2, 3 do r.primary[i] = api.draw(2, 3) + path end
    end
    local alternate, special = roll(1, 1) == 1, roll(2, 1) == 1
    if not alternate then
        local skill = abilities[path][1 + roll(3, 3)]
        if skill == 27 and undead then skill = 12 end
        if skill == 5 and e.land then skill = 2 end
        if e.banned[skill] then r.retry = true; return end
        r.ability, r.subject = 0, skill
    elseif path == -1 then
        local slot = roll(3, 7)
        local id = if slot == 7 then 146 else e.units[slot]
        if id < 0 then r.retry = true; return end
        r.ability, r.subject = 1, id
        local target = upgrades[id]
        if special and target and (target < 145 or e.expanded) then
            r.ability, r.second, r.upgrade = 6, id + 1, target
        end
    elseif path == 0 then
        r.ability, r.subject = 2, roll(3, 6)
    else
        local pick = roll(3, 10)
        r.ability = 3
        if special and pick >= 7 then
            r.subject = pick - 7
        else
            local spell = if pick == 10 and undead then 24 else spells[pick+1]
            if e.unavailable[spell] then r.retry = true; return end
            r.subject, r.spell = spell, spell
        end
    end
end

-- Lines 119 to 182. Both lessons follow the accepted specialty and path.
local function skills(e: api.RebornSkills, r: api.RebornSkillsResult)
    local undead = e.profession // 2 == 4
    if e.ability == 0 then
        r.skill[0], r.mastery = e.subject, 2
        return
    end
    r.mastery = 1
    if e.ability == 2 then
        r.skill[0] = 13
    elseif e.ability == 3 then
        -- The last matching school in the source wins for a multi-school spell.
        local skill = 4
        if bit32.band(e.school,1) ~= 0 then skill = 15 end
        if bit32.band(e.school,2) ~= 0 then skill = 14 end
        if bit32.band(e.school,8) ~= 0 then skill = 17 end
        if bit32.band(e.school,4) ~= 0 then skill = 16 end
        r.skill[0] = skill
    else
        r.skill[0] = if e.flags >= 4 then 1 elseif bit32.band(e.flags, 2) ~= 0 then 19 else 22
    end
    if e.banned[r.skill[0]] then r.skill[0] = -1 end
    local choices = extras[e.path]
    local start = api.draw(0, #choices - 1)
    for offset = 0, #choices - 1 do
        local extra = choices[1 + (start + offset) % #choices]
        if undead and (extra == 6 or extra == 7) then extra = 12 end
        if not e.banned[extra] and extra ~= r.skill[0] then
            r.skill[if r.skill[0] < 0 then 0 else 1] = extra
            break
        end
    end
end

local function describe(e: api.RebornText, r: api.RebornTextResult)
    local names = {mon1=e.names[0], mon2=e.names[1], upg=e.names[2]}
    local text
    if e.ability == 0 then
        text = say("es.788.skillMaster")
    elseif e.ability == 1 then
        text = say(if api.profile.es_creature_specialists ~= nil then "es.740.spec" else "es.788.creaSpec")
    elseif e.ability == 6 then
        local trainer = e.subject == 8 or e.subject == 28 or e.subject == 32 or e.subject == 58
        text = say(if trainer then "es.788.creaTrainer" else "es.788.scholarOfDeath", names)
    elseif e.ability == 2 then
        text = say(if e.subject == 6 then "es.788.supplier1" else "es.788.supplier0")
    elseif e.subject < 4 then
        text = say("es.788.auraOfCurse" .. e.subject)
    else
        text = say("es.788.battlemage")
    end
    -- An aura shares a spell number but has its own localized heading.
    local title = if e.ability == 6 then e.names[2] else e.names[0]
    if title == "" or (e.ability == 3 and e.subject < 4) then
        local heading = string.match(text, "^{([^}]+)}") or string.match(text, "^[^\n]+") or ""
        title = string.sub(heading, 1, 79)
    end
    r.title = title
    r.text = text .. say("es.788.reborn")
end

return { rebirth = rebirth, skills = skills, describe = describe }
