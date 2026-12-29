--!strict
-- WoG 14. Convert every eligible stack, retaining its count and tier.
local api = require("./api")
local util = require("./visits")
local c = require("./ids").creature
local towns = {"Castle","Rampart","Tower","Inferno","Necropolis","Dungeon","Stronghold",
    "Fortress","Conflux","Neutral"}
local neutral = {{c.halfling},{c.rogue},{c.mummy},{c.sharpshooter},
    {c.arcticSharpshooter,c.lavaSharpshooter,c.goldGolem},
    {c.enchanter,c.sorceress,c.diamondGolem},{c.gorynych},{c.faerieDragon}}

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 20 then
        r.name = "Altar of Transformation"
        r.hint = "Spend mana to guide the weekly transformation of an army."
    end
end
local function eligible(e: api.Visit, unit: number): boolean
    return unit >= 0 and (unit < c.ghost or unit > c.emissaryOfLore)
        and (not e.expanded or e.fight[unit] <= e.fight[c.darknessDragon])
end

local function visit(e: api.Visit, r: api.VisitResult)
    if e.site ~= 20 then return end
    if e.state[0] == e.week then r.prompt = "The altar is dormant until next week."; return end
    local ready = false
    for i = 0, 6 do if eligible(e,e.troops[i].unit) then ready = true end end
    if not ready then r.prompt = "None of your creatures can be transformed."; return end
    local town, chance = e.town, 100
    if e.human then
        local m = math.clamp(e.mana,0,100)
        -- The sixth button uses the same multiplier as the second in 2.306.
        local investment = {m,m*3//4,m*2//3,m//2,m//3,m*3//4,m//10,0}
        if e.phase == 0 then
            r.action, r.phase = "menu", 1
            r.prompt = "Spend up to 100 mana. Each point gives a 1% chance of receiving the chosen faction."
            for i, cost in investment do r.choices[i-1] = tostring(cost) .. " mana" end
            return
        end
        chance = if e.phase == 1 then investment[e.choice+1] else e.phase%101
        town = -1
        if chance > 0 then
            if e.phase == 1 or e.choice == 7 then
                local page = if e.phase == 1 then 0 else 1
                r.prompt = "Choose a faction."
                util.page(r,towns,7*page+1,101*(page+1)+chance)
                return
            end
            town = (e.phase//101-1)*7+e.choice
            if town == 9 then town = -1 end
        end
        r.mana = e.mana-chance
    end
    local changed = false
    for i = 0, 6 do
        local troop = e.troops[i]
        if not eligible(e,troop.unit) or e.faction[troop.unit] == town then continue end
        local tier = troop.level
        if tier >= 6 and e.expanded and troop.fight >= e.fight[c.bloodDragon] then tier = 7 end
        if tier < 0 or tier > 7 then continue end
        local target = if e.roll[2*i]%101 <= chance then town else e.roll[2*i+1]%10-1
        local unit
        if target == -1 then
            local pool = neutral[tier+1]
            unit = pool[e.roll[2*i+1]//10%#pool+1]
        elseif tier == 7 then unit = c.supremeArchangel+target
        else unit = e.basic[7*target+tier] end
        if unit >= 0 and unit ~= troop.unit and e.costs[unit] >= 0 then
            r.units[i], changed = unit, true
        end
    end
    r.state[0] = e.week
    r.prompt = if changed then "Your army has been transformed." else "Your army remains unchanged."
end
return {onLandmark=register, onVisit=visit}
