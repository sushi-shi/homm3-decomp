--!strict
--@setting 0
-- WoG map options. Preserve inherited map flags when there is no override.
local api = require("./api")
local targets = {90,72,87,89,86,88,124,123,83,126,93,71,125,141,142,143}

local function ban(e: api.MapOptions, r: api.MapOptionsResult, setting: number)
    local function active(index: number): boolean
        return bit32.btest(setting, 2^index)
    end
    for i, item in targets do
        if active(i-1) then r.artifacts[item] = 1
        elseif item >= 141 then r.artifacts[item] = 0 end
    end
    if not e.commanders or active(16) then
        for item = 146, 155 do r.artifacts[item] = 1 end
    end
    if active(17) then r.artifacts[155] = 1 end
    for i = 0, 1 do
        if active(18+i) then r.artifacts[127+i] = 1
        elseif e.randomMap then r.artifacts[127+i] = 0 end
    end
    if active(20) or not e.trained then r.artifacts[156] = 1 end
    if active(21) then r.artifacts[157] = 1 end
    r.artifacts[158] = if api.profile.wog_world~=nil and not active(22) then 0 else 1
    if active(22) then
        for _, piece in {10,16,28,22} do r.artifacts[piece] = 1 end
    end
    if active(23) then r.artifacts[159] = 1 end
    if active(24) then r.artifacts[160] = 1 end
    if active(25) then
        for i = 7, 170 do r.noAssembly[i] = true end
    end
end

return { onMapOptions = ban }
