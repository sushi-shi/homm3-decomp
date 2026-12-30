--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local State = require("../api/state")

-- Weeks go round: a creature drawn from all, a resource, a creature from
-- somebody's army. A Grail in an Inferno town makes every week one of Imps.
-- The coming week is drawn a week ahead, so that a seer can tell it.
export type Theme = number
local theme = table.freeze({ordinary = C.saved.none, monster = 1, resource = 2, army = 3, inferno = 4})

-- The subject of a week is its creature or its resource.
local now = {kind = State.game("week.kind") :: State.Global<Theme>, subject = State.game("week.subject")}
-- Off in the first week, and when no week could be drawn.
local running = State.game("week.running") :: State.Global<C.Flag>
local coming = {kind = State.game("week.next_kind") :: State.Global<Theme>, subject = State.game("week.next_subject")}
-- What the week of a creature raises: a number of the catalog's boosts, plus one.
export type Gain = number
local gain = table.freeze({
    attack = 1, defense = 2, minDamage = 3, maxDamage = 4, health = 5, speed = 6, growth = 7,
})
-- What the running week brings, for the announcement and the popup.
local bonuses: {State.Global} = {}
for stat: Gain = gain.attack, gain.growth do bonuses[stat] = State.game("week.bonus" .. stat) end
local factor, supplies = State.game("week.factor"), State.game("week.supplies")

local words = T.monster_weeks

