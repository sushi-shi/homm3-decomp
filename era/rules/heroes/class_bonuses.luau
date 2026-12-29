--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local A = require("./class_traits")
local D = require("./class_adventure")
local M = require("./class_machines")
local P = require("./class_panels")
local Magic = require("./class_magic")
local Hits = require("./class_spell_hits")

local function subjects(): {string}
    local text = T.advanced_classes.bonuses
    local commander = text.commander()
    return {
        "Exit", text.magic(), text.battleRecord(), text.skills(), commander, text.overview(), text.equipment(),
        text.career(), commander, commander, text.commanderSpell(), text.goldEarned(), commander,
    }
end

local function officerAbility(e: E.BonusTable, path: number): string
    local inherited = e.side.officer.inherited
    local ability = A.abilities[path]
    if inherited > 0 and inherited < 29 then ability ..= "\n" .. A.abilities[inherited] end
    if e.spell ~= "" then ability ..= "\n" .. e.spell end
    return ability
end

local function classReport(e: E.BonusTable, r: E.BonusTableResult, path: number)
    local text, o = T.advanced_classes.bonuses, e.side.officer
    if path == 0 then
        r.plain = true
        r.more = text.earnClass()
        return
    end
    r.text[1] = officerAbility(e, path)
    r.text[2] = A.officerNumbers(o.traits, 0)
    r.text[3] = A.officerNumbers(o.traits, 4)
    r.text[4] = A.officerNames[path]
    r.text[5] = text.credits({credits = o.kills, maximum = o.maximum})
    if path == 17 then
        local goods = {}
        for i = 0, #e.goods - 1 do table.insert(goods, tostring(e.goods[i])) end
        r.more = text.collected({goods = table.concat(goods, " ")})
    end
end

local function magicReport(e: E.BonusTable): string
    local s, text = e.side, T.advanced_classes.bonuses
    local h, o = s.leader, s.officer
    local learn = Magic.potential(h)
    local crit = Magic.critical(h, nil, o, e.week, false)
    local strength = Magic.strength(h, o, s.mana, s.maximum, e.week, e.area, e.boosted)
    local result = text.magicReport({
        strength = strength,
        damage = Magic.share(h, 0, e.power, 0) + A.rankValue(C.skill.sorcery, h.career.skills[C.skill.sorcery]),
        criticalChance = crit.chance, criticalDamage = crit.power, piercing = Magic.piercing(h),
    })
    if A.enabled(A.SpellTrainer) then
        result ..= "\n" .. text.training({quota = learn.quota, chance = learn.probability})
    end
    return result
end

