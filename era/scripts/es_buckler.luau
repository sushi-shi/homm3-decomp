--!strict
-- ERA Scripts 281
local api = require("./api")
local ids = require("./ids")
local item = ids.artifact
local text = require("./english").es281

local function recipe(e: api.Combination, r: api.CombinationResult)
    if e.slot ~= 0 then return end
    r.product = item.blankShield
    r.count = 4
    r.parts[0] = item.swordOfHellfire
    r.parts[1] = item.shieldOfTheDamned
    r.parts[2] = item.hellstormHelmet
    r.parts[3] = item.breastplateOfBrimstone
end

local function equip(e: api.Artifact, r: api.ArtifactResult)
    if e.id == item.blankShield then
        for n = 0, 3 do r.stats[n] = 2 end
        r.spell = ids.spell.dimensionDoor
        r.freeAttack = true
    end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.id ~= item.blankShield then return end
    if e.kind == "artifactName" then r.text = text.name end
    if e.kind == "artifact" then r.text = text.desc end
end

return { onCombination = recipe, onArtifact = equip, onDescription = describe }
