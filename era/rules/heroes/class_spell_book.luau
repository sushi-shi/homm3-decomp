--!strict
-- What the advanced classes change in the spell book: the price and the
-- explanation of each spell, the pages about training, and the summary behind
-- the right button on the book in a battle.
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local W = require("../api/world")
local A = require("./class_traits")
local Book = require("./class_spell_table")
local Careers = require("./careers")
local Casting = require("./class_casting")
local Facts = require("./class_facts")
local Layout = require("./career_layouts")
local Field = require("./class_field")
local Magic = require("./class_magic")
local Power = require("./class_spell_power")
local Records = require("./class_records")
local game, ui = W.game, W.ui
local words = T.advanced_classes.magic
local practice = T.advanced_classes.practice
local spell = C.spell

local ward = Field.kept.ward

-- What practice has added to a spell.
local function lesson(hero: W.Hero, id: C.Spell): number
    return math.clamp(Careers.mastery(Book.trainingTrack(id)):get(hero), 0, 1000)
end

local function lessonInfo(hero: W.Hero, id: C.Spell): string
    local key = Book.trainingTrack(id)
    local level = lesson(hero, id)
    if key >= spell.magicBolt and key <= spell.firestorm then return practice.damage({bonus = level}) end
    if Book.target(key, 0) == 0 then return "" end
    local goal = Book.target(key, level)
    if goal == 0 then return practice.maxRank({level = level}) end
    return practice.rank({level = level, progress = math.max(0, Careers.practice(key):get(hero)), goal = goal})
end

-- The side that the hero leads in the present battle, and the officer with
-- the hero there or on the map.
local function placeOf(hero: W.Hero): (C.Side?, Records.Officer)
    local battle = game.battle
    for side = 0, 1 do
        local own = if battle and battle:hero(side) == hero then Field.team(battle, side) else nil
        if own then return side, own.officer end
    end
    return nil, Facts.officer(hero) or Facts.nobody
end

local surcharge = {0, 5, 15, 30, 50, 70, 90, 110, 130, 150, 170}
-- Sorcery has its price, and so has each further spell of a round.
local function price(e: E.SpellNumber, r: E.SpellNumberResult)
    local hero = e.hero
    if not hero then return end
    local battle, casts = game.battle, 0
    for side = 0, 1 do
        if battle and battle:hero(side) == hero then casts = Casting.force.casts:get(side) end
    end
    r.value += hero:rank(C.skill.sorcery) + surcharge[1 + math.clamp(casts, 0, 10)]
end

-- The rank of the class in the best school of a spell here.
local function gradeOf(hero: W.Hero, h: Records.Adventurer, id: C.Spell): C.Mastery
    local battle = game.battle
    if battle then return Magic.bestSchool(h, id, Magic.ground(battle.ground)) end
    return math.max(Magic.bestSchool(h, id), hero:mastery(id))
end

local function masteryHint(id: C.Spell, grade: C.Mastery): string
    if grade < C.mastery.master then return "" end
    if id == spell.magicBolt then return " " .. words.arrowPractice() end
    if id == spell.iceRay or id == spell.frostRing then return " " .. words.slowTarget({speed = grade - 3}) end
    if id == spell.decay or id == spell.meteorShower then return " " .. words.breakArmor({defense = 2 * (grade - 3)}) end
    if id == spell.spontaneousCombustion or id == spell.fireblast then return " " .. words.igniteTarget() end
    if id == spell.lightningBolt or id == spell.chainLightning or id == spell.titansLightningBolt then
        return " " .. words.shockTarget()
    end
    return ""
end

local function restoration(h: Records.Adventurer, id: C.Spell, effect: number, grade: C.Mastery, upgrade: number): number
    local sp = h.primary[C.primary.power]
    local health = sp * Power.revivePower(h, id, assert(game:spell(id)).force) + effect
    if id == spell.cure then
        if grade == C.mastery.grandmaster then health += 100 end
        if h.spellSpecialty == id then health *= if h.level >= 50 then 4 else 2 end
    elseif h.spellSpecialty == id then
        health += 20 * (sp + h.level)
    end
    return health + Power.lessonEffect(id) * upgrade
