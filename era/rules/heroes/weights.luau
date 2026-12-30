--!strict
-- Content from ac_data and ids at 75e384802. Columns are warrior, mage, adventurer and mastery affinity.
local Id = require("../api/ids")
local C = require("../api/catalog")
local Basics = require("./career_basics")
local path = Basics.path
type Row = typeof({0 :: C.Amount, 0 :: C.Amount, 0 :: C.Amount, path.none :: Basics.Path})
local weights: {[Id.Skill]: Row} = {
    pathfinding = {3, 3, 7, path.explorer},
    archery = {7, 2, 2, path.warrior},
    logistics = {3, 2, 6, path.explorer},
    scouting = {2, 2, 8, path.explorer},
    diplomacy = {2, 2, 6, path.explorer},
    navigation = {4, 2, 7, path.explorer},
    leadership = {6, 4, 3, path.warrior},
    wisdom = {1, 7, 3, path.mage},
    mysticism = {4, 6, 3, path.mage},
    luck = {6, 3, 4, path.warrior},
    siegeBallistics = {6, 4, 3, path.warrior},
    eagleEye = {3, 4, 6, path.explorer},
    necromancy = {4, 4, 4, path.none},
    estates = {4, 2, 6, path.explorer},
    schoolOfFireMagic = {2, 6, 3, path.mage},
    schoolOfAirMagic = {2, 6, 3, path.mage},
    schoolOfWaterMagic = {2, 6, 3, path.mage},
    schoolOfEarthMagic = {1, 7, 2, path.mage},
    magicScholar = {3, 7, 3, path.mage},
    battleTactics = {7, 3, 2, path.warrior},
    battlefieldBallistics = {6, 3, 3, path.warrior},
    learning = {2, 3, 6, path.explorer},
    offense = {8, 1, 1, path.warrior},
    defense = {7, 1, 2, path.warrior},
    intelligence = {4, 7, 2, path.mage},
    sorcery = {1, 8, 2, path.mage},
    magicResistance = {6, 4, 3, path.warrior},
    firstAid = {2, 2, 6, path.explorer},
}
return table.freeze(weights)
