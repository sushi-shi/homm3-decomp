--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")

local item, skill = C.item, C.skill
local fly, dimensionDoor, townPortal = C.spell.fly, C.spell.dimensionDoor, C.spell.townPortal

local function worn(e: E.AIItem, id: number): boolean
    for i = 0, #e.worn - 1 do
        if e.worn[i] == id then return true end
    end
    return false
end

-- Mark items worth keeping for a different part of the day even when
-- their current value is zero. Do not displace a useful equipped copy.
local function appraise(e: E.AIItem, r: E.AIItemResult): number
    local id = e.id
    local price = math.max(0, e.cost)
    local skills = e.skills
    local rest = e.night and not e.battle
    if e.equipped > 1 then return 0 end
    if e.combination >= 0 or id == item.armageddonsBlade then return price * 5 end

    if id >= item.everflowingCrystalCloak and id <= item.endlessPurseOfGold then
        r.swap = true
        return if rest and not G.enabled("backpack") then price // 5 else 0
    elseif id >= item.legsOfLegion and id <= item.headOfLegion then
        r.swap = true
        return if rest and e.day % 7 == 0 then price // 15 else 0
    elseif id >= item.charmOfMana and id <= item.mysticOrbOfMana then
        r.swap = true
        return if rest and e.refill ~= 1 and e.mana < e.maximum then price * 3 else 0
    elseif id >= item.amuletOfTheUndertaker and id <= item.deadMansBoots then
        return if skills[skill.necromancy] > 0 then price else 0
    elseif id >= item.garnitureOfInterference and id <= item.bootsOfPolarity then
        return if skills[skill.resistance] > 0 then price * 2 else price // 2
    elseif id >= item.bowOfElvenCherrywood and id <= item.angelFeatherArrows then
        return if skills[skill.archery] > 0 then price * 2 else 0
    elseif id >= item.birdOfPerception and id <= item.emblemOfCognizance then
        return if skills[skill.eagleEye] > 0 then price else 0
    elseif id >= item.statesmansMedal and id <= item.ambassadorsSash then
        return if G.enabled("artifact_boost") or skills[skill.diplomacy] > 0 then price else 0
    end

    if id == item.spellScroll then
        if e.knows then return 0 end
        if e.mod == fly or e.mod == dimensionDoor or e.mod == townPortal then
            local tome = if e.mod == townPortal then item.tomeOfEarthMagic else item.tomeOfAirMagic
            if worn(e, tome) then return 0 end
            r.swap = true
            return if e.night or e.battle then 0 else 15000
        end
    elseif id == item.tomeOfFireMagic or id == item.tomeOfWaterMagic then
        return 5000
    elseif id == item.orbOfInhibition or id == item.recantersCloak then
        return if worn(e, item.armageddonsBlade) or skills[skill.resistance] > 0
            or skills[skill.sorcery] > 0 then 0 else price
    elseif id == item.orbOfVulnerability then
        return if worn(e, item.armorOfTheDamned) and worn(e, item.orbOfInhibition) then price else 0
    elseif id == item.orbOfDrivingRain then
        return if e.hero == C.hero.adelaide then price else 2000
    elseif id == item.orbOfTempestuousFire then
        if e.armageddon then return price * 5 end
        return if G.enabled("remagic") then price else 2000
    elseif id == item.sphereOfPermanence then
        return 25000
    elseif id == item.badgeOfCourage then
        return if worn(e, item.orbOfInhibition) then price else 26000
    elseif id == item.vialOfDragonBlood then
        r.swap = true
        return if e.dragons then price else 0
    elseif id == item.spiritOfOppression then
        return if skills[skill.leadership] > 0 then 0 else price
    elseif id == item.pendantOfCourage then
        return price // math.max(1, skills[skill.leadership])
    elseif id == item.pendantOfDispassion then
        return if worn(e, item.orbOfInhibition) or worn(e, item.badgeOfCourage) then price else 20000
    elseif id == item.necklaceOfSwiftness then
        return 11000
    elseif id == item.ringOfTheWayfarer then
        return 5500
    elseif id == item.necklaceOfOceanGuidance or id == item.bootsOfLevitation or id == item.seaCaptainsHat then
        r.swap = true
        return if skills[skill.navigation] > 0 and not e.battle and not G.enabled("backpack") then price else 0
    elseif id == item.equestriansGloves or id == item.bootsOfSpeed then
        r.swap = true
        return if rest and not G.enabled("backpack") then 90000 else 0
    elseif id == item.angelWings then
        r.swap = true
        return if e.night or e.battle then 0 else price
    elseif id == item.spellbindersHat or id == item.armorOfWonder or id == item.dragonScaleShield then
        return 6500
    elseif id == item.titansCuirass then
        return 7000
    elseif id == item.shacklesOfWar or id == item.magicWand then
        return 0
    end
    return price
end

-- Try the Dragon Father earlier only if the Elixir failed. Each step
-- sees the newly equipped sets, including their effect on maximum mana.
local function dress(e: E.AIItem, r: E.AIItemResult)
    if e.step == 0 then
        if e.night and e.weekday == 7 then r.wear = item.statueOfLegion end
    elseif e.step == 1 then
        r.wear = item.elixirOfLife
    elseif e.step == 2 then
        if e.night and e.refill ~= 1 and e.maximum > 0 and e.mana * 100 < e.maximum * 85 then
            r.wear = item.wizardsWell
        end
    elseif e.step == 3 then
        if e.town == 4 and not e.battle then r.wear = item.cloakOfTheUndeadKing end
    elseif e.step == 4 then
        r.wear = item.angelicAlliance
    elseif e.step == 5 then
        r.wear = item.armageddonsBlade
    elseif e.step == 6 then
        if not e.success[1] then r.wear = item.powerOfTheDragonFather end
    elseif e.step == 7 then
        r.wear = item.barbarianLordsAxeOfFerocity
    elseif e.step == 8 then
        r.wear = item.armorOfTheDamned
    elseif e.step == 9 then
        r.wear = item.bowOfTheSharpshooter
    else
        if e.success[1] then r.wear = item.powerOfTheDragonFather end
        r.finish = true
    end
end

local function surplus(e: E.AIItem, r: E.AIItemResult)
    if e.useful and e.copies == 1 then return end
    if e.rank == 1 then
        if e.allies < 2 then return end
        r.recipient = 2
    end
    -- If the second hero wants the item, the offer precedes the sale.
    if e.combination >= 0 or e.id == item.armageddonsBlade then return end
    if e.id == item.warlordsBanner and e.seen < 8 then return end
    r.sale = math.max(0, e.cost * 2 // 5)
end

local function gear(e: E.AIItem, r: E.AIItemResult)
    if e.stage == "dress" then
        dress(e, r)
        return
    elseif e.stage == "surplus" then
        surplus(e, r)
        return
    end
    r.worth = math.min(2147483647, appraise(e, r))
    r.collect = e.piece >= 0
end

return table.freeze({gear = gear})