-- One of several numbers, or none of them.
local function sample(choices: {number}): C.Id
    if #choices == 0 then return C.id.none end
    return choices[1 + G.roll(0, #choices - 1)]
end

local function eligible(unit: W.Creature?, ceiling: number): boolean
    return unit ~= nil and unit.ordinary and unit.bandHigh > 0 and unit.tier >= 1 and unit.tier <= 7
        and unit.fightValue > 0 and unit.fightValue <= ceiling
end

-- Choose a player, then a hero, then a distinct creature kind. Splitting
-- a stack across seven slots still gives its kind a single entry.
local function deployed(ceiling: number): C.Creature
    local leaders: {{{C.Creature}}} = {}
    for color = C.color.first, C.color.last do leaders[color + 1] = {} end
    for _, hero in ipairs(W.game.heroes) do
        local owner, army = hero.owner, hero.army
        if not owner or not owner.alive or not army then continue end
        local kinds: {C.Creature} = {}
        for _, troop in ipairs(army.troops) do
            local id = troop.creature
            if eligible(W.game:creature(id), ceiling) and not table.find(kinds, id) then table.insert(kinds, id) end
        end
        if #kinds > 0 then table.insert(leaders[owner.color + 1], kinds) end
    end
    local seats: {number} = {}
    for seat, heroes in ipairs(leaders) do
        if #heroes > 0 then table.insert(seats, seat) end
    end
    local seat = sample(seats)
    if seat < 0 then return C.creature.none end
    local heroes = leaders[seat]
    return sample(heroes[1 + G.roll(0, #heroes - 1)])
end

local function strength(id: C.Creature, fallback: number): number
    local unit = W.game:creature(id)
    return if unit and unit.fightValue > 0 then unit.fightValue else fallback
end

-- `last` is the creature of the latest creature week, which is not repeated.
local function drawCreature(fromArmy: boolean, last: C.Creature): C.Creature
    local ceiling = strength(C.creature.azureDragon, 2147483647)
    if fromArmy then
        local subject = deployed(ceiling)
        if subject >= C.creature.first then return subject end
        ceiling = strength(C.creature.bloodDragon, 12000) - 1
    end
    local choices: {C.Creature} = {}
    for id = C.creature.first, C.creature.last do
        if id ~= last and eligible(W.game:creature(id), ceiling) then table.insert(choices, id) end
    end
    if #choices == 0 and last >= C.creature.first and eligible(W.game:creature(last), ceiling) then
        table.insert(choices, last)
    end
    return sample(choices)
end

local function grail(): boolean
    for _, town in ipairs(W.game.towns) do
        if town.faction == C.faction.inferno and town:built(C.building.holyGrail) then return true end
    end
    return false
end

local function creatureWeek(kind: Theme): boolean
    return kind == theme.monster or kind == theme.army
end

local function valid(kind: Theme, subject: number): boolean
    if kind == theme.resource then return subject <= C.resource.gold end
    return kind ~= theme.ordinary and W.game:creature(subject) ~= nil
end

-- Draw what follows a week. False if no creature can have a week.
local function schedule(kind: Theme, last: C.Creature): boolean
    local follows = if grail() then theme.inferno elseif kind == theme.monster then theme.resource
        elseif kind == theme.resource then theme.army else theme.monster
    local subject = if follows == theme.resource then G.roll(C.resource.wood, C.resource.gold)
        elseif follows == theme.inferno then C.creature.imp else drawCreature(follows == theme.army, last)
    if subject < C.creature.first or not valid(follows, subject) then return false end
    coming.kind:set(follows)
    coming.subject:set(subject)
    return true
end

local function lastCreature(kind: Theme, subject: number): C.Creature
    return if creatureWeek(kind) then subject else C.creature.none
end

-- A Grail built or lost since the last draw changes what comes.
local function refresh(): boolean
    local kind, subject = now.kind:get(), now.subject:get()
    local follows = if grail() then theme.inferno elseif kind == theme.monster then theme.resource
        elseif kind == theme.resource then theme.army else theme.monster
    if follows == coming.kind:get() then return valid(follows, coming.subject:get()) end
    return schedule(kind, lastCreature(kind, subject))
end

local resources = table.freeze({words.wood, words.mercury, words.ore, words.sulfur, words.crystal, words.gems, words.gold})
local stats = table.freeze({words.attack, words.defense, words.minDamage, words.maxDamage, words.health, words.speed, words.growth})

local function title(kind: Theme, subject: number): string
    if kind == theme.resource then return words.resource({resource = resources[subject + 1]()}) end
    return words.creature({creature = G.name("unit", subject)})
end

local function report(): string
    local kind, subject = now.kind:get(), now.subject:get()
    local text = title(kind, subject) .. "\n"
    if kind == theme.resource then
        local times = factor:get()
        text ..= if times <= 1 then words.usual() elseif times == 2 then words.double() else words.multiply({factor = times})
        if supplies:get() > 0 then text ..= " " .. words.supplies() end
        return text
    end
    text ..= G.name("units", subject)
    if kind == theme.inferno then
        text ..= " " .. words.companions({familiars = G.name("units", C.creature.familiar)})
    end
    for stat, line in ipairs(stats) do
        local bonus = bonuses[stat]:get()
        if bonus > 0 then text ..= "\n" .. line({amount = bonus}) end
    end
    return text
end

-- Piles or bands on open land, spread over the map by chance.
local function scatter(kind: C.Object, subject: number, number: number, fill: (W.Object) -> ())
    local game = W.game
    if number <= 0 then return end
    local side, layers = game.size, game.layers
    local chance = math.max(1, side * side // 2 * layers // number)
    for z = C.layer.surface, layers - 1 do
        for y = 0, side - 1 do
            for x = 0, side - 1 do
                local square = game:square(x, y, z)
                if not square or not square.open or square.water or square.blocked or G.roll(1, chance) < chance then continue end
                if square:place(kind, subject) then
                    local placed = square.object
                    if placed then fill(placed) end
                end
            end
        end
    end
end

local function resourceStarts(subject: C.Resource, week: number)
    local facts = {level = week, resource = subject, quantity = 1}
    local game = W.game
    factor:set(G.measure("growth", 1, {level = week, low = 1, high = 100, resource = subject, quantity = 1}))
    local least = G.measure("reward", 3, {level = week, low = 1, high = 4095, resource = subject, quantity = 1})
    local most = G.measure("reward", 6, {level = week, low = least, high = 4095, resource = subject, quantity = 1})
    if not G.enabled("week_supplies") then return end
    local piles = G.measure("limit", game.size, {level = facts.level, high = 48, resource = subject, quantity = 1})
    supplies:set(piles)
    scatter(C.object.resource, subject, piles, function(pile: W.Object)
        pile.amount = G.roll(least, most) * (if subject == C.resource.gold then 100 else 1)
    end)
end

-- The strongest creatures and Ghosts never come to the map for their week.
local function appears(unit: W.Creature): boolean
    return unit.fightValue < strength(C.creature.bloodDragon, 12000) and unit.id ~= C.creature.ghost
end

local function creatureStarts(kind: Theme, subject: C.Creature, week: number)
    local game = W.game
    local unit = game:creature(subject)
    local companion = if kind == theme.inferno then game:creature(C.creature.familiar) else nil
    if not unit then return end
    local before = {unit.attack, unit.defense, unit.minDamage, unit.maxDamage, unit.health, unit.speed, unit.growth}
    for stat: Gain, value in ipairs(before) do
        if value <= 0 then continue end
        local bonus = G.measure(if stat == gain.growth then "growth" else "power", value,
            {level = week, high = 1000000, creature = subject, quantity = 1})
        if bonus > 0 and unit:boost(stat - 1, bonus) then
            bonuses[stat]:set(bonus)
            if companion then companion:boost(stat - 1, bonus) end
        end
    end
    if not appears(unit) then return end
    local roaming = G.enabled("wandering_weeks")
    if not roaming and not G.enabled("week_bands") then return end
    local bands = G.measure("limit", game.size, {level = week, high = 48, creature = subject, quantity = 1})
    local size = G.measure("reward", unit.growth, {level = week, low = 1, high = 4095, creature = subject, quantity = 1})
    if roaming then bands = math.min(bands, math.max(0, 48 - game.roamers)) end
    local banner = game:artifact(C.item.warlordsBanner)
    scatter(C.object.monster, subject, bands, function(band: W.Object)
        band.mood = G.roll(4, C.mood.fights)
        band.steadfast = false
        band.amount = size
        if banner and not banner.disabled and G.roll(0, 9) == 0 then band.artifact = banner.id end
        if roaming then band:roam() end
    end)
end

-- What a seer has told a player about the coming week.
local seen = {hero = State.player("week.seer") :: State.Saved<W.Player, C.Saved>,
    kind = State.player("week.seen_kind") :: State.Saved<W.Player, Theme>,
    subject = State.player("week.seen_subject")}

-- The name of the coming week and its picture. The player can look it up
-- until the week has come.
local function foresee(owner: W.Player, hero: W.Hero): (string?, {number})
    if not refresh() then return nil, {} end
    local kind, subject = coming.kind:get(), coming.subject:get()
    seen.hero:set(owner, hero.id + 1)
    seen.kind:set(owner, kind)
    seen.subject:set(owner, subject)
    return title(kind, subject),
        if kind == theme.resource then {subject, 0 :: C.Amount} else {C.picture.monster, subject}
end

local function reminder(owner: W.Player?): string?
    if not owner or not G.enabled("mysticism") then return nil end
    local hero = W.game:hero(seen.hero:get(owner) - 1)
    local kind, subject = seen.kind:get(owner), seen.subject:get(owner)
    if not hero or not valid(kind, subject) then return nil end
    return T.mysticism.weekReminder({hero = hero.name, forecast = title(kind, subject)})
end

local function prepare(_: E.MapPrepared, _: E.MapPreparedResult)
    if coming.kind:get() == theme.ordinary then schedule(theme.ordinary, C.creature.none) end
end

-- The new week begins before anything grows, so the bands of its first day
-- grow once with the others.
local function begin(_: E.WeekDrawn, r: E.WeekDrawnResult)
    r.months, r.creature = false, C.creature.none
    running:set(C.flag.no)
    if not refresh() then return end
    running:set(C.flag.yes)
    local kind, subject = coming.kind:get(), coming.subject:get()
    local last = if creatureWeek(kind) then subject else lastCreature(now.kind:get(), now.subject:get())
    now.kind:set(kind)
    now.subject:set(subject)
    if not schedule(kind, last) then coming.kind:set(theme.ordinary) end
    for _, owner in ipairs(W.game.players) do seen.hero:set(owner, C.saved.none) end
    for stat: Gain = gain.attack, gain.growth do bonuses[stat]:set(0) end
    factor:set(0)
    supplies:set(0)
    local week = (W.game.day - 1) // 7 + 1
    if kind == theme.resource then
        resourceStarts(subject, week)
    else
        creatureStarts(kind, subject, week)
        r.creature = subject
    end
end

-- The game draws other refugees for every week after the week itself is drawn,
-- so the creature of the week comes to the camps when the week has begun.
local function shelter(_: E.WeekStarted, _: E.WeekStartedResult)
    if running:get() == C.flag.no or now.kind:get() == theme.resource or not G.enabled("week_refugees") then return end
    local unit = W.game:creature(now.subject:get())
    if not unit or not appears(unit) then return end
    for _, camp in ipairs(W.game:objects(C.object.refugeeCamp)) do camp:populate(0, unit.id, unit.growth) end
end

local function yield(e: E.ObjectNumber, r: E.ObjectNumberResult)
    if running:get() == C.flag.yes and now.kind:get() == theme.resource
        and e.id == now.subject:get() and factor:get() > 1 then
        r.value = math.min(2147483647, r.value * factor:get())
    end
end

local piles = table.freeze({"AVMsawr0.def", "AVMalch0.def", "AVMORDR0.def", "AVMsulf0.def", "AVMCRGR0.def",
    "AVMGESW0.def", "avmgogr0.def"})

local function announce(_: E.WeekAnnounced, r: E.WeekAnnouncedResult)
    if running:get() == C.flag.no then return end
    local kind, subject = now.kind:get(), now.subject:get()
    r.text = report()
    if kind == theme.resource then
        r.art = piles[subject + 1]
    elseif kind == theme.inferno then
        r.art, r.frame = "HALLINFR.def", C.building.holyGrail
    else
        r.art, r.frame = "twcrport.def", subject + 2
    end
end

local function endTurn(_: E.Clicked, r: E.ClickedResult)
    local kind, subject = now.kind:get(), now.subject:get()
    local first = W.game.day <= 7
    if not first and running:get() == C.flag.no then return end
    local text = if first then words.first() else report()
    -- A hero with Mysticism has told this player what comes next.
    local seer = reminder(W.game.current)
    if seer then text ..= "\n\n" .. seer end
    -- The picture of the first week has no word below it.
    local picture = if first then {C.picture.neutralLuck, -1}
        elseif kind == theme.inferno then {C.picture.buildingTt3, C.building.holyGrail}
        elseif kind == theme.resource then {subject, -(if subject == C.resource.gold then 1000
            elseif subject == C.resource.wood or subject == C.resource.ore then 2 else 1) * math.max(1, factor:get())}
        else {C.picture.monster, subject}
    r.handled = true
    W.ui:popup(text, picture)
end

return table.freeze({
    theme = theme, gain = gain,
    prepare = prepare, begin = begin, shelter = shelter, yield = yield, announce = announce, endTurn = endTurn,
    foresee = foresee,
})
