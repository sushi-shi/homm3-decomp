--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local perks = require("./champion_perks")

local skill = C.skill
local ballista, tent = 0, 2
local spell = {
    summonBoat = 0, visions = 2, viewAir = 5, forceField = 12, arrow = 15,
    lightning = 17, cure = 37, resurrection = 38, animateDead = 39,
    bless = 41, stoneSkin = 46, disruptingRay = 47, blind = 62,
}

local function policy(_e: E.FactionSetup, r: E.FactionSetupResult)
    local p = r.options
    p.heroes = not G.enabled("advanced_classes")
    p.estates = p.estates or G.enabled("town_estates")
    p.estatesII = p.estatesII or G.enabled("estate_income")
    p.resistanceII = p.resistanceII or G.enabled("resistance_set")
    p.learning = p.learning or G.enabled("daily_learning")
end

-- Skills are listed in portrait order as pairs of skill and mastery.
-- Rank zero removes the skill before the scenario applies its own choices.
type Opening = {
    stats: {number}?, skills: {{number}}, spells: {number}, remove: number?, machine: number?,
}

local function opening(id: number, p: E.FactionPolicy): Opening
    local h: Opening = {skills = {}, spells = {}}
    local ordinary = not p.specialty
    local estatesChanged = p.estates or p.estatesII
    if id >= 136 and id <= 143 then h.stats = {0, 0, 2, 3} end
    if id == 3 or id == 122 then
        h.skills = {{skill.navigation, 3}}
    elseif id == 4 then
        if not estatesChanged then h.skills = {{skill.estates, 2}} end
    elseif id == 6 then
        h.stats = {3, 1, 1, 1}
        h.machine = ballista
    elseif id == 8 or id == 123 then
        h.machine = tent
    elseif id == 9 or id == 46 then
        h.skills = {{skill.diplomacy, 0}, {skill.leadership, 1}}
    elseif id == 10 then
        h.skills = {{skill.estates, 0}, {skill.waterMagic, 1}}
    elseif id == 11 then
        h.skills = {{skill.wisdom, 0}, {skill.waterMagic, 2}}
        if ordinary then h.spells = {spell.visions, spell.cure} end
    elseif id == 13 or id == 28 then
        if not p.eagle and (id == 28 or ordinary) then h.skills = {{skill.eagleEye, 3}} end
    elseif id == 14 or id == 91 then
        h.stats = {0, 0, 2, 2}
        if id == 91 then
            h.remove = spell.resurrection
            h.spells = {spell.blind}
        end
    elseif id == 17 or id == 20 or id == 22 then
        if not p.resistance and not p.resistanceII then
            h.skills = {{skill.resistance, if id == 20 then 3 else 2}}
        end
    elseif id == 19 then
        h.skills = {{skill.diplomacy, 0}, {skill.leadership, 2}}
    elseif id == 23 or id == 85 or id == 106 then
        h.stats = {1, 1, 1, 1}
    elseif id == 25 then
        h.skills = {{skill.ballistics, 0}, {skill.waterMagic, 2}, {skill.wisdom, 1}}
    elseif id == 27 then
        h.machine = tent
        h.remove = spell.summonBoat
        h.spells = {spell.bless}
    elseif id == 29 then
        h.skills = {{skill.luck, 0}, {skill.airMagic, 1}}
        h.spells = {spell.viewAir}
    elseif id == 30 then
        if ordinary then
            h.skills = {{skill.waterMagic, 1}}
            h.spells = {spell.visions, spell.cure}
        end
    elseif id == 36 then
        h.machine = ballista
        h.skills = {{skill.artillery, 1}, {skill.mysticism, 0}}
    elseif id == 40 then
        h.skills = {{skill.wisdom, 1}, {skill.airMagic, 1}}
        h.spells = {spell.lightning}
    elseif id == 45 then
        h.stats = {0, 0, 1, 3}
        h.skills = {{skill.sorcery, 0}, {skill.wisdom, 2}}
    elseif id == 49 then
        h.skills = {{skill.scholar, 0}, {skill.offence, 1}}
    elseif id == 54 then
        h.skills = {{skill.logistics, 0}, {skill.artillery, 2}}
        h.machine = ballista
    elseif id == 57 then
        h.skills = {{skill.scholar, 0}, {skill.fireMagic, 1}}
        h.spells = {spell.arrow}
        h.stats = {1, 1, 1, 2}
    elseif id == 59 then
        h.skills = {{skill.waterMagic, 1}, {skill.ballistics, 0}, {skill.wisdom, 0}, {skill.leadership, 1}}
    elseif id == 63 then
        if ordinary then
            h.skills = {{skill.wisdom, 2}, {skill.leadership, 2}}
            h.spells = {spell.arrow, spell.visions}
        end
        h.stats = {1, 1, 1, 2}
    elseif id == 65 then
        h.machine = ballista
        h.stats = {2, 1, 2, 1}
    elseif id == 72 then
        h.spells = {spell.visions, spell.forceField}
        if ordinary then
            h.skills = {{skill.earthMagic, 1}, {skill.scholar, 0}}
        else
            table.insert(h.spells, spell.disruptingRay)
        end
    elseif id == 73 then
        h.stats = {0, 0, 1, 2}
    elseif id == 76 then
        h.remove = spell.animateDead
        h.spells = {spell.stoneSkin}
    elseif id == 77 then
        h.stats = {0, 1, 2, 2}
    elseif id == 81 or id == 128 or id == 130 then
        h.machine = ballista
    elseif id == 88 then
        h.stats = {0, 0, 1, 2}
        h.skills = {{skill.scholar, 0}, {skill.wisdom, 2}}
    elseif id == 93 then
        h.stats = {0, 0, 1, 2}
        h.skills = {{skill.scouting, 1}, {skill.wisdom, 1}}
    elseif id == 95 or id == 124 then
        if ordinary then h.skills = {{skill.earthMagic, 1}} end
    elseif id == 97 then
        h.skills = {{skill.artillery, 0}, {skill.archery, 1}}
    elseif id == 105 then
        if ordinary then h.skills = {{skill.wisdom, 2}, {skill.leadership, 2}} end
    elseif id == 108 then
        if ordinary then h.machine = ballista end
    elseif id == 118 then
        h.machine = ballista
        if ordinary then h.stats = {3, 1, 1, 1} end
    elseif id == 120 then
        if ordinary then
            h.skills = {{skill.wisdom, 0}, {skill.waterMagic, 1}, {skill.fireMagic, 1}}
            h.spells = {spell.blind}
        end
    elseif id == 121 then
        h.spells = {spell.bless}
    elseif id == 129 then
        if not estatesChanged and not p.neutral then h.skills = {{skill.estates, 0}, {skill.tactics, 2}} end
    elseif id == 131 then
        if p.neutral then h.stats = {1, 0, 1, 1} end
    elseif id == 132 then
        h.skills = {{skill.logistics, 0}, if ordinary then {skill.intelligence, 1} else {skill.offence, 2}}
    elseif id == 133 then
        if not estatesChanged and not p.neutral then h.skills = {{skill.estates, 0}, {skill.armorer, 1}} end
    elseif id == 136 then
        if ordinary then h.spells = {spell.visions} end
    elseif id == 139 or id == 143 then
        h.skills = {{skill.wisdom, 0}}
    elseif id == 140 then
        if ordinary then
            h.skills = {{skill.fireMagic, 2}}
            h.spells = {spell.visions}
        end
    elseif id == 144 then
        h.skills = {{skill.leadership, 1}}
        h.stats = {1, 1, 1, 1}
    end
    return h
