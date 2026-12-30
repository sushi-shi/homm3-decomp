--!strict
-- What an artifact is, beside its quality and where it is worn.
local C = require("../api/catalog")
local item, place = C.item, C.place

-- The spell book, a spell scroll, the Grail and the war machines.
local function special(id: C.Item): boolean
    return id <= item.firstAidTent
end
-- An artifact that can change hands. Two numbers of the game are only marks
-- for the places of a hero.
local function tradable(id: C.Item): boolean
    return not special(id) and id ~= item.artifactLock and id ~= item.highlightedSlot
end
-- What WoG added, from the Axe of Smashing on.
local function added(id: C.Item): boolean
    return id >= item.axeOfSmashing
end
-- The last ten of them, which the advanced classes make into their regalia.
local function regalia(id: C.Item): boolean
    return id >= item.blankHelmet
end
-- What only a Commander can wear, from the Axe of Smashing to Slava's Ring.
local function commanderGear(id: C.Item): boolean
    return id >= item.axeOfSmashing and id <= item.slavasRingOfPower
end
-- They bring resources every day.
local function income(id: C.Item): boolean
    return (id >= item.everflowingCrystalCloak and id <= item.endlessPurseOfGold) or id == item.cornucopia
end

-- Artifacts that help with the same thing, by a skill or by what they do.
local helps = table.freeze({
    necromancy = {item.amuletOfTheUndertaker, item.vampiresCowl, item.deadMansBoots},
    resistance = {item.garnitureOfInterference, item.surcoatOfCounterpoise, item.bootsOfPolarity},
    archery = {item.bowOfElvenCherrywood, item.bowstringOfTheUnicornsMane, item.angelFeatherArrows},
    eagleEye = {item.birdOfPerception, item.stoicWatchman, item.emblemOfCognizance},
    diplomacy = {item.statesmansMedal, item.diplomatsRing, item.ambassadorsSash},
    mana = {item.charmOfMana, item.talismanOfMana, item.mysticOrbOfMana},
    growth = {item.legsOfLegion, item.hipsOfLegion, item.torsoOfLegion, item.armsOfLegion, item.headOfLegion},
    luck = {item.stillEyeOfTheDragon, item.cloverOfFortune, item.cardsOfProphecy, item.ladybirdOfLuck},
})

-- The places of the war machines and the spell book on a hero.
local function kitPlace(at: C.Place): boolean
    return at >= place.warMachine1 and at <= place.spellbook
end

return table.freeze({
    special = special, tradable = tradable, added = added, regalia = regalia, commanderGear = commanderGear,
    income = income, helps = helps, kitPlace = kitPlace,
})
