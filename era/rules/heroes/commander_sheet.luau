--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local Roster = require("./companion_roster")
local Traits = require("./commander_traits")

local stat = Traits.stat
local class = Traits.class
local talent = Traits.talent

-- Each row gives the bonus at ranks one through five. Health and damage
-- are percentages and each new piece of gear applies to the trained value.
local ordinary = {
    {2, 5, 9, 15, 25}, {4, 10, 18, 30, 50}, {10, 25, 45, 70, 100}, {10, 25, 45, 70, 100},
    {1, 3, 6, 14, 29}, {1, 2, 3, 4, 6}, {5, 15, 35, 60, 90},
}
local enhanced = {
    {4, 10, 18, 30, 50}, {8, 20, 36, 60, 100}, {20, 50, 90, 140, 200}, {20, 50, 90, 140, 200},
    {2, 5, 10, 20, 40}, {2, 3, 5, 7, 9}, {10, 20, 40, 65, 90},
}
local careerArmor = {3, 7, 12, 18, 25}
local careerResistance = {5, 10, 15, 25, 35}

local function grow(values: {number}, index: number, bonus: number)
    local slot = index + 1
    if index == stat.health or index == stat.damage then
        values[slot] += values[slot] * bonus // 100
    else
        values[slot] += bonus
    end
end

local function trainedValues(e: E.CommanderStats, ring: boolean, classes: boolean): {number}
    local c = e.npc
    local hp = G.measure("health", 40, { level = c.level + 1, low = 1, high = 1000000 })
    local damage = G.measure("power", 12, { level = c.level + 1, low = 1, high = 1000000 })
    local values = {
        5 + c.stones[1], 5 + c.stones[2], math.max(1, hp + c.healthOffset), math.max(1, damage + c.damageOffset),
        1 + c.stones[0], (if e.enhanced then 5 else 4) + c.stones[3], 5,
    }
    for i = stat.attack, stat.resistance do
        local rank = if i == stat.resistance then c.resistanceRank else c.skills[i]
        if ring then rank = math.max(2, rank) end
        if rank == 0 then continue end
        local curve = if e.enhanced then enhanced[i + 1] else ordinary[i + 1]
        if classes and not e.enhanced then
            if i == stat.attack or i == stat.defense then curve = careerArmor end
            if i == stat.resistance then curve = careerResistance end
        end
        grow(values, i, curve[rank])
    end
    return values
end

local function bow(r: E.CommanderStatsResult, gear: E.GearProgress, wins: number, archer: boolean)
    gear.winsToShoot = if archer then 0 else math.max(0, 5 - wins)
    gear.winsToClearWalls = if archer then 0 else math.max(0, 25 - wins)
    gear.winsToLongShot = math.max(0, (if archer then 25 else 50) - wins)
    r.ranged = gear.winsToShoot == 0
    r.overWalls = gear.winsToClearWalls == 0
    r.longShot = gear.winsToLongShot == 0
    if archer then
        gear.bow = if r.longShot then "archerTrained" else "archer"
    elseif r.longShot then
        gear.bow = "trained"
    elseif r.overWalls then
        gear.bow = "walls"
    else
        gear.bow = if r.ranged then "ranged" else "trainee"
    end
end

local item = C.item
local growth = {
    [item.axeOfSmashing] = { stat = stat.attack, base = 5, interval = 6 },
    [item.mithrilMail] = { stat = stat.health, base = 12, interval = 1 },
    [item.swordOfSharpness] = { stat = stat.damage, base = 12, interval = 1 },
    [item.pendantOfSorcery] = { stat = stat.magic, base = 1, interval = 10 },
    [item.bootsOfHaste] = { stat = stat.speed, base = 1, interval = 10 },
    [item.hardenedShield] = { stat = stat.defense, base = 5, interval = 6 },
}

local function equipment(c: E.Commander, r: E.CommanderStatsResult, values: {number})
    local archer = Traits.has(c.abilities, talent.shooting)
    r.ranged = archer
    for i = 0, #c.equipment - 1 do
        local id = c.equipment[i]
        local won = c.battles[i]
        if id == item.bowOfSeeking then bow(r, r.gear[i], won, archer) end
        local bonus = growth[id]
        if not bonus then continue end
        local progress = r.gear[i]
        progress.bonus = bonus.base + won // bonus.interval
        progress.nextBonus = progress.bonus + 1
        progress.winsToNext = bonus.interval - won % bonus.interval
        grow(values, bonus.stat, progress.bonus)
    end
end

local summonWeights = {1, 1, 4, 27, 256, 3125}
local function summonPower(rank: number, power: number): number
    local weight = summonWeights[rank + 1]
    local amount = math.round((power * weight + 1) / (weight + 1))
    local value = 0
    while amount > 0.70 do
        amount /= 2
        value += 1
    end
    return value
