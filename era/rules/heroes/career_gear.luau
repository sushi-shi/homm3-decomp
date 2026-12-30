--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local State = require("../api/state")
local World = require("../api/world")
local A = require("./career_basics")
local Skills = require("./career_skills")
local Records = require("./class_records")
local I, wear = C.item, C.wear

-- Each threshold adds its four primary bonuses to the earlier tiers.
-- Slots 161 through 170 hold the class regalia in this pack.
export type Collection = {name: string, items: {C.Item}, tiers: {[C.Amount]: {number}}}
local function collection(name: string, items: {C.Item}, tiers: {[C.Amount]: {number}}?): Collection
    return {name = name, items = items, tiers = tiers or {}}
end

local sets = table.freeze({
    Dark = collection("Darkness", 
        {I.pendantOfDeath, I.shieldOfTheYawningDead, I.skullHelmet, I.ribCage, I.blackshardOfTheDeadKnight,
        I.deadMansBoots}, {
        [3] = {0, 0, 3, 3},
        [4] = {2, 0, 0, 0},
        [5] = {2, 2, 2, 2},
        [6] = {4, 4, 4, 4},
    }),
    Light = collection("Light", 
        {I.pendantOfLife, I.shieldOfTheDwarvenLords, I.crownOfTheSupremeMagi, I.breastplateOfPetrifiedWood,
        I.greaterGnollsFlail, I.bootsOfSpeed}, {
        [3] = {0, 0, 3, 3},
        [5] = {2, 2, 2, 2},
        [6] = {4, 4, 4, 4},
    }),
    Dragon = collection("Dragon", 
        {I.dragonboneGreaves, I.dragonWingTabard, I.necklaceOfDragonteeth, I.crownOfDragonTooth,
        I.dragonScaleShield, I.dragonScaleArmor}, {
        [3] = {0, 0, 3, 3},
        [4] = {4, 1, 1, 1},
        [5] = {1, 4, 1, 1},
        [6] = {2, 2, 2, 2},
    }),
    Devil = collection("Devil", 
        {I.swordOfHellfire, I.shieldOfTheDamned, I.hellstormHelmet, I.breastplateOfBrimstone,
        I.pendantOfSecondSight}, {
        [3] = {1, 1, 1, 1},
        [4] = {2, 2, 0, 0},
    }),
    Battle = collection("Battle", {I.centaursAxe, I.targOfTheRampagingOgre, I.pendantOfDispassion, I.tunicOfTheCyclopsKing, I.helmOfTheChaos}, {
        [3] = {2, 2, 0, 0},
        [4] = {1, 1, 1, 1},
        [5] = {2, 2, 2, 2},
    }),
    Honor = collection("Honor", {I.badgeOfCourage, I.crestOfValor, I.glyphOfGallantry, I.pendantOfCourage}),
    Orbs = collection("Elemental Orbs", {I.orbOfTheFirmament, I.orbOfSilt, I.orbOfTempestuousFire, I.orbOfDrivingRain}),
    Fortune = collection("Fortune", {I.stillEyeOfTheDragon, I.cloverOfFortune, I.cardsOfProphecy, I.ladybirdOfLuck}),
    Basilisk = collection("Basilisk", 
        {I.ogresClubOfHavoc, I.bucklerOfTheGnollKing, I.helmOfTheAlabasterUnicorn,
        I.scalesOfTheGreaterBasilisk}, {
        [2] = {0, 0, 0, 2},
        [3] = {2, 2, 2, 2},
        [4] = {3, 3, 3, 3},
    }),
    Tomes = collection("Tomes", {I.tomeOfFireMagic, I.tomeOfAirMagic, I.tomeOfWaterMagic, I.tomeOfEarthMagic}, {
        [2] = {0, 0, 3, 3},
        [3] = {0, 0, 5, 0},
    }),
    Traveler = collection("Adventurer", {I.blankHornedRing, I.blankNeckBroach, I.blankArmor}, {
        [3] = {3, 3, 3, 3},
    }),
    Magus = collection("Mage", {I.blankShield, I.blankSurcoat, I.blankGemmedRing}, {
        [3] = {3, 3, 3, 3},
    }),
    Soldier = collection("Warrior", {I.blankHelmet, I.blankSword, I.blankBoots}, {
        [3] = {3, 3, 3, 3},
    }),
    Pegasus = collection("Pegasus", {I.necklaceOfSwiftness, I.ringOfTheWayfarer, I.capeOfVelocity}),
    Veil = collection("Veil", {I.garnitureOfInterference, I.surcoatOfCounterpoise, I.bootsOfPolarity}),
    Diplomats = collection("Vestments of Authority", {I.statesmansMedal, I.diplomatsRing, I.ambassadorsSash}),
    Eagle = collection("Vision of the Eagle", {I.birdOfPerception, I.stoicWatchman, I.emblemOfCognizance}),
    Glass = collection("Looking Glass", {I.speculum, I.spyglass}, {
        [2] = {1, 1, 1, 1},
    }),
    Titan = collection("Titan", {I.titansGladius, I.sentinelsShield, I.thunderHelmet, I.titansCuirass}),
    Angels = collection("Angels", 
        {I.armorOfWonder, I.sandalsOfTheSaint, I.celestialNecklaceOfBliss, I.lionsShieldOfCourage,
        I.swordOfJudgement, I.helmOfHeavenlyEnlightenment}, {
        [6] = {2, 2, 2, 2},
    }),
    Magi = collection("Magi", {I.collarOfConjuring, I.ringOfConjuring, I.capeOfConjuring}),
})

