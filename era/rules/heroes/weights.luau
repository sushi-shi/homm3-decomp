--!strict
-- Content from ac_data and ids at 75e384802. Columns are warrior, mage, adventurer and mastery affinity.
local Id = require("../api/ids")
local weights: {[Id.Skill]: {number}} = {
    pathfinding = {3, 3, 7, 4},
    archery = {7, 2, 2, 1},
    logistics = {3, 2, 6, 4},
    scouting = {2, 2, 8, 4},
    diplomacy = {2, 2, 6, 4},
    navigation = {4, 2, 7, 4},
    leadership = {6, 4, 3, 1},
    wisdom = {1, 7, 3, 2},
    mysticism = {4, 6, 3, 2},
    luck = {6, 3, 4, 1},
    ballistics = {6, 4, 3, 1},
    eagleEye = {3, 4, 6, 4},
    necromancy = {4, 4, 4, 0},
    estates = {4, 2, 6, 4},
    fireMagic = {2, 6, 3, 2},
    airMagic = {2, 6, 3, 2},
    waterMagic = {2, 6, 3, 2},
    earthMagic = {1, 7, 2, 2},
    scholar = {3, 7, 3, 2},
    tactics = {7, 3, 2, 1},
    artillery = {6, 3, 3, 1},
    learning = {2, 3, 6, 4},
    offence = {8, 1, 1, 1},
    armorer = {7, 1, 2, 1},
    intelligence = {4, 7, 2, 2},
    sorcery = {1, 8, 2, 2},
    resistance = {6, 4, 3, 1},
    firstAid = {2, 2, 6, 4},
}
return table.freeze(weights)
