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
    return game:cell("zcrexp.txt", row, 1 :: Column, values) or ""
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
        rank = Training.rankAt(plan, points), plan = plan, order = order, banners = if order > 0 then banners else 0,
    }
end

-- Of a stack in battle, a troop in an army or, without both, of a recruit.
-- Nothing where troops have no ranks.
local function sheet(creature: C.Creature, count: number, stack: W.Stack?, troop: W.Troop?): Sheet?
    if stack then
        local f = Ranks.of(stack)
        local plan = if f.rank >= 0 then planOf(f.origin) else nil
        if not plan then return nil end
        return {
            creature = creature, lines = f.lines, count = math.max(1, count), points = Ranks.points:get(stack),
            rank = f.rank, plan = plan, order = f.order, banners = if f.order > 0 then 1 else 0,
        }
    end
    if not Ranks.lasting() then return nil end
    if not troop then return plain(creature, count, 0, 0, 0) end
    return plain(creature, count, Training.experience:get(troop), Training.banner:get(troop), Training.banners:get(troop))
end

-- The same troops after their upgrade, which costs a quarter of the points.
local function upgraded(s: Sheet, creature: C.Creature): Sheet?
    return plain(creature, s.count, s.points * 75 // 100, s.order, s.banners)
end

-- What a rank needs. After the last one a stack can still gain a reserve.
local function need(s: Sheet, rank: Training.Grade): number
    return if rank > 10 then s.plan.most else Training.pointsFor(s.plan, rank)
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
    if sign == "+" then return (if amount >= 0 then say(99) else "") .. number end
    if sign == "-" then return (if amount >= 0 then say(221) else "") .. number end
    if sign == "%" then return (if amount >= 0 then say(100) else "") .. number .. say(101) end
    if sign == "=" then return say(102) .. number end
    return ""
end

local function spoken(amount: number, sign: string, meaning: Meaning): string
    if meaning == "yesNo" then
        return say(if amount :: Lines.Grant == 2 then 93 elseif amount :: Lines.Grant == 1 then 94 else 95)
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
    for rank: Training.Grade = 0, 10 do table.insert(list, cell(speak(Lines.at(line, rank)))) end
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
        kind = kind, detail = detail, caption = caption, tile = tile or 0, story = story or 0, frame = frame or 0,
        meaning = meaning or "value",
    }
end
local gains: {Gain} = {
    gain("A", "", 23), gain("D", "", 25), gain("H", "", 27), gain("m", "", 29), gain("M", "", 31), gain("S", "", 33),
    gain("O", "", 35, 237, 365, 1), gain("P", "", 37, 236, 366, 3), gain("F", "", 107, 109, 367, 5, "yesNo"),
    gain("R", "", 110, 238, 368, 7), gain("d", "", 112, 239, 369, 9), gain("W", "", 114, 240, 370, 11),
    gain("g", "", 222, 241, 371, 13), gain("i", "", 116, 118, 372, 15, "yesNo"), gain("o", "", 119, 121, 373, 17, "yesNo"),
    gain("f", "F", 39, 41, 374, 19, "yesNo"), gain("f", "S", 42, 44, 375, 21, "yesNo"),
    gain("f", "B", 45, 47, 376, 23, "yesNo"), gain("f", "L", 48, 50, 377, 25, "yesNo"),
    gain("f", "1", 51, 53, 378, 27, "yesNo"), gain("f", "2", 54, 56, 379, 29, "yesNo"),
    gain("f", "3", 57, 59, 380, 31, "yesNo"), gain("f", "P", 60, 62, 381, 33, "yesNo"),
    gain("f", "E", 63, 65, 382, 35, "yesNo"), gain("f", "I", 66, 68, 383, 37, "yesNo"),
    gain("f", "D", 69, 71, 384, 39, "yesNo"), gain("f", "R", 72, 74, 385, 41, "yesNo"),
    gain("f", "M", 75, 77, 386, 43, "yesNo"), gain("f", "U", 78, 80, 387, 45, "yesNo"),
    gain("f", "A", 81, 83, 388, 47, "yesNo"), gain("f", "G", 84, 86, 389, 49, "yesNo"),
    gain("f", "b", 149, 151, 390, 51, "yesNo"), gain("f", "c", 218, 220, 391, 53, "yesNo"),
    gain("f", "m", 229, 231, 392, 55, "yesNo"), gain("f", "s", 232, 234, 393, 57, "yesNo"),
    gain("f", "f", 243, 245, 394, 59, "yesNo"), gain("f", "r", 246, 248, 395, 61, "yesNo"),
    gain("f", "u", 249, 251, 396, 63, "yesNo"),
    gain("B", "", 88, 90, 397, 65), gain("C", "", 103, 105, 398, 67), gain("e", "", 123, 125, 399, 69),
    gain("b", "", 215, 217, 409, 83), gain("E", "", 252, 254, 410, 85),
}

