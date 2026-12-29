--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local Inventory = require("./relic_inventory")

local item = C.item
local function income(id: number): boolean
    return (id >= item.everflowingCrystalCloak and id <= item.endlessPurseOfGold) or id == item.cornucopia
end

local function pocket(e: E.Artifact, r: E.ArtifactResult)
    if income(e.id) then r.backpackIncome = true end
end

-- Count each effect once. A packed Admiral's Hat supplies only the
-- missing components. A worn hat already supplies both.
local function travel(e: E.HeroNumber, r: E.HeroNumberResult)
    if e.what ~= "movement" and e.what ~= "sailing" then return end
    local hero = assert(e.hero)
    local water = e.what == "sailing"
    if water and hero:wears(item.admiralsHat) then return end
    local admiral = water and hero:packed(item.admiralsHat) > 0
    local function available(id: number): boolean
        return not hero:wears(id) and (admiral or hero:packed(id) > 0)
    end
    local ordinary = if water then 500 else 300
    local bonus = 0
    if available(if water then item.seaCaptainsHat else item.equestriansGloves) then bonus = ordinary end
    if available(if water then item.necklaceOfOceanGuidance else item.bootsOfSpeed) then
        bonus += G.measure("duration", ordinary, { high = 3000 - bonus })
    end
    r.value += bonus
end

local function pocketText(e: E.Description, r: E.DescriptionResult)
    if e.kind ~= "artifact" then return end
    if income(e.id) then Inventory.append(r, T.backpack.income()) end
    if e.id == item.equestriansGloves or e.id == item.bootsOfSpeed or e.id == item.seaCaptainsHat
        or e.id == item.necklaceOfOceanGuidance or e.id == item.admiralsHat then
        Inventory.append(r, T.backpack.travel())
    end
end

local buckler = item.blankShield
local parts = { item.swordOfHellfire, item.shieldOfTheDamned, item.hellstormHelmet, item.breastplateOfBrimstone }

local function recipe(e: E.Combination, r: E.CombinationResult)
    if e.slot ~= 1 then return end
    r.product = buckler
    r.count = #parts
    for i = 0, #r.parts - 1 do r.parts[i] = parts[i + 1] or 0 end
end

local function power(): number
    return G.measure("power", 0, { high = 20 })
end

local function shield(e: E.Artifact, r: E.ArtifactResult)
    if e.id ~= buckler then return end
    r.slot = 5 -- left hand
    local bonus = power()
    for i = 0, #r.stats - 1 do r.stats[i] = math.min(20, r.stats[i] + bonus) end
    r.spell = Inventory.spell.dimensionDoor
    r.freeAttack = true
end

local function shieldText(e: E.Description, r: E.DescriptionResult)
    if e.id ~= buckler then return end
    local text = T.beelzebub
    if e.kind == "artifactName" then r.text = text.name() end
    if e.kind == "artifact" then r.text = text.effect({ artifact = text.name(), power = power() }) end
end

return table.freeze({
    pocket = pocket, travel = travel, pocketText = pocketText,
    recipe = recipe, shield = shield, shieldText = shieldText,
})
