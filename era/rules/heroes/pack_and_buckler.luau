--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local W = require("../api/world")
local Inventory = require("./relic_inventory")

local item = C.item
local function income(id: C.Item): boolean
    return (id >= item.everflowingCrystalCloak and id <= item.endlessPurseOfGold) or id == item.cornucopia
end

local function pocket(_: E.Configuring, _r: E.ConfiguringResult)
    for id = item.everflowingCrystalCloak, item.cornucopia do
        local artifact = if income(id) then W.game:artifact(id) else nil
        if artifact then artifact.packIncome = true end
    end
end

-- Count each effect once. A packed Admiral's Hat supplies only the
-- missing components. A worn hat already supplies both.
local function travel(e: E.HeroNumber, r: E.HeroNumberResult)
    local hero = assert(e.hero)
    local water = e.what == "sailing"
    if water and hero:wears(item.admiralsHat) then return end
    local admiral = water and hero:packed(item.admiralsHat) > 0
    local function available(id: C.Item): boolean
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

local function pocketText(_: E.Configuring, _r: E.ConfiguringResult)
    for id = item.everflowingCrystalCloak, item.cornucopia do
        if income(id) then Inventory.append(id, T.backpack.income()) end
    end
    for _, id in ipairs({item.equestriansGloves, item.bootsOfSpeed, item.seaCaptainsHat, item.necklaceOfOceanGuidance,
        item.admiralsHat}) do Inventory.append(id, T.backpack.travel()) end
end

local buckler = item.blankShield
local parts = { item.swordOfHellfire, item.shieldOfTheDamned, item.hellstormHelmet, item.breastplateOfBrimstone }

local function recipe(_: E.Configuring, _r: E.ConfiguringResult)
    W.game.rules:addSet(buckler, parts)
end

local function power(): number
    return G.measure("power", 0, { high = 20 })
end

local function shield(_: E.Configuring, _r: E.ConfiguringResult)
    local artifact = W.game:artifact(buckler)
    if not artifact then return end
    artifact.kind = C.wear.leftHand -- left hand
    for stat = C.primary.attack, C.primary.knowledge do artifact:strengthen(stat, power()) end
    artifact:lend(Inventory.spell.dimensionWalk)
    artifact.freeAttack = true
end

local function shieldText(_: E.Configuring, _r: E.ConfiguringResult)
    local artifact, text = W.game:artifact(buckler), T.beelzebub
    if not artifact then return end
    artifact.name = text.name()
    artifact.description = text.effect({ artifact = text.name(), power = power() })
end

return table.freeze({
    pocket = pocket, travel = travel, pocketText = pocketText,
    recipe = recipe, shield = shield, shieldText = shieldText,
})