-- Keep the display order stable, including when a piece belongs to more than one set.
local collections: {Collection} = {
    sets.Dark, sets.Light, sets.Dragon, sets.Devil, sets.Battle, sets.Honor,
    sets.Orbs, sets.Fortune, sets.Basilisk, sets.Tomes, sets.Traveler, sets.Magus,
    sets.Soldier, sets.Pegasus, sets.Veil, sets.Diplomats, sets.Eagle, sets.Glass,
    sets.Titan, sets.Angels, sets.Magi,
}

local regalia: {[A.Track]: {C.Item}} = {
    [A.track.warrior] = sets.Soldier.items, sets.Magus.items, sets.Traveler.items
}
local personal: {[C.Item]: {number}} = {
    [I.surcoatOfCounterpoise] = {0, 2, 0, 0},
    [I.titansThunder] = {3, 3, 2, 2},
    [I.wizardsWell] = {0, 0, 5, 0},
    [I.blankHelmet] = {1, 1, 1, 1},
    [I.blankSword] = {6, -3, -3, -3},
    [I.blankShield] = {0, 2, 0, 0},
    [I.blankHornedRing] = {1, 0, 1, 0},
    [I.blankGemmedRing] = {-1, -1, 6, 0},
    [I.blankNeckBroach] = {1, 1, 1, 1},
    [I.blankArmor] = {-1, -1, -1, -1},
    [I.blankBoots] = {1, 1, 0, 0},
    [I.blankHorn] = {0, 0, 3, 3},
    [I.axeOfSmashing] = {4, 0, 0, 0},
    [I.mithrilMail] = {0, 4, 0, 0},
    [I.swordOfSharpness] = {4, 0, 0, 0},
    [I.helmOfImmortality] = {1, 1, 1, 1},
    [I.bootsOfHaste] = {0, 0, 3, 0},
    [I.bowOfSeeking] = {3, 0, 0, 0},
    [I.hardenedShield] = {0, 3, 0, 0},
    [I.slavasRingOfPower] = {0, 0, 3, 0},
}

local function count(set: Collection, worn: {[C.Item]: boolean}): C.Amount
    local pieces = 0
    for _, id in ipairs(set.items) do
        if worn[id] then pieces += 1 end
    end
    return pieces
end

local function efficiencyBonus(h: Records.Adventurer): number
    local pieces = count(sets.Honor, h.worn)
    return if pieces >= 4 then 40 elseif pieces == 3 then 10 else 0
