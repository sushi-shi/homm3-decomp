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
local function travel(e: E.Backpack, r: E.BackpackResult)
    local body, pack = e.inventory.body, e.inventory.pack
    local function available(id: number, together: boolean): boolean
        return Inventory.slot(body, id) < 0 and (together or Inventory.slot(pack, id) >= 0)
    end
    if e.water and Inventory.slot(body, item.admiralsHat) >= 0 then return end
    local admiral = e.water and Inventory.slot(pack, item.admiralsHat) >= 0
    local ordinary = if e.water then 500 else 300
    local minor = available(if e.water then item.seaCaptainsHat else item.equestriansGloves, admiral)
    local major = available(if e.water then item.necklaceOfOceanGuidance else item.bootsOfSpeed, admiral)
    if minor then r.movement = math.min(3000, r.movement + ordinary) end
    if major then
        r.movement += G.measure("duration", ordinary, { high = 3000 - r.movement })
    end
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
