--!strict
local E = require("../api/events")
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
local Secrets = require("./officer_secrets")
local Records = require("./class_records")
local role, trait, passive, item, talent = Records.role, Records.trait, Records.passive, C.item, Commanders.talent

local specialists: {[C.Hero]: {number}} = {
    [C.hero.lordHaart] = {0, -20, 10, -10, 0, 10, 10},
    [C.hero.torosar] = {10, 0, -10, -20, 0, 10, 10},
    [C.hero.vey] = {10, 10, -10, -10, 0, 0, 10},
    [C.hero.pasis] = {-10, -10, 10, 10, 0, 10, 0},
}
local weakerTraits: {Records.Trait} = {trait.damage, trait.health, trait.spell, trait.passive}
local regalia = {Gear.sets.Soldier, Gear.sets.Magus, Gear.sets.Traveler}

-- What the class of an officer makes of the Commander. "leader" is the hero,
-- "ancient" what an Ancient trained, "inherited" the class before that one,
-- "pendant" the battles with a Pendant of Sorcery, "selected" the spell the
-- player chose, none for that of the faction, and "opals" the Opals of Magic.
type Leader = {
    read commander: Records.Role, read kills: number, read hero: C.Hero, read level: number, read worn: {[C.Item]: boolean},
}
type Career = {
    read leader: Leader, read npc: E.Commander, read ancient: {[Records.Trait]: C.Amount}, read inherited: Records.Role,
    read pendant: number, read selected: C.Spell,
}
type Profile = {
    maximum: number, master: boolean, traits: {[Records.Trait]: C.Amount}, constant: number, dwarf: number,
    golem: number, spell: C.Spell,
}

