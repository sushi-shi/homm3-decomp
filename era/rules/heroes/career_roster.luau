--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local Careers = require("./careers")
local Commanders = require("./commanders")
local Kind = require("./hero_armies").specialty
local A = require("./career_basics")
local S, U, I = C.skill, C.creature, C.item

type Lesson = {id: C.Skill, rank: C.Mastery}
type Recruits = {slot: number, unit: C.Creature, low: number, high: number}
type Template = {skills: {Lesson}?, book: boolean?, spell: C.Spell?, troops: {Recruits}?}
type Preset = {
    skills: {Lesson}?, spells: {{id: C.Spell, known: boolean}}?, primary: {number}?,
    gear: {C.Item}?, troops: {Recruits}?, grandmaster: C.Skill?,
    ability: number?, -- one of `Commanders.talent`
}

local function skill(id: C.Skill, rank: C.Mastery): Lesson
    return {id = id, rank = rank}
end

local function stack(slot: number, unit: C.Creature, low: number, high: number): Recruits
    return {slot = slot, unit = unit, low = low, high = high}
end

-- Story templates replace the pair of starting skills as a unit.
local templates: {[C.Hero]: Template} = {
    [3] = {skills = {skill(S.navigation, 1), skill(S.diplomacy, 1)}},
    [4] = {skills = {skill(S.estates, 1), skill(S.leadership, 1)}},
    [5] = {troops = {stack(2, U.swordsman, 2, 3)}},
    [8] = {skills = {skill(S.eagleEye, 1), skill(S.firstAid, 1)}},
    [9] = {skills = {skill(S.schoolOfWaterMagic, 1), skill(S.diplomacy, 1)}},
    [10] = {skills = {skill(S.wisdom, 1), skill(S.schoolOfWaterMagic, 1)}},
    [11] = {skills = {skill(S.mysticism, 1), skill(S.schoolOfWaterMagic, 1)}},
    [12] = {skills = {skill(S.wisdom, 1), skill(S.mysticism, 1)}},
    [13] = {skills = {skill(S.wisdom, 1), skill(S.schoolOfWaterMagic, 1)}},
    [14] = {skills = {skill(S.wisdom, 1), skill(S.learning, 1)}},
    [15] = {skills = {skill(S.eagleEye, 1), skill(S.learning, 1)}},
    [18] = {skills = {skill(S.navigation, 1), skill(S.eagleEye, 1)}},
    [23] = {skills = {skill(S.logistics, 1), skill(S.scouting, 1)}},
    [24] = {skills = {skill(S.wisdom, 3), skill(S.magicScholar, 1)}, book = true, spell = 16},
    [25] = {
        skills = {skill(S.wisdom, 1), skill(S.schoolOfWaterMagic, 1)},
        book = true,
        spell = 16,
        troops = {stack(1, U.firstAidTent, 1, 2)},
    },
    [27] = {skills = {skill(S.diplomacy, 1), skill(S.firstAid, 1)}, book = true, spell = 28},
    [28] = {skills = {skill(S.wisdom, 1), skill(S.schoolOfWaterMagic, 1)}},
    [29] = {skills = {skill(S.diplomacy, 1), skill(S.mysticism, 1)}, book = true, spell = 43},
    [31] = {skills = {skill(S.offense, 1), skill(S.defense, 1)}, book = false, troops = {stack(2, U.pegasus, 2, 3)}},
    [33] = {skills = {skill(S.magicScholar, 1), skill(S.sorcery, 1)}, book = true, spell = 17},
    [35] = {skills = {skill(S.schoolOfEarthMagic, 1), skill(S.defense, 1)}},
    [36] = {skills = {skill(S.archery, 1), skill(S.battleTactics, 1)}, book = false},
    [37] = {skills = {skill(S.luck, 1), skill(S.magicResistance, 1)}},
    [38] = {
        skills = {skill(S.archery, 1), skill(S.schoolOfAirMagic, 1)},
        book = true,
        spell = 44,
        troops = {stack(0, U.masterGremlin, 20, 30), stack(1, U.masterGremlin, 20, 30), stack(2, U.masterGremlin, 20, 30)},
    },
    [39] = {skills = {skill(S.leadership, 1), skill(S.intelligence, 1)}, troops = {stack(2, U.genie, 1, 1)}},
    [43] = {skills = {skill(S.diplomacy, 1), skill(S.learning, 1)}},
    [44] = {
        skills = {skill(S.archery, 1), skill(S.wisdom, 1)},
        book = true,
        spell = 28,
        troops = {stack(0, U.apprenticeGremlin, 26, 38), stack(1, U.stoneGolem, 5, 9), stack(2, U.mage, 3, 7)},
    },
    [45] = {skills = {skill(S.wisdom, 1), skill(S.mysticism, 1)}},
    [46] = {skills = {skill(S.schoolOfAirMagic, 1), skill(S.battlefieldBallistics, 1)}, troops = {stack(1, U.ballista, 1, 2)}},
    [47] = {skills = {skill(S.diplomacy, 1), skill(S.estates, 1)}},
    [48] = {skills = {skill(S.scouting, 1), skill(S.learning, 1)}, troops = {stack(2, U.hellHound, 4, 6)}},
    [49] = {skills = {skill(S.leadership, 1), skill(S.wisdom, 1)}},
    [50] = {troops = {stack(2, U.singleHornedDemon, 3, 4)}},
    [52] = {skills = {skill(S.diplomacy, 1), skill(S.estates, 1)}},
    [55] = {troops = {stack(2, U.pitFiend, 2, 2)}},
    [57] = {book = true, spell = 22},
    [59] = {skills = {skill(S.schoolOfWaterMagic, 1), skill(S.sorcery, 1)}},
    [60] = {skills = {skill(S.pathfinding, 1), skill(S.diplomacy, 1)}},
    [61] = {skills = {skill(S.schoolOfFireMagic, 1), skill(S.battleTactics, 1)}},
    [62] = {book = true, spell = 15},
    [63] = {skills = {skill(S.mysticism, 1), skill(S.schoolOfFireMagic, 1)}},
    [65] = {troops = {stack(2, U.vampire, 2, 3)}},
    [66] = {troops = {stack(2, U.lich, 1, 2)}},
    [67] = {troops = {stack(2, U.wight, 4, 6)}},
    [74] = {book = true, spell = 15},
    [75] = {skills = {skill(S.necromancy, 1), skill(S.schoolOfEarthMagic, 1)}},
    [76] = {book = true, spell = 39},
    [77] = {skills = {skill(S.necromancy, 1), skill(S.schoolOfEarthMagic, 1)}},
    [78] = {skills = {skill(S.necromancy, 1), skill(S.learning, 1)}},
    [79] = {skills = {skill(S.logistics, 1), skill(S.necromancy, 1)}, book = true, spell = 50},
    [80] = {troops = {stack(2, U.harpy, 3, 5)}},
    [81] = {skills = {skill(S.offense, 1), skill(S.battlefieldBallistics, 1)}},
    [82] = {troops = {stack(2, U.minotaur, 1, 1)}},
    [83] = {troops = {stack(2, U.beholder, 4, 6)}},
    [84] = {skills = {skill(S.archery, 1), skill(S.estates, 1)}, troops = {stack(2, U.medusa, 2, 3)}},
    [85] = {skills = {skill(S.logistics, 1), skill(S.estates, 1)}},
    [88] = {skills = {skill(S.wisdom, 1), skill(S.schoolOfAirMagic, 1)}, book = true, spell = 69},
    [90] = {book = true, spell = 15},
    [91] = {skills = {skill(S.wisdom, 1), skill(S.schoolOfEarthMagic, 1)}},
    [92] = {skills = {skill(S.wisdom, 1), skill(S.schoolOfEarthMagic, 1)}},
    [93] = {skills = {skill(S.schoolOfEarthMagic, 1), skill(S.intelligence, 1)}},
    [94] = {skills = {skill(S.estates, 2)}, book = true, spell = 43},
    [95] = {skills = {skill(S.schoolOfEarthMagic, 1), skill(S.battleTactics, 1)}},
    [96] = {skills = {skill(S.archery, 1), skill(S.offense, 1)}},
    [97] = {skills = {skill(S.battlefieldBallistics, 1), skill(S.offense, 1)}},
    [99] = {troops = {stack(2, U.roc, 1, 1)}},
    [101] = {troops = {stack(2, U.ogre, 2, 3)}},
    [104] = {book = true, spell = 16},
    [105] = {skills = {skill(S.leadership, 1), skill(S.battleTactics, 1)}, book = true, spell = 15},
    [106] = {
        skills = {skill(S.logistics, 1), skill(S.scouting, 1)},
        book = true,
        spell = 46,
        troops = {stack(1, U.firstAidTent, 1, 2)},
    },
    [107] = {skills = {skill(S.schoolOfAirMagic, 1), skill(S.offense, 1)}},
    [108] = {skills = {skill(S.schoolOfAirMagic, 1), skill(S.battlefieldBallistics, 1)}, troops = {stack(1, U.ballista, 1, 2)}},
    [109] = {skills = {skill(S.scouting, 1), skill(S.eagleEye, 1)}},
    [110] = {skills = {skill(S.wisdom, 1), skill(S.schoolOfFireMagic, 1)}, book = true, spell = 56},
    [111] = {skills = {skill(S.schoolOfAirMagic, 1), skill(S.sorcery, 1)}, book = true, spell = 17},
    [112] = {troops = {stack(2, U.basilisk, 2, 3)}},
    [114] = {troops = {stack(2, U.primitiveLizardman, 5, 8)}},
    [116] = {troops = {stack(2, U.copperGorgon, 1, 1)}},
    [117] = {troops = {stack(2, U.serpentFly, 4, 6)}},
    [118] = {skills = {skill(S.battleTactics, 1), skill(S.battlefieldBallistics, 1)}},
    [120] = {skills = {skill(S.schoolOfFireMagic, 1), skill(S.schoolOfWaterMagic, 1)}, book = true, spell = 29},
    [122] = {skills = {skill(S.pathfinding, 1), skill(S.navigation, 1)}},
    [123] = {skills = {skill(S.firstAid, 2)}},
    [124] = {skills = {skill(S.pathfinding, 1), skill(S.logistics, 1)}},
    [125] = {skills = {skill(S.schoolOfWaterMagic, 1), skill(S.sorcery, 1)}},
    [127] = {skills = {skill(S.luck, 2)}, book = true, spell = 51},
    [129] = {skills = {skill(S.schoolOfEarthMagic, 2)}, book = true, spell = 67},
    [130] = {skills = {skill(S.siegeBallistics, 1), skill(S.battlefieldBallistics, 1)}},
    [133] = {troops = {stack(2, U.earthElemental, 1, 1)}},
    [134] = {troops = {stack(2, U.fireElemental, 2, 3)}},
    [135] = {troops = {stack(2, U.waterElemental, 4, 6)}},
    [137] = {skills = {skill(S.luck, 1), skill(S.schoolOfAirMagic, 1)}},
    [138] = {skills = {skill(S.schoolOfWaterMagic, 1), skill(S.sorcery, 1)}},
    [139] = {skills = {skill(S.schoolOfEarthMagic, 1), skill(S.firstAid, 1)}, troops = {stack(1, U.firstAidTent, 1, 2)}},
    [140] = {book = true, spell = 21},
    [141] = {
        skills = {skill(S.siegeBallistics, 1), skill(S.battleTactics, 1)},
        book = true,
        spell = 11,
        troops = {stack(2, U.airElemental, 5, 7)},
    },
    [142] = {skills = {skill(S.learning, 3)}},
    [143] = {skills = {skill(S.diplomacy, 1), skill(S.estates, 1)}},
}