end

local function describe(e: E.CommanderStats, r: E.CommanderStatsResult)
    local c = e.npc
    r.title = Traits.roles[c.faction + 1].name
    if G.enabled("field_artillery") then
        if c.faction == class.hierophant then r.classText = T.field_artillery.openGroundTent() end
        if c.faction == class.ogre then r.classText = T.field_artillery.openGroundBallista() end
    end
    local learned: {string} = {}
    for id = 0, 14 do
        if Traits.has(c.abilities, id) then
            table.insert(learned, Traits.talentName(id, e.enhanced))
        end
    end
    r.description = T.commanders.sheet({
        role = r.title, level = c.level + 1, experience = c.experience,
        attack = r.attack, defense = r.defense, health = r.hp, low = r.low, high = r.high,
        speed = r.speed, power = r.displayPower, resistance = r.resistance, talents = table.concat(learned, ", "),
    })
end

local function stats(e: E.CommanderStats, r: E.CommanderStatsResult)
    if Roster.commanders() ~= G.feature() then return end
    local c = e.npc
    local role = Traits.roles[c.faction + 1]
    local classes = G.enabled("advanced_classes")
    local ring = Traits.wearing(c, item.slavasRingOfPower)
    local values = trainedValues(e, ring, classes)
    equipment(c, r, values)

    local function has(id: number): boolean
        return Traits.has(c.abilities, id)
    end
    r.attack = math.clamp(values[stat.attack + 1], 0, 1000)
    r.defense = math.clamp(values[stat.defense + 1], 0, 1000)
    r.hp = math.clamp(values[stat.health + 1], 0, 1000000)
    r.high = math.clamp(values[stat.damage + 1], 0, 1000000)
    r.low = if has(talent.maximum) then r.high else r.high // 2
    r.speed = math.clamp(values[stat.speed + 1], 0, 99)
    r.resistance = math.clamp(values[stat.resistance + 1], 0, 100)
    r.displayPower = math.clamp(values[stat.magic + 1], 0, 1000000)
    r.power = r.displayPower
    if e.enhanced and c.faction == class.spirit then r.power = summonPower(c.skills[stat.magic], r.power) end
    if c.faction == class.soulEater then r.power = math.max(1, r.power // 4) end
    r.spell = if e.enhanced and c.faction == class.guardian then 48 else role.spell
    r.additional = if e.enhanced then role.second else -1
    r.casts = math.max(if ring then 2 else 1, c.skills[stat.magic] + 1)
    local percent = math.min(20, 5 + c.level // 2)
    r.share = if c.faction == class.shaman and not classes then 50 else 0
    r.bribe = if c.faction == class.succubus and not classes then percent else 0
    r.lure = if c.faction == class.spirit and not classes then percent else 0
    r.halveDefense = has(talent.pierce)
    r.fear = has(talent.fear)
    r.freeAttack = has(talent.freeAttack)
    r.unlimited = has(talent.unlimited)
    r.adjacent = has(talent.adjacent)
    r.shield = has(talent.shield)
    r.block = if has(talent.block) then 30 else 0
    r.twice = has(talent.twice)
    r.paralyze = if has(talent.paralyze) then 50 else 0
    r.regeneration = has(talent.regenerate)
    r.deathStare = has(talent.stare)
    r.charge = has(talent.charge)
    r.flight = has(talent.flight)
    r.breath = Traits.wearing(c, item.dragonEyeRing)
    if c.status == "alive" then
        local offense = r.speed * (if r.ranged then 2 else 1) * r.high * (r.attack + e.heroAttack)
        r.worth = math.clamp((offense + r.hp * (r.defense + e.heroDefense)) // 4, 0, 2147483647)
    end
    r.next = Traits.nextLevel(c.level)
    describe(e, r)
end

local function button(e: E.ScreenControls, r: E.ScreenControlsResult)
    if e.screen ~= "hero" or e.room <= r.count or Roster.commanders() ~= G.feature() then return end
    local p = r.items[r.count]
    r.count += 1
    p.name = "Commander"
    p.sprite = "bttnNPC.def"
    p.hint = T.commanders.sheetHint()
    p.x = 316
    p.y = 17
    p.width = 90
    p.height = 40
end

local function open(e: E.ScreenCommand, r: E.ScreenCommandResult)
    if e.screen == "hero" and e.button == "Commander" and e.device ~= "keyboard"
        and e.down == (e.device == "right") and Roster.commanders() == G.feature() then
        r.action = "panel"
        r.panel = "commander"
    end
end

return table.freeze({ stats = stats, button = button, open = open })
