--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local A = require("./class_traits")
local Magic = require("./class_magic")
local Power = require("./class_spell_power")
local Book = require("./class_spell_table")
local words = T.advanced_classes.magic
local practice = T.advanced_classes.practice

local function lessonInfo(e: E.SpellBook, id: number): string
    local key = Book.trainingTrack(id)
    local level = e.upgrade[key]
    if key >= 15 and key <= 26 then return practice.damage({bonus = level}) end
    if Book.target(key, 0) == 0 then return "" end
    local goal = Book.target(key, level)
    if goal == 0 then return practice.maxRank({level = level}) end
    return practice.rank({level = level, progress = e.progress[key], goal = goal})
end

local pages = {
    {mask = 2, heading = practice.fire, label = practice.fireLabel},
    {mask = 8, heading = practice.earth, label = practice.earthLabel},
    {mask = 1, heading = practice.air, label = practice.airLabel},
    {mask = 4, heading = practice.water, label = practice.waterLabel},
}

local function studyPages(e: E.SpellBook, r: E.SpellBookResult)
    if not A.enabled(A.SpellTrainer) then return end
    local lessons = Magic.potential(e.leader)
    r.pages[4] = words.trainingLimit({quota = lessons.quota, chance = lessons.probability})
    r.labels[4] = practice.done()
    for i, page in ipairs(pages) do
        r.labels[i - 1] = page.label()
        local lines = page.heading()
        for id = 10, 69 do
            if id ~= Book.trainingTrack(id) or Magic.school(id) ~= page.mask then continue end
            local info = lessonInfo(e, id)
            if info == "" then continue end
            local name = if id == 30 then practice.protection() elseif id == 66 then practice.summoning() else G.name("spell", id)
            lines ..= "\n" .. name .. "  " .. info
        end
        r.pages[i - 1] = lines
    end
    r.pages[5] = words.sharedRanks()
end

local function castHelp(e: E.SpellBook): string
    local h, f, p = e.leader, e.force, e.power
    local odds = Magic.critical(h, nil, e.officer, e.week, false)
    local text = if e.view == "target" then e.hint else e.name
    if e.view == "summary" then
        local total = f.week + f.expert
        if f.master then total += 1 end
        if f.grand then total += 1 end
        if f.tomes then total += 1 end
        if f.special then total += 1 end
        text ..= "\n" .. (if e.spent then words.castSpent({remaining = total}) else words.castReady({remaining = total}))
        if Magic.grandmage(h) and p.mana >= A.percent(p.maximum, 95) then text ..= "\n" .. words.channeling() end
        if p.foresight.spell > 0 then
            text ..= "\n" .. words.foresight({spell = e.prophecy, bonus = p.foresight.power})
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
    if e.view == "study" then
        studyPages(e, r)
        return
    elseif e.view == "summary" or e.view == "target" then
        r.pages[0] = castHelp(e)
        return
    elseif e.view == "guild" or e.view == "commander" then
        return
    end

    local h = e.leader
    r.cost = h.career.skills[25] + surcharge[1 + math.clamp(e.casts, 0, 10)]
    if e.view == "price" or G.enabled("remagic") then return end

    local strength = Magic.strength(h, e.officer, e.power.mana, e.power.maximum, e.week, e.area, e.boosted)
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
                else A.percent(plain, Magic.share(h, id, e.power, upgrade)) - plain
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
            local info = lessonInfo(e, id)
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

return table.freeze({open = open})