-- Presets patch the first instance before any map-specific overrides.
-- Rank zero removes the skill, and a false known flag forgets the spell.
local presets: {[C.Hero]: Preset} = {
    [3] = {skills = {skill(S.learning, 0), skill(S.leadership, 0), skill(S.diplomacy, 1)}},
    [4] = {ability = 11},
    [5] = {troops = {stack(2, U.swordsman, 2, 3)}},
    [8] = {skills = {skill(S.eagleEye, 1), skill(S.wisdom, 0)}},
    [9] = {skills = {skill(S.schoolOfWaterMagic, 1), skill(S.wisdom, 0), skill(S.leadership, 0)}},
    [10] = {skills = {skill(S.estates, 0), skill(S.schoolOfWaterMagic, 1)}},
    [11] = {skills = {skill(S.mysticism, 1), skill(S.schoolOfWaterMagic, 1), skill(S.wisdom, 0)}, primary = {0, 0, 2, 3}},
    [12] = {troops = {stack(2, U.monk, 1, 1)}},
    [13] = {skills = {skill(S.eagleEye, 0), skill(S.schoolOfWaterMagic, 1)}},
    [15] = {skills = {skill(S.wisdom, 0), skill(S.intelligence, 0), skill(S.eagleEye, 1), skill(S.learning, 1)}},
    [17] = {troops = {stack(2, U.centaur, 15, 15)}},
    [18] = {skills = {skill(S.eagleEye, 1), skill(S.navigation, 1), skill(S.archery, 0)}},
    [19] = {troops = {stack(2, U.treefolk, 1, 1)}},
    [21] = {troops = {stack(2, U.woodElf, 4, 6)}},
    [23] = {skills = {skill(S.scouting, 1), skill(S.archery, 0)}},
    [24] = {skills = {skill(S.wisdom, 3)}, spells = {{id = 55, known = false}, {id = 16, known = true}}},
    [25] = {
        skills = {skill(S.wisdom, 1), skill(S.siegeBallistics, 0), skill(S.schoolOfWaterMagic, 1)},
        spells = {{id = 37, known = true}},
        primary = {0, 2, 3, 2},
        gear = {I.firstAidTent},
    },
    [27] = {skills = {skill(S.firstAid, 1), skill(S.diplomacy, 1), skill(S.wisdom, 0)}},
    [28] = {skills = {skill(S.eagleEye, 0), skill(S.schoolOfWaterMagic, 1)}},
    [29] = {
        skills = {skill(S.wisdom, 0), skill(S.diplomacy, 1)},
        spells = {{id = 51, known = false}, {id = 43, known = true}},
    },
    [31] = {
        skills = {skill(S.offense, 1), skill(S.wisdom, 0), skill(S.defense, 1), skill(S.scouting, 0)},
        troops = {stack(2, U.pegasus, 2, 3)},
    },
    [33] = {
        skills = {skill(S.magicScholar, 1), skill(S.sorcery, 1)},
        spells = {{id = 15, known = false}, {id = 17, known = true}},
    },
    [35] = {skills = {skill(S.schoolOfEarthMagic, 1), skill(S.magicScholar, 0)}},
    [36] = {skills = {skill(S.archery, 1), skill(S.mysticism, 0)}, ability = 8},
    [37] = {skills = {skill(S.magicScholar, 0), skill(S.luck, 1)}},
    [38] = {
        skills = {skill(S.mysticism, 0), skill(S.offense, 0), skill(S.archery, 1), skill(S.schoolOfAirMagic, 1)},
        primary = {0, 1, 1, 2},
        troops = {stack(0, U.masterGremlin, 20, 30), stack(1, U.masterGremlin, 30, 40), stack(2, U.masterGremlin, 30, 40)},
    },
    [39] = {skills = {skill(S.magicScholar, 0), skill(S.leadership, 1)}, troops = {stack(2, U.genie, 1, 1)}},
    [40] = {primary = {0, 0, 4, 3}},
    [42] = {skills = {skill(S.eagleEye, 0), skill(S.schoolOfAirMagic, 1)}},
    [43] = {skills = {skill(S.wisdom, 0), skill(S.intelligence, 0), skill(S.diplomacy, 1), skill(S.learning, 1)}},
    [45] = {skills = {skill(S.mysticism, 1), skill(S.wisdom, 1), skill(S.sorcery, 0)}},
    [46] = {
        skills = {skill(S.schoolOfAirMagic, 1), skill(S.leadership, 0), skill(S.wisdom, 0), skill(S.battlefieldBallistics, 1), skill(S.diplomacy, 0)},
        gear = {I.ballista},
    },
    [47] = {
        skills = {skill(S.leadership, 0), skill(S.wisdom, 0), skill(S.magicScholar, 0), skill(S.estates, 1), skill(S.diplomacy, 1)},
    },
    [48] = {skills = {skill(S.learning, 1), skill(S.scouting, 1)}, troops = {stack(2, U.hellHound, 4, 6)}},
    [49] = {skills = {skill(S.magicScholar, 0), skill(S.leadership, 1)}},
    [50] = {troops = {stack(2, U.singleHornedDemon, 3, 4)}},
    [52] = {skills = {skill(S.magicScholar, 0), skill(S.offense, 0), skill(S.estates, 1), skill(S.diplomacy, 1)}},
    [55] = {troops = {stack(2, U.pitFiend, 2, 2)}},
    [57] = {primary = {1, 1, 1, 2}},
    [60] = {skills = {skill(S.wisdom, 0), skill(S.pathfinding, 1), skill(S.diplomacy, 1), skill(S.learning, 0)}},
    [61] = {skills = {skill(S.schoolOfFireMagic, 1), skill(S.battleTactics, 1), skill(S.wisdom, 0), skill(S.eagleEye, 0)}},
    [62] = {spells = {{id = 15, known = true}, {id = 46, known = false}}},
    [63] = {skills = {skill(S.schoolOfFireMagic, 1), skill(S.leadership, 0), skill(S.mysticism, 1), skill(S.wisdom, 0)}},
    [65] = {troops = {stack(2, U.vampire, 2, 3)}},
    [66] = {troops = {stack(2, U.lich, 1, 1)}},
    [67] = {troops = {stack(2, U.wight, 4, 6)}},
    [74] = {spells = {{id = 15, known = true}, {id = 54, known = false}}},
    [75] = {skills = {skill(S.eagleEye, 0), skill(S.schoolOfEarthMagic, 1)}},
    [76] = {spells = {{id = 39, known = true}, {id = 46, known = false}}},
    [77] = {skills = {skill(S.schoolOfEarthMagic, 1), skill(S.learning, 0)}},
    [78] = {skills = {skill(S.necromancy, 1), skill(S.learning, 1)}},
    [79] = {skills = {skill(S.logistics, 1), skill(S.learning, 0), skill(S.intelligence, 0)}},
    [80] = {troops = {stack(2, U.harpy, 3, 5)}},
    [81] = {gear = {I.ballista, I.ammoCart, I.firstAidTent}},
    [82] = {troops = {stack(2, U.minotaur, 1, 1)}},
    [83] = {troops = {stack(2, U.beholder, 4, 6)}},
    [84] = {skills = {skill(S.estates, 1), skill(S.archery, 1), skill(S.offense, 0)}, troops = {stack(2, U.medusa, 2, 3)}},
    [85] = {skills = {skill(S.estates, 1), skill(S.battleTactics, 0)}},
    [88] = {
        skills = {skill(S.magicScholar, 0), skill(S.schoolOfAirMagic, 1)},
        spells = {{id = 69, known = true}, {id = 38, known = false}},
        primary = {0, 1, 2, 2},
    },
    [90] = {spells = {{id = 15, known = true}, {id = 43, known = false}}},
    [91] = {skills = {skill(S.wisdom, 1), skill(S.schoolOfEarthMagic, 1)}, primary = {0, 0, 2, 3}},
    [92] = {skills = {skill(S.eagleEye, 0), skill(S.schoolOfEarthMagic, 1)}},
    [93] = {skills = {skill(S.schoolOfEarthMagic, 1), skill(S.intelligence, 1), skill(S.wisdom, 0), skill(S.scouting, 0)}},
    [94] = {
        skills = {skill(S.estates, 2), skill(S.wisdom, 0), skill(S.intelligence, 0), skill(S.scouting, 0)},
        spells = {{id = 43, known = true}, {id = 30, known = false}},
    },
    [95] = {skills = {skill(S.schoolOfEarthMagic, 1), skill(S.learning, 0), skill(S.battleTactics, 1), skill(S.wisdom, 0)}},
    [96] = {skills = {skill(S.archery, 1), skill(S.siegeBallistics, 0)}},
    [97] = {skills = {skill(S.battlefieldBallistics, 1), skill(S.offense, 1)}},
    [99] = {troops = {stack(2, U.roc, 1, 1)}},
    [101] = {troops = {stack(2, U.ogre, 2, 3)}},
    [104] = {spells = {{id = 16, known = true}, {id = 43, known = false}}},
    [105] = {skills = {skill(S.battleTactics, 1), skill(S.wisdom, 0)}, ability = 6},
    [106] = {skills = {skill(S.scouting, 1), skill(S.wisdom, 0)}, gear = {I.firstAidTent}},
    [107] = {skills = {skill(S.schoolOfAirMagic, 1), skill(S.battleTactics, 0), skill(S.offense, 1), skill(S.wisdom, 0)}},
    [108] = {skills = {skill(S.schoolOfAirMagic, 1), skill(S.wisdom, 0)}, gear = {I.ballista}},
    [109] = {skills = {skill(S.wisdom, 0), skill(S.scouting, 1), skill(S.offense, 0), skill(S.eagleEye, 1)}},
    [110] = {
        skills = {skill(S.eagleEye, 0), skill(S.schoolOfFireMagic, 1)},
        spells = {{id = 30, known = false}, {id = 56, known = true}},
        primary = {1, 1, 1, 2},
    },
    [111] = {
        skills = {skill(S.wisdom, 0), skill(S.magicResistance, 0), skill(S.schoolOfAirMagic, 1), skill(S.sorcery, 1)},
        spells = {{id = 43, known = false}, {id = 17, known = true}},
    },
    [112] = {troops = {stack(3, U.basilisk, 2, 3)}},
    [114] = {troops = {stack(3, U.primitiveLizardman, 5, 8)}},
    [116] = {troops = {stack(3, U.copperGorgon, 1, 1)}},
    [117] = {troops = {stack(3, U.serpentFly, 4, 6)}},
    [118] = {skills = {skill(S.defense, 0), skill(S.battleTactics, 1)}},
    [120] = {
        skills = {skill(S.schoolOfFireMagic, 1), skill(S.schoolOfWaterMagic, 1), skill(S.wisdom, 0)},
        spells = {{id = 29, known = true}},
    },
    [122] = {skills = {skill(S.navigation, 1), skill(S.pathfinding, 1), skill(S.wisdom, 0)}},
    [123] = {skills = {skill(S.firstAid, 2), skill(S.wisdom, 0)}},
    [124] = {skills = {skill(S.wisdom, 0), skill(S.learning, 0), skill(S.pathfinding, 1), skill(S.logistics, 1)}},
    [125] = {
        skills = {skill(S.schoolOfWaterMagic, 1), skill(S.wisdom, 0)},
        spells = {{id = 20, known = true}, {id = 27, known = false}},
    },
    [127] = {
        skills = {skill(S.luck, 2), skill(S.eagleEye, 0), skill(S.wisdom, 0)},
        spells = {{id = 46, known = false}},
        primary = {1, 1, 2, 2},
    },
    [129] = {
        skills = {skill(S.estates, 0), skill(S.battleTactics, 0), skill(S.schoolOfEarthMagic, 2)},
        spells = {{id = 67, known = true}},
        primary = {0, 0, 1, 3},
        gear = {I.spellbook},
    },
    [130] = {skills = {skill(S.siegeBallistics, 1), skill(S.offense, 0)}, primary = {0, 0, 1, 1}},
    [133] = {troops = {stack(2, U.earthElemental, 1, 1)}},
    [134] = {troops = {stack(2, U.fireElemental, 2, 3)}},
    [135] = {troops = {stack(2, U.waterElemental, 4, 6)}},
    [137] = {skills = {skill(S.luck, 1), skill(S.wisdom, 0)}},
    [138] = {skills = {skill(S.sorcery, 1), skill(S.wisdom, 0)}, primary = {0, 0, 2, 2}},
    [139] = {skills = {skill(S.firstAid, 1), skill(S.wisdom, 0)}, gear = {I.firstAidTent}},
    [140] = {spells = {{id = 43, known = false}, {id = 21, known = true}}},
    [141] = {
        skills = {skill(S.wisdom, 0), skill(S.schoolOfAirMagic, 0), skill(S.battleTactics, 1), skill(S.siegeBallistics, 1)},
        primary = {2, 1, 1, 1},
        troops = {stack(2, U.airElemental, 5, 7)},
    },
    [142] = {skills = {skill(S.wisdom, 0), skill(S.schoolOfWaterMagic, 0), skill(S.learning, 3)}},
    [143] = {skills = {skill(S.wisdom, 0), skill(S.schoolOfEarthMagic, 0), skill(S.diplomacy, 1), skill(S.estates, 1)}},
    [145] = {grandmaster = S.schoolOfFireMagic},
}

