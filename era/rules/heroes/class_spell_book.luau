--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local W = require("../api/world")
local A = require("./class_traits")
local Careers = require("./careers")
local Facts = require("./class_facts")
local Magic = require("./class_magic")
local Power = require("./class_spell_power")
local Book = require("./class_spell_table")
local Casting = require("./class_casting")
local Field = require("./class_field")
local ui = W.ui
local words = T.advanced_classes.magic
local practice = T.advanced_classes.practice
local spell = C.spell

-- What practice has added to a spell, with the lessons on the way to more.
local function lessonInfo(id: number, level: number, progress: number): string
    local key = Book.trainingTrack(id)
    if key >= 15 and key <= 26 then return practice.damage({bonus = level}) end
    if Book.target(key, 0) == 0 then return "" end
    local goal = Book.target(key, level)
    if goal == 0 then return practice.maxRank({level = level}) end
    return practice.rank({level = level, progress = progress, goal = goal})
end

local function studied(hero: W.Hero, id: number): string
    local key = Book.trainingTrack(id)
    return lessonInfo(id, math.clamp(Careers.mastery(key):get(hero), 0, 1000), math.max(0, Careers.practice(key):get(hero)))
end

local pages = {
    {mask = 2, heading = practice.fire, label = practice.fireLabel},
    {mask = 8, heading = practice.earth, label = practice.earthLabel},
    {mask = 1, heading = practice.air, label = practice.airLabel},
    {mask = 4, heading = practice.water, label = practice.waterLabel},
}

-- Whether there was something to show. The window of the mod has the four
-- schools in the items 1 to 4, then the title and a line about shared ranks.
local function study(hero: W.Hero): boolean
    if not A.enabled(A.SpellTrainer) then return false end
    local limits = Magic.potential(Facts.leader(hero))
    local title = words.trainingLimit({quota = limits.quota, chance = limits.probability})
    local texts: {string}, labels: {string} = {}, {}
    for i, page in ipairs(pages) do
        labels[i] = page.label()
        texts[i] = page.heading()
        for id = spell.quicksand, spell.summonAir do
            if id ~= Book.trainingTrack(id) or Magic.school(id) ~= page.mask then continue end
            local info = studied(hero, id)
            if info == "" then continue end
            local name = if id == 30 then practice.protection() elseif id == 66 then practice.summoning() else G.name("spell", id)
            texts[i] ..= "\n" .. name .. "  " .. info
        end
    end
    local w = ui:layout("sptr.txt", 88, false)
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
    local done = w:part(30722)
    local item: W.Item?
    repeat item = w:wait() until not item or item == done
    w:close()
    return true
end

-- The side that the hero leads in the present battle, and the officer with
-- the hero there or on the map.
local function placeOf(hero: W.Hero): (number?, E.Officer)
    local battle = W.game.battle
    for side = 0, 1 do
        local own = if battle and battle:hero(side) == hero then Field.team(battle, side) else nil
        if own then return side, own.officer end
    end
    return nil, Facts.officer(hero) or Facts.nobody
end

local function castHelp(e: E.SpellBook): string
    local h, hero, f = e.leader, assert(W.game:hero(e.leader.hero)), Casting.force
    local side, officer = placeOf(hero)
    local odds = Magic.critical(h, nil, officer, e.week, false)
    local text = if e.view == "target" then e.hint else e.name
    if e.view == "summary" and side then
        local total = 0
        for _, field in ipairs({f.week, f.expert, f.master, f.grand, f.tomes, f.special}) do total += field:get(side) end
        text ..= "\n" .. (if e.spent then words.castSpent({remaining = total}) else words.castReady({remaining = total}))
        if Magic.grandmage(h) and hero.mana >= A.percent(hero.maxMana, 95) then text ..= "\n" .. words.channeling() end
        local foreseen = W.game:spell(Field.kept.foreseen:get(side))
        if foreseen and Field.kept.foreseen:on(side) then
            text ..= "\n" .. words.foresight({spell = foreseen.name, bonus = Field.kept.foresight:get(side)})
        end
    end
    text ..= "\n" .. words.criticalOdds({chance = odds.chance, damage = odds.power})
    local piercing = Magic.piercing(h)
    if e.ward < 0 then return text .. "\n" .. words.noHostileSpell({piercing = piercing}) end
    return text .. "\n" .. words.resistance({piercing = piercing, resistance = e.ward})
end

