--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local Policy = require("./roster_policy")
local perks = require("./champion_perks")
local Origins = require("../heroes/hero_origins")

local skill = C.skill
local none, basic, advanced, expert = C.mastery.none, C.mastery.basic, C.mastery.advanced, C.mastery.expert

-- A war machine that a hero starts with.
type Machine = number
local machine = table.freeze({ballista = 0, tent = 2})
local spell = C.spell

local function configure(_: E.Configuring, _r: E.ConfiguringResult)
    if not Policy.heroes() then return end
    local game, note = W.game, T.rebalanced_heroes
    game.rules.upgradeLoops = false
    if not G.enabled("specialization") then game:setBiography(C.hero.inteus, note.inteus()) end
    if not Policy.neutralTown() and not Policy.estates() then game:setBiography(C.hero.thunar, note.thunar()) end
end

-- A skill and its mastery. Without mastery the skill goes away before the
-- scenario applies its own choices.
type Lesson = {C.Mastery | C.Skill}
-- Skills are listed in portrait order.
type Opening = {
    stats: {C.Amount}?, skills: {Lesson}, spells: {C.Spell}, remove: C.Spell?, machine: Machine?,
}

local function opening(id: C.Hero): Opening
    local h: Opening = {skills = {}, spells = {}}
    local ordinary = not G.enabled("specialization")
    local estatesChanged, neutral = Policy.estates(), Policy.neutralTown()
    if Origins.professionOf(id) == C.profession.elementalist then h.stats = {0, 0, 2, 3} end
    if id == C.hero.cuthbert or id == C.hero.voy then
        h.skills = {{skill.navigation, expert}}
    elseif id == C.hero.lordHaart then
        if not estatesChanged then h.skills = {{skill.estates, advanced}} end
    elseif id == C.hero.sirChristian then
        h.stats = {3, 1, 1, 1}
        h.machine = machine.ballista
    elseif id == C.hero.rion or id == C.hero.verdish then
        h.machine = machine.tent
    elseif id == C.hero.adela or id == C.hero.cyra then
        h.skills = {{skill.diplomacy, none}, {skill.leadership, basic}}
    elseif id == C.hero.hester then
        h.skills = {{skill.estates, none}, {skill.schoolOfWaterMagic, basic}}
    elseif id == C.hero.galdwyn then
        h.skills = {{skill.wisdom, none}, {skill.schoolOfWaterMagic, advanced}}
        if ordinary then h.spells = {spell.identify, spell.cure} end
    elseif id == C.hero.sanya or id == C.hero.kyriell then
        if not Policy.eagleEye() and (id == C.hero.kyriell or ordinary) then h.skills = {{skill.eagleEye, expert}} end
    elseif id == C.hero.loynis or id == C.hero.jeddite then
        h.stats = {0, 0, 2, 2}
        if id == C.hero.jeddite then
            h.remove = spell.resurrection
            h.spells = {spell.blind}
        end
    elseif id == C.hero.ufretin or id == C.hero.thorgrim or id == C.hero.clancy then
        if not Policy.resistance() then
            h.skills = {{skill.magicResistance, if id == C.hero.thorgrim then expert else advanced}}
        end
    elseif id == C.hero.ryland then
        h.skills = {{skill.diplomacy, none}, {skill.leadership, advanced}}
    elseif id == C.hero.elleshar or id == C.hero.gunnar or id == C.hero.dessa then
        h.stats = {1, 1, 1, 1}
    elseif id == C.hero.clova then
        h.skills = {{skill.siegeBallistics, none}, {skill.schoolOfWaterMagic, advanced}, {skill.wisdom, basic}}
    elseif id == C.hero.gem then
        h.machine = machine.tent
        h.remove = spell.summonBoat
        h.spells = {spell.bless}
    elseif id == C.hero.melodia then
        h.skills = {{skill.luck, none}, {skill.schoolOfAirMagic, basic}}
        h.spells = {spell.viewAir}
    elseif id == C.hero.jenova then
        if ordinary then
            h.skills = {{skill.schoolOfWaterMagic, basic}}
            h.spells = {spell.identify, spell.cure}
        end
    elseif id == C.hero.torosar then
        h.machine = machine.ballista
        h.skills = {{skill.battlefieldBallistics, basic}, {skill.mysticism, none}}
    elseif id == C.hero.astral then
        h.skills = {{skill.wisdom, basic}, {skill.schoolOfAirMagic, basic}}
        h.spells = {spell.lightningBolt}
    elseif id == C.hero.solmyr then
        h.stats = {0, 0, 1, 3}
        h.skills = {{skill.sorcery, none}, {skill.wisdom, advanced}}
    elseif id == C.hero.aragorn then
        h.skills = {{skill.magicScholar, none}, {skill.offense, basic}}
    elseif id == C.hero.pyre then
        h.skills = {{skill.logistics, none}, {skill.battlefieldBallistics, advanced}}
        h.machine = machine.ballista
    elseif id == C.hero.rashka then
        h.skills = {{skill.magicScholar, none}, {skill.schoolOfFireMagic, basic}}
        h.spells = {spell.magicBolt}
        h.stats = {1, 1, 1, 2}
    elseif id == C.hero.olema then
        h.skills = {{skill.schoolOfWaterMagic, basic}, {skill.siegeBallistics, none}, {skill.wisdom, none},
            {skill.leadership, basic}}
    elseif id == C.hero.xarfax then
        if ordinary then
            h.skills = {{skill.wisdom, advanced}, {skill.leadership, advanced}}
            h.spells = {spell.magicBolt, spell.identify}
        end
        h.stats = {1, 1, 1, 2}
    elseif id == C.hero.vokial then
        h.machine = machine.ballista
        h.stats = {2, 1, 2, 1}
    elseif id == C.hero.septienna then
        h.spells = {spell.identify, spell.stoneWall}
        if ordinary then
            h.skills = {{skill.schoolOfEarthMagic, basic}, {skill.magicScholar, none}}
        else
            table.insert(h.spells, spell.disruptiveRay)
        end
    elseif id == C.hero.aislinn then
        h.stats = {0, 0, 1, 2}
    elseif id == C.hero.thant then
        h.remove = spell.animateDead
        h.spells = {spell.toughSkin}
    elseif id == C.hero.xsi then
        h.stats = {0, 1, 2, 2}
    elseif id == C.hero.arlach or id == C.hero.pasis or id == C.hero.ignissa then
        h.machine = machine.ballista
    elseif id == C.hero.alamar then
        h.stats = {0, 0, 1, 2}
        h.skills = {{skill.magicScholar, none}, {skill.wisdom, advanced}}
    elseif id == C.hero.deemer then
        h.stats = {0, 0, 1, 2}
        h.skills = {{skill.scouting, basic}, {skill.wisdom, basic}}
    elseif id == C.hero.darkstorn or id == C.hero.merist then
        if ordinary then h.skills = {{skill.schoolOfEarthMagic, basic}} end
    elseif id == C.hero.gurnisson then
        h.skills = {{skill.battlefieldBallistics, none}, {skill.archery, basic}}
    elseif id == C.hero.vey then
        if ordinary then h.skills = {{skill.wisdom, advanced}, {skill.leadership, advanced}} end
    elseif id == C.hero.zubin then
        if ordinary then h.machine = machine.ballista end
    elseif id == C.hero.gerwulf then
        h.machine = machine.ballista
        if ordinary then h.stats = {3, 1, 1, 1} end
    elseif id == C.hero.mirlanda then
        if ordinary then
            h.skills = {{skill.wisdom, none}, {skill.schoolOfWaterMagic, basic}, {skill.schoolOfFireMagic, basic}}
            h.spells = {spell.blind}
        end
    elseif id == C.hero.rosic then
        h.spells = {spell.bless}
    elseif id == C.hero.thunar then
        if not estatesChanged and not neutral then
            h.skills = {{skill.estates, none}, {skill.battleTactics, advanced}}
        end
    elseif id == C.hero.lacus then
        if neutral then h.stats = {1, 0, 1, 1} end
    elseif id == C.hero.monere then
        h.skills = {{skill.logistics, none},
            if ordinary then {skill.intelligence, basic} else {skill.offense, advanced}}
    elseif id == C.hero.erdamon then
        if not estatesChanged and not neutral then h.skills = {{skill.estates, none}, {skill.defense, basic}} end
    elseif id == C.hero.luna then
        if ordinary then h.spells = {spell.identify} end
    elseif id == C.hero.labetha or id == C.hero.grindan then
        h.skills = {{skill.wisdom, none}}
    elseif id == C.hero.inteus then
        if ordinary then
            h.skills = {{skill.schoolOfFireMagic, advanced}}
            h.spells = {spell.identify}
        end
    elseif id == C.hero.sirMullich then
        h.skills = {{skill.leadership, basic}}
        h.stats = {1, 1, 1, 1}
    end
    return h