end

local function prepare(e: E.HeroStart, r: E.HeroStartResult)
    if not e.loading or not e.policy.heroes then return end
    local h = opening(e.hero, e.policy)
    if h.stats then
        for i, value in ipairs(h.stats) do r.primary[i - 1] = value end
    end
    for _, pair in ipairs(h.skills) do r.skill[pair[1]] = pair[2] end
    if h.remove then r.spell[h.remove] = false end
    for _, id in ipairs(h.spells) do r.spell[id] = true end
    if h.machine then r.machines[h.machine] = true end
end

type Bonus = {gold: number, experience: number, mana: number, movement: number}

local function daily(hero: number, p: E.FactionPolicy): Bonus
    local b = {gold = 0, experience = 0, mana = 0, movement = 0}
    if hero == 3 or hero == 122 then
        b.gold = 300
        b.movement = 200
    elseif hero == 24 then
        b.experience = 200
    elseif not p.specialty then
        if hero == 5 or hero == 19 or hero == 31 or hero == 101 then
            b.gold = 200
        elseif hero == 6 or hero == 63 then
            b.gold = 150
        elseif hero == 7 or hero == 12 then
            b.gold = 250
        elseif hero == 10 then
            b.gold = 150
            b.mana = 3
        elseif hero == 11 or hero == 13 or hero == 43 or hero == 59 then
            b.mana = 3
        elseif hero == 29 then
            b.gold = 200
            b.mana = 3
        elseif hero == 33 or hero == 121 then
            b.mana = 4
        elseif hero == 39 then
            b.gold = 100
        elseif (hero == 129 or hero == 133) and not p.neutral then
            b.gold = 150
        elseif hero == 135 and not p.neutral then
            b.experience = G.measure("reward", 0, {rank = if p.learning then 1 else 0, high = 1000000})
        end
    end
    return b
