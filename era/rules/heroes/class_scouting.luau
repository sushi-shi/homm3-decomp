--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local A = require("./class_traits")
local unit = C.creature

-- Patrols, wanderers and the goblin crew draw from the same live roster.
local function wanderer(pool: E.WanderingPool): number
    local choices: {boolean} = {}
    local ceiling = pool.fight[unit.bloodDragon]
    for id = 0, #pool.available - 1 do
        local excluded = (unit.notUsed1 <= id and id <= unit.notUsed4 and id % 2 == 0)
            or (unit.emissaryOfWar <= id and id <= unit.emissaryOfLore)
            or (unit.paladinA <= id and id <= unit.astralSpiritD)
        choices[id] = pool.available[id] and not excluded and pool.tier[id] >= 0 and pool.tier[id] <= 6
            and pool.high[id] > 0 and pool.fight[id] > 0 and pool.fight[id] < ceiling
    end
    return A.weighted(choices, #pool.available)
end

local function strays(e: E.ScoutStep): number
    if e.hero == C.hero.fiona and G.roll(1, 3) < 3 then
        return G.roll(46, 47)
    elseif e.hero == C.hero.gundula and G.roll(1, 3) < 3 then
        return G.roll(84, 97)
    elseif not e.human or G.roll(1, 3) == 1 then
        local pool: {boolean} = {}
        for i = 0, 6 do pool[i] = e.troops[i] >= 0 end
        local slot = A.weighted(pool, 7)
        local id = if slot >= 0 then e.troops[slot] else e.profession // 2 * 14 + G.roll(0, 13)
        if id == unit.notUsed1 or id == unit.notUsed2 then return unit.stormElemental end
        if id >= 0 then return id end
    end
    return wanderer(e.strays)
end

local function recruit(e: E.ScoutStep, r: E.ScoutStepResult)
    local id = strays(e)
    if id < 0 or id >= #e.strays.available then return end
    local count = e.strays.growth[id] + G.roll(0, 2)
    if not e.strays.available[id] or count > 2147483647 then return end
    -- Early allies keep the weekly growth of the creature first drawn.
    local tier = e.strays.tier[id]
    if (e.day < 30 and id >= unit.azureDragon and id <= unit.rustDragon) or (e.day < 20 and tier == 6) then
        id = unit.sharpshooter
    elseif e.day < 8 and tier == 5 then
        id = unit.halfling
    end
    r.event = "recruit"
    r.unit = id
    r.amount = count
end

local function patrol(e: E.ScoutStep, r: E.ScoutStepResult)
    if not e.human or e.water then return end
    r.unit = wanderer(e.strays)
    if r.unit < 0 then return end
    local group = r.unit % 14
    local scale = if group < 5 then G.roll(7, 9)
        elseif group < 10 then G.roll(4, 6)
        elseif group < 12 then G.roll(2, 3)
        else G.roll(1, 2)
    local size = A.amount(e.level * e.attack * scale // 3, 1000000)
    r.event = "patrol"
    r.amount = if size < 50 then G.roll(25, 75) else size
end

local function insight(e: E.ScoutStep, r: E.ScoutStepResult)
    local text = T.advanced_classes.adventure
    local discoveries = {
        text.improveSpellStrength, text.improveSpellDamage,
        text.improveSpellCriticalChance, text.improveSpellCriticalDamage,
        text.improvePhysicalCriticalChance, text.improvePhysicalCriticalDamage,
    }
    r.event = "insight"
    r.reward = G.roll(1, 6)
    local gain = if r.reward == 3 or r.reward == 5 then 1 else 2
    r.quantity = math.min(gain, 1000 - e.discoveries[r.reward - 1])
    r.text = discoveries[r.reward]({hero = e.name})
end

local thresholds = {925, 875, 825, 725, 650}

local function scout(e: E.ScoutStep, r: E.ScoutStepResult)
    local text = T.advanced_classes.adventure
    local hero = {hero = e.name}
    if e.part == "prize" then
        r.prize = G.roll(0, 4)
        if r.prize ~= 0 then
            r.points = 1
            r.victory = text.patrolLesson(hero)
        end
        return
    elseif e.part == "study" then
        local spells: {number} = {}
        for id = 0, #e.spells - 1 do
            if e.spells[id] >= 1 and e.spells[id] <= 4 then table.insert(spells, id) end
        end
        if #spells == 0 then return end
        -- A spell beyond the hero's Wisdom still consumes the draw.
        local spell = spells[G.roll(1, #spells)]
        if e.spells[spell] <= e.wisdom + 2 then r.spell = spell end
        return
    elseif e.part ~= "step" then
        local party = {hero = e.name, count = e.count, troops = if e.count == 1 then e.singular else e.plural}
        r.text = if e.part == "recruit" then text.scoutAllies(party) else text.scoutPatrol(party)
        return
    end

    local traveler = A.count(A.sets.Traveler, e.worn) >= 2
    local pendant = e.worn[C.item.pendantOfSecondSight]
    local rank = math.max(e.rank, if traveler or pendant then 1 else 0)
    if rank == 0 then return end
    local own = if e.specialty then 1 else 0
    if e.human then r.sight = 5 + rank end
    local limit = thresholds[rank] - own * (75 + 4 * e.level)
    if traveler then limit -= 100 end
    if pendant then limit -= 75 end
    r.limit = math.max(100, limit)
    if not e.open then return end

    local n = G.roll(0, r.limit)
    if n == 0 or n > 18 then return end
    if n == 18 then
        local lenses = 0
        for slot = 0, #e.gear - 1 do
            local item = e.gear[slot]
            if item == C.item.speculum or item == C.item.spyglass then lenses += 1 end
        end
        if lenses < G.roll(1, 4) then return end
    end
    if (n == 15 or n == 16) and A.chance(50) then n = 5 end

    if n == 1 then
        r.mana = G.roll(10, 20) + own * 5
        r.item = r.mana
        r.picture = 35
        r.text = text.scoutSpring(hero)
    elseif n == 2 then
        r.gold = G.roll(1, e.level + 1) * 200 + 500 + G.roll(0, 1000) + 1000 * own
        r.item = r.gold
        r.picture = C.resource.gold
        r.text = text.scoutGold(hero)
    elseif n == 3 or n == 4 then
        r.resource = G.roll(0, 5)
        r.picture = r.resource
        local quantity = (if n == 3 then G.roll(1, 4) else G.roll(3, 8)) + 2 * own
        if r.resource == C.resource.wood or r.resource == C.resource.ore then quantity = quantity * 3 // 2 end
        r.quantity = quantity
        r.item = quantity
        r.text = text.scoutSupplies(hero)
    elseif n == 5 or n == 17 then
        recruit(e, r)
    elseif n == 6 or n == 7 then
        if n == 6 then r.morale = 1 else r.luck = 1 end
        r.picture = if n == 6 then 14 else 11
        r.item = 1
        r.text = text.scoutOmen(hero)
    elseif n == 8 then
        local xp = 150 * e.level + G.roll(0, 500)
        if e.specialty then xp += G.roll(0, 1000) end
        for _, level in ipairs({15, 22, 42, 50}) do
            if e.level > level then xp *= 2 end
        end
        r.experience = math.min(xp, 1000000)
        r.item = r.experience
        r.picture = 17
        r.text = text.scoutArchive(hero)
    elseif n == 9 then
        r.movement = 400
        r.picture = 22
        r.item = 21
        r.text = text.scoutShortcut(hero)
    elseif n == 10 then
        if not e.human then return end
        r.radius = 10 + 3 * math.min(3, rank) + 3 * own
        r.picture = 24
        r.item = 21
        r.text = text.scoutLookout(hero)
    elseif n >= 11 and n <= 13 then
        patrol(e, r)
    elseif n == 14 then
        if not e.mithril then return end
        r.resource = C.resource.mithril
        r.picture = r.resource
        r.quantity = 1 + own
        r.item = r.quantity
        r.text = text.scoutMithril(hero)
    elseif n == 15 then
        r.event = "treasure"
        r.quality = if G.roll(0, 2) == 2 then 2 else 1
        r.picture = 8
        r.text = text.scoutTreasure(hero)
    elseif n == 16 then
        if not e.worn[C.item.spellBook] then return end
        r.event = "study"
        r.picture = 9
        r.text = text.scoutSpell(hero)
    elseif n == 18 then
        insight(e, r)
    end
end

return table.freeze({scout = scout, wanderer = wanderer})
