--!strict
local Commander = require("../api/commander")
local E = require("../api/events")

local class = table.freeze({
    paladin = 0, hierophant = 1, guardian = 2, succubus = 3, soulEater = 4,
    brute = 5, ogre = 6, shaman = 7, spirit = 8,
})
local stats = { "Attack", "Defense", "Health", "Damage", "Magic", "Speed" }

-- The fifteen talents correspond to the pairs of basic skills in order.
local talent = Commander.talent
local talents = {
    "Pierce defense", "Fear", "Maximum damage", "No retaliation", "Shooting",
    "Endless retaliation", "Attack all adjacent", "Fire Shield", "Block", "Double strike",
    "Paralysis", "Regeneration", "Death stare", "Charge", "Flight",
}

local roles = {
    { name = "Paladin", spell = 37, second = 41, innate = talent.unlimited },
    { name = "Hierophant", spell = 27, second = 49, innate = talent.shield },
    { name = "Temple Guardian", spell = 44, second = -1, innate = talent.shooting },
    { name = "Succubus", spell = 29, second = 43, innate = talent.flight },
    { name = "Soul Eater", spell = 39, second = -1, innate = talent.fear },
    { name = "Brute", spell = 43, second = 46, innate = talent.freeAttack },
    { name = "Ogre Leader", spell = 46, second = 58, innate = talent.block },
    { name = "Shaman", spell = 53, second = 51, innate = talent.stare },
    { name = "Astral Spirit", spell = 58, second = -1, innate = talent.pierce },
}

local function innate(faction: number): number
    return bit32.lshift(1, roles[faction + 1].innate)
end

local function talentName(id: number, enhanced: boolean): string
    if enhanced and id == talent.shield then return "Magic Mirror" end
    if enhanced and id == talent.stare then return "Poison" end
    return talents[id + 1]
end

local function wearing(c: E.Commander, item: number): boolean
    for i = 0, #c.equipment - 1 do
        if c.equipment[i] == item then return true end
    end
    return false
end

-- The stored level begins at zero, while the sheet displays levels 1 to 75.
local levels = {
    0, 1000, 2000, 3200, 4600, 6200, 8000, 10000, 12200, 14700,
    17500, 20600, 24320, 28784, 34140, 40567, 48279, 57533, 68637, 81961,
    97949, 117134, 140156, 167782, 200933, 240714, 288451, 345735, 414475, 496963,
    595948, 714730, 857268, 1028313, 1233567, 1479871, 1775435, 2130111, 2555722, 3066455,
    3679334, 4414788, 5297332, 6356384, 7627246, 9152280, 10982320, 13178368, 15813625, 18975933,
    22770702, 27324424, 32788890, 39346249, 47215079, 56657675, 67988790, 81586128, 97902933, 117483099,
    140979298, 169174736, 203009261, 243610691, 292332407, 350798469, 420957739, 505148863, 606178211, 727413428,
    872895688, 1047474816, 1256969772, 1508363724, 1810036464,
}

local function nextLevel(level: number): number
    return levels[level + 2] or 0
end

return table.freeze({
    class = class, stat = Commander.skill, stats = table.freeze(stats), talent = talent, roles = table.freeze(roles),
    innate = innate, talentName = talentName, has = Commander.has, wearing = wearing,
    trained = Commander.trained, nextLevel = nextLevel, maxLevel = #levels - 1, maxRank = 5,
})
