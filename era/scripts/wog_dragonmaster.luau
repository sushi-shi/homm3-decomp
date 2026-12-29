--!strict
--@script 25
--@option 53
-- WoG 53. Guard and reward tables depend on the original Utopia tier.
local api = require("./api")
local scan = require("./site_scan")
local ids = require("./ids")
local c = ids.creature
local dragons = {
    {c.blackDragon,c.goldDragon,c.redDragon,c.greenDragon},
    {c.darknessDragon,c.diamondDragon,c.blackDragon,c.goldDragon},
    {c.dracolich,c.bloodDragon,c.ghostDragon,c.boneDragon},
    {c.azureDragon,c.crystalDragon,c.rustDragon,c.faerieDragon},
}
local counts = {{3,3,6,6}, {2,2,4,4}, {2,4,6,8}, {1,2,3,4}}
local gold = {25000,45000,70000,100000}

local function setup(e: api.MapSite, r: api.MapSiteResult)
    if e.object ~= ids.object.dragonUtopia then return end
    local value = r.loot[6]
    local row = if value <= 20000 then 1 elseif value <= 30000 then 2 elseif value <= 40000 then 3 else 4
    if not e.expanded and (row == 2 or row == 3) then return end
    r.action = "bank"
    for i = 0, 6 do
        r.guards[i].unit = dragons[row][i+1] or -1
        r.guards[i].count = counts[row][i+1] or 0
    end
    r.loot[6] = gold[row]
end
return {onMapScan=scan.only("replace", {ids.object.dragonUtopia}), onMapSite=setup}
