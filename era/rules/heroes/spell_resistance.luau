--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local Chance = require("./hero_chances")

local function counterspell(e: E.CounterSpell, r: E.CounterSpellResult)
    if r.cancel or e.caster < 0 or e.caster > 1 then return end
    local side = 1 - e.caster
    local rank = e.ranks[side]
    if rank <= 0 then return end
    local relics = 0
    if e.bird[side] then relics += 500 end
    if e.watchman[side] then relics += 1000 end
    if e.emblem[side] then relics += 1500 end
    if e.bird[side] and e.watchman[side] and e.emblem[side] then relics += 2000 end
    local chance = G.measure("chance", relics, {rank = rank})
    if chance == 0 or not Chance.succeeds(chance) then return end
    r.cancel = true
    r.log = T.counterspell.countered({hero = e.hero, victim = e.victim})
end

local function resistance(_: E.FactionSetup, r: E.FactionSetupResult)
    r.options.resistance = true
end

local function disarm(e: E.Disarm, r: E.DisarmResult)
    if e.resistance <= 0 then return end
    local order: {number} = {}
    for slot = 0, #e.loss - 1 do
        if e.loss[slot] > 0 then table.insert(order, slot) end
    end
    if #order == 0 then return end
    local limit = G.measure("limit", 0, {rank = e.resistance, high = #order})
    -- The cheapest upgrades go first. Original army order settles ties.
    table.sort(order, function(a: number, b: number): boolean
        if e.loss[a] == e.loss[b] then return a < b end
        return e.loss[a] < e.loss[b]
    end)
    for i = 1, limit do r.replace[order[i]] = true end
end

local function notice(e: E.DisarmNotice, r: E.DisarmNoticeResult)
    r.message = if e.defender ~= ""
        then T.disarm.enemyArmy({defender = e.defender, hero = e.hero})
        else T.disarm.wanderingMonsters({hero = e.hero})
end

local function seal(e: E.SkillClash, r: E.SkillClashResult)
    if e.mysticism < 1 or e.mana <= 0 then return end
    r.sealed = e.mana - G.measure("power", e.mana, {rank = e.mysticism, high = e.mana})
    if r.sealed == 0 then return end
    r.notice = T.mana_seal.sealed({hero = e.hero, mana = r.sealed, rival = e.rival})
end

return table.freeze({
    counterspell = counterspell, resistance = resistance, disarm = disarm,
    notice = notice, seal = seal,
})