local specialties: {[C.Hero]: {kind: C.Specialty, target: number}} = {
    [4] = {kind = 3, target = 2},
    [13] = {kind = 0, target = S.schoolOfWaterMagic},
    [24] = {kind = 0, target = S.wisdom},
    [28] = {kind = 0, target = S.schoolOfWaterMagic},
    [29] = {kind = 0, target = S.diplomacy},
    [33] = {kind = 0, target = S.magicScholar},
    [36] = {kind = 3, target = 2},
    [38] = {kind = 1, target = U.apprenticeGremlin},
    [42] = {kind = 0, target = S.schoolOfAirMagic},
    [43] = {kind = 0, target = S.diplomacy},
    [48] = {kind = 0, target = S.scouting},
    [57] = {kind = 3, target = 22},
    [60] = {kind = 0, target = S.pathfinding},
    [63] = {kind = 3, target = 57},
    [70] = {kind = 0, target = S.offense},
    [75] = {kind = 0, target = S.schoolOfEarthMagic},
    [78] = {kind = 0, target = S.learning},
    [84] = {kind = 1, target = U.medusa},
    [88] = {kind = 3, target = 69},
    [92] = {kind = 0, target = S.schoolOfEarthMagic},
    [94] = {kind = 0, target = S.estates},
    [105] = {kind = 3, target = 2},
    [109] = {kind = 0, target = S.scouting},
    [110] = {kind = 0, target = S.schoolOfFireMagic},
    [111] = {kind = 3, target = 17},
    [118] = {kind = 0, target = S.battleTactics},
    [124] = {kind = 0, target = S.pathfinding},
    [127] = {kind = 0, target = S.luck},
    [128] = {kind = 3, target = 2},
    [129] = {kind = 3, target = 67},
    [130] = {kind = 1, target = U.firebird},
    [131] = {kind = 0, target = S.battleTactics},
    [132] = {kind = 1, target = U.psychicElemental},
    [133] = {kind = 1, target = U.earthElemental},
    [134] = {kind = 1, target = U.fireElemental},
    [135] = {kind = 1, target = U.waterElemental},
    [140] = {kind = 3, target = 21},
    [141] = {kind = 1, target = U.airElemental},
    [142] = {kind = 0, target = S.learning},
    [145] = {kind = 0, target = S.schoolOfFireMagic},
    [146] = {kind = 1, target = U.swordsman},
    [149] = {kind = 1, target = U.youngBehemoth},
    [150] = {kind = 1, target = U.blackKnight},
    [152] = {kind = 1, target = U.swordsman},
    [155] = {kind = 1, target = U.devil},
}

