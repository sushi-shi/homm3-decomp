--!strict
-- The table of a hero's bonuses and the windows behind its fields.
--
--   +-------------------------------------------+
--   | [pic]         Bonus Table                 |
--   | Magic        Skills        Income         |
--   | Class bonus  Commander     Battle stats   |
--   | Artifacts    class  class                 |
--   |              ability               [ OK ] |
--   +-------------------------------------------+
local E = require("../api/events")
local G = require("../api/game")
local State = require("../api/state")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local A = require("./class_traits")
local Careers = require("./careers")
local D = require("./class_adventure")
local Facts = require("./class_facts")
local M = require("./class_machines")
local Layout = require("./career_layouts")
local Roles = require("./career_officer_roles")
local Magic = require("./class_magic")
local Hits = require("./class_spell_hits")
local Spells = require("./officer_spells")
local Records = require("./class_records")
local HeroSpells = require("./hero_spells")
local game, ui = W.game, W.ui
local maxStock = 2147483647

-- The fields of the table and its other items. The titles of `subjects` have
-- the same order, one place later.
export type Control = number
local control = table.freeze({
    magic = 1, battleRecord = 2, skills = 3, commander = 4, name = 5, equipment = 6, career = 7,
    firstTraits = 8, lastTraits = 9, officerAbility = 10, income = 11, class = 12, portrait = 20, line = 30,
})

-- The first text of each small window that explains a field.
local firstText = table.freeze({officerClass = 1, passives = 10, bonusHelp = 10})

-- Some places in the list of `subjects`.
local title = table.freeze({exit = 1, officerSpell = 11, line = 13})

-- The bit of `Records.passive.tentHealing` among the further passives of an officer.
local tentHealingBit = 2

-- The minutes of all turns of a person.
local minutes, since = State.player("careers.minutes"), State.player("careers.turnBegan")

-- Everything that the texts ask for. The officer counts with its hero, also
-- a second passive without anybody on the field.
type View = {hero: W.Hero, leader: Records.Adventurer, plan: Records.Engineering, officer: Records.Officer?, commanded: boolean, power: Records.SpellPower}
local function view(hero: W.Hero): View
    local officer = Facts.officer(hero)
    return {
        hero = hero, leader = Facts.leader(hero), plan = Facts.plan(hero), officer = officer,
        commanded = officer ~= nil and (Facts.standing(hero) or bit32.btest(officer.second, tentHealingBit)),
        power = Facts.power(hero),
    }
end

local function subjects(): {string}
    local text = T.advanced_classes.bonuses
    local commander = text.commander()
    return {
        "Exit", text.magic(), text.battleRecord(), text.skills(), commander, text.overview(), text.equipment(),
        text.career(), commander, commander, text.commanderSpell(), text.goldEarned(), commander,
    }
end

local function pathOf(o: Records.Officer): Records.Role
    return if o.path >= 0 and o.path <= Records.role.ancient then o.path else 0
end

local function officerAbility(o: Records.Officer): string
    local ability = A.abilities[pathOf(o)]
    if Roles.inherits(o) then ability ..= "\n" .. A.abilities[o.inherited] end
    local spell = game:spell(o.spell)
    if spell then ability ..= "\n" .. spell.name end
    return ability
end

local function classReport(hero: W.Hero, o: Records.Officer)
    local text, path = T.advanced_classes.bonuses, pathOf(o)
    if path == 0 then
        ui:popup(text.earnClass())
        return
    end
    Layout.popup("com_class.txt", Layout.dialog.officerClass, firstText.officerClass, {
        officerAbility(o), A.officerNumbers(o.traits, Records.trait.attack),
        A.officerNumbers(o.traits, Records.trait.speed), A.officerNames[path],
        text.credits({credits = o.kills, maximum = o.maximum}),
    })
    local owner = hero.owner
    if path ~= Records.role.prospector or not owner then return end
    local amounts: {string} = {}
    for i = 0, C.resource.gold do table.insert(amounts, tostring(Careers.goods(i):get(owner))) end
    ui:popup(text.collected({goods = table.concat(amounts, " ")}))
end

