--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local State = require("../api/state")
local Guard = require("./guard_helpers")
local Left = require("./left_behind")
local U, monster = C.creature, C.object.monster
local game = W.game

-- Each town has a row for its basic troops and a row for upgrades.
-- Promotions stay within the row of the creature visible on the map.
local families = {
    {U.pikeman, U.lightCrossbowman, U.griffin, U.swordsman, U.monk, U.cavalier, U.angel},
    {U.halberdier, U.heavyCrossbowman, U.royalGriffin, U.crusader, U.zealot, U.champion, U.archangel},
    {U.centaur, U.dwarf, U.woodElf, U.pegasus, U.treefolk, U.unicorn, U.greenDragon},
    {U.eliteCentaur, U.battleDwarf, U.grandElf, U.silverPegasus, U.briarTreefolk, U.warUnicorn, U.goldDragon},
    {U.apprenticeGremlin, U.stoneGargoyle, U.stoneGolem, U.mage, U.genie, U.nagaSentinel, U.lesserTitan},
    {U.masterGremlin, U.obsidianGargoyle, U.ironGolem, U.archMage, U.caliph, U.nagaGuardian, U.greaterTitan},
    {U.imp, U.gog, U.hellHound, U.singleHornedDemon, U.pitFiend, U.efreet, U.devil},
    {U.familiar, U.magog, U.cerberus, U.dualHornedDemon, U.pitFoe, U.efreetSultan, U.archDevil},
    {U.skeleton, U.zombie, U.wight, U.vampire, U.lich, U.blackKnight, U.boneDragon},
    {U.skeletonWarrior, U.zombieLord, U.wraith, U.nosferatu, U.powerLich, U.blackLord, U.ghostDragon},
    {U.troglodyte, U.harpy, U.beholder, U.medusa, U.minotaur, U.manticore, U.redDragon},
    {U.infernalTroglodyte, U.harpyHag, U.evilEye, U.medusaQueen, U.minotaurKing, U.scorpicore, U.blackDragon},
    {U.goblin, U.goblinWolfRider, U.orc, U.ogre, U.roc, U.cyclops, U.youngBehemoth},
    {U.hobgoblin, U.hobgoblinWolfRider, U.orcChieftain, U.ogreMage, U.thunderbird, U.cyclopsLord, U.ancientBehemoth},
    {U.gnoll, U.primitiveLizardman, U.serpentFly, U.basilisk, U.copperGorgon, U.wyvern, U.hydra},
    {U.gnollMarauder, U.advancedLizardman, U.dragonFly, U.greaterBasilisk, U.bronzeGorgon, U.wyvernMonarch, U.chaosHydra},
    {U.pixie, U.airElemental, U.waterElemental, U.fireElemental, U.earthElemental, U.psychicElemental, U.firebird},
    {U.sprite, U.stormElemental, U.iceElemental, U.energyElemental, U.magmaElemental, U.magicElemental, U.phoenix},
}

-- The bands in the open. One under a visiting hero is left alone.
local function bands(): {W.Object}
    local found: {W.Object} = {}
    for _, band in ipairs(game:objects(monster)) do
        if band.kind == monster then table.insert(found, band) end
    end
    return found
end