-- By the numbers of the heroes, from 1.
local pictures: {C.SpecialtyPicture} = {
    0, 160, 161, 3, 274, 162, 6, 164, 8, 9, 10, 11,
    163, 305, 14, 15, 16, 169, 15, 172, 20, 170, 173, 23,
    304, 25, 26, 8, 305, 295, 30, 171, 178, 301, 179, 16,
    276, 182, 177, 39, 40, 41, 292, 295, 180, 45, 46, 15,
    302, 190, 188, 185, 15, 186, 6, 189, 26, 57, 41, 10,
    300, 338, 62, 317, 193, 195, 196, 194, 197, 69, 102, 192,
    72, 73, 62, 296, 76, 77, 298, 156, 201, 6, 205, 202,
    204, 23, 206, 200, 308, 41, 62, 91, 296, 73, 4, 77,
    214, 6, 211, 213, 209, 212, 102, 210, 62, 281, 23, 46,
    108, 302, 145, 315, 219, 216, 217, 16, 220, 218, 303, 221,
    10, 41, 3, 8, 300, 62, 26, 299, 282, 322, 232, 303,
    231, 230, 229, 228, 136, 46, 138, 77, 140, 227, 298, 15,
    144, 145, 162, 147, 148, 215, 197, 151, 162, 151, 212, 191,
}