end

-- The settings of the map for its heroes follow.
local machines: {[Machine]: C.Item} = {[machine.ballista] = C.item.ballista, [machine.tent] = C.item.firstAidTent}
local function prepare(_: E.MapRead, _: E.MapReadResult)
    if not Policy.heroes() then return end
    for _, hero in ipairs(W.game.heroes) do
        local h = opening(hero.id)
        for i, value in ipairs(h.stats or {}) do hero:setPrimary(i - 1, value) end
        -- Free the places of lost skills before new ones take them.
        for _, pair in ipairs(h.skills) do
            if pair[2] == none then hero:setSkill(pair[1], none) end
        end
        for id = 0, skill.last do
            for _, pair in ipairs(h.skills) do
                if pair[1] == id and pair[2] > 0 then hero:setSkill(id, pair[2]) end
            end
        end
        if h.remove then hero:forget(h.remove) end
        for _, id in ipairs(h.spells) do hero:teach(id) end
        if h.machine and not hero:wears(machines[h.machine]) then hero:equip(machines[h.machine]) end
    end
end

type Bonus = {gold: number, experience: number, mana: number, movement: number}

local function daily(hero: C.Hero): Bonus
    local neutral = Policy.neutralTown()
    local b = {gold = 0, experience = 0, mana = 0, movement = 0}
    if hero == C.hero.cuthbert or hero == C.hero.voy then
        b.gold = 300
        b.movement = 200
    elseif hero == C.hero.coronius then
        b.experience = 200
    elseif not G.enabled("specialization") then
        if hero == C.hero.sorsha or hero == C.hero.ryland or hero == C.hero.aeris or hero == C.hero.krellion then
            b.gold = 200
        elseif hero == C.hero.sirChristian or hero == C.hero.xarfax then
            b.gold = 150
        elseif hero == C.hero.tyris or hero == C.hero.ingham then
            b.gold = 250
        elseif hero == C.hero.hester then
            b.gold = 150
            b.mana = 3
        elseif hero == C.hero.galdwyn or hero == C.hero.sanya or hero == C.hero.daremyth or hero == C.hero.olema then
            b.mana = 3
        elseif hero == C.hero.melodia then
            b.gold = 200
            b.mana = 3
        elseif hero == C.hero.thane or hero == C.hero.rosic then
            b.mana = 4
        elseif hero == C.hero.khem then
            b.gold = 100
        elseif (hero == C.hero.thunar or hero == C.hero.erdamon) and not neutral then
            b.gold = 150
        elseif hero == C.hero.kalt and not neutral then
            b.experience = G.measure("reward", 0, {
                rank = if G.enabled("daily_learning") then 1 else 0, high = 1000000
            })
        end
    end
    return b
