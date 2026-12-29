--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local T = require("../api/text")

local item = C.item

-- The Magic Wand changes two slots according to where it is worn. Each
-- pool is ordered by descending, inclusive thresholds on the reduced roll.
type Choice = {minimum: number, item: number}
type Target = {slot: number, modulus: number, choices: {Choice}}
type Wand = {position: number, targets: {Target}}

local heads: {Choice} = {
    {minimum = 25, item = item.helmOfTheAlabasterUnicorn},
    {minimum = 19, item = item.helmOfChaos},
    {minimum = 16, item = item.skullHelmet},
    {minimum = 13, item = item.crownOfTheSupremeMagi},
    {minimum = 10, item = item.hellstormHelmet},
    {minimum = 7, item = item.seaCaptainsHat},
    {minimum = 5, item = item.thunderHelmet},
    {minimum = 3, item = item.crownOfDragontooth},
    {minimum = 1, item = item.spellbindersHat},
    {minimum = 0, item = item.helmOfHeavenlyEnlightenment},
}
local necks: {Choice} = {
    {minimum = 41, item = item.pendantOfHoliness},
    {minimum = 38, item = item.statesmansMedal},
    {minimum = 35, item = item.garnitureOfInterference},
    {minimum = 32, item = item.pendantOfSecondSight},
    {minimum = 29, item = item.pendantOfDeath},
    {minimum = 26, item = item.pendantOfCourage},
    {minimum = 23, item = item.pendantOfFreeWill},
    {minimum = 20, item = item.pendantOfNegativity},
    {minimum = 17, item = item.pendantOfLife},
    {minimum = 14, item = item.pendantOfDispassion},
    {minimum = 11, item = item.pendantOfTotalRecall},
    {minimum = 8, item = item.amuletOfTheUndertaker},
    {minimum = 6, item = item.necklaceOfSwiftness},
    {minimum = 4, item = item.necklaceOfOceanGuidance},
    {minimum = 2, item = item.collarOfConjuring},
    {minimum = 1, item = item.necklaceOfDragonteeth},
    {minimum = 0, item = item.celestialNecklaceOfBliss},
}
local weapons: {Choice} = {
    {minimum = 27, item = item.centaurAxe},
    {minimum = 21, item = item.greaterGnollsFlail},
    {minimum = 17, item = item.blackshardOfTheDeadKnight},
    {minimum = 13, item = item.ogresClubOfHavoc},
    {minimum = 9, item = item.swordOfHellfire},
    {minimum = 6, item = item.titansGladius},
    {minimum = 3, item = item.redDragonFlameTongue},
    {minimum = 1, item = item.swordOfJudgement},
    {minimum = 0, item = item.armageddonsBlade},
}
local shields: {Choice} = {
    {minimum = 25, item = item.shieldOfTheDwarvenLords},
    {minimum = 18, item = item.bucklerOfTheGnollKing},
    {minimum = 14, item = item.shieldOfTheYawningDead},
    {minimum = 10, item = item.targOfTheRampagingOgre},
    {minimum = 6, item = item.shieldOfTheDamned},
    {minimum = 3, item = item.sentinelsShield},
    {minimum = 1, item = item.dragonScaleShield},
    {minimum = 0, item = item.lionsShieldOfCourage},
}
local rings: {Choice} = {
    {minimum = 21, item = item.diplomatsRing},
    {minimum = 17, item = item.equestriansGloves},
    {minimum = 14, item = item.eversmokingRingOfSulfur},
    {minimum = 11, item = item.ringOfInfiniteGems},
    {minimum = 8, item = item.ringOfTheWayfarer},
    {minimum = 6, item = item.ringOfConjuring},
    {minimum = 4, item = item.stillEyeOfTheDragon},
    {minimum = 2, item = item.quietEyeOfTheDragon},
    {minimum = 1, item = item.ringOfLife},
    {minimum = 0, item = item.ringOfVitality},
}
local armor: {Choice} = {
    {minimum = 12, item = item.breastplateOfPetrifiedWood},
    {minimum = 9, item = item.scalesOfTheGreaterBasilisk},
    {minimum = 7, item = item.ribCage},
    {minimum = 5, item = item.tunicOfTheCyclopsKing},
    {minimum = 3, item = item.breastplateOfBrimstone},
    {minimum = 2, item = item.titansCuirass},
    {minimum = 1, item = item.dragonScaleArmor},
    {minimum = 0, item = item.armorOfWonder},
}
local boots: {Choice} = {
    {minimum = 12, item = item.bootsOfPolarity},
    {minimum = 9, item = item.bootsOfSpeed},
    {minimum = 6, item = item.dragonboneGreaves},
    {minimum = 3, item = item.deadMansBoots},
    {minimum = 1, item = item.sandalsOfTheSaint},
    {minimum = 0, item = item.bootsOfLevitation},
}
local cloaks: {Choice} = {
    {minimum = 19, item = item.ambassadorsSash},
    {minimum = 15, item = item.surcoatOfCounterpoise},
    {minimum = 12, item = item.capeOfVelocity},
    {minimum = 9, item = item.everflowingCrystalCloak},
    {minimum = 7, item = item.dragonWingTabard},
    {minimum = 5, item = item.recantersCloak},
    {minimum = 3, item = item.vampiresCowl},
    {minimum = 1, item = item.capeOfConjuring},
    {minimum = 0, item = item.angelWings},
}
local trinkets: {Choice} = {
    {minimum = 83, item = item.inexhaustibleCartOfLumber},
    {minimum = 79, item = item.endlessSackOfGold},
    {minimum = 75, item = item.endlessBagOfGold},
    {minimum = 71, item = item.endlessPurseOfGold},
    {minimum = 67, item = item.inexhaustibleCartOfOre},
    {minimum = 63, item = item.orbOfVulnerability},
    {minimum = 59, item = item.sphereOfPermanence},
    {minimum = 55, item = item.goldenBow},
    {minimum = 51, item = item.orbOfTheFirmament},
    {minimum = 47, item = item.orbOfSilt},
    {minimum = 43, item = item.orbOfTempestuousFire},
    {minimum = 39, item = item.orbOfDrivingRain},
    {minimum = 36, item = item.bowOfElvenCherrywood},
    {minimum = 33, item = item.bowstringOfTheUnicornsMane},
    {minimum = 30, item = item.angelFeatherArrows},
    {minimum = 27, item = item.everpouringVialOfMercury},
    {minimum = 24, item = item.vialOfLifeblood},
    {minimum = 21, item = item.charmOfMana},
    {minimum = 18, item = item.talismanOfMana},
    {minimum = 15, item = item.mysticOrbOfMana},
    {minimum = 12, item = item.shacklesOfWar},
    {minimum = 9, item = item.orbOfInhibition},
    {minimum = 7, item = item.tomeOfFireMagic},
    {minimum = 5, item = item.tomeOfAirMagic},
    {minimum = 3, item = item.tomeOfWaterMagic},
    {minimum = 1, item = item.tomeOfEarthMagic},
    {minimum = 0, item = item.vialOfDragonBlood},
}

