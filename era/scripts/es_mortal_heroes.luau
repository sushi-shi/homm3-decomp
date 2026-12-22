--!strict
-- ERA Scripts 788. A defeat rerolls a hero. Retreat and surrender keep the hero.
local api = require("./api")
local upgrades: {[number]: number} = {
    [8]=169, [28]=173, [32]=116, [58]=141, [10]=67, [24]=172, [26]=151, [82]=154,
}
local abilities = {{1,22,23,27}, {2,5,11,13}, {8,24,25,26}}
local extras = {{6,9,10,20,23,27}, {0,2,3,4,11,18,21}, {7,8,24,25,26}}
local spells = {15,16,17,20,21,23,22,18,19,26,25}

local function rebirth(e: api.Rebirth, r: api.RebirthResult)
    local undead = e.profession // 2 == 4
    local path = if e.wanderer then 2 else 1 + e.profession % 2 * 2
    local bias = path - 2
    for i = 0, 3 do
        r.primary[i] = e.primary[i] + (if i < 2 then 1 - bias else 2 + bias)
    end
    r.book = path == 3
    r.spell, r.second, r.upgrade = -1, -1, -1
    if not e.alternate then
        local skill = abilities[path][1 + e.draw % 4]
        if skill == 27 and undead then skill = 12 end
        if skill == 5 and e.land then skill = 2 end
        if e.banned[skill] then r.retry = true; return end
        r.ability, r.subject = 0, skill
        r.mastery[skill] = 2
        return
    elseif path == 1 then
        local slot = e.draw % 8
        local id = if slot == 7 then 146 else e.units[slot]
        if id < 0 then r.retry = true; return end
        r.ability, r.subject = 1, id
        local target = upgrades[id]
        if e.special and target and (target < 145 or e.expanded) then
            r.ability, r.second, r.upgrade = 6, id + 1, target
        end
        local flags = if slot == 7 then 4 else e.flags[slot]
        local skill = if flags >= 4 then 1 elseif bit32.band(flags, 2) ~= 0 then 19 else 22
        r.mastery[skill] = 1
    elseif path == 2 then
        r.ability, r.subject = 2, e.draw % 7
        r.mastery[13] = 1
    else
        local pick = e.draw % 11
        r.ability = 3
        if e.special and pick >= 7 then
            r.subject = pick - 7
        else
            local spell = if pick == 10 and undead then 24 else spells[pick+1]
            if e.unavailable[spell] then r.retry = true; return end
            r.subject, r.spell = spell, spell
        end
        -- The last matching school in the source wins for a multi-school spell.
        local mask = e.schools[r.subject]
        local skill = 4
        if bit32.band(mask,1) ~= 0 then skill = 15 end
        if bit32.band(mask,2) ~= 0 then skill = 14 end
        if bit32.band(mask,8) ~= 0 then skill = 17 end
        if bit32.band(mask,4) ~= 0 then skill = 16 end
        r.mastery[skill] = 1
    end
    local choices = extras[path]
    local extra = choices[e.extra % #choices + 1]
    if undead and (extra == 6 or extra == 7) then extra = 12 end
    r.mastery[extra] = 1
end

local function aura(e: api.BattleTraits, r: api.BattleTraitsResult)
    if e.unit == 149 then return end
    if e.aura == 0 and r.attack >= 1 then r.attack //= 2 end
    if e.aura == 1 and r.defense >= 1 then r.defense //= 2 end
    if e.aura == 2 and r.low < r.high then r.high = r.low end
    if e.aura == 3 and r.speed >= 2 then r.speed //= 2 end
end

local function damage(e: api.MagicDamage, r: api.MagicDamageResult)
    if e.rebornLevel > 0 then
        r.damage = math.min(2147483647, r.damage + r.damage * e.rebornLevel * 5 // 100)
    end
end
return { onRebirth = rebirth, onBattleTraits = aura, onMagicDamage = damage }
