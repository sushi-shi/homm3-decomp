--!strict
-- WoG 60. One enchantment on all eligible stacks in the next battle.
local api = require("./api")
local util = require("./visits")
local spells = {27,28,29,30,31,32,33,34,41,43,44,46,48,49,51,53,55,56,58,36}
local families: {[number]: number} = {}
for unit = 56,69 do families[unit] = 1 end
for family, members in {
    {141,154},
    {32,33,40,41,112,113,115,116,117,120,123,125,127,152,172,168},
    {26,82,132}, {27}, {83,121,155,160,161,162,163},
    {52,53,130,131,158}, {114,129,159,164,165,166,167},
} do
    for _, unit in members do families[unit] = family end
end

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 22 then
        r.name = "Forgotten Shrine"
        r.hint = "Pray for a blessing in the next battle at the cost of all movement."
    end
end
local function visit(e: api.Visit, r: api.VisitResult)
    if e.site ~= 22 then return end
    if e.personal[0] > 0 then r.prompt = "You are already blessed."; return end
    if e.movement <= 200 then r.prompt = "You need more than 200 movement points."; return end
    if e.human and e.phase == 0 then
        r.prompt = "Pray for a blessing at the cost of all remaining movement?"
        r.action, r.phase, r.choices[0] = "menu", 1, "Pray"
        return
    end
    local id = spells[e.roll[0]%#spells+1]
    r.movement, r.personal[0] = 0, id
    r.prompt = "Your troops will receive " .. util.spell[id] .. " in the next battle."
end
local function prayer(e: api.Prayer, r: api.PrayerResult)
    local spell = e.spell
    -- The release joins its two sets of inequality guards with OR, so
    -- cursed ground and the Recanter's Cloak suppress the entire list.
    if e.inhibition or e.cursed or (e.recanter and not e.dragons) or (e.dragons and spell ~= 36) then return end
    local group = if e.vulnerability then 0 else families[e.unit] or 0
    if group == 5 or group == 4 and spell ~= 36 then return end
    if group == 1 and spell == 41 then return end
    if (group == 1 or group == 2 or group == 7) and (spell == 44 or spell == 49 or spell == 56) then return end
    if group == 3 and not table.find({29,48,55,56,58,36},spell) then return end
    if group >= 6 and table.find({29,31,43,55,56},spell) then return end
    r.duration, r.mastery = 50, 3
end
return {onLandmark=register, onVisit=visit, onPrayer=prayer}
