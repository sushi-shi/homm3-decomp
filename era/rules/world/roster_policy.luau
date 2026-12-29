--!strict
-- What the features that change towns, creatures and heroes ask about each
-- other. Each is one question with one answer for the whole scenario.
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local game = W.game

local Policy = {}

-- The creatures of the extension are there.
function Policy.expanded(): boolean
    return game:creature(C.creature.werewolf) ~= nil
end

-- Conflux plays as the neutral town.
function Policy.neutralTown(): boolean
    return G.enabled("neutral_town") and Policy.expanded()
end

-- Rampart trains Faerie and Diamond Dragons.
function Policy.rampartDragons(): boolean
    return G.enabled("rampart_dragons") and Policy.expanded()
end

-- The town's Phoenixes are its own, not those of the neutral town.
function Policy.birds(): boolean
    return G.enabled("conflux_birds") and not Policy.neutralTown()
end

-- The heroes start with other skills. The classes of the other mod bring
-- their own.
function Policy.heroes(): boolean
    return G.enabled("rebalanced_heroes") and not G.enabled("advanced_classes")
end

function Policy.estates(): boolean
    return G.enabled("town_estates") or G.enabled("estate_income")
end

function Policy.eagleEye(): boolean
    return G.enabled("eagle_eye_lessons") or G.enabled("counterspell")
end

function Policy.resistance(): boolean
    return G.enabled("disarm") or G.enabled("resistance_set")
end

return table.freeze(Policy)
