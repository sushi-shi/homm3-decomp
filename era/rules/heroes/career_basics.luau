--!strict
local C = require("../api/catalog")
local G = require("../api/game")
local Options = require("../api/options")

-- What a hero can become. The first three tracks have a bit each, and the
-- others join two of them.
export type Path = number
local path = table.freeze({none = 0, warrior = 1, mage = 2, battlemage = 3, explorer = 4, hunter = 5, druid = 6})

-- The three tracks in the order of all lists about them. A path has the bit
-- `1 << track` for each of its tracks.
export type Track = number
local track = table.freeze({warrior = 0, mage = 1, explorer = 2})

-- The options of the window before the first day, as bits.
export type Choice = number
local choice = table.freeze({
    none = 0, spellTrainer = 1, easierClasses = 2, undeadChoices = 4, shortSpells = 8, chooseCareer = 16,
    openMastery = 32, deployment = 64, weakOfficers = 128, classicDiplomacy = 256, classicIcons = 512,
})

-- What a person has chosen for this map in the window before the first day.
local options = Options.of("advanced_classes")
local function enabled(option: Choice): boolean
    return G.enabled("advanced_classes") and options.has(option)
end

local function oneOf<T>(value: T, options: {T}): boolean
    return table.find(options, value) ~= nil
end

local function amount(n: C.Amount, maximum: C.Amount?): C.Amount
    return math.clamp(math.floor(n), 0, maximum or 2147483647)
end

local function percent(n: C.Amount, rate: C.Amount): C.Amount
    return amount(n * rate / 100)
end

local function chance(rate: C.Amount): boolean
    return rate >= 100 or (rate > 0 and G.roll(1, 100) <= rate)
end

-- Weights are keyed by game ID. A sparse pool skips unavailable IDs, and a
-- list of eligibility flags gives each true entry a single ticket.
local function tickets(weight: number | boolean | nil): number
    if type(weight) == "number" then return weight end
    return if weight then 1 else 0
end

local function weighted(weights: {number} | {boolean}, count: C.Amount): C.Id
    local total = 0
    for id = 0, count - 1 do total += tickets(weights[id]) end
    if total == 0 then return -1 end
    local ticket = G.roll(1, total)
    for id = 0, count - 1 do
        ticket -= tickets(weights[id])
        if ticket <= 0 then return id end
    end
    return -1
end

local function tell(rows: {string}, text: string)
    for i = 0, #rows - 1 do
        if rows[i] == "" then
            rows[i] = text
            return
        end
    end
end

local function show(pictures: {number}, effect: number)
    for i = 0, #pictures - 1 do
        if pictures[i] == 0 then
            pictures[i] = effect
            return
        end
    end
end

local function siegeUnit(unit: C.Creature): boolean
    return unit >= 145 and unit <= 149
end

local function fireproof(unit: C.Creature): boolean
    return oneOf(unit, {33, 52, 53, 82, 83, 114, 116, 117, 121, 125, 129, 130, 131, 155, 158, 164, 195})
end

return table.freeze({
    path = path, track = track, choice = choice,
    SpellTrainer = choice.spellTrainer, EasierClasses = choice.easierClasses,
    UndeadChoices = choice.undeadChoices, ShortSpells = choice.shortSpells,
    ChooseCareer = choice.chooseCareer, OpenMastery = choice.openMastery,
    Deployment = choice.deployment, WeakOfficers = choice.weakOfficers,
    ClassicDiplomacy = choice.classicDiplomacy, ClassicIcons = choice.classicIcons,
    Warrior = path.warrior, Mage = path.mage, Battlemage = path.battlemage,
    Explorer = path.explorer, Hunter = path.hunter, Druid = path.druid,
    options = options, enabled = enabled, oneOf = oneOf, amount = amount, percent = percent,
    chance = chance, weighted = weighted, tell = tell, show = show,
    siegeUnit = siegeUnit, fireproof = fireproof,
})