local function masteryHint(id: number, grade: number): string
    if grade < 4 then return "" end
    if id == 15 then return " " .. words.arrowPractice() end
    if id == 16 or id == 20 then return " " .. words.slowTarget({speed = grade - 3}) end
    if id == 18 or id == 23 then return " " .. words.breakArmor({defense = 2 * (grade - 3)}) end
    if id == 21 or id == 22 then return " " .. words.igniteTarget() end
    if id == 17 or id == 19 or id == 57 then return " " .. words.shockTarget() end
    return ""
end

local function restoration(e: E.SpellBook, id: number, effect: number, grade: number, upgrade: number): number
    local h = e.leader
    local sp = h.primary[2]
    local power = if id == 37 then Book.spells[id].power else e.revive[id - 38]
    local health = sp * Power.revivePower(h, id, power) + effect
    if id == 37 then
        if grade == 5 then health += 100 end
        if h.spellSpecialty == 37 then health *= if h.level >= 50 then 4 else 2 end
    elseif h.spellSpecialty == id then
        health += 20 * (sp + h.level)
    end
    return health + Power.lessonEffect(id) * upgrade
end

local surcharge = {0, 5, 15, 30, 50, 70, 90, 110, 130, 150, 170}

local function open(e: E.SpellBook, r: E.SpellBookResult)
    if e.view == "summary" or e.view == "target" then
        r.page = castHelp(e)
        return
    elseif e.view == "guild" or e.view == "commander" then
        return
    end

    local h, hero = e.leader, W.game:hero(e.leader.hero)
    if not hero then return end
    local side, officer = placeOf(hero)
    local casts = if side and e.view ~= "price" then Casting.force.casts:get(side) else 0
    r.cost = h.career.skills[25] + surcharge[1 + math.clamp(casts, 0, 10)]
    if e.view == "price" or G.enabled("remagic") then return end

    local power = if side then Field.power(side, hero) else Facts.power(hero)
    local strength = Magic.strength(h, officer, power.mana, power.maximum, e.week, e.area,
        side ~= nil and Field.kept.boosted:on(side))
    local trainer = A.enabled(A.SpellTrainer)
    for id = 10, 69 do
        local entry = Book.spells[id]
        local grade = Magic.bestSchool(h, id, e.terrain)
        local rank = math.min(3, grade)
        local upgrade = if trainer then e.upgrade[Book.trainingTrack(id)] else 0
        local effect = e.effect[4 * id + rank]
        local line: string
        if Magic.bolt(id) or id == 11 or id == 13 then
            local plain = h.primary[2] * entry.power + entry.effect[rank + 1]
            r.rank[id] = rank
            r.effect[id] = if id == 11 then 50 * upgrade elseif id == 13 then 35 * upgrade
                else A.percent(plain, Magic.share(h, id, power, upgrade)) - plain
            line = words.baseDamage({damage = plain + r.effect[id]}) .. masteryHint(id, grade)
        elseif id >= 66 then
            local total = Power.spiritHealth(h, id, strength, upgrade)
            line = if grade == 5 then words.summonUpgraded({health = total}) else words.summon({health = total})
        elseif id >= 37 and id <= 39 then
            line = words.restore({health = restoration(e, id, effect, grade, upgrade)})
        elseif Power.reduction(id) or id == 36 or (id >= 41 and id <= 56) or id == 58 then
            local value = effect + Power.statBonus(h, id, strength) + Magic.specialtyEffect(h, id)
                + Power.lessonEffect(id) * upgrade
            line = if Power.reduction(id) then words.reduction({strength = strength, reduction = 100 - value})
                else words.effect({strength = strength, effect = value})
        elseif id == 60 then
            line = words.hypnotize({health = h.primary[2] * entry.power + effect})
        elseif id == 29 then
            line = words.fireShield({strength = strength})
        else
            continue
        end
        local rankName = if grade > 0 then A.rankName[grade] else practice.untrained()
        local text = "{" .. G.name("spell", id) .. "}  " .. rankName .. "\n" .. line
        if trainer then
            local key = Book.trainingTrack(id)
            local info = lessonInfo(id, e.upgrade[key], e.progress[key])
            if info ~= "" then text ..= "\n" .. practice.training({info = info}) end
        end
        -- Magic Arrow can appear on four tabs, each at a different rank.
        if id == 15 then
            for _, mask in ipairs({1, 2, 4, 8}) do
                local n = if bit32.btest(e.terrain, mask) then 3 else math.min(3, h.career.skills[Magic.schoolSkill(mask)])
                r.places[id] = bit32.bor(r.places[id], bit32.lshift(1, n))
            end
        else
            r.places[id] = bit32.lshift(1, rank)
        end
        r.text[id] = text
    end
end

return table.freeze({open = open, study = study})
