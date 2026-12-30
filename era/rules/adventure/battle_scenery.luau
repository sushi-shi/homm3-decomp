--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local W = require("../api/world")

local ground = C.ground
local magical: {[number]: string} = {
    [ground.magicPlains] = "Magi", [ground.cursedGround] = "Curs", [ground.holyGround] = "Holy",
    [ground.evilFog] = "Evil", [ground.cloverField] = "Clov", [ground.lucidPools] = "Luci",
    [ground.fieryFields] = "Fier", [ground.magicClouds] = "Clou",
}
local water = C.terrain.water

-- The name that a set of pictures shares, for what the armies meet at.
local function set(e: E.FieldChosen): string?
    local place = e.square.object
    local site = if place then place.site else 0
    if e.quick or e.town or site == C.object.town or e.terrain == C.terrain.rock then return nil end
    if not e.rival and place then
        if site == C.object.dragonCity then return "BnUt" end
        if site == C.object.creatureBank then return "BnNg" end
        if site == C.object.sepulcher then return "BnCr" end
        if site == C.object.mine and place.variant == C.mine.abandoned then return "GrMn" end
    elseif e.terrain == water then
        return nil
    end
    return magical[e.ground] or "Gr" .. tostring(e.terrain)
end

-- A set has a picture without a number and up to a hundred with one. The
-- ground of the place picks one, so a place keeps its picture.
local function choose(e: E.FieldChosen, r: E.FieldChosenResult)
    local name = set(e)
    if not name then return end
    local files: {string} = {}
    for i = -1, 99 do
        local file = "Bk" .. name .. (if i < 0 then "" else tostring(i)) .. ".pcx"
        if W.game:hasPicture(file) then table.insert(files, file) end
    end
    if #files > 0 then r.picture = files[1 + e.square.tile % #files] end
end

return table.freeze({choose = choose})
