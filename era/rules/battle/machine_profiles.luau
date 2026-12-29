--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local N = require("./battle_numbers")
local commander = require("../heroes/commander_traits")

-- Slots match equipment order, which differs from the creature catalogue.
export type Machine = "ballista" | "cart" | "tent" | "catapult"
local slots = table.freeze({ballista = 0, cart = 1, tent = 2, catapult = 3})

-- Resolve deployment and healing once, whichever combination is in play.
local function handles(): boolean
    if G.enabled("machine_upgrades") then return G.feature() == "machine_upgrades" end
    if G.enabled("field_artillery") then return G.feature() == "field_artillery" end
    return G.feature() == "machine_stock"
end

local function skills(r: E.MachineRulesResult)
    r.skills[slots.ballista] = C.skill.artillery
    r.skills[slots.cart] = C.skill.firstAid
    r.skills[slots.tent] = C.skill.firstAid
    r.skills[slots.catapult] = C.skill.ballistics
end

local function workshops(_e: E.MachineRules, r: E.MachineRulesResult)
    skills(r)
    r.levels = true
    r.dailyLimit = 3
end

local function inventory(_e: E.MachineRules, r: E.MachineRulesResult)
    skills(r)
    r.numbers = true
    r.firstDelivery = 1
    r.interval = 7
    r.prices[slots.ballista] = 1500
    r.prices[slots.cart] = 750
    r.prices[slots.tent] = 750
end

local function field(_e: E.MachineRules, r: E.MachineRulesResult)
    skills(r)
    r.field = true
    r.landMovement[slots.cart] = 10
    r.extraLimit = 1
    if not G.enabled("machine_stock") then
        local price = G.measure("cost", 0, {high = 1000000})
        for i = 0, #r.prices - 1 do r.prices[i] = price end
    end
end

local function weapons(e: E.Creature, r: E.CreatureResult)
    if e.id == C.creature.ballista then
        r.minDamage = 4
        r.maxDamage = 6
    elseif e.id == C.creature.ammoCart or e.id == C.creature.firstAidTent then
        r.hitPoints = 150
    end
end

local function fieldHint(e: E.Description, r: E.DescriptionResult)
    if e.kind ~= "creature" then return end
    if e.id == C.creature.catapult then
        r.text = T.field_artillery.catapult()
    elseif e.id == C.creature.firstAidTent then
        r.text = T.field_artillery.tent()
    elseif e.id == C.creature.ammoCart then
        r.text = T.field_artillery.cart()
    end
end

-- The workshop quote, equipment panel and battle use the same profile.
local function efficiency(rank: number, level: number): number
    return G.measure("power", 100, {of = "machine_upgrades", rank = rank, level = level, low = 100, high = N.maximum // 4})
end

local function health(machine: Machine, level: number, hero: number, rank: number): number
    if machine == "ballista" then return 200 + level * 50 end
    if machine == "cart" then return 90 + level * 10 end
    if machine == "tent" then return 125 + level * 25 end
    if G.enabled("field_artillery") then return 250 end
    return G.measure("health", 450, {of = "machine_upgrades", rank = rank, level = hero, low = 1})
end

local function ammunition(rank: number): number
    return if G.enabled("machine_upgrades") and rank > 0 then bit32.lshift(1, rank) else 24
end

local function strength(machine: Machine, level: number, hero: number, rank: number): string
    local hint = T.machine_upgrades
    if machine == "catapult" and rank == 0 then return hint.siege() end
    local text = hint.durability({health = health(machine, level, hero, rank)}) .. " "
    if machine == "ballista" then
        text ..= hint.damage({percent = efficiency(rank, level)})
        if rank > 0 then text ..= " " .. hint.slow({points = rank}) end
    elseif machine == "cart" then
        text ..= hint.cart({mana = level})
    elseif machine == "tent" then
        text ..= hint.tent({percent = efficiency(rank, level)})
    elseif machine == "catapult" then
        text ..= hint.catapult({shots = ammunition(rank)})
    end
    return text
end

local function note(e: E.MachineNote, r: E.MachineNoteResult)
    if (e.kind == "question" or e.kind == "popup") and not e.equipped then
        local supplied = (e.machine == "tent" and e.commander == commander.class.hierophant)
            or (e.machine == "ballista" and e.commander == commander.class.ogre)
        if not supplied then return end
    end
    local level = if e.machine == "catapult" then e.skill else e.level
    local hint = T.machine_upgrades
    local title = hint.title({level = level, machine = e.title})
    if e.kind == "hint" then
        r.text = title
    elseif e.kind == "question" then
        local ask = if e.disabled then hint.deploy({hero = e.name, machine = e.title})
            else hint.leave({hero = e.name, machine = e.title})
        r.text = title .. "\n\n" .. ask
    else
        local text = if e.kind == "popup" then title .. "\n\n" elseif e.old ~= "" then e.old .. "\n" else ""
        text ..= strength(e.machine, e.level, e.heroLevel, e.skill)
        if e.kind == "stack" and e.machine == "cart" then
            text ..= " " .. hint.manaLimit({mana = math.min(e.mana, e.maximum)})
        end
        r.text = text
    end
end

local function recovery(e: E.MachineNumber, r: E.MachineNumberResult)
    if e.phase ~= "round" or e.round < 1 or e.machine ~= "cart" then return end
    local missing = math.min(e.initial, e.maximum) - e.mana
    if missing <= 0 then return end
    r.restore = math.min(e.rate, missing)
    r.cue.sound = "MagChFil.wav"
    r.cue.effect = 76
    r.cue.delay = 100
end

local pyramid = 63
local capacity = 1000000

local function quantities(e: E.MachineNumber, r: E.MachineNumberResult)
    if e.phase == "share" then
        -- The computer gives the larger army all the equipment.
        local difference = 0
        for i = 0, #e.left - 1 do difference += e.left[i] - e.right[i] end
        r.transfer = if difference > 0 then -e.amount else e.owned
    elseif e.phase == "capture" then
        r.transfer = math.min(e.amount, capacity - e.owned)
    elseif e.bank or e.site == pyramid then
        -- Only the equipped copy counts in these encounters.
        return
    elseif e.phase == "deploy" then
        local extra = if e.crowd > 0 then math.max(1, e.crowd // 750) else math.max(0, e.owned - 1)
        r.count = math.min(N.maximum, e.amount + extra)
    elseif e.phase == "supply" and e.machine == "cart" and e.round >= 1 then
        r.restore = math.clamp(e.initial - e.mana, 0, e.amount)
    elseif e.phase == "settle" then
        local left = math.min(e.amount, e.owned)
        if not e.won and not e.surrendered then
            if e.retreated then left = math.min(1, left)
            elseif not e.captor then left = 0 end
        end
        -- A defeated hero carries the surviving copies until the loot is taken.
        r.keep = true
        r.count = left
    end
end

local function counts(e: E.MachineCount, r: E.MachineCountResult)
    local text = T.machine_stock
    r.text = if e.kind == "kingdom" then text.title({hero = e.name})
        else text.inventory({count = e.count, hero = e.name, machine = e.title})
end

return table.freeze({
    slots = slots,
    handles = handles,
    workshops = workshops,
    inventory = inventory,
    field = field,
    weapons = weapons,
    fieldHint = fieldHint,
    efficiency = efficiency,
    health = health,
    ammunition = ammunition,
    strength = strength,
    note = note,
    recovery = recovery,
    quantities = quantities,
    counts = counts,
})
