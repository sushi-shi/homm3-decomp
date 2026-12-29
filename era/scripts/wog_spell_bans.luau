--!strict
--@setting 63488
--@script 53
--@option 152&1 153&2 154&4 155&8 156&16 221&32 222&64 223&128 246&256 247&512 249&1024 146&2048 147&4096
--@option 148&8192 150&16384 151&32768
-- WoG 152..156, 221..223, 246, 247, 249. Bits 0..10 select spells.
-- 11..15 apply the bans to distinct sources of magic.
local api = require("./api")
local targets = {0, 7, 9, 8, 6, 1, 2, 26, 5, 3, 4}
local alternatives = {37, 68, 38, 69, 69, 45, 62, 22, 53, 42, 47}

local function ban(_: api.MapOptions, r: api.MapOptionsResult, setting: number)
    for i, spell in targets do
        if bit32.btest(setting, 2^(i-1)) then
            r.spells[spell] = true
            r.substitute[spell] = alternatives[i]
            -- WoG 53, lines 263–301. Removing a spell can move the last
            -- reward into its place, so the order of the bans matters.
            r.boxOrder[spell] = i
        end
    end
    r.guild = bit32.btest(setting, 2048)
    r.shrines = bit32.btest(setting, 4096)
    r.scholars = bit32.btest(setting, 8192)
    r.scrolls = bit32.btest(setting, 16384)
    r.starting = bit32.btest(setting, 32768)
end

return { onMapOptions = ban }
