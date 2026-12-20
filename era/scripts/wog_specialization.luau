--!strict
-- WoG 39. Additional effects coexist with the hero's native specialty.
local api = require("./api")
local ids = require("./ids")
local c, k, s = ids.creature, ids.skill, ids.spell
local opening = {[k.archery]=s.precision,[k.firstAid]=s.stoneSkin,
    [k.sorcery]=s.misfortune,[k.fireMagic]=s.curse}
local commander = {[k.navigation]=14,[k.intelligence]=12}

local function setup(_: api.FactionSetup, r: api.FactionSetupResult)
    r.options.specialty = true
end

local function specialize(e: api.Specialist, r: api.SpecialistResult)
    local sub = e.subject
    local level = math.max(1,e.level)
    if e.ability == 0 then
        if commander[sub] then r.commander = bit32.lshift(1,commander[sub])
        elseif sub == k.mysticism then r.mana = level*3+9
        elseif sub == k.resistance then r.drain = level*3+9
        elseif sub == k.eagleEye then r.flight = true
        elseif opening[sub] then
            r.opening = opening[sub]
            r.hostile = sub == k.sorcery or sub == k.fireMagic
        end
    elseif e.ability == 1 or e.ability == 4 then
        if sub == c.ballista then r.commander = 16
        elseif sub ~= c.skeleton and sub ~= c.vampire and e.tier >= 0 then
            r.damage = if e.tier == 6 then 10 else e.tier+1
            r.hp = math.clamp(e.hp*(12+level*3)//100,0,1000000)
        end
    elseif e.ability == 3 and sub >= s.quicksand then
        if sub == s.fireWall then r.spell = s.shield
        elseif sub == s.fireball or sub == s.inferno then r.spell = s.fireShield
        elseif sub == s.precision then r.spell = s.airShield
        elseif sub == s.resurrection or sub == s.animateDead or
            (e.anyHex and e.spellLevel>2 and not e.damage) then r.spell = s.slow
        elseif sub == s.deathRipple or (e.spellLevel>2 and e.damage) then r.spell = s.magicArrow
        else r.spell = sub end
    end
end

local function frequency(e: api.AutomaticSpell, r: api.AutomaticSpellResult)
    local n = 5*e.level
    if e.damage then n += 3 elseif e.level>1 then n -= e.level end
    if e.spell == s.magicArrow then n = if e.original==e.spell then 9 else 14 end
    r.interval = 2*math.clamp(n,7,25)
end

local notes = {
    [k.navigation]="The Commander can fly.", [k.intelligence]="The Commander gains Death Stare.",
    [k.mysticism]="Gain 9 + 3 mana per level for the battle.",
    [k.resistance]="Temporarily remove 9 + 3 mana per level from the enemy hero.",
    [k.eagleEye]="Level 1 and 2 creatures can fly.",
    [k.archery]="Cast Precision on allies for five rounds.",
    [k.firstAid]="Cast Stone Skin on allies for five rounds.",
    [k.sorcery]="Cast Misfortune on opponents for five rounds.",
    [k.fireMagic]="Cast Curse on opponents for five rounds.",
}
local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind ~= "specialty" then return end
    local text: string? = nil
    if e.ability == 0 then text = notes[e.subject]
    elseif e.ability == 3 and e.subject >= s.quicksand then text = "Occasionally cast a free spell when a stack takes its turn."
    elseif e.ability == 1 or e.ability == 4 then
        if e.subject == c.ballista then text = "The Commander can shoot."
        elseif e.subject ~= c.skeleton and e.subject ~= c.vampire then
            text = "Health increases by 12% + 3% per hero level. Damage increases by creature level, or by 10 at level 7."
        end
    end
    if text then r.text = string.sub(r.text,1,550).."\n\n"..text end
end

return {onFactionSetup=setup, onSpecialist=specialize, onAutomaticSpell=frequency, onDescription=describe}
