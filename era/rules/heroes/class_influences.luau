--!strict
local E = require("../api/events")

local spell = table.freeze({
    quicksand = 10, landMine = 11, forceField = 12, earthquake = 14, magicArrow = 15,
    fireball = 21, deathRipple = 24, destroyUndead = 25, armageddon = 26,
    shield = 27, airShield = 28, fireShield = 29, protectAir = 30, protectFire = 31,
    protectWater = 32, protectEarth = 33, antiMagic = 34, dispel = 35, mirror = 36,
    cure = 37, resurrection = 38, animate = 39, sacrifice = 40, bless = 41,
    curse = 42, bloodlust = 43, precision = 44, weakness = 45, stoneSkin = 46,
    ray = 47, prayer = 48, mirth = 49, sorrow = 50, fortune = 51, misfortune = 52,
    haste = 53, slow = 54, slayer = 55, frenzy = 56, counterstrike = 58,
    berserk = 59, hypnotize = 60, forgetfulness = 61, blind = 62, teleport = 63,
    clone = 65, summonFire = 66, summonEarth = 67, summonWater = 68, summonAir = 69,
    paralyze = 74,
})

local function read(e: E.BattleEffects, side: number, index: number): number
    return if side == 0 then e.left[index] else e.right[index]
end

local function write(r: E.BattleEffectsResult, side: number, index: number, value: number)
    local edit = if side == 0 then r.left[index] else r.right[index]
    edit.write = true
    edit.value = value
end

local function command(r: E.BattleEffectsResult, target: number): E.EffectCommand
    local c = r.commands[r.count]
    r.count += 1
    c.target = target
    return c
end

local function give(r: E.BattleEffectsResult, target: number, id: number, turns: number, rank: number?): E.EffectCommand
    local c = command(r, target)
    c.op = "influence"
    c.spell = id
    c.value = math.clamp(turns, 0, 1000)
    c.rank = rank or 3
    return c
end

local function rank(team: E.DamageTeam, id: number): number
    return if team.leader.hero >= 0 then team.career.skills[id] else 0
end

return table.freeze({spell = spell, read = read, write = write, command = command, give = give, rank = rank})