-- Spells that the creature casts at some odds, and creatures that join it.
type Entry = number
local entry = table.freeze({caption = 1, story = 2, picture = 3})
local casts: {[string]: {Phrase}} = {
    c = {130, 402, 75 :: Picture}, p = {140, 403, 77 :: Picture}, J = {326, 404, 77 :: Picture},
    j = {329, 404, 77 :: Picture},
    a = {146, 405, 79 :: Picture}, K = {332, 406, 79 :: Picture}, k = {335, 406, 79 :: Picture},
}
local summons: {[string]: {Phrase}} = {
    U = {308, 415, 95 :: Picture}, u = {312, 416, 97 :: Picture}, l = {316, 417, 99 :: Picture}
}

-- Immunities to spells. The second text tells whether helpful spells are among
-- them, where there are such.
type WardEntry = number
local wardEntry = table.freeze({caption = 1, helpful = 2, story = 3, picture = 4})
local wards: {[string]: {Phrase}} = {
    ["6"] = {152, 242, 418, 101 :: Picture}, ["1"] = {152, 320, 419, 101 :: Picture},
    ["7"] = {155, 242, 420, 103 :: Picture}, ["2"] = {155, 320, 421, 103 :: Picture},
    ["8"] = {158, 242, 422, 105 :: Picture}, ["3"] = {158, 320, 423, 105 :: Picture},
    ["9"] = {161, 242, 424, 107 :: Picture}, ["4"] = {161, 320, 425, 107 :: Picture},
    [":"] = {164, 242, 426, 109 :: Picture}, ["5"] = {164, 320, 427, 109 :: Picture},
    C = {167, 0, 428, 111 :: Picture}, R = {170, 0, 429, 113 :: Picture},
    a = {173, 242, 430, 115 :: Picture}, A = {173, 320, 431, 151 :: Picture},
    f = {176, 242, 432, 117 :: Picture}, F = {176, 320, 433, 153 :: Picture},
    w = {179, 242, 434, 119 :: Picture}, W = {179, 320, 435, 155 :: Picture},
    e = {182, 242, 436, 121 :: Picture}, E = {182, 320, 437, 157 :: Picture},
    L = {185, 0, 438, 123 :: Picture}, ["0"] = {188, 0, 439, 125 :: Picture},
    M = {191, 0, 440, 127 :: Picture}, I = {194, 0, 441, 129 :: Picture},
    P = {197, 0, 442, 131 :: Picture}, N = {200, 0, 443, 133 :: Picture},
    B = {203, 0, 444, 135 :: Picture}, K = {206, 0, 445, 137 :: Picture},
    H = {209, 0, 446, 139 :: Picture}, S = {212, 0, 447, 141 :: Picture},
    O = {266, 0, 448, 143 :: Picture}, D = {269, 0, 449, 145 :: Picture},
    p = {272, 0, 450, 147 :: Picture}, m = {275, 0, 451, 149 :: Picture},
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
            story = if story > 0 then say(story) else "",
        })
    end
    local function standing(row: Row, line: Lines.Line, meaning: Meaning)
        local level = Lines.at(line, s.rank)
        local now = if meaning == "yesNo" then
                say(if level :: Lines.Grant == 2 then 96 elseif level :: Lines.Grant == 1 then 97 else 98)
            else value(level, string.char(line.detail))
        row.now = say(92) .. now .. " [ " .. row.caption .. " ] "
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
            if g.tile > 0 then
                tile(row, say(g.tile), g.story, g.frame,
                    if g.meaning == "yesNo" then level :: Lines.Grant == 1 else level ~= 0)
            end
            return row
        end
        local cast, summon = casts[kind], summons[kind]
        if cast then
            local row, what = begin(cast[1 :: Entry]), say(cast[1 :: Entry] + 2) .. spellName(detail)
            if game:spell(detail) then row.now = what .. say(321) .. tostring(level) .. say(101) end
            -- Behind the last tile the original leaves this row without numbers.
            if #tiles < mostTiles then fill(row, line, "percent") end
            tile(row, what, cast[2 :: Entry], cast[3 :: Entry], level ~= 0)
            return row
        elseif summon then
            local row = begin(summon[1 :: Entry])
            fill(row, line, "percent")
            row.now = say(summon[1 :: Entry] + 2)
            tile(row, say(summon[1 :: Entry] + 3) .. creatures(detail), summon[2 :: Entry], summon[3 :: Entry], level ~= 0)
            return row
        elseif kind == "h" then
            -- Above 200 the number stands for less damage. A step is 10%.
            local less = level > 200
            local function percent(n: number): string return value((if n > 200 then 200 - n else n) * 10, "%") end
            local row = begin(126)
            if less then row.about = say(144) end
            row.cells = cells(line, percent)
            row.now = say(129) .. creatures(detail) .. say(324) .. percent(level) .. say(if less then 323 else 322)
            tile(row, say(if less then 145 else 128) .. creatures(detail), 400, 71, level ~= 0)
            return row
        elseif kind == "r" then
            local row = begin(224)
            row.cells = cells(line, function(n: number): string return value(n, "=") end)
            row.now = say(226) .. tostring(detail) .. say(227) .. tostring(level) .. say(228)
            tile(row, row.now, 401, 73, level ~= 0)
            return row
        elseif kind == "s" then
            -- From four on it is a spell of the whole army.
            local row = begin(133)
            row.cells = cells(line, function(n: Lines.Enchantment): string
                return say(if n > 3 then 259 + n else 135 :: Phrase + n)
            end)
            row.now = (if level :: Lines.Enchantment >= 4 and level :: Lines.Enchantment <= 6
                then say(if level :: Lines.Enchantment == 4 then 143 elseif level :: Lines.Enchantment == 5 then 235 else 255)
                else say(139, {say(135 :: Phrase + level)})) .. spellName(detail)
            tile(row, row.now, 407, 81, level ~= 0)
            return row
        elseif kind == "w" then
            -- A kind of immunity that the game does not know has no row.
            local ward = wards[string.char(detail)]
            if not ward then return nil end
            local row = begin(ward[1 :: WardEntry])
            fill(row, line, "yesNo")
            standing(row, line, "yesNo")
            tile(row, say(ward[1 :: WardEntry] + 2) .. (if ward[2 :: WardEntry] > 0 then say(ward[2 :: WardEntry]) else ""),
                ward[3 :: WardEntry], ward[4 :: WardEntry], level ~= 0)
            return row
        elseif kind == "L" then
            -- From 100 on the detail gives the odds, below the part held off.
            local odds = detail :: C.Amount >= 100
            local row = begin(257)
            fill(row, line, "percent")
            row.now = if odds then say(259) .. tostring(detail - 100) .. say(260) else say(261) .. tostring(detail + 1) .. say(262)
            tile(row, row.now, if odds then 411 else 412, if odds then 87 else 89, level ~= 0)
            return row
        elseif kind == "G" then
            local whole = detail == string.byte("=")
            local row = begin(302)
            fill(row, line, if whole then "yesNo" else "percent")
            row.now = say(if whole then 304 else 305)
            tile(row, say(if whole then 306 else 307), if whole then 413 else 414, if whole then 91 else 93, level ~= 0)
            return row
        end
        local meaning: Meaning = if kind == "f" then "yesNo" else "value"
        local row: Row = {caption = say(if kind == "f" then 87 else 91), about = "", cells = {}, now = ""}
        fill(row, line, meaning)
        standing(row, line, meaning)
        return row
    end

    local limit = s.plan.limit
    local share, points = begin(19), begin(21)
    for rank: Training.Grade = 0, 10 do
        table.insert(share.cells, cell(tostring(need(s, rank) * 100 // math.max(limit, 1)) .. "%"))
        table.insert(points.cells, cell(tostring(need(s, rank))))
    end
    table.insert(rows, share)
    table.insert(rows, points)
    for _, line in ipairs(s.lines) do
        local row = add(line)
        if row then table.insert(rows, row) end
    end

    local banner = say(362)
    if s.order > 0 then
        local bonus = say(339 :: Phrase + s.order)
        banner = say(364, {bonus})
        if #tiles < mostTiles then
            table.insert(tiles, {frame = 0, idle = false, text = say(if gives then 452 else 453) .. "\n" .. bonus, hint = say(454), story = ""})
        end
    end
    local many, kind = s.count > 1, game:creature(s.creature)
    local name = if not kind then "" elseif many then kind.plural else kind.name
    local about = (if many then tostring(s.count) .. " " else "") .. say(s.rank + 1) .. " " .. name .. say(14)
        .. tostring(s.rank) .. say(if many then 16 else 15) .. tostring(s.points) .. say(17) .. tostring(s.plan.most) .. say(18)
    return {rows = rows, tiles = tiles, about = about, banner = banner}
end

return table.freeze({
    column = column, phrase = phrase, picture = picture,
    say = say, sheet = sheet, upgraded = upgraded, need = need, recruits = recruits, report = report})