end

local function omen(h: Records.Adventurer): number
    local n = if count(sets.Fortune, h.worn) >= 3 then 1 else 0
    for _, id in ipairs({I.cardsOfProphecy, I.shieldOfTheYawningDead, I.birdOfPerception}) do
        if h.worn[id] then n += 1 end
    end
    return math.min(3, n)
end

local function visionary(hero: World.Hero): boolean
    for _, piece in ipairs(sets.Eagle.items) do
        if hero:equipped(piece) == 0 then return false end
    end
    return true
end

-- The Vision of the Eagle learns every spell of an enemy hero, and each new
-- one adds a point of Power once the battle is over.
local function study(e: E.HeroNumber, r: E.HeroNumberResult)
    if e.hero and visionary(e.hero) then r.value = 100 end
end

local insights = State.hero("advanced_classes.insights")

local function overhear(e: E.BattleEnded, _: E.BattleEndedResult)
    local hero = if e.winner >= C.side.attacker then e.battle:hero(e.winner) else nil
    if not hero or hero.guest or not hero.book or not visionary(hero) then return end
    local count = 0
    for _, id in ipairs(e.battle:overheard(e.winner)) do
        local spell = World.game:spell(id)
        if spell and spell.level <= hero:skill(C.skill.wisdom) + 2 and not hero:knows(id) then count += 1 end
    end
    insights:set(hero, count)
end

local function insight(e: E.HeroFought, _: E.HeroFoughtResult)
    local hero = e.hero
    local count = if hero.guest then 0 else insights:get(hero)
    if count == 0 then return end
    insights:set(hero, 0)
    local power = C.primary.power
    hero:improve(power, math.min(count, hero:primaryRoom(power)))
end

local slots: {C.Wear} = {
    wear.rightHand, wear.torso, wear.rightHand, wear.head, wear.neck, wear.feet, wear.shoulders, wear.finger,
    wear.leftHand, wear.finger
}
local quality: {{C.Item}} = {
    {I.inexhaustableCartOfOre, I.inexhaustableCartOfLumber},
    {I.badgeOfCourage, I.capeOfConjuring, I.necklaceOfSwiftness, I.pendantOfLife,
        I.ambassadorsSash, I.endlessBagOfGold, I.endlessPurseOfGold, I.everflowingCrystalCloak,
        I.everpouringVialOfMercury, I.eversmokingRingOfSulfur, I.ringOfInfiniteGems, I.statesmansMedal,
        I.garnitureOfInterference, I.necklaceOfOceanGuidance, I.miredInNeutrality},
    {I.crownOfTheSupremeMagi, I.redDragonFlameTongue, I.bootsOfSpeed, I.equestriansGloves,
        I.bootsOfPolarity, I.endlessSackOfGold, I.seaCaptainsHat, I.diplomatsSuit, I.ironfistOfTheOgre, I.gateKey},
    {I.pendantOfCourage},
}
local function artifact(_: E.Configuring, _r: E.ConfiguringResult)
    local spareForPeople = {I.badgeOfCourage, I.crestOfValor, I.glyphOfGallantry, I.blankHornedRing, I.blankGemmedRing}
    for id = I.spellbook, I.blankHorn do
        local row = World.game:artifact(id)
        if not row then continue end
        row.price = A.amount(row.price + 1000, 1000000)
        for class, items in ipairs(quality) do
            if A.oneOf(id, items) then row.quality = class end
        end
        if id >= I.axeOfSmashing and id <= I.slavasRingOfPower then row.kind = slots[id - I.axeOfSmashing + 1] end
        if A.oneOf(id, sets.Tomes.items) then
            row.spare = C.spare.forAll
        elseif A.oneOf(id, sets.Fortune.items) or A.oneOf(id, sets.Eagle.items) or A.oneOf(id, spareForPeople) then
            row.spare = C.spare.forPeople
        end
    end
end

