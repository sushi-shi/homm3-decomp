--!strict
--@library
-- The shipped AMER_HumanAI.ini, with the selected modules' settings.
local api = require("./api")
local profile = api.profile
local flags = profile.human_ai or 3
local transfer = profile.ai_troops or 0
local values = {
    radius = 32000, lite = bit32.btest(flags, 1),
    necromancy = 100, demonFarm = true, recover = profile.ai_behavior or 100,
    replaceSkills = true, replaceHeroes = bit32.btest(flags, 2),
    hires = math.clamp(profile.ai_hiring or 0, 0, 8),
    troops = true, visible = bit32.btest(transfer, 4), upgrades = math.min(2, bit32.band(transfer, 3)),
    equipment = true, gold = 0, income = 0, experience = 0, portal = -1, fly = -1,
    mana = math.clamp(profile.ai_handicaps or 0, 0, 2), growth = 0,
    trade = true, rare = 80, ordinary = 120, lowTier = 2,
}

-- Each module has its own VM. Copy the numbers while the scenario input
-- is live, both for a new game and when the host reopens a saved one.
local function load(e: api.Scenario)
    local s = e.humanAI
    if not s.present then return end
    values.radius, values.lite = s.radius, s.lite
    values.necromancy, values.demonFarm, values.recover = s.necromancy, s.demonFarm, s.recover
    values.replaceSkills, values.replaceHeroes, values.hires = s.replaceSkills, s.replaceHeroes, s.hires
    values.troops, values.visible, values.upgrades = s.troops, s.visible, s.upgrades
    values.equipment, values.gold, values.income = s.equipment, s.gold, s.income
    values.experience, values.portal, values.fly = s.experience, s.portal, s.fly
    values.mana, values.growth = s.mana, s.growth
    values.trade, values.rare, values.ordinary = s.trade, s.rare, s.ordinary
end

-- Human AI owns these actions even when a companion module appears
-- separately in a custom profile.
local function active(e: api.Turn): boolean
    if profile.human_ai == nil or e.player < 0 or e.wallet.player ~= e.player then return false end
    local p = e.players[e.player]
    return p.alive and not p.human
end

-- ERM e-variables round after the individual operation, including
-- conversions of larger troop counts and hero experience.
local function single(value: number): number
    return (string.unpack("<f",string.pack("<f",value)) :: any) :: number
end

local function dresses(generated: boolean): boolean
    return profile.human_ai ~= nil and profile.ai_artifacts ~= nil and values.equipment
        and (generated or not values.lite)
end

return {values = values, load = load, active = active, single = single, dresses = dresses}
