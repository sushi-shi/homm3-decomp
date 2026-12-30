--!strict
-- Content from ac_data and ids at 75e384802. Columns are warrior, mage, adventurer and mastery affinity.
local Id = require("../api/ids")
local C = require("../api/catalog")
local Basics = require("./career_basics")
type Row = typeof({0 :: C.Amount, 0 :: C.Amount, 0 :: C.Amount, Basics.path.none :: Basics.Path})
local weights: {[Id.Skill]: Row} = {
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
    siegeBallistics = {6, 4, 3, 1},
    eagleEye = {3, 4, 6, 4},
    necromancy = {4, 4, 4, 0},
    estates = {4, 2, 6, 4},
    schoolOfFireMagic = {2, 6, 3, 2},
    schoolOfAirMagic = {2, 6, 3, 2},
    schoolOfWaterMagic = {2, 6, 3, 2},
    schoolOfEarthMagic = {1, 7, 2, 2},
    magicScholar = {3, 7, 3, 2},
    battleTactics = {7, 3, 2, 1},
    battlefieldBallistics = {6, 3, 3, 1},
    learning = {2, 3, 6, 4},
    offense = {8, 1, 1, 1},
    defense = {7, 1, 2, 1},
    intelligence = {4, 7, 2, 2},
    sorcery = {1, 8, 2, 2},
    magicResistance = {6, 4, 3, 1},
    firstAid = {2, 2, 6, 4},
}
return table.freeze(weights)
