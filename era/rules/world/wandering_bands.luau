--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local U = C.creature
local Guard = require("./guard_helpers")
local Draw = require("./world_draws")
local monster = Guard.sites.monster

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

local bandFeatures = {"neutral_growth", "double_neutrals", "relentless_bands"}
local function scan(e: E.MapScan, r: E.MapScanResult)
    if not Draw.owns(bandFeatures) then return end
    if (e.stage == "mood" and G.enabled("relentless_bands"))
        or (e.stage == "strength" and (G.enabled("neutral_growth") or G.enabled("double_neutrals"))) then
        r.count = 1
        r.kinds[0] = monster
        r.compare = U.bloodDragon
    end
end

local function prepare(e: E.MapSite, r: E.MapSiteResult)
    local m = e.monster
    if not Draw.owns(bandFeatures) or e.object ~= monster or m.locked or m.count == 0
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

-- The game has already applied ordinary weekly growth with fractional carry.
local function reinforce(e: E.StackGrowth, r: E.StackGrowthResult)
    -- Beyond the displayed map limit the saved army supplies its own
    -- weekly growth. Smaller stacks already include fractional carry.
    local count = if e.stored >= 4000 then math.min(2147483647, e.stored + e.stored // 10) else e.count
    r.count = count
    if not Guard.soldier(e.unit) or count < 1 then return end
    local tier = 1 + math.min(e.tier, 6)
    local limit = G.measure("limit", 4000, {rank = tier, low = 4000, high = 500000, creature = e.unit, quantity = count})
    r.count = G.measure("growth", count, {rank = tier, low = 1, high = limit, creature = e.unit, quantity = count})
end

local function training(e: E.Turn, r: E.TurnResult)
    if e.phase ~= "begin" or not e.first or e.weekday ~= 1 or e.day <= 1 then return end
    if e.subject == "summary" then
        Guard.selectSite(r, monster, true)
        r.objects.upgrades = true
    elseif e.subject == "object" and e.site.kind == monster and e.monster.upgrade >= 0
        and not e.monster.noGrowth and not e.monster.custom and e.monster.mood > 0
        and e.monster.count > 0 and e.monster.count <= 4000 and e.site.replacements < (e.site.total + 19) // 20 then
        r.monster.upgrade = G.roll(1, 6) == 1
    end
end

return table.freeze({
    promote = promote, scan = scan, prepare = prepare, standGround = standGround,
    reinforce = reinforce, training = training,
})
