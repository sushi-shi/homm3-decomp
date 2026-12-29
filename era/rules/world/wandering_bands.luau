--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local Guard = require("./guard_helpers")
local U, monster = C.creature, C.object.monster
local game = W.game

-- Each town has a row for its basic troops and a row for upgrades.
-- Promotions stay within the row of the creature visible on the map.
local families = {
    {U.pikeman, U.archer, U.griffin, U.swordsman, U.monk, U.cavalier, U.angel},
    {U.halberdier, U.marksman, U.royalGriffin, U.crusader, U.zealot, U.champion, U.archangel},
    {U.centaur, U.dwarf, U.woodElf, U.pegasus, U.dendroidGuard, U.unicorn, U.greenDragon},
    {U.centaurCaptain, U.battleDwarf, U.grandElf, U.silverPegasus, U.dendroidSoldier, U.warUnicorn, U.goldDragon},
    {U.gremlin, U.stoneGargoyle, U.stoneGolem, U.mage, U.genie, U.naga, U.giant},
    {U.masterGremlin, U.obsidianGargoyle, U.ironGolem, U.archMage, U.masterGenie, U.nagaQueen, U.titan},
    {U.imp, U.gog, U.hellHound, U.demon, U.pitFiend, U.efreeti, U.devil},
    {U.familiar, U.magog, U.cerberus, U.hornedDemon, U.pitLord, U.efreetSultan, U.archDevil},
    {U.skeleton, U.walkingDead, U.wight, U.vampire, U.lich, U.blackKnight, U.boneDragon},
    {U.skeletonWarrior, U.zombie, U.wraith, U.vampireLord, U.powerLich, U.dreadKnight, U.ghostDragon},
    {U.troglodyte, U.harpy, U.beholder, U.medusa, U.minotaur, U.manticore, U.redDragon},
    {U.infernalTroglodyte, U.harpyHag, U.evilEye, U.medusaQueen, U.minotaurKing, U.scorpicore, U.blackDragon},
    {U.goblin, U.wolfRider, U.orc, U.ogre, U.roc, U.cyclops, U.behemoth},
    {U.hobgoblin, U.wolfRaider, U.orcChieftain, U.ogreMage, U.thunderbird, U.cyclopsKing, U.ancientBehemoth},
    {U.gnoll, U.lizardman, U.serpentFly, U.basilisk, U.gorgon, U.wyvern, U.hydra},
    {U.gnollMarauder, U.lizardWarrior, U.dragonFly, U.greaterBasilisk, U.mightyGorgon, U.wyvernMonarch, U.chaosHydra},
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

local function promote(e: E.Turn, r: E.TurnResult)
    if e.phase ~= "begin" or not e.first or e.day ~= 1 then return end
    if e.subject == "summary" then
        Guard.selectSite(r, monster, true)
        r.objects.replace = true
        return
    end
    local m = e.monster
    if e.subject ~= "object" or e.site.kind ~= monster or m.custom or m.noGrowth or m.mood <= 0 or m.mood >= 10
        or m.count < 2 or m.fight <= 0 or m.tier < 0 or m.tier >= 6 then return end
    if m.target >= 0 then
        -- The host has priced the candidate. Keep roughly the same total strength.
        if m.comparison <= m.fight then return end
        local count = (m.count * m.fight + m.comparison // 2) // m.comparison
        if count < 1 or count > 4000 or count >= m.count then return end
        r.monster.action = "replace"
        r.monster.keepLoot = true
        r.monster.count = count
        return
    end
    for _, family in ipairs(families) do
        if family[m.tier + 1] ~= e.site.subtype then continue end
        if Guard.drawChance(G.measure("chance", 0), 4) then
            local room = 6 - m.tier
            local jump = G.measure("limit", room, {low = 1, high = room})
            r.monster.action = "quote"
            r.compare = family[m.tier + 1 + G.roll(1, jump)]
        end
        return
    end
end

local function scan(e: E.MapScan, r: E.MapScanResult)
    if (e.stage == "mood" and G.enabled("relentless_bands"))
        or (e.stage == "strength" and (G.enabled("neutral_growth") or G.enabled("double_neutrals"))) then
        r.count = 1
        r.kinds[0] = monster
        r.compare = U.bloodDragon
    end
end

local function prepare(e: E.MapSite, r: E.MapSiteResult)
    local m = e.monster
    if e.object ~= monster or m.locked or m.count == 0
        or m.mood <= 0 or m.mood > 10 or not Guard.soldier(e.subtype) then return end
    if e.stage == "mood" and m.mood < 10 then
        r.action = "mood"
        r.mood = math.min(10, m.mood + G.roll(1, 3))
    elseif e.stage == "strength" and m.tier >= 0 and m.count < 4000 then
        r.action = "strength"
        local count = m.count
        if G.enabled("neutral_growth") then
            local expensive = if m.comparison > 0 then m.comparison else 10000
            local tier = if m.tier >= 6 and m.fight >= expensive then 7 else m.tier
            count += Guard.headStart(tier) + G.roll(0, 4)
        end
        r.count = if G.enabled("double_neutrals") then
            G.measure("growth", count, {of = "double_neutrals", low = 1, high = 4000})
            else math.min(count, 4000)
    end
end

local function standGround(e: E.AdventureQuery, r: E.AdventureQueryResult)
    if e.purpose ~= "disposition" or e.band.left or e.disposition <= 0 or e.disposition > 10 then return end
    r.handled = true
    r.stay = true
    r.mood = e.disposition
end

-- The rule sees the size after a week's growth before the limit of 4,000,
-- at which the game would stop. What it adds beyond is kept with the band.
local function reinforce(e: E.BandGrowth, r: E.BandGrowthResult)
    local band = e.object
    local unit = if band then game:creature(band.subtype) else nil
    if not band or not unit or band.custom or band.mood <= 0 or unit.tier < 1 or unit.tier > 8 then return end
    r.value = e.base
    if not Guard.soldier(unit.id) or e.base < 1 then return end
    local rank = math.min(unit.tier, 7)
    local limit = G.measure("limit", 4000, {
        rank = rank, low = 4000, high = 500000, creature = unit.id, quantity = e.base,
    })
    r.value = G.measure("growth", e.base, {rank = rank, low = 1, high = limit, creature = unit.id, quantity = e.base})
end

-- On Mondays one in six basic bands is upgraded, but no more than a
-- twentieth of all bands on the map.
local function training(e: E.TurnStarted, _: E.TurnStartedResult)
    if not e.first or game.weekday ~= 1 or game.day <= 1 then return end
    local all = bands()
    local left = (#all + 19) // 20
    for _, band in ipairs(all) do
        if left == 0 then return end
        local unit = game:creature(band.subtype)
        local upgrade = if unit then unit.townUpgrade else nil
        local army = band.guards
        if not unit or not upgrade or not army or band.custom or not band.grows or band.mood <= 0
            or army:count(unit.id) == 0 then continue end
        if G.roll(1, 6) == 1 and band:become(upgrade.id) then left -= 1 end
    end
end

return table.freeze({
    promote = promote, scan = scan, prepare = prepare, standGround = standGround,
    reinforce = reinforce, training = training,
})
