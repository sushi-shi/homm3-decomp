--!strict
--@script 39
--@option 39
-- 39 wog - hero specialization boost.
local api = require("./api")
local ids = require("./ids")
local say = require("./text_wog_39").say
local c, k, s = ids.creature, ids.skill, ids.spell
-- What a hero casts on a whole side before the battle.
local buffs: {[number]: number} = {[k.archery]=s.precision,[k.firstAid]=s.stoneSkin}
local curses: {[number]: number} = {[k.sorcery]=s.misfortune,[k.fireMagic]=s.curse}
local commander: {[number]: number} = {[k.navigation]=14,[k.intelligence]=12}
-- ERA Scripts 740 has its own rules for creature specialists and switches these off.
local creatures = api.profile.es_creature_specialists == nil

local function single(n: number): number
    local value = string.unpack("<f",string.pack("<f",n))
    return value :: number
end

local function setup(_: api.FactionSetup, r: api.FactionSetupResult)
    r.options.specialty = true
end

-- Heroes with fixed bonuses for a strong creature, such as Xeron, get those that grow with the level.
local function champion(e: api.Champion, r: api.ChampionResult)
    if not creatures or (if r.kind<0 then e.ability else r.kind) ~= 4 then return end
    local target = if r.kind<0 then e.subject else r.target
    if target == c.ballista then return end
    r.kind, r.target, r.afterMap = 1, target, true
end

local function creatureDamage(tier: number): number
    return if tier == 6 then 10 else tier+1
end

local function specialize(e: api.Specialist, r: api.SpecialistResult)
    local sub = e.subject
    local level = math.max(1,e.level)
    if e.ability == 0 then
        if commander[sub] then r.commander = bit32.lshift(1,commander[sub])
        elseif sub == k.mysticism then r.mana = level*3+9
        elseif sub == k.resistance then r.drain = level*3+9
        elseif sub == k.eagleEye then r.flight = true
        elseif buffs[sub] then r.opening = buffs[sub]
        elseif curses[sub] then r.opening,r.hostile = curses[sub],true end
    elseif e.ability == 1 and sub == c.ballista then r.commander = 16
    elseif e.ability == 1 then
        if creatures and sub ~= c.skeleton and sub ~= c.vampire and e.tier >= 0 then
            r.damage = creatureDamage(e.tier)
            r.hp = math.clamp((single(single(e.hp/100)*(12+level*3)))//1,0,1000000)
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

-- One chance in "interval" when a stack gets its turn. The number falls by one until the spell is cast.
local function frequency(e: api.AutomaticSpell, r: api.AutomaticSpellResult)
    local n = 5*e.level
    if e.damage then n += 3 elseif e.level>1 then n -= e.level end
    if e.spell == s.magicArrow then n = if e.original==e.spell then 9 else 14 end
    r.interval = 2*math.clamp(n,7,25)
    if e.damage or e.hostile then r.side = "enemy"
    elseif e.casterSpell or e.atOnce then r.side = "own" end
end

local function describe(sheet: api.HeroSheet, result: api.HeroSheetResult)
    if sheet.view ~= "details" or sheet.detail.topic ~= "specialty" then return end
    local e, r = sheet.detail, result.detail
    local sub, level = e.subject, math.max(1,sheet.level)
    local text = ""
    if e.ability == 1 or (e.ability == 4 and sub ~= c.ballista) then
        if sub ~= c.ballista then
            if not creatures then return end
            local bonus = level//(e.tier+1)*5
            local one = api.name("units",sub)
            text = say("wog.39.monster.table1",{heroName=e.name,attack=bonus,defense=bonus,
                whose=say(if e.female then "wog.whose1" else "wog.whose0"),
                monNames=if e.upgrade<0 then say("wog.39.monster.creature",{monName=one})
                    else say("wog.39.monster.creatures",{monName=one,upgMonName=api.name("units",e.upgrade)})})
            if sub ~= c.skeleton and sub ~= c.vampire then
                text ..= say("wog.39.monster.table2",{damage=creatureDamage(e.tier),health=level*3+12})
            end
            r.text = text .. say("wog.39.monster.table3")
            return
        end
        if api.profile.wog_commanders ~= nil then text = say("wog.39.monster.146") end
    elseif e.ability == 3 and e.frequency > 0 then
        text = say("wog.39.spell.table",{heroName=e.name,spellName=api.name("spell",e.spell),frequency=e.frequency})
        if e.chance > 0 then text ..= say("wog.39.spell.combat",{frequency=e.chance}) end
    elseif e.ability == 0 then
        if commander[sub] then
            if api.profile.wog_commanders ~= nil then text = say("wog.39.skill."..tostring(sub)) end
        elseif buffs[sub] then
            text = say("wog.39.skill.buff",{heroName=e.name,spellName=api.name("spell",buffs[sub])})
        elseif curses[sub] then
            text = say("wog.39.skill.debuff",{heroName=e.name,spellName=api.name("spell",curses[sub])})
        elseif sub == k.eagleEye then text = say("wog.39.skill.11")
        elseif sub == k.mysticism or sub == k.resistance then
            text = say("wog.39.skill."..tostring(sub),{heroName=e.name,mana=level*3+9})
        end
    end
    r.text = e.base .. text
end

return {onFactionSetup=setup, onChampion=champion, onSpecialist=specialize, onAutomaticSpell=frequency,
        onHeroSheet=describe}