end

-- What the book says about a spell, or nothing to leave it to the game.
local function explain(hero: W.Hero, id: C.Spell): string?
    if G.enabled("remagic") or id < spell.firstCombatSpell or id > spell.lastCombatSpell then return nil end
    local h = Facts.leader(hero)
    local side, officer = placeOf(hero)
    local grade = gradeOf(hero, h, id)
    local rank = math.min(C.mastery.expert, grade)
    local trainer = A.enabled(A.choice.spellTrainer)
    local upgrade = if trainer then lesson(hero, id) else 0
    local effect = assert(game:spell(id)):effect(rank)
    local function strength(): number
        return Magic.strength(h, officer, hero.mana, hero.maxMana, game.magicWeek, game.size,
            side ~= nil and Field.kept.boosted:on(side))
    end
    local line: string
    if Magic.bolt(id) or id == spell.landMine or id == spell.fireWall then
        local entry = Book.spells[id]
        local plain = h.primary[C.primary.power] * entry.power + entry.effect[rank + 1]
        line = words.baseDamage({damage = plain + Casting.training(hero, h, side, id, rank)}) .. masteryHint(id, grade)
    elseif id >= spell.summonFireElemental then
        local health = {health = Power.spiritHealth(h, id, strength(), upgrade)}
        -- Original bug: a Grandmaster calls upgraded spirits only in a battle, and
        -- the book promises them on the map as well.
        local plain = side == nil and assert(game:spell(id)).adventure and G.enabled("original_fixes")
        line = if grade == C.mastery.grandmaster and not plain then words.summonUpgraded(health) else words.summon(health)
    elseif id >= spell.cure and id <= spell.animateDead then
        line = words.restore({health = restoration(h, id, effect, grade, upgrade)})
    elseif Power.reduction(id) or id == spell.backlash or (id >= spell.bless and id <= spell.frenzy)
        or id == spell.counterstroke then
        local power = strength()
        local value = effect + Power.statBonus(h, id, power) + Magic.specialtyEffect(h, id) + Power.lessonEffect(id) * upgrade
        line = if Power.reduction(id) then words.reduction({strength = power, reduction = 100 - value})
            else words.effect({strength = power, effect = value})
    elseif id == spell.hypnotize then
        line = words.hypnotize({health = h.primary[C.primary.power] * Book.spells[id].power + effect})
    elseif id == spell.clone and G.enabled("original_fixes") then
        -- Original bug: the text promises creatures up to level 5 to a hero without
        -- Water Magic, who can copy those up to level 4.
        line = T.original_fixes.clones({level = effect})
    elseif id == spell.fireShield then
        line = words.fireShield({strength = strength()})
    else
        return nil
    end
    local text = "{" .. G.name("spell", id) .. "}  " .. (if grade > 0 then A.rankName[grade] else practice.untrained()) .. "\n" .. line
    if trainer then
        local info = lessonInfo(hero, id)
        if info ~= "" then text ..= "\n" .. practice.training({info = info}) end
    end
    return text
end

