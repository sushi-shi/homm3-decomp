--!strict
-- WoG 74. Adventure casts share a weekly limit across all four schools.
local api = require("./api")
local c = require("./ids").creature
local elements = {c.fireElemental,c.earthElemental,c.waterElemental,c.airElemental}
local terrain = {7,8,6,9} -- Fiery Fields, Rocklands, Lucid Pools, Magic Clouds
local function mastery(e: api.AdventureSummon, index: number): number
    if e.terrain == terrain[index+1] or e.terrain == 9 then return 3 end
    return e.skills[index]
end

local function summon(e: api.AdventureSummon, r: api.AdventureSummonResult)
    local index = e.spell-66
    if e.spell == -1 then
        local best = -1
        for _, i in {1,0,2,3} do
            if e.learned[i] and e.fits[i] and e.skills[i] > best and mastery(e,i) == 3 and
                e.mana >= e.costs[i*4+3]*10 then
                best, index = e.skills[i], i
            end
        end
    end
    if index < 0 or index > 3 then return end
    local level = mastery(e,index)
    r.cost = math.clamp(e.costs[index*4+level]*10,0,1000000)
    if not e.learned[index] or e.terrain == 2 then return end
    if e.used then r.notice = "You have already summoned elementals this week."; return end
    if r.cost > e.mana then r.notice = "Not enough spell points."; return end
    if not e.fits[index] then r.notice = "There is no room in your army."; return end
    r.unit, r.count = elements[index+1], e.power * math.clamp(level+1,2,4)
    if e.human then r.notice = tostring(r.count) .. " elementals join your army." end
end
return {onAdventureSummon=summon}