end

-- The blessings stay for 999 days.
local mana, experience, gold, haste = C.fate.gainsMana, C.fate.gainsExperience, C.fate.gainsGold, C.fate.hastened
local function bless(hero: W.Hero, b: Bonus)
    if b.mana > 0 then hero:afflict(mana, b.mana, 999) end
    if b.experience > 0 then hero:afflict(experience, b.experience, 999) end
    if b.gold > 0 then hero:afflict(gold, b.gold, 999) end
    if b.movement > 0 then hero:afflict(haste, b.movement, 999) end
end

local function blessings(_: E.MapPrepared, _: E.MapPreparedResult)
    if not Policy.heroes() then return end
    for _, hero in ipairs(W.game.heroes) do bless(hero, daily(hero.id)) end
end

-- A right click on the portrait tells what is new about the hero, with Ctrl
-- if achievements are shown there.
local function notice(e: E.Clicked, r: E.ClickedResult)
    local hero = e.hero
    if not hero or not Policy.heroes() or G.enabled("achievements") and not e.ctrl then return end
    local note = T.rebalanced_heroes
    local h = opening(hero.id)
    local talent = perks.ability(hero.id)
    local changes = if talent then talent.detail else ""
    local stats = h.stats
    if stats then
        changes ..= "\n" .. note.stats({attack = stats[1], defense = stats[2], power = stats[3], knowledge = stats[4]})
    end
    for _, pair in ipairs(h.skills) do
        local name = G.name("skill", pair[1])
        local rank: C.Mastery = pair[2]
        local line = if rank == none then note.removeSkill({skill = name})
            elseif rank == basic then note.basic({skill = name})
            elseif rank == advanced then note.advanced({skill = name})
            else note.expert({skill = name})
        changes ..= "\n" .. line
    end
    if h.machine then changes ..= "\n" .. (if h.machine == machine.ballista then note.ballista() else note.tent()) end
    if h.remove then changes ..= "\n" .. note.forget({spell = G.name("spell", h.remove)}) end
    for _, id in ipairs(h.spells) do
        changes ..= "\n" .. note.learn({spell = G.name("spell", id)})
    end
    local b = daily(hero.id)
    if b.gold > 0 then changes ..= "\n" .. note.gold({amount = b.gold}) end
    if b.mana > 0 then changes ..= "\n" .. note.mana({amount = b.mana}) end
    if b.movement > 0 then changes ..= "\n" .. note.movement({amount = b.movement}) end
    if b.experience > 0 then changes ..= "\n" .. note.dailyExperience({amount = b.experience}) end
    if changes == "" then return end
    r.handled = true
    W.ui:popup(note.defaults({changes = changes}))
end

return table.freeze({configure = configure, prepare = prepare, blessings = blessings, notice = notice})
