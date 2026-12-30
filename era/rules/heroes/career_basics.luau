--!strict
local G = require("../api/game")
local Options = require("../api/options")

-- What a person has chosen for this map in the window before the first day.
local options = Options.of("advanced_classes")
local function enabled(option: number): boolean
    return G.enabled("advanced_classes") and options.has(option)
end

local function oneOf<T>(value: T, options: {T}): boolean
    return table.find(options, value) ~= nil
end

local function amount(n: number, maximum: number?): number
    return math.clamp(math.floor(n), 0, maximum or 2147483647)
end

local function percent(n: number, rate: number): number
    return amount(n * rate / 100)
end

local function chance(rate: number): boolean
    return rate >= 100 or (rate > 0 and G.roll(1, 100) <= rate)
end

-- Weights are keyed by game ID. A sparse pool skips unavailable IDs, and a
-- list of eligibility flags gives each true entry a single ticket.
local function tickets(weight: number | boolean | nil): number
    if type(weight) == "number" then return weight end
    return if weight then 1 else 0
end

local function weighted(weights: {number} | {boolean}, count: number): number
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

local function siegeUnit(unit: number): boolean
    return unit >= 145 and unit <= 149
end

local function fireproof(unit: number): boolean
    return oneOf(unit, {33, 52, 53, 82, 83, 114, 116, 117, 121, 125, 129, 130, 131, 155, 158, 164, 195})
end

return table.freeze({
    SpellTrainer = 1, EasierClasses = 2, UndeadChoices = 4, ShortSpells = 8,
    ChooseCareer = 16, OpenMastery = 32, Deployment = 64, WeakOfficers = 128,
    ClassicDiplomacy = 256, ClassicIcons = 512,
    Warrior = 1, Mage = 2, Battlemage = 3, Explorer = 4, Hunter = 5, Druid = 6,
    options = options, enabled = enabled, oneOf = oneOf, amount = amount, percent = percent,
    chance = chance, weighted = weighted, tell = tell, show = show,
    siegeUnit = siegeUnit, fireproof = fireproof,
})