local wands: {Wand} = {
    {position = 9, targets = {
        {slot = 0, modulus = 35, choices = heads}, {slot = 2, modulus = 44, choices = necks},
    }},
    {position = 10, targets = {
        {slot = 3, modulus = 33, choices = weapons}, {slot = 4, modulus = 31, choices = shields},
    }},
    {position = 11, targets = {
        {slot = 6, modulus = 27, choices = rings}, {slot = 7, modulus = 27, choices = rings},
    }},
    {position = 12, targets = {
        {slot = 5, modulus = 17, choices = armor}, {slot = 8, modulus = 17, choices = boots},
    }},
    {position = 18, targets = {
        {slot = 1, modulus = 25, choices = cloaks}, {slot = 12, modulus = 87, choices = trinkets},
    }},
}

local function wand(e: E.Turn): Wand?
    if not e.relics[0] or (G.provider("careers") ~= nil) then return nil end
    for _, pair in ipairs(wands) do
        if e.hero.inventory.body[pair.position] == item.magicWand then return pair end
    end
    return nil
end

local function gifts(e: E.Turn, r: E.TurnResult)
    if e.phase ~= "begin" or e.player < 0 then return end
    if e.subject == "summary" then
        r.walk = "heroes"
        return
    end
    if e.subject ~= "hero" then return end
    local pair = wand(e)
    local gems = e.wallet.resources[C.resource.gems]
    if (e.step == 0 or e.step == 3) and gems < 2147483647 then
        -- One gem per hero. A negative balance can take two signed payments to clear.
        for i = 0, #e.army - 1 do
            if e.army[i].unit == C.creature.diamondDragon then
                r.payment.change[C.resource.gems] = math.clamp(-gems, 1, 2147483647)
                r.step = if gems == -2147483648 then 3 elseif pair then 1 else 0
                return
            end
        end
    end
    if not pair then return end
    local first = if e.step == 2 then 2 else 1
    for i = first, 2 do
        local target = pair.targets[i]
        local current = e.hero.inventory.body[target.slot]
        if current < 0 or current > item.armageddonsBlade then continue end
        local roll = G.roll(0, 4095) % target.modulus
        for _, choice in ipairs(target.choices) do
            if roll >= choice.minimum then
                r.equip.slot = target.slot
                r.equip.item = choice.item
                -- A reservation can stop the first exchange. Only roll again after acceptance.
                if i == 1 then r.step = 2 end
                return
            end
        end
    end
