--!strict
local C = require("../api/catalog")
local W = require("../api/world")
local Lines = require("./rank_lines")
local Ranks = require("./stack_ranks")
local Training = require("./troop_training")
local game = W.game

-- What there is to tell about the experience of troops, in the words of WoG.
-- CrExpBon::ShowInfo, crexpo.cpp 4055, prepares the same.

-- The columns of zcrexp.txt.
export type Column = number
local column = table.freeze({note = 0, text = 1})

-- The rows of zcrexp.txt that are shown. The caption of a gain has the hint in
-- the next row, and for a spell or a summons what the tile says after that. A
-- hostile ward lets helpful spells through.
export type Phrase = number
local phrase = table.freeze({
    none = 0,
    -- The names of the ranks.
    basicRank = 1, noviceRank = 2, trainedRank = 3, skilledRank = 4, provenRank = 5, veteranRank = 6, adeptRank = 7,
    expertRank = 8, eliteRank = 9, masterRank = 10, aceRank = 11,
    blocked = 12, title = 13,
    -- The line about the troops, in parts.
    aboutRank = 14, aboutHas = 15, aboutHave = 16, aboutMost = 17, aboutPoints = 18,
    shares = 19, points = 21,
    attack = 23, defense = 25, health = 27, minDamage = 29, maxDamage = 31, speed = 33, shots = 35, casts = 37,
    flyingArmy = 39, flyingArmyTile = 41, shootingArmy = 42, shootingArmyTile = 44, extendedAttack = 45,
    extendedAttackTile = 47, alive = 48, aliveTile = 50, king1 = 51, king1Tile = 53, king2 = 54, king2Tile = 56,
    king3 = 57, king3Tile = 59, mindImmunity = 60, mindImmunityTile = 62, noMeleePenalty = 63,
    noMeleePenaltyTile = 65, fireImmunity = 66, fireImmunityTile = 68, twoAttacks = 69, twoAttacksTile = 71,
    freeAttack = 72, freeAttackTile = 74, noMorale = 75, noMoraleTile = 77, undead = 78, undeadTile = 80,
    multiHeaded = 81, multiHeadedTile = 83, dragon = 84, dragonTile = 86,
    unknownAbility = 87, block = 88, blockTile = 90, unknownGain = 91,
    -- What holds now, and yes and no in a cell and in a sentence.
    current = 92, unsetCell = 93, yesCell = 94, noCell = 95, unsetNow = 96, yesNow = 97, noNow = 98,
    -- The signs of a value.
    plus = 99, plusPercent = 100, percent = 101, equals = 102,
    discount = 103, discountTile = 105, upgrade = 106, fearsome = 107, fearsomeTile = 109, replies = 110,
    defending = 112, resistance = 114, farShot = 116, farShotTile = 118, overWalls = 119, overWallsTile = 121,
    ranks = 122, doubleBlow = 123, doubleBlowTile = 125,
    hatred = 126, hatredTile = 128, hatredNow = 129, castWithBlow = 130,
    enchantment = 133, enchantmentNone = 135, enchantmentBasic = 136, enchantmentAdvanced = 137,
    enchantmentExpert = 138, enchantmentNow = 139,
    expertCastBefore = 140, enchantmentArmy = 143, mercyHint = 144, mercyTile = 145, expertCastAfter = 146,
    returns = 149, returnsTile = 151,
    levelOneWard = 152, levelTwoWard = 155, levelThreeWard = 158, levelFourWard = 161, levelFiveWard = 164,
    coldWard = 167, firestormWard = 170, airWard = 173, fireWard = 176, waterWard = 179, earthWard = 182,
    lightningWard = 185, noWard = 188, meteorShowerWard = 191, decayWard = 194, dispelWard = 197,
    dispelHelpfulWard = 200, blindWard = 203, berserkWard = 206, hypnotizeWard = 209, muckAndMireWard = 212,
    piercing = 215, piercingTile = 217, charge = 218, chargeTile = 220, minus = 221, absorption = 222,
    regeneration = 224, regenerationHas = 226, regenerationOdds = 227, regenerationHealth = 228,
    cheerful = 229, cheerfulTile = 231, closeShot = 232, closeShotTile = 234, enchantmentArmyMayResist = 235,
    castsTile = 236, shotsTile = 237, repliesTile = 238, defendingTile = 239, resistanceTile = 240,
    absorptionTile = 241, withHelpful = 242, fearless = 243, fearlessTile = 245, reborn = 246, rebornTile = 248,
    shelter = 249, shelterTile = 251, deathStare = 252, deathStareTile = 254, enchantmentOthersMayResist = 255,
    deflected = 256, deflection = 257, deflectionHas = 259, deflectionOdds = 260, deflectionMay = 261,
    deflectionPart = 262,
    enchantmentArmyCell = 263, enchantmentArmyMayResistCell = 264, enchantmentOthersMayResistCell = 265,
    fireDamageWard = 266, directDamageWard = 269, hostileDispelWard = 272, mindWard = 275,
    escort = 302, escortUpgraded = 304, escortLarger = 305, escortUpgradedTile = 306, escortLargerTile = 307,
    summonOften = 308, summonOnce = 312, summonClones = 316, withoutHelpful = 320, castOdds = 321, moreDamage = 322,
    lessDamage = 323, hatredDoes = 324,
    advancedCastBefore = 326, basicCastBefore = 329, advancedCastAfter = 332, basicCastAfter = 335,
    -- The orders of a banner, below their title.
    orders = 339, healthOrder = 340, attackOrder = 341, defenseOrder = 342, damageOrder = 343, speedOrder = 344,
    trainingOrder = 345, piercingOrder = 346, guardOrder = 347, responseOrder = 348,
    wrongArtifact = 358, bannerThere = 359, noBanner = 362, bannerBonus = 364,
    shotsStory = 365, castsStory = 366, fearsomeStory = 367, repliesStory = 368, defendingStory = 369,
    resistanceStory = 370, absorptionStory = 371, farShotStory = 372, overWallsStory = 373, flyingArmyStory = 374,
    shootingArmyStory = 375, extendedAttackStory = 376, aliveStory = 377, king1Story = 378, king2Story = 379,
    king3Story = 380, mindImmunityStory = 381, noMeleePenaltyStory = 382, fireImmunityStory = 383,
    twoAttacksStory = 384, freeAttackStory = 385, noMoraleStory = 386, undeadStory = 387, multiHeadedStory = 388,
    dragonStory = 389, returnsStory = 390, chargeStory = 391, cheerfulStory = 392, closeShotStory = 393,
    fearlessStory = 394, rebornStory = 395, shelterStory = 396, blockStory = 397, discountStory = 398,
    doubleBlowStory = 399, hatredStory = 400, regenerationStory = 401, castWithBlowStory = 402,
    expertCastBeforeStory = 403, castBeforeStory = 404, expertCastAfterStory = 405, castAfterStory = 406,
    enchantmentStory = 407, piercingStory = 409, deathStareStory = 410, deflectionPartStory = 411,
    deflectionOddsStory = 412, escortUpgradedStory = 413, escortLargerStory = 414, summonOftenStory = 415,
    summonOnceStory = 416, summonClonesStory = 417,
    levelOneWardStory = 418, levelOneHostileWardStory = 419, levelTwoWardStory = 420, levelTwoHostileWardStory = 421,
    levelThreeWardStory = 422, levelThreeHostileWardStory = 423, levelFourWardStory = 424,
    levelFourHostileWardStory = 425, levelFiveWardStory = 426, levelFiveHostileWardStory = 427, coldWardStory = 428,
    firestormWardStory = 429, airWardStory = 430, airHostileWardStory = 431, fireWardStory = 432,
    fireHostileWardStory = 433, waterWardStory = 434, waterHostileWardStory = 435, earthWardStory = 436,
    earthHostileWardStory = 437, lightningWardStory = 438, noWardStory = 439, meteorShowerWardStory = 440,
    decayWardStory = 441, dispelWardStory = 442, dispelHelpfulWardStory = 443, blindWardStory = 444,
    berserkWardStory = 445, hypnotizeWardStory = 446, muckAndMireWardStory = 447, fireDamageWardStory = 448,
    directDamageWardStory = 449, hostileDispelWardStory = 450, mindWardStory = 451,
    bannerTile = 452, bannerTileFixed = 453, bannerFixed = 454, details = 455,
})

