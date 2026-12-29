--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local A = require("./class_traits")

local function strays(e: E.ScoutStep): number
    if e.hero == 48 and G.roll(1, 3) < 3 then
        return G.roll(46, 47)
    elseif e.hero == 109 and G.roll(1, 3) < 3 then
        return G.roll(84, 97)
    elseif not e.human or G.roll(1, 3) == 1 then
        local pool: {boolean} = {}
        for i = 0, 6 do pool[i] = e.troops[i] >= 0 end
        local slot = A.weighted(pool, 7)
        local unit = if slot >= 0 then e.troops[slot] else e.profession // 2 * 14 + G.roll(0, 13)
        if unit == 122 or unit == 124 then return 127 end
        if unit >= 0 then return unit end
    end
    return A.weighted(e.strays, 197)
end

local function patrol(e: E.ScoutStep, r: E.ScoutStepResult)
    if not e.human or e.water then return end
    r.unit = A.weighted(e.strays, 197)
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
    r.quantity = if r.reward == 3 or r.reward == 5 then 1 else 2
    r.text = discoveries[r.reward]({hero = e.name})
end

local thresholds = {925, 875, 825, 725, 650}

local function scout(e: E.ScoutStep, r: E.ScoutStepResult)
    local text = T.advanced_classes.adventure
    local hero = {hero = e.name}
    if e.part == "prize" then
        r.prize = G.roll(0, 4)
        if r.prize ~= 0 then r.victory = text.patrolLesson(hero) end
        return
    elseif e.part ~= "step" then
        local party = {hero = e.name, count = e.count, troops = if e.count == 1 then e.singular else e.plural}
        r.text = if e.part == "recruit" then text.scoutAllies(party) else text.scoutPatrol(party)
        return
    end

    local traveler = A.count(A.sets.Traveler, e.worn) >= 2
    local rank = math.max(e.rank, if traveler or e.pendant then 1 else 0)
    if rank == 0 then return end
    local own = if e.specialty then 1 else 0
    if e.human then r.sight = 5 + rank end
    local limit = thresholds[rank] - own * (75 + 4 * e.level)
    if traveler then limit -= 100 end
    if e.pendant then limit -= 75 end
    r.limit = math.max(100, limit)
    if not e.open then return end

    local n = G.roll(0, r.limit)
    if n == 0 or n > 18 then return end
    if n == 18 and e.lenses < G.roll(1, 4) then return end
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
        local troop = strays(e)
        if troop < 0 then return end
        r.event = "recruit"
        r.unit = troop
        r.amount = G.roll(0, 2)
    elseif n == 6 or n == 7 then
        r.morale = n == 6
        r.luck = n == 7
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
        r.maximum = 4
        r.picture = 9
        r.text = text.scoutSpell(hero)
    elseif n == 18 then
        insight(e, r)
    end
end

return table.freeze({scout = scout})
