--!strict
-- Artifacts that belong together. What an artifact is stands in the catalog:
-- `C.items.income(id)`.
local item = require("./catalog").item

-- Artifacts that help with the same thing, by a skill or by what they do.
local helps = table.freeze({
    necromancy = {item.amuletOfTheUndertaker, item.vampiresCowl, item.deadMansBoots},
    resistance = {item.garnitureOfInterference, item.surcoatOfCounterpoise, item.bootsOfPolarity},
    archery = {item.bowOfElvenCherrywood, item.bowstringOfTheUnicornsMane, item.angelFeatherArrows},
    eagleEye = {item.birdOfPerception, item.stoicWatchman, item.emblemOfCognizance},
    diplomacy = {item.statesmansMedal, item.diplomatsRing, item.ambassadorsSash},
    mana = {item.charmOfMana, item.talismanOfMana, item.mysticOrbOfMana},
    growth = {item.legsOfLegion, item.loinsOfLegion, item.torsoOfLegion, item.armsOfLegion, item.headOfLegion},
    luck = {item.stillEyeOfTheDragon, item.cloverOfFortune, item.cardsOfProphecy, item.ladybirdOfLuck},
})

return table.freeze({helps = helps})
