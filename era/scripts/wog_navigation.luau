--!strict
-- WoG 208. Combat bonuses for a hero aboard a ship.
local api = require("./api")

local function deploy(e: api.LuckyRanks,r: api.LuckyRanksResult)
    if e.aboard then r.bonus=e.navigation end
end

return {onLuckyRanks=deploy}
