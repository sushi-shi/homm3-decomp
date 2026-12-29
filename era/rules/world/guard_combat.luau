--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local U = C.creature
local Guard = require("./guard_helpers")
local Draw = require("./world_draws")
local Combat = require("../heroes/commander_combat")
local Roster = require("../heroes/companion_roster")
local Traits = require("../heroes/commander_traits")

local rankFeatures = {"neutral_training", "veteran_guards", "guard_talents"}
local forceFeatures = {
    "neutral_training", "veteran_guards", "guard_talents", "guard_growth", "hardened_guards", "silence_guards",
}
local battleFeatures = {
    "neutral_training", "veteran_guards", "guard_talents", "guard_growth", "hardened_guards", "silence_guards",
    "guard_rewards", "guard_enchantments",
}
local function ranks(_e: E.Scenario, r: E.ScenarioResult)
    if Draw.owns(rankFeatures) then r.temporaryRanks = true end
end

local function training(e: E.GuardTraining, r: E.GuardTrainingResult)
    if not Draw.owns(forceFeatures) then return end
    r.neutral = not e.townOwned and not e.owned
    if r.neutral and Guard.encounter(e.object, e.subtype) ~= "other"
        and (G.enabled("neutral_training") or G.enabled("veteran_guards") or G.enabled("guard_talents")) then
        r.enabled = true
    end
end

-- The strategic estimate has no deployment or rounds. Computer attackers
-- need a battle to resolve neutral ranks and guard abilities.
local function tactical(e: E.BattlePrepare, r: E.BattlePrepareResult)
    if e.stage == "route" and Draw.owns(battleFeatures) and not e.leftHuman and not e.rightHuman
        and e.defendingPlayer < 0 and e.defender < 0 and e.attacker >= 0 and e.armies
        and e.leftTroops and e.rightTroops and not e.shortcut then
        r.route = "play"
    end
end

