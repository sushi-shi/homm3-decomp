--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local V = require("../api/visit")

local tower = V.sites.sacrifice
local words = T.emerald_tower
local creature = C.creature
local arrive, kind, study, power = 0, 1, 2, 3
local might, armor, damage, life, speed, growth, shots, charges, ability = 0, 1, 2, 3, 4, 5, 6, 7, 8
local invoices = { "attack", "defense", "damage", "health", "speed", "growth", "shots", "charges", "ability" }
local abilities = {
    "Flight", "Breath attack", "Undeath", "Life", "No morale", "Two attacks", "Attack all adjacent enemies",
    "No enemy retaliation", "Immune to mind spells", "Immune to fire spells", "No melee penalty",
}
local prices = {15, 15, 10, 10, 5, 25, 30, 20, 10, 10, 10}
-- Four titles per improvement, followed by four per special ability.
local titles = {
    "Fierce", "Mighty", "Savage", "Ruthless", "Armored", "Iron", "Steel", "Unyielding",
    "Vicious", "Lethal", "Brutal", "Merciless", "Stalwart", "Tough", "Hardy", "Enduring",
    "Swift", "Fleet", "Hasty", "Quick", "Abundant", "Legion", "Numerous", "Swarming",
    "Keen", "Watchful", "Vigilant", "Eagle-eyed", "Mystic", "Arcane", "Enchanted", "Runic",
    "Winged", "Soaring", "Airborne", "Skyborn", "Scorching", "Blazing", "Fiery", "Smoldering",
    "Undead", "Risen", "Haunted", "Deathless", "Reborn", "Radiant", "Revived", "Restored",
    "Fearless", "Stoic", "Resolute", "Steadfast", "Relentless", "Furious", "Raging", "Reckless",
    "Whirling", "Ravaging", "Rampaging", "Sweeping", "Elusive", "Cunning", "Agile", "Nimble",
    "Lucid", "Warded", "Focused", "Adamant", "Ashen", "Fireproof", "Flameborn", "Ember",
    "Veteran", "Seasoned", "Trained", "Elite",
}

local function name(e: E.Landmark, r: E.LandmarkResult)
    if e.id ~= tower then return end
    r.name = words.name()
    r.monthly = true
    r.species = true
end

local function used(day: number, last: number): boolean
    return last > 0 and (last - 1) // 28 == math.modf((day - 1) / 28)
end

local function query(e: E.AdventureQuery, r: E.AdventureQueryResult)
    local site = e.landmark
    if site.site ~= tower then return end
    if used(site.day, site.state[0]) then V.hint(e, r, words.unavailable())
    else V.hint(e, r, words.hint(), 1400) end
end

local function teleports(id: number): boolean
    return id == creature.devil or id == creature.archDevil or id == creature.hellBaron
end

local function title(e: E.SpeciesTitle, r: E.SpeciesTitleResult)
    if e.battle then
        -- Teleporting stacks cannot use flight even if another rule gave them wings.
        if teleports(e.unit) then r.changes[0] = -1 end
        return
    end
    r.prefix = titles[e.id] or ""
    local detail = ""
    for i = 0, #e.gained - 1 do
        local id = e.gained[i]
        if id < 1 or id > #abilities then break end
        -- Replay lessons in purchase order. Life removes No Morale, which
        -- can be bought again only if it was never taught independently.
        r.changes[id - 1] = 1
        if id == 3 then
            r.changes[4] = 1
            r.changes[3] = -1
        elseif id == 4 then
            r.changes[2] = -1
            r.changes[4] = -1
        end
        if detail == "" then detail = (if e.described then "\n\n" else "") .. "{" .. words.name() .. "}\n" end
        detail ..= (if id == 6 and e.shooter then words.shootTwice() else abilities[id]) .. ". "
    end
    r.details = detail
end

local function canLearn(s: E.Species, id: number): boolean
    if id < 1 or id > #abilities or s.hits[id - 1] or s.acquired[id - 1] then return false end
    if id == 1 then
        return not teleports(s.unit)
    elseif id == 2 then
        return not s.hits[6]
    elseif id == 3 or id == 4 then
        return not s.acquired[2] and not s.acquired[3]
    elseif id == 7 then
        return not s.hits[1] and s.unit ~= creature.vampireLord and s.unit ~= creature.ghost and s.unit ~= creature.bloodDragon
    elseif id == 11 then
        return s.shooter
    end
    return true
end

local function sacrifice(s: E.Species): number
    return G.measure("cost", s.growth, {low = 1, high = 1000000})
end

-- List a species at its first occupied slot. Banner stacks count towards
-- the army's survivors but cannot supply the sacrifice.
local function supply(e: E.Visit, slot: number): number
    local s = e.species[slot]
    if s.unit < 0 or s.count == 0 or s.weekly or s.times > 32767 or s.growth < 0 or s.growth > 1073741823
        or (s.unit >= creature.emissaryOfWar and s.unit <= creature.emissaryOfLore) then return 0 end
    local count, total = 0, 0
    for i = 0, #e.species - 1 do
        local t = e.species[i]
        if t.unit < 0 or t.count <= 0 then continue end
        total += t.count
        if t.unit == s.unit then
            if i < slot then return 0 end
            if e.troops[i].banners == 0 then count += t.count end
        end
    end
    local cost = sacrifice(s)
    return if count >= cost and total > cost then count else 0
end