local function gearReport(e: E.BonusTable, efficiency: number): string
    local text, h = T.advanced_classes.bonuses, e.side.leader
    local hp = M.healing(h, e.plan, if e.commanded then e.side.officer else nil)
    local result = text.healing({low = hp // 2, high = hp, remaining = e.capacity})
    if h.worn[C.item.ballista] and h.career.skills[C.skill.artillery] > 0 then
        local shot = Magic.volley(h, efficiency, e.specialtyKind, e.specialtySubject)
        result ..= "\n" .. text.ballista({low = shot.low, high = shot.high})
    end
    if h.career.skills[C.skill.eagleEye] > 0 then
        local ray = Magic.ray(h)
        result ..= "\n" .. text.artillery({base = ray.base, multiplier = ray.multiplier})
    end
    for _, set in ipairs(A.collections) do
        local count = A.count(set, h.worn)
        if count >= 2 then
            result ..= "\n" .. set.name .. " " .. tostring(count) .. "/" .. tostring(#set.items)
        end
    end
    return result
end

local function careerReport(h: E.Adventurer): string
    local text = T.advanced_classes.bonuses
    local critical = Magic.physicalCritical(h)
    local result = text.careerReport({
        career = A.title(h.career.path, h.career.level),
        criticalChance = critical.chance, criticalDamage = critical.power,
    })
    if h.career.path == A.Explorer and h.career.level == 5 then
        local growth = G.measure("growth", 100, {rank = D.growthRank(h)})
        result ..= "\n" .. text.weeklyGrowth({growth = growth})
    end
    return result
end

local function commanderReport(e: E.BonusTable): string
    local h, o = e.side.leader, e.side.officer
    local text = T.advanced_classes.bonuses
    local result = text.commanderReport({level = o.level, credits = o.kills, maximum = o.maximum})
    for i = 0, 8 do
        if A.passive(o, i) then result ..= "\n" .. A.passives[i] end
    end
    if o.spell >= 15 and o.spell <= 26 then
        local upgrade = if A.enabled(A.SpellTrainer) then e.upgrade[o.spell] else 0
        local multiplier = Magic.share(h, o.spell, e.power, upgrade)
        local attack = Hits.commanderDamage(h, o, e.side.mana, multiplier, o.spell, -1, nil, false)
        result ..= "\n" .. text.spellCost({damage = attack.damage, mana = attack.cost})
    end
    return result
end

local function bonusTable(e: E.BonusTable, r: E.BonusTableResult)
    local text = T.advanced_classes.bonuses
    local h, o = e.side.leader, e.side.officer
    local path = if o.path >= 0 and o.path <= 29 then o.path else 0
    if e.part == "spell" then
        r.text[10] = officerAbility(e, path)
        return
    elseif e.part == "ability" then
        if o.faction >= 0 and o.faction < 9 then r.text[1] = A.passives[o.faction] end
        for i = 0, 8 do
            if bit32.band(o.second, bit32.lshift(1, i)) ~= 0 then r.text[2] = A.passives[i] end
        end
        r.text[3] = e.spell
        return
    elseif e.part == "class" then
        classReport(e, r, path)
        return
    end

    for i, subject in ipairs(subjects()) do r.hint[i - 1] = subject end
    r.text[1] = magicReport(e)
    r.text[2] = text.battleReport({
        victories = e.battles, heroes = e.heroes, chambers = e.chambers,
        weaponDamage = e.weapons, spellDamage = e.spells, minutes = e.minutes,
    })
    local machine = M.output(h, e.plan)
    r.text[3] = text.skillReport({
        necromancy = e.necromancy, scouting = e.limit, efficiency = machine.efficiency, shots = machine.shots,
    })
    r.text[5] = text.title({hero = e.side.name})
    r.text[6] = gearReport(e, machine.efficiency)
    r.text[7] = careerReport(h)
    r.text[11] = text.incomeReport({
        scouting = e.found[0], estates = e.found[1], brute = e.found[2], treatment = e.found[3], goblin = e.found[4],
    })
    if not e.commanded then
        r.text[4] = text.noCommander()
        return
    end
    r.text[4] = commanderReport(e)
    r.text[8] = A.officerNumbers(o.traits, 0)
    r.text[9] = A.officerNumbers(o.traits, 4)
    r.text[10] = officerAbility(e, path)
    r.text[12] = A.officerNames[path]
end

local function bonusPage(e: E.Window, r: E.WindowResult)
    if e.action ~= "open" then return end
    local titles = subjects()
    if e.subject < 0 or e.subject >= #titles then return end
    local text = T.advanced_classes.bonuses
    P.write(r, 10, titles[e.subject + 1])
    if e.subject == 1 then
        P.write(r, 11, text.strengthHelp())
        P.write(r, 12, text.damageHelp())
        P.write(r, 13, text.piercingHelp())
        P.write(r, 14, text.trainingHelp())
    elseif e.subject == 2 then
        P.write(r, 11, text.recordHelp())
        P.write(r, 12, text.timeHelp())
    elseif e.subject == 3 then
        P.write(r, 11, text.efficiencyHelp())
        P.write(r, 12, text.machinesHelp())
    elseif e.subject == 6 then
        P.write(r, 11, text.artilleryHelp())
        P.write(r, 12, text.setsHelp())
    elseif e.subject == 7 then
        P.write(r, 11, text.criticalHelp())
        P.write(r, 12, text.growthHelp())
    elseif e.subject == 11 then
        P.write(r, 11, text.incomeHelp())
    end
end

return table.freeze({bonusTable = bonusTable, bonusPage = bonusPage})