end

local function calendar(e: E.Turn, r: E.TurnResult)
    if e.phase ~= "day" or e.weekday ~= 1 or e.afterActors or e.subject ~= "summary"
        or not e.relics[2] or (G.provider("careers") ~= nil) then return end
    r.walk = "actors"
    r.actors.scope = "all"
    r.actors.count = 1
end

local function prayer(e: E.TurnActor, r: E.TurnActorResult)
    if e.subject ~= "hero" then return end
    local body = e.hero.inventory.body
    for i = 0, #body - 1 do
        if body[i] ~= item.monstersPower then continue end
        -- Two stacks of one creature give it two chances.
        local tickets: {number} = {}
        for slot = 0, #e.army - 1 do
            if e.army[slot].unit >= 0 then table.insert(tickets, slot) end
        end
        if #tickets > 0 then
            r.action = "bless"
            r.slot = tickets[G.roll(0, #tickets - 1) + 1]
        end
        return
    end
end

local function properties(e: E.Artifact, r: E.ArtifactResult)
    if e.id == item.crimsonShieldOfRetribution then
        r.stats[1] = math.min(20, r.stats[1] + 2)
    end
end

local axeParts = {
    item.ogresClubOfHavoc, item.targOfTheRampagingOgre, item.crownOfTheSupremeMagi, item.tunicOfTheCyclopsKing,
}

local function recipe(e: E.Combination, r: E.CombinationResult)
    if e.slot ~= 0 or r.product >= 0 then return end
    r.product = item.barbarianLordsAxeOfFerocity
    r.count = #axeParts
    for i, id in ipairs(axeParts) do r.parts[i - 1] = id end
end

local function lockGate(e: E.TownCommand, r: E.TownCommandResult)
    if e.origin ~= "arrival" or e.arrival.locked > 0 then return end
    local body = e.arrival.inventory.body
    for slot = #body - 1, 0, -1 do
        if body[slot] ~= item.gateKey then continue end
        r.action = "secure"
        local gate = r.gate
        gate.slot = slot
        gate.building = 7
        if e.arrival.recovery > 0 then
            gate.text = T.foundation.gate.recovering({days = e.arrival.recovery})
        else
            gate.days = 5
            gate.recovery = 5
            gate.text = T.foundation.gate.lock({days = gate.days})
        end
        return
    end
end

return table.freeze({
    gifts = gifts, calendar = calendar, prayer = prayer, properties = properties, recipe = recipe, lockGate = lockGate,
})