-- Individual bonuses stack with every copy. Collections require distinct
-- pieces, so only membership affects their thresholds.
local function contribution(items: {C.Item})
    local worn: {[C.Item]: boolean} = {}
    local stats = {0, 0, 0, 0}
    for _, id in ipairs(items) do
        worn[id] = true
        local bonus = personal[id]
        if bonus then
            for i, n in ipairs(bonus) do stats[i] += n end
        end
    end
    for _, set in ipairs(collections) do
        for threshold = 2, count(set, worn) do
            local bonus = set.tiers[threshold]
            if bonus then
                for i, n in ipairs(bonus) do stats[i] += n end
            end
        end
    end
    local luck = if worn[I.blankSurcoat] then 1 else 0
    local morale = luck + (if count(sets.Angels, worn) >= 5 then 1 else 0)
    return {stats = stats, morale = morale, luck = luck}
end

-- What the hero wears, but for one place.
local function wardrobe(hero: World.Hero, except: C.Place?): {C.Item}
    local items: {C.Item} = {}
    for _, piece in ipairs(hero.worn) do
        if piece.place ~= except then table.insert(items, piece.artifact) end
    end
    return items
end

-- What an artifact does for a skill when the hero wears it in place of another
-- one, or as it is worn now.
local function gain(e: E.HeroNumber, r: E.HeroNumberResult)
    -- Original bug: the line with the primary skills of an artifact does not know
    -- what Advanced Classes gives to single artifacts and to sets.
    if not G.enabled("original_fixes") then return end
    local items = if e.hero then wardrobe(e.hero) else {}
    for _, id in ipairs({e.id, e.base}) do
        local at = table.find(items, id)
        if at then table.remove(items, at) end
    end
    local before = contribution(items).stats[e.amount + 1]
    table.insert(items, e.id)
    r.value += contribution(items).stats[e.amount + 1] - before
end

local function byte(value: number): number return math.clamp(value, -128, 127) end

local function equipped(e: E.Equipped, _: E.EquippedResult)
    local hero = e.hero
    local items = wardrobe(hero, e.place)
    local base = contribution(items)
    table.insert(items, e.artifact)
    local plus = contribution(items)
    local sign = if e.on then 1 else -1
    for i = 1, C.primary.count do
        local change = sign * (plus.stats[i] - base.stats[i])
        if change ~= 0 then hero:adjust(i - 1, change) end
    end
    hero.moraleBonus = byte(hero.moraleBonus + sign * (plus.morale - base.morale))
    hero.luckBonus = byte(hero.luckBonus + sign * (plus.luck - base.luck))
end

-- With a fight the game forgets all morale and luck of a hero that was to last
-- until then. That of the equipment stays.
local function lasting(e: E.HeroFought, _: E.HeroFoughtResult)
    local hero = e.hero
    if hero.guest then return end
    local gear = contribution(wardrobe(hero))
    hero.moraleBonus = gear.morale
    hero.luckBonus = gear.luck
end

-- In one week of magic a battle doubles the Power that the equipment gives.
local function surge(e: E.HeroNumber, r: E.HeroNumberResult)
    local hero, power = e.hero, C.primary.power
    if not hero or World.game.magicWeek ~= C.magicWeek.artifactPower then return end
    local native = hero:rawPrimary(power) - hero:base(power)
    r.value += math.clamp(native + contribution(wardrobe(hero)).stats[power + 1], 0, 249)
end

local function skillText(id: C.Skill, rank: C.Mastery): string
    local name = Skills.lessonName(id)
    if rank <= C.mastery.none then return name end
    local heading = "{" .. Skills.rankName[math.min(C.mastery.grandmaster, rank)] .. " " .. name .. "}\n"
    if Skills.warfareSkill(id) and G.enabled("warfare") then
        for _, machine in ipairs(Skills.machineSkills) do
            local curve = Skills.curves[machine]
            heading ..= "\n" .. curve.name .. " " .. tostring(Skills.rankValue(machine, rank)) .. "  " .. curve.effect
        end
        return heading
    end
    local value = Skills.rankValue(id, rank)
    local description = heading .. "\n" .. Skills.curves[id].effect
    if value ~= 0 then description ..= "\nRank value " .. tostring(value) end
    return description