-- Keep the original increments on repeat visits, even after the species
-- has changed its own growth, speed or health.
local function increments(s: E.Species): {number}
    if s.times > 0 then
        return {s.steps[0], s.steps[1], s.steps[2], s.steps[3], s.steps[4]}
    end
    local bars = 0
    if s.charges > 0 and s.charges <= 12 then
        local cap = math.clamp(s.level - 2, 1, 4) * 5
        bars = math.clamp(cap + 1 - s.charges, math.max(2, cap - 5), cap)
    end
    return {math.max(1, s.damage // 5), math.max(1, s.hp // 5), math.max(1, s.speed // 4),
        math.max(1, s.growth // 2), bars}
end

local function offer(e: E.Visit, s: E.Species, steps: {number}, option: number, id: number): string?
    if option == might then return words.attack()
    elseif option == armor then return words.defense()
    elseif option == damage then return words.damage({bonus = steps[1]})
    elseif option == life then return words.health({bonus = steps[2]})
    elseif option == speed then return words.speed({bonus = steps[3]})
    elseif option == growth and s.unit ~= creature.ghost then return words.growth({bonus = steps[4]})
    elseif option == shots then
        if s.shots < 24 and (s.archer or (s.shots > 0 and s.unit ~= creature.centaur and s.unit ~= creature.centaurCaptain)) then
            return words.ammunition()
        end
    elseif option == charges and e.mithril and steps[5] ~= 0 then
        return words.charge()
    elseif option == ability and e.mithril then
        if id ~= 0 then return if canLearn(s, id) then abilities[id] else nil end
        for i = 1, #abilities do
            if canLearn(s, i) then return words.teach() end
        end
    end
    return nil
end

local function buy(e: E.Visit, r: E.VisitResult, slot: number, option: number, id: number)
    local s = e.species[slot]
    local steps = increments(s)
    local benefit = offer(e, s, steps, option, id)
    if not benefit or (option == ability and id == 0) then return end
    local gain = r.improve
    for i, step in ipairs(steps) do gain.steps[i - 1] = step end
    -- The invoice adds the fixed lesson price to these repeat charges.
    for i = 0, 5 do
        r.payment.change[i] = -s.times * (if i == C.resource.wood or i == C.resource.ore then 20 else 10)
    end
    if option == might then gain.attack = 5
    elseif option == armor then gain.defense = 5
    elseif option == damage then gain.damage = steps[1]
    elseif option == life then gain.hp = steps[2]
    elseif option == speed then gain.speed = steps[3]
    elseif option == growth then gain.growth = steps[4]
    elseif option == shots then gain.shots = 24 - s.shots
    elseif option == charges then
        gain.charges = 1
        r.payment.change[C.resource.mithril] = -steps[5]
    elseif option == ability then
        gain.ability = id
        r.payment.change[C.resource.mithril] = -prices[id]
    end
    if option ~= growth and option ~= shots then
        local major = id == 1 or id == 2 or (id >= 6 and id <= 8)
        gain.value = math.min(2147483647 - s.value, s.value // (if major then 10 else 20))
    end
    local category = if option == ability then id + 7 else option
    gain.title = category * 4 + 1 + (s.times + s.unit + e.hero) % 4
    gain.slot = slot
    gain.sacrifice = sacrifice(s)
    r.command = invoices[option + 1]
    r.closed = true
    r.refreshFunds = true
    r.state[0] = e.day
    r.prompt = words.sacrifice({benefit = benefit, count = gain.sacrifice, species = s.many,
        troops = if gain.sacrifice == 1 then s.one else s.many})
end

local function chooseSpecies(e: E.Visit, r: E.VisitResult)
    local n, best, value = 0, -1, 0
    for i = 0, #e.species - 1 do
        local s = e.species[i]
        local count = supply(e, i)
        if count == 0 then continue end
        if e.human then
            V.row(r, n, words.cost({count = sacrifice(s), species = s.many}), s.unit, i)
            n += 1
        elseif count * s.value > value then
            best, value = i, count * s.value
        end
    end
    if not e.human then
        if best >= 0 then buy(e, r, best, (e.hero + e.day) % 5, 0) else r.reply = "refuse" end
    elseif n > 0 then
        V.menu(r, kind, words.chooseSpecies())
    else
        r.prompt = words.noTroops()
    end
end

local function visit(e: E.Visit, r: E.VisitResult)
    if not V.claim(e, r, tower) or e.speciesCount < 0 then return end
    r.requireArmy = true
    if used(e.day, e.state[0]) then
        r.reply = "refuse"
        r.prompt = words.unavailable()
        return
    elseif e.phase == arrive then
        chooseSpecies(e, r)
        return
    end
    local slot = if e.phase == kind then e.selection.slot else e.memo[0]
    if slot < 0 or slot >= #e.species or supply(e, slot) == 0 then return end
    local s = e.species[slot]
    local chosen = e.selection.id - 1
    if e.phase == kind then
        if chosen ~= s.unit then return end
        r.memo[0] = slot
        r.memo[1] = chosen
        r.memo[2] = s.times
        V.menu(r, study, words.chooseImprovement({species = s.many}))
        local steps = increments(s)
        local n = 0
        for i = might, ability do
            local text = offer(e, s, steps, i, 0)
            if text then
                V.row(r, n, text, i, slot)
                n += 1
            end
        end
    elseif e.selection.slot == slot and e.memo[1] == s.unit and e.memo[2] == s.times then
        if e.phase == study and chosen == ability and e.mithril then
            local n = 0
            for i, label in ipairs(abilities) do
                if canLearn(s, i) then
                    V.row(r, n, words.price({ability = label, cost = prices[i]}), i, slot)
                    n += 1
                end
            end
            if n > 0 then V.menu(r, power, words.chooseAbility()) end
        elseif e.phase == study then
            buy(e, r, slot, chosen, 0)
        elseif e.phase == power then
            buy(e, r, slot, ability, chosen)
        end
    end
end

return table.freeze({name = name, query = query, visit = visit, title = title})
