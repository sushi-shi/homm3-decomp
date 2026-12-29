--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Chance = require("./hero_chances")
local N = require("../battle/battle_numbers")

local function counterspell(e: E.CounterSpell, r: E.CounterSpellResult)
    if r.cancel then return end
    -- Heroes cast helpful spells by kind. A creature helps its own side.
    if e.heroSpell then
        if e.karma ~= 1 then return end
    elseif e.target ~= e.caster then
        return
    end
    local rank = e.leader.skills[C.skill.eagleEye]
    if rank <= 0 then return end
    local bird = e.leader.worn[C.item.birdOfPerception]
    local watchman = e.leader.worn[C.item.stoicWatchman]
    local emblem = e.leader.worn[C.item.emblemOfCognizance]
    local relics = 0
    if bird then relics += 500 end
    if watchman then relics += 1000 end
    if emblem then relics += 1500 end
    if bird and watchman and emblem then relics += 2000 end
    local chance = G.measure("chance", relics, {rank = rank})
    if chance == 0 or not Chance.succeeds(chance) then return end
    r.cancel = true
    r.resume = e.heroSpell
    local text = T.counterspell
    r.log = text.countered({hero = e.hero, victim = e.victim}) .. "  "
        .. (if e.heroSpell then text.manaSpent({cost = e.cost}) else text.castSpent())
end

local function resistance(_: E.FactionSetup, r: E.FactionSetupResult)
    r.options.resistance = true
end

type Downgrade = {slot: number, base: number, high: number, low: number}

local function disarm(e: E.Disarm, r: E.DisarmResult)
    local rank = e.ranks[C.skill.resistance]
    if rank < 1 then return end
    -- If multiple creatures have the same upgrade, take the first
    -- cheaper base in creature order.
    local cheaper: {[number]: number} = {}
    for base = 0, #e.upgrade - 1 do
        local up = e.upgrade[base]
        if up >= 0 and cheaper[up] == nil and e.gold[up] > e.gold[base] then
            cheaper[up] = base
        end
    end
    local order: {Downgrade} = {}
    for slot = 0, #e.unit - 1 do
        local unit = e.unit[slot]
        local base = cheaper[unit]
        if base == nil or e.count[slot] <= 0 then continue end
        -- Compare the entire lost gold value even for very large armies.
        local high, low = N.divideProduct(e.count[slot], e.gold[unit] - e.gold[base], 65536, 0)
        table.insert(order, {slot = slot, base = base, high = high, low = low})
    end
    if #order == 0 then return end
    local limit = G.measure("limit", 0, {rank = rank, high = #order})
    -- The cheapest upgrades go first. Original army order settles ties.
    table.sort(order, function(a: Downgrade, b: Downgrade): boolean
        if a.high ~= b.high then return a.high < b.high end
        if a.low ~= b.low then return a.low < b.low end
        return a.slot < b.slot
    end)
    for i = 1, limit do
        local choice = order[i]
        r.base[choice.slot] = choice.base
    end
end

local function notice(e: E.DisarmNotice, r: E.DisarmNoticeResult)
    r.message = if e.defender ~= ""
        then T.disarm.enemyArmy({defender = e.defender, hero = e.hero})
        else T.disarm.wanderingMonsters({hero = e.hero})
end

local function seal(e: E.SkillClash, r: E.SkillClashResult)
    local rank = e.leader.skills[C.skill.mysticism]
    if rank < 1 or e.mana <= 0 then return end
    r.sealed = e.mana - G.measure("power", e.mana, {rank = rank, high = e.mana})
    if r.sealed == 0 then return end
    r.skill = C.skill.mysticism
    r.notice = T.mana_seal.sealed({hero = e.hero, mana = r.sealed, rival = e.rival})
end

return table.freeze({
    counterspell = counterspell, resistance = resistance, disarm = disarm,
    notice = notice, seal = seal,
})
