--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local State = require("../api/state")
local World = require("../api/world")
local A = require("./career_basics")
local Skills = require("./career_skills")
local I = C.item

-- Each threshold adds its four primary bonuses to the earlier tiers.
-- Slots 161 through 170 hold the class regalia in this pack.
export type Collection = {name: string, items: {number}, tiers: {[number]: {number}}}
local function collection(name: string, items: {number}, tiers: {[number]: {number}}?): Collection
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
        {I.dragonboneGreaves, I.dragonWingTabard, I.necklaceOfDragonteeth, I.crownOfDragontooth,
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
    Battle = collection("Battle", {I.centaurAxe, I.targOfTheRampagingOgre, I.pendantOfDispassion, I.tunicOfTheCyclopsKing, I.helmOfChaos}, {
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

local regalia = {[0] = sets.Soldier.items, sets.Magus.items, sets.Traveler.items}
local personal: {[number]: {number}} = {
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

local function count(set: Collection, worn: {boolean}): number
    local pieces = 0
    for _, id in ipairs(set.items) do
        if worn[id] then pieces += 1 end
    end
    return pieces
end

local function efficiencyBonus(h: E.Adventurer): number
    local pieces = count(sets.Honor, h.worn)
    return if pieces >= 4 then 40 elseif pieces == 3 then 10 else 0
end

local function omen(h: E.Adventurer): number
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
    local hero = if e.winner >= 0 then e.battle:hero(e.winner) else nil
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

local slots = {4, 6, 4, 1, 3, 8, 2, 7, 5, 7}
local function artifact(e: E.Artifact, r: E.ArtifactResult)
    local id = e.id
    r.cost = A.amount(r.cost + 1000, 1000000)
    if id == I.inexhaustibleCartOfOre or id == I.inexhaustibleCartOfLumber then
        r.rarity = 1
    elseif A.oneOf(id, {I.badgeOfCourage, I.capeOfConjuring, I.necklaceOfSwiftness, I.pendantOfLife,
        I.ambassadorsSash, I.endlessBagOfGold, I.endlessPurseOfGold, I.everflowingCrystalCloak,
        I.everpouringVialOfMercury, I.eversmokingRingOfSulfur, I.ringOfInfiniteGems, I.statesmansMedal,
        I.garnitureOfInterference, I.necklaceOfOceanGuidance, I.goldTowerArrow}) then
        r.rarity = 2
    elseif A.oneOf(id, {I.crownOfTheSupremeMagi, I.redDragonFlameTongue, I.bootsOfSpeed, I.equestriansGloves,
        I.bootsOfPolarity, I.endlessSackOfGold, I.seaCaptainsHat, I.magicWand, I.monstersPower, I.gateKey}) then
        r.rarity = 3
    elseif id == I.pendantOfCourage then
        r.rarity = 4
    end
    if id >= I.axeOfSmashing and id <= I.slavasRingOfPower then r.slot = slots[id - I.axeOfSmashing + 1] end
    if A.oneOf(id, sets.Tomes.items) then
        r.stowDuplicate = "always"
    elseif A.oneOf(id, sets.Fortune.items) or A.oneOf(id, sets.Eagle.items) or
        A.oneOf(id, {I.badgeOfCourage, I.crestOfValor, I.glyphOfGallantry, I.blankHornedRing, I.blankGemmedRing}) then
        r.stowDuplicate = "human"
    end
end

-- Individual bonuses stack with every copy. Collections require distinct
-- pieces, so only membership affects their thresholds.
local function contribution(e: E.Equipment, changed: number?)
    local worn: {boolean} = {}
    local stats = {0, 0, 0, 0}
    local function add(id: number)
        if id < 0 then return end
        worn[id] = true
        local bonus = personal[id]
        if bonus then
            for i, n in ipairs(bonus) do stats[i] += n end
        end
    end
    for slot = 0, #e.inventory.body - 1 do
        if slot ~= e.slot then add(e.inventory.body[slot]) end
    end
    if changed then add(changed) end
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

local function equipment(e: E.Equipment, r: E.EquipmentResult)
    local base = contribution(e, nil)
    if e.saved and e.chosen > 0 then r.review = true end
    if e.phase == "combat" then
        if e.week == 35 then r.extraPower = math.clamp(e.nativePower + base.stats[3], 0, 249) end
    elseif e.phase == "restore" then
        r.morale = base.morale
        r.luck = base.luck
    elseif e.changed.item >= 0 then
        local plus = contribution(e, e.changed.item)
        local sign = if e.phase == "equip" then 1 else -1
        for i = 1, 4 do
            r.stats[i - 1] = sign * (plus.stats[i] - base.stats[i])
        end
        r.morale = sign * (plus.morale - base.morale)
        r.luck = sign * (plus.luck - base.luck)
    end
end

local function contains(slotsById: {number}, id: number): boolean
    for i = 0, #slotsById - 1 do
        if slotsById[i] == id then return true end
    end
    return false
end

local function recipe(e: E.ArtifactRecipe, r: E.DetailNote)
    local text = T.advanced_classes.training
    local function piece(id: number): string
        local name = G.name("artifact", id)
        if contains(e.inventory.body, id) then return text.wornPiece({artifact = name}) end
        if contains(e.inventory.pack, id) then return text.packedPiece({artifact = name}) end
        return name
    end

    for _, set in ipairs(collections) do
        if A.oneOf(e.item, set.items) then
            local list = "\n\n{" .. set.name .. "}"
            for _, id in ipairs(set.items) do list ..= "\n" .. piece(id) end
            r.text = list
            return
        end
    end
    if e.product >= 0 and e.count > 0 then
        local list = if e.named then "" else "\n\n{" .. G.name("artifact", e.product) .. "}"
        for i = 0, e.count - 1 do list ..= "\n" .. piece(e.parts[i]) end
        r.text = list
    end
end

local function skillText(id: number, rank: number): string
    local name = Skills.lessonName(id)
    if rank <= 0 then return name end
    local heading = "{" .. Skills.rankName[math.min(5, rank)] .. " " .. name .. "}\n"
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

local names = {
    "Commander's Full Helmet", "Precious Longsword", "Commander's Round Shield", "Noble Ring of Quicksand",
    "Crystal Ring of Magic", "King's Necklace", "Royal Armor", "Glittering Surcoat of Quicksand",
    "Heavy Boots of Quicksand", "Horn of Magic Energy",
}

local function describe(e: E.Description, r: E.DescriptionResult)
    local training = T.advanced_classes.training
    local id = e.id
    if (e.kind == "skill" or e.kind == "mastery") and id >= 0 and id < 28 then
        r.text = skillText(id, e.rank)
    elseif e.kind == "artifactName" then
        if id >= I.blankHelmet and id <= I.blankHorn then r.text = names[id - I.blankHelmet + 1] end
        if id == I.goldTowerArrow then r.text = "Ballista Arrow" end
        if id == I.monstersPower then r.text = "Summoning Scroll" end
    elseif e.kind == "artifact" then
        local text = if id >= I.blankHelmet and id <= I.blankHorn then G.name("artifact", id) else r.text
        local stats = personal[id]
        if stats then
            text ..= "\nAttack, Defense, Power, Knowledge"
            for _, n in ipairs(stats) do text ..= " " .. tostring(n) end
        end
        if id == I.badgeOfCourage then text ..= "\n" .. training.careerPoint() end
        if id == I.ringOfTheMagi and A.enabled(A.SpellTrainer) then text ..= "\n" .. training.spellTraining() end
        for _, set in ipairs(collections) do
            if A.oneOf(id, set.items) then text ..= "\n" .. training.setPiece({set = set.name}) end
        end
        if #text < 640 then r.text = text end
    elseif e.kind == "building" and id == 4 and e.subject == 21 then
        r.text = training.amplifier()
    end
end

return table.freeze({
    artifact = artifact, equipment = equipment, describe = describe, recipe = recipe,
    study = study, overhear = overhear, insight = insight,
    sets = sets, collections = collections, regalia = regalia, count = count,
    efficiencyBonus = efficiencyBonus, omen = omen,
})