-- The pictures of DlgCrExp.def, each for something that is there. The frame
-- after it shows the same before it is there.
export type Picture = number
local picture = table.freeze({
    -- That of a Warlord's Banner. Zero also says that there is no picture.
    warlordsBanner = 0, none = 0,
    shots = 1, casts = 3, fearsome = 5, replies = 7, defending = 9, resistance = 11, absorption = 13, farShot = 15,
    overWalls = 17, flyingArmy = 19, shootingArmy = 21, extendedAttack = 23, alive = 25, king1 = 27, king2 = 29,
    king3 = 31, mindImmunity = 33, noMeleePenalty = 35, fireImmunity = 37, twoAttacks = 39, freeAttack = 41,
    noMorale = 43, undead = 45, multiHeaded = 47, dragon = 49, returns = 51, charge = 53, cheerful = 55,
    closeShot = 57, fearless = 59, reborn = 61, shelter = 63, block = 65, discount = 67, doubleBlow = 69, hatred = 71,
    regeneration = 73, castWithBlow = 75, castBefore = 77, castAfter = 79, enchantment = 81, piercing = 83,
    deathStare = 85, deflectionPart = 87, deflectionOdds = 89, escortUpgraded = 91, escortLarger = 93,
    summonOften = 95, summonOnce = 97, summonClones = 99,
    levelOneWard = 101, levelTwoWard = 103, levelThreeWard = 105, levelFourWard = 107, levelFiveWard = 109,
    coldWard = 111, firestormWard = 113, airWard = 115, fireWard = 117, waterWard = 119, earthWard = 121,
    lightningWard = 123, noWard = 125, meteorShowerWard = 127, decayWard = 129, dispelWard = 131,
    dispelHelpfulWard = 133, blindWard = 135, berserkWard = 137, hypnotizeWard = 139, muckAndMireWard = 141,
    fireDamageWard = 143, directDamageWard = 145, hostileDispelWard = 147, mindWard = 149, airHostileWard = 151,
    fireHostileWard = 153, waterHostileWard = 155, earthHostileWard = 157,
    place = 159,
})