local spells = {37, 27, 44, 29, 53, 43, 46, 53, 58}
local powers = {
    {13, 2, 0, 8, 9, 4}, {5, 0, 11, 10, 8, 4}, {5, 2, 11, 9, 8, 4},
    {14, 5, 7, 0, 10, 4}, {2, 1, 9, 3, 12, 4}, {13, 0, 1, 8, 9, 4},
    {2, 0, 1, 9, 13, 4}, {7, 1, 6, 11, 10, 4}, {14, 5, 13, 6, 11, 3},
}
local symbols = "DOMNSEAIB2PRGCF"
local function captain(e: E.GuardForce, r: E.GuardForceResult)
    -- The seventh army slot supplies the shared record for all defenders.
    if e.original ~= 6 then return end
    local class = 1 + e.unit - U.paladinD
    local week = math.clamp((e.day - 1) // 7, 1, 120)
    local veteran = G.enabled("veteran_guards")
    r.commander = true
    local s = r.captain
    s.casts = 1
    s.attack = 6 + (if veteran then 4 else 2) * week
    s.defense = s.attack
    s.hp = 50 + (if veteran then 100 else 50) * week
    s.high = 9 + (if veteran then 12 else 2) * week
    s.speed = 6 + week // 3
    s.spell = spells[class]
    s.additional = -1
    s.power = math.min(6, 2 + week // 3)
    s.displayPower = s.power
    s.resistance = math.min(100, 3 + 2 * week)
    s.next = Traits.nextLevel(0)
    local info = T.guard_growth.abilities()
    for i = 1, math.min(6, 1 + week // 3) do
        local power = powers[class][i]
        r.abilities = bit32.bor(r.abilities, bit32.lshift(1, power))
        info ..= " " .. string.sub(symbols, power + 1, power + 1)
    end
    s.low = if Traits.has(r.abilities, Traits.talent.maximum) then s.high else s.high // 2
    s.ranged = Traits.has(r.abilities, Traits.talent.shooting)
    Combat.talents(r.abilities, false, false, s)
    r.info = info
end

local function command(e: E.CommanderAction, r: E.CommanderActionResult)
    if not Roster.commanders() and Draw.owns(forceFeatures) then Combat.react(e, r) end
end

local airShield = {
    U.skeleton, U.skeletonWarrior, U.wight, U.wraith, U.ghost, U.boneDragon,
    U.ghostDragon, U.airElemental, U.stormElemental,
}
local antiMagic = {U.genie, U.masterGenie, U.efreeti, U.efreetSultan, U.ogreMage, U.santaGremlin}
local function enchant(e: E.GuardForce, r: E.GuardForceResult)
    r.bless = e.living
    r.precision = e.shooter
    r.mind = e.tier == 6
    r.fire = (r.mind and e.faction == 3) or e.unit == U.hellBaron
    if table.find(airShield, e.unit) then
        r.extra = 28
        r.mastery = 3
    elseif table.find(antiMagic, e.unit) then
        r.extra = 36
        r.mastery = 2
    elseif e.unit == U.fireElemental or e.unit == U.firebird then
        r.extra = 29
        r.mastery = 1
    elseif e.unit == U.energyElemental or e.unit == U.phoenix then
        r.extra = 29
        r.mastery = 2
    end
end

local supportSpells = {36, 41, 43, 44, 46, 48, 49, 51, 53, 55, 56, 58}
local supportCasters = {U.ogreMage, U.iceElemental, U.magmaElemental, U.stormElemental, U.energyElemental}
local function forces(e: E.GuardForce, r: E.GuardForceResult)
    if e.side ~= 1 or not e.neutral or e.summoned or e.stage == "round" or not Draw.owns(forceFeatures) then return end
    local kind = Guard.encounter(e.object, e.subtype)
    if kind == "other" then return end
    if e.stage == "setup" and e.unit >= U.paladinD and e.unit <= U.astralSpiritD and kind == "bank" then
        captain(e, r)
        return
    end
    if G.enabled("silence_guards") and r.casts ~= 0 and (e.stage == "placed" or e.stage == "joined") then
        if (r.spell >= 27 and r.spell <= 34) or table.find(supportSpells, r.spell) or table.find(supportCasters, e.unit) then
            r.casts = 0
        end
    end
    if not Guard.soldier(e.unit) then return end

    local veteran = G.enabled("veteran_guards")
    if e.stage == "setup" or e.stage == "joined" then
        if veteran then
            r.rank = 10
        elseif G.enabled("neutral_training") and kind ~= "chamber" then
            local days = G.measure("duration", 0, {
                of = "neutral_training", rank = 1 + math.max(0, e.tier), level = 1 + e.difficulty, low = 1,
            })
            r.rank = math.min(math.max(0, e.day - 1) // days, math.clamp(e.heroLevel + e.difficulty, 1, 10))
        end
        -- A temporary floor never removes earned rank.
        r.exact = false
    end
    if e.stage ~= "placed" and e.stage ~= "joined" then return end
    if G.enabled("hardened_guards") then
        local gain = math.min(100, 1 + e.day // (if veteran then 4 else 14))
        r.attack = math.min(1000000, r.attack + gain)
        r.defense = math.min(1000000, r.defense + gain)
        r.percent[0] = math.min(1000000, r.percent[0] + 5 * gain)
        local speed = if e.day >= (if veteran then 57 else 85) then 1 else 0
        if veteran and e.day >= 169 then speed += 1 end
        r.speed = math.min(1000, r.speed + speed)
        enchant(e, r)
    end
end

local function talents(e: E.GuardTalent, r: E.GuardTalentResult)
    if not Guard.soldier(e.unit) or e.room <= 0 or Guard.encounter(e.object, e.subtype) == "other" then return end
    local available: {number} = {}
    for n = 1, 30 do
        -- Entries two and three describe the same ability.
        if n == 3 or bit32.btest(e.owned, bit32.lshift(1, n - 1)) or (n == 17 and e.casts > 3)
            or ((n == 13 or n == 16) and e.shots <= 0) then continue end
        table.insert(available, n)
    end
    local count = math.min(e.room, if G.enabled("veteran_guards") then 4 else 2)
    for i = 0, count - 1 do
        if #available == 0 then break end
        local pos = 1 + G.roll(0, #available - 1)
        r.picks[i] = available[pos]
        available[pos] = available[#available]
        table.remove(available)
    end
end

local function buffs(e: E.GuardBuffs, r: E.GuardBuffsResult)
    if e.stacks <= 0 then return end
    -- Draw once for the army, then tailor the spell to each stack.
    local deck = {27, 28, 29, 30, 31, 32, 33, 36, 41, 43, 46, 48, 49, 51, 53, 55, 58}
    r.count = if G.enabled("veteran_guards") then 4 else 2
    for i = 1, r.count do
        local pos = 1 + G.roll(i - 1, #deck - 1)
        deck[i], deck[pos] = deck[pos], deck[i]
        for s = 0, e.stacks - 1 do
            local spell = deck[i]
            if spell == 43 and e.shooter[s] then spell = 44 end
            if e.undead[s] then
                if spell == 41 then spell = 46 end
                if spell == 48 then spell = 51 end
                if spell == 49 then spell = 27 end
            end
            r.buffs[4 * s + i - 1] = spell
        end
    end
end

return table.freeze({
    command = command,
    ranks = ranks, training = training, tactical = tactical, forces = forces, talents = talents, buffs = buffs,
})
