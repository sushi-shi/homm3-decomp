--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local A = require("./career_basics")
local Gear = require("./career_gear")
local Roles = require("./career_officer_roles")
local W = require("../api/world")
local Careers = require("./careers")
local Commanders = require("./commanders")
local Numbers = require("./commander_numbers")
local State = require("../api/state")
local spells = require("./class_influences").spell

local specialists: {[number]: {number}} = {
    [4] = {0, -20, 10, -10, 0, 10, 10},
    [36] = {10, 0, -10, -20, 0, 10, 10},
    [105] = {10, 10, -10, -10, 0, 0, 10},
    [128] = {-10, -10, 10, 10, 0, 10, 0},
}
local fireMageCredits = 125
local weakerTraits = {2, 3, 5, 6}
local regalia = {Gear.sets.Soldier, Gear.sets.Magus, Gear.sets.Traveler}

-- What the class of an officer makes of the Commander. "leader" is the hero,
-- "ancient" what an Ancient trained, "inherited" the class before that one,
-- "pendant" the battles with a Pendant of Sorcery, "selected" the spell the
-- player chose, -1 for that of the faction, and "opals" the Opals of Magic.
type Leader = {read commander: number, read kills: number, read hero: number, read level: number, read worn: {boolean}}
type Career = {
    read leader: Leader, read npc: E.Commander, read ancient: {number}, read inherited: number,
    read pendant: number, read selected: number,
}
type Profile = {
    maximum: number, master: boolean, traits: {number}, constant: number, dwarf: number, golem: number, spell: number,
}

