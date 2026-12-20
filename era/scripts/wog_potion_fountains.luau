--!strict
-- WoG 17. Three charges, refreshed on each visit.
local api = require("./api")
local descriptions: {[number]: {string}} = {
    [30]={"Hydromel", "+2 Attack and Defense"},
    [48]={"Berserker Potion", "+10 Attack and +3 Morale, but no spell points during battle"},
    [2]={"Venus Potion", "+3 Morale and Luck"},
}

local function register(e: api.Landmark, r: api.LandmarkResult)
    local label = descriptions[e.id]
    if not label then return end
    r.name = label[1] .. " Fountain"
    r.hint = "Three doses. " .. label[2] .. "."
end
local function visit(e: api.Visit, r: api.VisitResult)
    local label = descriptions[e.site]
    if label then
        r.personal[0] = 3
        r.prompt = "Three doses of " .. label[1] .. ". " .. label[2] .. "."
    end
end
local function potion(e: api.Potion, r: api.PotionResult)
    local label = descriptions[e.site]
    if not label or (e.human and e.defender and e.otherHuman) then return end
    if e.site == 30 then
        r.attack, r.defense = 2, 2
    elseif e.site == 48 then
        if not e.human then return end
        r.attack, r.morale, r.sealMana = 10, 3, true
        r.losePower = e.mixed and e.roll > 50 and e.power > 1
    elseif e.site == 2 then
        if not e.human and e.defender then return end
        r.morale, r.luck = 3, 3
    end
    r.drink = true
    r.prompt = "Drink " .. label[1] .. "? " .. label[2] .. ". Doses remaining: " .. tostring(e.charges)
    if e.mixed and e.site == 48 then r.prompt ..= ". Mixing potions risks losing one Spell Power." end
end
return {onLandmark=register, onVisit=visit, onPotion=potion}