-- One band in four takes the field as a stronger creature of its town, up
-- to three tiers higher, with roughly the same strength altogether.
local function promote(e: E.TurnStarted, _: E.TurnStartedResult)
    if not e.first or game.day ~= 1 then return end
    for _, band in ipairs(bands()) do
        local unit, count, mood = game:creature(band.subtype), band.amount, band.mood
        if not unit or band.custom or not band.grows or mood <= C.mood.joins or mood >= C.mood.fights
            or count < 2 or unit.fightValue <= 0 then
            continue
        end
        local tier = unit.tier
        if tier < 1 or tier > 6 then continue end
        for _, family in ipairs(families) do
            if family[tier] ~= unit.id then continue end
            if Guard.drawChance(G.measure("chance", 0), 4) then
                local room = 7 - tier
                local jump = G.measure("limit", room, {low = 1, high = room})
                local target = game:creature(family[tier + G.roll(1, jump)])
                if target and target.fightValue > unit.fightValue then
                    local left = (count * unit.fightValue + target.fightValue // 2) // target.fightValue
                    if left >= 1 and left <= 4000 and left < count and band:become(target.id) then
                        band.amount = left
                    end
                end
            end
            break
        end
    end
end

-- Bands that the map's author described, that never grow, or that always
-- join or fight, stay as they are.
local function open(band: W.Object): boolean
    return band.grows and not band.custom and band.amount > 0 and band.mood > C.mood.joins
        and band.mood <= C.mood.fights and C.creatures.soldier(band.subtype)
end

local function tempers(_: E.MapPrepared, _r: E.MapPreparedResult)
    if not G.enabled("relentless_bands") then return end
    for _, band in ipairs(game:objects(monster)) do
        if open(band) and band.mood < C.mood.fights then
            band.mood = math.min(C.mood.fights, band.mood + G.roll(1, 3))
        end
    end
end

-- The strongest creatures of tier seven count as a tier of their own.
local function strengths(_: E.MapPrepared, _r: E.MapPreparedResult)
    local growing, doubled = G.enabled("neutral_growth"), G.enabled("double_neutrals")
    if not growing and not doubled then return end
    local blood = game:creature(U.bloodDragon)
    local expensive = if blood then blood.fightValue else 10000
    for _, band in ipairs(game:objects(monster)) do
        local unit, count = game:creature(band.subtype), band.amount
        if not unit or not open(band) or unit.tier < 1 or count >= 4000 then continue end
        if growing then
            count += Guard.headStart(if unit.tier >= 7 and unit.fightValue >= expensive then 7 else unit.tier - 1) + G.roll(0, 4)
        end
        band.amount = if doubled then G.measure("growth", count, {of = "double_neutrals", low = 1, high = 4000})
            else math.min(count, 4000)
    end
end

local function standGround(e: E.ObjectNumber, r: E.ObjectNumberResult)
    local band = e.object
    if band.custom or not band.grows or Left.lord:get(band) > 0 or band.mood <= C.mood.joins
        or band.mood > C.mood.fights then return end
    r.value = C.flag.yes
end

-- The rule sees the size after a week's growth before the limit of 4,000,
-- at which the game would stop. What it adds beyond is kept with the band.
local function reinforce(e: E.ObjectNumber, r: E.ObjectNumberResult)
    local band = e.object
    local unit = game:creature(e.id)
    if not unit or Left.lord:get(band) > 0 or band.custom or band.mood <= C.mood.joins
        or unit.tier < 1 or unit.tier > 8 then return end
    r.value = e.base
    if not C.creatures.soldier(unit.id) or e.base < 1 then return end
    local rank = math.min(unit.tier, 7)
    local limit = G.measure("limit", 4000, {
        rank = rank, low = 4000, high = 500000, creature = unit.id, quantity = e.base,
    })
    r.value = G.measure("growth", e.base, {rank = rank, low = 1, high = limit, creature = unit.id, quantity = e.base})
end

-- On Mondays one in six basic bands is upgraded, but no more than a
-- twentieth of all bands on the map.
local function training(e: E.TurnStarted, _: E.TurnStartedResult)
    if not e.first or game.weekday ~= C.weekday.monday or game.day <= 1 then return end
    local all = bands()
    local left = (#all + 19) // 20
    for _, band in ipairs(all) do
        if left == 0 then return end
        local unit = game:creature(band.subtype)
        local upgrade = if unit then unit.townUpgrade else nil
        local army = band.guards
        if not unit or not upgrade or not army or band.custom or not band.grows or band.mood <= C.mood.joins
            or army:count(unit.id) == 0 then continue end
        if G.roll(1, 6) == 1 and band:become(upgrade.id) then left -= 1 end
    end
end

-- The computer's handicap: bands grow once more every week, weaker ones
-- first. A saved game does not repeat the week.
local reinforced = State.game("wild_reinforcements.week")
local function wild(e: E.TurnStarted, _: E.TurnStartedResult)
    local week = (game.month - 1) * 4 + game.week
    if not e.first or game.weekday ~= C.weekday.monday or week < 2 or week == reinforced:get() then return end
    reinforced:set(week)
    for _, band in ipairs(bands()) do
        local unit, count = game:creature(band.subtype), band.amount
        if not unit or unit.tier < 1 or not band.grows or count < 1 or count >= 4000 or week < unit.tier // 2 then
            continue
        end
        local extra = G.measure("growth", unit.growth, {
            level = unit.tier, low = if week > 4 then 1 else 0, high = 4000 - count,
        })
        if extra > 0 then band.amount = count + extra end
    end
end

return table.freeze({
    promote = promote, tempers = tempers, strengths = strengths, standGround = standGround,
    reinforce = reinforce, training = training, wild = wild,
})
