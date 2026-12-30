--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local N = require("../api/numbers")
local T = require("../api/text")
local W = require("../api/world")
local State = require("../api/state")

local item = C.item

-- The Magic Wand changes two slots according to where it is worn. Each
-- pool is ordered by descending, inclusive thresholds on the reduced roll.
type Choice = {minimum: C.Amount, item: C.Item}
type Target = {slot: Slot, modulus: C.Amount, choices: {Choice}}
type Wand = {position: Slot, targets: {Target}}
-- The places on the body of a hero as the engine counts them, one less than in
-- the catalog.
export type Slot = number
local slot = table.freeze({
    head = 0, shoulders = 1, neck = 2, rightHand = 3, leftHand = 4, torso = 5, rightRing = 6, leftRing = 7, feet = 8,
    misc1 = 9, misc2 = 10, misc3 = 11, misc4 = 12, warMachine1 = 13, warMachine2 = 14, warMachine3 = 15, warMachine4 = 16,
    spellbook = 17, misc5 = 18,
})

local heads: {Choice} = {
    {minimum = 25, item = item.helmOfTheAlabasterUnicorn},
    {minimum = 19, item = item.helmOfTheChaos},
    {minimum = 16, item = item.skullHelmet},
    {minimum = 13, item = item.crownOfTheSupremeMagi},
    {minimum = 10, item = item.hellstormHelmet},
    {minimum = 7, item = item.seaCaptainsHat},
    {minimum = 5, item = item.thunderHelmet},
    {minimum = 3, item = item.crownOfDragonTooth},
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
    {minimum = 20, item = item.pendantOfAgitation},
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
    {minimum = 27, item = item.centaursAxe},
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
    {minimum = 83, item = item.inexhaustableCartOfLumber},
    {minimum = 79, item = item.endlessSackOfGold},
    {minimum = 75, item = item.endlessBagOfGold},
    {minimum = 71, item = item.endlessPurseOfGold},
    {minimum = 67, item = item.inexhaustableCartOfOre},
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
    {position = slot.misc1, targets = {
        {slot = slot.head, modulus = 35, choices = heads}, {slot = slot.neck, modulus = 44, choices = necks},
    }},
    {position = slot.misc2, targets = {
        {slot = slot.rightHand, modulus = 33, choices = weapons},
        {slot = slot.leftHand, modulus = 31, choices = shields},
    }},
    {position = slot.misc3, targets = {
        {slot = slot.rightRing, modulus = 27, choices = rings}, {slot = slot.leftRing, modulus = 27, choices = rings},
    }},
    {position = slot.misc4, targets = {
        {slot = slot.torso, modulus = 17, choices = armor}, {slot = slot.feet, modulus = 17, choices = boots},
    }},
    {position = slot.misc5, targets = {
        {slot = slot.shoulders, modulus = 25, choices = cloaks}, {slot = slot.misc4, modulus = 87, choices = trinkets},
    }},
}

local function wand(hero: W.Hero): Wand?
    if G.enabled("advanced_classes") then return nil end
    for _, pair in ipairs(wands) do
        local piece = hero:holds(pair.position + 1)
        if piece and piece.artifact == item.diplomatsSuit then return pair end
    end
    return nil
end

-- One gem a day for each hero with Diamond Dragons, or whatever clears a debt.
local function gem(hero: W.Hero, player: W.Player)
    for _, troop in ipairs(hero.army.troops) do
        if troop.creature == C.creature.diamondDragon then
            player:give(C.resource.gems, math.clamp(-player:resource(C.resource.gems), 1, 2147483647))
            return
        end
    end
end

-- The artifacts of the game that are no combination, up to Armageddon's Blade.
local function single(id: C.Item): boolean
    return id <= item.armageddonsBlade
end