local function magicReport(e: View): string
    local text, h, o = T.advanced_classes.bonuses, e.leader, e.officer or Facts.nobody
    local learn = Magic.potential(h)
    local crit = Magic.critical(h, nil, o, game.magicWeek, false)
    local strength = Magic.strength(h, o, e.hero.mana, e.hero.maxMana, game.magicWeek, game.size, false)
    local result = text.magicReport({
        strength = strength,
        -- bare number: 0 asks for what every spell gets
        damage = Magic.share(h, 0, e.power, 0) + A.rankValue(C.skill.sorcery, h.career.skills[C.skill.sorcery]),
        criticalChance = crit.chance, criticalDamage = crit.power, piercing = Magic.piercing(h),
    })
    if A.enabled(A.choice.spellTrainer) then
        result ..= "\n" .. text.training({quota = learn.quota, chance = learn.probability})
    end
    return result
end

local function gearReport(e: View, efficiency: number): string
    local text, h = T.advanced_classes.bonuses, e.leader
    local hp = M.healing(h, e.plan, if e.commanded then e.officer else nil)
    local result = text.healing({low = hp // 2, high = hp, remaining = Careers.one("tentCapacity"):get(e.hero)})
    if h.worn[C.item.ballista] and h.career.skills[C.skill.battlefieldBallistics] > 0 then
        local shot = Magic.volley(h, efficiency, e.hero.specialty, e.hero.specialtySubject)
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

local function careerReport(h: Records.Adventurer): string
    local text = T.advanced_classes.bonuses
    local critical = Magic.physicalCritical(h)
    local result = text.careerReport({
        career = A.title(h.career.path, h.career.level),
        criticalChance = critical.chance, criticalDamage = critical.power,
    })
    if h.career.path == A.path.explorer and h.career.level == C.mastery.grandmaster then
        local growth = G.measure("growth", 100, {rank = D.growthRank(h)})
        result ..= "\n" .. text.weeklyGrowth({growth = growth})
    end
    return result
end

local function commanderReport(e: View, o: Records.Officer): string
    local h, text = e.leader, T.advanced_classes.bonuses
    local result = text.commanderReport({level = o.level, credits = o.kills, maximum = o.maximum})
    for i = 0, 8 do
        if A.passive(o, i) then result ..= "\n" .. A.passives[i] end
    end
    if HeroSpells.strike(o.spell) then
        local upgrade = if A.enabled(A.choice.spellTrainer) then math.clamp(Careers.mastery(o.spell):get(e.hero), 0, 1000) else 0
        local multiplier = Magic.share(h, o.spell, e.power, upgrade)
        local attack = Hits.commanderDamage(h, o, e.hero.mana, multiplier, o.spell, C.creature.none, nil, false)
        result ..= "\n" .. text.spellCost({damage = attack.damage, mana = attack.cost})
    end
    return result
end

-- The texts of the fields by their numbers in the window.
local function fields(hero: W.Hero): {[Control]: string}
    local text, e = T.advanced_classes.bonuses, view(hero)
    local function kept(name: string): number return Careers.one(name):get(hero) end
    local owner, machine = hero.owner, M.output(e.leader, e.plan)
    local o = if e.commanded then e.officer else nil
    return {
        magicReport(e),
        text.battleReport({
            victories = kept("battlesWon"), heroes = kept("heroesDefeated"), chambers = kept("chambersTaken"),
            weaponDamage = kept("weaponDamage"), spellDamage = kept("spellDamage"),
            minutes = if owner then minutes:get(owner) else 0,
        }),
        text.skillReport({
            necromancy = hero.necromancy, scouting = Careers.scoutLimit:get(hero), efficiency = machine.efficiency,
            shots = machine.shots,
        }),
        if o then commanderReport(e, o) else text.noCommander(),
        text.title({hero = hero.name}),
        gearReport(e, machine.efficiency),
        careerReport(e.leader),
        if o then A.officerNumbers(o.traits, Records.trait.attack) else "",
        if o then A.officerNumbers(o.traits, Records.trait.speed) else "",
        if o then officerAbility(o) else "",
        text.incomeReport({
            scouting = Careers.scoutingGold:get(hero), estates = kept("estateGold"), brute = kept("bruteGold"),
            treatment = kept("treatmentGold"), goblin = kept("goblinGold"),
        }),
        if o then A.officerNames[pathOf(o)] else "",
    }
end

-- What the right button explains of a field.
local function explain(field: Control)
    local text = T.advanced_classes.bonuses
    local help: {[Control]: {string}} = {
        [control.magic] = {text.strengthHelp(), text.damageHelp(), text.piercingHelp(), text.trainingHelp()},
        [control.battleRecord] = {text.recordHelp(), text.timeHelp()},
        [control.skills] = {text.efficiencyHelp(), text.machinesHelp()},
        [control.equipment] = {text.artilleryHelp(), text.setsHelp()},
        [control.career] = {text.criticalHelp(), text.growthHelp()},
        [control.income] = {text.incomeHelp()},
    }
    local rows = {subjects()[field + 1]}
    for _, row in ipairs(help[field] or {}) do table.insert(rows, row) end
    Layout.popup("bonusinfo2.txt", Layout.dialog.bonusHelp, firstText.bonusHelp, rows)
end

-- The passives of an officer and its spell.
local function ability(o: Records.Officer)
    local second = ""
    for i = 0, 8 do
        if bit32.btest(o.second, bit32.lshift(1, i)) then second = A.passives[i] end
    end
    local spell = game:spell(o.spell)
    Layout.popup("bonusinfo.txt", Layout.dialog.passives, firstText.passives, {
        A.passives[o.faction], second, if spell then spell.name else ""
    })
end

local commander, class, portrait, line, okay = control.commander,
    {control.firstTraits, control.lastTraits, control.officerAbility, control.class},
    control.portrait, control.line, C.control.ok
local function illustrated(hero: W.Hero, window: W.Window)
    local titles, numbers = subjects(), {okay}
    for i = control.magic, control.class do
        Layout.hint(window, i, titles[i + 1])
        table.insert(numbers, i)
    end
    Layout.picture(window, portrait, hero.portrait)
    Layout.hint(window, portrait, hero.name)
    Layout.hint(window, line, titles[title.line])
    Layout.hint(window, okay, titles[title.exit])
    Layout.open(window, numbers)
    while true do
        for i, words in ipairs(fields(hero)) do Layout.text(window, i, words) end
        local number, right = Layout.click(window, numbers)
        if not number or number == okay then return end
        local o = Facts.officer(hero)
        if table.find(class, number) then
            if not right then Spells.study(hero) elseif o then classReport(hero, o) end
        elseif number == commander then
            if right and o then ability(o) end
        elseif number > 0 and number < control.class and number ~= control.name then
            explain(number)
        end
    end
end

-- Without the pictures of the mod a list serves.
local function listed(hero: W.Hero)
    local shown: {Control}, titles = {
        control.magic, control.battleRecord, control.skills, control.equipment, control.career, control.income,
        control.commander
    }, subjects()
    while true do
        local texts, rows = fields(hero), {} :: {string}
        for _, field in ipairs(shown) do table.insert(rows, titles[field + 1]) end
        if texts[control.class] ~= "" then table.insert(rows, titles[title.officerSpell]) end
        local row = ui:pick(texts[control.name], rows)
        if not row then return end
        if row > #shown then
            if not Spells.study(hero) then ui:message(texts[control.officerAbility]) end
        else
            ui:message(texts[shown[row]])
        end
    end
end

local function open(hero: W.Hero): boolean
    local window = ui:layout("acmlist.txt", Layout.dialog.bonuses, false)
    if window then
        illustrated(hero, window)
        window:close()
    else
        listed(hero)
    end
    return true
end

-- Ctrl and a click on a hero beside the battlefield.
local function general(e: E.Clicked, r: E.ClickedResult)
    if e.ctrl and e.hero and e.hero.owner then r.handled = open(e.hero) end
end

-- The time of a person's turns. One that took an hour or more was left alone.
local function now(): number?
    local clock = ui.clock or ""
    local hours, more = tonumber(string.sub(clock, 1, 2)), tonumber(string.sub(clock, 4, 5))
    return if hours and more then 60 * hours + more else nil
end

local function began(e: E.TurnStarted, _: E.TurnStartedResult)
    local player = e.player
    local minute = if player and player.present then now() else nil
    if player and minute then since:set(player, minute + 1) end
end

local function ended(e: E.TurnEnded, _: E.TurnEndedResult)
    local player = e.player
    if not player then return end
    local start, minute = since:get(player), now()
    if start == 0 or not minute then return end
    since:set(player, 0)
    local spent = (minute - start + 1 + 1440) % 1440
    if spent < 60 then minutes:set(player, math.min(maxStock, minutes:get(player) + spent)) end
end

return table.freeze({open = open, general = general, began = began, ended = ended})