local function template(_: E.Configuring, _r: E.ConfiguringResult)
    local rules = W.game.rules
    for id = 0, 155 do
        rules:admit(id)
        local hero = templates[id]
        if not hero then continue end
        if hero.skills then
            local first, second = hero.skills[1], hero.skills[2]
            rules:openSkills(id, if first then first.id else -1, if first then first.rank else 0,
                if second then second.id else -1, if second then second.rank else 0)
        end
        if hero.book ~= nil then rules:openBook(id, hero.book, hero.spell or -1) end
        for _, troop in ipairs(hero.troops or {}) do
            rules:openTroops(id, troop.slot + 1, troop.unit, troop.low, troop.high)
        end
    end
end

-- The settings of the map follow, so its own skills, troops and spells for
-- a hero win.
local function preset(_: E.MapRead, _r: E.MapReadResult)
    for _, hero in ipairs(W.game.heroes) do
        local change = presets[hero.id]
        if not change then continue end
        for _, lesson in ipairs(change.skills or {}) do hero:setSkill(lesson.id, lesson.rank) end
        if not G.enabled("remagic") then
            for _, spell in ipairs(change.spells or {}) do
                if spell.known then hero:teach(spell.id) else hero:forget(spell.id) end
            end
            for i, value in ipairs(change.primary or {}) do hero:setPrimary(i - 1, value) end
        end
        for _, id in ipairs(change.gear or {}) do
            if not hero:wears(id) then hero:equip(id) end
        end
        if change.grandmaster then Careers.rank[change.grandmaster]:set(hero, 2) end
        local chief = if change.ability then Commanders.of(hero) else nil
        if chief then
            chief.abilities = bit32.bor(chief.abilities, bit32.lshift(1, assert(change.ability)))
            Commanders.save(hero, chief)
        end
        for _, troop in ipairs(change.troops or {}) do
            hero.army:set(troop.slot + 1, troop.unit, G.roll(troop.low, troop.high))
        end
    end
