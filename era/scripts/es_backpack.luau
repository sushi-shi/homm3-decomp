--!strict
--@option 727
-- ERA Scripts 727
local api = require("./api")
local item = require("./ids").artifact
local say = require("./text_es727").say

local function resource(id: number): boolean
    if api.profile.advanced_classes~=nil then return false end
    return (id >= item.everflowingCrystalCloak and id <= item.endlessPurseOfGold) or id == item.cornucopia
end

local function traits(e: api.Artifact, r: api.ArtifactResult)
    if resource(e.id) then r.backpackIncome = true end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "artifact" and (resource(e.id) or e.id == item.equestriansGloves or
        e.id == item.necklaceOfOceanGuidance or e.id == item.bootsOfSpeed) then
        r.text ..= say("es.727.desc")
    end
end

local function travel(e: api.Backpack, r: api.BackpackResult)
    if not e.water then
        if e.gloves then r.movement += 300 end
        if e.boots then r.movement += 600 end
    elseif e.admiral then
        r.movement += 1500
    else
        if e.captain then r.movement += 500 end
        if e.necklace then r.movement += 1000 end
    end
end

return { onArtifact = traits, onDescription = describe, onBackpack = travel }