-- Rebuild the live percentages from the career and confirmed stack credits.
local function measure(e: Career, opals: number, r: Profile)
    local h, npc = e.leader, e.npc
    local path, level = h.commander, npc.level + 1
    r.spell = if Roles.canStudy(path, e.selected) then e.selected else Roles.factionSpell[npc.faction]
    r.maximum = Roles.creditCap(h, npc)
    r.master = h.kills > (if path == 29 then 100 else (3 * level + 17) // 2)
    local values = Roles.traits(path, h.kills, level, r.master)
    local all = 0
    if path == 29 then
        for i = 0, 7 do values[i] += e.ancient[i] end
        if e.inherited == 5 then values[6] += 20 end
    elseif r.master and A.oneOf(path, {18, 19, 28}) then
        all = 20
    end
    local opal = 5 * math.clamp(opals, 0, 10000)
    values[5] += opal
    values[6] += opal
    local change = specialists[h.hero]
    if change then
        for i, n in ipairs(change) do values[i - 1] += n end
        values[8] += h.level // 20 + 1
    end
    if A.enabled(A.WeakOfficers) then
        for _, i in ipairs(weakerTraits) do values[i] -= 25 end
    end
    if h.worn[151] then
        values[5] += 25
        values[6] += 25
    end
    for _, id in ipairs({155, 153, 161, 163, 166, 54}) do
        if h.worn[id] then all += 10 end
    end
    if h.worn[50] then all += 15 end
    for _, set in ipairs(regalia) do
        if Gear.count(set, h.worn) >= 2 then all += 10 end
    end
    for i = 0, #npc.equipment - 1 do
        local id = npc.equipment[i]
        if id == 150 then
            values[5] += 15 + e.pendant // 2
        elseif A.oneOf(id, {152, 153, 155}) then
            all += 10
        end
    end
    if path ~= 12 and bit32.btest(npc.abilities, bit32.lshift(1, 9)) then
        values[0] -= 15
        values[2] -= 15
    end
    if Roles.shoots(path) and bit32.btest(npc.abilities, bit32.lshift(1, 4)) then values[2] += 10 end
    for i = 0, 7 do
        local n = values[i] + all
        if i == 6 and path == 25 then n = n // 2 end
        local minimum = if i == 4 or i == 7 then 0 else 1
        r.traits[i] = math.clamp(n, minimum, 50000)
    end
    r.constant = values[8]
    r.dwarf = values[9]
    r.golem = values[10]
end

local function career(e: E.OfficerCareer, r: E.OfficerCareerResult)
    local hero = W.game:hero(e.leader.hero)
    measure(e, if hero then Careers.opals:get(hero) else 0, r)
end

local function equipped(hero: W.Hero): {boolean}
    local worn: {boolean} = {}
    for id = 0, 170 do worn[id] = false end
    for _, piece in ipairs(hero.worn) do
        if piece.artifact >= 0 then worn[piece.artifact] = true end
    end
    return worn
end

-- The officer that a Commander is in the class system.
local function profile(hero: W.Hero, c: Commanders.Commander): E.Officer
    local npc = table.clone(c)
    npc.abilities = bit32.bor(npc.abilities, Commanders.gifts(hero))
    local path, kills = Careers.officer:get(hero), Careers.credits:get(hero)
    local ancient: {number} = {}
    for i = 0, 7 do ancient[i] = math.clamp(Careers.ancient[i]:get(hero), 0, 50000) end
    local chosen = Careers.officerSpell:get(hero)
    local bought = chosen > 0 and chosen <= 70 and Careers.officerBook[chosen - 1]:on(hero)
    local inherited = Careers.former:get(hero)
    local r: Profile = {
        maximum = 0, master = false, traits = {[0] = 0, 0, 0, 0, 0, 0, 0, 0}, constant = 0, dwarf = 0, golem = 0, spell = 0,
    }
    measure({
        leader = {commander = path, kills = kills, hero = hero.id, level = hero.level, worn = equipped(hero)},
        npc = npc, ancient = ancient, inherited = inherited, pendant = Careers.gearWins[4]:get(hero),
        selected = if bought then chosen - 1 else -1,
    }, Careers.opals:get(hero), r)
    return {
        path = path, kills = kills, maximum = r.maximum, master = r.master, level = c.level + 1, magic = c.skills[4],
        faction = c.faction, traits = r.traits, constant = r.constant, dwarf = r.dwarf, golem = r.golem,
        inherited = inherited, second = bit32.band(Careers.second:get(hero), 511), total = Careers.ancientTotal:get(hero),
        spell = r.spell, hero = hero.id, experienceLevel = hero.level, reserve = false,
    }
end

local function growth(e: E.OfficerGrowth, r: E.OfficerGrowthResult)
    if e.kind == "wear" then
        -- Each item keeps its wins across owners of the commander's slot.
        for i = 0, #e.equipment - 1 do
            local id = e.equipment[i]
            if id >= C.item.axeOfSmashing and id <= C.item.slavasRingOfPower then
                r.battles[i] = math.min(10000, e.wins[i] // 2)
            end
        end
        return
    end
    r.path = e.path
    r.kills = e.kills
    r.gain = -1
    if e.kind == "kill" or e.kind == "burst" or e.kind == "cast" then
        -- Fire lessons bypass the four ordinary credits and also apply
        -- to an Ancient who inherited the Fire Mage's attack.
        local burst = e.kind == "burst"
        if burst then
            if e.path ~= 9 and e.inherited ~= 9 then return end
        elseif not e.human then
            return
        end
        local credits = if burst then 0 else e.credits
        if credits >= 4 then return end
        if e.kills < e.maximum then
            r.counted = not burst
            r.sound = "MAGCHDRN.wav"
            r.kills += 1
            if e.path == 29 then
                r.gain = G.roll(0, 7)
                r.amount = if e.kills > 100 then 4 else 2
            end
        end
        -- A canceled promotion becomes available again in the next battle.
        if credits == 0 and e.path == 0 and r.kills > 0 then
            r.step = "first"
        elseif e.path >= 1 and e.path <= 9 and r.kills >= 30 and (credits == 0 or r.kills == 30)
            and (e.path ~= 9 or bit32.btest(e.unlock, 2)) then
            r.step = "promotion"
        end
    elseif e.step == "first" and e.answer >= 1 and e.answer <= 9
        and (e.answer ~= 9 or bit32.btest(e.unlock, 1)) then
        r.path = e.answer
    elseif e.step == "promotion" and Roles.promotionFrom(e.path, e.answer, e.unlock) then
        r.path = e.answer
        r.kills = 0
        r.inherit = r.path == 29
        if r.path == 25 then r.step = "passive" end
    end
end

local firstClasses = {1, 2, 3, 6, 7, 8, 9}
local function lesson(e: E.HeroLevel, r: E.OfficerLessonResult)
    if e.human or e.officer.status == "absent" or e.level < 6 or e.level > 50 then return end
    local old = e.leader.commander
    r.train = true
    r.path = old
    if old == 0 then
        r.path = firstClasses[1 + G.roll(0, 6)]
    elseif old < 10 and e.level >= 20 and e.leader.kills >= 30 and A.chance(50) then
        local choices: {boolean} = {}
        for id = 11, 29 do choices[id] = Roles.promotionFrom(old, id, 2) end
        r.path = A.weighted(choices, 30)
        r.inherit = r.path == 29
        if r.path == 25 then
            r.second = bit32.lshift(1, (e.officer.faction + 1) % 9)
        end
        return
    end
    local gain = if old ~= 0 then G.roll(1, 6) else 0
    local cap = Roles.creditCap(e.leader, e.officer)
    r.retained = math.min(e.leader.kills, cap)
    r.earned = math.min(gain, cap - r.retained)
end

local function menu(e: E.OfficerMenu, r: E.OfficerMenuResult)
    local text = T.advanced_classes.officers
    local function locked(path: number): boolean
        return (path == 9 and not bit32.btest(e.unlock, 1)) or (path == 29 and not bit32.btest(e.unlock, 2))
    end
    local about = e.about
    if about ~= 0 then
        if locked(about) then
            r.page[3] = text.secretClass()
            r.page[0] = if about == 9 then text.earnCredits({credits = fireMageCredits}) else text.solveRiddle()
        else
            local values = Roles.traits(about, 0, 1, false)
            if A.enabled(A.WeakOfficers) then
                for _, i in ipairs(weakerTraits) do values[i] = math.max(1, values[i] - 25) end
            end
            if about == 25 then values[6] = values[6] // 2 end
            r.page[3] = Roles.names[about]
            r.page[0] = Roles.abilities[about]
            r.page[1] = Roles.numbers(values, 0) .. "Resist " .. tostring(values[9]) .. "%"
            r.page[2] = Roles.numbers(values, 4) .. "Protection " .. tostring(values[10]) .. "%"
            if about == 29 then r.page[4] = text.inherit({path = Roles.names[e.path]}) end
        end
        return
    end
    r.confirm = text.acceptClass()
    r.later = text.decideLater()
    r.question = text.classQuestion()
    if e.step == "passive" then
        r.title = text.secondPassive()
        for i = 0, 8 do
            r.names[i + 1] = Roles.passives[i]
            r.offered[i + 1] = i ~= e.faction
        end
        return
    end
    if e.step == "first" then
        r.title = text.firstClass()
        for i = 0, 8 do
            r.places[i].path = i + 1
            r.places[i].picture = i + 1
        end
    else
        r.title = text.promote()
        r.info = text.promotionEffect()
        r.former = Roles.names[e.path]
        -- The two branches of each starting class are next to one another.
        for i = 0, 8 do
            r.bases[i] = i + 1
            for branch = 0, 1 do
                local place = r.places[2 * i + branch]
                place.path = 11 + i + branch * 10
                place.picture = 11 + 2 * i + branch
            end
        end
    end
    for i = 1, 29 do
        if Roles.names[i] == "" then continue end
        local hidden = locked(i)
        r.names[i] = if hidden then text.secretClass() else Roles.names[i]
        r.hints[i] = if hidden then text.locked() else Roles.abilities[i]
        r.offered[i] = if e.step == "first" then i <= 9 and not hidden else Roles.promotionFrom(e.path, i, e.unlock)
    end
end

local order = {44, 46, 42, 40, 45, 43, 41, 47, 48}
local function enter(e: E.AdventureEnter, r: E.AdventureEnterResult)
    if not e.classes then return end
    if e.visit.human and e.visit.object == C.object.obelisk and not bit32.btest(e.unlock, 2) then
        local n = e.obelisk + 1
        if n >= 1 and n <= #order then
            r.text = T.advanced_classes.officers.ancientClue({choice = n, path = Roles.names[order[n] - 39]})
        end
    end
end

-- Every look at an Opal of Magic counts, also one that a fallen officer
-- cannot use and leaves behind.
local function opal(e: E.Visiting, _: E.VisitingResult)
    local hero, object = assert(e.hero), assert(e.object)
    if object.kind ~= C.object.treasureChest or object.subtype ~= 7 or not Commanders.of(hero) then return end
    Careers.opals:set(hero, math.min(10000, Careers.opals:get(hero) + 1))
end

local function secret(e: E.OfficerSecret, r: E.OfficerSecretResult)
    local text = T.advanced_classes.officers
    r.unlock = e.unlock
    r.progress = e.progress
    if e.kind == "kills" and e.number >= fireMageCredits and not bit32.btest(e.unlock, 1) then
        r.unlock = bit32.bor(e.unlock, 1)
        r.message = text.classUnlocked({path = Roles.names[9]})
    elseif e.kind == "click" and (e.number < 40 or e.number > 48) then
        r.progress = 0
    elseif e.kind == "click" and not bit32.btest(e.unlock, 2) then
        if e.progress >= #order or e.number ~= order[e.progress + 1] then
            r.progress = 0
            return
        end
        r.progress += 1
        if r.progress == #order then
            r.unlock = bit32.bor(e.unlock, 2)
            r.message = text.classUnlocked({path = Roles.names[29]})
        end
    end
    if r.unlock ~= e.unlock then
        r.sound = "ULTIMATEARTIFACT.wav"
        r.picture = true
        r.unit = C.creature.faerieDragon
    end
end

-- The numbers of the sheet with the percentages of the class.
local function sheet(o: E.Officer, npc: Commanders.Commander, attack: number, defense: number, resistance: number,
    r: Numbers.Numbers)
    local v = o.traits
    r.spell = o.spell
    r.attack = A.amount((r.attack + attack) * v[0] // 100 - attack, 1000)
    r.defense = A.amount((r.defense + defense) * v[1] // 100 - defense, 1000)
    r.hp = math.clamp(A.percent(r.hp, v[3]), 1, 1000000)
    r.high = math.min(1000000, A.percent(r.high, v[2]))
    r.low = if bit32.btest(npc.abilities, 4) then r.high else r.high // 2
    r.speed = math.clamp(A.percent(r.speed, v[4]) + o.constant, 1, 99)
    r.resistance = Roles.protection(o, resistance)
end

-- What the class changes before the creature is put on the field. The
-- percentages follow once for the complete stack.
local function deployed(o: E.Officer, r: Numbers.Numbers)
    r.spell = o.spell
    if o.faction == 7 then r.share = 50 end
    r.closeShot = o.path == 12 and o.master
end

-- The class that the powers of the stack belong to, plus one, and whether it
-- was mastered. A promotion in the middle of a battle changes them.
local fittedPath, fittedMaster = State.stack("officer.path"), State.stack("officer.master")
local function fit(stack: W.Stack, o: E.Officer)
    local old, master = fittedPath:get(stack) - 1, fittedMaster:on(stack)
    if old == o.path and master == o.master then return end
    fittedPath:set(stack, o.path + 1)
    fittedMaster:mark(stack, o.master)
    stack:mark(C.trait.closeShot, o.path == 12 and o.master)
    if stack.spell >= 0 then stack.spell = o.spell end
    if o.path == 21 and o.master then
        stack:affect(spells.bless, 1000, 3)
        stack:affect(spells.prayer, 1000, 3)
    elseif o.path == 11 and old ~= o.path then
        stack:affect(spells.slayer, 1000, 3)
    end
end

local function promoted(e: E.StackTurn, _: E.StackTurnResult)
    for side = 0, 1 do
        local hero, stack = e.battle:hero(side), Commanders.stack(e.battle, side)
        local c = Commanders.of(hero)
        if hero and c and stack and stack.alive then fit(stack, profile(hero, c)) end
    end
end

local function aura(e: E.OfficerAura, r: E.OfficerAuraResult)
    local o = e.officer
    if o.path ~= 6 and not e.worn[C.item.helmOfImmortality] and o.inherited ~= 6 then return end
    r.active = true
    r.strength = math.min(1000, 4 * o.traits[7] // 100)
    r.speed = 2 * o.traits[7] // 100
    r.radius = if o.path == 6 and o.master then 3 else 2
    if e.first then
        r.effect = 20
        r.delay = 100
    end
end

local healing = {[0] = 85, 100, 150, 200, 250, 350}
local function spell(e: E.OfficerSpell, r: E.OfficerSpellResult)
    if e.phase == "automatic" then
        if e.quick or e.automatic then r.remaining = 0 end
        return
    end
    local o = e.officer
    local id, power = e.casting, o.traits[5]
    r.rank = 2
    r.effect = Roles.spellEffect(id, power)
    r.scaled = r.effect ~= 0
    r.flat = A.oneOf(id, {38, 39, 60})
    if e.target then
        r.charge = (o.faction == 1 and id == 27) or (o.faction == 6 and id == 43)
        if o.faction == 4 then
            r.heal = A.percent(healing[o.magic], power)
        elseif o.faction == 7 then
            local haste = r.haste
            for _, limit in ipairs({125, 175, 250, 350, 500}) do
                if power >= limit then haste += 1 end
            end
            r.haste = math.min(1000, haste)
        end
    end
    if o.faction == 8 then
        local level = o.level
        local factor = if level >= 55 then 25 elseif level >= 50 then 20 elseif level >= 30 then 10 else 5
        local hp = A.percent((30 + factor * level) * o.magic, power)
        if o.hero == C.hero.alamar or o.hero == C.hero.thunar then hp = A.percent(hp, 3 * level + 122) end
        if e.worn[C.item.monstersPower] then hp += 1000 end
        r.summon = C.creature.airElemental
        r.speed = 7
        r.mark = 69
        r.turns = 99
        r.markRank = 3
        r.summonedHP = math.clamp(hp, 1, 1000000)
        r.low = math.clamp((level + 2) * o.magic * power // 150, 1, 1000000)
        r.high = math.clamp((level + 8) * o.magic * power // 100, 1, 1000000)
    end
end

local function book(study: E.CommanderStudy, result: E.CommanderBook)
    local school = Roles.schools[study.path]
    if not school then return end
    result.available = true
    result.initial = Roles.factionSpell[study.faction]
    local text = T.advanced_classes.officers
    result.title = text.chooseSpell()
    result.confirm = text.confirmSpell()
    result.selected = text.selectedSpell()
    result.known = text.knownSpell()
    result.previous = text.previousSpells()
    result.more = text.moreSpells()
    result.done = text.done()
    for i, id in ipairs(school) do result.spells[i - 1] = id end
end

local costs = {5, 10, 20, 30, 50}
local function study(e: E.HeroCommand, r: E.HeroCommandResult)
    local s = e.study
    if e.view ~= "officer" or not e.interactive or not Roles.canStudy(s.path, s.spell) then return end
    local initial = Roles.factionSpell[s.faction]
    if not s.known and s.spell ~= initial then
        local text = T.advanced_classes.officers
        local level = math.clamp(s.level, 1, 5)
        local credits = costs[level]
        local price = G.measure("cost", 5000, {level = level, low = 1})
        if s.gold < price or s.kills < credits then
            r.action = "notice"
            r.prompt = text.spellRequires({credits = credits, gold = price})
            return
        end
        r.price = price
        r.amount = credits
        if e.phase == "start" then
            r.action = "confirm"
            r.prompt = text.learnSpell({spell = G.name("spell", s.spell), gold = price, credits = credits})
            return
        end
        r.study.sound = "gold"
    end
    r.action = "study"
    r.study.selected = if not s.mark then s.current elseif s.current == s.spell then initial else s.spell
end

return table.freeze({
    enter = enter, opal = opal, profile = profile, sheet = sheet, career = career, growth = growth, lesson = lesson, menu = menu, secret = secret,
    deployed = deployed, fit = fit, promoted = promoted, aura = aura, spell = spell, book = book, study = study,
})