end

local function champions(_: E.Configuring, _r: E.ConfiguringResult)
    local rules = W.game.rules
    for i, picture in ipairs(pictures) do
        local hero = i - 1
        local change = specialties[hero]
        if change then rules:specialty(hero, change.kind, change.target, -1, -1, 0, 0, 0) end
        rules:specialtyPicture(hero, picture)
    end
end

local intervals = {16, 15, 13, 12, 10, 7, 5}
local function specialist(level: number, tier: number, attack: number, defense: number)
    local grade = math.clamp(tier, 0, 6) + 1
    local experience = math.max(1, level)
    local function bonus(stat: number): number
        local growth = math.modf(experience * stat / (20 * grade))
        return A.amount(experience // 7 + 2 + growth, 1000)
    end
    return {
        attack = bonus(attack), defense = bonus(defense),
        damage = experience // intervals[grade], health = experience + 9,
    }
end

local function specialty(e: E.TroopStats, r: E.TroopStatsResult)
    local hero, creature = assert(e.hero), assert(e.creature)
    if not e.specialty or hero.specialty ~= Kind.troops or creature:is(C.trait.siegeWeapon) or G.enabled("creature_specialists") then
        return
    end
    r.replaced = true
    -- Upgrades inherit the specialty's original tier and combat skills.
    if hero.specialtySubject == U.firebird then
        r.health += math.clamp(2 * hero.level - 52, 0, 10000000)
        return
    end
    local original = assert(W.game:creature(hero.specialtySubject))
    local training = specialist(hero.level, original.tier - 1, original.attack, original.defense)
    local damage = math.min(1000, training.damage)
    r.attack += training.attack
    r.defense += training.defense
    r.low += damage
    r.high += damage
    r.health += math.min(10000000, A.percent(r.health, training.health))
    r.speed += 1
end

return table.freeze({
    template = template, preset = preset, champions = champions, specialty = specialty,
    specialist = specialist,
})