-- Troops with everything that their rank depends on.
export type Sheet = {
    creature: C.Creature, lines: Lines.Lines, count: number, points: number, rank: Training.Grade,
    plan: Training.Schedule, order: Training.Order, banners: C.Amount,
}
-- A row of the table: one gain of the creature at each rank from 0 to 10.
export type Row = {caption: string, about: string, cells: {string}, now: string}
-- One ability among them. An idle one is still to come.
export type Tile = {frame: Picture, idle: boolean, text: string, hint: string, story: string}
export type Report = {rows: {Row}, tiles: {Tile}, about: string, banner: string}
local mostTiles = 8

local function say(row: Phrase, values: {string}?): string
    return game:cell("zcrexp.txt", row, column.text :: Column, values) or ""
end

-- ------------------------------------------------------------- the sheet

local function planOf(creature: C.Creature): Training.Schedule?
    local kind = game:creature(creature)
    return if kind then Training.schedule(creature, kind.tier - 1) else nil
end

local function plain(creature: C.Creature, count: number, points: number, order: Training.Order, banners: C.Amount): Sheet?
    local plan = planOf(creature)
    if not plan then return nil end
    return {
        creature = creature, lines = Lines.of(creature), count = math.max(1, count), points = points,
        rank = Training.rankAt(plan, points), plan = plan, order = order, banners = if order > Training.order.none then banners else 0,
    }
end

-- Of a stack in battle, a troop in an army or, without both, of a recruit.
-- Nothing where troops have no ranks.
local function sheet(creature: C.Creature, count: number, stack: W.Stack?, troop: W.Troop?): Sheet?
    if stack then
        local f = Ranks.of(stack)
        local plan = if f.rank >= Training.grade.basic then planOf(f.origin) else nil
        if not plan then return nil end
        return {
            creature = creature, lines = f.lines, count = math.max(1, count), points = Ranks.points:get(stack),
            rank = f.rank, plan = plan, order = f.order, banners = if f.order > Training.order.none then 1 else 0,
        }
    end
    if not Ranks.lasting() then return nil end
    if not troop then return plain(creature, count, 0, Training.order.none, 0) end
    return plain(creature, count, Training.experience:get(troop), Training.banner:get(troop), Training.banners:get(troop))
end

