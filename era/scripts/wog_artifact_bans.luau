--!strict
--@setting 0
--@script 53
--@option always:wog_spell_bans
--@option 157&1 158&2 159&4 160&8 161&16 162&32 163&64 164&128 166&256 167&512 168&1024 172&2048 175&4096
--@option 176&8192 226&16384 227&32768 238&65536 177&131072 197&262144 224&524288 234&1048576 236&2097152
--@option 237&4194304 241&8388608 243&16777216 178&33554432
-- WoG 157-178, 197, 224-227 and 234-243. An artifact without a ban keeps the flag of the map.
local api = require("./api")
local targets = {90,72,87,89,86,88,124,123,83,126,93,71,125,141,142,143}

local function ban(e: api.MapOptions, r: api.MapOptionsResult, setting: number)
    local function active(index: number): boolean
        return bit32.btest(setting, 2^index)
    end
    for i, item in targets do
        if active(i-1) then r.artifacts[item] = 1 end
    end
    if not e.commanders or active(16) then
        for item = 146, 155 do r.artifacts[item] = 1 end
    end
    if active(17) then r.artifacts[155] = 1 end
    -- Script 53 calls WOG_BanArtifacts even with every ban off (457).
    -- Only generated maps then release these two artifacts (406-424).
    for i = 0, 1 do
        if active(18+i) then r.artifacts[127+i] = 1
        elseif e.randomMap then r.artifacts[127+i] = 0 end
    end
    if active(20) or not e.trained then r.artifacts[156] = 1 end
    if active(21) then r.artifacts[157] = 1 end
    -- Barbarian Lord's Axe of Ferocity is always banned as the other combinations are. Only
    -- WoGification still places it. Its option keeps the pieces from being joined.
    r.artifacts[158] = 1
    -- Script 78:132 bans the ten blank artifacts even without random replacements.
    for item = 161, 170 do r.artifacts[item] = 1 end
    if active(22) then
        for _, piece in {10,16,28,22} do r.noAssembly[piece] = true end
    end
    if active(23) then r.artifacts[159] = 1 end
    if active(24) then r.artifacts[160] = 1 end
    if active(25) then
        for i = 7, 170 do r.noAssembly[i] = true end
    end
end

return { onMapOptions = ban }