end

local function blessing(e: E.LegacyBonus, r: E.LegacyBonusResult)
    if not e.policy.heroes then return end
    local b = daily(e.hero, e.policy)
    r.gold = math.min(1000000, r.gold + b.gold)
    r.experience = math.min(1000000, r.experience + b.experience)
    r.mana = math.min(1000, r.mana + b.mana)
    r.movement = math.min(1000000, r.movement + b.movement)
end

local function notice(e: E.HeroNote, r: E.HeroNoteResult)
    local p = e.policy
    if not p.heroes then return end
    local note = T.rebalanced_heroes
    if e.hero == 140 and not p.specialty then r.biography = note.inteus() end
    if e.hero == 129 and not p.neutral and not p.estates and not p.estatesII then
        r.biography = note.thunar()
    end
    local h = opening(e.hero, p)
    local talent = perks.ability(e.hero, p)
    local changes = if talent then talent.detail else ""
    local stats = h.stats
    if stats then
        changes ..= "\n" .. note.stats({attack = stats[1], defense = stats[2], power = stats[3], knowledge = stats[4]})
    end
    for _, pair in ipairs(h.skills) do
        local name = G.name("skill", pair[1])
        local rank = pair[2]
        local line = if rank == 0 then note.removeSkill({skill = name})
            elseif rank == 1 then note.basic({skill = name})
            elseif rank == 2 then note.advanced({skill = name})
            else note.expert({skill = name})
        changes ..= "\n" .. line
    end
    if h.machine then changes ..= "\n" .. (if h.machine == ballista then note.ballista() else note.tent()) end
    if h.remove then changes ..= "\n" .. note.forget({spell = G.name("spell", h.remove)}) end
    for _, id in ipairs(h.spells) do
        changes ..= "\n" .. note.learn({spell = G.name("spell", id)})
    end
    local b = daily(e.hero, p)
    if b.gold > 0 then changes ..= "\n" .. note.gold({amount = b.gold}) end
    if b.mana > 0 then changes ..= "\n" .. note.mana({amount = b.mana}) end
    if b.movement > 0 then changes ..= "\n" .. note.movement({amount = b.movement}) end
    if b.experience > 0 then changes ..= "\n" .. note.dailyExperience({amount = b.experience}) end
    if changes ~= "" then r.notice = note.defaults({changes = changes}) end
end

return table.freeze({policy = policy, prepare = prepare, blessing = blessing, notice = notice})