-- The same troops after their upgrade, which costs a quarter of the points.
local function upgraded(s: Sheet, creature: C.Creature): Sheet?
    return plain(creature, s.count, s.points * 75 // 100, s.order, s.banners)
end

-- What a rank needs. After the last one a stack can still gain a reserve.
local function need(s: Sheet, rank: Training.Grade): number
    return if rank > Training.grade.ace then s.plan.most else Training.pointsFor(s.plan, rank)
end

-- How many recruits the stack can take before its rank falls.
local function recruits(count: number, each: number, threshold: number): number
    if threshold == 0 then return 999999 end
    return math.max(0, math.min(2147483647, each * count // threshold) - count)
end

-- ------------------------------------------------------------ the numbers

-- The numbers of a row stand for a value, a share or for yes and no.
type Meaning = "value" | "percent" | "yesNo"

local function value(amount: number, sign: string): string
    local number = tostring(amount)
    if sign == "+" then return (if amount >= 0 then say(phrase.plus) else "") .. number end
    if sign == "-" then return (if amount >= 0 then say(phrase.minus) else "") .. number end
    if sign == "%" then return (if amount >= 0 then say(phrase.plusPercent) else "") .. number .. say(phrase.percent) end
    if sign == "=" then return say(phrase.equals) .. number end
    return ""
end

local function spoken(amount: number, sign: string, meaning: Meaning): string
    if meaning == "yesNo" then
        return say(if amount :: Lines.Grant == Lines.grant.unset then phrase.unsetCell elseif amount :: Lines.Grant == Lines.grant.yes then phrase.yesCell else phrase.noCell)
    end
    return value(amount, if meaning == "percent" then "%" else sign)
end

-- A cell has eight places and ends at the first space.
local function cell(text: string): string
    local stop = string.find(text, "%s")
    return string.sub(text, 1, math.min(8, (stop or #text + 1) - 1))
end

local function cells(line: Lines.Line, speak: (number) -> string): {string}
    local list: {string} = {}
    for rank: Training.Grade = Training.grade.basic, Training.grade.ace do table.insert(list, cell(speak(Lines.at(line, rank)))) end
    return list
end

-- The kinds of gains that differ in nothing but their texts and pictures:
-- kind and detail, the caption, the text of the tile, the long story and the
-- picture.
type Gain = {kind: string, detail: string, caption: Phrase, tile: Phrase, story: Phrase, frame: Picture, meaning: Meaning}
local function gain(
    kind: string, detail: string, caption: Phrase, tile: Phrase?, story: Phrase?, frame: Picture?, meaning: Meaning?
): Gain
    return {
        kind = kind, detail = detail, caption = caption, tile = tile or phrase.none, story = story or phrase.none, frame = frame or picture.warlordsBanner,
        meaning = meaning or "value",
    }
end
local gains: {Gain} = {
    gain("A", "", phrase.attack), gain("D", "", phrase.defense), gain("H", "", phrase.health), gain("m", "", phrase.minDamage), gain("M", "", phrase.maxDamage), gain("S", "", phrase.speed),
    gain("O", "", phrase.shots, phrase.shotsTile, phrase.shotsStory, picture.shots), gain("P", "", phrase.casts, phrase.castsTile, phrase.castsStory, picture.casts), gain("F", "", phrase.fearsome, phrase.fearsomeTile, phrase.fearsomeStory, picture.fearsome, "yesNo"),
    gain("R", "", phrase.replies, phrase.repliesTile, phrase.repliesStory, picture.replies), gain("d", "", phrase.defending, phrase.defendingTile, phrase.defendingStory, picture.defending), gain("W", "", phrase.resistance, phrase.resistanceTile, phrase.resistanceStory, picture.resistance),
    gain("g", "", phrase.absorption, phrase.absorptionTile, phrase.absorptionStory, picture.absorption), gain("i", "", phrase.farShot, phrase.farShotTile, phrase.farShotStory, picture.farShot, "yesNo"), gain("o", "", phrase.overWalls, phrase.overWallsTile, phrase.overWallsStory, picture.overWalls, "yesNo"),
    gain("f", "F", phrase.flyingArmy, phrase.flyingArmyTile, phrase.flyingArmyStory, picture.flyingArmy, "yesNo"), gain("f", "S", phrase.shootingArmy, phrase.shootingArmyTile, phrase.shootingArmyStory, picture.shootingArmy, "yesNo"),
    gain("f", "B", phrase.extendedAttack, phrase.extendedAttackTile, phrase.extendedAttackStory, picture.extendedAttack, "yesNo"), gain("f", "L", phrase.alive, phrase.aliveTile, phrase.aliveStory, picture.alive, "yesNo"),
    gain("f", "1", phrase.king1, phrase.king1Tile, phrase.king1Story, picture.king1, "yesNo"), gain("f", "2", phrase.king2, phrase.king2Tile, phrase.king2Story, picture.king2, "yesNo"),
    gain("f", "3", phrase.king3, phrase.king3Tile, phrase.king3Story, picture.king3, "yesNo"), gain("f", "P", phrase.mindImmunity, phrase.mindImmunityTile, phrase.mindImmunityStory, picture.mindImmunity, "yesNo"),
    gain("f", "E", phrase.noMeleePenalty, phrase.noMeleePenaltyTile, phrase.noMeleePenaltyStory, picture.noMeleePenalty, "yesNo"), gain("f", "I", phrase.fireImmunity, phrase.fireImmunityTile, phrase.fireImmunityStory, picture.fireImmunity, "yesNo"),
    gain("f", "D", phrase.twoAttacks, phrase.twoAttacksTile, phrase.twoAttacksStory, picture.twoAttacks, "yesNo"), gain("f", "R", phrase.freeAttack, phrase.freeAttackTile, phrase.freeAttackStory, picture.freeAttack, "yesNo"),
    gain("f", "M", phrase.noMorale, phrase.noMoraleTile, phrase.noMoraleStory, picture.noMorale, "yesNo"), gain("f", "U", phrase.undead, phrase.undeadTile, phrase.undeadStory, picture.undead, "yesNo"),
    gain("f", "A", phrase.multiHeaded, phrase.multiHeadedTile, phrase.multiHeadedStory, picture.multiHeaded, "yesNo"), gain("f", "G", phrase.dragon, phrase.dragonTile, phrase.dragonStory, picture.dragon, "yesNo"),
    gain("f", "b", phrase.returns, phrase.returnsTile, phrase.returnsStory, picture.returns, "yesNo"), gain("f", "c", phrase.charge, phrase.chargeTile, phrase.chargeStory, picture.charge, "yesNo"),
    gain("f", "m", phrase.cheerful, phrase.cheerfulTile, phrase.cheerfulStory, picture.cheerful, "yesNo"), gain("f", "s", phrase.closeShot, phrase.closeShotTile, phrase.closeShotStory, picture.closeShot, "yesNo"),
    gain("f", "f", phrase.fearless, phrase.fearlessTile, phrase.fearlessStory, picture.fearless, "yesNo"), gain("f", "r", phrase.reborn, phrase.rebornTile, phrase.rebornStory, picture.reborn, "yesNo"),
    gain("f", "u", phrase.shelter, phrase.shelterTile, phrase.shelterStory, picture.shelter, "yesNo"),
    gain("B", "", phrase.block, phrase.blockTile, phrase.blockStory, picture.block), gain("C", "", phrase.discount, phrase.discountTile, phrase.discountStory, picture.discount), gain("e", "", phrase.doubleBlow, phrase.doubleBlowTile, phrase.doubleBlowStory, picture.doubleBlow),
    gain("b", "", phrase.piercing, phrase.piercingTile, phrase.piercingStory, picture.piercing), gain("E", "", phrase.deathStare, phrase.deathStareTile, phrase.deathStareStory, picture.deathStare),
}

-- Spells that the creature casts at some odds, and creatures that join it.
type Entry = number
local entry = table.freeze({caption = 1, story = 2, picture = 3})
local casts: {[string]: {Phrase}} = {
    c = {phrase.castWithBlow, phrase.castWithBlowStory, picture.castWithBlow :: Picture}, p = {phrase.expertCastBefore, phrase.expertCastBeforeStory, picture.castBefore :: Picture}, J = {phrase.advancedCastBefore, phrase.castBeforeStory, picture.castBefore :: Picture},
    j = {phrase.basicCastBefore, phrase.castBeforeStory, picture.castBefore :: Picture},
    a = {phrase.expertCastAfter, phrase.expertCastAfterStory, picture.castAfter :: Picture}, K = {phrase.advancedCastAfter, phrase.castAfterStory, picture.castAfter :: Picture}, k = {phrase.basicCastAfter, phrase.castAfterStory, picture.castAfter :: Picture},
}
local summons: {[string]: {Phrase}} = {
    U = {phrase.summonOften, phrase.summonOftenStory, picture.summonOften :: Picture}, u = {phrase.summonOnce, phrase.summonOnceStory, picture.summonOnce :: Picture}, l = {phrase.summonClones, phrase.summonClonesStory, picture.summonClones :: Picture}
}

-- Immunities to spells. The second text tells whether helpful spells are among
-- them, where there are such.
type WardEntry = number
local wardEntry = table.freeze({caption = 1, helpful = 2, story = 3, picture = 4})
local wards: {[string]: {Phrase}} = {
    ["6"] = {phrase.levelOneWard, phrase.withHelpful, phrase.levelOneWardStory, picture.levelOneWard :: Picture}, ["1"] = {phrase.levelOneWard, phrase.withoutHelpful, phrase.levelOneHostileWardStory, picture.levelOneWard :: Picture},
    ["7"] = {phrase.levelTwoWard, phrase.withHelpful, phrase.levelTwoWardStory, picture.levelTwoWard :: Picture}, ["2"] = {phrase.levelTwoWard, phrase.withoutHelpful, phrase.levelTwoHostileWardStory, picture.levelTwoWard :: Picture},
    ["8"] = {phrase.levelThreeWard, phrase.withHelpful, phrase.levelThreeWardStory, picture.levelThreeWard :: Picture}, ["3"] = {phrase.levelThreeWard, phrase.withoutHelpful, phrase.levelThreeHostileWardStory, picture.levelThreeWard :: Picture},
    ["9"] = {phrase.levelFourWard, phrase.withHelpful, phrase.levelFourWardStory, picture.levelFourWard :: Picture}, ["4"] = {phrase.levelFourWard, phrase.withoutHelpful, phrase.levelFourHostileWardStory, picture.levelFourWard :: Picture},
    [":"] = {phrase.levelFiveWard, phrase.withHelpful, phrase.levelFiveWardStory, picture.levelFiveWard :: Picture}, ["5"] = {phrase.levelFiveWard, phrase.withoutHelpful, phrase.levelFiveHostileWardStory, picture.levelFiveWard :: Picture},
    C = {phrase.coldWard, phrase.none, phrase.coldWardStory, picture.coldWard :: Picture}, R = {phrase.firestormWard, phrase.none, phrase.firestormWardStory, picture.firestormWard :: Picture},
    a = {phrase.airWard, phrase.withHelpful, phrase.airWardStory, picture.airWard :: Picture}, A = {phrase.airWard, phrase.withoutHelpful, phrase.airHostileWardStory, picture.airHostileWard :: Picture},
    f = {phrase.fireWard, phrase.withHelpful, phrase.fireWardStory, picture.fireWard :: Picture}, F = {phrase.fireWard, phrase.withoutHelpful, phrase.fireHostileWardStory, picture.fireHostileWard :: Picture},
    w = {phrase.waterWard, phrase.withHelpful, phrase.waterWardStory, picture.waterWard :: Picture}, W = {phrase.waterWard, phrase.withoutHelpful, phrase.waterHostileWardStory, picture.waterHostileWard :: Picture},
    e = {phrase.earthWard, phrase.withHelpful, phrase.earthWardStory, picture.earthWard :: Picture}, E = {phrase.earthWard, phrase.withoutHelpful, phrase.earthHostileWardStory, picture.earthHostileWard :: Picture},
    L = {phrase.lightningWard, phrase.none, phrase.lightningWardStory, picture.lightningWard :: Picture}, ["0"] = {phrase.noWard, phrase.none, phrase.noWardStory, picture.noWard :: Picture},
    M = {phrase.meteorShowerWard, phrase.none, phrase.meteorShowerWardStory, picture.meteorShowerWard :: Picture}, I = {phrase.decayWard, phrase.none, phrase.decayWardStory, picture.decayWard :: Picture},
    P = {phrase.dispelWard, phrase.none, phrase.dispelWardStory, picture.dispelWard :: Picture}, N = {phrase.dispelHelpfulWard, phrase.none, phrase.dispelHelpfulWardStory, picture.dispelHelpfulWard :: Picture},
    B = {phrase.blindWard, phrase.none, phrase.blindWardStory, picture.blindWard :: Picture}, K = {phrase.berserkWard, phrase.none, phrase.berserkWardStory, picture.berserkWard :: Picture},
    H = {phrase.hypnotizeWard, phrase.none, phrase.hypnotizeWardStory, picture.hypnotizeWard :: Picture}, S = {phrase.muckAndMireWard, phrase.none, phrase.muckAndMireWardStory, picture.muckAndMireWard :: Picture},
    O = {phrase.fireDamageWard, phrase.none, phrase.fireDamageWardStory, picture.fireDamageWard :: Picture}, D = {phrase.directDamageWard, phrase.none, phrase.directDamageWardStory, picture.directDamageWard :: Picture},
    p = {phrase.hostileDispelWard, phrase.none, phrase.hostileDispelWardStory, picture.hostileDispelWard :: Picture}, m = {phrase.mindWard, phrase.none, phrase.mindWardStory, picture.mindWard :: Picture},
}

local function creatures(id: C.Creature): string
    local kind = game:creature(id)
    return if kind then kind.plural else ""
end

local function spellName(id: C.Spell): string
    local one = game:spell(id)
    return if one then one.name else ""
end

-- ------------------------------------------------------------ the report

-- `gives` when the hero has room to take a banner back.
local function report(s: Sheet, gives: boolean): Report
    local rows: {Row}, tiles: {Tile} = {}, {}

    local function begin(caption: Phrase): Row
        return {caption = say(caption), about = say(caption + 1), cells = {}, now = ""}
    end
    local function tile(row: Row, text: string, story: Phrase, frame: Picture, has: boolean)
        if #tiles >= mostTiles then return end
        table.insert(tiles, {
            frame = if has then frame else frame + 1, idle = not has, text = row.caption .. "\n" .. text, hint = row.now,
            story = if story > phrase.none then say(story) else "",
        })
    end
    local function standing(row: Row, line: Lines.Line, meaning: Meaning)
        local level = Lines.at(line, s.rank)
        local now = if meaning == "yesNo" then
                say(if level :: Lines.Grant == Lines.grant.unset then phrase.unsetNow elseif level :: Lines.Grant == Lines.grant.yes then phrase.yesNow else phrase.noNow)
            else value(level, string.char(line.detail))
        row.now = say(phrase.current) .. now .. " [ " .. row.caption .. " ] "
    end
    local function fill(row: Row, line: Lines.Line, meaning: Meaning)
        row.cells = cells(line, function(level: number): string return spoken(level, string.char(line.detail), meaning) end)
    end

    local function add(line: Lines.Line): Row?
        local kind, detail, level: C.Amount = line.kind, line.detail, Lines.at(line, s.rank)
        for _, g in ipairs(gains) do
            if g.kind ~= kind or (g.detail ~= "" and string.byte(g.detail) ~= detail) then continue end
            local row = begin(g.caption)
            fill(row, line, g.meaning)
            standing(row, line, g.meaning)
            if g.tile > phrase.none then
                tile(row, say(g.tile), g.story, g.frame,
                    if g.meaning == "yesNo" then level :: Lines.Grant == Lines.grant.yes else level ~= 0)
            end
            return row
        end
        local cast, summon = casts[kind], summons[kind]
        if cast then
            local row, what = begin(cast[entry.caption :: Entry]), say(cast[entry.caption :: Entry] + 2) .. spellName(detail)
            if game:spell(detail) then row.now = what .. say(phrase.castOdds) .. tostring(level) .. say(phrase.percent) end
            -- Behind the last tile the original leaves this row without numbers.
            if #tiles < mostTiles then fill(row, line, "percent") end
            tile(row, what, cast[entry.story :: Entry], cast[entry.picture :: Entry], level ~= 0)
            return row
        elseif summon then
            local row = begin(summon[entry.caption :: Entry])
            fill(row, line, "percent")
            row.now = say(summon[entry.caption :: Entry] + 2)
            tile(row, say(summon[entry.caption :: Entry] + 3) .. creatures(detail), summon[entry.story :: Entry], summon[entry.picture :: Entry], level ~= 0)
            return row
        elseif kind == "h" then
            -- Above 200 the number stands for less damage. A step is 10%.
            local less = level > 200
            local function percent(n: number): string return value((if n > 200 then 200 - n else n) * 10, "%") end
            local row = begin(phrase.hatred)
            if less then row.about = say(phrase.mercyHint) end
            row.cells = cells(line, percent)
            row.now = say(phrase.hatredNow) .. creatures(detail) .. say(phrase.hatredDoes) .. percent(level) .. say(if less then phrase.lessDamage else phrase.moreDamage)
            tile(row, say(if less then phrase.mercyTile else phrase.hatredTile) .. creatures(detail), phrase.hatredStory, picture.hatred, level ~= 0)
            return row
        elseif kind == "r" then
            local row = begin(phrase.regeneration)
            row.cells = cells(line, function(n: number): string return value(n, "=") end)
            row.now = say(phrase.regenerationHas) .. tostring(detail) .. say(phrase.regenerationOdds) .. tostring(level) .. say(phrase.regenerationHealth)
            tile(row, row.now, phrase.regenerationStory, picture.regeneration, level ~= 0)
            return row
        elseif kind == "s" then
            -- From four on it is a spell of the whole army.
            local row = begin(phrase.enchantment)
            row.cells = cells(line, function(n: Lines.Enchantment): string
                return say(if n > Lines.enchantment.expert then 259 + n else phrase.enchantmentNone :: Phrase + n)
            end)
            row.now = (if level :: Lines.Enchantment >= Lines.enchantment.army and level :: Lines.Enchantment <= Lines.enchantment.othersMayResist
                then say(if level :: Lines.Enchantment == Lines.enchantment.army then phrase.enchantmentArmy elseif level :: Lines.Enchantment == Lines.enchantment.armyMayResist then phrase.enchantmentArmyMayResist else phrase.enchantmentOthersMayResist)
                else say(phrase.enchantmentNow, {say(phrase.enchantmentNone :: Phrase + level)})) .. spellName(detail)
            tile(row, row.now, phrase.enchantmentStory, picture.enchantment, level ~= 0)
            return row
        elseif kind == "w" then
            -- A kind of immunity that the game does not know has no row.
            local ward = wards[string.char(detail)]
            if not ward then return nil end
            local row = begin(ward[wardEntry.caption :: WardEntry])
            fill(row, line, "yesNo")
            standing(row, line, "yesNo")
            tile(row, say(ward[wardEntry.caption :: WardEntry] + 2) .. (if ward[wardEntry.helpful :: WardEntry] > phrase.none then say(ward[wardEntry.helpful :: WardEntry]) else ""),
                ward[wardEntry.story :: WardEntry], ward[wardEntry.picture :: WardEntry], level ~= 0)
            return row
        elseif kind == "L" then
            -- From 100 on the detail gives the odds, below the part held off.
            local odds = detail :: C.Amount >= 100
            local row = begin(phrase.deflection)
            fill(row, line, "percent")
            row.now = if odds then say(phrase.deflectionHas) .. tostring(detail - 100) .. say(phrase.deflectionOdds) else say(phrase.deflectionMay) .. tostring(detail + 1) .. say(phrase.deflectionPart)
            tile(row, row.now, if odds then phrase.deflectionPartStory else phrase.deflectionOddsStory, if odds then picture.deflectionPart else picture.deflectionOdds, level ~= 0)
            return row
        elseif kind == "G" then
            local whole = detail == string.byte("=")
            local row = begin(phrase.escort)
            fill(row, line, if whole then "yesNo" else "percent")
            row.now = say(if whole then phrase.escortUpgraded else phrase.escortLarger)
            tile(row, say(if whole then phrase.escortUpgradedTile else phrase.escortLargerTile), if whole then phrase.escortUpgradedStory else phrase.escortLargerStory, if whole then picture.escortUpgraded else picture.escortLarger, level ~= 0)
            return row
        end
        local meaning: Meaning = if kind == "f" then "yesNo" else "value"
        local row: Row = {caption = say(if kind == "f" then phrase.unknownAbility else phrase.unknownGain), about = "", cells = {}, now = ""}
        fill(row, line, meaning)
        standing(row, line, meaning)
        return row
    end

    local limit = s.plan.limit
    local share, points = begin(phrase.shares), begin(phrase.points)
    for rank: Training.Grade = Training.grade.basic, Training.grade.ace do
        table.insert(share.cells, cell(tostring(need(s, rank) * 100 // math.max(limit, 1)) .. "%"))
        table.insert(points.cells, cell(tostring(need(s, rank))))
    end
    table.insert(rows, share)
    table.insert(rows, points)
    for _, line in ipairs(s.lines) do
        local row = add(line)
        if row then table.insert(rows, row) end
    end

    local banner = say(phrase.noBanner)
    if s.order > Training.order.none then
        local bonus = say(phrase.orders :: Phrase + s.order)
        banner = say(phrase.bannerBonus, {bonus})
        if #tiles < mostTiles then
            table.insert(tiles, {frame = picture.warlordsBanner, idle = false, text = say(if gives then phrase.bannerTile else phrase.bannerTileFixed) .. "\n" .. bonus, hint = say(phrase.bannerFixed), story = ""})
        end
    end
    local many, kind = s.count > 1, game:creature(s.creature)
    local name = if not kind then "" elseif many then kind.plural else kind.name
    local about = (if many then tostring(s.count) .. " " else "") .. say(s.rank + 1) .. " " .. name .. say(phrase.aboutRank)
        .. tostring(s.rank) .. say(if many then phrase.aboutHave else phrase.aboutHas) .. tostring(s.points) .. say(phrase.aboutMost) .. tostring(s.plan.most) .. say(phrase.aboutPoints)
    return {rows = rows, tiles = tiles, about = about, banner = banner}
end

return table.freeze({
    column = column, phrase = phrase, picture = picture,
    say = say, sheet = sheet, upgraded = upgraded, need = need, recruits = recruits, report = report})