local function describe(e: E.Describing, r: E.DescribingResult)
    local text = if e.hero then explain(e.hero, e.id) else nil
    if not text then return end
    if e.popup then
        r.text = text
        return
    end
    -- The line below the book ends with the level of the spell in brackets.
    local heading = string.sub(text, 1, (string.find(text, "\n", 1, true) or #text + 1) - 1)
    local level = string.find(e.text, " (", 1, true)
    r.text = if level then heading .. string.sub(e.text, level) else heading
end

-- ------------------------------------------------------- the pages of training

type Page = {mask: C.School, heading: () -> string, label: () -> string}
local pages: {Page} = {
    {mask = C.school.fire, heading = practice.fire, label = practice.fireLabel},
    {mask = C.school.earth, heading = practice.earth, label = practice.earthLabel},
    {mask = C.school.air, heading = practice.air, label = practice.airLabel},
    {mask = C.school.water, heading = practice.water, label = practice.waterLabel},
}

-- Whether there was something to show. The window of the mod has the four
-- schools in the items 1 to 4, then the title and a line about shared ranks.
local function study(hero: W.Hero): boolean
    if not A.enabled(A.choice.spellTrainer) then return false end
    local limits = Magic.potential(Facts.leader(hero))
    local title = words.trainingLimit({quota = limits.quota, chance = limits.probability})
    local texts: {string}, labels: {string} = {}, {}
    for i, page in ipairs(pages) do
        labels[i] = page.label()
        texts[i] = page.heading()
        for id = spell.firstCombatSpell, spell.lastCombatSpell do
            if id ~= Book.trainingTrack(id) or Magic.school(id) ~= page.mask then continue end
            local info = lessonInfo(hero, id)
            if info == "" then continue end
            local name = if id == spell.protectionFromAir then practice.protection()
                elseif id == spell.summonFireElemental then practice.summoning() else G.name("spell", id)
            texts[i] ..= "\n" .. name .. "  " .. info
        end
    end
    local w = ui:layout("sptr.txt", Layout.dialog.training, false)
    if not w then
        table.insert(labels, practice.done())
        local row = ui:radio(title, labels, 1)
        while row and row <= #pages do
            ui:message(texts[row])
            row = ui:radio(title, labels, row)
        end
        return true
    end
    table.insert(texts, title)
    table.insert(texts, words.sharedRanks())
    for i, text in ipairs(texts) do
        local item = w:part(i)
        if item then item.text = text end
    end
    -- The list of fire spells needs the place that the table gives to the
    -- last line. Below the shorter one of Earth there is room.
    local shared = w:part(#texts)
    if shared then shared.x = 272 end
    local done = w:part(C.control.ok)
    local item: W.Item?
    repeat item = w:wait() until not item or item == done
    w:close()
    return true
end

-- ------------------------------------------------------- the summary in a battle

local function meet(e: E.SpellReaches, _: E.SpellReachesResult)
    local row = game:spell(e.spell)
    if row and row.hostile and e.target.control ~= e.side then
        ward:set(e.side, e.target:resistance(e.spell, e.side) + 1)
    end
end

local function summary(e: E.Clicked, r: E.ClickedResult)
    local battle = game.battle
    local own = if battle then Field.team(battle, battle.control) else nil
    if not battle or not own then return end
    local h, hero, side, force = own.leader, own.hero, own.side, Casting.force
    local odds = Magic.critical(h, nil, own.officer, game.magicWeek, false)
    local total = 0
    for _, field in ipairs({force.week, force.expert, force.master, force.grand, force.tomes, force.special}) do
        total += field:get(side)
    end
    local text = hero.name .. "\n"
        .. (if battle:spent(side) then words.castSpent({remaining = total}) else words.castReady({remaining = total}))
    if Magic.grandmage(h) and hero.mana >= A.percent(hero.maxMana, 95) then text ..= "\n" .. words.channeling() end
    local foreseen = if Field.kept.foreseen:on(side) then game:spell(Field.kept.foreseen:get(side)) else nil
    if foreseen then text ..= "\n" .. words.foresight({spell = foreseen.name, bonus = Field.kept.foresight:get(side)}) end
    text ..= "\n" .. words.criticalOdds({chance = odds.chance, damage = odds.power})
    local piercing = Magic.piercing(h)
    text ..= "\n" .. (if ward:on(side) then words.resistance({piercing = piercing, resistance = ward:get(side) - 1})
        else words.noHostileSpell({piercing = piercing}))
    r.handled = true
    ui:message(text)
end

return table.freeze({
    price = price, describe = describe, study = study, meet = meet, summary = summary,
})
