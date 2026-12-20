--!strict
--@setting 511
-- WoG neutral town selection. One bit per eligible faction.
local api = require("./api")

local function selectTown(e: api.TownSelection,r: api.TownSelectionResult,setting: number)
    if bit32.btest(setting, 2^e.faction) then return end
    local candidates: {number} = {}
    for town = 0, 8 do
        if bit32.btest(setting, 2^town) then table.insert(candidates,town) end
    end
    if #candidates == 0 then return end
    r.faction = candidates[1+e.draw%#candidates]
    r.guild = if r.faction == 0 then 4 elseif r.faction == 6 or r.faction == 7 then 3 else 5
    for slot = 0, 6 do
        local tier = e.tiers[slot]
        if tier >= 0 and tier < 7 then r.line[slot] = tier + 7*e.roll[slot] end
    end
end

return { onTownSelection = selectTown }