end

-- As how much Power these count for the rounds of Alternative Spell Duration.
local conjuring = {
    {id = I.collarOfConjuring, power = 5}, {id = I.ringOfConjuring, power = 10}, {id = I.capeOfConjuring, power = 15},
}

local names = {
    "Commander's Full Helmet", "Precious Longsword", "Commander's Round Shield", "Noble Ring of Quicksand",
    "Crystal Ring of Magic", "King's Necklace", "Royal Armor", "Glittering Surcoat of Quicksand",
    "Heavy Boots of Quicksand", "Horn of Magic Energy",
}

-- The line about the option for spell training, which can change in the game.
local function trainingNote(id: C.Item): string
    return if id == I.ringOfTheMagi and A.enabled(A.choice.spellTrainer)
        then "\n" .. T.advanced_classes.training.spellTraining() else ""
end

local function artifactNote(id: C.Item): string
    local training, text = T.advanced_classes.training, ""
    local stats = personal[id]
    if stats then
        text ..= "\nAttack, Defense, Power, Knowledge"
        for _, n in ipairs(stats) do text ..= " " .. tostring(n) end
    end
    if id == I.badgeOfCourage then text ..= "\n" .. training.careerPoint() end
    text ..= trainingNote(id)
    for _, set in ipairs(collections) do
        if A.oneOf(id, set.items) then text ..= "\n" .. training.setPiece({set = set.name}) end
    end
    return text
end

local function describe(_: E.Configuring, _r: E.ConfiguringResult)
    local game = World.game
    for id = C.skill.first, C.skill.last do
        local skill = game:skill(id)
        if not skill then continue end
        skill.name = skillText(id, C.mastery.none)
        for rank = C.mastery.basic, C.mastery.grandmaster do skill:setText(rank, skillText(id, rank)) end
    end
    for id = I.spellbook, I.blankHorn do
        local row = game:artifact(id)
        if not row then continue end
        local own = id >= I.blankHelmet
        local text = (if own then row.name else row.description) .. artifactNote(id)
        if #text < 640 then row.description = text end
        if own then row.name = names[id - I.blankHelmet + 1] end
        if id == I.miredInNeutrality then row.name = "Ballista Arrow" end
        if id == I.ironfistOfTheOgre then row.name = "Summoning Scroll" end
    end
    game.rules:setBuildingText(C.faction.necropolis, C.building.necromancyAmplifier,
        T.advanced_classes.training.amplifier())
end

-- Takes a line out of the text of an artifact and puts another one at its end.
local function reword(id: C.Item, old: string, new: string)
    local row = World.game:artifact(id)
    if not row then return end
    local text = row.description
    local first, last = string.find(text, old, 1, true)
    if first and last then text = string.sub(text, 1, first - 1) .. string.sub(text, last + 1) end
    row.description = text .. new
end

-- After a change of the option during the game.
local function retell()
    reword(I.ringOfTheMagi, "\n" .. T.advanced_classes.training.spellTraining(), trainingNote(I.ringOfTheMagi))
    -- Original bug: with Alternative Spell Duration the three artifacts that
    -- lengthen spells still promise whole rounds.
    if not G.enabled("original_fixes") then return end
    for _, one in ipairs(conjuring) do
        local note = "\n\n" .. T.original_fixes.lengthens({power = one.power})
        reword(one.id, note, if A.enabled(A.choice.shortSpells) then note else "")
    end
end

return table.freeze({
    artifact = artifact, gain = gain, conjuring = conjuring, equipped = equipped, lasting = lasting, surge = surge,
    describe = describe, retell = retell,
    study = study, overhear = overhear, insight = insight,
    sets = sets, collections = collections, regalia = regalia, count = count,
    efficiencyBonus = efficiencyBonus, omen = omen,
})
