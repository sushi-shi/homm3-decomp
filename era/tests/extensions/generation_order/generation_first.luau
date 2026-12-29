--!strict
--@number 7
local api = require("./api")

local function profile(_e: api.GenerationProfile, r: api.GenerationProfileResult, setting: number)
    if setting ~= 0 then return end
    r.expansionHeroes = true
    local site = r.definitions[r.count]
    site.kind, site.variant, site.pictures = 17, 301, 1
    r.count += 1
end

local function edit(e: api.GenerationEdit, r: api.GenerationEditResult, setting: number)
    if e.kind == 4 and e.mode == "generate" and setting == 0 then
        r.zoneLimit = 3
        r.density += 7
    end
end

local function dwelling(e: api.GenerationDwelling, r: api.GenerationDwellingResult)
    if e.kind == 17 and e.variant == 301 then
        r.creatures[0] = 0
        r.frame = 100
    end
end

return {onGenerationProfile=profile, onGenerationEdit=edit, onGenerationDwelling=dwelling}