-- Rebuild the live percentages from the career and confirmed stack credits.
local function measure(e: Career, opals: number, r: Profile)
    local h, npc = e.leader, e.npc
    local path, level = h.commander, npc.level + 1
    r.spell = if Roles.canStudy(path, e.selected) then e.selected else Roles.factionSpell[npc.faction]
    r.maximum = Roles.creditCap(h, npc)
    r.master = h.kills > (if path == role.ancient then 100 else (3 * level + 17) // 2)
    local values = Roles.traits(path, h.kills, level, r.master)
    local all = 0
    if path == role.ancient then
        for i = trait.attack, trait.aura do values[i] += e.ancient[i] end
        if e.inherited == role.supporter then values[trait.passive] += 20 end
    elseif r.master and A.oneOf(path, {role.lich, role.vampire, role.necromant}) then
        all = 20
    end
    local opal = 5 * math.clamp(opals, 0, 10000)
    values[trait.spell] += opal
    values[trait.passive] += opal
    local change = specialists[h.hero]
    if change then
        for i, n in ipairs(change) do values[i - 1] += n end
        values[trait.flatSpeed] += h.level // 20 + 1
    end
    if A.enabled(A.choice.weakOfficers) then
        for _, i in ipairs(weakerTraits) do values[i] -= 25 end
    end
    if h.worn[item.bootsOfHaste] then
        values[trait.spell] += 25
        values[trait.passive] += 25
    end
    for _, id in ipairs({
        item.slavasRingOfPower, item.dragonEyeRing, item.blankHelmet, item.blankShield, item.blankNeckBroach,
        item.amuletOfTheUndertaker
    }) do
        if h.worn[id] then all += 10 end
    end
    if h.worn[item.crestOfValor] then all += 15 end
    for _, set in ipairs(regalia) do
        if Gear.count(set, h.worn) >= 2 then all += 10 end
    end
    for i = 0, #npc.equipment - 1 do
        local id = npc.equipment[i]
        if id == item.pendantOfSorcery then
            values[trait.spell] += 15 + e.pendant // 2
        elseif A.oneOf(id, {item.bowOfSeeking, item.dragonEyeRing, item.slavasRingOfPower}) then
            all += 10
        end
    end
    if path ~= role.sniper and bit32.btest(npc.abilities, bit32.lshift(1, talent.twice)) then
        values[trait.attack] -= 15
        values[trait.damage] -= 15
    end
    if Roles.shoots(path) and bit32.btest(npc.abilities, bit32.lshift(1, talent.shooting)) then
        values[trait.damage] += 10
    end
    for i = trait.attack, trait.aura do
        local n = values[i] + all
        if i == trait.passive and path == role.arcanist then n = n // 2 end
        local minimum = if i == trait.speed or i == trait.aura then 0 else 1
        r.traits[i] = math.clamp(n, minimum, 50000)
    end
    r.constant = values[trait.flatSpeed]
    r.dwarf = values[trait.resistance]
    r.golem = values[trait.protection]
end

local function equipped(hero: W.Hero): {[C.Item]: boolean}
    local worn: {[C.Item]: boolean} = {}
    for id = item.first, item.last do worn[id] = false end
    for _, id in ipairs(hero.outfit) do worn[id] = true end
    return worn
end

-- The Pendant of Sorcery among the artifacts of a Commander, and a second
-- passive of every faction as bits.
local pendant, passives = 4, 511

-- The officer that a Commander is in the class system.
local function profile(hero: W.Hero, c: Commanders.Commander): Records.Officer
    local npc = table.clone(c)
    npc.abilities = bit32.bor(npc.abilities, Commanders.gifts(hero))
    local path, kills = Careers.officer:get(hero), Careers.credits:get(hero)
    local ancient: {[Records.Trait]: C.Amount} = {}
    for i = trait.attack, trait.aura do
        ancient[i] = math.clamp(Careers.ancient[i]:get(hero), 0, 50000)
    end
    local chosen = Careers.officerSpell:get(hero)
    local bought = chosen > C.saved.none and chosen <= 70 and Careers.officerBook[chosen - 1]:on(hero)
    local inherited = Careers.former:get(hero)
    local r: Profile = {
        -- bare number: fillers, measure writes all percentages first
        maximum = 0, master = false, traits = {[trait.attack] = 0, 0, 0, 0, 0, 0, 0, 0}, constant = 0, dwarf = 0,
        golem = 0, spell = 0, -- bare number: a filler, measure writes the spell first
    }
    measure({
        leader = {commander = path, kills = kills, hero = hero.id, level = hero.level, worn = equipped(hero)},
        npc = npc, ancient = ancient, inherited = inherited, pendant = Careers.gearWins[pendant]:get(hero),
        selected = if bought then chosen - 1 else C.spell.none,
    }, Careers.opals:get(hero), r)
    return {
        path = path, kills = kills, maximum = r.maximum, master = r.master, level = c.level + 1,
        magic = c.skills[Commanders.stat.magic], faction = c.faction, traits = r.traits,
        constant = r.constant, dwarf = r.dwarf, golem = r.golem, inherited = inherited,
        second = bit32.band(Careers.second:get(hero), passives), total = Careers.ancientTotal:get(hero),
        spell = r.spell, hero = hero.id, experienceLevel = hero.level, reserve = false,
    }
end

-- An obelisk tells a player one place of the secret order.
local function enter(e: E.Visiting, _: E.VisitingResult)
    local stone = e.object
    if not e.human or not stone or stone.site ~= C.object.obelisk then return end
    for i, other in ipairs(W.game:objects(C.object.obelisk)) do
        local clue = if other.id == stone.id then Secrets.clue(i) else nil
        if clue then W.ui:message(clue) end
    end
end

-- Every look at an Opal of Magic counts, also one that a fallen officer
-- cannot use and leaves behind.
local function opal(e: E.Visiting, _: E.VisitingResult)
    local hero, object = assert(e.hero), assert(e.object)
    if object.kind ~= C.object.treasureChest or object.subtype ~= C.chest.magicStone
        or not Commanders.of(hero) then return end
    Careers.opals:set(hero, math.min(10000, Careers.opals:get(hero) + 1))
end

local maximumDamage = 4 -- the bit of this talent
-- The numbers of the sheet with the percentages of the class.
local function sheet(o: Records.Officer, npc: Commanders.Commander, attack: number, defense: number, resistance: number,
    r: Numbers.Numbers)
    local v = o.traits
    r.spell, r.taught = o.spell, o.spell ~= Roles.factionSpell[npc.faction]
    r.attack = A.amount((r.attack + attack) * v[trait.attack] // 100 - attack, 1000)
    r.defense = A.amount((r.defense + defense) * v[trait.defense] // 100 - defense, 1000)
    r.hp = math.clamp(A.percent(r.hp, v[trait.health]), 1, 1000000)
    r.high = math.min(1000000, A.percent(r.high, v[trait.damage]))
    r.low = if bit32.btest(npc.abilities, maximumDamage) then r.high else r.high // 2
    r.speed = math.clamp(A.percent(r.speed, v[trait.speed]) + o.constant, 1, 99)
    r.resistance = Roles.protection(o, resistance)
    if Roles.shoots(o.path) then
        -- A Sniper has one shot in each round.
        r.ranged, r.shots = true, if o.path == role.sniper then 1 else 24
    elseif o.path == role.fireMage then
        r.ranged = false
    end
end

-- What the class changes before the creature is put on the field. The
-- percentages follow once for the complete stack.
local function deployed(o: Records.Officer, r: Numbers.Numbers)
    r.spell = o.spell
    if o.faction == C.faction.fortress then r.share = 50 end
    r.closeShot = o.path == role.sniper and o.master
end

-- What the spell of an officer does with its training, 0 for the number in
-- the game's table. The Soul Eaters raise by their own measure.
local healing: {[C.Mastery]: number} = {[C.mastery.none] = 85, 100, 150, 200, 250, 350}
local function spellEffect(o: Records.Officer): number
    local power = o.traits[trait.spell]
    if o.faction == C.faction.necropolis and (o.spell == C.spell.resurrection or o.spell == C.spell.animateDead) then
        return A.percent(healing[o.magic], power)
    end
    return Roles.spellEffect(o.spell, power)
end

-- The class that the powers of the stack belong to, plus one, and whether it
-- was mastered. A promotion in the middle of a battle changes them.
local fittedPath, fittedMaster = State.stack("officers.path"), State.stack("officers.master")
local function fit(stack: W.Stack, o: Records.Officer)
    if o.spell >= C.spell.first then
        stack.spell = o.spell
        stack.spellEffect = spellEffect(o)
    end
    local old, master = fittedPath:get(stack) - 1, fittedMaster:on(stack)
    if old == o.path and master == o.master then return end
    fittedPath:set(stack, o.path + 1)
    fittedMaster:mark(stack, o.master)
    stack:mark(C.trait.closeShot, o.path == role.sniper and o.master)
    if o.path == role.paladin and o.master then
        stack:affect(C.spell.bless, 1000, C.mastery.expert)
        stack:affect(C.spell.prayer, 1000, C.mastery.expert)
    elseif o.path == role.dragonslayer and old ~= o.path then
        stack:affect(C.spell.slayer, 1000, C.mastery.expert)
    end
end

-- The traits of a class without any credits, for a player who chooses.
local function preview(path: Records.Role): {[Records.Trait]: number}
    local values = Roles.traits(path, 0, 1, false)
    if A.enabled(A.choice.weakOfficers) then
        for _, i in ipairs(weakerTraits) do values[i] = math.max(1, values[i] - 25) end
    end
    if path == role.arcanist then values[trait.passive] = values[trait.passive] // 2 end
    return values
end

local function creditCap(hero: W.Hero, c: Commanders.Commander): number
    return Roles.creditCap({commander = Careers.officer:get(hero), hero = hero.id}, c)
end

-- What the creature window tells of an officer. The way a Lancer has come
-- and the chance of a Prospector belong to the battle.
local distance, chance = State.side("officers.distance"), State.side("officers.chance")
local function describe(o: Records.Officer, side: C.Side): string
    local words = T.advanced_classes.officers
    local heading = if o.master then words.masterReport else words.classReport
    local text = heading({path = Roles.names[o.path], credits = o.kills, maximum = o.maximum})
        .. "\n" .. Roles.abilities[o.path]
    if o.inherited > role.none and o.inherited < role.ancient then
        text ..= "\n" .. Roles.abilities[o.inherited]
    end
    for i = passive.experience, passive.weakenEnemies do
        if Roles.passive(o, i) then text ..= "\n" .. Roles.passives[i] end
    end
    local spell = W.game:spell(o.spell)
    if spell then text ..= "\n" .. spell.name end
    local odds, way = chance:get(side), distance:get(side)
    text ..= "   Chance " .. tostring(if odds == C.saved.none then 100 else odds) .. "%"
    if way ~= 0 then text ..= "   Distance " .. tostring(way) end
    return text
end

return table.freeze({
    enter = enter, opal = opal, profile = profile, sheet = sheet, deployed = deployed, fit = fit,
    preview = preview, creditCap = creditCap, healing = healing,
    describe = describe, distance = distance, chance = chance,
})
