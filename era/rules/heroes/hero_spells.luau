--!strict
-- Spellbook order. Creature abilities follow the four elemental summons.
local spells = table.freeze({
    summonBoat = 0, scuttleBoat = 1, waterWalk = 7, townPortal = 9,
    quicksand = 10, landMine = 11, forceField = 12, fireWall = 13,
    magicArrow = 15, fireball = 21, inferno = 22, deathRipple = 24,
    destroyUndead = 25, armageddon = 26, shield = 27, airShield = 28, fireShield = 29,
    dispel = 35, resurrection = 38, animateDead = 39, sacrifice = 40,
    curse = 42, precision = 44, stoneSkin = 46, misfortune = 52, slow = 54,
    slayer = 55, titanBolt = 57, hypnotize = 60,
    teleport = 63, removeObstacle = 64, clone = 65,
    fire = 66, earth = 67, water = 68, air = 69,
})

local function elemental(id: number): boolean
    return id >= spells.fire and id <= spells.air
end

return table.freeze({id = spells, elemental = elemental})