local function gifts(e: E.TurnStarted, _: E.TurnStartedResult)
    local player = e.player
    if not player then return end
    for _, hero in ipairs(player.allHeroes) do
        gem(hero, player)
        local pair = wand(hero)
        for _, target in ipairs(if pair then pair.targets else {}) do
            local piece = hero:holds(target.slot + 1)
            if not piece or not single(piece.artifact) then continue end
            local roll = G.roll(0, 4095) % target.modulus
            local kept = false
            for _, choice in ipairs(target.choices) do
                if roll < choice.minimum then continue end
                kept = not piece:become(choice.item)
                break
            end
            -- Where the first one cannot change, the second is not drawn.
            if kept then break end
        end
    end
end

-- The week in which a kind of creature was last blessed.
local blessing = State.creature("relic_rituals.week")
local function week(): number
    return 1 + (W.game.day - 1) // 7
end

local function blessed(id: C.Creature): boolean
    local creature = W.game:creature(id)
    return creature ~= nil and blessing:get(creature) == week()
end

local function prayer(_: E.DayStarted, _r: E.DayStartedResult)
    if W.game.weekday ~= C.weekday.monday or G.enabled("advanced_classes") then return end
    for _, hero in ipairs(W.game.heroes) do
        local owner = hero.owner
        if not owner or not owner.alive or hero:equipped(item.ironfistOfTheOgre) == 0 then continue end
        -- Two stacks of one creature give it two chances.
        local troops = hero.army.troops
        local creature = if #troops > 0 then W.game:creature(troops[G.roll(1, #troops)].creature) else nil
        if creature then blessing:set(creature, week()) end
    end
end

local function properties(_: E.Configuring, _r: E.ConfiguringResult)
    local shield = W.game:artifact(item.crimsonShieldOfRetribution)
    if shield then shield:strengthen(C.primary.defense, 2) end
end

local axeParts = {
    item.ogresClubOfHavoc, item.targOfTheRampagingOgre, item.crownOfTheSupremeMagi, item.tunicOfTheCyclopsKing,
}

local function recipe(_: E.Configuring, _r: E.ConfiguringResult)
    W.game.rules:addSet(item.barbarianLordsAxeOfFerocity, axeParts)
end

-- A Gate Key locks an own town for some days. The hero gets it back when the
-- town has stood open for as long again.
--
--     lock --- 5 days ---> open --- 5 days ---> the key returns
local gate = T.foundation.gate
local gateDays = 5
local locked, resting = State.town("gate_key.locked"), State.town("gate_key.resting")
local keeper = State.town("gate_key.keeper") :: State.Saved<W.Town, C.Hero>

local function lockGate(e: E.Visiting, _: E.VisitingResult)
    local hero = e.hero
    local town = if e.object then e.object.town else nil
    local owner = if hero then hero.owner else nil
    if not hero or not town or not owner or not owner.present or town.owner ~= owner or locked:get(town) > 0 then return end
    local key: W.Piece? = nil
    for _, piece in ipairs(hero.worn) do
        if piece.artifact == item.gateKey then key = piece end
    end
    if not key then return end
    local pictures = {N.buildingPicture(town.faction), C.building.fort, C.picture.artifact, item.gateKey}
    if resting:get(town) > 0 then
        W.ui:message(gate.recovering({days = resting:get(town)}), pictures)
        return
    end
    if not W.ui:ask(gate.lock({days = gateDays}), pictures) or not key:remove() then return end
    town.closed = true
    locked:set(town, gateDays)
    resting:set(town, gateDays)
    keeper:set(town, hero.id)
end

-- A full backpack delays the return for this town alone.
local function returnKeys(_: E.DayStarted, _r: E.DayStartedResult)
    for _, town in ipairs(W.game.towns) do
        local days, rest = locked:get(town), resting:get(town)
        if days > 0 then
            locked:set(town, days - 1)
            if days == 1 then town.closed = false end
        elseif rest > 0 then
            local hero = if rest == 1 then W.game:hero(keeper:get(town)) else nil
            if rest > 1 or (hero and hero:stow(item.gateKey)) then resting:set(town, rest - 1) end
        end
    end
end

return table.freeze({
    slot = slot, gifts = gifts, prayer = prayer, blessed = blessed, properties = properties, recipe = recipe,
    lockGate = lockGate, returnKeys = returnKeys,
})
